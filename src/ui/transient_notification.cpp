#include "ui/transient_notification.h"

#include "ui/animation_settings.h"

#include "ui/corner_radius_settings.h"

#include <QApplication>
#include <QDynamicPropertyChangeEvent>
#include <QEasingCurve>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QSizePolicy>
#include <QTimer>

#include <algorithm>
#include <array>
#include <cmath>

namespace notex::ui {

namespace {

constexpr int kShadowExtent = 6;
constexpr int kHorizontalPadding = 14;
constexpr int kPanelHeight = 38;
constexpr std::array<int, kShadowExtent> kShadowAlphaBySpread{5, 6, 7, 9, 12, 16};

int shadowExtent(const NotificationSurfaceAppearance& value) {
    return value.shadowEnabled && value.shadowIntensity > 0 ? value.shadowWidth : 0;
}

void paintSurface(QPainter& painter, const QRectF& panel,
                  const NotificationSurfaceAppearance& value) {
    painter.setPen(Qt::NoPen);
    const int extent = shadowExtent(value);
    for (int spread = extent; spread >= 1; --spread) {
        const int index = qRound((extent - spread) * 5.0 / std::max(1, extent - 1));
        QColor color = value.shadowColor;
        color.setAlphaF(color.alphaF() * kShadowAlphaBySpread.at(index) / 255.0 *
                        value.shadowIntensity / 35.0);
        painter.setBrush(color);
        painter.drawRoundedRect(panel.adjusted(-spread, -spread, spread, spread),
                                value.radius + spread, value.radius + spread);
    }
    painter.setBrush(value.background);
    painter.drawRoundedRect(panel, value.radius, value.radius);
    if (value.borderEnabled) {
        // Заполненное кольцо сохраняет одинаковую толщину рамки на прямых и в углах.
        QPainterPath border;
        border.setFillRule(Qt::OddEvenFill);
        border.addRoundedRect(panel, value.radius, value.radius);
        const qreal width = value.borderWidth;
        const qreal innerRadius = std::max(0.0, value.radius - width);
        border.addRoundedRect(panel.adjusted(width, width, -width, -width), innerRadius,
                              innerRadius);
        painter.fillPath(border, value.borderColor);
    }
}

QRect visibleInk(const QImage& image) {
    QRect ink;
    for (int y = 0; y < image.height(); ++y) {
        const auto* pixels = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(pixels[x]) > 0) {
                ink |= QRect(x, y, 1, 1);
            }
        }
    }
    return ink;
}

// Кэшируем рисунок букв: боковые отступы считаются по видимому тексту,
// вертикальный центр — по заглавной H на той же базовой линии, включая хинтинг.
class NotificationTextLabel final : public QLabel {
  public:
    explicit NotificationTextLabel(QWidget* parent) : QLabel(parent) {
        setAlignment(Qt::AlignCenter);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
    }

    QSize sizeHint() const override {
        prepareText();
        return QSize(qCeil(image_.width() / image_.devicePixelRatio()), kPanelHeight);
    }

    QSize minimumSizeHint() const override { return QSize(1, 0); }

  protected:
    void paintEvent(QPaintEvent*) override {
        prepareText();
        if (wordWrap()) {
            const qreal scale = devicePixelRatioF();
            const auto pixels = QSize(qRound(width() * scale), qRound(height() * scale));
            if (wrapped_.isNull() || wrapped_.size() != pixels ||
                wrapped_.devicePixelRatio() != scale) {
                wrapped_ = QImage(pixels, QImage::Format_ARGB32_Premultiplied);
                wrapped_.setDevicePixelRatio(scale);
                wrapped_.fill(Qt::transparent);
                QPainter raster(&wrapped_);
                raster.setFont(font());
                raster.setPen(palette().color(QPalette::WindowText));
                raster.drawText(rect(), Qt::AlignCenter | Qt::TextWordWrap, text());
                raster.end();
                // Опора многострочной подписи — видимый блок вместе с выносными элементами.
                const QRect ink = visibleInk(wrapped_);
                wrappedOffset_ =
                    QPointF(((pixels.width() - ink.width()) / 2 - ink.left()) / scale,
                            ((pixels.height() - ink.height()) / 2 - ink.top()) / scale);
            }
            QPainter painter(this);
            painter.drawImage(wrappedOffset_, wrapped_);
            return;
        }
        const QSizeF size = image_.deviceIndependentSize();
        const qreal dpr = image_.devicePixelRatio();
        const QPointF position(std::round((width() - size.width()) * dpr / 2) / dpr,
                               std::round((height() / 2.0 - capitalCenter_) * dpr) / dpr);
        QPainter painter(this);
        painter.drawImage(position, image_);
    }

  private:
    void prepareText() const {
        const QColor color = palette().color(QPalette::WindowText);
        const qreal dpr = devicePixelRatioF();
        if (!image_.isNull() && cachedText_ == text() && cachedFont_ == font() &&
            cachedColor_ == color && qFuzzyCompare(image_.devicePixelRatio(), dpr)) {
            return;
        }
        wrapped_ = {};
        cachedText_ = text();
        cachedFont_ = font();
        cachedColor_ = color;
        constexpr int padding = 4;
        const QRectF bounds = QFontMetricsF(font()).boundingRect(text());
        QImage raster(QSize(std::max(1, qCeil((bounds.width() + 2 * padding) * dpr)),
                            std::max(1, qCeil((bounds.height() + 2 * padding) * dpr))),
                      QImage::Format_ARGB32_Premultiplied);
        raster.setDevicePixelRatio(dpr);
        raster.fill(Qt::transparent);
        QPainter painter(&raster);
        painter.setFont(font());
        painter.setPen(Qt::black);
        painter.drawText(QPointF(padding - bounds.left(), padding - bounds.top()), text());
        painter.end();
        const QRect ink = visibleInk(raster);
        QImage reference(QSize(qCeil((QFontMetricsF(font()).horizontalAdvance(QStringLiteral("H")) +
                                      2 * padding) *
                                     dpr),
                               raster.height()),
                         raster.format());
        reference.setDevicePixelRatio(dpr);
        reference.fill(Qt::transparent);
        QPainter referencePainter(&reference);
        referencePainter.setFont(font());
        referencePainter.setPen(Qt::black);
        referencePainter.drawText(QPointF(padding, padding - bounds.top()), QStringLiteral("H"));
        referencePainter.end();
        const QRect capitalInk = visibleInk(reference);
        capitalCenter_ = (capitalInk.top() + capitalInk.height() / 2.0 - ink.top()) / dpr;
        image_ = ink.isEmpty() ? QImage(1, 1, raster.format()) : raster.copy(ink);
        image_.setDevicePixelRatio(dpr);
        if (ink.isEmpty()) {
            image_.fill(Qt::transparent);
        }
        QPainter tint(&image_);
        tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tint.fillRect(image_.rect(), color);
    }

    mutable QImage wrapped_;
    QPointF wrappedOffset_;
    mutable QImage image_;
    mutable QString cachedText_;
    mutable QFont cachedFont_;
    mutable QColor cachedColor_;
    mutable qreal capitalCenter_ = 0;
};

} // namespace

TransientNotification::TransientNotification(QWidget* parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint |
                          Qt::WindowDoesNotAcceptFocus) {
    setObjectName(QStringLiteral("transientNotification"));
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAutoFillBackground(false);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setFocusPolicy(Qt::NoFocus);

    setProperty("notexTransientNotificationStyled", true);
    setProperty("notexNotificationAutoHideInterval",
                animationTiming(*qApp).value(QStringLiteral("notificationVisibleMs")));
    setProperty("notexNotificationFadeInDuration",
                animationDuration(*qApp, AnimationRole::NotificationShow));
    setProperty("notexNotificationFadeOutDuration",
                animationDuration(*qApp, AnimationRole::NotificationHide));
    setProperty("notexNotificationFadeOutStartsImmediately", true);
    setProperty("notexNotificationAnimated", true);
    setProperty("notexNotificationUsesNativeOpacity", true);

    auto* layout = new QHBoxLayout(this);
    layout->setSpacing(0);

    messageLabel_ = new NotificationTextLabel(this);
    messageLabel_->setObjectName(QStringLiteral("transientNotificationText"));
    messageLabel_->setTextFormat(Qt::PlainText);
    QPalette labelPalette = messageLabel_->palette();
    labelPalette.setColor(QPalette::WindowText,
                          QApplication::palette().color(QPalette::WindowText));
    messageLabel_->setPalette(labelPalette);
    layout->addWidget(messageLabel_);

    setWindowOpacity(0.0);
    fadeAnimation_ = new QPropertyAnimation(this, "windowOpacity", this);
    fadeAnimation_->setObjectName(QStringLiteral("transientNotificationFadeAnimation"));
    connect(fadeAnimation_, &QPropertyAnimation::finished, this, [this] {
        if (hideWhenFadeFinishes_) {
            hide();
            hideWhenFadeFinishes_ = false;
        }
    });

    hideTimer_ = new QTimer(this);
    hideTimer_->setObjectName(QStringLiteral("transientNotificationTimer"));
    hideTimer_->setSingleShot(true);
    hideTimer_->setInterval(
        animationTiming(*qApp).value(QStringLiteral("notificationVisibleMs")).toInt());
    connect(hideTimer_, &QTimer::timeout, this, &TransientNotification::dismissAnimated);
    qApp->installEventFilter(this);
    refreshAppearance();
    hide();
}

void TransientNotification::setMessage(const QString& message) {
    messageLabel_->setText(message);
    setAccessibleName(message);
    updateSize();
}

void TransientNotification::setTextAppearance(const QFont& font, const QColor& color) {
    messageLabel_->setFont(font);
    QPalette labelPalette = messageLabel_->palette();
    labelPalette.setColor(QPalette::WindowText, color);
    messageLabel_->setPalette(labelPalette);
    setProperty("notexNotificationTextFont", font);
    setProperty("notexNotificationTextColor", color);
    updateSize();
}

void TransientNotification::setCornerRadius(const qreal radius) {
    appearance_.panel.radius = normalizedCornerRadius(radius);
    setProperty("notexNotificationCornerRadius", appearance_.panel.radius);
    update();
}

void TransientNotification::refreshAppearance() {
    appearance_ = notificationAppearance(*qApp);
    const int extent = shadowExtent(appearance_.panel);
    layout()->setContentsMargins(extent + kHorizontalPadding, extent, extent + kHorizontalPadding,
                                 extent);
    setProperty("notexNotificationBackgroundColor", appearance_.panel.background);
    setProperty("notexNotificationBorderColor", appearance_.panel.borderColor);
    setProperty("notexNotificationCornerRadius", appearance_.panel.radius);
    setProperty("notexNotificationShadowExtent", extent);
    updateSize();
    update();
}

void TransientNotification::updateSize() {
    const int extent = shadowExtent(appearance_.panel);
    const int margins = 2 * (extent + kHorizontalPadding);
    const int natural = messageLabel_->sizeHint().width();
    int w = natural, h = kPanelHeight;
    if (updateWidth_) {
        w = std::min(natural, std::max(1, updateWidth_ - margins));
        const QFontMetrics metrics(messageLabel_->font());
        const bool wrap = w < natural;
        messageLabel_->setWordWrap(wrap);
        const int lines =
            wrap ? metrics
                       .boundingRect(QRect(0, 0, w, 10000), Qt::TextWordWrap | Qt::AlignCenter,
                                     messageLabel_->text())
                       .height()
                 : metrics.height();
        h = std::max(h, lines + 14);
    }
    setFixedSize(w + margins, h + 2 * extent);
}

bool TransientNotification::eventFilter(QObject* watched, QEvent* event) {
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange) {
        const QByteArray name = static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName();
        if (isNotificationAppearanceProperty(name) || isCornerRadiusProperty(name)) {
            refreshAppearance();
        }
    }
    return QWidget::eventFilter(watched, event);
}

void TransientNotification::fitUpdate(int width) {
    if (updateWidth_ == width)
        return;
    updateWidth_ = width;
    updateSize();
}
void TransientNotification::setUpdateAction(std::function<void()> action) {
    action_ = std::move(action);
    hovered_ = false;
    messageLabel_->setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_TransparentForMouseEvents, !action_);
    setCursor(action_ ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}
void TransientNotification::activateUpdate() {
    if (!action_ || !isVisible() || isDismissing())
        return;
    auto callback = std::exchange(action_, {});
    dismissImmediately();
    callback();
}
void TransientNotification::mouseReleaseEvent(QMouseEvent* event) {
    if (action_ && event->button() == Qt::LeftButton && rect().contains(event->pos()))
        activateUpdate();
    else
        QWidget::mouseReleaseEvent(event);
}
void TransientNotification::enterEvent(QEnterEvent* event) {
    QWidget::enterEvent(event);
    if (action_ && hideTimer_->isActive()) {
        remaining_ = std::max(1, hideTimer_->remainingTime());
        hideTimer_->stop();
        hovered_ = true;
        update();
    }
}
void TransientNotification::leaveEvent(QEvent* event) {
    QWidget::leaveEvent(event);
    if (hovered_) {
        hovered_ = false;
        if (action_ && !isDismissing() && isVisible())
            hideTimer_->start(remaining_);
        update();
    }
}
void TransientNotification::showAnimated() {
    const int interval =
        updateWidth_
            ? 7000
            : animationTiming(*qApp).value(QStringLiteral("notificationVisibleMs")).toInt();
    setProperty("notexNotificationAutoHideInterval", interval);
    if (updateWidth_)
        hideTimer_->setTimerType(Qt::PreciseTimer);
    hideTimer_->start(interval);
    show();
    raise();
    startFade(1.0, AnimationRole::NotificationShow, false);
}

void TransientNotification::dismissAnimated() {
    if (isHidden() || isDismissing()) {
        return;
    }

    hideTimer_->stop();
    startFade(0.0, AnimationRole::NotificationHide, true);
}

void TransientNotification::dismissImmediately() {
    hideTimer_->stop();
    fadeAnimation_->stop();
    hideWhenFadeFinishes_ = false;
    setWindowOpacity(0.0);
    hide();
}

bool TransientNotification::isDismissing() const noexcept { return hideWhenFadeFinishes_; }

void TransientNotification::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(rect(), Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.setRenderHint(QPainter::Antialiasing);
    const int extent = shadowExtent(appearance_.panel);
    paintSurface(painter, QRectF(rect()).adjusted(extent, extent, -extent, -extent),
                 appearance_.panel);
    if (hovered_ && action_) {
        QColor color = messageLabel_->palette().color(QPalette::WindowText);
        color.setAlpha(23);
        painter.setBrush(color);
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(QRectF(rect()).adjusted(extent, extent, -extent, -extent),
                                appearance_.panel.radius, appearance_.panel.radius);
    }
}

void TransientNotification::startFade(const qreal targetOpacity, const AnimationRole role,
                                      const bool hideWhenFinished) {
    fadeAnimation_->stop();
    hideWhenFadeFinishes_ = hideWhenFinished;
    configureAnimation(*fadeAnimation_, role);
    setProperty(role == AnimationRole::NotificationShow ? "notexNotificationFadeInDuration"
                                                        : "notexNotificationFadeOutDuration",
                fadeAnimation_->duration());
    fadeAnimation_->setStartValue(windowOpacity());
    fadeAnimation_->setEndValue(targetOpacity);
    fadeAnimation_->start();
}

} // namespace notex::ui
