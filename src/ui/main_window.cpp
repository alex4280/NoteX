#include "ui/main_window.h"

#include "core/legacy_encoding.h"
#include "core/path_identity.h"
#include "ui/document_action_panel.h"
#include "ui/file_name_validation.h"
#include "ui/menu_visibility_settings.h"

#include "ui/appearance_color_settings.h"
#include "ui/application_palette.h"
#include "ui/hover_delay.h"

#include "ui/command_bar.h"
#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/document_tab_bar.h"
#include "ui/document_view.h"
#include "ui/editor_shadow_paint.h"
#include "ui/editor_shadow_settings.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/in_app_message_dialog.h"
#include "ui/input_panel_widgets.h"
#include "ui/logical_pixel_font.h"
#include "ui/logical_pixel_font_editor.h"
#include "ui/rounded_surface_paint.h"
#include "ui/settings_changes.h"
#include "ui/settings_controls.h"
#include "ui/settings_page.h"
#include "ui/status_bar_settings.h"
#include "ui/text_editor.h"
#include "ui/theme_icon.h"
#include "ui/title_bar.h"
#include "ui/title_bar_colors.h"
#include "ui/transient_notification.h"
#include "ui/window_frame_controller.h"

#include "ui/platform/file_dialog.h"
#include <QAbstractButton>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QCursor>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QDynamicPropertyChangeEvent>
#include <QEnterEvent>
#include <QEvent>
#include <QEventLoop>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QIcon>
#include <QImage>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QMoveEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPushButton>
#include <QRegion>
#include <QResizeEvent>
#include <QScopeGuard>
#include <QScreen>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyleOption>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidgetAction>
#include <QWindow>
#include <QtMath>

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <utility>

namespace notex::ui {

namespace {

constexpr int kMinimumZoom = 10;
constexpr int kMaximumZoom = 500;
constexpr int kZoomStep = 10;
constexpr int kZoomMenuWidth = 294;
constexpr int kZoomMenuTopPadding = 8;
constexpr int kZoomSliderBottomPadding = 3;
constexpr int kZoomValuesBottomPadding = 7;
constexpr int kDefaultEditorFontPixelSize = 16;
constexpr int kStatusBarHeight = 31;
constexpr int kStatusHighlightHeight = 21;
constexpr int kStatusVerticalMargin = 5;
constexpr int kStatusTextVerticalMargin = 11;
constexpr int kStatusContentVerticalOffset = 0;
constexpr int kDefaultStatusUppercaseHeight = 9;
constexpr int kDefaultStatusTextBaseline =
    kStatusTextVerticalMargin + kDefaultStatusUppercaseHeight;
constexpr int kStatusItemHorizontalPadding = 3;
constexpr int kStatusEdgePadding = 12;
constexpr int kStatusActionHorizontalPadding = 6;
constexpr int kStatusActionHorizontalInset = 3;
constexpr int kStatusActionTextGap = 4;
constexpr qreal kStatusActionCornerRadius = 7.0;
constexpr int kDefaultStatusFontPixelSize = 12;
constexpr int kNotificationEdgeInset = 12;
constexpr int kFindPanelEdgeInset = 24;

// Обычная подсказка Qt автоматически скрывается при нажатии и смене фокуса.
class ZoomValueTip final : public QLabel {
  public:
    ZoomValueTip()
        : QLabel(nullptr,
                 Qt::ToolTip | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput) {
        setAttribute(Qt::WA_ShowWithoutActivating);
        setObjectName(QStringLiteral("zoomValueTip"));
    }

    void showValue(int percent, const QPoint& anchor, const QScreen& screen) {
        setText(MainWindow::tr("%1%").arg(percent));
        adjustSize();
        const QRect available = screen.availableGeometry();
        const int right = std::max(available.left(), available.right() + 1 - width());
        move(std::clamp(anchor.x() - width() / 2, available.left(), right),
             std::max(available.top(), anchor.y() - height()));
        show();
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        {
            QPainter painter(this);
            QStyleOption option;
            option.initFrom(this);
            style()->drawPrimitive(QStyle::PE_PanelTipLabel, &option, &painter, this);
        }
        QLabel::paintEvent(event);
    }
};

class ZoomSlider final : public QSlider {
  public:
    explicit ZoomSlider(QWidget* parent) : QSlider(Qt::Horizontal, parent) {
        setRange(kMinimumZoom, kMaximumZoom);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setObjectName(QStringLiteral("zoomSlider"));
    }

    QSize sizeHint() const override { return {QSlider::sizeHint().width(), 26}; }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const qreal middle = height() / 2.0;
        const qreal handle = handleCenter();
        const QPoint pixelOrigin = mapTo(window(), QPoint());
        const QColor foreground = palette().color(QPalette::WindowText);
        const bool highlighted = pointerOver_ || isSliderDown() || hasFocus();
        QColor trackColor = foreground;
        trackColor.setAlphaF(highlighted ? 0.62F : 0.36F);
        paintRoundedFill(painter, QRectF(0, middle - 2, width(), 4), 2, trackColor, pixelOrigin);
        paintRoundedFill(painter, QRectF(handle - 2, middle - 9, 4, 18), 2, foreground,
                         pixelOrigin);
    }

    void enterEvent(QEnterEvent* event) override {
        pointerOver_ = true;
        update();
        showZoomTip(event->position());
    }

    void leaveEvent(QEvent*) override {
        pointerOver_ = false;
        update();
        if (tip_ && !isSliderDown()) {
            tip_->hide();
        }
    }

    void hideEvent(QHideEvent* event) override {
        if (tip_) {
            tip_->hide();
        }
        pointerOver_ = false;
        setSliderDown(false);
        QSlider::hideEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton) {
            event->ignore();
            return;
        }
        const int x = qRound(event->position().x());
        dragOffset_ = overHandle(x) ? x - handleCenter() : 0;
        setSliderDown(true);
        setSliderPosition(zoomAt(x - dragOffset_));
        showZoomTip(event->position());
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (isSliderDown()) {
            setSliderPosition(zoomAt(qRound(event->position().x()) - dragOffset_));
        }
        showZoomTip(event->position());
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton || !isSliderDown()) {
            event->ignore();
            return;
        }
        setSliderPosition(zoomAt(qRound(event->position().x()) - dragOffset_));
        setSliderDown(false);
        if (rect().contains(event->position().toPoint())) {
            showZoomTip(event->position());
        } else {
            tip_->hide();
        }
        update();
    }

    void sliderChange(SliderChange change) override {
        QSlider::sliderChange(change);
        if (change == SliderValueChange && pointerOver_ && !isSliderDown()) {
            showZoomTip(mapFromGlobal(QCursor::pos()));
        }
    }

  private:
    static constexpr int kTrackInset = 2;

    int trackSpan() const { return std::max(0, width() - 2 * kTrackInset); }

    int handleCenter() const {
        return kTrackInset +
               QStyle::sliderPositionFromValue(minimum(), maximum(), sliderPosition(), trackSpan());
    }

    bool overHandle(int x) const { return qAbs(x - handleCenter()) <= 7; }

    int zoomAt(int x) const {
        return QStyle::sliderValueFromPosition(minimum(), maximum(), x - kTrackInset, trackSpan());
    }

    void showZoomTip(const QPointF& mousePosition) {
        const int x = qRound(mousePosition.x());
        const bool showCurrent = isSliderDown() || overHandle(x);
        const int tipX =
            showCurrent ? handleCenter() : std::clamp(x, kTrackInset, kTrackInset + trackSpan());
        const int percent = showCurrent ? value() : zoomAt(x);
        if (!tip_) {
            tip_ = std::make_unique<ZoomValueTip>();
        }
        tip_->showValue(percent, mapToGlobal(QPoint(tipX, 0)), *screen());
    }

    int dragOffset_ = 0;
    bool pointerOver_ = false;
    std::unique_ptr<ZoomValueTip> tip_;
};

class ZoomPercentEdit final : public QLineEdit {
  public:
    explicit ZoomPercentEdit(QWidget* parent) : QLineEdit(parent) { updateSuffixSpace(); }

  protected:
    void changeEvent(QEvent* event) override {
        QLineEdit::changeEvent(event);
        if (event->type() == QEvent::FontChange) {
            updateSuffixSpace();
        }
    }

    void paintEvent(QPaintEvent* event) override {
        QLineEdit::paintEvent(event);
        QStyleOptionFrame option;
        initStyleOption(&option);
        const QRect area = style()->subElementRect(QStyle::SE_LineEditContents, &option, this);
        const QRect numberArea = area.marginsRemoved(textMargins());
        const QFontMetrics metrics = fontMetrics();
        const int textWidth = metrics.horizontalAdvance(displayText());
        // QLineEdit оставляет один пиксель для каретки при центрировании текста.
        const int x = numberArea.x() + (numberArea.width() + textWidth - 1) / 2 + kSuffixGap;
        const int baseline =
            area.y() + (area.height() - metrics.height() + 1) / 2 + metrics.ascent();
        QPainter painter(this);
        painter.setClipRect(area);
        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(x, baseline, suffix_);
    }

  private:
    static constexpr int kSuffixGap = 1;
    const QString suffix_ = MainWindow::tr("%");

    void updateSuffixSpace() {
        setTextMargins(0, 0, fontMetrics().horizontalAdvance(suffix_) + kSuffixGap, 0);
    }
};

class ZoomPercentInput final : public QSpinBox {
  public:
    explicit ZoomPercentInput(QWidget* parent) : QSpinBox(parent) {
        setLineEdit(new ZoomPercentEdit(this));
        setFrame(false);
    }

    void applyAppearance(const FindPanelAppearance& appearance, const QFont& menuFont) {
        const QString rules =
            inputPanelFieldStyle(QStringLiteral("QSpinBox#zoomPercentInput"), appearance,
                                 cornerRadius(*qApp, CornerRadiusRole::FindField));
        if (styleSheet() != rules) {
            setStyleSheet(rules);
        }
        setFont(menuFont);
        lineEdit()->setFont(menuFont);
        applyInputPanelFieldSelection(*lineEdit(), appearance);
        setFixedHeight(std::max(inputPanelFieldHeight(appearance), sizeHint().height()));
    }

    QSize sizeHint() const override {
        const auto hint = QSpinBox::sizeHint();
        return {std::max(64, hint.width() + lineEdit()->textMargins().right() + 8), hint.height()};
    }

  protected:
    void keyPressEvent(QKeyEvent* event) override {
        QSpinBox::keyPressEvent(event);
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            event->accept();
        }
    }
};

class ZoomLimitLabel final : public QLabel {
  public:
    using QLabel::QLabel;

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const QFontMetricsF metrics(font(), this);
        const qreal x =
            alignment().testFlag(Qt::AlignRight) ? width() - metrics.horizontalAdvance(text()) : 0;
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(QPointF(x, digitBaseline(metrics)), text());
    }

  private:
    qreal digitBaseline(const QFontMetricsF& metrics) {
        const qreal dpr = devicePixelRatioF();
        if (measuredFont_ == font() && measuredDpr_ == dpr) {
            return baseline_;
        }
        measuredFont_ = font();
        measuredDpr_ = dpr;

        // Растровая верхняя граница общей цифры сохраняет базовую линию подписей при хинтинге.
        const QString digit = QStringLiteral("0");
        const int baselinePixel = qCeil(metrics.ascent() * dpr);
        QImage sample(qCeil(metrics.horizontalAdvance(digit) * dpr) + 4,
                      qCeil(metrics.height() * dpr) + 2, QImage::Format_ARGB32_Premultiplied);
        sample.setDevicePixelRatio(dpr);
        sample.fill(Qt::transparent);
        {
            QPainter painter(&sample);
            painter.setFont(font());
            painter.drawText(QPointF(2.0 / dpr, baselinePixel / dpr), digit);
        }
        baseline_ = -metrics.tightBoundingRect(digit).top();
        for (int y = 0; y < sample.height(); ++y) {
            const auto* row = reinterpret_cast<const QRgb*>(sample.constScanLine(y));
            if (std::any_of(row, row + sample.width(),
                            [](QRgb pixel) { return qAlpha(pixel) > 32; })) {
                baseline_ = (baselinePixel - y) / dpr;
                break;
            }
        }
        return baseline_;
    }

    QFont measuredFont_;
    qreal measuredDpr_ = 0;
    qreal baseline_ = 0;
};

class ZoomMenu final : public QMenu {
  public:
    using QMenu::QMenu;

    void setInputField(QWidget& field) { field_ = &field; }

  protected:
    void paintEvent(QPaintEvent* event) override {
        QMenu::paintEvent(event);
        if (field_ && field_->isVisible()) {
            QPainter painter(this);
            paintInputPanelFieldShadow(
                painter, QRectF(QRect(field_->mapTo(this, QPoint()), field_->size())),
                cornerRadius(*qApp, CornerRadiusRole::FindField), findPanelAppearance(*qApp));
        }
    }

  private:
    QWidget* field_ = nullptr;
};

class ZoomMenuRow final : public QWidget {
  public:
    ZoomMenuRow(QMenu& menu, QWidgetAction& action) : QWidget(&menu), menu_(menu), action_(action) {
        setFocusPolicy(Qt::StrongFocus);
    }

  protected:
    void enterEvent(QEnterEvent*) override { menu_.setActiveAction(&action_); }

  private:
    QMenu& menu_;
    QWidgetAction& action_;
};

int panelOffset(int available, int panelSize, int shadow, PanelAlignment alignment) {
    const int freeSpace = std::max(0, available - panelSize);
    const int inset = std::clamp(kFindPanelEdgeInset - shadow, 0, freeSpace / 2);
    switch (alignment) {
    case PanelAlignment::Start:
        return inset;
    case PanelAlignment::Center:
        return freeSpace / 2;
    case PanelAlignment::End:
        return freeSpace - inset;
    }
    return inset;
}

void moveEditorPanel(QWidget& panel, const QRect& surface, const QRect& area,
                     DocumentPanelPosition position) {
    panel.move(
        area.left() + panelOffset(area.width(), panel.width(), surface.left(), position.horizontal),
        area.top() + panelOffset(area.height(), panel.height(), surface.top(), position.vertical));
}
const QColor kApplicationSurfaceColor(QStringLiteral("#eeeeee"));
const QColor kStatusTextColor(QStringLiteral("#414141"));
const QColor kEditorTextColor(QStringLiteral("#0b0b0b"));
const QColor kLineNumberColor(QStringLiteral("#787878"));
const QColor kNotificationTextColor(QStringLiteral("#0a0a0a"));
constexpr auto kEditorTextProperty = "editor.textColor";
constexpr auto kLineNumberColorProperty = "editor.lineNumberTextColor";
constexpr auto kStatusTextProperty = "statusBar.textColor";
constexpr auto kNotificationTextProperty = "notifications.textColor";

QColor applicationSurfaceColor() {
    return applicationTheme() == ApplicationTheme::Dark ? darkPalette::panel
                                                        : kApplicationSurfaceColor;
}

QString localizedFileErrorDetail(const core::FileError& error, const FileOperation operation) {
    const auto text = [](const char* value) {
        return QCoreApplication::translate("FileErrorMessage", value);
    };
    const QString detail = error.detail.toLower();
    const auto contains = [&detail](const std::initializer_list<const char*> variants) {
        return std::any_of(variants.begin(), variants.end(), [&detail](const char* value) {
            return detail.contains(QString::fromUtf8(value));
        });
    };
    // Qt и Windows могут вернуть английский текст даже в русском интерфейсе.
    // Переводим причины в UI; исходный результат Core и правила работы с файлами не меняем.
    if (contains({"permission denied", "access is denied", "access denied", "отказано в доступе",
                  "доступ запрещ"})) {
        return text("Недостаточно прав для этой операции. Проверьте доступ к файлу и его папке.");
    }
    if (contains({"used by another process", "sharing violation", "другим процессом"})) {
        return text("Файл занят другой программой. Закройте его в ней и повторите попытку.");
    }
    if (contains({"no space", "disk full", "not enough space", "недостаточно места",
                  "недостаточно свободного места"})) {
        return text("На диске недостаточно свободного места. Освободите место или сохраните файл "
                    "на другом диске.");
    }
    if (contains({"read-only file system", "write protected", "write-protected",
                  "защищен от записи", "защищён от записи"})) {
        return text("Диск или папка доступны только для чтения. Проверьте разрешение на изменение "
                    "файлов.");
    }
    if (contains({"file exists", "already exists"})) {
        return text("Файл с таким именем уже существует. Выберите другое название.");
    }
    if (contains({"too many open files"})) {
        return text("Слишком много файлов открыто одновременно. Закройте лишние программы и "
                    "повторите попытку.");
    }
    const bool missing = contains(
        {"no such file", "cannot find", "file not found", "не удается найти", "не удаётся найти"});
    // Сохраняем уже русские описания, включая пояснение конфликта открытых вкладок.
    const bool russian = std::any_of(error.detail.cbegin(), error.detail.cend(),
                                     [](QChar c) { return c.script() == QChar::Script_Cyrillic; });
    const bool latin = std::any_of(error.detail.cbegin(), error.detail.cend(), [](QChar c) {
        return c.isLetter() && c.script() == QChar::Script_Latin;
    });
    if (!missing && russian && !latin && !contains({"неизвестная ошибка"})) {
        return error.detail;
    }
    const QFileInfo file(error.path);
    if (!file.absoluteDir().exists()) {
        return text("Папка не найдена. Возможно, её удалили или переместили. Выберите существующую "
                    "папку.");
    }
    if (operation != FileOperation::Save && (!file.exists() || missing)) {
        return text(
            "Файл не найден. Возможно, его удалили или переместили. Проверьте путь к файлу.");
    }
    if (operation == FileOperation::Open && file.isDir()) {
        return text("Указана папка, а не файл. Выберите файл для открытия.");
    }
    if (operation == FileOperation::Rename) {
        return text("Не удалось изменить имя файла. Проверьте доступ к файлу и его папке и "
                    "повторите попытку.");
    }
    if (operation == FileOperation::Open) {
        return text("Не удалось прочитать содержимое файла. Проверьте, что файл доступен, и "
                    "повторите открытие.");
    }
    if (operation == FileOperation::Reload) {
        return text("Проверьте, что по этому пути доступен файл, и повторите перезагрузку.");
    }
    return error.kind == core::FileErrorKind::Commit
               ? text("Не удалось завершить сохранение. Проверьте доступ к папке и повторите "
                      "попытку.")
               : text("Не удалось записать изменения. Проверьте доступ к папке и свободное место "
                      "на диске, затем повторите сохранение.");
}

[[nodiscard]] bool isOwnedBy(const QObject* object, const QObject* owner) {
    for (const QObject* current = object; current; current = current->parent()) {
        if (current == owner) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] QFont managedLogicalPixelFont(QFont font,
                                            const QFont::HintingPreference hintingPreference) {
    font = toLogicalPixelFont(font);
    font.setHintingPreference(hintingPreference);
    return font;
}

[[nodiscard]] QFont normalizedUserInterfaceFont(QFont font) {
    // Диалог может перенести скрытые параметры ширины от предыдущего шрифта.
    font.unsetVariableAxis(QFont::Tag("wdth"));
    font.setStretch(QFont::Unstretched);
    font.setLetterSpacing(QFont::PercentageSpacing, 100.0);
    font.setWordSpacing(0.0);
    return font;
}

[[nodiscard]] QFont defaultStatusBarFont() { return defaultSegoeFont(kDefaultStatusFontPixelSize); }

[[nodiscard]] const QIcon& pinnedDocumentIcon() {
    static const auto fileName = QStringLiteral("pinned-document.svg");
    static const QIcon lightIcon(themeIconResource(fileName, ApplicationTheme::Light));
    static const QIcon darkIcon(themeIconResource(fileName, ApplicationTheme::Dark));
    return applicationTheme() == ApplicationTheme::Dark ? darkIcon : lightIcon;
}

class StatusBar final : public QStatusBar {
  public:
    using QStatusBar::QStatusBar;

  protected:
    bool event(QEvent* event) override {
        // QStatusBar обновляет всю полосу при каждом изменении текста QLabel. Здесь высота
        // фиксирована, рамок у меток нет. Layout сам обновит сдвинутые элементы и их старые места.
        if (event->type() == QEvent::LayoutRequest && minimumHeight() == maximumHeight() &&
            currentMessage().isEmpty() && !isSizeGripEnabled()) {
            const int fontHeight = fontMetrics().height();
            if (fontHeight == lastFontHeight_)
                return QWidget::event(event);
            lastFontHeight_ = fontHeight;
        }
        return QStatusBar::event(event);
    }

  private:
    int lastFontHeight_ = -1;
};

// Все метки используют одну полосу текста в координатах статус-бара. Поэтому Qt может менять
// внутреннюю геометрию отдельных QLabel, не сдвигая их общую базовую линию.
class StatusTextLabel : public QLabel {
  public:
    explicit StatusTextLabel(QWidget* parent) : QLabel(parent) {
        setProperty("notexVisualTextCentered", true);
        setProperty("notexVisualTextVerticalOffset", kStatusContentVerticalOffset);
        setProperty("notexUsesStatusBarTextBand", true);
    }

  protected:
    [[nodiscard]] QString displayText() const {
        return sizePolicy().horizontalPolicy() == QSizePolicy::Fixed
                   ? text()
                   : fontMetrics().elidedText(text(), Qt::ElideMiddle, contentsRect().width());
    }

    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event);
        const QString currentText = displayText();
        if (currentText.isEmpty()) {
            return;
        }

        const QFont currentFont = font();
        const QRect currentContentsRect = contentsRect();
        QPainter painter(this);
        painter.setFont(currentFont);
        const QPalette::ColorGroup colorGroup = isEnabled() ? QPalette::Active : QPalette::Disabled;
        painter.setPen(palette().color(colorGroup, foregroundRole()));

        qreal baseline = currentContentsRect.top() +
                         (currentContentsRect.height() + painter.fontMetrics().ascent() -
                          painter.fontMetrics().descent()) /
                             2.0;
        if (const auto* bar = qobject_cast<const QStatusBar*>(parentWidget())) {
            const int labelTop = mapTo(bar, QPoint()).y();
            baseline = centeredUppercaseBaseline(currentFont, bar->height()) +
                       kStatusContentVerticalOffset - labelTop;
        }
        // Общая базовая линия удерживает верхние буквы на строках 12..19 статус-бара при
        // стандартном хинтинге. Рисование от точки оставляет место нижним выносным элементам.
        painter.drawText(QPointF(currentContentsRect.left(), baseline), currentText);
    }

  private:
    [[nodiscard]] qreal centeredUppercaseBaseline(const QFont& currentFont, const int barHeight) {
        if (uppercaseBaselineCacheValid_ && cachedUppercaseFont_ == currentFont &&
            cachedStatusBarHeight_ == barHeight) {
            return cachedUppercaseBaseline_;
        }

        QPainterPath uppercasePath;
        uppercasePath.addText(QPointF(), currentFont, QStringLiteral("H"));
        const QRectF uppercaseBounds = uppercasePath.boundingRect();
        cachedUppercaseBaseline_ = uppercaseBounds.isEmpty()
                                       ? kDefaultStatusTextBaseline
                                       : barHeight / 2.0 - uppercaseBounds.center().y();
        cachedUppercaseFont_ = currentFont;
        cachedStatusBarHeight_ = barHeight;
        uppercaseBaselineCacheValid_ = true;
        return cachedUppercaseBaseline_;
    }

    QFont cachedUppercaseFont_;
    qreal cachedUppercaseBaseline_ = kDefaultStatusTextBaseline;
    int cachedStatusBarHeight_ = -1;
    bool uppercaseBaselineCacheValid_ = false;
};

// Интерактивная метрика статус-бара выглядит как обычный текст, но поддерживает мышь и клавиатуру.
class StatusActionLabel : public StatusTextLabel {
  public:
    explicit StatusActionLabel(QWidget* parent)
        : StatusTextLabel(parent), hoverDelay_(this, [this](const HoverDelay::Target target) {
              hovered_ = target != 0;
              updateHighlightState();
          }) {
        setFocusPolicy(Qt::TabFocus);
        setMouseTracking(true);
        setProperty("notexInteractiveStatusMetric", true);
        setProperty("notexHoverHorizontalInset", kStatusActionHorizontalInset);
        setProperty("notexHighlightHeight", kStatusHighlightHeight);
        setProperty("notexHighlightTopMargin",
                    kStatusVerticalMargin + kStatusContentVerticalOffset);
        setProperty("notexHighlightBottomMargin",
                    kStatusVerticalMargin - kStatusContentVerticalOffset);
        setProperty("notexHighlightVerticalOffset", kStatusContentVerticalOffset);
        setProperty("notexHighlightTextGap", kStatusActionTextGap);
        setCornerRadius(kStatusActionCornerRadius);
        setProperty("notexHighlightVerticallyCentered", false);
        setProperty("notexHighlighted", false);
        setProperty("notexPointerHighlightFollowsHover", true);
    }

    void setActivationCallback(std::function<void()> callback) {
        activationCallback_ = std::move(callback);
    }

    void setCornerRadius(const qreal radius) {
        setProperty("notexHoverCornerRadius", normalizedCornerRadius(radius));
        update();
    }

    void setHighlightTextOnly(const bool enabled) {
        setProperty("notexHighlightTextOnly", enabled);
        setProperty("notexTextOnlyActivation", enabled);
        unsetCursor();
    }

    void updatePointerPosition(const QPointF& globalPosition) {
        const QPoint localPosition = mapFromGlobal(globalPosition.toPoint());
        setHovered(isVisible() && rect().contains(localPosition) &&
                   pointerPositionIsInteractive(QPointF(localPosition)));
    }

  protected:
    void enterEvent(QEnterEvent* event) override {
        QLabel::enterEvent(event);
        updatePointerPosition(event->globalPosition());
    }

    void leaveEvent(QEvent* event) override {
        QLabel::leaveEvent(event);
        // Открытие всплывающего меню может прислать Leave, хотя курсор геометрически всё ещё
        // находится над пунктом. Источником истины остаётся реальное положение курсора.
        updatePointerPosition(QCursor::pos());
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        updatePointerPosition(event->globalPosition());
        QLabel::mouseMoveEvent(event);
    }

    void keyPressEvent(QKeyEvent* event) override {
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter ||
             event->key() == Qt::Key_Space) &&
            event->modifiers() == Qt::NoModifier) {
            activate();
            event->accept();
            return;
        }
        QLabel::keyPressEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            if (!pointerPositionIsInteractive(event->position())) {
                pressed_ = false;
                clearFocus();
                setHovered(false);
                event->ignore();
                return;
            }
            pressed_ = true;
            event->accept();
            return;
        }
        QLabel::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && pressed_) {
            pressed_ = false;
            if (pointerPositionIsInteractive(event->position())) {
                activate();
            }
            event->accept();
            return;
        }
        pressed_ = false;
        QLabel::mouseReleaseEvent(event);
    }

    void paintEvent(QPaintEvent* event) override {
        if (hovered_) {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(palette().color(QPalette::Midlight));
            const QRectF highlightRectangle = statusHighlightRectangle();
            const qreal cornerRadius = property("notexHoverCornerRadius").toReal();
            painter.drawRoundedRect(highlightRectangle, cornerRadius, cornerRadius);
        }
        StatusTextLabel::paintEvent(event);
    }

    [[nodiscard]] QRectF statusHighlightRectangle() const {
        const auto* bar = qobject_cast<const QStatusBar*>(parentWidget());
        const int barHeight = bar ? bar->height() : -1;
        const int labelTop = bar ? mapTo(bar, QPoint()).y() : 0;
        // Путь занимает растянутую область. Кэш не даёт пересчитывать контур текста при каждом
        // движении мыши по свободной части строки состояния.
        if (highlightRectangleCacheValid_ && cachedHighlightText_ == text() &&
            cachedHighlightFont_ == font() && cachedHighlightRect_ == rect() &&
            cachedHighlightContentsRect_ == contentsRect() &&
            cachedHighlightBarHeight_ == barHeight && cachedHighlightLabelTop_ == labelTop) {
            return cachedHighlightRectangle_;
        }

        QRectF highlightRectangle = QRectF(rect()).adjusted(kStatusActionHorizontalInset, 0,
                                                            -kStatusActionHorizontalInset, 0);
        if (bar) {
            highlightRectangle.setTop((barHeight - kStatusHighlightHeight) / 2.0 +
                                      kStatusContentVerticalOffset - labelTop);
        } else {
            highlightRectangle.moveTop((height() - kStatusHighlightHeight) / 2.0 +
                                       kStatusContentVerticalOffset);
        }
        highlightRectangle.setHeight(kStatusHighlightHeight);

        const QRectF textBounds = QFontMetricsF(font()).tightBoundingRect(displayText());
        if (!textBounds.isEmpty()) {
            const qreal textOrigin = contentsRect().left();
            highlightRectangle.setLeft(textOrigin + textBounds.left() - kStatusActionTextGap);
            highlightRectangle.setRight(textOrigin + textBounds.right() + kStatusActionTextGap);
        }
        cachedHighlightRectangle_ = highlightRectangle.intersected(QRectF(rect()));
        cachedHighlightText_ = text();
        cachedHighlightFont_ = font();
        cachedHighlightRect_ = rect();
        cachedHighlightContentsRect_ = contentsRect();
        cachedHighlightBarHeight_ = barHeight;
        cachedHighlightLabelTop_ = labelTop;
        highlightRectangleCacheValid_ = true;
        return cachedHighlightRectangle_;
    }

  private:
    [[nodiscard]] bool pointerPositionIsInteractive(const QPointF& position) const {
        QPainterPath highlightPath;
        const qreal cornerRadius = property("notexHoverCornerRadius").toReal();
        highlightPath.addRoundedRect(statusHighlightRectangle(), cornerRadius, cornerRadius);
        return highlightPath.contains(position);
    }

    void activate() {
        if (isEnabled() && activationCallback_) {
            activationCallback_();
        }
    }

    void updateHighlightState() {
        setProperty("notexHighlighted", hovered_);
        update();
    }

    void setHovered(const bool hovered) {
        if (hovered) {
            setCursor(Qt::PointingHandCursor);
        } else {
            unsetCursor();
        }
        hoverDelay_.setHovered(hovered);
    }

    std::function<void()> activationCallback_;
    HoverDelay hoverDelay_;
    bool hovered_ = false;
    bool pressed_ = false;
    mutable QString cachedHighlightText_;
    mutable QFont cachedHighlightFont_;
    mutable QRect cachedHighlightRect_;
    mutable QRect cachedHighlightContentsRect_;
    mutable QRectF cachedHighlightRectangle_;
    mutable int cachedHighlightBarHeight_ = -1;
    mutable int cachedHighlightLabelTop_ = 0;
    mutable bool highlightRectangleCacheValid_ = false;
};

class FileChangeLabel final : public StatusActionLabel {
  public:
    explicit FileChangeLabel(QWidget* parent) : StatusActionLabel(parent) {
        setObjectName(QStringLiteral("fileChangeLabel"));
        setFixedWidth(kStatusHighlightHeight + 2 * kStatusActionHorizontalInset);
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        StatusActionLabel::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(statusHighlightRectangle().center());
        painter.setPen(Qt::NoPen);
        painter.setBrush(applicationTheme() == ApplicationTheme::Dark ? QColor(87, 173, 255)
                                                                      : QColor(0, 105, 204));
        painter.drawEllipse(QPointF(), 8, 8);
        painter.setBrush(Qt::white);
        painter.drawRoundedRect(QRectF(-1, -5, 2, 6.5), 1, 1);
        painter.drawEllipse(QPointF(0, 4), 1.15, 1.15);
    }
};

[[nodiscard]] int tabOccupyingClosedPosition(const DocumentTabBar* tabBar,
                                             const QRect& closedTabRect, const int fallbackIndex) {
    int bestIndex = -1;
    int bestOverlap = 0;
    int bestCenterDistance = tabBar->width();
    for (int index = 0; index < tabBar->count(); ++index) {
        const QRect tabRect = tabBar->tabRect(index);
        const int overlap = tabRect.intersected(closedTabRect).width();
        const int centerDistance = std::abs(tabRect.center().x() - closedTabRect.center().x());
        if (overlap > bestOverlap ||
            (overlap == bestOverlap && overlap > 0 && centerDistance < bestCenterDistance)) {
            bestIndex = index;
            bestOverlap = overlap;
            bestCenterDistance = centerDistance;
        }
    }
    if (bestIndex >= 0) {
        return bestIndex;
    }
    return tabBar->count() > 0 ? std::clamp(fallbackIndex, 0, tabBar->count() - 1) : -1;
}

void applyStatusBarLayout(QStatusBar& bar) {
    const auto settings = statusBarSettings(*qApp);
    auto* path = bar.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    auto* change = bar.findChild<QLabel*>(QStringLiteral("fileChangeLabel"));
    const bool changed = change->property("changedOnDisk").toBool();
    const auto hint =
        settings.reloadOnClick
            ? MainWindow::tr("Файл изменён на диске. Нажмите, чтобы перезагрузить файл.")
            : MainWindow::tr("Файл изменён на диске. Нажмите, чтобы открыть меню перезагрузки.");
    change->setToolTip(hint);
    change->setAccessibleName(hint);
    auto* space = bar.findChild<QWidget*>(QStringLiteral("statusBarEmptySpace"));
    bar.removeWidget(space);
    bar.removeWidget(change);
    bar.removeWidget(path);
    QList<QLabel*> metrics;
    for (const auto* group : {&settings.statistics, &settings.format}) {
        for (const auto& name : group->order) {
            auto* label = bar.findChild<QLabel*>(name);
            bar.removeWidget(label);
            const bool inactive =
                label->objectName() == QStringLiteral("inputModeLabel") && label->text().isEmpty();
            if (group->visible && !group->hidden.contains(name) && !inactive)
                metrics.append(label);
            else
                label->hide();
        }
    }

    // У QStatusBar между обычными и постоянными элементами есть растяжка.
    // Оставляем свободную область отдельной, чтобы клик по ней не открывал меню пути.
    const bool right = settings.pathOnRight;
    path->setContentsMargins(right || changed ? kStatusActionHorizontalPadding : kStatusEdgePadding,
                             0, right ? kStatusEdgePadding : kStatusActionHorizontalPadding, 0);
    QList<QWidget*> actions;
    const auto addPath = [&] {
        for (auto* item : {change, path}) {
            const bool visible = item == change ? changed : settings.showPath;
            if (visible) {
                if (right)
                    bar.addPermanentWidget(item);
                else
                    bar.addWidget(item);
                actions.append(item);
            }
            item->setVisible(visible);
        }
    };
    if (!right) {
        addPath();
        bar.addWidget(space, 1);
    }
    for (auto* label : metrics) {
        const bool interactive = label->focusPolicy() == Qt::TabFocus;
        const int padding =
            interactive ? kStatusActionHorizontalPadding : kStatusItemHorizontalPadding;
        label->setContentsMargins(
            right && label == metrics.first() ? kStatusEdgePadding : padding, 0,
            !right && label == metrics.last() ? kStatusEdgePadding : padding, 0);
        if (right)
            bar.addWidget(label);
        else
            bar.addPermanentWidget(label);
        label->show();
        if (interactive)
            actions.append(label);
    }
    if (right) {
        bar.addPermanentWidget(space, 1);
        addPath();
    }
    space->show();
    for (qsizetype i = 1; i < actions.size(); ++i)
        QWidget::setTabOrder(actions[i - 1], actions[i]);
}

} // namespace

// Рисует внешнюю тень поверх соседних панелей, не занимая место в разметке документа.
class EditorShadowOverlay final : public QWidget {
  public:
    EditorShadowOverlay(TitleBar& titleBar, QWidget* parent)
        : QWidget(parent), titleBar_(titleBar) {
        setObjectName(QStringLiteral("editorShadowOverlay"));
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    void sync(TextEditor* editor) {
        editor_ = editor;
        if (geometry() != parentWidget()->rect())
            setGeometry(parentWidget()->rect());
        const EditorShadowSettings shadow = editorShadowSettings(*qApp);
        if (!editor_ || !editor_->isVisible() || !shadow.enabled || shadow.intensity <= 0 ||
            shadow.color.alpha() <= 0) {
            hide();
            return;
        }

        const QRect editorRect(editor_->mapTo(parentWidget(), QPoint()), editor_->size());
        const int radius = qCeil(cornerRadius(*qApp, CornerRadiusRole::Editor));
        const int extent = shadow.width;
        const QRect top(editorRect.left() - extent, editorRect.top() - extent,
                        editorRect.width() + 2 * extent, radius + 2 * extent + 2);
        const QRect bottom(editorRect.left() - extent, editorRect.bottom() - radius - extent,
                           editorRect.width() + 2 * extent, radius + 2 * extent + 2);
        // За пределами скруглений кольца не заходят внутрь редактора. Оставляем
        // запас на сглаживание, чтобы набор текста не затрагивал всю тень.
        QRegion edges = (QRegion(top) + QRegion(bottom)) & QRegion(rect());
        edges -= editorRect.adjusted(radius + 1, 1, -radius - 1, -1);
        edges -= editorRect.adjusted(1, radius + 1, -1, -radius - 1);
        if (mask() != edges)
            setMask(edges);
        show();
        raise();
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        if (!editor_) {
            return;
        }
        const QRect editorRect(editor_->mapTo(parentWidget(), QPoint()), editor_->size());
        const qreal radius = cornerRadius(*qApp, CornerRadiusRole::Editor);
        QPainter painter(this);
        if (commandBarHidden(*qApp)) {
            QPainterPath clip;
            clip.setFillRule(Qt::OddEvenFill);
            clip.addRect(rect());
            const auto titleOrigin = titleBar_.mapTo(parentWidget(), QPoint());
            clip.addPath(titleBar_.tabShadowExclusion().translated(titleOrigin));
            painter.setClipPath(clip);
        }
        paintEditorShadow(painter, QRectF(editorRect), radius, editorShadowSettings(*qApp));
    }

  private:
    TitleBar& titleBar_;
    QPointer<TextEditor> editor_;
};

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    installContextMenuStyle(*qApp);
    initializeSettingsChangeTracking(*qApp);
    const auto settings = documentSettings(*qApp);
    findPanelPosition_ = settings.findPanelPosition;
    goToLinePanelPosition_ = settings.goToLinePanelPosition;
    qApp->installEventFilter(this);
    setAcceptDrops(true);
    resize(1000, 700);
    QPalette windowPalette = palette();
    windowPalette.setColor(QPalette::Window, applicationSurfaceColor());
    setPalette(windowPalette);
    const auto editorFamily = QStringLiteral("Consolas");
    baseFont_ = QFontDatabase::hasFamily(editorFamily)
                    ? QFont(editorFamily)
                    : QFontDatabase::systemFont(QFontDatabase::FixedFont);
    baseFont_.setPixelSize(kDefaultEditorFontPixelSize);
    baseFont_.setWeight(QFont::Normal);
    if (baseFont_.family() == editorFamily)
        baseFont_.setStyleName(QStringLiteral("Regular"));
    baseFont_ = managedLogicalPixelFont(baseFont_, QFont::PreferVerticalHinting);
    lineNumberFont_ = baseFont_;
    notificationFont_ = defaultSegoeFont(14);

    createWindowChrome();
    findDialog_ = new FindReplaceDialog(this);
    goToLinePanel_ = new DocumentActionPanel(DocumentActionPanel::Mode::GoToLine, this);
    renameFilePanel_ = new DocumentActionPanel(DocumentActionPanel::Mode::RenameFile, this);
    connect(renameFilePanel_, &DocumentActionPanel::fileNameChanged, this,
            [this](const QString& name) {
                setFileRenameValidationError(fileRenameValidationError(name));
            });
    connect(goToLinePanel_, &DocumentActionPanel::lineRequested, this, [this](const int line) {
        if (!editor_) {
            return;
        }
        const QTextBlock block = editor_->document()->findBlockByNumber(line - 1);
        if (block.isValid()) {
            editor_->setTextCursor(QTextCursor(block));
            editor_->ensureCursorVisible();
            goToLinePanel_->hide();
            editor_->setFocus();
        }
    });
    connect(renameFilePanel_, &DocumentActionPanel::renameRequested, this,
            [this](const QString& name) {
                QPointer<DocumentView> document = activeDocument();
                if (!document || !document->state().hasFilePath()) {
                    return;
                }
                emit fileRenameRequested(name);
                if (document && QFileInfo(document->state().filePath()).fileName() == name) {
                    renameFilePanel_->hide();
                    if (editor_) {
                        editor_->setFocus();
                    }
                }
            });
    for (DocumentActionPanel* panel : {goToLinePanel_, renameFilePanel_}) {
        connect(panel, &DocumentActionPanel::dismissed, this, [this] {
            if (editor_) {
                editor_->setFocus();
            }
        });
    }
    createActions();
    createSettingsPage();
    connect(titleBar_, &TitleBar::colorSettingsChanged, this, &MainWindow::windowSettingsChanged);
    // createCommandBar уже обращается к statusBar() при выборе фона панелей.
    setStatusBar(new StatusBar(this));
    createCommandBar();
    createStatusBar();
    updateEditorPanelMinimum();
    applyCornerRadiusSettings();
    connect(QApplication::clipboard(), &QClipboard::dataChanged, this,
            &MainWindow::updateEditActions);
    connect(
        findDialog_, &FindReplaceDialog::findRequested, this,
        [this](const QString& text, const SearchDirection direction, const bool caseSensitive,
               const bool wholeWords) { findText(text, direction, caseSensitive, wholeWords); });
    connect(findDialog_, &FindReplaceDialog::replaceRequested, this, &MainWindow::replaceText);
    connect(findDialog_, &FindReplaceDialog::replaceAllRequested, this,
            &MainWindow::replaceAllText);
    connect(findDialog_, &FindReplaceDialog::findAllRequested, this,
            [this](const QString& text, const bool caseSensitive, const bool wholeWords) {
                if (!editor_ || text.isEmpty()) {
                    return;
                }
                lastSearchText_ = text;
                lastSearchCaseSensitive_ = caseSensitive;
                lastSearchWholeWords_ = wholeWords;
                editor_->setSearchHighlights(text, caseSensitive, wholeWords);
            });
    connect(findDialog_, &FindReplaceDialog::searchParametersChanged, this, [this] {
        if (editor_) {
            editor_->clearSearchHighlights();
        }
    });

    updateEditActions();
    updateWindowTitle();
    updateStatusBar();
    initializeSettingsChangeTracking(*qApp, this);

    windowFrameController_ = createWindowFrameController(this, titleBar_);
    connect(windowFrameController_, &WindowFrameController::windowDragMoved, this,
            &MainWindow::windowDragMoved);
    documentStack_->setContentsMargins(0, 0, windowFrameController_->rightFrameInset(), 0);
    connect(windowFrameController_, &WindowFrameController::interactiveResizeChanged, this,
            [this](const bool active) {
                if (active) {
                    interactiveResizeEditor_ = editor_;
                    if (interactiveResizeEditor_) {
                        interactiveResizeEditor_->setInteractiveResizeActive(true);
                    }
                    return;
                }
                if (interactiveResizeEditor_) {
                    interactiveResizeEditor_->setInteractiveResizeActive(false);
                }
                interactiveResizeEditor_.clear();
            });
    connect(titleBar_, &TitleBar::minimizeRequested, windowFrameController_,
            &WindowFrameController::minimizeWindow);
    connect(titleBar_, &TitleBar::maximizeRestoreRequested, windowFrameController_,
            &WindowFrameController::toggleMaximizedWindow);
    connect(titleBar_, &TitleBar::closeRequested, windowFrameController_,
            &WindowFrameController::closeWindow);
    connect(windowFrameController_, &WindowFrameController::interfacePointerPressed, this,
            &MainWindow::dismissSaveRequiredNotification);
}

MainWindow::~MainWindow() { qApp->removeEventFilter(this); }

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
    if (windowFrameController_ &&
        windowFrameController_->handleNativeEvent(eventType, message, result)) {
        return true;
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::changeEvent(QEvent* event) {
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange && fullScreenAction_) {
        fullScreenAction_->setChecked(isFullScreen());
    }
    if (event->type() != QEvent::ApplicationFontChange) {
        return;
    }

    QTimer::singleShot(0, this, [this] {
        for (int index = 0; index < documentCount(); ++index) {
            applyViewSettings(documentAt(index)->editor());
        }
    });
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    updateEditorShadowOverlay();
    positionFindPanel();
    positionDocumentActionPanels();
    positionSaveRequiredNotification();
    positionFileNotification();
    positionUpdateNotification();
}

void MainWindow::moveEvent(QMoveEvent* event) {
    QMainWindow::moveEvent(event);
    positionSaveRequiredNotification();
    positionSearchNotification();
    positionFileNotification();
    positionUpdateNotification();
}

DocumentView* MainWindow::addUntitledDocument() {
    const auto settings = documentSettings(*qApp);
    return addDocument({}, tr("Безымянный"), {}, settings.newDocumentEncoding,
                       settings.newDocumentLineEnding);
}

DocumentView* MainWindow::addDocument(const QString& text, const QString& displayName,
                                      const QString& filePath, const core::TextEncoding encoding,
                                      const core::LineEnding lineEnding) {
    titleBar_->prepareTabTransition();
    auto* document = new DocumentView(displayName, documentStack_);
    document->state().setFilePath(filePath);
    document->state().setEncoding(encoding);
    document->state().setLineEnding(lineEnding);
    // Итоговые шрифт, перенос и отступы задаются до текста: большой документ
    // не должен размечаться сначала со стандартными, затем с рабочими параметрами.
    applyViewSettings(document->editor());
    // Даже для новой вкладки setPlainText сбрасывает исходные поля рамки QTextDocument.
    document->loadText(text);
    document->editor()->moveCursor(QTextCursor::Start);
    const int index = documentCount();
    insertDocument(document, index);
    activateDocument(index);
    titleBar_->animateTabInsertion(index);
    return document;
}

void MainWindow::insertDocument(DocumentView* document, const int index) {
    configureEditor(document);

    documentStack_->insertWidget(index, document);
    tabBar_->insertTab(index, document->displayName());
    if (document->isPinned()) {
        tabBar_->setTabPinned(index, true);
    }
    updateTabPresentation(document);
}

void MainWindow::removeDocument(DocumentView* document) {
    if (indexOf(document) < 0) {
        return;
    }
    unlinkDocument(document);
    documentPanels_.remove(document);
    document->deleteLater();
}

void MainWindow::transferDocument(DocumentView* document, MainWindow& target) {
    if (panelDocument_ == document) {
        saveDocumentPanels();
    }
    unlinkDocument(document);
    transferEditor(document, target, target.documentCount());
    target.activateDocument(document);
}

void MainWindow::transferEditor(DocumentView* document, MainWindow& target, const int index) {
    TextEditor* editor = document->editor();
    document->disconnect(this);
    editor->disconnect(this);
    editor->document()->disconnect(this);

    target.documentPanels_.insert(document, documentPanels_.take(document));
    target.applyViewSettings(editor);
    target.insertDocument(document, index);
}

bool MainWindow::canDragDocuments() const {
    return isVisible() && !isMinimized() && isEnabled() && documentCount() > 0 &&
           !isSettingsPageOpen() && (!messageDialog_ || !messageDialog_->isActive());
}

int MainWindow::tabInsertionIndex(const QPoint globalPosition) const {
    return titleBar_->tabInsertionIndex(globalPosition);
}

void MainWindow::mergeDocumentsInto(MainWindow& target, const int index) {
    DocumentView* active = activeDocument();
    const bool single = documentCount() == 1;
    saveDocumentPanels();
    hide();
    // Переносим обе группы по порядку, не открывая по очереди фоновые документы.
    const int boundary = target.tabBar_->pinnedTabCount();
    int pinnedIndex = std::min(index, boundary);
    int regularIndex = std::max(index, boundary);
    {
        const QSignalBlocker sourceBlocker(tabBar_);
        const QSignalBlocker targetBlocker(target.tabBar_);
        while (documentCount() > 0) {
            auto* document = documentAt(0);
            documentStack_->removeWidget(document);
            tabBar_->removeTab(0);
            transferEditor(document, target, document->isPinned() ? pinnedIndex++ : regularIndex);
            ++regularIndex;
        }
    }
    editor_ = nullptr;
    panelDocument_.clear();
    target.activateDocument(active);
    if (single) {
        QTimer::singleShot(0, target.tabBar_, &DocumentTabBar::resumeTabDrag);
    }
}

void MainWindow::startTabWindowMove(QPoint globalPosition, QPoint grabOffset) {
    if (isFullScreen()) {
        return;
    }
    if (isMaximized()) {
        showNormal();
    }
    const QRect tab = tabBar_->tabDisplayRect(0);
    grabOffset.setX(std::clamp(grabOffset.x(), 0, std::max(0, tab.width() - 1)));
    QPoint origin = globalPosition - tabBar_->mapTo(this, QPoint(tab.left(), 0) + grabOffset);
    if (const auto* screen = QGuiApplication::screenAt(globalPosition)) {
        origin.setY(std::max(origin.y(), screen->availableGeometry().top()));
    }
    move(origin);
    if (QGuiApplication::mouseButtons().testFlag(Qt::LeftButton)) {
        // Быстрый жест может попасть на другой заголовок уже в момент отделения.
        emit windowDragMoved(globalPosition);
        if (!isVisible()) {
            return;
        }
        // Сначала даём Qt отрисовать новое окно. Во время системного
        // перемещения Windows может отложить первый кадр до отпускания мыши.
        QTimer::singleShot(0, this, [this] {
            if (isVisible() && QGuiApplication::mouseButtons().testFlag(Qt::LeftButton)) {
                repaint();
                windowFrameController_->startWindowMove(*windowHandle());
            }
        });
    }
}

void MainWindow::unlinkDocument(DocumentView* document) {
    const int index = indexOf(document);
    if (document == activeDocument()) {
        renameFilePanel_->hide();
        if (fileNotification_) {
            fileNotification_->dismissImmediately();
        }
    }

    titleBar_->prepareTabTransition();
    const QRect closedTabRect = tabBar_->tabRect(index);
    const bool activeTabIsRightNeighbor = tabBar_->currentIndex() == index + 1;
    {
        const QSignalBlocker blocker(tabBar_);
        tabBar_->removeTab(index);
        // Закрытие вкладки слева от активной не должно менять выбранный документ, даже если
        // QTabBar при переполнении сдвинул полосу и визуально заполнил место другой вкладкой.
        const int nextIndex = activeTabIsRightNeighbor
                                  ? index
                                  : tabOccupyingClosedPosition(tabBar_, closedTabRect, index);
        documentStack_->removeWidget(document);
        if (nextIndex >= 0) {
            tabBar_->setCurrentIndex(nextIndex);
        }
    }
    if (panelDocument_ == document) {
        panelDocument_.clear();
        findDialog_->hide();
        goToLinePanel_->hide();
    }
    if (documentCount() > 0) {
        handleActiveTabChanged(tabBar_->currentIndex());
    } else {
        editor_ = nullptr;
        updateFileChangeIndicator();
        updateEditorShadowOverlay();
        updateWindowTitle();
        updateStatusBar();
        updateEditActions();
    }
    titleBar_->animateTabRemoval(index);
}

void MainWindow::activateDocument(DocumentView* document) { activateDocument(indexOf(document)); }

void MainWindow::activateDocument(const int index) {
    returnToEditor();
    if (index < 0 || index >= documentCount()) {
        return;
    }
    if (tabBar_->currentIndex() == index) {
        handleActiveTabChanged(index);
    } else {
        // currentChanged синхронно вызывает handleActiveTabChanged ровно один раз.
        tabBar_->setCurrentIndex(index);
    }
}

void MainWindow::setDocumentPinned(DocumentView* document, const bool pinned) {
    const int index = indexOf(document);
    if (index < 0 || document->isPinned() == pinned) {
        return;
    }

    document->setPinned(pinned);
    tabBar_->setTabPinned(index, pinned);
    updateTabPresentation(document);
}

int MainWindow::documentCount() const { return documentStack_->count(); }

DocumentView* MainWindow::documentAt(const int index) const {
    return qobject_cast<DocumentView*>(documentStack_->widget(index));
}

DocumentView* MainWindow::activeDocument() const {
    return qobject_cast<DocumentView*>(documentStack_->currentWidget());
}

int MainWindow::indexOf(DocumentView* document) const { return documentStack_->indexOf(document); }

QString MainWindow::documentText() const { return editor_ ? editor_->toPlainText() : QString(); }

bool MainWindow::isDocumentModified() const {
    const DocumentView* document = activeDocument();
    return document && document->isModified();
}

QString MainWindow::displayName() const {
    const DocumentView* document = activeDocument();
    return document ? document->displayName() : QString();
}

void MainWindow::setDocumentModified(const bool modified) {
    if (DocumentView* document = activeDocument()) {
        document->setModified(modified);
    }
}

void MainWindow::setDisplayName(const QString& displayName) {
    if (DocumentView* document = activeDocument()) {
        document->setDisplayName(displayName);
        refreshDocument(document);
    }
}

void MainWindow::setFilePath(const QString& filePath) {
    if (DocumentView* document = activeDocument()) {
        document->state().setFilePath(filePath);
        refreshDocument(document);
        if (!filePath.isEmpty() && saveRequiredNotification_) {
            saveRequiredNotification_->dismissAnimated();
        }
    }
}

void MainWindow::setEncoding(const core::TextEncoding encoding) {
    if (DocumentView* document = activeDocument()) {
        document->state().setEncoding(encoding);
        refreshDocument(document);
    }
}

void MainWindow::setLineEnding(const core::LineEnding lineEnding) {
    if (DocumentView* document = activeDocument()) {
        document->state().setLineEnding(lineEnding);
        refreshDocument(document);
    }
}

void MainWindow::refreshDocument(DocumentView* document) {
    updateTabPresentation(document);
    if (document == activeDocument()) {
        const QSignalBlocker crlfBlocker(crlfAction_);
        const QSignalBlocker lfBlocker(lfAction_);
        if (QAction* selected = encodingActions_.value(document->state().encoding())) {
            selected->setChecked(true);
        }
        crlfAction_->setChecked(document->state().lineEnding() == core::LineEnding::Crlf);
        lfAction_->setChecked(document->state().lineEnding() == core::LineEnding::Lf);
        crAction_->setChecked(document->state().lineEnding() == core::LineEnding::Cr);
        updateWindowTitle();
        updateStatusBar();
    }
}

void MainWindow::setCloseRequestHandler(std::function<bool()> handler) {
    closeRequestHandler_ = std::move(handler);
}

QString MainWindow::chooseFileToOpen() {
    const auto result = chooseDocumentFile(this, {}, false);
    if (!result.error.isEmpty())
        showMessage(MessageKind::OpenError, tr("Не удалось открыть диалог"), result.error);
    return result.path;
}

QString MainWindow::chooseFileToSave(const QString& suggestedPath) {
    const auto result = chooseDocumentFile(this, suggestedPath, true);
    if (!result.error.isEmpty())
        showMessage(MessageKind::SaveError, tr("Не удалось открыть диалог"), result.error);
    return result.path;
}

void MainWindow::addHelpAction(QAction* action) {
    helpActions_.append(action);
    addAction(action);
}

InAppMessageDialog& MainWindow::messageDialog() {
    if (!messageDialog_) {
        messageDialog_ = new InAppMessageDialog(this);
    }
    return *messageDialog_;
}

void MainWindow::showMessage(const MessageKind kind, const QString& title, const QString& text) {
    messageDialog().setKind(kind);
    (void)messageDialog().exec(title, text, {{tr("ОК"), 0}}, 0, 0);
}

UnsavedChoice MainWindow::askAboutUnsavedChanges() {
    messageDialog().setKind(MessageKind::UnsavedChanges);
    const int result = messageDialog().exec(
        tr("Несохранённые изменения"), tr("Сохранить изменения в файле «%1»?").arg(displayName()),
        {{tr("Сохранить"), static_cast<int>(UnsavedChoice::Save)},
         {tr("Не сохранять"), static_cast<int>(UnsavedChoice::Discard)},
         {tr("Отмена"), static_cast<int>(UnsavedChoice::Cancel)}},
        static_cast<int>(UnsavedChoice::Save), static_cast<int>(UnsavedChoice::Cancel));
    return static_cast<UnsavedChoice>(result);
}

void MainWindow::showFileError(const FileOperation operation, const core::FileError& error) {
    QString detail = localizedFileErrorDetail(error, operation);
    if (error.kind == core::FileErrorKind::Decode) {
        detail = (operation == FileOperation::Reload
                      ? tr("Файл содержит некорректный текст в кодировке %1. Текст во вкладке "
                           "остался прежним.")
                      : tr("Файл содержит некорректный текст в кодировке %1. "
                           "Документ не открыт, чтобы не заменять повреждённые символы."))
                     .arg(error.detail);
    }
    if (error.kind == core::FileErrorKind::Encode && error.detail == QStringLiteral("UTF-16")) {
        detail = tr("Текст содержит некорректный символ Unicode и не может быть сохранён в UTF-16. "
                    "Исходный файл не изменён.");
    }
    if (error.kind == core::FileErrorKind::Encode && error.characterPosition >= 0) {
        detail = tr("Символ в позиции %1 нельзя сохранить в %2. "
                    "Выберите UTF-8 или удалите этот символ.")
                     .arg(error.characterPosition + 1)
                     .arg(encodingLabel(error.encoding.value_or(core::TextEncoding::Windows1251)));
    }

    QString action;
    MessageKind kind = MessageKind::OpenError;
    switch (operation) {
    case FileOperation::Open:
        action = tr("открыть");
        break;
    case FileOperation::Save:
        action = tr("сохранить");
        kind = MessageKind::SaveError;
        break;
    case FileOperation::Rename:
        action = tr("переименовать");
        kind = MessageKind::RenameError;
        break;
    case FileOperation::Reload:
        action = tr("перезагрузить");
        break;
    }
    if (error.kind == core::FileErrorKind::Encode || error.kind == core::FileErrorKind::Decode) {
        kind = MessageKind::EncodingError;
    }
    showMessage(kind, tr("Не удалось %1 файл").arg(action),
                tr("%1\n\n%2").arg(QDir::toNativeSeparators(error.path), detail));
}

void MainWindow::showReloadRequiresSaveError() {
    showMessage(MessageKind::OpenError, tr("Не удалось перезагрузить файл"),
                tr("Сначала сохраните изменения в документе."));
}

void MainWindow::showNewWindowError() {
    showMessage(MessageKind::NewWindowError, tr("Ошибка открытия окна"),
                tr("Не удалось открыть новое окно NoteX."));
}

void MainWindow::showFolderOpenError(const QString& folderPath) {
    showMessage(MessageKind::OpenFolderError, tr("Не удалось открыть папку"),
                tr("%1\n\nПроверьте, что папка существует и доступна, затем повторите попытку.")
                    .arg(QDir::toNativeSeparators(folderPath)));
}

QString MainWindow::fileRenameValidationError(const QString& name) const {
    const QString invalidName = fileNameValidationError(name);
    if (!invalidName.isEmpty()) {
        return invalidName;
    }
    const DocumentView* document = activeDocument();
    if (!document || !document->state().hasFilePath()) {
        return tr("Чтобы переименовать документ, сначала сохраните его в файл.");
    }
    const QFileInfo source(document->state().filePath());
    if (sameFileName(name, source.fileName())) {
        return {};
    }
    const QString targetPath = source.absoluteDir().filePath(name);
    const QFileInfo target(targetPath);
    if (target.exists() || target.isSymLink()) {
        return target.isDir()
                   ? tr("В этой папке уже есть папка с таким названием. Введите другое название.")
                   : tr("В этой папке уже есть файл с таким названием. Введите другое название.");
    }
    const QString identity = core::normalizedFileIdentity(targetPath);
    for (int index = 0; index < documentCount(); ++index) {
        const DocumentView* other = documentAt(index);
        if (other != document && other->state().hasFilePath() &&
            core::normalizedFileIdentity(other->state().filePath()) == identity) {
            return tr("Файл с таким названием уже открыт в другой вкладке.");
        }
    }
    return {};
}

void MainWindow::setFileRenameValidationError(const QString& error) {
    renameFilePanel_->setValidationError(error);
    positionDocumentActionPanels();
}

void MainWindow::updateFileRenameValidation() {
    if (renameFilePanel_->isVisible()) {
        setFileRenameValidationError(fileRenameValidationError(renameFilePanel_->fileName()));
    }
}

void MainWindow::showUpdateNotification(const QString& text, std::function<void()> action) {
    if (!isVisible() || isMinimized())
        return;
    if (!updateNotification_) {
        updateNotification_ = new TransientNotification(this);
        updateNotification_->setObjectName(QStringLiteral("updateNotification"));
    }
    updateNotification_->setTextAppearance(notificationFont_, notificationTextColor());
    updateNotification_->setCornerRadius(
        cornerRadius(*qApp, CornerRadiusRole::SaveRequiredNotification));
    updateNotification_->setUpdateAction(std::move(action));
    updateNotification_->setMessage(text);
    positionUpdateNotification();
    updateNotification_->showAnimated();
}
void MainWindow::dismissUpdateNotification() {
    if (updateNotification_)
        updateNotification_->dismissImmediately();
}
void MainWindow::activateUpdateNotification() {
    if (updateNotification_)
        updateNotification_->activateUpdate();
}
void MainWindow::positionUpdateNotification() {
    if (!updateNotification_)
        return;
    auto* panel = updateNotification_;
    panel->fitUpdate(std::max(1, width() - 2 * kNotificationEdgeInset));
    int bottom = statusBar()->isVisible() ? statusBar()->geometry().top() : height();
    QRect area(mapToGlobal(QPoint(kNotificationEdgeInset,
                                  bottom - kNotificationEdgeInset - panel->height())),
               panel->size());
    for (int pass = 0; pass < 3; ++pass) {
        for (auto* other : {fileNotification_, saveRequiredNotification_, searchNotification_})
            if (other && other->isVisible() && area.intersects(other->geometry()))
                area.moveBottom(other->geometry().top() - 1 - kNotificationEdgeInset);
    }
    panel->move(area.topLeft());
}
void MainWindow::showFileAlreadyOpenNotification() {
    showFileNotification(tr("Файл уже открыт в другой вкладке!"));
}

void MainWindow::showMergeConflictNotification() {
    showFileNotification(tr("Окна не объединены. В обоих открыт один и тот же файл."));
}

void MainWindow::setFileChangedOnDisk(DocumentView* document, const bool changed) {
    auto& state = documentPanels_[document].fileChange;
    if (!changed && state == FileChange::None)
        return;
    state = changed ? FileChange::Pending : FileChange::None;
    if (document == activeDocument()) {
        if (!changed && fileNotification_)
            fileNotification_->dismissImmediately();
        updateFileChangeIndicator();
    }
}

void MainWindow::updateFileChangeIndicator() {
    auto it = documentPanels_.find(activeDocument());
    const bool changed = it != documentPanels_.end() && it->fileChange != FileChange::None;
    if (changed != fileChangeLabel_->property("changedOnDisk").toBool()) {
        fileChangeLabel_->setProperty("changedOnDisk", changed);
        applyStatusBarLayout(*statusBar());
    }
    if (changed && it->fileChange == FileChange::Pending && isVisible() && !isMinimized() &&
        !isSettingsPageOpen()) {
        it->fileChange = FileChange::Notified;
        showFileNotification(tr("Файл изменён на диске"));
    }
}

void MainWindow::showFileNotification(const QString& message) {
    if (!fileNotification_) {
        fileNotification_ = new TransientNotification(this);
        fileNotification_->setObjectName(QStringLiteral("fileAlreadyOpenNotification"));
        fileNotification_->setTextAppearance(notificationFont_, notificationTextColor());
        fileNotification_->setCornerRadius(
            cornerRadius(*qApp, CornerRadiusRole::SaveRequiredNotification));
    }
    fileNotification_->setMessage(message);
    positionFileNotification();
    if (isVisible() && !isMinimized()) {
        fileNotification_->showAnimated();
        return;
    }
    // Повторный запуск сначала восстанавливает свёрнутое окно через координатор.
    const QPointer<DocumentView> document = activeDocument();
    QTimer::singleShot(0, this, [this, document] {
        if (document && document == activeDocument() && isVisible() && !isMinimized() &&
            !isSettingsPageOpen()) {
            positionFileNotification();
            fileNotification_->showAnimated();
        }
    });
}

void MainWindow::positionFileNotification() {
    if (!fileNotification_) {
        return;
    }
    fileNotification_->adjustSize();
    const int bottom = statusBar()->isVisible() ? statusBar()->geometry().top() : height();
    const int x = std::max(0, (width() - fileNotification_->width()) / 2);
    const int y = std::max(0, bottom - fileNotification_->height() - kNotificationEdgeInset);
    fileNotification_->move(mapToGlobal(QPoint(x, y)));
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (updateNotification_) {
        if (watched == this && event->type() == QEvent::WindowStateChange && isMinimized())
            dismissUpdateNotification();
        if ((watched == fileNotification_ || watched == saveRequiredNotification_ ||
             watched == searchNotification_ || watched == updateNotification_) &&
            (event->type() == QEvent::Show || event->type() == QEvent::Hide ||
             event->type() == QEvent::Resize ||
             (event->type() == QEvent::Move && watched != updateNotification_)))
            positionUpdateNotification();
    }
    if (watched == this && fileChangeLabel_ &&
        (event->type() == QEvent::Show || event->type() == QEvent::WindowStateChange))
        QTimer::singleShot(0, this, &MainWindow::updateFileChangeIndicator);
    if (zoomPercentInput_ && watched == zoomMenu_ && event->type() == QEvent::FontChange) {
        refreshZoomMenuInputAppearance();
    }
    if (watched == documentStack_ && event->type() == QEvent::Resize) {
        positionFindPanel();
        positionDocumentActionPanels();
    }
    if (event->type() == QEvent::Resize) {
        if (watched == saveRequiredNotification_) {
            positionSaveRequiredNotification();
        } else if (watched == searchNotification_) {
            positionSearchNotification();
        } else if (watched == fileNotification_) {
            positionFileNotification();
        }
    }
    if (watched == renameFilePanel_ && event->type() == QEvent::Hide && renameDirectoryWatcher_) {
        const QStringList directories = renameDirectoryWatcher_->directories();
        if (!directories.isEmpty()) {
            renameDirectoryWatcher_->removePaths(directories);
        }
    }
    if ((event->type() == QEvent::Resize || event->type() == QEvent::Show ||
         event->type() == QEvent::Hide) &&
        (watched == goToLinePanel_ || watched == renameFilePanel_ ||
         (watched->parent() == this && watched->objectName() == QStringLiteral("statusBar")))) {
        positionDocumentActionPanels();
        positionFileNotification();
    }
    if (watched == findDialog_ &&
        (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        positionFindPanel();
    } else if (watched == findDialog_ && event->type() == QEvent::Hide && searchNotification_) {
        searchNotification_->dismissImmediately();
    }
    // При изменении размера окна layout уже меняет редактор, а тень синхронизируется
    // в MainWindow::resizeEvent. Повторный update() после кадра затронул бы и текст под ней.
    if (watched == editor_ && editorShadowOverlay_->size() == size() &&
        (event->type() == QEvent::Move || event->type() == QEvent::Resize ||
         event->type() == QEvent::Show || event->type() == QEvent::Hide)) {
        scheduleEditorShadowUpdate();
    }
    if (editor_ && (event->type() == QEvent::Show || event->type() == QEvent::Hide) &&
        (watched == editor_->verticalScrollBar() ||
         (watched->parent() == editor_ &&
          watched->objectName() == QStringLiteral("lineNumberArea")))) {
        scheduleEditorShadowUpdate();
    }
    if (watched == qApp && event->type() == applicationThemeChangeEvent()) {
        applyThemeAppearance();
    }
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange) {
        const auto* propertyEvent = static_cast<QDynamicPropertyChangeEvent*>(event);
        if (propertyEvent->propertyName() == kDocumentSettingsProperty) {
            tabBar_->refreshClosePolicy();
            const auto settings = documentSettings(*qApp);
            if (findPanelPosition_ != settings.findPanelPosition) {
                findPanelPosition_ = settings.findPanelPosition;
                positionFindPanel();
            }
            if (goToLinePanelPosition_ != settings.goToLinePanelPosition) {
                goToLinePanelPosition_ = settings.goToLinePanelPosition;
                positionDocumentActionPanels();
            }
        } else if (propertyEvent->propertyName() == kMenuVisibilityProperty) {
            applyMenuVisibilitySettings();
        } else if (propertyEvent->propertyName() == kStatusBarSettingsProperty) {
            applyStatusBarLayout(*statusBar());
        } else if (isCornerRadiusProperty(propertyEvent->propertyName())) {
            applyCornerRadiusSettings();
        } else if (const auto role = appearanceColorRole(propertyEvent->propertyName());
                   role != AppearanceColorRole::Count) {
            using Role = AppearanceColorRole;
            switch (role) {
            case Role::CommandBarBackground:
                applyPanelBackgroundColors();
                [[fallthrough]];
            case Role::CommandBarHighlight:
            case Role::CommandBarSeparator:
            case Role::CommandOverflowHighlight:
            case Role::CommandOverflowArrow:
                commandBar_->applyAppearanceSettings(*qApp);
                break;
            case Role::StatusBarBackground:
                applyPanelBackgroundColors();
                break;
            case Role::StatusBarHighlight:
                applyStatusBarColors();
                break;
            case Role::SettingsBackground:
            case Role::SettingsTitleBarBackground:
                // Заголовок и страница настроек наблюдают за своими цветами.
                break;
            case Role::EditorCaret:
                if (editor_)
                    editor_->viewport()->update();
                break;
            default:
                applyAppearanceSettings();
                break;
            }
        } else if (isEditorShadowProperty(propertyEvent->propertyName())) {
            applyAppearanceSettings();
        } else if (isFindPanelAppearanceProperty(propertyEvent->propertyName()) && findDialog_) {
            findDialog_->refreshAppearance();
            if (zoomPercentInput_) {
                refreshZoomMenuInputAppearance();
            }
            positionFindPanel();
            if (goToLinePanel_) {
                goToLinePanel_->refreshAppearance();
                renameFilePanel_->refreshAppearance();
                positionDocumentActionPanels();
            }
            updateEditorPanelMinimum();
        }
    }

    const bool isPointerPositionEvent =
        event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonPress ||
        event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::MouseButtonDblClick;
    if (!isPointerPositionEvent && event->type() != QEvent::Polish &&
        event->type() != QEvent::Wheel)
        return QMainWindow::eventFilter(watched, event);
    QWidget* watchedWidget = qobject_cast<QWidget*>(watched);
    const bool belongsToThisWindow = watchedWidget && isOwnedBy(watchedWidget, this);
    // События поверх карточки тоже имеют координаты строки состояния. Пока сообщение
    // активно (включая захват фона и исчезновение), они не должны включать её подсветку.
    if (belongsToThisWindow && isPointerPositionEvent &&
        (!messageDialog_ || !messageDialog_->isActive())) {
        const QPointF globalPosition = static_cast<QMouseEvent*>(event)->globalPosition();
        for (QLabel* label :
             {fileChangeLabel_, filePathLabel_, encodingLabel_, lineEndingLabel_, zoomLabel_}) {
            if (label) {
                static_cast<StatusActionLabel*>(label)->updatePointerPosition(globalPosition);
            }
        }
    }

    if (belongsToThisWindow &&
        (event->type() == QEvent::Polish || event->type() == QEvent::MouseButtonPress)) {
        // Мышь не оставляет кнопке постоянную рамку фокуса. Доступ с клавиатуры сохраняется:
        // Tab по-прежнему переводит фокус на каждую кнопку.
        if (auto* button = qobject_cast<QAbstractButton*>(watchedWidget);
            button && button->focusPolicy() != Qt::NoFocus) {
            button->setFocusPolicy(Qt::TabFocus);
            button->setProperty("notexPointerHighlightFollowsHover", true);
        }
    }

    if (belongsToThisWindow && event->type() == QEvent::MouseButtonPress) {
        if (QWidget* focusedWidget = QApplication::focusWidget();
            focusedWidget && isOwnedBy(focusedWidget, this) &&
            qobject_cast<QAbstractButton*>(focusedWidget)) {
            focusedWidget->clearFocus();
        }
        dismissSaveRequiredNotification();
    }

    if (editor_ && watched == editor_->viewport() && event->type() == QEvent::Wheel) {
        auto* wheelEvent = static_cast<QWheelEvent*>(event);
        if (wheelEvent->modifiers().testFlag(Qt::ControlModifier)) {
            const int delta = wheelEvent->angleDelta().y() != 0 ? wheelEvent->angleDelta().y()
                                                                : wheelEvent->pixelDelta().y();
            if (delta != 0) {
                setZoomPercent(zoomPercent_ + (delta > 0 ? kZoomStep : -kZoomStep));
            }
            wheelEvent->accept();
            return true;
        }
    }

    const bool isMouseButtonEvent =
        event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease;
    if (editor_ && watched == editor_->viewport() && isMouseButtonEvent) {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() == Qt::MiddleButton &&
            mouseEvent->modifiers().testFlag(Qt::ControlModifier)) {
            if (event->type() == QEvent::MouseButtonPress) {
                setZoomPercent(100);
            }
            mouseEvent->accept();
            return true;
        }
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (closeRequestHandler_ && !closeRequestHandler_()) {
        event->ignore();
        return;
    }
    if (settingsSaveHandler_ && !settingsSaveHandler_()) {
        event->ignore();
        return;
    }
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (!event->mimeData()->hasUrls())
        return;
    const auto urls = event->mimeData()->urls();
    if (!urls.isEmpty() && urls.constFirst().isLocalFile()) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent* event) {
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty() && urls.constFirst().isLocalFile()) {
        emit fileDropped(urls.constFirst().toLocalFile());
        event->acceptProposedAction();
    }
}

void MainWindow::createWindowChrome() {
    workspaceStack_ = new QStackedWidget(this);
    workspaceStack_->setObjectName(QStringLiteral("workspaceStack"));
    documentStack_ = new QStackedWidget(workspaceStack_);
    workspaceStack_->addWidget(documentStack_);
    documentStack_->setObjectName(QStringLiteral("documentArea"));
    QPalette documentAreaPalette = documentStack_->palette();
    documentAreaPalette.setColor(QPalette::Window, applicationSurfaceColor());
    documentStack_->setPalette(documentAreaPalette);
    documentStack_->setAutoFillBackground(true);
    documentStack_->setBackgroundRole(QPalette::Window);
    setCentralWidget(workspaceStack_);

    auto* chrome = new QWidget(this);
    chrome->setObjectName(QStringLiteral("windowChrome"));
    QPalette chromePalette = chrome->palette();
    chromePalette.setColor(QPalette::Window, titleBarBackgroundColor());
    chrome->setPalette(chromePalette);
    chrome->setBackgroundRole(QPalette::Window);
    chrome->setAutoFillBackground(true);
    auto* layout = new QVBoxLayout(chrome);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    titleBar_ = new TitleBar(chrome);
    tabBar_ = titleBar_->tabBar();
    chromePalette.setColor(QPalette::Window, titleBar_->displayedColorScheme().panelBackground);
    chrome->setPalette(chromePalette);
    commandBar_ = new CommandBar(chrome);
    QPalette commandBarPalette = commandBar_->palette();
    commandBarPalette.setColor(QPalette::Base, applicationSurfaceColor());
    commandBar_->setPalette(commandBarPalette);
    connect(titleBar_, &TitleBar::colorSchemeChanged, this,
            [chrome, this](const TitleBarColorScheme& colors) {
                QPalette updatedChromePalette = chrome->palette();
                updatedChromePalette.setColor(QPalette::Window, colors.panelBackground);
                chrome->setPalette(updatedChromePalette);
                chrome->update();
                commandBar_->update();
                applyPanelBackgroundColors();
            });
    layout->addWidget(titleBar_);
    layout->addWidget(commandBar_);
    setMenuWidget(chrome);
    editorShadowOverlay_ = new EditorShadowOverlay(*titleBar_, this);

    connect(titleBar_, &TitleBar::newTabRequested, this, &MainWindow::requestNewDocument);
    connect(tabBar_, &QTabBar::currentChanged, this, &MainWindow::handleActiveTabChanged);
    connect(tabBar_, &QTabBar::tabMoved, this, &MainWindow::handleTabMoved);
    connect(tabBar_, &DocumentTabBar::detachRequested, this,
            [this](int index, QPoint globalPosition, QPoint grabOffset) {
                if (documentCount() == 1) {
                    startTabWindowMove(globalPosition, grabOffset);
                } else if (auto* document = documentAt(index)) {
                    emit detachDocumentRequested(document, globalPosition, grabOffset);
                }
            });
    connect(tabBar_, &QTabBar::tabCloseRequested, this, [this](const int index) {
        if (DocumentView* document = documentAt(index)) {
            emit documentCloseRequested(document);
        }
    });
    connect(tabBar_, &DocumentTabBar::togglePinRequested, this, [this](const int index) {
        if (DocumentView* document = documentAt(index)) {
            emit documentPinToggleRequested(document);
        }
    });
    connect(tabBar_, &DocumentTabBar::closeOthersRequested, this, [this](const int index) {
        if (DocumentView* document = documentAt(index)) {
            emit closeOtherDocumentsRequested(document);
        }
    });
    connect(tabBar_, &DocumentTabBar::closeRightRequested, this, [this](const int index) {
        if (DocumentView* document = documentAt(index)) {
            emit closeDocumentsToRightRequested(document);
        }
    });
    connect(tabBar_, &DocumentTabBar::contextMenuAboutToShow, this, [this](QMenu* menu) {
        auto* action = menu->addAction(tr("Закрыть сохранённые файлы"), this,
                                       &MainWindow::closeSavedDocumentsRequested);
        action->setEnabled(false);
        if (documentCount() > 1 || documentSettings(*qApp).allowClosingLastTab) {
            for (int index = 0; index < documentCount(); ++index) {
                if (documentAt(index)->isSavedFile()) {
                    action->setEnabled(true);
                    break;
                }
            }
        }
    });
}

void MainWindow::requestNewDocument() {
    returnToEditor();
    // Ограничение относится к командам пользователя; загрузка файлов и запуск окна
    // по-прежнему создают документы напрямую и не могут потерять запрос открытия.
    if (titleBar_->isOverflowingInsertionActive() ||
        (newDocumentRequestClock_.isValid() && newDocumentRequestClock_.elapsed() < 50)) {
        return;
    }
    newDocumentRequestClock_.start();
    emit newRequested();
}

void MainWindow::createActions() {
    auto* newAction = new QAction(tr("Создать"), this);
    newAction->setObjectName(QStringLiteral("newAction"));
    newAction->setShortcut(QKeySequence::New);
    connect(newAction, &QAction::triggered, this, &MainWindow::requestNewDocument);

    auto* newTabAction = new QAction(this);
    newTabAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+T")));
    addAction(newTabAction);
    connect(newTabAction, &QAction::triggered, this, &MainWindow::requestNewDocument);

    auto* closeTabAction = new QAction(this);
    closeTabAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+W")));
    addAction(closeTabAction);
    connect(closeTabAction, &QAction::triggered, this, [this] {
        if (isSettingsPageOpen()) {
            returnToEditor();
            return;
        }
        if (DocumentView* document = activeDocument()) {
            emit documentCloseRequested(document);
        }
    });

    auto* nextTabAction = new QAction(this);
    nextTabAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Tab")));
    addAction(nextTabAction);
    connect(nextTabAction, &QAction::triggered, this, &MainWindow::activateNextTab);

    auto* previousTabAction = new QAction(this);
    previousTabAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Tab")));
    addAction(previousTabAction);
    connect(previousTabAction, &QAction::triggered, this, &MainWindow::activatePreviousTab);

    auto* newWindowAction = new QAction(tr("Новое окно"), this);
    newWindowAction->setObjectName(QStringLiteral("newWindowAction"));
    newWindowAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+N")));
    connect(newWindowAction, &QAction::triggered, this, [this] {
        returnToEditor();
        emit newWindowRequested();
    });

    auto* openAction = new QAction(tr("Открыть…"), this);
    openAction->setObjectName(QStringLiteral("openAction"));
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, [this] {
        returnToEditor();
        emit openRequested();
    });

    auto* saveAction = new QAction(tr("Сохранить"), this);
    saveAction->setObjectName(QStringLiteral("saveAction"));
    saveAction->setShortcut(QKeySequence::Save);
    connect(saveAction, &QAction::triggered, this, [this] {
        returnToEditor();
        emit saveRequested();
    });

    auto* saveAllAction = new QAction(tr("Сохранить все"), this);
    saveAllAction->setObjectName(QStringLiteral("saveAllAction"));
    saveAllAction->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_S));
    connect(saveAllAction, &QAction::triggered, this, [this] {
        returnToEditor();
        emit saveAllRequested();
    });

    auto* saveAsAction = new QAction(tr("Сохранить как…"), this);
    saveAsAction->setObjectName(QStringLiteral("saveAsAction"));
    saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(saveAsAction, &QAction::triggered, this, [this] {
        returnToEditor();
        emit saveAsRequested();
    });

    auto* printAction = new QAction(tr("Печать"), this);
    printAction->setObjectName(QStringLiteral("printAction"));
    printAction->setShortcut(QKeySequence::Print);
    connect(printAction, &QAction::triggered, this, [this] { printDocuments(false); });

    auto* printAllAction = new QAction(tr("Печатать все"), this);
    printAllAction->setObjectName(QStringLiteral("printAllAction"));
    printAllAction->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_P));
    connect(printAllAction, &QAction::triggered, this, [this] { printDocuments(true); });

    undoAction_ = new QAction(tr("Отменить"), this);
    undoAction_->setObjectName(QStringLiteral("undoAction"));
    undoAction_->setShortcut(QKeySequence::Undo);
    connect(undoAction_, &QAction::triggered, this, [this] {
        if (editor_) {
            editor_->undo();
        }
    });

    cutAction_ = new QAction(tr("Вырезать"), this);
    cutAction_->setObjectName(QStringLiteral("cutAction"));
    cutAction_->setShortcut(QKeySequence::Cut);
    connect(cutAction_, &QAction::triggered, this, [this] {
        if (editor_) {
            editor_->cut();
        }
    });

    copyAction_ = new QAction(tr("Копировать"), this);
    copyAction_->setObjectName(QStringLiteral("copyAction"));
    copyAction_->setShortcut(QKeySequence::Copy);
    connect(copyAction_, &QAction::triggered, this, [this] {
        if (editor_) {
            editor_->copy();
        }
    });

    pasteAction_ = new QAction(tr("Вставить"), this);
    pasteAction_->setObjectName(QStringLiteral("pasteAction"));
    pasteAction_->setShortcut(QKeySequence::Paste);
    connect(pasteAction_, &QAction::triggered, this, [this] {
        if (editor_) {
            editor_->paste();
        }
    });

    deleteAction_ = new QAction(tr("Удалить"), this);
    deleteAction_->setObjectName(QStringLiteral("deleteAction"));
    deleteAction_->setShortcut(QKeySequence::Delete);
    connect(deleteAction_, &QAction::triggered, this, [this] {
        if (editor_) {
            QTextCursor cursor = editor_->textCursor();
            cursor.removeSelectedText();
        }
    });

    auto* findAction = new QAction(tr("Найти…"), this);
    findAction->setObjectName(QStringLiteral("findAction"));
    findAction->setShortcut(QKeySequence::Find);
    connect(findAction, &QAction::triggered, this, &MainWindow::showFindDialog);

    auto* findNextAction = new QAction(tr("Найти далее"), this);
    findNextAction->setObjectName(QStringLiteral("findNextAction"));
    findNextAction->setShortcut(QKeySequence(Qt::Key_F3));
    addAction(findNextAction);
    connect(findNextAction, &QAction::triggered, this, &MainWindow::findNext);

    auto* findPreviousAction = new QAction(tr("Найти ранее"), this);
    findPreviousAction->setObjectName(QStringLiteral("findPreviousAction"));
    findPreviousAction->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3));
    addAction(findPreviousAction);
    connect(findPreviousAction, &QAction::triggered, this, &MainWindow::findPrevious);

    auto* replaceAction = new QAction(tr("Заменить…"), this);
    replaceAction->setObjectName(QStringLiteral("replaceAction"));
    replaceAction->setShortcut(QKeySequence::Replace);
    addAction(replaceAction);
    connect(replaceAction, &QAction::triggered, this, &MainWindow::showReplaceDialog);

    auto* goToAction = new QAction(tr("Перейти к строке…"), this);
    goToAction->setObjectName(QStringLiteral("goToAction"));
    setProperty("goToAction", QVariant::fromValue(goToAction));
    goToAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+G")));
    addAction(goToAction);
    connect(goToAction, &QAction::triggered, this, &MainWindow::goToLine);

    selectAllAction_ = new QAction(tr("Выделить всё"), this);
    selectAllAction_->setObjectName(QStringLiteral("selectAllAction"));
    selectAllAction_->setShortcut(QKeySequence::SelectAll);
    connect(selectAllAction_, &QAction::triggered, this, [this] {
        if (editor_) {
            editor_->selectAll();
        }
    });

    rightToLeftAction_ = new QAction(tr("Текст справа налево"), this);
    rightToLeftAction_->setObjectName(QStringLiteral("rightToLeftAction"));
    rightToLeftAction_->setCheckable(true);
    connect(rightToLeftAction_, &QAction::triggered, this, [this](bool checked) {
        if (editor_) {
            editor_->setTextDirection(checked ? Qt::RightToLeft : Qt::LeftToRight);
        }
    });

    wordWrapAction_ = new QAction(tr("Перенос по словам"), this);
    wordWrapAction_->setObjectName(QStringLiteral("wordWrapAction"));
    wordWrapAction_->setCheckable(true);
    wordWrapAction_->setChecked(false);
    connect(wordWrapAction_, &QAction::toggled, this, [this](const bool enabled) {
        for (int index = 0; index < documentCount(); ++index) {
            auto* editor = documentAt(index)->editor();
            if (!editor->isVisible())
                editor->document()->setLayoutEnabled(false);
            editor->setLineWrapMode(enabled ? QTextEdit::WidgetWidth : QTextEdit::NoWrap);
        }
    });

    fontAction_ = new QAction(tr("Шрифт редактора…"), this);
    fontAction_->setObjectName(QStringLiteral("fontAction"));
    connect(fontAction_, &QAction::triggered, this, &MainWindow::chooseFont);

    lineNumberFontAction_ = new QAction(tr("Шрифт нумерации строк…"), this);
    lineNumberFontAction_->setObjectName(QStringLiteral("lineNumberFontAction"));
    connect(lineNumberFontAction_, &QAction::triggered, this, &MainWindow::chooseLineNumberFont);

    interfaceFontAction_ = new QAction(tr("Шрифт интерфейса…"), this);
    interfaceFontAction_->setObjectName(QStringLiteral("interfaceFontAction"));
    connect(interfaceFontAction_, &QAction::triggered, this, &MainWindow::chooseInterfaceFont);

    statusBarFontAction_ = new QAction(tr("Шрифт строки состояния…"), this);
    statusBarFontAction_->setObjectName(QStringLiteral("statusBarFontAction"));
    connect(statusBarFontAction_, &QAction::triggered, this, &MainWindow::chooseStatusBarFont);

    activeTabFontAction_ = new QAction(tr("Шрифт активной вкладки…"), this);
    activeTabFontAction_->setObjectName(QStringLiteral("activeTabFontAction"));
    connect(activeTabFontAction_, &QAction::triggered, this, &MainWindow::chooseActiveTabFont);

    inactiveTabFontAction_ = new QAction(tr("Шрифт неактивных вкладок…"), this);
    inactiveTabFontAction_->setObjectName(QStringLiteral("inactiveTabFontAction"));
    connect(inactiveTabFontAction_, &QAction::triggered, this, &MainWindow::chooseInactiveTabFont);

    contextMenuFontAction_ = new QAction(tr("Шрифт контекстных меню…"), this);
    contextMenuFontAction_->setObjectName(QStringLiteral("contextMenuFontAction"));
    connect(contextMenuFontAction_, &QAction::triggered, this, &MainWindow::chooseContextMenuFont);
    inactiveContextMenuFontAction_ = new QAction(tr("Шрифт неактивных пунктов меню…"), this);
    inactiveContextMenuFontAction_->setObjectName(QStringLiteral("inactiveContextMenuFontAction"));
    connect(inactiveContextMenuFontAction_, &QAction::triggered, this,
            &MainWindow::chooseInactiveContextMenuFont);

    notificationFontAction_ = new QAction(tr("Шрифт уведомлений…"), this);
    notificationFontAction_->setObjectName(QStringLiteral("notificationFontAction"));
    connect(notificationFontAction_, &QAction::triggered, this,
            &MainWindow::chooseNotificationFont);

    toolTipFontAction_ = new QAction(tr("Шрифт всплывающих подсказок…"), this);
    toolTipFontAction_->setObjectName(QStringLiteral("toolTipFontAction"));
    connect(toolTipFontAction_, &QAction::triggered, this, &MainWindow::chooseToolTipFont);

    auto* zoomInAction = new QAction(tr("Увеличить масштаб"), this);
    zoomInAction->setShortcuts(QKeySequence::ZoomIn);
    addAction(zoomInAction);
    connect(zoomInAction, &QAction::triggered, this,
            [this] { setZoomPercent(zoomPercent_ + kZoomStep); });

    auto* zoomOutAction = new QAction(tr("Уменьшить масштаб"), this);
    zoomOutAction->setShortcuts(QKeySequence::ZoomOut);
    addAction(zoomOutAction);
    connect(zoomOutAction, &QAction::triggered, this,
            [this] { setZoomPercent(zoomPercent_ - kZoomStep); });

    auto* resetZoomAction = new QAction(tr("Сбросить масштаб"), this);
    resetZoomAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+0")));
    addAction(resetZoomAction);
    connect(resetZoomAction, &QAction::triggered, this, [this] { setZoomPercent(100); });

    statusBarAction_ = new QAction(tr("Показывать строку состояния"), this);
    statusBarAction_->setObjectName(QStringLiteral("statusBarAction"));
    statusBarAction_->setCheckable(true);
    statusBarAction_->setChecked(true);
    connect(statusBarAction_, &QAction::toggled, this, [this](const bool visible) {
        statusBar()->setVisible(visible && !isSettingsPageOpen());
        positionSaveRequiredNotification();
    });

    lineNumbersAction_ = new QAction(tr("Нумерация строк"), this);
    lineNumbersAction_->setObjectName(QStringLiteral("lineNumbersAction"));
    lineNumbersAction_->setCheckable(true);
    lineNumbersAction_->setChecked(true);
    connect(lineNumbersAction_, &QAction::toggled, this, [this](const bool visible) {
        for (int index = 0; index < documentCount(); ++index) {
            documentAt(index)->editor()->setLineNumbersVisible(visible);
        }
    });

    currentLineHighlightAction_ = new QAction(tr("Подсветка текущей строки"), this);
    currentLineHighlightAction_->setObjectName(QStringLiteral("currentLineHighlightAction"));
    currentLineHighlightAction_->setCheckable(true);
    currentLineHighlightAction_->setChecked(false);
    connect(currentLineHighlightAction_, &QAction::toggled, this, [this](const bool enabled) {
        for (int index = 0; index < documentCount(); ++index) {
            documentAt(index)->editor()->setCurrentLineHighlightEnabled(enabled);
        }
    });

    crlfAction_ = new QAction(tr("Windows (CRLF)"), this);
    lfAction_ = new QAction(tr("Unix (LF)"), this);
    crAction_ = new QAction(tr("Macintosh (CR)"), this);
    auto* lineEndingGroup = new QActionGroup(this);
    for (QAction* action : {crlfAction_, lfAction_, crAction_}) {
        action->setCheckable(true);
        lineEndingGroup->addAction(action);
    }
    connect(crlfAction_, &QAction::triggered, this,
            [this] { emit lineEndingChangeRequested(core::LineEnding::Crlf); });
    connect(lfAction_, &QAction::triggered, this,
            [this] { emit lineEndingChangeRequested(core::LineEnding::Lf); });
    connect(crAction_, &QAction::triggered, this,
            [this] { emit lineEndingChangeRequested(core::LineEnding::Cr); });

    fullScreenAction_ = new QAction(tr("Во весь экран"), this);
    fullScreenAction_->setObjectName(QStringLiteral("fullScreenAction"));
    fullScreenAction_->setCheckable(true);
    fullScreenAction_->setShortcut(QKeySequence(Qt::Key_F11));
    fullScreenAction_->setAutoRepeat(false);
    addAction(fullScreenAction_);
    connect(fullScreenAction_, &QAction::triggered, this, [this] {
        const bool entering = !isFullScreen();
        if (entering) {
            windowStateBeforeFullScreen_ = windowState() & ~Qt::WindowMinimized;
            normalGeometryBeforeFullScreen_ = windowFrameController_->normalWindowGeometry();
        }
        const Qt::WindowStates targetState =
            entering ? Qt::WindowFullScreen : windowStateBeforeFullScreen_;
        const bool updatesWereEnabled = updatesEnabled();
        // Окно остаётся видимым; промежуточные размеры Qt не должны попадать в кадр.
        setUpdatesEnabled(false);
        setProperty(kChangingWindowPresentationProperty, true);
        const auto finishPresentationChange = qScopeGuard([this, targetState, updatesWereEnabled] {
            // Нативные сообщения Qt могут временно сбросить состояние во время смены стиля.
            setWindowState(targetState);
            // Доставляем отложенную геометрию до возобновления отрисовки.
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            setUpdatesEnabled(updatesWereEnabled);
            if (updatesWereEnabled) {
                repaint();
            }
            // Системная рамка разрешена только после готового кадра Qt.
            setProperty(kChangingWindowPresentationProperty, false);
        });
        const QPointer<QWidget> focused = focusWidget();
        if (entering) {
            showFullScreen();
            raise();
            activateWindow();
        } else {
            restoreWindowPresentation(windowStateBeforeFullScreen_,
                                      normalGeometryBeforeFullScreen_);
        }
        fullScreenAction_->setChecked(entering);
        if (focused) {
            focused->setFocus();
        }
    });

    alwaysOnTopAction_ = new QAction(tr("Поверх остальных приложений"), this);
    alwaysOnTopAction_->setObjectName(QStringLiteral("alwaysOnTopAction"));
    alwaysOnTopAction_->setCheckable(true);
    alwaysOnTopAction_->setShortcut(QKeySequence(Qt::Key_F12));
    addAction(alwaysOnTopAction_);
    connect(alwaysOnTopAction_, &QAction::triggered, this, [this](bool enabled) {
        setProperty(kChangingWindowPresentationProperty, true);
        const auto finishPresentationChange =
            qScopeGuard([this] { setProperty(kChangingWindowPresentationProperty, false); });
        const auto state = windowState();
        const auto normalBounds = isFullScreen() ? normalGeometryBeforeFullScreen_
                                                 : windowFrameController_->normalWindowGeometry();
        const QPointer<QWidget> focused = focusWidget();
        setWindowFlag(Qt::WindowStaysOnTopHint, enabled);
        restoreWindowPresentation(state, normalBounds);
        fullScreenAction_->setChecked(isFullScreen());
        if (focused) {
            focused->setFocus();
        }
        alwaysOnTopAction_->setChecked(windowFlags().testFlag(Qt::WindowStaysOnTopHint));
    });

    auto* settingsAction = new QAction(tr("Настройки"), this);
    settingsAction->setObjectName(QStringLiteral("settingsAction"));
    settingsAction->setShortcuts(QKeySequence::Preferences);
    if (settingsAction->shortcuts().isEmpty()) {
        settingsAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+,")));
    }
    addAction(settingsAction);
    connect(settingsAction, &QAction::triggered, this, &MainWindow::showSettingsPage);

    setProperty("newAction", QVariant::fromValue(newAction));
    setProperty("newWindowAction", QVariant::fromValue(newWindowAction));
    setProperty("openAction", QVariant::fromValue(openAction));
    setProperty("saveAction", QVariant::fromValue(saveAction));
    setProperty("saveAllAction", QVariant::fromValue(saveAllAction));
    setProperty("saveAsAction", QVariant::fromValue(saveAsAction));
    setProperty("printAction", QVariant::fromValue(printAction));
    setProperty("printAllAction", QVariant::fromValue(printAllAction));
    setProperty("findAction", QVariant::fromValue(findAction));
    setProperty("replaceAction", QVariant::fromValue(replaceAction));
    setProperty("selectAllAction", QVariant::fromValue(selectAllAction_));
    setProperty("settingsAction", QVariant::fromValue(settingsAction));
    setProperty("zoomInAction", QVariant::fromValue(zoomInAction));
    setProperty("zoomOutAction", QVariant::fromValue(zoomOutAction));
    setProperty("resetZoomAction", QVariant::fromValue(resetZoomAction));
}

void MainWindow::restoreWindowPresentation(const Qt::WindowStates state,
                                           const QRect& normalBounds) {
    if (isVisible()) {
        // F11 меняет режим существующего окна: скрытие даёт кадр с фоном рабочего стола.
        setWindowState(state);
        if (!(state & (Qt::WindowMaximized | Qt::WindowFullScreen)) && normalBounds.isValid()) {
            setGeometry(normalBounds);
        }
    } else {
        // F12 уже скрывает окно при смене флага. Сначала восстанавливаем обычную геометрию,
        // затем показываем сразу конечный режим, сохраняя размер для будущего восстановления.
        setProperty(kRestoringNormalWindowGeometryProperty, true);
        setWindowState(Qt::WindowNoState);
        if (normalBounds.isValid()) {
            setGeometry(normalBounds);
        }
        setProperty(kRestoringNormalWindowGeometryProperty, false);
        setWindowState(state);
        show();
    }
    raise();
    activateWindow();
}

void MainWindow::createSettingsPage() {
    closeDocumentPanelsOnSwitchAction_ =
        new QAction(tr("Закрывать панели при смене вкладки"), this);
    closeDocumentPanelsOnSwitchAction_->setToolTip(
        tr("Закрывать поиск, замену и переход к строке при переключении на другой документ"));
    closeDocumentPanelsOnSwitchAction_->setObjectName(
        QStringLiteral("closeDocumentPanelsOnSwitchAction"));
    closeDocumentPanelsOnSwitchAction_->setCheckable(true);
    connect(closeDocumentPanelsOnSwitchAction_, &QAction::toggled, this, [this](const bool close) {
        if (close) {
            for (auto& state : documentPanels_) {
                state.search.visible = false;
                state.lineVisible = false;
            }
        }
    });
}

SettingsPage* MainWindow::settingsPage() {
    if (settingsPage_)
        return settingsPage_;
    settingsPage_ = new SettingsPage(
        wordWrapAction_, fontAction_, lineNumberFontAction_, lineNumbersAction_,
        currentLineHighlightAction_, statusBarAction_, interfaceFontAction_, statusBarFontAction_,
        activeTabFontAction_, inactiveTabFontAction_, contextMenuFontAction_,
        inactiveContextMenuFontAction_, notificationFontAction_, toolTipFontAction_,
        closeDocumentPanelsOnSwitchAction_, titleBar_, workspaceStack_);
    workspaceStack_->addWidget(settingsPage_);
    connect(settingsPage_, &SettingsPage::backRequested, this, &MainWindow::returnToEditor);
    settingsPage_->restoreNavigationState(settingsPageNavigation_);
    settingsPageNavigation_.clear();
    return settingsPage_;
}

void MainWindow::createCommandBar() {
    const auto action = [this](const char* name) { return property(name).value<QAction*>(); };

    commandBar_->addCommand(action("newAction"), QStringLiteral("new-document.svg"),
                            QStringLiteral("newCommandButton"),
                            CornerRadiusRole::NewCommandHighlight);
    commandBar_->addCommand(action("newWindowAction"), QStringLiteral("new-window.svg"),
                            QStringLiteral("newWindowCommandButton"),
                            CornerRadiusRole::NewWindowCommandHighlight);
    commandBar_->addCommand(action("openAction"), QStringLiteral("open.svg"),
                            QStringLiteral("openCommandButton"),
                            CornerRadiusRole::OpenCommandHighlight);
    commandBar_->addCommand(action("saveAction"), QStringLiteral("save.svg"),
                            QStringLiteral("saveCommandButton"),
                            CornerRadiusRole::SaveCommandHighlight);
    commandBar_->addCommand(action("saveAllAction"), QStringLiteral("save-all.svg"),
                            QStringLiteral("saveAllCommandButton"),
                            CornerRadiusRole::SaveAllCommandHighlight);
    commandBar_->addCommand(action("saveAsAction"), QStringLiteral("save-as.svg"),
                            QStringLiteral("saveAsCommandButton"),
                            CornerRadiusRole::SaveAsCommandHighlight);
    commandBar_->addCommand(action("printAction"), QStringLiteral("print.svg"),
                            QStringLiteral("printCommandButton"),
                            CornerRadiusRole::PrintCommandHighlight);
    commandBar_->addCommand(action("printAllAction"), QStringLiteral("print-all.svg"),
                            QStringLiteral("printAllCommandButton"),
                            CornerRadiusRole::PrintAllCommandHighlight);
    commandBar_->addGroupSeparator();
    commandBar_->addCommand(undoAction_, QStringLiteral("undo.svg"),
                            QStringLiteral("undoCommandButton"),
                            CornerRadiusRole::UndoCommandHighlight);
    commandBar_->addCommand(cutAction_, QStringLiteral("cut.svg"),
                            QStringLiteral("cutCommandButton"),
                            CornerRadiusRole::CutCommandHighlight);
    commandBar_->addCommand(copyAction_, QStringLiteral("copy.svg"),
                            QStringLiteral("copyCommandButton"),
                            CornerRadiusRole::CopyCommandHighlight);
    commandBar_->addCommand(pasteAction_, QStringLiteral("paste.svg"),
                            QStringLiteral("pasteCommandButton"),
                            CornerRadiusRole::PasteCommandHighlight);
    commandBar_->addCommand(deleteAction_, QStringLiteral("delete.svg"),
                            QStringLiteral("deleteCommandButton"),
                            CornerRadiusRole::DeleteCommandHighlight);
    commandBar_->addCommand(action("findAction"), QStringLiteral("find.svg"),
                            QStringLiteral("findCommandButton"),
                            CornerRadiusRole::FindCommandHighlight);
    commandBar_->addCommand(action("replaceAction"), QStringLiteral("replace.svg"),
                            QStringLiteral("replaceCommandButton"),
                            CornerRadiusRole::ReplaceCommandHighlight);
    commandBar_->addCommand(action("goToAction"), QStringLiteral("go-to-line.svg"),
                            QStringLiteral("goToLineCommandButton"),
                            CornerRadiusRole::GoToLineCommandHighlight);
    commandBar_->addCommand(action("selectAllAction"), QStringLiteral("select-all.svg"),
                            QStringLiteral("selectAllCommandButton"),
                            CornerRadiusRole::SelectAllCommandHighlight);
    commandBar_->addGroupSeparator();
    commandBar_->addCommand(fullScreenAction_, QStringLiteral("full-screen.svg"),
                            QStringLiteral("fullScreenCommandButton"),
                            CornerRadiusRole::FullScreenCommandHighlight);
    commandBar_->addCommand(alwaysOnTopAction_, QStringLiteral("always-on-top.svg"),
                            QStringLiteral("alwaysOnTopCommandButton"),
                            CornerRadiusRole::AlwaysOnTopCommandHighlight);
    commandBar_->addCommand(action("settingsAction"), QStringLiteral("settings.svg"),
                            QStringLiteral("settingsCommandButton"),
                            CornerRadiusRole::SettingsCommandHighlight);

    // Команды окна сохраняют горячие клавиши даже после удаления их кнопок с панели.
    for (QAction* command : commandBar_->actions()) {
        if (!command->property("notexCommandButtonName").toString().isEmpty()) {
            addAction(command);
        }
    }
    applyMenuVisibilitySettings();

    auto& commands = titleBar_->commandMenu();
    commands.setProperty("notexScrollableSubmenus", true);
    auto* recent = new QMenu(tr("Последние документы"), &commands);
    recent->setObjectName(QStringLiteral("recentDocumentsMenu"));
    recent->menuAction()->setObjectName(QStringLiteral("recentDocumentsAction"));
    recent->setProperty("notexSymmetricTextMargins", true);
    setContextMenuCornerRadiusRoles(*recent, CornerRadiusRole::TabListMenu,
                                    CornerRadiusRole::TabListMenuItem);
    recent->setToolTipsVisible(true);
    connect(recent, &QMenu::aboutToShow, this,
            [this, recent] { populateRecentDocumentsMenu(*recent); });
    connect(
        &commands, &QMenu::aboutToShow, this, [this, recent, previous = QStringList{}]() mutable {
            updateEditActions();
            const auto order = menuFunctionOrder(*qApp, MenuSurface::CommandBar);
            if (previous == order)
                return;
            previous = order;
            auto& commandMenu = titleBar_->commandMenu();
            commandMenu.clear();
            for (const auto& name : order) {
                if (name == kMenuSeparatorId) {
                    commandMenu.addSeparator();
                } else if (auto* command = findChild<QAction*>(name, Qt::FindDirectChildrenOnly)) {
                    commandMenu.addAction(command);
                    if (name == QStringLiteral("openAction"))
                        commandMenu.addMenu(recent);
                }
            }
            if (!helpActions_.isEmpty()) {
                commandMenu.addSeparator();
                commandMenu.addActions(helpActions_);
            }
        });

    auto* zoomMenu = new ZoomMenu(tr("Масштаб"), this);
    zoomMenu_ = zoomMenu;
    zoomMenu_->setObjectName(QStringLiteral("zoomMenu"));
    setContextMenuCornerRadiusRoles(*zoomMenu_, CornerRadiusRole::ZoomMenu,
                                    CornerRadiusRole::ZoomMenuItem);
    zoomMenu_->setProperty("notexSymmetricTextMargins", true);
    zoomMenu_->setMinimumWidth(kZoomMenuWidth);
    zoomMenu_->ensurePolished();
    const int contentInset = zoomMenu_->property("notexMenuSymmetricContentMargin").toInt();

    const auto addZoomRow = [this, contentInset](const QString& name, int topMargin,
                                                 int bottomMargin) {
        auto* rowAction = new QWidgetAction(zoomMenu_);
        auto* row = new ZoomMenuRow(*zoomMenu_, *rowAction);
        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(contentInset, topMargin, contentInset, bottomMargin);
        layout->setSpacing(0);
        rowAction->setText(name);
        rowAction->setDefaultWidget(row);
        zoomMenu_->addAction(rowAction);
        return layout;
    };

    const QString sliderName = tr("Шкала масштаба документа");
    auto* sliderRow = addZoomRow(sliderName, kZoomMenuTopPadding, kZoomSliderBottomPadding);
    zoomSlider_ = new ZoomSlider(sliderRow->parentWidget());
    zoomSlider_->setAccessibleName(sliderName);
    zoomSlider_->setValue(zoomPercent_);
    sliderRow->addWidget(zoomSlider_);
    sliderRow->parentWidget()->setFocusProxy(zoomSlider_);
    connect(zoomSlider_, &QSlider::valueChanged, this, &MainWindow::setZoomPercent);

    const QString inputName = tr("Масштаб документа в процентах");
    auto* valuesRow = addZoomRow(inputName, 0, kZoomValuesBottomPadding);
    const auto addEndpoint = [this, valuesRow](int percent, Qt::Alignment alignment) {
        auto* label = new ZoomLimitLabel(tr("%1%").arg(percent), valuesRow->parentWidget());
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        label->setAlignment(alignment | Qt::AlignTop);
        valuesRow->addWidget(label, 1);
    };
    addEndpoint(kMinimumZoom, Qt::AlignLeft);
    zoomPercentInput_ = new ZoomPercentInput(valuesRow->parentWidget());
    zoomPercentInput_->setObjectName(QStringLiteral("zoomPercentInput"));
    zoomPercentInput_->setAccessibleName(inputName);
    zoomPercentInput_->setButtonSymbols(QAbstractSpinBox::NoButtons);
    zoomPercentInput_->setRange(kMinimumZoom, kMaximumZoom);
    zoomPercentInput_->setAlignment(Qt::AlignCenter);
    zoomPercentInput_->setKeyboardTracking(false);
    zoomPercentInput_->setValue(zoomPercent_);
    valuesRow->addWidget(zoomPercentInput_, 0, Qt::AlignVCenter);
    valuesRow->parentWidget()->setFocusProxy(zoomPercentInput_);
    connect(zoomPercentInput_, &QSpinBox::valueChanged, this, &MainWindow::setZoomPercent);
    addEndpoint(kMaximumZoom, Qt::AlignRight);
    zoomMenu->setInputField(*zoomPercentInput_);
    refreshZoomMenuInputAppearance();

    zoomMenu_->addSeparator();
    zoomMenu_->addAction(action("zoomInAction"));
    zoomMenu_->addAction(action("zoomOutAction"));
    zoomMenu_->addAction(action("resetZoomAction"));
}

void MainWindow::setRecentDocuments(const QStringList& paths) { recentDocuments_ = paths; }

void MainWindow::populateRecentDocumentsMenu(QMenu& menu) {
    menu.clear();
    if (recentDocuments_.isEmpty()) {
        menu.addAction(tr("Нет недавних документов"))->setEnabled(false);
        return;
    }

    menu.ensurePolished();
    const auto& parent = titleBar_->commandMenu();
    const QRect screen = parent.screen()->availableGeometry();
    const int space = std::max(screen.right() - parent.geometry().right(),
                               parent.geometry().left() - screen.left());
    const int inset = menu.style()->pixelMetric(QStyle::PM_MenuPanelWidth, nullptr, &menu) +
                      menu.property("notexMenuSymmetricContentMargin").toInt();
    const QFontMetricsF metrics(contextMenuFont(*qApp));
    const QString clearText = tr("Очистить список последних документов");
    const int width = std::max(space - 2 * inset, qCeil(metrics.horizontalAdvance(clearText)));
    for (const auto& path : recentDocuments_) {
        const QString full = QDir::toNativeSeparators(path);
        QString label = metrics.elidedText(full, Qt::ElideMiddle, width);
        const bool shortened = label != full;
        auto* action = menu.addAction(label.replace(QLatin1Char('&'), QStringLiteral("&&")), this,
                                      [this, path] { emit recentDocumentRequested(path); });
        if (shortened)
            action->setToolTip(full);
    }
    menu.addSeparator();
    menu.addAction(clearText, this, &MainWindow::clearRecentDocumentsRequested);
}

void MainWindow::refreshZoomMenuInputAppearance() {
    const QFont menuFont = contextMenuFont(*qApp);
    zoomPercentInput_->parentWidget()->setFont(menuFont);
    static_cast<ZoomPercentInput*>(zoomPercentInput_)
        ->applyAppearance(findPanelAppearance(*qApp), menuFont);
    zoomMenu_->update();
}

bool MainWindow::isSettingsPageOpen() const noexcept {
    return workspaceStack_ && settingsPage_ && workspaceStack_->currentWidget() == settingsPage_;
}

void MainWindow::showSettingsPage() {
    if (isSettingsPageOpen())
        return;
    settingsPage();
    settingsReturnFocus_ = QApplication::focusWidget();
    if (settingsReturnFocus_ && !isOwnedBy(settingsReturnFocus_, this))
        settingsReturnFocus_.clear();
    settingsReturnDocument_ = activeDocument();
    if (editor_) {
        settingsReturnScroll_ =
            QPoint(editor_->horizontalScrollBar()->value(), editor_->verticalScrollBar()->value());
    }
    saveDocumentPanels();
    panelDocument_ = nullptr;
    settingsRenameWasVisible_ = renameFilePanel_->isVisible();
    settingsRenameInput_ = renameFilePanel_->inputText();
    findDialog_->hide();
    goToLinePanel_->hide();
    renameFilePanel_->hide();
    dismissSaveRequiredNotification();
    if (searchNotification_)
        searchNotification_->dismissImmediately();
    if (fileNotification_)
        fileNotification_->dismissImmediately();
    if (editorShadowOverlay_)
        editorShadowOverlay_->hide();
    titleBar_->setDocumentNavigationVisible(false);
    commandBar_->hide();
    statusBar()->hide();
    workspaceStack_->setCurrentWidget(settingsPage_);
    updateEditActions();
    titleBar_->settingsSearchEdit()->setFocus();
}

void MainWindow::returnToEditor() {
    if (!isSettingsPageOpen())
        return;
    settingsPageNavigation_ = settingsPage_->navigationState();
    workspaceStack_->setCurrentWidget(documentStack_);
    titleBar_->setDocumentNavigationVisible(true);
    // Порядок и состав команд уже обновились по сигналу изменения общих настроек.
    updateCommandBarVisibility();
    statusBar()->setVisible(statusBarAction_->isChecked());
    updateFileChangeIndicator();
    if (auto* document = activeDocument()) {
        switchDocumentPanels(document);
        if (settingsRenameWasVisible_ && document == settingsReturnDocument_) {
            renameActiveDocumentFile();
            renameFilePanel_->showForFile(settingsRenameInput_);
            updateFileRenameValidation();
        }
    }
    settingsRenameWasVisible_ = false;
    updateEditActions();
    updateEditorShadowOverlay();
    const auto document = settingsReturnDocument_;
    const auto scroll = settingsReturnScroll_;
    const auto focus = settingsReturnFocus_;
    if (document && activeDocument() == document) {
        document->editor()->horizontalScrollBar()->setValue(scroll.x());
        document->editor()->verticalScrollBar()->setValue(scroll.y());
    }
    if (focus && !focus->isHidden())
        focus->setFocus();
    else if (editor_)
        editor_->setFocus();
    settingsReturnFocus_.clear();
    settingsReturnDocument_.clear();
    // Страница и встроенные редакторы больше не удерживают память после выхода.
    // Отложенное удаление безопасно и при выходе из сигнала её дочернего поля.
    workspaceStack_->removeWidget(settingsPage_);
    settingsPage_->setObjectName(QString());
    for (auto* child : settingsPage_->findChildren<QWidget*>())
        child->setObjectName(QString());
    settingsPage_->deleteLater();
    settingsPage_ = nullptr;
}

void MainWindow::createStatusBar() {
    QStatusBar* bar = statusBar();
    bar->setObjectName(QStringLiteral("statusBar"));
    QPalette statusBarPalette = bar->palette();
    statusBarPalette.setColor(QPalette::Window, statusBarBackgroundColor());
    statusBarPalette.setColor(QPalette::WindowText, statusTextColor());
    statusBarPalette.setColor(QPalette::Midlight,
                              appearanceColor(*qApp, AppearanceColorRole::StatusBarHighlight));
    bar->setPalette(statusBarPalette);
    bar->setSizeGripEnabled(false);
    // QMainWindow по умолчанию игнорирует минимальную ширину строки состояния.
    bar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    bar->setStyleSheet(QStringLiteral("#statusBar::item { border: none; }"));
    bar->setBackgroundRole(QPalette::Window);
    bar->setAutoFillBackground(true);
    bar->setProperty("notexEdgePadding", kStatusEdgePadding);
    bar->setProperty("notexStatusBarHeight", kStatusBarHeight);
    bar->setProperty("notexHighlightHeight", kStatusHighlightHeight);
    bar->setProperty("notexHighlightTopMargin",
                     kStatusVerticalMargin + kStatusContentVerticalOffset);
    bar->setProperty("notexHighlightBottomMargin",
                     kStatusVerticalMargin - kStatusContentVerticalOffset);
    bar->setProperty("notexTextTopMargin",
                     kStatusTextVerticalMargin + kStatusContentVerticalOffset);
    bar->setProperty("notexTextBottomMargin",
                     kStatusTextVerticalMargin - kStatusContentVerticalOffset);
    bar->setProperty("notexTextBaseline",
                     kDefaultStatusTextBaseline + kStatusContentVerticalOffset);
    bar->setProperty("notexUppercaseHeight", kDefaultStatusUppercaseHeight);
    bar->setProperty("notexContentVerticalOffset", kStatusContentVerticalOffset);
    bar->setProperty("notexBarRelativeContents", true);
    bar->setFixedHeight(kStatusBarHeight);
    const QFont statusFont = defaultStatusBarFont();
    bar->setFont(statusFont);
    bar->setProperty("notexStatusBarVisualFont", statusFont);

    auto* fileChange = new FileChangeLabel(bar);
    fileChangeLabel_ = fileChange;
    auto* filePathStatusLabel = new StatusActionLabel(bar);
    filePathLabel_ = filePathStatusLabel;
    auto* positionStatusLabel = new StatusTextLabel(bar);
    positionLabel_ = positionStatusLabel;
    characterCountLabel_ = new StatusTextLabel(bar);
    wordCountLabel_ = new StatusTextLabel(bar);
    auto* lineCountStatusLabel = new StatusTextLabel(bar);
    lineCountLabel_ = lineCountStatusLabel;
    inputModeLabel_ = new StatusTextLabel(bar);
    auto* zoomStatusLabel = new StatusActionLabel(bar);
    auto* encodingStatusLabel = new StatusActionLabel(bar);
    auto* lineEndingStatusLabel = new StatusActionLabel(bar);
    zoomLabel_ = zoomStatusLabel;
    encodingLabel_ = encodingStatusLabel;
    lineEndingLabel_ = lineEndingStatusLabel;

    filePathLabel_->setObjectName(QStringLiteral("filePathLabel"));
    filePathStatusLabel->setHighlightTextOnly(true);
    positionLabel_->setObjectName(QStringLiteral("positionLabel"));
    characterCountLabel_->setObjectName(QStringLiteral("characterCountLabel"));
    wordCountLabel_->setObjectName(QStringLiteral("wordCountLabel"));
    lineCountLabel_->setObjectName(QStringLiteral("lineCountLabel"));
    inputModeLabel_->setObjectName(QStringLiteral("inputModeLabel"));
    zoomLabel_->setObjectName(QStringLiteral("zoomLabel"));
    encodingLabel_->setObjectName(QStringLiteral("encodingLabel"));
    lineEndingLabel_->setObjectName(QStringLiteral("lineEndingLabel"));
    filePathLabel_->setToolTip(tr("Действия с файлом"));
    filePathLabel_->setAccessibleName(tr("Путь к документу"));
    zoomLabel_->setToolTip(tr("Изменить масштаб"));
    zoomLabel_->setAccessibleName(tr("Масштаб документа"));
    encodingLabel_->setToolTip(tr("Выбрать кодировку"));
    encodingLabel_->setAccessibleName(tr("Кодировка документа"));
    lineEndingLabel_->setToolTip(tr("Выбрать окончания строк"));
    lineEndingLabel_->setAccessibleName(tr("Окончания строк документа"));

    filePathStatusMenu_ = new QMenu(this);
    filePathStatusMenu_->setObjectName(QStringLiteral("statusFilePathMenu"));
    setContextMenuCornerRadiusRoles(*filePathStatusMenu_, CornerRadiusRole::FilePathMenu,
                                    CornerRadiusRole::FilePathMenuItem);
    filePathStatusMenu_->setProperty("notexSymmetricTextMargins", true);
    copyFilePathAction_ = filePathStatusMenu_->addAction(tr("Копировать путь"));
    copyFilePathAction_->setObjectName(QStringLiteral("copyFilePathAction"));
    copyFileNameAction_ = filePathStatusMenu_->addAction(tr("Копировать название"));
    copyFileNameAction_->setObjectName(QStringLiteral("copyFileNameAction"));
    renameFileAction_ = filePathStatusMenu_->addAction(tr("Переименовать файл"));
    renameFileAction_->setObjectName(QStringLiteral("renameFileAction"));
    reloadFileAction_ = filePathStatusMenu_->addAction(tr("Перезагрузить с диска"));
    reloadFileAction_->setObjectName(QStringLiteral("reloadFileAction"));
    reloadEncodingMenu_ = filePathStatusMenu_->addMenu(tr("Перечитать в кодировке"));
    reloadEncodingMenu_->setObjectName(QStringLiteral("reloadEncodingMenu"));
    populateEncodingMenu(*reloadEncodingMenu_, true);
    filePathStatusMenu_->addSeparator();
    openFileFolderAction_ = filePathStatusMenu_->addAction(tr("Открыть папку с файлом"));
    openFileFolderAction_->setObjectName(QStringLiteral("openFileFolderAction"));
    connect(copyFilePathAction_, &QAction::triggered, this, &MainWindow::copyActiveDocumentPath);
    connect(copyFileNameAction_, &QAction::triggered, this, &MainWindow::copyActiveDocumentName);
    connect(renameFileAction_, &QAction::triggered, this, &MainWindow::renameActiveDocumentFile);
    connect(reloadFileAction_, &QAction::triggered, this, &MainWindow::fileReloadRequested);
    connect(openFileFolderAction_, &QAction::triggered, this,
            &MainWindow::openActiveDocumentFolder);

    fileChangeMenu_ = new QMenu(this);
    fileChangeMenu_->setObjectName(QStringLiteral("fileChangeMenu"));
    setContextMenuCornerRadiusRoles(*fileChangeMenu_, CornerRadiusRole::FilePathMenu,
                                    CornerRadiusRole::FilePathMenuItem);
    fileChangeMenu_->setProperty("notexSymmetricTextMargins", true);
    fileChangeMenu_->addAction(reloadFileAction_->text(), this, &MainWindow::fileReloadRequested);
    fileChange->setActivationCallback([this] {
        if (statusBarSettings(*qApp).reloadOnClick) {
            emit fileReloadRequested();
            return;
        }
        const auto size = fileChangeMenu_->sizeHint();
        const int x = qMin(0, statusBar()->width() - fileChangeLabel_->x() - size.width());
        fileChangeMenu_->popup(fileChangeLabel_->mapToGlobal(QPoint(x, -size.height())));
    });

    encodingStatusMenu_ = new QMenu(this);
    encodingStatusMenu_->setObjectName(QStringLiteral("statusEncodingMenu"));
    populateEncodingMenu(*encodingStatusMenu_, false);
    lineEndingStatusMenu_ = new QMenu(this);
    lineEndingStatusMenu_->setObjectName(QStringLiteral("statusLineEndingMenu"));
    setContextMenuCornerRadiusRoles(*lineEndingStatusMenu_, CornerRadiusRole::LineEndingMenu,
                                    CornerRadiusRole::LineEndingMenuItem);
    lineEndingStatusMenu_->setProperty("notexSymmetricTextMargins", true);
    lineEndingStatusMenu_->addAction(crlfAction_);
    lineEndingStatusMenu_->addAction(lfAction_);
    lineEndingStatusMenu_->addAction(crAction_);
    filePathStatusLabel->setActivationCallback([this] { showFilePathStatusMenu(); });
    zoomStatusLabel->setActivationCallback([this] { showZoomStatusMenu(); });
    encodingStatusLabel->setActivationCallback([this] { showEncodingStatusMenu(); });
    lineEndingStatusLabel->setActivationCallback([this] { showLineEndingStatusMenu(); });

    for (QLabel* label :
         {fileChangeLabel_, filePathLabel_, positionLabel_, characterCountLabel_, wordCountLabel_,
          lineCountLabel_, inputModeLabel_, zoomLabel_, encodingLabel_, lineEndingLabel_}) {
        QPalette labelPalette = label->palette();
        labelPalette.setColor(QPalette::WindowText, statusTextColor());
        labelPalette.setColor(QPalette::Midlight,
                              appearanceColor(*qApp, AppearanceColorRole::StatusBarHighlight));
        label->setPalette(labelPalette);
        label->setFont(statusFont);
        label->setTextFormat(Qt::PlainText);
        label->setSizePolicy(label == filePathLabel_ ? QSizePolicy::Preferred : QSizePolicy::Fixed,
                             QSizePolicy::Preferred);
        label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        label->setContentsMargins(kStatusItemHorizontalPadding, 0, kStatusItemHorizontalPadding, 0);
    }

    auto* emptyStatusSpace = new QWidget(bar);
    emptyStatusSpace->setObjectName(QStringLiteral("statusBarEmptySpace"));
    emptyStatusSpace->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    emptyStatusSpace->setFocusPolicy(Qt::ClickFocus);
    applyStatusBarLayout(*bar);
    applyStatusBarFont(statusFont);
}

void MainWindow::populateEncodingMenu(QMenu& menu, const bool reload) {
    using Encoding = core::TextEncoding;
    const auto applyStyle = [](QMenu& target) {
        target.setProperty("notexSymmetricTextMargins", true);
        setContextMenuCornerRadiusRoles(target, CornerRadiusRole::EncodingMenu,
                                        CornerRadiusRole::EncodingMenuItem);
    };
    applyStyle(menu);
    menu.setProperty("notexScrollableSubmenus", true);
    auto* group = reload ? nullptr : new QActionGroup(&menu);
    QHash<core::TextEncoding, QAction*> actions;
    const auto addEncoding = [&](QMenu& target, const core::TextEncoding encoding) {
        if (QAction* existing = actions.value(encoding)) {
            target.addAction(existing);
            return;
        }
        QAction* action = target.addAction(encoding == Encoding::Utf8Bom ? tr("UTF-8 с BOM")
                                                                         : encodingLabel(encoding));
        if (group) {
            action->setCheckable(true);
            group->addAction(action);
        }
        connect(action, &QAction::triggered, this, [this, encoding, reload] {
            if (reload) {
                emit fileReloadWithEncodingRequested(encoding);
            } else {
                emit encodingChangeRequested(encoding);
            }
        });
        actions.insert(encoding, action);
    };
    for (const auto encoding :
         {Encoding::Utf8, Encoding::Utf8Bom, Encoding::Windows1251, Encoding::Utf16LeBom,
          Encoding::Utf16BeBom, Encoding::Windows1252}) {
        addEncoding(menu, encoding);
    }

    QMenu* more = menu.addMenu(tr("Больше кодировок"));
    more->setObjectName(QStringLiteral("extendedEncodingMenu"));
    applyStyle(*more);
    for (const auto& entry : core::legacyEncodings()) {
        addEncoding(*more, entry.encoding);
    }
    if (!reload) {
        encodingActions_ = std::move(actions);
    }
}

void MainWindow::showFilePathStatusMenu() {
    const DocumentView* document = activeDocument();
    if (!document || !filePathStatusMenu_) {
        return;
    }
    if (!document->state().hasFilePath()) {
        showSaveRequiredNotification();
        return;
    }

    const QFileInfo information(document->state().filePath());
    const bool fileExists = information.exists() && information.isFile();
    copyFilePathAction_->setEnabled(true);
    copyFileNameAction_->setEnabled(true);
    renameFileAction_->setEnabled(fileExists);
    reloadFileAction_->setEnabled(fileExists);
    openFileFolderAction_->setEnabled(information.absoluteDir().exists());

    reloadEncodingMenu_->setEnabled(fileExists);
    const QSize menuSize = filePathStatusMenu_->sizeHint();
    const auto area = filePathLabel_->contentsRect();
    const int x =
        statusBarSettings(*qApp).pathOnRight ? area.right() + 1 - menuSize.width() : area.left();
    const QPoint menuPosition = filePathLabel_->mapToGlobal(QPoint(x, -menuSize.height()));
    filePathStatusMenu_->popup(menuPosition);
}

void MainWindow::showSaveRequiredNotification() {
    if (saveRequiredNotification_ && saveRequiredNotification_->isVisible()) {
        if (!saveRequiredNotification_->isDismissing()) {
            saveRequiredNotification_->dismissAnimated();
        }
        return;
    }

    if (!saveRequiredNotification_) {
        saveRequiredNotification_ = new TransientNotification(this);
        saveRequiredNotification_->setObjectName(QStringLiteral("saveRequiredNotification"));
        saveRequiredNotification_->setTextAppearance(notificationFont_, notificationTextColor());
        saveRequiredNotification_->setCornerRadius(
            cornerRadius(*qApp, CornerRadiusRole::SaveRequiredNotification));
    }

    saveRequiredNotification_->setMessage(tr("Сначала сохраните файл!"));
    positionSaveRequiredNotification();
    saveRequiredNotification_->showAnimated();
}

void MainWindow::dismissSaveRequiredNotification() {
    if (saveRequiredNotification_ && saveRequiredNotification_->isVisible()) {
        saveRequiredNotification_->dismissAnimated();
    }
}

void MainWindow::positionSaveRequiredNotification() {
    if (!saveRequiredNotification_) {
        return;
    }

    saveRequiredNotification_->adjustSize();
    const int lowerBoundary = statusBar()->isVisible() ? statusBar()->geometry().top() : height();
    const int y =
        std::max(0, lowerBoundary - saveRequiredNotification_->height() - kNotificationEdgeInset);
    saveRequiredNotification_->move(mapToGlobal(QPoint(kNotificationEdgeInset, y)));
    saveRequiredNotification_->setProperty("notexAnchoredAtBottomLeft", true);
}

void MainWindow::showZoomStatusMenu() { showStatusMenu(zoomMenu_, zoomLabel_); }

void MainWindow::showEncodingStatusMenu() { showStatusMenu(encodingStatusMenu_, encodingLabel_); }

void MainWindow::showLineEndingStatusMenu() {
    showStatusMenu(lineEndingStatusMenu_, lineEndingLabel_);
}

void MainWindow::showStatusMenu(QMenu* menu, QLabel* anchor) {
    if (menu == nullptr || anchor == nullptr || !anchor->isVisible()) {
        return;
    }

    const QSize menuSize = menu->sizeHint();
    const int x = statusBarSettings(*qApp).pathOnRight ? 0 : anchor->width() - menuSize.width();
    const QPoint menuPosition = anchor->mapToGlobal(QPoint(x, -menuSize.height()));
    menu->popup(menuPosition);
}

void MainWindow::copyActiveDocumentPath() {
    const DocumentView* document = activeDocument();
    if (!document || !document->state().hasFilePath()) {
        return;
    }

    const QString absolutePath =
        QDir::toNativeSeparators(QFileInfo(document->state().filePath()).absoluteFilePath());
    QApplication::clipboard()->setText(absolutePath);
}

void MainWindow::copyActiveDocumentName() {
    const DocumentView* document = activeDocument();
    if (!document || !document->state().hasFilePath()) {
        return;
    }

    QApplication::clipboard()->setText(QFileInfo(document->state().filePath()).fileName());
}

void MainWindow::renameActiveDocumentFile() {
    const DocumentView* document = activeDocument();
    if (!document || !document->state().hasFilePath()) {
        return;
    }

    const QFileInfo information(document->state().filePath());
    renameFilePanel_->showForFile(information.fileName());
    if (!renameDirectoryWatcher_) {
        renameDirectoryWatcher_ = new QFileSystemWatcher(this);
        connect(renameDirectoryWatcher_, &QFileSystemWatcher::directoryChanged, this,
                &MainWindow::updateFileRenameValidation);
    }
    if (!renameDirectoryWatcher_->directories().contains(information.absolutePath())) {
        renameDirectoryWatcher_->addPath(information.absolutePath());
    }
    updateFileRenameValidation();
    positionDocumentActionPanels();
}

void MainWindow::openActiveDocumentFolder() {
    const DocumentView* document = activeDocument();
    if (!document || !document->state().hasFilePath()) {
        return;
    }

    const QString folderPath = QFileInfo(document->state().filePath()).absolutePath();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(folderPath))) {
        showFolderOpenError(folderPath);
    }
}

void MainWindow::configureEditor(DocumentView* document) {
    TextEditor* editor = document->editor();
    editor->setCornerBackgroundColors(editorTopBackgroundColor(), statusBarBackgroundColor());
    editor->setContextMenuPolicy(Qt::CustomContextMenu);

    connect(editor->document(), &QTextDocument::blockCountChanged, this,
            [this, document](const int count) {
                if (document == activeDocument() && goToLinePanel_->isVisible()) {
                    goToLinePanel_->setMaximumLine(count);
                }
            });
    connect(document, &DocumentView::modificationChanged, this,
            [this, document] { refreshDocument(document); });
    connect(editor, &QTextEdit::cursorPositionChanged, this, [this, document] {
        if (document == activeDocument()) {
            updateCursorPosition();
        }
    });
    connect(editor, &QTextEdit::selectionChanged, this, [this, document] {
        if (document == activeDocument()) {
            updateTextStatistics(*document);
        }
    });
    connect(document, &DocumentView::textStatisticsChanged, this, [this, document] {
        if (document == activeDocument()) {
            updateTextStatistics(*document);
            updateCursorPosition();
        }
    });
    connect(editor, &TextEditor::overwriteModeChanged, this, [this, document](const bool) {
        if (document == activeDocument()) {
            updateStatusBar();
        }
    });
    connect(editor, &QTextEdit::copyAvailable, this, [this, document](const bool available) {
        if (document != activeDocument() || isSettingsPageOpen())
            return;
        cutAction_->setEnabled(available);
        copyAction_->setEnabled(available);
        deleteAction_->setEnabled(available);
    });
    connect(editor, &QTextEdit::undoAvailable, this, [this, document](const bool available) {
        if (document == activeDocument() && !isSettingsPageOpen())
            undoAction_->setEnabled(available);
    });
    connect(editor, &QTextEdit::customContextMenuRequested, this,
            [this, document](const QPoint& position) {
                if (document == activeDocument()) {
                    showEditorContextMenu(position);
                }
            });
}

void MainWindow::handleActiveTabChanged(const int index) {
    returnToEditor();
    if (index < 0 || index >= documentCount()) {
        return;
    }

    documentStack_->setCurrentIndex(index);
    DocumentView* document = documentAt(index);
    if (editor_ == document->editor()) {
        return;
    }
    fileChangeMenu_->close();
    if (saveRequiredNotification_ && saveRequiredNotification_->isVisible()) {
        saveRequiredNotification_->dismissImmediately();
    }
    if (searchNotification_ && searchNotification_->isVisible()) {
        searchNotification_->dismissImmediately();
    }
    if (fileNotification_) {
        fileNotification_->dismissImmediately();
    }
    renameFilePanel_->hide();
    switchDocumentPanels(document);
    editor_ = document->editor();
    updateEditorShadowOverlay();
    updateFileChangeIndicator();
    refreshDocument(document);
    updateEditActions();
    editor_->setFocus();
}

void MainWindow::saveDocumentPanels() {
    if (panelDocument_) {
        DocumentPanelState& state = documentPanels_[panelDocument_];
        state.search = findDialog_->documentState();
        state.lineInput = goToLinePanel_->inputText();
        state.lineVisible = goToLinePanel_->isVisible() && !goToLinePanel_->isDismissing();
        state.lastSearchText = lastSearchText_;
        state.lastSearchCaseSensitive = lastSearchCaseSensitive_;
        state.lastSearchWholeWords = lastSearchWholeWords_;
    }
}

void MainWindow::switchDocumentPanels(DocumentView* document) {
    saveDocumentPanels();
    if (panelDocument_ && closeDocumentPanelsOnSwitchAction_->isChecked()) {
        auto& state = documentPanels_[panelDocument_];
        state.search.visible = false;
        state.lineVisible = false;
    }
    panelDocument_ = document;
    const DocumentPanelState state = documentPanels_.value(document);
    // Восстановление полей испускает searchParametersChanged. Это смена документа,
    // а не изменение пользовательского запроса: подсветку в других вкладках сохраняем.
    const QSignalBlocker blocker(findDialog_);
    findDialog_->restoreDocumentState(state.search);
    goToLinePanel_->restoreForLine(state.lineInput, document->editor()->document()->blockCount(),
                                   state.lineVisible);
    lastSearchText_ = state.lastSearchText;
    lastSearchCaseSensitive_ = state.lastSearchCaseSensitive;
    lastSearchWholeWords_ = state.lastSearchWholeWords;
    if (state.search.visible)
        positionFindPanel();
    if (state.lineVisible)
        positionDocumentActionPanels();
}

void MainWindow::handleTabMoved(const int from, const int to) {
    if (from < 0 || to < 0 || from >= documentCount() || to >= documentCount()) {
        return;
    }

    QWidget* moved = documentStack_->widget(from);
    documentStack_->removeWidget(moved);
    documentStack_->insertWidget(to, moved);
    handleActiveTabChanged(tabBar_->currentIndex());
}

void MainWindow::updateTabPresentation(DocumentView* document) {
    const int index = indexOf(document);
    if (index < 0) {
        return;
    }

    const QString modifiedMarker = document->isModified() ? QStringLiteral("*") : QString();
    const QString fullName = modifiedMarker + document->displayName();
    const QString tabText = document->isPinned() ? modifiedMarker : fullName;
    if (tabBar_->tabText(index) != tabText) {
        tabBar_->setTabText(index, tabText);
    }
    if (document->isPinned()) {
        if (tabBar_->tabIcon(index).isNull()) {
            tabBar_->setTabIcon(index, pinnedDocumentIcon());
        }
    } else if (!tabBar_->tabIcon(index).isNull()) {
        tabBar_->setTabIcon(index, {});
    }

    QString toolTip = fullName;
    if (document->state().hasFilePath()) {
        toolTip +=
            QStringLiteral("\n") +
            QDir::toNativeSeparators(QFileInfo(document->state().filePath()).absoluteFilePath());
    }
    if (tabBar_->tabToolTip(index) != toolTip) {
        tabBar_->setTabToolTip(index, toolTip);
    }
}

void MainWindow::updateWindowTitle() {
    const DocumentView* document = activeDocument();
    if (!document) {
        setWindowTitle(QStringLiteral("NoteX"));
        return;
    }

    const QString modifiedMarker = document->isModified() ? QStringLiteral("*") : QString();
    setWindowTitle(tr("%1%2 — NoteX").arg(modifiedMarker, document->displayName()));
}

void MainWindow::updateStatusBar() {
    const DocumentView* document = activeDocument();
    if (!positionLabel_ || !document || !editor_) {
        if (filePathLabel_) {
            filePathLabel_->setText(tr("Не сохранен"));
            positionLabel_->setText({});
            characterCountLabel_->setText({});
            wordCountLabel_->setText({});
            lineCountLabel_->setText({});
            displayed_ = {};
            if (!inputModeLabel_->text().isEmpty()) {
                inputModeLabel_->setText({});
                applyStatusBarLayout(*statusBar());
            }
            zoomLabel_->setText(tr("%1%").arg(zoomPercent_));
            encodingLabel_->setText({});
            lineEndingLabel_->setText({});
        }
        return;
    }

    if (document->state().hasFilePath()) {
        const QString absolutePath =
            QDir::toNativeSeparators(QFileInfo(document->state().filePath()).absoluteFilePath());
        filePathLabel_->setText(absolutePath);
        filePathLabel_->setToolTip(absolutePath);
    } else {
        filePathLabel_->setText(tr("Не сохранен"));
        filePathLabel_->setToolTip({});
    }

    updateCursorPosition();
    updateTextStatistics(*document);
    const bool wasOverwriting = !inputModeLabel_->text().isEmpty();
    const bool modeChanged = editor_->overwriteMode() != wasOverwriting;
    if (modeChanged)
        inputModeLabel_->setText(editor_->overwriteMode() ? tr("OVR") : QString{});
    zoomLabel_->setText(tr("%1%").arg(zoomPercent_));
    encodingLabel_->setText(encodingLabel(document->state().encoding()));
    lineEndingLabel_->setText(lineEndingLabel(document->state().lineEnding()));
    if (modeChanged)
        applyStatusBarLayout(*statusBar());
}

void MainWindow::updateCursorPosition() {
    const QTextCursor cursor = editor_->textCursor();
    const int line = cursor.blockNumber() + 1;
    const int column = cursor.positionInBlock() + 1;
    if (displayed_.line == line && displayed_.column == column)
        return;
    displayed_.line = line;
    displayed_.column = column;
    positionLabel_->setText(tr("Стр: %1, стлб: %2").arg(line).arg(column));
}

void MainWindow::updateTextStatistics(const DocumentView& document) {
    const QTextCursor cursor = document.editor()->textCursor();
    const int selectionLength = cursor.selectionEnd() - cursor.selectionStart();
    int selectedLineBreaks = 0;
    if (selectionLength > 0) {
        const QTextBlock firstSelectedBlock =
            editor_->document()->findBlock(cursor.selectionStart());
        const QTextBlock lastSelectedBlock = editor_->document()->findBlock(cursor.selectionEnd());
        if (firstSelectedBlock.isValid() && lastSelectedBlock.isValid()) {
            selectedLineBreaks = lastSelectedBlock.blockNumber() - firstSelectedBlock.blockNumber();
        }
    }
    const bool selection = selectionLength > 0;
    const bool changedMode = displayed_.selection != selection;
    const int characters =
        selection ? selectionLength - selectedLineBreaks : document.characterCount();
    const int words = selection ? document.selectedWordCount() : document.wordCount();
    const int lines = selection ? selectedLineBreaks + 1 : editor_->document()->blockCount();
    if (changedMode || characters != displayed_.characters)
        characterCountLabel_->setText(
            (selection ? tr("*Симв: %1") : tr("Симв: %1")).arg(characters));
    if (changedMode || words != displayed_.words)
        wordCountLabel_->setText((selection ? tr("*Слов: %1") : tr("Слов: %1")).arg(words));
    if (changedMode || lines != displayed_.lines)
        lineCountLabel_->setText((selection ? tr("*Строк: %1") : tr("Строк: %1")).arg(lines));
    displayed_.selection = selection;
    displayed_.characters = characters;
    displayed_.words = words;
    displayed_.lines = lines;
}

void MainWindow::updateEditActions() {
    const bool hasEditor = editor_ != nullptr && !isSettingsPageOpen();
    const bool hasSelection = hasEditor && editor_->textCursor().hasSelection();
    undoAction_->setEnabled(hasEditor && editor_->document()->isUndoAvailable());
    cutAction_->setEnabled(hasSelection);
    copyAction_->setEnabled(hasSelection);
    deleteAction_->setEnabled(hasSelection);
    const auto* clipboardData = hasEditor ? QApplication::clipboard()->mimeData() : nullptr;
    pasteAction_->setEnabled(clipboardData && clipboardData->hasText());
    if (selectAllAction_)
        selectAllAction_->setEnabled(hasEditor);
}

void MainWindow::showEditorContextMenu(const QPoint& position) {
    if (!editor_) {
        return;
    }
    updateEditActions();
    rightToLeftAction_->setChecked(editor_->textDirection() == Qt::RightToLeft);
    QMenu menu(this);
    setContextMenuCornerRadiusRoles(menu, CornerRadiusRole::EditorContextMenu,
                                    CornerRadiusRole::EditorContextMenuItem);
    menu.setObjectName(QStringLiteral("editorContextMenu"));
    for (const auto& name : visibleMenuFunctionOrder(*qApp, MenuSurface::EditorContextMenu)) {
        if (name == kMenuSeparatorId) {
            menu.addSeparator();
        } else if (auto* command = findChild<QAction*>(name, Qt::FindDirectChildrenOnly)) {
            menu.addAction(command);
        }
    }
    const QTextCursor selection = editor_->textCursor();
    const auto settings = documentSettings(*qApp);
    QAction* search = nullptr;
    if (selection.hasSelection()) {
        if (!menu.isEmpty()) {
            menu.addSeparator();
        }
        search = menu.addAction(tr("Поиск в интернете"));
        search->setObjectName(QStringLiteral("webSearchAction"));
        search->setEnabled(settings.webSearchEngine != WebSearchEngine::Custom ||
                           isValidWebSearchTemplate(settings.webSearchTemplate));
    }
    if (menu.isEmpty() || menu.exec(editor_->mapToGlobal(position)) != search || !search) {
        return;
    }
    const QUrl url = webSearchUrl(settings, selection.selectedText());
    if (url.isValid() && !QDesktopServices::openUrl(url)) {
        showMessage(MessageKind::OpenError, tr("Не удалось открыть поиск"),
                    tr("Проверьте, что в системе выбран браузер по умолчанию."));
    }
}

void MainWindow::applyMenuVisibilitySettings() {
    if (!commandBar_) {
        return;
    }
    commandBar_->setCommandOrder(menuFunctionOrder(*qApp, MenuSurface::CommandBar));
    for (const auto& group : menuFunctionGroups(MenuSurface::CommandBar)) {
        for (const auto& name : group) {
            commandBar_->setCommandVisible(
                findChild<QAction*>(name, Qt::FindDirectChildrenOnly),
                menuFunctionVisible(*qApp, MenuSurface::CommandBar, name));
        }
    }
    titleBar_->refreshColorScheme();
    applyPanelBackgroundColors();
    updateCommandBarVisibility();
}

void MainWindow::updateCommandBarVisibility() {
    const bool hidden = commandBarHidden(*qApp) || isSettingsPageOpen();
    if (commandBar_->isHidden() != hidden) {
        commandBar_->setVisible(!hidden);
        QTimer::singleShot(0, this, [this] {
            positionFindPanel();
            positionDocumentActionPanels();
            updateEditorShadowOverlay();
        });
    }
}

void MainWindow::showFindDialog() {
    returnToEditor();
    if (editor_) {
        if (searchNotification_) {
            searchNotification_->dismissImmediately();
        }
        goToLinePanel_->hide();
        findDialog_->showForFind(editor_->textCursor().selectedText());
        positionFindPanel();
    }
}

void MainWindow::showReplaceDialog() {
    returnToEditor();
    if (editor_) {
        if (searchNotification_) {
            searchNotification_->dismissImmediately();
        }
        goToLinePanel_->hide();
        findDialog_->showForReplace(editor_->textCursor().selectedText());
        positionFindPanel();
    }
}

QRect MainWindow::editorPanelArea() const {
    return QRect(documentStack_->mapTo(this, QPoint()), documentStack_->size());
}

void MainWindow::updateEditorPanelMinimum() {
    // Полностью развёрнутый поиск шире и выше панели перехода к строке.
    constexpr int panelMargins = 2 * kFindPanelEdgeInset;
    documentStack_->setMinimumSize(findDialog_->expandedPanelSize() +
                                   QSize(panelMargins, panelMargins));
}

void MainWindow::positionFindPanel() {
    if (!findDialog_ || !commandBar_) {
        return;
    }
    const QRect area = editorPanelArea();
    moveEditorPanel(*findDialog_, findDialog_->panelRect(), area, findPanelPosition_);
    positionSearchNotification();
}

void MainWindow::positionDocumentActionPanels() {
    if (!commandBar_ || !goToLinePanel_ || !renameFilePanel_) {
        return;
    }
    const int commandBottom = documentStack_->mapTo(this, QPoint()).y();
    const QRect area = editorPanelArea();
    moveEditorPanel(*goToLinePanel_, goToLinePanel_->panelRect(), area, goToLinePanelPosition_);
    renameFilePanel_->setAvailableWidth(width() - 2 * kFindPanelEdgeInset);
    const QRect renameSurface = renameFilePanel_->panelRect();
    const auto* bar = findChild<QStatusBar*>(QStringLiteral("statusBar"));
    const int bottom = bar && bar->isVisible() ? bar->mapTo(this, QPoint()).y() : height();
    renameFilePanel_->move(
        kFindPanelEdgeInset - renameSurface.left(),
        std::max(commandBottom, bottom - kFindPanelEdgeInset - renameSurface.bottom() - 1));
}

void MainWindow::showSearchNotification(const QString& message) {
    if (!searchNotification_) {
        searchNotification_ = new TransientNotification(this);
        searchNotification_->setObjectName(QStringLiteral("searchNotification"));
        searchNotification_->setTextAppearance(notificationFont_, notificationTextColor());
        searchNotification_->setCornerRadius(
            cornerRadius(*qApp, CornerRadiusRole::SaveRequiredNotification));
    }
    searchNotification_->setMessage(message);
    positionSearchNotification();
    searchNotification_->showAnimated();
}

void MainWindow::positionSearchNotification() {
    if (!searchNotification_ || !findDialog_) {
        return;
    }
    constexpr int kSearchNotificationGap = 8;
    searchNotification_->adjustSize();
    const QRect surface = findDialog_->panelRect().translated(findDialog_->pos());
    const int x = surface.left() + (surface.width() - searchNotification_->width()) / 2;
    const int below = surface.bottom() + 1 + kSearchNotificationGap;
    const int y = below + searchNotification_->height() - 1 <= editorPanelArea().bottom()
                      ? below
                      : surface.top() - kSearchNotificationGap - searchNotification_->height();
    searchNotification_->move(mapToGlobal(QPoint(x, y)));
}

void MainWindow::findNext() {
    returnToEditor();
    if (lastSearchText_.isEmpty()) {
        showFindDialog();
        return;
    }
    findText(lastSearchText_, SearchDirection::Forward, lastSearchCaseSensitive_,
             lastSearchWholeWords_);
}

void MainWindow::findPrevious() {
    returnToEditor();
    if (lastSearchText_.isEmpty()) {
        showFindDialog();
        return;
    }
    findText(lastSearchText_, SearchDirection::Backward, lastSearchCaseSensitive_,
             lastSearchWholeWords_);
}

bool MainWindow::findText(const QString& text, const SearchDirection direction,
                          const bool caseSensitive, const bool wholeWords,
                          const bool showNotFoundMessage) {
    if (!editor_ || text.isEmpty()) {
        return false;
    }

    lastSearchText_ = text;
    lastSearchCaseSensitive_ = caseSensitive;
    lastSearchWholeWords_ = wholeWords;

    QTextDocument::FindFlags flags;
    if (caseSensitive) {
        flags |= QTextDocument::FindCaseSensitively;
    }
    if (wholeWords) {
        flags |= QTextDocument::FindWholeWords;
    }
    if (direction == SearchDirection::Backward) {
        flags |= QTextDocument::FindBackward;
    }

    QTextCursor found = editor_->document()->find(text, editor_->textCursor(), flags);
    if (found.isNull()) {
        QTextCursor wrappedCursor(editor_->document());
        wrappedCursor.movePosition(direction == SearchDirection::Backward ? QTextCursor::End
                                                                          : QTextCursor::Start);
        const QTextCursor firstMatch = editor_->document()->find(text, wrappedCursor, flags);
        if (findDialog_->cyclicSearchEnabled()) {
            found = firstMatch;
        } else if (showNotFoundMessage) {
            showSearchNotification(firstMatch.isNull() ? tr("Совпадений не найдено")
                                   : direction == SearchDirection::Backward
                                       ? tr("Достигнуто начало документа")
                                       : tr("Достигнут конец документа"));
        }
    }

    if (found.isNull()) {
        if (showNotFoundMessage && findDialog_->cyclicSearchEnabled()) {
            showSearchNotification(tr("Совпадений не найдено"));
        }
        return false;
    }

    if (searchNotification_) {
        searchNotification_->dismissImmediately();
    }
    editor_->setTextCursor(found);
    editor_->ensureCursorVisible();
    return true;
}

void MainWindow::replaceText(const QString& text, const QString& replacement,
                             const bool caseSensitive, const bool wholeWords) {
    if (!editor_) {
        return;
    }
    if (selectionMatches(text, caseSensitive, wholeWords)) {
        QTextCursor cursor = editor_->textCursor();
        cursor.insertText(replacement);
        editor_->setTextCursor(cursor);
    }
    findText(text, SearchDirection::Forward, caseSensitive, wholeWords);
}

void MainWindow::replaceAllText(const QString& text, const QString& replacement,
                                const bool caseSensitive, const bool wholeWords) {
    if (!editor_ || text.isEmpty()) {
        return;
    }

    QTextDocument::FindFlags flags;
    if (caseSensitive) {
        flags |= QTextDocument::FindCaseSensitively;
    }
    if (wholeWords) {
        flags |= QTextDocument::FindWholeWords;
    }

    QTextCursor cursor(editor_->document());
    cursor.movePosition(QTextCursor::Start);
    cursor.beginEditBlock();
    int replacementCount = 0;
    while (true) {
        QTextCursor found = editor_->document()->find(text, cursor, flags);
        if (found.isNull()) {
            break;
        }
        found.insertText(replacement);
        cursor = found;
        ++replacementCount;
    }
    cursor.endEditBlock();

    lastSearchText_ = text;
    lastSearchCaseSensitive_ = caseSensitive;
    lastSearchWholeWords_ = wholeWords;
    showSearchNotification(replacementCount == 0 ? tr("Совпадений для замены не найдено")
                                                 : tr("Выполнено замен: %1").arg(replacementCount));
}

bool MainWindow::selectionMatches(const QString& text, const bool caseSensitive,
                                  const bool wholeWords) const {
    if (!editor_) {
        return false;
    }
    const QTextCursor cursor = editor_->textCursor();
    if (!cursor.hasSelection() || cursor.selectionEnd() - cursor.selectionStart() != text.size()) {
        return false;
    }
    QTextDocument::FindFlags flags;
    if (wholeWords)
        flags |= QTextDocument::FindWholeWords;
    if (caseSensitive) {
        flags |= QTextDocument::FindCaseSensitively;
    }
    const QTextCursor match = editor_->document()->find(text, cursor.selectionStart(), flags);
    return !match.isNull() && match.selectionStart() == cursor.selectionStart() &&
           match.selectionEnd() == cursor.selectionEnd();
}

void MainWindow::goToLine() {
    returnToEditor();
    if (!editor_) {
        return;
    }
    findDialog_->hide();
    goToLinePanel_->showForLine(editor_->textCursor().blockNumber() + 1,
                                editor_->document()->blockCount());
    positionDocumentActionPanels();
}

void MainWindow::setSettingsSaveHandler(std::function<bool()> handler) {
    settingsSaveHandler_ = std::move(handler);
}

QVariantMap MainWindow::persistentSettingsValues() const {
    auto values = settingsValues(ApplicationTheme::Light);
    values.insert(QStringLiteral("darkColors"), darkThemeColorChanges(*this));
    values.insert(QStringLiteral("darkTitleColors"), darkThemeColorChanges(*titleBar_));
    return values;
}

void MainWindow::restoreSettings(const QVariantMap& values) {
    if (values.isEmpty()) {
        return;
    }
    const auto editor = values.value(QStringLiteral("editor")).toMap();
    const auto status = values.value(QStringLiteral("statusBar")).toMap();
    const auto tabs = values.value(QStringLiteral("tabs")).toMap();
    const auto notification = values.value(QStringLiteral("notifications")).toMap();
    const auto presentation = values.value(QStringLiteral("window")).toMap();
    const auto restoreFont = [](QFont& target, const QVariantMap& group, const char* key) {
        const auto value = group.value(QString::fromLatin1(key));
        if (value.metaType().id() == QMetaType::QFont) {
            target = value.value<QFont>();
        }
    };
    restoreDarkThemeColors(*this, values.value(QStringLiteral("darkColors")).toMap());
    restoreFont(baseFont_, editor, "font");
    restoreFont(lineNumberFont_, editor, "lineNumberFont");
    restoreFont(notificationFont_, notification, "font");
    const auto restoreLightColor = [&](const QVariantMap& group, const char* field,
                                       const char* key) {
        const auto color = group.value(QLatin1String(field)).value<QColor>();
        if (color.isValid())
            setProperty(key, color);
    };
    restoreLightColor(editor, "textColor", kEditorTextProperty);
    restoreLightColor(editor, "lineNumberTextColor", kLineNumberColorProperty);
    restoreLightColor(notification, "textColor", kNotificationTextProperty);
    wordWrapAction_->setChecked(
        editor.value(QStringLiteral("wordWrap"), wordWrapAction_->isChecked()).toBool());
    lineNumbersAction_->setChecked(
        editor.value(QStringLiteral("lineNumbers"), lineNumbersAction_->isChecked()).toBool());
    currentLineHighlightAction_->setChecked(
        editor
            .value(QStringLiteral("currentLineHighlight"), currentLineHighlightAction_->isChecked())
            .toBool());
    statusBarAction_->setChecked(
        status.value(QStringLiteral("visible"), statusBarAction_->isChecked()).toBool());
    closeDocumentPanelsOnSwitchAction_->setChecked(
        values.value(QStringLiteral("documentPanels"))
            .toMap()
            .value(QStringLiteral("closeOnTabSwitch"), false)
            .toBool());
    QFont statusFont = statusBar()->property("notexStatusBarVisualFont").value<QFont>();
    restoreFont(statusFont, status, "font");
    applyStatusBarFont(statusFont);
    restoreLightColor(status, "textColor", kStatusTextProperty);
    const QColor statusColor = statusTextColor();
    QPalette statusPalette = statusBar()->palette();
    setPaletteTextColor(statusPalette, statusColor);
    statusBar()->setPalette(statusPalette);
    for (QLabel* label : statusBar()->findChildren<QLabel*>()) {
        QPalette labelPalette = label->palette();
        setPaletteTextColor(labelPalette, statusColor);
        label->setPalette(labelPalette);
    }
    QFont activeFont = tabBar_->activeTabLabelFont();
    QFont inactiveFont = tabBar_->inactiveTabLabelFont();
    restoreFont(activeFont, tabs, "activeFont");
    restoreFont(inactiveFont, tabs, "inactiveFont");
    tabBar_->setActiveTabLabelFont(activeFont);
    tabBar_->setInactiveTabLabelFont(inactiveFont);
    titleBar_->restoreColors(values.value(QStringLiteral("titleBarColors")).toMap(),
                             values.value(QStringLiteral("hiddenCommandBarColors")).toMap(),
                             values.value(QStringLiteral("darkTitleColors")).toMap());
    findDialog_->restoreSettings(values.value(QStringLiteral("search")).toMap());
    setZoomPercent(values.value(QStringLiteral("zoomPercent"), zoomPercent_).toInt());
    setWindowFlag(Qt::WindowStaysOnTopHint,
                  presentation.value(QStringLiteral("alwaysOnTop"), false).toBool());
    alwaysOnTopAction_->setChecked(windowFlags().testFlag(Qt::WindowStaysOnTopHint));
    normalGeometryBeforeFullScreen_ = geometry();
    if (presentation.value(QStringLiteral("fullScreen"), false).toBool()) {
        setWindowState(windowState() | Qt::WindowFullScreen);
    }
    fullScreenAction_->setChecked(isFullScreen());
    applyCornerRadiusSettings();
    applyAppearanceSettings();
}

QVariantMap MainWindow::settingsValues(const ApplicationTheme theme) const {
    const auto colors = titleBar_->colorScheme(theme);
    QVariantMap titleColors;
    for (const auto& field : kTitleBarColorFields) {
        titleColors.insert(QString::fromLatin1(field.key), colors.*field.value);
    }
    return {
        {QStringLiteral("editor"),
         QVariantMap{
             {QStringLiteral("font"), baseFont_},
             {QStringLiteral("textColor"), editorTextColor(theme)},
             {QStringLiteral("lineNumberFont"), lineNumberFont_},
             {QStringLiteral("lineNumberTextColor"), lineNumberTextColor(theme)},
             {QStringLiteral("wordWrap"), wordWrapAction_->isChecked()},
             {QStringLiteral("lineNumbers"), lineNumbersAction_->isChecked()},
             {QStringLiteral("currentLineHighlight"), currentLineHighlightAction_->isChecked()}}},
        {QStringLiteral("statusBar"),
         QVariantMap{{QStringLiteral("visible"), statusBarAction_->isChecked()},
                     {QStringLiteral("font"),
                      statusBar()->property("notexStatusBarVisualFont").value<QFont>()},
                     {QStringLiteral("textColor"), statusTextColor(theme)}}},
        {QStringLiteral("tabs"),
         QVariantMap{{QStringLiteral("activeFont"), tabBar_->activeTabLabelFont()},
                     {QStringLiteral("inactiveFont"), tabBar_->inactiveTabLabelFont()}}},
        {QStringLiteral("titleBarColors"), titleColors},
        {QStringLiteral("hiddenCommandBarColors"), titleBar_->hiddenCommandBarColors(theme)},
        {QStringLiteral("notifications"),
         QVariantMap{{QStringLiteral("font"), notificationFont_},
                     {QStringLiteral("textColor"), notificationTextColor(theme)}}},
        {QStringLiteral("search"), findDialog_->settingsValues()},
        {QStringLiteral("documentPanels"),
         QVariantMap{{QStringLiteral("closeOnTabSwitch"),
                      closeDocumentPanelsOnSwitchAction_->isChecked()}}},
        {QStringLiteral("window"), QVariantMap{{QStringLiteral("fullScreen"), isFullScreen()},
                                               {QStringLiteral("alwaysOnTop"),
                                                windowFlags().testFlag(Qt::WindowStaysOnTopHint)}}},
        {QStringLiteral("zoomPercent"), zoomPercent_}};
}

void MainWindow::chooseFont() {
    showSettingsPage();
    settingsPage_->editFont(tr("Шрифт редактора"), baseFont_, editorTextColor(),
                            [this](const QFont& selected, const QColor& color) {
                                baseFont_ =
                                    managedLogicalPixelFont(selected, selected.hintingPreference());
                                setThemeColor(*this, kEditorTextProperty, color, darkPalette::text);
                                setZoomPercent(zoomPercent_);

                                emit windowSettingsChanged();
                            });
}

void MainWindow::chooseLineNumberFont() {
    showSettingsPage();
    settingsPage_->editFont(
        tr("Шрифт нумерации строк"), lineNumberFont_, lineNumberTextColor(),
        [this](const QFont& selected, const QColor& color) {
            lineNumberFont_ = managedLogicalPixelFont(selected, selected.hintingPreference());
            setThemeColor(*this, kLineNumberColorProperty, color, darkPalette::secondaryText);
            setZoomPercent(zoomPercent_);

            emit windowSettingsChanged();
        });
}

void MainWindow::chooseInterfaceFont() {
    showSettingsPage();
    settingsPage_->editFont(
        tr("Шрифт интерфейса"), QApplication::font(),
        QApplication::palette().color(QPalette::WindowText),
        [this](const QFont& selected, const QColor& color) {
            const QFont interfaceFont = managedLogicalPixelFont(
                normalizedUserInterfaceFont(selected), selected.hintingPreference());
            const auto previousFont = QApplication::font();
            const bool fontChanged = previousFont != interfaceFont ||
                                     previousFont.resolveMask() != interfaceFont.resolveMask();
            if (fontChanged)
                QApplication::setFont(interfaceFont);
            setInterfaceTextColor(*qApp, color);
            applyApplicationPalette(*qApp);
            if (!fontChanged) {
                emit windowSettingsChanged();
                return;
            }
            for (QWidget* widget : QApplication::allWidgets()) {
                bool hasIndependentFont = false;
                for (QWidget* ancestor = widget; ancestor; ancestor = ancestor->parentWidget()) {
                    if (qobject_cast<TextEditor*>(ancestor) || qobject_cast<QMenu*>(ancestor) ||
                        qobject_cast<DocumentTabBar*>(ancestor) ||
                        qobject_cast<QStatusBar*>(ancestor) ||
                        ancestor == saveRequiredNotification_ || ancestor == findDialog_ ||
                        ancestor == goToLinePanel_ || ancestor == renameFilePanel_ ||
                        ancestor == updateNotification_ || ancestor == fileNotification_ ||
                        ancestor->windowType() == Qt::ToolTip ||
                        ancestor->objectName() == QStringLiteral("settingsPage") ||
                        ancestor->property("notexSettingsHeaderControl").toBool() ||
                        ancestor->property("notexSettingsPreview").toBool()) {
                        hasIndependentFont = true;
                        break;
                    }
                }
                if (!hasIndependentFont) {
                    widget->setFont(interfaceFont);
                }
            }
            for (int index = 0; index < documentCount(); ++index) {
                applyViewSettings(documentAt(index)->editor());
            }
            if (findDialog_) {
                findDialog_->refreshAppearance();
                if (goToLinePanel_) {
                    goToLinePanel_->refreshAppearance();
                    renameFilePanel_->refreshAppearance();
                    positionDocumentActionPanels();
                }
            }

            emit windowSettingsChanged();
        });
}

void MainWindow::chooseStatusBarFont() {
    showSettingsPage();
    settingsPage_->editFont(
        tr("Шрифт строки состояния"),
        statusBar()->property("notexStatusBarVisualFont").value<QFont>(), statusTextColor(),
        [this](const QFont& selected, const QColor& color) {
            const QFont statusFont = managedLogicalPixelFont(normalizedUserInterfaceFont(selected),
                                                             selected.hintingPreference());
            applyStatusBarFont(statusFont);
            setThemeColor(*this, kStatusTextProperty, color, darkPalette::secondaryText);
            QPalette barPalette = statusBar()->palette();
            setPaletteTextColor(barPalette, color);
            statusBar()->setPalette(barPalette);
            for (QLabel* label : statusBar()->findChildren<QLabel*>()) {
                QPalette labelPalette = label->palette();
                setPaletteTextColor(labelPalette, color);
                label->setPalette(labelPalette);
            }

            emit windowSettingsChanged();
        });
}

void MainWindow::chooseActiveTabFont() {
    showSettingsPage();
    settingsPage_->editFont(
        tr("Шрифт активной вкладки"), tabBar_->activeTabLabelFont(),
        titleBar_->colorScheme().activeTabText, [this](const QFont& selected, const QColor& color) {
            const QFont tabFont = managedLogicalPixelFont(normalizedUserInterfaceFont(selected),
                                                          selected.hintingPreference());
            tabBar_->setActiveTabLabelFont(tabFont);
            TitleBarColorScheme colors = titleBar_->colorScheme();
            colors.activeTabText = color;
            titleBar_->setColorScheme(colors);

            emit windowSettingsChanged();
        });
}

void MainWindow::chooseInactiveTabFont() {
    showSettingsPage();
    settingsPage_->editFont(tr("Шрифт неактивных вкладок"), tabBar_->inactiveTabLabelFont(),
                            titleBar_->colorScheme().inactiveTabText,
                            [this](const QFont& selected, const QColor& color) {
                                const QFont tabFont =
                                    managedLogicalPixelFont(normalizedUserInterfaceFont(selected),
                                                            selected.hintingPreference());
                                tabBar_->setInactiveTabLabelFont(tabFont);
                                TitleBarColorScheme colors = titleBar_->colorScheme();
                                colors.inactiveTabText = color;
                                titleBar_->setColorScheme(colors);

                                emit windowSettingsChanged();
                            });
}

void MainWindow::chooseContextMenuFont() {
    showSettingsPage();
    settingsPage_->editFont(
        tr("Шрифт контекстных меню"), contextMenuFont(*qApp), contextMenuTextColor(*qApp),
        [this](const QFont& selected, const QColor& color) {
            const QFont menuFont = managedLogicalPixelFont(normalizedUserInterfaceFont(selected),
                                                           selected.hintingPreference());
            setContextMenuFont(*qApp, menuFont);
            setContextMenuTextColor(*qApp, color);

            emit windowSettingsChanged();
        });
}

void MainWindow::chooseInactiveContextMenuFont() {
    showSettingsPage();
    settingsPage_->editFont(
        tr("Неактивные пункты контекстных меню"), inactiveContextMenuFont(*qApp),
        inactiveContextMenuTextColor(*qApp), [this](const QFont& selected, const QColor& color) {
            setInactiveContextMenuFont(
                *qApp, managedLogicalPixelFont(normalizedUserInterfaceFont(selected),
                                               selected.hintingPreference()));
            setInactiveContextMenuTextColor(*qApp, color);

            emit windowSettingsChanged();
        });
}

void MainWindow::chooseNotificationFont() {
    showSettingsPage();
    settingsPage_->editFont(
        tr("Шрифт уведомлений"), notificationFont_, notificationTextColor(),
        [this](const QFont& selected, const QColor& color) {
            notificationFont_ = managedLogicalPixelFont(normalizedUserInterfaceFont(selected),
                                                        selected.hintingPreference());
            setThemeColor(*this, kNotificationTextProperty, color, darkPalette::text);
            if (saveRequiredNotification_) {
                saveRequiredNotification_->setTextAppearance(notificationFont_,
                                                             notificationTextColor());
                positionSaveRequiredNotification();
            }
            if (searchNotification_) {
                searchNotification_->setTextAppearance(notificationFont_, notificationTextColor());
                positionSearchNotification();
            }
            if (updateNotification_)
                updateNotification_->setTextAppearance(notificationFont_, notificationTextColor());
            if (fileNotification_) {
                fileNotification_->setTextAppearance(notificationFont_, notificationTextColor());
                positionFileNotification();
            }

            emit windowSettingsChanged();
        });
}

void MainWindow::chooseToolTipFont() {
    showSettingsPage();
    settingsPage_->editFont(tr("Шрифт всплывающих подсказок"), toolTipFont(*qApp),
                            toolTipTextColor(*qApp),
                            [this](const QFont& selected, const QColor& color) {
                                const QFont selectedToolTipFont =
                                    managedLogicalPixelFont(normalizedUserInterfaceFont(selected),
                                                            selected.hintingPreference());
                                setToolTipFont(*qApp, selectedToolTipFont);
                                setToolTipTextColor(*qApp, color);

                                emit windowSettingsChanged();
                            });
}

void MainWindow::applyCornerRadiusSettings() {
    if (zoomPercentInput_) {
        refreshZoomMenuInputAppearance();
    }
    if (findDialog_) {
        findDialog_->refreshAppearance();
        if (goToLinePanel_) {
            goToLinePanel_->refreshAppearance();
            renameFilePanel_->refreshAppearance();
            positionDocumentActionPanels();
        }
    }
    if (commandBar_) {
        commandBar_->applyCornerRadiusSettings(*qApp);
    }
    if (titleBar_) {
        titleBar_->applyCornerRadiusSettings(*qApp);
    }
    for (int index = 0; index < documentCount(); ++index) {
        DocumentView* document = documentAt(index);
        document->editor()->applyCornerRadiusSettings();
        document->update();
    }
    if (filePathLabel_) {
        static_cast<StatusActionLabel*>(fileChangeLabel_)
            ->setCornerRadius(cornerRadius(*qApp, CornerRadiusRole::FilePathStatusHighlight));
        static_cast<StatusActionLabel*>(filePathLabel_)
            ->setCornerRadius(cornerRadius(*qApp, CornerRadiusRole::FilePathStatusHighlight));
    }
    if (zoomLabel_) {
        static_cast<StatusActionLabel*>(zoomLabel_)
            ->setCornerRadius(cornerRadius(*qApp, CornerRadiusRole::ZoomStatusHighlight));
    }
    if (encodingLabel_) {
        static_cast<StatusActionLabel*>(encodingLabel_)
            ->setCornerRadius(cornerRadius(*qApp, CornerRadiusRole::EncodingStatusHighlight));
    }
    if (lineEndingLabel_) {
        static_cast<StatusActionLabel*>(lineEndingLabel_)
            ->setCornerRadius(cornerRadius(*qApp, CornerRadiusRole::LineEndingStatusHighlight));
    }
    if (saveRequiredNotification_) {
        saveRequiredNotification_->setCornerRadius(
            cornerRadius(*qApp, CornerRadiusRole::SaveRequiredNotification));
    }
    if (searchNotification_) {
        searchNotification_->setCornerRadius(
            cornerRadius(*qApp, CornerRadiusRole::SaveRequiredNotification));
    }
    if (fileNotification_) {
        fileNotification_->setCornerRadius(
            cornerRadius(*qApp, CornerRadiusRole::SaveRequiredNotification));
    }
    if (settingsPage_) {
        settingsPage_->refreshCornerRadiusValues(*qApp);
    }
    updateEditorShadowOverlay();
}

QColor MainWindow::editorTopBackgroundColor() const {
    return commandBarHidden(*qApp) && titleBar_
               ? titleBar_->displayedColorScheme().panelBackground
               : appearanceColor(*qApp, AppearanceColorRole::CommandBarBackground);
}

QColor MainWindow::statusBarBackgroundColor() const {
    return commandBarHidden(*qApp) && titleBar_
               ? titleBar_->displayedColorScheme().panelBackground
               : appearanceColor(*qApp, AppearanceColorRole::StatusBarBackground);
}

void MainWindow::applyPanelBackgroundColors() {
    const QColor top = editorTopBackgroundColor();
    const QColor bottom = statusBarBackgroundColor();
    QStatusBar* bar = statusBar();
    QPalette palette = bar->palette();
    if (palette.color(QPalette::Window) != bottom) {
        palette.setColor(QPalette::Window, bottom);
        bar->setPalette(palette);
    }
    for (int index = 0; index < documentCount(); ++index) {
        auto* document = documentAt(index);
        document->editor()->setCornerBackgroundColors(top, bottom);
        document->update();
    }
}

QVariantMap MainWindow::darkColorChanges() const {
    auto values = darkThemeColorChanges(*this);
    values.insert(darkThemeColorChanges(*titleBar_));
    return values;
}

QColor MainWindow::editorTextColor(const ApplicationTheme theme) const {
    return themeColor(*this, kEditorTextProperty, kEditorTextColor, darkPalette::text, theme);
}

QColor MainWindow::lineNumberTextColor(const ApplicationTheme theme) const {
    return themeColor(*this, kLineNumberColorProperty, kLineNumberColor, darkPalette::secondaryText,
                      theme);
}

QColor MainWindow::statusTextColor(const ApplicationTheme theme) const {
    return themeColor(*this, kStatusTextProperty, kStatusTextColor, darkPalette::secondaryText,
                      theme);
}

QColor MainWindow::notificationTextColor(const ApplicationTheme theme) const {
    return themeColor(*this, kNotificationTextProperty, kNotificationTextColor, darkPalette::text,
                      theme);
}

void MainWindow::applyThemeAppearance() {
    const QColor surface = applicationSurfaceColor();
    for (QWidget* widget : {static_cast<QWidget*>(this), static_cast<QWidget*>(documentStack_)}) {
        QPalette colors = widget->palette();
        colors.setColor(QPalette::Window, surface);
        widget->setPalette(colors);
    }

    QPalette commandPalette = commandBar_->palette();
    commandPalette.setColor(QPalette::Base, surface);
    commandBar_->setPalette(commandPalette);
    commandBar_->refreshCommandIcons();
    findDialog_->refreshAppearance();
    if (zoomPercentInput_) {
        refreshZoomMenuInputAppearance();
    }
    goToLinePanel_->refreshAppearance();
    renameFilePanel_->refreshAppearance();

    for (auto* notification :
         {saveRequiredNotification_, searchNotification_, fileNotification_, updateNotification_}) {
        if (notification) {
            notification->setTextAppearance(notificationFont_, notificationTextColor());
            notification->refreshAppearance();
        }
    }
    applyAppearanceSettings(true);
}

void MainWindow::applyAppearanceSettings(const bool themeChanged) {
    if (titleBar_) {
        titleBar_->refreshColorScheme();
    }
    applyPanelBackgroundColors();
    if (commandBar_) {
        commandBar_->applyAppearanceSettings(*qApp);
    }
    applyStatusBarColors();
    for (int index = 0; index < documentCount(); ++index) {
        DocumentView* document = documentAt(index);
        if (themeChanged) {
            if (document->isPinned())
                tabBar_->setTabIcon(index, pinnedDocumentIcon());
            document->editor()->applyThemeAppearance(editorTextColor(), lineNumberTextColor());
        } else {
            document->editor()->applyAppearanceSettings();
        }
        document->update();
    }
    if (findDialog_) {
        findDialog_->update();
    }
    updateEditorShadowOverlay();
}

void MainWindow::applyStatusBarColors() {
    const auto text = statusTextColor();
    const auto highlight = appearanceColor(*qApp, AppearanceColorRole::StatusBarHighlight);
    const auto apply = [&](QWidget* widget) {
        auto colors = widget->palette();
        colors.setColor(QPalette::WindowText, text);
        colors.setColor(QPalette::Midlight, highlight);
        widget->setPalette(colors);
    };
    auto* bar = statusBar();
    apply(bar);
    for (auto* label : bar->findChildren<QLabel*>()) {
        apply(label);
        label->update();
    }
}

void MainWindow::scheduleEditorShadowUpdate() {
    if (editorShadowUpdatePending_)
        return;
    editorShadowUpdatePending_ = true;
    QTimer::singleShot(0, this, [this] {
        editorShadowUpdatePending_ = false;
        updateEditorShadowOverlay();
    });
}

void MainWindow::updateEditorShadowOverlay() {
    if (isSettingsPageOpen()) {
        if (editorShadowOverlay_)
            editorShadowOverlay_->hide();
        return;
    }
    if (editorShadowOverlay_) {
        editorShadowOverlay_->sync(editor_);
    }
}

void MainWindow::applyStatusBarFont(const QFont& font) {
    QStatusBar* bar = statusBar();
    bar->setFont(font);
    bar->setProperty("notexStatusBarVisualFont", font);
    filePathLabel_->setMinimumWidth(
        kStatusEdgePadding + kStatusActionHorizontalPadding +
        QFontMetrics(font).horizontalAdvance(QStringLiteral("…пример.txt")));
    for (QLabel* label : bar->findChildren<QLabel*>()) {
        label->setFont(font);
    }
}

void MainWindow::setZoomPercent(const int percent) {
    zoomPercent_ = std::clamp(percent, kMinimumZoom, kMaximumZoom);
    {
        const QSignalBlocker blockSlider(zoomSlider_);
        const QSignalBlocker blockInput(zoomPercentInput_);
        zoomSlider_->setValue(zoomPercent_);
        zoomPercentInput_->setValue(zoomPercent_);
    }
    for (int index = 0; index < documentCount(); ++index) {
        applyViewSettings(documentAt(index)->editor());
    }
    zoomLabel_->setText(tr("%1%").arg(zoomPercent_));
}

void MainWindow::applyViewSettings(TextEditor* editor) {
    QFont scaledFont = baseFont_;
    const int baseSize =
        baseFont_.pixelSize() > 0 ? baseFont_.pixelSize() : kDefaultEditorFontPixelSize;
    scaledFont.setPixelSize(
        roundedLogicalPixelSize(static_cast<qreal>(baseSize * zoomPercent_) / 100.0));
    const auto wrapMode = wordWrapAction_ && wordWrapAction_->isChecked() ? QTextEdit::WidgetWidth
                                                                          : QTextEdit::NoWrap;
    if (!editor->isVisible() &&
        (editor->font() != scaledFont || editor->lineWrapMode() != wrapMode))
        editor->document()->setLayoutEnabled(false);
    editor->setFont(scaledFont);
    QFont scaledLineNumberFont = lineNumberFont_;
    const int lineNumberBaseSize =
        lineNumberFont_.pixelSize() > 0 ? lineNumberFont_.pixelSize() : kDefaultEditorFontPixelSize;
    scaledLineNumberFont.setPixelSize(
        roundedLogicalPixelSize(static_cast<qreal>(lineNumberBaseSize * zoomPercent_) / 100.0));
    editor->setLineNumberAppearance(scaledLineNumberFont, lineNumberTextColor());
    editor->setTextColor(editorTextColor());
    editor->setLineWrapMode(wrapMode);
    editor->setLineNumbersVisible(!lineNumbersAction_ || lineNumbersAction_->isChecked());
    editor->setCurrentLineHighlightEnabled(!currentLineHighlightAction_ ||
                                           currentLineHighlightAction_->isChecked());
}

void MainWindow::activateNextTab() {
    returnToEditor();
    if (documentCount() > 1) {
        activateDocument((tabBar_->currentIndex() + 1) % documentCount());
    }
}

void MainWindow::activatePreviousTab() {
    returnToEditor();
    if (documentCount() > 1) {
        activateDocument((tabBar_->currentIndex() - 1 + documentCount()) % documentCount());
    }
}

QString MainWindow::encodingLabel(const core::TextEncoding encoding) const {
    switch (encoding) {
    case core::TextEncoding::Utf8:
        return tr("UTF-8");
    case core::TextEncoding::Utf8Bom:
        return tr("UTF-8 BOM");
    case core::TextEncoding::Utf16LeBom:
        return tr("UTF-16 LE BOM");
    case core::TextEncoding::Utf16BeBom:
        return tr("UTF-16 BE BOM");
    default:
        return core::legacyEncodingName(encoding);
    }
}

QString MainWindow::lineEndingLabel(const core::LineEnding lineEnding) const {
    switch (lineEnding) {
    case core::LineEnding::Crlf:
        return tr("CRLF");
    case core::LineEnding::Lf:
        return tr("LF");
    case core::LineEnding::Cr:
        return tr("CR");
    }
    return {};
}

} // namespace notex::ui
