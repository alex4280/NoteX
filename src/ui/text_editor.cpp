#include "ui/text_editor.h"
#include "ui/document_settings.h"

#include "ui/appearance_color_settings.h"
#include "ui/corner_radius_settings.h"
#include "ui/editor_shadow_settings.h"
#include "ui/rounded_scroll_bar.h"
#include "ui/smooth_scroll.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QClipboard>
#include <QDragEnterEvent>
#include <QElapsedTimer>
#include <QEvent>
#include <QFocusEvent>
#include <QInputMethod>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QRegion>
#include <QResizeEvent>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QShortcut>
#include <QShowEvent>
#include <QStyle>
#include <QStyleHints>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextLayout>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <utility>

namespace notex::ui {

namespace {

constexpr qreal kLineNumberBaselineOffset = 1.0;
constexpr int kLineNumberHorizontalPadding = 18;
constexpr qreal kLineNumberRightAlignmentCorrection = 0.0;
constexpr int kTextHorizontalPadding = 0;
constexpr int kTextRightPadding = 4;
constexpr int kTextTopPadding = 4;
constexpr int kTextBottomPadding = 5;
[[nodiscard]] QColor currentLineHighlightColor() {
    return appearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine);
}

// Qt отказывается переносить пиксели всего viewport, если его край пересекает
// прозрачная накладка углов или тени. Выбираем свободный прямоугольник; края
// по-прежнему перерисовываются вместе с накладками, без изменения их геометрии.
QRect unobscuredScrollRect(QWidget* viewport) {
    QRegion free(viewport->rect());
    for (auto* widget = viewport; widget && !widget->isWindow(); widget = widget->parentWidget()) {
        bool above = false;
        for (auto* child : widget->parentWidget()->children()) {
            auto* sibling = qobject_cast<QWidget*>(child);
            if (sibling == widget) {
                above = true;
                continue;
            }
            if (!above || !sibling || !sibling->isVisible() || sibling->isWindow())
                continue;
            // Эффекты могут выходить за rect и игнорировать mask. В этом случае
            // оставляем штатный безопасный путь Qt.
            if (sibling->graphicsEffect())
                return {};
            const auto mask = sibling->mask();
            free -=
                (mask.isEmpty() ? QRegion(sibling->rect()) : mask)
                    .translated(sibling->pos() - viewport->mapTo(widget->parentWidget(), QPoint()));
        }
    }
    QRect largest;
    for (const auto& rect : free)
        if (qint64(rect.width()) * rect.height() > qint64(largest.width()) * largest.height())
            largest = rect;
    return largest;
}

// Один экземпляр на жест. Значок остаётся на месте, пока под ним движется текст.
class EditorAutoScroll final : public QWidget {
  public:
    static bool canScroll(const QScrollBar* bar) { return bar->maximum() > bar->minimum(); }

    EditorAutoScroll(TextEditor& editor, const QPoint& origin)
        : QWidget(&editor), editor_(editor), origin_(origin) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFixedSize(32, 32);
        move(editor.viewport()->mapTo(&editor, origin) - QPoint(16, 16));
        show();
        timer_.setTimerType(Qt::PreciseTimer);
        connect(&timer_, &QTimer::timeout, this, [this] { advance(); });
        connect(&editor_, &QTextEdit::textChanged, this, &EditorAutoScroll::stop);
        editor.viewport()->grabMouse(Qt::ArrowCursor);
        // Перехватываем отмену до обработки сочетаний окна и плавной прокрутки колеса.
        qApp->installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (!watched->isWidgetType())
            return false;
        switch (event->type()) {
        case QEvent::MouseMove:
            if (watched == editor_.viewport()) {
                updateSpeed(static_cast<QMouseEvent*>(event)->position() - origin_);
                return true;
            }
            break;
        case QEvent::MouseButtonRelease:
            if (static_cast<QMouseEvent*>(event)->button() == Qt::MiddleButton) {
                if (dragged_)
                    stop();
                return true;
            }
            break;
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
            stop();
            return true;
        case QEvent::ShortcutOverride:
            if (static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
                event->accept();
                return true;
            }
            stop();
            break;
        case QEvent::KeyPress:
            stop();
            return static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape;
        case QEvent::Wheel:
        case QEvent::WindowDeactivate:
            stop();
            break;
        case QEvent::Hide:
        case QEvent::FocusOut:
        case QEvent::UngrabMouse:
            if (watched == &editor_ || watched == editor_.viewport())
                stop();
            break;
        default:
            break;
        }
        return false;
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(16, 16);
        const QColor ink = editor_.palette().color(QPalette::Text);
        painter.setPen(QPen(ink, 1));
        painter.setBrush(editor_.palette().brush(QPalette::Base));
        painter.drawEllipse(QPointF(), 13.5, 13.5);
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink);
        painter.drawEllipse(QPointF(), 2, 2);
        const QPolygonF arrow{{0, -11}, {-3.5, -6}, {3.5, -6}};
        for (int i = 0; i < 4; ++i) {
            if (canScroll(i % 2 == 0 ? editor_.verticalScrollBar() : editor_.horizontalScrollBar()))
                painter.drawPolygon(arrow);
            painter.rotate(90);
        }
    }

  private:
    void stop() {
        qApp->removeEventFilter(this);
        disconnect(&editor_, nullptr, this, nullptr);
        timer_.stop();
        if (QWidget::mouseGrabber() == editor_.viewport())
            editor_.viewport()->releaseMouse();
        hide();
        deleteLater();
    }

    // Скорость в логических пикселях в секунду. У центра оставляем неподвижную зону.
    static constexpr int kDeadZone = 8;
    static qreal speed(qreal distance, const QScrollBar* bar) {
        const qreal offset = std::abs(distance) - kDeadZone;
        if (offset <= 0 || !canScroll(bar) ||
            (distance < 0 ? bar->value() == bar->minimum() : bar->value() == bar->maximum()))
            return 0;
        return std::copysign(std::min(4000.0, offset * (3 + offset * 0.06)), distance);
    }

    void updateSpeed(const QPointF& delta) {
        delta_ = delta;
        // Отпускание после движения завершает жест даже у края документа.
        if (std::abs(delta.x()) > kDeadZone || std::abs(delta.y()) > kDeadZone)
            dragged_ = true;
        if (scrollVelocity().isNull()) {
            timer_.stop();
            remainder_ = {};
        } else if (!timer_.isActive()) {
            clock_.start();
            timer_.start(16);
        }
    }

    QPointF scrollVelocity() const {
        return {speed(editor_.isRightToLeft() ? -delta_.x() : delta_.x(),
                      editor_.horizontalScrollBar()),
                speed(delta_.y(), editor_.verticalScrollBar())};
    }

    void advance() {
        const QPointF velocity = scrollVelocity();
        if (velocity.isNull()) {
            timer_.stop();
            return;
        }
        // Сохраняем доли пикселя при медленном движении и ограничиваем скачок после задержки.
        remainder_ += velocity * (std::min<qint64>(clock_.restart(), 50) / 1000.0);
        const QPoint step = remainder_.toPoint();
        remainder_ -= step;
        auto* x = editor_.horizontalScrollBar();
        auto* y = editor_.verticalScrollBar();
        x->setValue(x->value() + step.x());
        y->setValue(y->value() + step.y());
    }

    TextEditor& editor_;
    const QPoint origin_;
    QTimer timer_;
    QElapsedTimer clock_;
    QPointF delta_;
    QPointF remainder_;
    bool dragged_ = false;
};

} // namespace

// Форматы Qt применяются только к отображению текста и обновляются по изменённым блокам.
class SearchResultHighlighter final : public QSyntaxHighlighter {
  public:
    explicit SearchResultHighlighter(QTextDocument* document) : QSyntaxHighlighter(document) {
        setObjectName(QStringLiteral("searchResultHighlighter"));
        format_.setBackground(QColor(QStringLiteral("#ffeb3b")));
        format_.setForeground(QColor(QStringLiteral("#0b0b0b")));
    }

    void setQuery(const QString& text, const bool caseSensitive, const bool wholeWords) {
        if (query_ == text && caseSensitive_ == caseSensitive && wholeWords_ == wholeWords) {
            return;
        }
        query_ = text;
        normalizeSpaces_ = text.contains(u' ') || text.contains(QChar::Nbsp);
        caseSensitive_ = caseSensitive;
        wholeWords_ = wholeWords;
        // Qt 6.8 запрашивает разметку отдельно для каждого подсвеченного абзаца.
        // При редких совпадениях оставляем локальную разметку, при массовых
        // выполняем одну общую после синхронного прохода rehighlight().
        blocksUntilBatch_ = document()->isLayoutEnabled() ? 16 : -1;
        rehighlight();
        const bool resumeLayout = blocksUntilBatch_ == 0;
        blocksUntilBatch_ = -1;
        if (resumeLayout)
            document()->setLayoutEnabled(true);
    }

  protected:
    void highlightBlock(const QString& block) override {
        if (query_.isEmpty()) {
            return;
        }
        // Как QTextDocument::find в Qt 6.8: в тексте NBSP считается пробелом,
        // а границу слова определяют только соседние буквы и цифры.
        QString text = block;
        if (normalizeSpaces_)
            text.replace(QChar::Nbsp, u' ');
        const Qt::CaseSensitivity sensitivity =
            caseSensitive_ ? Qt::CaseSensitive : Qt::CaseInsensitive;
        int from = 0;
        bool highlighted = false;
        while (true) {
            const int match = text.indexOf(query_, from, sensitivity);
            if (match < 0) {
                break;
            }
            const int end = match + query_.size();
            if (wholeWords_ && ((match > 0 && text.at(match - 1).isLetterOrNumber()) ||
                                (end < text.size() && text.at(end).isLetterOrNumber()))) {
                from = end + 1;
                continue;
            }
            setFormat(match, query_.size(), format_);
            highlighted = true;
            from = end;
        }
        if (highlighted && blocksUntilBatch_ > 0 && --blocksUntilBatch_ == 0)
            document()->setLayoutEnabled(false);
    }

  private:
    QTextCharFormat format_;
    int blocksUntilBatch_ = -1;
    QString query_;
    bool normalizeSpaces_ = false;
    bool caseSensitive_ = false;
    bool wholeWords_ = false;
};

class LineNumberArea final : public QWidget {
  public:
    explicit LineNumberArea(TextEditor* editor) : QWidget(editor), editor_(editor) {
        setAttribute(Qt::WA_OpaquePaintEvent);
    }

    [[nodiscard]] QSize sizeHint() const override { return {editor_->lineNumberAreaWidth(), 0}; }

  protected:
    void paintEvent(QPaintEvent* event) override { editor_->paintLineNumberArea(event); }

  private:
    TextEditor* editor_;
};

class EditorCornerOverlay final : public QWidget {
  public:
    EditorCornerOverlay(TextEditor* editor, QWidget* parent) : QWidget(parent), editor_(editor) {
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    void updateCornerMask() {
        const qreal radius = cornerRadius(*qApp, CornerRadiusRole::Editor);
        // Прозрачный центр не участвует в перерисовке при прокрутке документа.
        const EditorShadowSettings shadow = editorShadowSettings(*qApp);
        const int sideWidth = !editor_->lineNumbersVisible() && shadow.enabled &&
                                      shadow.intensity > 0 && shadow.color.alpha() > 0
                                  ? shadow.width
                                  : 0;
        const int paintBandWidth = std::max(qCeil(radius) + 1, sideWidth);
        if (width() <= paintBandWidth * 2 || height() <= paintBandWidth * 2) {
            clearMask();
            update();
            return;
        }
        // На прямых участках сверху и снизу нужен только запас на сглаживание.
        // Боковые поля подсветки не должны перекрывать прокручиваемую колонку номеров.
        const int leading = editor_->lineNumbersVisible() ? 0 : sideWidth;
        const int trailing = std::min(paintBandWidth, kTextRightPadding);
        const int left = editor_->isRightToLeft() ? trailing : leading;
        const int right = editor_->isRightToLeft() ? leading : trailing;
        QRegion edgeRegion(rect());
        edgeRegion -= rect().adjusted(paintBandWidth, 1, -paintBandWidth, -1);
        edgeRegion -= rect().adjusted(left, paintBandWidth, -right, -paintBandWidth);
        if (mask() != edgeRegion)
            setMask(edgeRegion);
        update();
    }

  protected:
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        updateCornerMask();
    }

    void paintEvent(QPaintEvent* event) override {
        if (!editor_) {
            return;
        }

        if (rect().isEmpty()) {
            return;
        }

        const qreal radius = cornerRadius(*qApp, CornerRadiusRole::Editor);
        const int inset = qCeil(radius) + 1;
        const auto dirty = event->region();
        const bool corners =
            !(dirty - rect().adjusted(inset, 0, -inset, 0) - rect().adjusted(0, inset, 0, -inset))
                 .isEmpty();
        const bool margins =
            editor_->currentLineHighlightEnabled() &&
            (!editor_->lineNumbersVisible() || !editor_->verticalScrollBar()->isVisible()) &&
            !editor_->textCursor().hasSelection();
        if (!corners && !margins)
            return;
        QPainterPath roundedFrame;
        roundedFrame.addRoundedRect(QRectF(0, 0, width(), height()), radius, radius);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (margins) {
            const QRectF viewportLine = editor_->currentVisualLineRect();
            if (!viewportLine.isEmpty()) {
                const qreal lineTop = editor_->viewport()->geometry().top() + viewportLine.top();
                const QRect viewportGeometry = editor_->viewport()->geometry();
                const bool rtl = editor_->isRightToLeft();
                const bool noNumbers = !editor_->lineNumbersVisible();
                const bool noScrollBar = !editor_->verticalScrollBar()->isVisible();

                painter.save();
                painter.setClipPath(roundedFrame);
                if (rtl ? noScrollBar : noNumbers) {
                    painter.fillRect(
                        QRectF(0.0, lineTop, viewportGeometry.left(), viewportLine.height()),
                        currentLineHighlightColor());
                }
                if (rtl ? noNumbers : noScrollBar) {
                    const qreal rightStart = viewportGeometry.right() + 1.0;
                    painter.fillRect(
                        QRectF(rightStart, lineTop, width() - rightStart, viewportLine.height()),
                        currentLineHighlightColor());
                }
                painter.restore();
            }
        }

        if (!corners)
            return;
        QPainterPath roundedCornerCutouts;
        roundedCornerCutouts.setFillRule(Qt::OddEvenFill);
        roundedCornerCutouts.addRect(QRectF(0, 0, width(), height()));
        roundedCornerCutouts.addPath(roundedFrame);
        painter.save();
        painter.setClipRect(QRect(0, 0, width(), height() / 2));
        painter.fillPath(roundedCornerCutouts, editor_->topCornerBackgroundColor());
        painter.restore();
        painter.setClipRect(QRect(0, height() / 2, width(), height() - height() / 2));
        painter.fillPath(roundedCornerCutouts, editor_->bottomCornerBackgroundColor());
        painter.setClipping(false);
    }

  private:
    QPointer<TextEditor> editor_;
};

TextEditor::TextEditor(QWidget* parent) : QTextEdit(parent) {
    setObjectName(QStringLiteral("textEditor"));
    // В обычном SDK это свойство не влияет на штатную разметку QTextEdit.
    document()->setProperty("_notex_incremental_layout", true);
    setAcceptRichText(false);
    setCursorWidth(2);
    setAutoFormatting(QTextEdit::AutoNone);
    setFrameShape(QFrame::NoFrame);
    // Стандартное поле документа добавляет 4 px между колонкой номеров и текстом.
    // Оставляем его с остальных трёх сторон через рамку документа.
    const qreal defaultDocumentMargin = document()->documentMargin();
    document()->setDocumentMargin(0);
    QTextFrameFormat documentFrame = document()->rootFrame()->frameFormat();
    documentFrame.setLeftMargin(0);
    documentFrame.setTopMargin(defaultDocumentMargin);
    documentFrame.setRightMargin(defaultDocumentMargin);
    documentFrame.setBottomMargin(defaultDocumentMargin);
    document()->rootFrame()->setFrameFormat(documentFrame);
    installSmoothScroll(*this, QStringLiteral("editor"));
    cornerWidget()->setObjectName(QStringLiteral("editorScrollBarCorner"));
    setProperty("notexCornerRadius", cornerRadius(*qApp, CornerRadiusRole::Editor));
    setProperty("notexTextHorizontalPadding", kTextHorizontalPadding);
    setProperty("notexTextRightPadding", kTextRightPadding);
    setProperty("notexTextTopPadding", kTextTopPadding);
    setProperty("notexTextBottomPadding", kTextBottomPadding);

    lineNumberArea_ = new LineNumberArea(this);
    lineNumberArea_->setObjectName(QStringLiteral("lineNumberArea"));
    lineNumberArea_->setFont(font());
    lineNumberFont_ = lineNumberArea_->font();
    lineNumberTextColor_ = QColor(110, 110, 110);
    lineNumberArea_->setBackgroundRole(QPalette::Base);
    lineNumberArea_->setAutoFillBackground(true);
    lineNumberArea_->setProperty("notexBaselineOffset", kLineNumberBaselineOffset);
    lineNumberArea_->setProperty("notexHorizontalPadding", kLineNumberHorizontalPadding);
    lineNumberArea_->setProperty("notexRightAlignmentCorrection",
                                 kLineNumberRightAlignmentCorrection);
    lineNumberArea_->setProperty("notexRightAligned", true);

    cornerOverlay_ = new EditorCornerOverlay(this, parentWidget());
    cornerOverlay_->setObjectName(QStringLiteral("editorCornerOverlay"));
    cornerOverlay_->setProperty("notexPartOfEditorGeometry", true);
    // Накладка является соседом редактора, а у самостоятельного редактора —
    // отдельным окном. В обоих случаях её срок жизни ограничен редактором.
    connect(this, &QObject::destroyed, cornerOverlay_, [overlay = cornerOverlay_] {
        overlay->hide();
        overlay->deleteLater();
    });

    connect(document(), &QTextDocument::blockCountChanged, this,
            &TextEditor::updateLineNumberAreaWidth);
    connect(document()->documentLayout(), &QAbstractTextDocumentLayout::update, this,
            [this](const QRectF& rect) {
                if (!lineNumbersVisible_)
                    return;
                // После разметки известна и нижняя граница изменения. Если строки
                // сдвинулись, Qt расширит прямоугольник до конца документа.
                const QRectF strip(0, rect.top() - verticalScrollBar()->value() - 1,
                                   lineNumberArea_->width(), rect.height() + 2);
                const auto visible = strip.intersected(lineNumberArea_->rect());
                if (!visible.isEmpty())
                    lineNumberArea_->update(visible.toAlignedRect());
            });
    connect(&caretBlinkTimer_, &QTimer::timeout, this, [this] {
        caretVisible_ = !caretVisible_;
        updateCaret();
    });
    connect(QGuiApplication::styleHints(), &QStyleHints::cursorFlashTimeChanged, this,
            &TextEditor::restartCaretBlink);
    connect(this, &QTextEdit::cursorPositionChanged, this, [this] {
        caretVisible_ = true;
        if (currentLineHighlightEnabled_ && !textCursor().hasSelection())
            updateCurrentLineHighlight();
    });
    connect(this, &QTextEdit::copyAvailable, this, [this] {
        restartCaretBlink();
        if (currentLineHighlightEnabled_)
            updateCurrentLineHighlight();
    });
    new QShortcut(
        QKeySequence(Qt::CTRL | Qt::Key_R), this, [this] { setTextDirection(Qt::RightToLeft); },
        Qt::WidgetShortcut);
    new QShortcut(
        QKeySequence(Qt::CTRL | Qt::Key_L), this, [this] { setTextDirection(Qt::LeftToRight); },
        Qt::WidgetShortcut);
    verticalScrollBar()->installEventFilter(this);
    horizontalScrollBar()->installEventFilter(this);
    updateLineNumberAreaWidth();
    applyAppearanceSettings();
    updateCurrentLineHighlight();
    updateEditorOverlayGeometry();
    cornerOverlay_->setVisible(isVisible());
}

void TextEditor::setTextDirection(Qt::LayoutDirection direction) {
    auto options = document()->defaultTextOption();
    if (options.textDirection() == direction) {
        return;
    }

    const bool cursorWasVisible = viewport()->rect().intersects(cursorRect());
    // Направление задаёт разметку всех абзацев без записи форматов в историю отмены.
    options.setTextDirection(direction);
    document()->setDefaultTextOption(options);
    setLayoutDirection(direction);
    updateViewportPadding();
    if (lineWrapMode() == QTextEdit::NoWrap) {
        // Qt может оставить нулевую ширину страницы от прежней разметки без переноса.
        setLineWrapColumnOrWidth(lineWrapColumnOrWidth());
    }
    horizontalScrollBar()->setValue(0);
    if (cursorWasVisible) {
        ensureCursorVisible();
    }
    restartCaretBlink();
    updateCurrentLineHighlight();
}

Qt::LayoutDirection TextEditor::textDirection() const {
    return document()->defaultTextOption().textDirection();
}

void TextEditor::updateEditorStyleSheet() {
    // Полосы имеют собственный QSS из installRoundedScrollBars. Его копия
    // на каждом редакторе повторно разбиралась и наследовалась всеми дочерними виджетами.
    const QString rules =
        QStringLiteral("#textEditor { background: %1; border: none; }")
            .arg(appearanceColor(*qApp, AppearanceColorRole::EditorBackground).name());
    if (styleSheet() != rules) {
        setStyleSheet(rules);
    }
    refreshRoundedScrollBars(*this);
}

void TextEditor::applyCornerRadiusSettings() {
    const qreal radius = cornerRadius(*qApp, CornerRadiusRole::Editor);
    if (qFuzzyCompare(property("notexCornerRadius").toReal() + 1.0, radius + 1.0)) {
        return;
    }
    setProperty("notexCornerRadius", radius);
    applyAppearanceSettings();
}

void TextEditor::applyThemeAppearance(const QColor& text, const QColor& lineNumbers) {
    textColor_ = text;
    lineNumberTextColor_ = lineNumbers;
    applyAppearanceSettings();
}

void TextEditor::applyAppearanceSettings() {
    updateEditorStyleSheet();
    QPalette editorPalette = palette();
    const QColor background = appearanceColor(*qApp, AppearanceColorRole::EditorBackground);
    const QColor selection = appearanceColor(*qApp, AppearanceColorRole::EditorSelection);
    editorPalette.setColor(QPalette::Base, background);
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        editorPalette.setColor(group, QPalette::Text, textColor_);
        editorPalette.setColor(group, QPalette::Highlight, selection);
        editorPalette.setColor(group, QPalette::HighlightedText,
                               qApp->palette().color(group, QPalette::HighlightedText));
    }
    setPalette(editorPalette);
    // QSS фона редактора отключает штатную заливку viewport. При непрозрачном
    // фоне возвращаем её: Qt может переносить готовый текст при прокрутке,
    // вместо повторной отрисовки всего окна на каждом кадре.
    viewport()->setAutoFillBackground(background.alpha() == 255);
    QPalette numberPalette = lineNumberArea_->palette();
    numberPalette.setColor(QPalette::Base, background);
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        numberPalette.setColor(group, QPalette::PlaceholderText, lineNumberTextColor_);
    }
    lineNumberArea_->setPalette(numberPalette);
    lineNumberArea_->setFont(lineNumberFont_);
    auto* corner = cornerWidget();
    QPalette cornerPalette = corner->palette();
    cornerPalette.setColor(QPalette::Base,
                           appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarTrack));
    corner->setPalette(cornerPalette);
    verticalScrollBar()->setAttribute(Qt::WA_OpaquePaintEvent);
    horizontalScrollBar()->setAttribute(Qt::WA_OpaquePaintEvent);
    verticalScrollBar()->update();
    horizontalScrollBar()->update();
    corner->update();
    lineNumberArea_->update();
    updateViewportPadding();
    updateCurrentLineHighlight();
    viewport()->update();
    cornerOverlay_->updateCornerMask();
}

QColor TextEditor::topCornerBackgroundColor() const {
    return topCornerBackgroundColor_.isValid()
               ? topCornerBackgroundColor_
               : appearanceColor(*qApp, AppearanceColorRole::CommandBarBackground);
}

QColor TextEditor::bottomCornerBackgroundColor() const {
    return bottomCornerBackgroundColor_.isValid()
               ? bottomCornerBackgroundColor_
               : appearanceColor(*qApp, AppearanceColorRole::StatusBarBackground);
}

void TextEditor::setCornerBackgroundColors(const QColor& top, const QColor& bottom) {
    if (topCornerBackgroundColor_ == top && bottomCornerBackgroundColor_ == bottom) {
        return;
    }
    topCornerBackgroundColor_ = top;
    bottomCornerBackgroundColor_ = bottom;
    if (cornerOverlay_) {
        cornerOverlay_->update();
    }
    update();
}

void TextEditor::setLineNumbersVisible(const bool visible) {
    if (lineNumbersVisible_ == visible) {
        return;
    }
    if (!isVisible())
        document()->setLayoutEnabled(false);

    lineNumbersVisible_ = visible;
    lineNumberArea_->setVisible(visible);
    updateLineNumberAreaWidth();
    cornerOverlay_->updateCornerMask();
}

bool TextEditor::lineNumbersVisible() const noexcept { return lineNumbersVisible_; }

void TextEditor::setLineNumberAppearance(const QFont& font, const QColor& color) {
    if (lineNumberFont_ == font && lineNumberTextColor_ == color)
        return;
    if (!isVisible() && lineNumberFont_ != font)
        document()->setLayoutEnabled(false);
    lineNumberFont_ = font;
    lineNumberTextColor_ = color;
    lineNumberArea_->setFont(font);
    QPalette numberPalette = lineNumberArea_->palette();
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        numberPalette.setColor(group, QPalette::PlaceholderText, color);
    }
    lineNumberArea_->setPalette(numberPalette);
    updateLineNumberAreaWidth();
    lineNumberArea_->update();
}

void TextEditor::setTextColor(const QColor& color) {
    if (textColor_ == color)
        return;
    textColor_ = color;
    QPalette editorPalette = palette();
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        editorPalette.setColor(group, QPalette::Text, color);
    }
    setPalette(editorPalette);
}

void TextEditor::setCurrentLineHighlightEnabled(const bool enabled) {
    if (currentLineHighlightEnabled_ == enabled) {
        return;
    }

    currentLineHighlightEnabled_ = enabled;
    updateCurrentLineHighlight();
}

bool TextEditor::currentLineHighlightEnabled() const noexcept {
    return currentLineHighlightEnabled_;
}

void TextEditor::setSearchHighlights(const QString& text, const bool caseSensitive,
                                     const bool wholeWords) {
    if (text.isEmpty()) {
        clearSearchHighlights();
        return;
    }
    if (!searchHighlighter_)
        searchHighlighter_ = new SearchResultHighlighter(document());
    searchHighlighter_->setQuery(text, caseSensitive, wholeWords);
}

void TextEditor::clearSearchHighlights() {
    // Даже пустой QSyntaxHighlighter обходит все строки при загрузке и правках,
    // создаёт QTextLayout и вызывает уведомления об изменении документа.
    if (searchHighlighter_) {
        searchHighlighter_->setDocument(nullptr);
        searchHighlighter_->deleteLater();
    }
    searchHighlighter_ = nullptr;
}

void TextEditor::setInteractiveResizeActive(const bool active) {
    interactiveResizeActive_ = active;
}

void TextEditor::changeEvent(QEvent* event) {
    QTextEdit::changeEvent(event);
    if (event->type() == QEvent::PaletteChange) {
        updateCurrentLineHighlight();
    }
    if (event->type() == QEvent::LayoutDirectionChange && cornerOverlay_)
        cornerOverlay_->updateCornerMask();
    if (event->type() == QEvent::ReadOnlyChange || event->type() == QEvent::EnabledChange)
        restartCaretBlink();
}

bool TextEditor::eventFilter(QObject* watched, QEvent* event) {
    if ((watched == verticalScrollBar() || watched == horizontalScrollBar()) &&
        (event->type() == QEvent::Show || event->type() == QEvent::Hide)) {
        // Qt обновляет геометрию полосы в ходе этого события. Отступы меняем после его завершения.
        if (!paddingUpdatePending_) {
            paddingUpdatePending_ = true;
            QTimer::singleShot(0, this, [this] {
                paddingUpdatePending_ = false;
                updateViewportPadding();
            });
        }
    }
    return QTextEdit::eventFilter(watched, event);
}

void TextEditor::copy() {
    if (!documentSettings(*qApp).smartCopy) {
        QTextEdit::copy();
        return;
    }
    const auto cursor = textCursor();
    if (!cursor.hasSelection())
        return;

    // Для простого текста не создаём QTextDocumentFragment со вторым документом.
    // Сохраняем преобразования разделителей и пробелов QTextDocument::toPlainText.
    auto text = cursor.selectedText();
    for (auto& ch : text) {
        if (ch == QChar::ParagraphSeparator || ch == QChar::LineSeparator ||
            ch.unicode() == 0xfdd0 || ch.unicode() == 0xfdd1)
            ch = u'\n';
        else if (ch == QChar::Nbsp)
            ch = u' ';
    }
    QApplication::clipboard()->setText(std::move(text).trimmed());
}

void TextEditor::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Direction_L || event->key() == Qt::Key_Direction_R) {
        setTextDirection(event->key() == Qt::Key_Direction_R ? Qt::RightToLeft : Qt::LeftToRight);
        event->accept();
        return;
    }
    if (event->matches(QKeySequence::Copy)) {
        copy();
        event->accept();
        return;
    }
    if (!isReadOnly() && event->key() == Qt::Key_Tab && event->modifiers() == Qt::NoModifier) {
        const int spaces = documentSettings(*qApp).tabSpaces;
        if (spaces > 0) {
            auto cursor = textCursor();
            cursor.insertText(QString(spaces, QLatin1Char(' ')));
            setTextCursor(cursor);
            caretVisible_ = true;
            updateCaret();
            event->accept();
            return;
        }
    }
    const Qt::KeyboardModifiers textCommandModifiers =
        Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
    if (event->key() == Qt::Key_Insert &&
        (event->modifiers() & textCommandModifiers) == Qt::NoModifier) {
        const bool overwrite = !overwriteMode();
        setOverwriteMode(overwrite);
        restartCaretBlink();
        emit overwriteModeChanged(overwrite);
        event->accept();
        return;
    }

    // Для длинного абзаца сохраняем глифы между разметкой при вводе,
    // вычислением позиции каретки и ближайшим draw(). После него Qt снова
    // освобождает память. Не удерживаем кеш у пройденных при навигации строк.
    const auto block = textCursor().block();
    const bool cacheLine =
        block.length() >= 4096 && !textCursor().hasSelection() &&
        !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) &&
        ((event->text().size() == 1 && event->text().front().isPrint()) ||
         (event->key() == Qt::Key_Backspace && !textCursor().atBlockStart()) ||
         (event->key() == Qt::Key_Delete && !textCursor().atBlockEnd())) &&
        !block.layout()->cacheEnabled();
    if (cacheLine)
        block.layout()->setCacheEnabled(true);
    QTextEdit::keyPressEvent(event);
    if (event->isAccepted()) {
        caretVisible_ = true;
        updateCaret();
    }
    if (cacheLine && block == textCursor().block())
        block.layout()->setCacheEnabled(false);
}

void TextEditor::paintEvent(QPaintEvent* event) {
    const QTextCursor cursor = textCursor();
    const bool highlight = currentLineHighlightEnabled_ && !cursor.hasSelection();
    const auto lineRect = highlight ? currentVisualLineRect() : QRectF{};
    if (highlight) {
        QPainter background(viewport());
        background.fillRect(lineRect, currentLineHighlightColor());
    }
    const QTextLayout* layout = cursor.block().layout();
    // Композицию IME, перетаскивание и блочный курсор режима замены продолжает рисовать Qt.
    if (dragCursorActive_ || (layout && !layout->preeditAreaText().isEmpty()) ||
        (overwriteMode() && !cursor.hasSelection()) ||
        (document()->isEmpty() && !placeholderText().isEmpty())) {
        QTextEdit::paintEvent(event);
        return;
    }
    // В NoWrap QTextEdit расширяет рамку до ширины viewport. Это важно
    // для выделенного перевода строки после самого длинного абзаца.
    QRegion dirty = event->region();
    const bool nativeSelection = cursor.hasSelection() && lineWrapMode() == NoWrap;
    if (nativeSelection) {
        QTextEdit::paintEvent(event);
        const QRect caret = cursorRect();
        dirty &= caret.adjusted(-4, -1, 6, 1).united(caretPaintRect(caret));
        if (dirty.isEmpty())
            return;
    }
    // При вводе рисуем текст той же разметкой Qt сразу без штатной каретки. Повторный
    // draw даже для узкой полоски снова формирует глифы всей длинной строки.
    QPainter painter(viewport());
    if (nativeSelection) {
        painter.setClipRegion(dirty);
        painter.fillRect(dirty.boundingRect(),
                         appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
    }
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette = palette();
    for (const auto& extra : extraSelections()) {
        context.selections.append({extra.cursor, extra.format});
    }
    if (cursor.hasSelection()) {
        QAbstractTextDocumentLayout::Selection selection;
        selection.cursor = cursor;
        const auto group = hasFocus() ? QPalette::Active : QPalette::Inactive;
        selection.format.setBackground(palette().brush(group, QPalette::Highlight));
        selection.format.setForeground(palette().brush(group, QPalette::HighlightedText));
        if (style()->styleHint(QStyle::SH_RichText_FullWidthSelection, nullptr, this)) {
            selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        }
        context.selections.append(selection);
    }
    // draw() освобождает глифы. Получаем координаты каретки, пока ими
    // ещё может воспользоваться и отрисовка текста.
    QRect caret;
    if (caretVisible_ && cursorWidth() > 0 && hasFocus() && isEnabled() && !isReadOnly() &&
        !cursor.hasSelection())
        caret = caretPaintRect(cursorRect());
    const int horizontalOffset =
        isRightToLeft() ? horizontalScrollBar()->maximum() - horizontalScrollBar()->value()
                        : horizontalScrollBar()->value();
    const QPoint offset(horizontalOffset, verticalScrollBar()->value());
    painter.save();
    painter.translate(-offset);
    context.clip = dirty.boundingRect().translated(offset);
    document()->documentLayout()->draw(&painter, context);
    painter.restore();
    if (!caret.isEmpty() && event->region().intersects(caret)) {
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(appearanceColor(*qApp, AppearanceColorRole::EditorCaret));
        // Дробный масштаб оставляет полупрозрачную кромку за пределами обновляемой строки.
        // Рисуем каретку только на целых физических рядах пикселей внутри её прямоугольника.
        const QTransform toDevice = painter.deviceTransform();
        QRectF alignedCaret = toDevice.mapRect(QRectF(caret));
        alignedCaret.setTop(std::ceil(alignedCaret.top()));
        alignedCaret.setBottom(std::floor(alignedCaret.bottom()));
        painter.drawRoundedRect(toDevice.inverted().mapRect(alignedCaret), 1.0, 1.0);
    }
}

QRect TextEditor::caretPaintRect(QRect caret) const {
    const int right = viewport()->rect().right();
    // В начале строки RTL позиция вставки может совпадать с правой границей viewport.
    if (isRightToLeft() && caret.left() <= right + 1 && caret.right() > right) {
        caret.moveRight(right);
    }
    return caret;
}

void TextEditor::updateCaret() {
    if (isVisible())
        viewport()->update(caretPaintRect(cursorRect()).adjusted(-2, -1, 3, 1));
}

void TextEditor::restartCaretBlink() {
    caretBlinkTimer_.stop();
    caretVisible_ = hasFocus() && isVisible() && isEnabled() && !isReadOnly() &&
                    !textCursor().hasSelection() && !overwriteMode() && !window()->isMinimized();
    const int flashTime = QGuiApplication::styleHints()->cursorFlashTime();
    if (caretVisible_ && flashTime >= 2) {
        caretBlinkTimer_.start(flashTime / 2);
    }
    updateCaret();
}

void TextEditor::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::MiddleButton && event->modifiers() == Qt::NoModifier &&
        event->buttons() == Qt::MiddleButton &&
        (EditorAutoScroll::canScroll(verticalScrollBar()) ||
         EditorAutoScroll::canScroll(horizontalScrollBar()))) {
        new EditorAutoScroll(*this, event->pos());
        event->accept();
        return;
    }
    QTextEdit::mousePressEvent(event);
    caretVisible_ = true;
    updateCaret();
}

bool TextEditor::viewportEvent(QEvent* event) {
    if (event->type() == QEvent::DragEnter) {
        const auto* mime = static_cast<QDragEnterEvent*>(event)->mimeData();
        if (mime->hasUrls() && mime->urls().value(0).isLocalFile()) {
            // Передаём файл главному окну, иначе QTextEdit вставляет его адрес в текст.
            event->ignore();
            return true;
        }
    }
    if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
        dragCursorActive_ = true;
    }
    const bool handled = QTextEdit::viewportEvent(event);
    if (event->type() == QEvent::DragLeave || event->type() == QEvent::Drop) {
        dragCursorActive_ = false;
        viewport()->update();
    }
    return handled;
}

void TextEditor::focusInEvent(QFocusEvent* event) {
    QTextEdit::focusInEvent(event);
    restartCaretBlink();
}

void TextEditor::focusOutEvent(QFocusEvent* event) {
    QTextEdit::focusOutEvent(event);
    restartCaretBlink();
}

void TextEditor::hideEvent(QHideEvent* event) {
    QTextEdit::hideEvent(event);
    caretBlinkTimer_.stop();
    caretVisible_ = false;
}

void TextEditor::resizeEvent(QResizeEvent* event) {
    // QTextEdit рассчитывает перенос для текущей ширины до отрисовки кадра. Без переноса
    // Qt сам обновляет полосы по уже размеченной части текста, не обходя весь документ.
    QTextEdit::resizeEvent(event);
    if (interactiveResizeActive_ && !updatingViewportPadding_) {
        // Появление полосы может изменить отступ и вызвать вложенный resizeEvent.
        const QScopedValueRollback<bool> guard(updatingViewportPadding_, true);
        updateViewportPadding();
    } else {
        updateLineNumberAreaGeometry();
    }
    lineNumberArea_->update();
    updateEditorOverlayGeometry();
}

void TextEditor::scrollContentsBy(const int dx, const int dy) {
    const auto scrollRect =
        viewport()->autoFillBackground() ? unobscuredScrollRect(viewport()) : QRect{};
    if (scrollRect.isEmpty()) {
        QTextEdit::scrollContentsBy(dx, dy);
    } else {
        viewport()->scroll(isRightToLeft() ? -dx : dx, dy, scrollRect);
        viewport()->update(QRegion(viewport()->rect()) - QRegion(scrollRect));
        QGuiApplication::inputMethod()->update(Qt::ImCursorRectangle | Qt::ImAnchorRectangle);
    }
    if (dy != 0 && cornerOverlay_ && currentLineHighlightEnabled_) {
        cornerOverlay_->update();
    }
    if (!lineNumbersVisible_ || dy == 0) {
        return;
    }

    const auto gutter = unobscuredScrollRect(lineNumberArea_);
    if (std::abs(dy) >= gutter.height()) {
        lineNumberArea_->update();
        return;
    }
    lineNumberArea_->scroll(0, dy, gutter);
    lineNumberArea_->update(QRegion(lineNumberArea_->rect()) - gutter);
}

void TextEditor::showEvent(QShowEvent* event) {
    // Шрифт и перенос скрытой вкладки уже имеют итоговые значения. Пока она
    // скрыта (в том числе выбором шрифта), Qt не переразмечает её на каждый шаг.
    document()->setLayoutEnabled(true);
    QTextEdit::showEvent(event);
    restartCaretBlink();
    // Qt может переполировать дочерние виджеты при первом показе вкладки.
    applyAppearanceSettings();
    updateLineNumberAreaGeometry();
    updateEditorOverlayGeometry();
    cornerOverlay_->show();
    cornerOverlay_->raise();
}

int TextEditor::lineNumberAreaWidth() const {
    if (!lineNumbersVisible_) {
        return 0;
    }

    int digits = 1;
    int maximumLine = std::max(1, document()->blockCount());
    while (maximumLine >= 10) {
        maximumLine /= 10;
        ++digits;
    }

    return kLineNumberHorizontalPadding +
           lineNumberArea_->fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
}

void TextEditor::updateLineNumberAreaGeometry() {
    const QRect contents = contentsRect();
    const QRect viewportRect = viewport()->geometry();
    const QRect gutter(contents.left(), viewportRect.top(), lineNumberAreaWidth(),
                       viewportRect.height());
    const QRect bounds = QStyle::visualRect(layoutDirection(), contents, gutter);
    if (lineNumberArea_->geometry() != bounds)
        lineNumberArea_->setGeometry(bounds);
}

void TextEditor::updateLineNumberAreaWidth() { updateViewportPadding(); }

void TextEditor::updateViewportPadding() {
    const EditorShadowSettings shadow = editorShadowSettings(*qApp);
    const int shadowWidth =
        !lineNumbersVisible_ && shadow.enabled && shadow.intensity > 0 && shadow.color.alpha() > 0
            ? shadow.width
            : 0;
    const int leading = lineNumberAreaWidth() + kTextHorizontalPadding + shadowWidth;
    const int trailing = verticalScrollBar()->isVisible() ? 0 : kTextRightPadding;
    const bool rtl = isRightToLeft();
    const QMargins margins(rtl ? trailing : leading, kTextTopPadding, rtl ? leading : trailing,
                           horizontalScrollBar()->isVisible() ? 0 : kTextBottomPadding);
    if (viewportMargins() != margins) {
        setViewportMargins(margins);
    }
    updateLineNumberAreaGeometry();
    cornerOverlay_->raise();
}

void TextEditor::paintLineNumberArea(QPaintEvent* event) {
    QPainter painter(lineNumberArea_);
    painter.setFont(lineNumberFont_);
    painter.fillRect(event->rect(), appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
    painter.setPen(lineNumberTextColor_);

    QAbstractTextDocumentLayout* layout = document()->documentLayout();
    if (!layout) {
        return;
    }

    const qreal scrollPosition = static_cast<qreal>(verticalScrollBar()->value());
    const qreal documentMargin = document()->documentMargin();
    const int firstPosition = layout->hitTest(
        QPointF(documentMargin, scrollPosition + static_cast<qreal>(event->rect().top())),
        Qt::FuzzyHit);
    QTextBlock block = document()->findBlock(std::max(0, firstPosition));
    if (!block.isValid()) {
        block = document()->begin();
    }
    const auto dirty = event->region();
    while (block.previous().isValid() && layout->blockBoundingRect(block.previous()).bottom() >=
                                             scrollPosition + event->rect().top()) {
        block = block.previous();
    }

    const QTextCursor cursor = textCursor();
    const bool highlightCurrentLine = currentLineHighlightEnabled_ && !cursor.hasSelection();
    const QRectF highlightRect = highlightCurrentLine ? currentVisualLineRect() : QRectF{};
    const int currentNumber = highlightCurrentLine ? cursor.blockNumber() : -1;
    const auto metrics = painter.fontMetrics();
    const qreal right = static_cast<qreal>(lineNumberArea_->width()) -
                        static_cast<qreal>(kLineNumberHorizontalPadding) / 2.0 +
                        kLineNumberRightAlignmentCorrection;
    for (int index = block.blockNumber(); block.isValid(); block = block.next(), ++index) {
        const QRectF blockRect = layout->blockBoundingRect(block).translated(0.0, -scrollPosition);
        if (blockRect.top() > static_cast<qreal>(event->rect().bottom())) {
            break;
        }

        if (block.isVisible() && blockRect.bottom() >= static_cast<qreal>(event->rect().top())) {
            const QTextLayout* textLayout = block.layout();
            if (index == currentNumber) {
                painter.fillRect(QRectF(0.0, highlightRect.top(),
                                        static_cast<qreal>(lineNumberArea_->width()),
                                        highlightRect.height()),
                                 currentLineHighlightColor());
            }

            const QString number = QString::number(index + 1);
            const QTextLine firstLine =
                textLayout && textLayout->lineCount() > 0 ? textLayout->lineAt(0) : QTextLine();
            const qreal baseline =
                firstLine.isValid()
                    ? blockRect.top() + firstLine.y() + firstLine.ascent() +
                          kLineNumberBaselineOffset
                    : blockRect.top() + painter.fontMetrics().ascent() + kLineNumberBaselineOffset;
            if (dirty.rectCount() > 1 &&
                !dirty.intersects(QRect(0, qFloor(baseline) - metrics.height() * 2,
                                        lineNumberArea_->width(), metrics.height() * 4)))
                continue;
            const qreal left = right - static_cast<qreal>(metrics.horizontalAdvance(number));
            painter.drawText(QPointF(left, baseline), number);
        }
    }
}

QRectF TextEditor::currentVisualLineRect() const {
    const QTextCursor cursor = textCursor();
    const QTextBlock block = cursor.block();
    const QTextLayout* layout = block.layout();
    const QTextLine line =
        layout ? layout->lineForTextPosition(cursor.positionInBlock()) : QTextLine();
    if (!line.isValid() || !document()->documentLayout()) {
        return {};
    }

    const qreal top = document()->documentLayout()->blockBoundingRect(block).top() + line.y() -
                      static_cast<qreal>(verticalScrollBar()->value());
    return QRectF(0.0, top, static_cast<qreal>(viewport()->width()), line.height());
}

void TextEditor::updateCurrentLineHighlight() {
    QList<QTextEdit::ExtraSelection> highlights;
    const QTextCursor cursor = textCursor();
    if (currentLineHighlightEnabled_ && !cursor.hasSelection()) {
        QTextEdit::ExtraSelection currentLine;
        currentLine.format.setBackground(currentLineHighlightColor());
        currentLine.format.setProperty(QTextFormat::FullWidthSelection, true);
        currentLine.cursor = cursor;
        currentLine.cursor.clearSelection();
        highlights.append(currentLine);
    }
    setExtraSelections(highlights);
    if (lineNumberArea_) {
        lineNumberArea_->update();
    }
    if (cornerOverlay_) {
        cornerOverlay_->update();
    }
}

void TextEditor::updateEditorOverlayGeometry() {
    if (!cornerOverlay_) {
        return;
    }

    if (cornerOverlay_->geometry() != geometry()) {
        cornerOverlay_->setGeometry(geometry());
    }
}

} // namespace notex::ui
