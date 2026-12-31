#include "ui/in_app_message_dialog.h"

#include "ui/animation_settings.h"

#include "ui/appearance_color_settings.h"
#include "ui/hover_delay.h"
#include "ui/logical_pixel_font.h"
#include "ui/message_text_label.h"
#include "ui/rounded_scroll_bar.h"

#include "ui/smooth_scroll.h"
#include <QAbstractButton>
#include <QApplication>
#include <QBoxLayout>
#include <QCloseEvent>
#include <QDynamicPropertyChangeEvent>
#include <QEventLoop>
#include <QFontMetrics>
#include <QGraphicsBlurEffect>
#include <QGraphicsOpacityEffect>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QRegion>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStyle>
#include <QStyleOptionSpinBox>
#include <QTimer>
#include <QToolTip>
#include <QVariantAnimation>

#include <algorithm>
#include <functional>
#include <utility>

namespace notex::ui {

namespace {

constexpr int kEdgeInset = 12;
constexpr int kContentInset = 20;
constexpr int kTopContentInset = 24;
constexpr int kContentSpacing = 22;
constexpr int kButtonSpacing = 8;
constexpr int kPreferredWidth = 480;
constexpr int kMaximumTextWidth = 720;

// Слой эффектов не участвует в проверке попадания мыши в кнопки управления окном.
class MessageBackdrop final : public QWidget {
  public:
    MessageBackdrop(QWidget* parent, std::function<void(QPainter&)> paint)
        : QWidget(parent), paint_(std::move(paint)) {
        setObjectName(QStringLiteral("inAppMessageBackdrop"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        paint_(painter);
    }

  private:
    std::function<void(QPainter&)> paint_;
};

bool belongsToWindowControl(const QObject* object) {
    for (const QObject* current = object; current; current = current->parent()) {
        if (current->property("notexWindowControl").toBool()) {
            return true;
        }
    }
    return false;
}

int shadowExtent(const MessageSurfaceAppearance& style) {
    return style.shadowEnabled && style.shadowIntensity > 0 ? style.shadowWidth : 0;
}

int topContentInset(const MessageSurfaceAppearance& style) {
    // 24 px свободной поверхности после рамки, как на референсе.
    return kTopContentInset + (style.borderEnabled ? style.borderWidth : 0);
}

int contentInset(const MessageSurfaceAppearance& style) {
    return kContentInset + (style.borderEnabled ? style.borderWidth : 0);
}

void paintShadow(QPainter& painter, const QRectF& surface, const MessageSurfaceAppearance& style) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    const int extent = shadowExtent(style);
    for (int depth = extent; depth >= 1; --depth) {
        QPainterPath ring;
        ring.setFillRule(Qt::OddEvenFill);
        ring.addRoundedRect(surface.adjusted(-depth, -depth, depth, depth), style.radius + depth,
                            style.radius + depth);
        const int inner = depth - 1;
        ring.addRoundedRect(surface.adjusted(-inner, -inner, inner, inner), style.radius + inner,
                            style.radius + inner);
        QColor color = style.shadowColor;
        color.setAlphaF(color.alphaF() * style.shadowIntensity / 100.0 * (extent - depth + 1) /
                        extent);
        painter.fillPath(ring, color);
    }
    painter.restore();
}

void paintSurface(QPainter& painter, const QRectF& surface, const MessageSurfaceAppearance& style,
                  const QColor& background) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal radius =
        std::min<qreal>(style.radius, std::min(surface.width(), surface.height()) / 2);
    QPainterPath outline;
    outline.addRoundedRect(surface, radius, radius);
    painter.fillPath(outline, background);
    if (style.borderEnabled) {
        // Радиус задаёт внешний контур, общий с тенью. Внутренний контур отстоит
        // на толщину рамки и на прямых сторонах, и на дугах. Разность этих контуров
        // сохраняет одинаковую толщину и цвет по всему периметру.
        QPainterPath border = outline;
        border.setFillRule(Qt::OddEvenFill);
        const qreal width = style.borderWidth;
        const QRectF inside = surface.adjusted(width, width, -width, -width);
        if (!inside.isEmpty()) {
            const qreal innerRadius = std::max<qreal>(0, radius - width);
            border.addRoundedRect(inside, innerRadius, innerRadius);
        }
        painter.fillPath(border, style.borderColor);
    }
    painter.restore();
}

class MessageActionButton final : public QAbstractButton {
  public:
    MessageActionButton(const QString& text, QWidget* parent) : QAbstractButton(parent) {
        setText(text);
        setAccessibleName(text);
        setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    void setAppearance(const MessageButtonAppearance& style,
                       const MessageFontAppearance& fontStyle) {
        style_ = style;
        textColor_ = fontStyle.color;
        setFont(fontStyle.font);
        setMinimumHeight(sizeHint().height());
        updateGeometry();
        update();
    }

    QSize sizeHint() const override {
        const QFontMetrics metrics(font());
        return QSize(metrics.horizontalAdvance(text()) + 32, std::max(34, metrics.height() + 16));
    }

    QSize minimumSizeHint() const override { return sizeHint(); }

    void paintOutsideShadow(QPainter& painter, const QRectF& surface) const {
        paintShadow(painter, surface, style_.surface);
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        const QRectF surface(rect());
        paintSurface(painter, surface, style_.surface,
                     isEnabled() && underMouse() && hoverHighlightReady(this)
                         ? style_.hoverColor
                         : style_.surface.background);
        QColor color = textColor_;
        if (!isEnabled()) {
            color.setAlphaF(color.alphaF() * 0.45);
        }
        painter.setPen(color);
        painter.drawText(surface, Qt::AlignCenter, text());
    }

  private:
    MessageButtonAppearance style_ = defaultMessageButtonAppearance();
    QColor textColor_{Qt::black};
};

class MessageCard final : public QWidget {
  public:
    explicit MessageCard(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("inAppMessageCard"));
        setAttribute(Qt::WA_NoSystemBackground);
    }
    void setAppearance(const MessageSurfaceAppearance& style) {
        style_ = style;
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const int extent = shadowExtent(style_);
        const QRectF surface = QRectF(rect()).adjusted(extent, extent, -extent, -extent);
        paintShadow(painter, surface, style_);
        paintSurface(painter, surface, style_, style_.background);
        // Тень лежит вокруг кнопки, а её геометрия совпадает с видимой поверхностью.
        // Поэтому настройки тени не увеличивают отступы кнопок от рамки карточки.
        const int border = style_.borderEnabled ? style_.borderWidth : 0;
        painter.setClipRect(surface.adjusted(border, border, -border, -border));
        for (const QAbstractButton* button : findChildren<QAbstractButton*>()) {
            if (!button->visibleRegion().isEmpty() &&
                button->property("notexMessageResult").isValid()) {
                static_cast<const MessageActionButton*>(button)->paintOutsideShadow(
                    painter, QRectF(QRect(button->mapTo(this, QPoint()), button->size())));
            }
        }
    }

  private:
    MessageSurfaceAppearance style_;
};

// Сохраняет поведение Qt, рисуя стрелки поверх общего оформления поля ввода.
class MessageIntegerInput final : public QSpinBox {
  public:
    explicit MessageIntegerInput(QWidget* parent) : QSpinBox(parent) {}

  protected:
    void paintEvent(QPaintEvent* event) override {
        QSpinBox::paintEvent(event);
        QStyleOptionSpinBox option;
        initStyleOption(&option);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        for (const bool up : {true, false}) {
            const QRect button =
                style()->subControlRect(QStyle::CC_SpinBox, &option,
                                        up ? QStyle::SC_SpinBoxUp : QStyle::SC_SpinBoxDown, this);
            const bool enabled =
                isEnabled() && option.stepEnabled.testFlag(up ? QAbstractSpinBox::StepUpEnabled
                                                              : QAbstractSpinBox::StepDownEnabled);
            painter.setPen(QPen(
                palette().color(enabled ? QPalette::Active : QPalette::Disabled, QPalette::Text),
                1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF center = QRectF(button).center();
            const qreal direction = up ? 1.0 : -1.0;
            painter.drawPolyline(QPolygonF{center + QPointF(-3.0, 1.5 * direction),
                                           center + QPointF(0.0, -1.5 * direction),
                                           center + QPointF(3.0, 1.5 * direction)});
        }
    }
};

} // namespace

InAppMessageDialog::InAppMessageDialog(QWidget* parent)
    : QWidget(parent, parent ? Qt::Widget
                             : Qt::Dialog | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint) {
    installHoverDelay(*qApp);
    setObjectName(QStringLiteral("inAppMessageDialog"));
    setAttribute(Qt::WA_NoSystemBackground);
    if (!parent) {
        setAttribute(Qt::WA_TranslucentBackground);
        setWindowTitle(tr("NoteX"));
    }
    setAutoFillBackground(false);
    setFocusPolicy(Qt::StrongFocus);
    if (parent) {
        backdrop_ =
            new MessageBackdrop(parent, [this](QPainter& painter) { paintBackdrop(painter); });
    }

    backdropTimer_ = new QTimer(this);
    backdropTimer_->setSingleShot(true);
    connect(backdropTimer_, &QTimer::timeout, this, &InAppMessageDialog::refreshBackdrop);

    card_ = new MessageCard(this);
    cardOpacity_ = new QGraphicsOpacityEffect(card_);
    cardOpacity_->setOpacity(1.0);
    cardOpacity_->setEnabled(false);
    card_->setGraphicsEffect(cardOpacity_);
    appearanceAnimation_ = new QVariantAnimation(this);
    appearanceAnimation_->setObjectName(QStringLiteral("inAppMessageAppearanceAnimation"));
    configureAnimation(*appearanceAnimation_, AnimationRole::MessageShow);
    appearanceAnimation_->setStartValue(0.0);
    appearanceAnimation_->setEndValue(1.0);
    appearanceAnimation_->setCurrentTime(appearanceAnimation_->duration());
    connect(appearanceAnimation_, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& value) {
                cardOpacity_->setOpacity(value.toReal());
                // Прозрачная оболочка без собственного фона не меняется. Эффект карточки
                // сам обновляет её область, а затемнение рисует отдельный слой.
                if (backdrop_ && (!backdropImage_.isNull() || appearance_.backdrop.blurEnabled ||
                                  appearance_.backdrop.dimEnabled)) {
                    backdrop_->update();
                }
            });
    // После появления возвращаем обычную отрисовку букв и не держим эффект в простое.
    connect(appearanceAnimation_, &QVariantAnimation::finished, this, [this] {
        if (result_) {
            hide();
            if (eventLoop_) {
                eventLoop_->quit();
            }
        } else {
            cardOpacity_->setEnabled(false);
        }
    });
    cardContent_ = new QWidget(card_);
    cardArea_ = new QScrollArea(card_);
    cardArea_->setObjectName(QStringLiteral("inAppMessageCardScrollArea"));
    installRoundedScrollBars(*cardArea_);
    installSmoothScroll(*cardArea_, QStringLiteral("messageCard"));
    cardArea_->setFrameShape(QFrame::NoFrame);
    cardArea_->setWidgetResizable(true);
    cardArea_->setWidget(cardContent_);
    // setWidget() включает заливку содержимого; выключаем её после помещения в прокрутку.
    cardContent_->setAutoFillBackground(false);
    cardArea_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    cardArea_->viewport()->setAutoFillBackground(false);
    titleLabel_ = new MessageTextLabel(cardContent_);
    titleLabel_->setObjectName(QStringLiteral("inAppMessageTitle"));
    titleLabel_->setTextFormat(Qt::PlainText);
    titleLabel_->setWordWrap(true);
    titleLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    messageLabel_ = new MessageTextLabel(cardContent_);
    messageLabel_->setObjectName(QStringLiteral("inAppMessageText"));
    messageLabel_->setTextFormat(Qt::PlainText);
    messageLabel_->setWordWrap(true);
    messageLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    messageLabel_->setFocusPolicy(Qt::NoFocus);
    messageLabel_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    messageLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    messageArea_ = new QScrollArea(cardContent_);
    messageArea_->setObjectName(QStringLiteral("inAppMessageScrollArea"));
    installRoundedScrollBars(*messageArea_);
    installSmoothScroll(*messageArea_, QStringLiteral("messageText"));
    messageArea_->setFrameShape(QFrame::NoFrame);
    messageArea_->setWidgetResizable(true);
    // Высоту задаёт текст карточки, а не стандартный минимум области прокрутки Qt.
    messageArea_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    messageArea_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    messageArea_->setFocusPolicy(Qt::NoFocus);
    messageArea_->setWidget(messageLabel_);
    messageArea_->viewport()->setAutoFillBackground(false);
    messageLabel_->setAutoFillBackground(false);

    buttonLayout_ = new QBoxLayout(QBoxLayout::LeftToRight);
    buttonLayout_->setSpacing(kButtonSpacing);
    cardOuterLayout_ = new QVBoxLayout(card_);
    cardOuterLayout_->addWidget(cardArea_);
    cardLayout_ = new QVBoxLayout(cardContent_);
    cardLayout_->setContentsMargins(0, 0, 0, 0);
    cardLayout_->setSpacing(0);
    cardLayout_->addWidget(titleLabel_);
    cardLayout_->addSpacing(kContentSpacing);
    titleMessageGap_ = cardLayout_->itemAt(1)->spacerItem();
    cardLayout_->addWidget(messageArea_, 1);
    cardLayout_->addSpacing(kContentSpacing);
    messageControlsGap_ = cardLayout_->itemAt(3)->spacerItem();
    controlsLayout_ = new QVBoxLayout;
    controlsLayout_->setSpacing(kContentSpacing);
    controlsLayout_->addLayout(buttonLayout_);
    cardLayout_->addLayout(controlsLayout_);
    hide();
}

InAppMessageDialog::~InAppMessageDialog() { delete backdrop_; }

void InAppMessageDialog::setKind(const MessageKind kind) {
    if (!eventLoop_ && kind >= MessageKind::UnsavedChanges && kind < MessageKind::Count) {
        kind_ = kind;
    }
}

int InAppMessageDialog::exec(const QString& title, const QString& message,
                             const std::initializer_list<Button> buttons, const int defaultResult,
                             const int cancelResult) {
    if (eventLoop_) {
        return cancelResult;
    }
    clearInput();
    return run(title, message, buttons, defaultResult, cancelResult);
}

std::optional<QString> InAppMessageDialog::getText(const QString& title, const QString& label,
                                                   const QString& initialText,
                                                   const QString& acceptText) {
    if (eventLoop_) {
        return std::nullopt;
    }
    clearInput();
    auto* field = new QLineEdit(initialText, cardContent_);
    field->setObjectName(QStringLiteral("inAppMessageTextInput"));
    field->setAccessibleName(label);
    input_ = field;
    controlsLayout_->insertWidget(0, input_);
    const QPointer<InAppMessageDialog> guard(this);
    const int result = run(title, label, {{acceptText, 1}, {tr("Отмена"), 0}}, 1, 0);
    if (!guard || result != 1) {
        return std::nullopt;
    }
    return field->text();
}

std::optional<int> InAppMessageDialog::getInt(const QString& title, const QString& label,
                                              const int initialValue, const int minimum,
                                              const int maximum, const QString& acceptText) {
    if (eventLoop_) {
        return std::nullopt;
    }
    clearInput();
    auto* field = new MessageIntegerInput(cardContent_);
    field->setObjectName(QStringLiteral("inAppMessageIntegerInput"));
    field->setAccessibleName(label);
    field->setRange(minimum, maximum);
    field->setValue(initialValue);
    field->setAccelerated(true);
    input_ = field;
    controlsLayout_->insertWidget(0, input_);
    connect(field->findChild<QLineEdit*>(), &QLineEdit::textChanged, this, [this, field] {
        if (defaultButton_) {
            defaultButton_->setEnabled(field->hasAcceptableInput());
        }
    });
    const QPointer<InAppMessageDialog> guard(this);
    const int result = run(title, label, {{acceptText, 1}, {tr("Отмена"), 0}}, 1, 0);
    if (!guard || result != 1) {
        return std::nullopt;
    }
    return field->value();
}

bool InAppMessageDialog::execForm(const QString& title, const QString& message, QWidget& form,
                                  const QString& acceptText) {
    if (eventLoop_)
        return false;
    clearInput();
    input_ = &form;
    formActive_ = true;
    controlsLayout_->insertWidget(0, input_);
    const QPointer<InAppMessageDialog> guard(this);
    const int result = run(title, message, {{acceptText, 1}, {tr("Отмена"), 0}}, 1, 0);
    if (!guard)
        return false;
    formActive_ = false;
    controlsLayout_->removeWidget(input_);
    input_->hide();
    input_->setParent(nullptr);
    input_ = nullptr;
    acceptingChoice_ = false;
    return result == 1;
}

void InAppMessageDialog::setFormAcceptEnabled(bool enabled) {
    if (formActive_ && defaultButton_)
        defaultButton_->setEnabled(enabled);
}

void InAppMessageDialog::clearInput() {
    acceptingChoice_ = false;
    delete input_;
    input_ = nullptr;
}

void InAppMessageDialog::styleInput() {
    if (!input_) {
        return;
    }
    if (!formActive_)
        input_->setMinimumHeight(std::max(36, fontMetrics().height() + 18));
    const bool dark = applicationTheme() == ApplicationTheme::Dark;
    input_->setStyleSheet(
        QStringLiteral(
            "QComboBox { combobox-popup: 0; } QComboBox::drop-down { border: none; width: 26px; } "
            "QComboBox::down-arrow { image: none; } "
            "QLineEdit, QSpinBox, QComboBox { background: %2; color: %1; border: 1px solid %3; "
            "border-radius: 6px; padding: 7px 10px; selection-background-color: %4; } "
            "QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border-color: %5; } "
            "QSpinBox QLineEdit { border: none; padding: 0; background: transparent; } "
            "QSpinBox { padding-right: 24px; } "
            "QSpinBox::up-button, QSpinBox::down-button { width: 20px; border: none; "
            "background: transparent; } "
            "QSpinBox::up-arrow, QSpinBox::down-arrow { image: none; } "
            "QSpinBox::up-button:hover, QSpinBox::down-button:hover { background: %6; }")
            .arg(appearance_.message.color.name(QColor::HexArgb),
                 dark ? darkPalette::editor.name() : QStringLiteral("#fafafa"),
                 dark ? darkPalette::border.name() : QStringLiteral("#b8b8b8"),
                 dark ? darkPalette::selection.name() : QStringLiteral("#9c82ec"),
                 dark ? darkPalette::accent.name() : QStringLiteral("#8f75d9"),
                 dark ? darkPalette::hover.name() : QStringLiteral("#dcdcdc")));
}

void InAppMessageDialog::applyAppearance() {
    appearance_ = messageAppearance(*qApp, kind_);
    setFont(appearance_.message.font);
    titleLabel_->setFont(appearance_.title.font);
    const auto setTextColor = [](QWidget* widget, const QColor& color) {
        QPalette palette = widget->palette();
        palette.setColor(QPalette::WindowText, color);
        palette.setColor(QPalette::Text, color);
        widget->setPalette(palette);
    };
    setTextColor(titleLabel_, appearance_.title.color);
    setTextColor(messageLabel_, appearance_.message.color);
    if (input_) {
        setTextColor(input_, appearance_.message.color);
    }
    static_cast<MessageCard*>(card_)->setAppearance(appearance_.card);
    for (QAbstractButton* button : buttons_) {
        const int result = button->property("notexMessageResult").toInt();
        static_cast<MessageActionButton*>(button)->setAppearance(
            appearance_.buttons.value(result, defaultMessageButtonAppearance()),
            appearance_.buttonsFont);
    }
    refreshRoundedScrollBars(*cardArea_);
    refreshRoundedScrollBars(*messageArea_);
    styleInput();
    // При открытии run() разложит карточку после установки размера окна.
    if (eventLoop_)
        positionCard();
    if (backdrop_) {
        backdrop_->update();
    }
    update();
}

void InAppMessageDialog::refreshBackdrop() {
    updateWindowControlMask();
    backdropImage_ = {};
    if (!eventLoop_ || !parentWidget() || kind_ == MessageKind::StartupError ||
        !appearance_.backdrop.blurEnabled || appearance_.backdrop.blurRadius <= 0) {
        if (backdrop_) {
            backdrop_->update();
        }
        update();
        return;
    }
    // Снимок принадлежит только фону; карточка скрыта на время захвата и не размывается.
    // Нет постоянной перерисовки: снимок обновляется при показе, изменении размера и настроек.
    const bool visible = isVisible();
    const QPointer<QWidget> focus = QApplication::focusWidget();
    if (visible) {
        hide();
    }
    const QPixmap snapshot = parentWidget()->grab();
    QGraphicsScene scene;
    auto* item = scene.addPixmap(snapshot);
    auto* blur = new QGraphicsBlurEffect(&scene);
    blur->setBlurHints(QGraphicsBlurEffect::PerformanceHint);
    blur->setBlurRadius(appearance_.backdrop.blurRadius);
    item->setGraphicsEffect(blur);
    scene.setSceneRect(parentWidget()->rect());
    QImage image(snapshot.size(), QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(snapshot.devicePixelRatio());
    image.fill(Qt::transparent);
    QPainter painter(&image);
    scene.render(&painter, QRectF(parentWidget()->rect()), scene.sceneRect());
    painter.end();
    backdropImage_ = std::move(image);
    if (visible) {
        show();
        raise();
        if (focus && isAncestorOf(focus)) {
            focus->setFocus(Qt::OtherFocusReason);
        }
    }
    if (backdrop_) {
        backdrop_->update();
    }
    update();
}

void InAppMessageDialog::updateWindowControlMask() {
    if (!parentWidget()) {
        return;
    }
    // Маска управляет только вводом. Отдельный прозрачный для мыши фон покрывает всё окно.
    QRegion region(rect());
    for (QWidget* widget : parentWidget()->findChildren<QWidget*>()) {
        if (widget->property("notexWindowControl").toBool() && widget->isVisible()) {
            region -= QRect(mapFromGlobal(widget->mapToGlobal(QPoint())), widget->size());
        }
    }
    setMask(region);
}

void InAppMessageDialog::paintEvent(QPaintEvent*) {
    if (!backdrop_) {
        QPainter painter(this);
        paintBackdrop(painter);
    }
}

void InAppMessageDialog::showEvent(QShowEvent* event) {
    if (backdrop_) {
        backdrop_->setGeometry(parentWidget()->rect());
        backdrop_->show();
        backdrop_->stackUnder(this);
    }
    QWidget::showEvent(event);
}

void InAppMessageDialog::hideEvent(QHideEvent* event) {
    if (backdrop_) {
        backdrop_->hide();
    }
    QWidget::hideEvent(event);
}

void InAppMessageDialog::paintBackdrop(QPainter& painter) {
    // Один переход для карточки и фона. Размытый снимок вычисляется один раз,
    // затем плавно смешивается с исходным фоном без пересчёта размытия на каждом кадре.
    painter.setOpacity(appearanceAnimation_->currentValue().toReal());
    if (!backdropImage_.isNull()) {
        painter.drawImage(rect(), backdropImage_);
    }
    if (!parentWidget() || kind_ == MessageKind::StartupError) {
        return;
    }
    const auto fill = [this, &painter](QColor color, const int intensity) {
        color.setAlphaF(color.alphaF() * intensity / 100.0);
        painter.fillRect(rect(), color);
    };
    if (appearance_.backdrop.blurEnabled) {
        fill(appearance_.backdrop.blurTintColor, appearance_.backdrop.blurTintIntensity);
    }
    if (appearance_.backdrop.dimEnabled) {
        fill(appearance_.backdrop.dimColor, appearance_.backdrop.dimIntensity);
    }
}

void InAppMessageDialog::focusInputOrDefaultButton() {
    if (input_) {
        input_->setFocus(Qt::OtherFocusReason);
        if (auto* field = qobject_cast<QLineEdit*>(input_)) {
            field->selectAll();
        } else if (auto* number = qobject_cast<QSpinBox*>(input_)) {
            number->selectAll();
        }
    } else {
        defaultButton_->setFocus(Qt::OtherFocusReason);
    }
}

int InAppMessageDialog::run(const QString& title, const QString& message,
                            const std::initializer_list<Button> buttons, const int defaultResult,
                            const int cancelResult) {
    if (eventLoop_ || (parentWidget() && !parentWidget()->isVisible()) || buttons.size() == 0) {
        return cancelResult;
    }

    const QPointer<QWidget> previousFocus =
        parentWidget() ? parentWidget()->focusWidget() : nullptr;
    const QPointer<InAppMessageDialog> guard(this);
    qDeleteAll(buttons_);
    buttons_.clear();
    defaultButton_ = nullptr;
    titleLabel_->setText(title);
    messageLabel_->setText(message);
    setAccessibleName(title);
    setAccessibleDescription(message);

    for (const Button& specification : buttons) {
        auto* button = new MessageActionButton(specification.text, cardContent_);
        button->setMinimumHeight(button->sizeHint().height());
        button->setObjectName(QStringLiteral("inAppMessageButton%1").arg(specification.result));
        button->setProperty("notexMessageResult", specification.result);
        buttons_.append(button);
        buttonLayout_->addWidget(button);
        connect(button, &QAbstractButton::clicked, this,
                [this, result = specification.result] { finish(result); });
        if (specification.result == defaultResult) {
            defaultButton_ = button;
        }
    }
    if (!defaultButton_) {
        defaultButton_ = buttons_.constFirst();
    }
    if (formActive_)
        defaultButton_->setEnabled(false);
    applyAppearance();

    // Всплывающие меню и подсказки не должны оставаться над встроенной карточкой.
    QWidget* host = parentWidget() ? parentWidget() : this;
    for (QWidget* widget : host->findChildren<QWidget*>()) {
        if (auto* menu = qobject_cast<QMenu*>(widget); menu && menu->isVisible()) {
            menu->hide();
        }
    }
    QToolTip::hideText();
    result_.reset();
    cancelResult_ = cancelResult;
    QEventLoop loop;
    connect(this, &QObject::destroyed, &loop, &QEventLoop::quit);
    eventLoop_ = &loop;
    // Leave у строки состояния повторно проверяет геометрию курсора и может оставить
    // подсветку под карточкой. Сбрасываем и активные, и ещё ожидающие наведения.
    for (QObject* object : host->findChildren<QObject*>()) {
        if (auto* delay = dynamic_cast<HoverDelay*>(object);
            delay && !belongsToWindowControl(delay->parent()) &&
            !isAncestorOf(qobject_cast<QWidget*>(delay->parent()))) {
            delay->setTarget(0);
        }
    }
    qApp->installEventFilter(this);
    if (parentWidget()) {
        // Внешний запуск может вызвать ошибку, пока окно свёрнуто или за другими окнами.
        QWidget* hostWindow = parentWidget()->window();
        if (hostWindow->isMinimized()) {
            Qt::WindowStates state = hostWindow->windowState();
            state.setFlag(Qt::WindowMinimized, false);
            hostWindow->setWindowState(state);
        }
        hostWindow->raise();
        hostWindow->activateWindow();
        setGeometry(parentWidget()->rect());
        positionCard();
    } else {
        // До создания главного окна используется та же карточка без системной рамки.
        QScreen* targetScreen = screen();
        const QRect available = targetScreen->availableGeometry();
        resize(std::min(kPreferredWidth + 2 * (kEdgeInset + shadowExtent(appearance_.card)),
                        available.width()),
               std::max(1, available.height() - 2 * kEdgeInset));
        positionCard();
        resize(width(), card_->height() + 2 * kEdgeInset);
        positionCard();
        move(available.center() - rect().center());
    }
    appearanceAnimation_->stop();
    configureAnimation(*appearanceAnimation_, AnimationRole::MessageShow);
    cardOpacity_->setEnabled(true);
    appearanceAnimation_->setStartValue(0.0);
    appearanceAnimation_->setEndValue(1.0);
    appearanceAnimation_->setCurrentTime(0);
    refreshBackdrop();
    show();
    raise();
    if (!parentWidget()) {
        activateWindow();
    }
    focusInputOrDefaultButton();
    appearanceAnimation_->start();
    if (isVisible()) {
        loop.exec(QEventLoop::DialogExec);
    }

    if (!guard) {
        return cancelResult;
    }
    eventLoop_ = nullptr;
    appearanceAnimation_->stop();
    cardOpacity_->setEnabled(false);
    appearanceAnimation_->setCurrentTime(appearanceAnimation_->duration());
    backdropTimer_->stop();
    backdropImage_ = {};
    qApp->removeEventFilter(this);
    hide();
    if (previousFocus && previousFocus->isVisible() && previousFocus->isEnabled()) {
        previousFocus->setFocus(Qt::OtherFocusReason);
    }
    return result_.value_or(cancelResult);
}

bool InAppMessageDialog::belongsToHost(const QObject* object) const {
    const QWidget* host = parentWidget() ? parentWidget() : this;
    for (const QObject* ancestor = object; ancestor; ancestor = ancestor->parent()) {
        if (ancestor == host) {
            return true;
        }
    }
    return false;
}

bool InAppMessageDialog::eventFilter(QObject* watched, QEvent* event) {
    const bool themeChanged = watched == qApp && event->type() == applicationThemeChangeEvent();
    if (watched == qApp && eventLoop_ &&
        (themeChanged || (event->type() == QEvent::DynamicPropertyChange &&
                          isMessageAppearanceProperty(
                              static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName())))) {
        applyAppearance();
        backdropTimer_->start(0);
    }
    if (themeChanged || (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
                         isAppearanceColorProperty(
                             static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName()))) {
        refreshRoundedScrollBars(*cardArea_);
        refreshRoundedScrollBars(*messageArea_);
    }
    // При захвате размытого фона карточка ненадолго скрывается, но блокировка не снимается.
    if (!eventLoop_) {
        return QWidget::eventFilter(watched, event);
    }
    if (formActive_ && watched == input_ && event->type() == QEvent::LayoutRequest &&
        input_->hasHeightForWidth() && input_->heightForWidth(input_->width()) != input_->height())
        positionCard();
    if (watched == (parentWidget() ? parentWidget() : this)) {
        if (event->type() == QEvent::Resize) {
            if (parentWidget()) {
                setGeometry(parentWidget()->rect());
                backdrop_->setGeometry(parentWidget()->rect());
            }
            positionCard();
            if (parentWidget()) {
                backdropTimer_->start(0);
            }
            QTimer::singleShot(0, this, [this] {
                updateWindowControlMask();
                raise();
            });
        } else if (event->type() == QEvent::Close) {
            static_cast<QCloseEvent*>(event)->ignore();
            finish(cancelResult_);
            return true;
        } else if (event->type() == QEvent::Hide &&
                   (!parentWidget() || !parentWidget()->window()->isMinimized())) {
            finish(cancelResult_);
        }
    }
    // Раскладка и отрисовка не участвуют в блокировке ввода. Не обходим цепочку
    // родителей для каждого события каждого элемента формы.
    switch (event->type()) {
    case QEvent::Paint:
    case QEvent::Move:
    case QEvent::Resize:
    case QEvent::LayoutRequest:
    case QEvent::UpdateRequest:
    case QEvent::Polish:
    case QEvent::PolishRequest:
    case QEvent::Show:
    case QEvent::Hide:
    case QEvent::Timer:
    case QEvent::MetaCall:
        return false;
    default:
        break;
    }
    if (!belongsToHost(watched)) {
        return QWidget::eventFilter(watched, event);
    }
    if (belongsToWindowControl(watched)) {
        // Размытие хранит снимок фона. Обновляем его только при смене подсветки кнопки,
        // чтобы доступные кнопки сохраняли живое наведение без перерисовки на каждом движении.
        if (appearance_.backdrop.blurEnabled && event->type() == QEvent::DynamicPropertyChange &&
            static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() ==
                "notexDelayedHover") {
            backdropTimer_->start(0);
        }
        return QWidget::eventFilter(watched, event);
    }

    auto* widget = qobject_cast<QWidget*>(watched);
    const auto* popup = QApplication::activePopupWidget();
    const bool choosing = formActive_ && popup && belongsToHost(popup);
    // Qt принимает строку и скрывает список уже на ShortcutOverride. Следующий KeyPress
    // того же Enter не должен заодно нажать кнопку подтверждения.
    if (event->type() == QEvent::ShortcutOverride)
        acceptingChoice_ = choosing;
    if (choosing) {
        return QWidget::eventFilter(watched, event);
    }
    const bool inside = widget && (widget == this || isAncestorOf(widget));
    switch (event->type()) {
    case QEvent::ShortcutOverride:
        event->accept();
        return true;
    case QEvent::Shortcut:
        return true;
    case QEvent::KeyPress: {
        if (result_) {
            return true;
        }
        const auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Escape) {
            finish(cancelResult_);
            return true;
        }
        if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) {
            focusControl(key->key() != Qt::Key_Backtab &&
                         !key->modifiers().testFlag(Qt::ShiftModifier));
            return true;
        }
        if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
            if (acceptingChoice_) {
                acceptingChoice_ = false;
                return true;
            }
            auto* focused = qobject_cast<QAbstractButton*>(QApplication::focusWidget());
            if (formActive_ && focused && input_->isAncestorOf(focused))
                focused->click();
            else
                (buttons_.contains(focused) ? focused : defaultButton_)->click();
            return true;
        }
        return !inside;
    }
    case QEvent::KeyRelease:
    case QEvent::Enter:
    case QEvent::Leave:
    case QEvent::HoverEnter:
    case QEvent::HoverMove:
    case QEvent::HoverLeave:
    case QEvent::ToolTip:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseMove:
    case QEvent::Wheel:
    case QEvent::ContextMenu:
    case QEvent::DragEnter:
    case QEvent::DragMove:
    case QEvent::Drop:
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::InputMethod:
        return !inside || result_.has_value();
    case QEvent::FocusIn:
        if (!inside) {
            QTimer::singleShot(0, this, [this] {
                if (eventLoop_ && isVisible()) {
                    focusInputOrDefaultButton();
                }
            });
        }
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void InAppMessageDialog::finish(const int result) {
    if (!eventLoop_ || result_) {
        return;
    }
    result_ = result;
    if (result != cancelResult_) {
        if (auto* number = qobject_cast<QSpinBox*>(input_)) {
            number->interpretText();
        }
    }
    const qreal opacity = appearanceAnimation_->currentValue().toReal();
    appearanceAnimation_->stop();
    configureAnimation(*appearanceAnimation_, AnimationRole::MessageHide);
    cardOpacity_->setEnabled(true);
    appearanceAnimation_->setStartValue(opacity);
    appearanceAnimation_->setEndValue(0.0);
    appearanceAnimation_->start();
}

void InAppMessageDialog::focusControl(const bool next) {
    QList<QWidget*> controls;
    if (formActive_) {
        for (auto* field : input_->findChildren<QWidget*>()) {
            if (field->isVisible() && field->isEnabled() && (field->focusPolicy() & Qt::TabFocus))
                controls.append(field);
        }
    } else if (input_) {
        controls.append(input_);
    }
    for (QAbstractButton* button : buttons_) {
        if (button->isEnabled()) {
            controls.append(button);
        }
    }
    QWidget* focused = QApplication::focusWidget();
    if (!formActive_ && input_ && focused && input_->isAncestorOf(focused)) {
        focused = input_;
    }
    const int current = static_cast<int>(controls.indexOf(focused));
    const int count = static_cast<int>(controls.size());
    const int index = current < 0 ? 0 : (current + (next ? 1 : count - 1)) % count;
    controls.at(index)->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
    cardArea_->ensureWidgetVisible(controls.at(index));
}

void InAppMessageDialog::positionCard() {
    const int extent = shadowExtent(appearance_.card);
    const int padding = contentInset(appearance_.card);
    const int availableWidth = std::max(1, width() - 2 * (kEdgeInset + extent));
    int top = kEdgeInset;
    if (formActive_ && parentWidget()) {
        // Маска кнопок окна вырезает часть карточки, если та заходит под заголовок.
        if (auto* title = parentWidget()->findChild<QWidget*>(QStringLiteral("titleBar")))
            top = qMax(top, title->mapTo(parentWidget(), QPoint(0, title->height())).y());
    }
    const int availableHeight = std::max(1, height() - top - kEdgeInset);
    const bool compact = formActive_ && availableHeight < 320;
    const int topPadding = compact ? padding / 2 : topContentInset(appearance_.card);
    const int bottomPadding = compact ? padding / 2 : padding;
    cardOuterLayout_->setContentsMargins(extent + padding, extent + topPadding, extent + padding,
                                         extent + bottomPadding);
    int buttonsWidth = std::max(0, static_cast<int>(buttons_.size()) - 1) * kButtonSpacing;
    int buttonHeight = 0;
    for (const QAbstractButton* button : buttons_) {
        const auto size = button->sizeHint();
        buttonsWidth += size.width();
        buttonHeight = std::max(buttonHeight, size.height());
    }
    const int textWidth = std::min(kMaximumTextWidth, std::max(titleLabel_->naturalTextWidth(),
                                                               messageLabel_->naturalTextWidth()));
    const int surfaceWidth =
        std::min(availableWidth, std::max({formActive_ ? 960 : kPreferredWidth,
                                           textWidth + 2 * padding, buttonsWidth + 2 * padding}));
    const int contentWidth = std::max(1, surfaceWidth - 2 * padding);
    const bool verticalButtons = buttonsWidth > contentWidth;
    buttonLayout_->setDirection(verticalButtons ? QBoxLayout::TopToBottom
                                                : QBoxLayout::LeftToRight);
    if (verticalButtons) {
        buttonHeight = static_cast<int>(buttons_.size()) * buttonHeight +
                       (static_cast<int>(buttons_.size()) - 1) * kButtonSpacing;
    }
    const int titleHeight = titleLabel_->heightForWidth(contentWidth);
    const int messageHeight = messageLabel_->heightForWidth(contentWidth);
    const int minimumMessageHeight = messageLabel_->firstLineHeight(contentWidth);
    // Размеры текста сохраняют хвосты букв, чтобы они не обрезались. Сам зазор начинается
    // у основной линии букв, поэтому нижний выступ вычитаем только из свободного места.
    const int titleGap = std::max(0, kContentSpacing - titleLabel_->bottomOverhang(contentWidth));
    const int messageGap =
        std::max(0, kContentSpacing - messageLabel_->bottomOverhang(contentWidth));
    titleMessageGap_->changeSize(0, titleGap, QSizePolicy::Minimum, QSizePolicy::Fixed);
    messageControlsGap_->changeSize(0, messageGap, QSizePolicy::Minimum, QSizePolicy::Fixed);
    cardLayout_->invalidate();
    const int minimumContent =
        titleHeight + minimumMessageHeight + buttonHeight + titleGap + messageGap;
    if (formActive_) {
        // Полоса прокрутки может сузить форму настолько, что колонки встанут друг под другом.
        int preferred = input_->heightForWidth(contentWidth);
        const int availableFormHeight = availableHeight - 2 * extent - topPadding - bottomPadding -
                                        minimumContent - kContentSpacing;
        if (preferred >= 0 && preferred > availableFormHeight)
            preferred = input_->heightForWidth(
                qMax(1, contentWidth - cardArea_->verticalScrollBar()->sizeHint().width()));
        input_->setFixedHeight(preferred >= 0 ? preferred : input_->minimumSizeHint().height());
    }
    const int inputHeight = input_ ? input_->minimumHeight() + kContentSpacing : 0;
    // При большом шрифте наружная прокрутка оставляет хотя бы строку для чтения сообщения.
    cardContent_->setMinimumHeight(minimumContent + inputHeight);
    const int cardWidth = surfaceWidth + 2 * extent;
    const int cardHeight = std::min(
        availableHeight,
        2 * extent + topPadding + bottomPadding + titleHeight +
            (formActive_ ? qMin(messageHeight, messageLabel_->fontMetrics().lineSpacing() * 4)
                         : messageHeight) +
            buttonHeight + titleGap + messageGap + inputHeight);
    card_->setGeometry((width() - cardWidth) / 2, qMax(top, (height() - cardHeight) / 2), cardWidth,
                       cardHeight);
}

} // namespace notex::ui
