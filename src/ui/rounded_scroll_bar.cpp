#include "ui/rounded_scroll_bar.h"
#include "ui/animation_settings.h"
#include "ui/appearance_color_settings.h"
#include "ui/hover_delay.h"
#include "ui/rounded_surface_paint.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QEasingCurve>
#include <QEnterEvent>
#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QScrollBar>
#include <QStyleOptionSlider>
#include <QTimer>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <utility>

namespace notex::ui {
namespace {
constexpr int kScrollBarInitialRepeatDelayMs = 350;
constexpr int kScrollBarRepeatIntervalMs = 60;
[[nodiscard]] QColor scrollBarHandleColor(const RoundedScrollBarAppearance& appearance,
                                          const qreal hoverProgress) {
    const QColor idle = appearance.handle;
    const QColor hover = appearance.hoveredHandle;
    const auto blend = [hoverProgress](const qreal from, const qreal to) {
        return from + (to - from) * hoverProgress;
    };
    return QColor::fromRgbF(blend(idle.redF(), hover.redF()), blend(idle.greenF(), hover.greenF()),
                            blend(idle.blueF(), hover.blueF()),
                            blend(idle.alphaF(), hover.alphaF()));
}

void drawScrollChevron(QPainter& painter, const QPointF& center, const Qt::Orientation orientation,
                       const bool first, const int size = 5) {
    const qreal halfSpan = size / 2.0;
    const qreal rise = size * .35;
    QPainterPath chevron;
    if (orientation == Qt::Vertical) {
        const qreal direction = first ? -1.0 : 1.0;
        chevron.moveTo(center.x() - halfSpan, center.y() - direction * rise);
        chevron.lineTo(center.x(), center.y() + direction * rise);
        chevron.lineTo(center.x() + halfSpan, center.y() - direction * rise);
    } else {
        const qreal direction = first ? -1.0 : 1.0;
        chevron.moveTo(center.x() - direction * rise, center.y() - halfSpan);
        chevron.lineTo(center.x() + direction * rise, center.y());
        chevron.lineTo(center.x() - direction * rise, center.y() + halfSpan);
    }
    painter.drawPath(chevron);
}

// Геометрия и обработка остаются штатными, а видимая толщина ползунка меняется без сдвига текста.
class RoundedScrollBar final : public QScrollBar {
  public:
    RoundedScrollBar(const Qt::Orientation orientation, QWidget* parent)
        : QScrollBar(orientation, parent), hoverAnimation_(this),
          hoverDelay_(this, [this](const HoverDelay::Target target) {
              animateHoverTo(target != 0 && appearance_.hoverEnabled ? 1.0 : 0.0);
          }) {
        appearance_ = editorScrollBarAppearance();
        hoverAnimation_.setObjectName(QStringLiteral("scrollBarHoverAnimation"));
        configureAnimation(hoverAnimation_, animationRole());
        connect(&hoverAnimation_, &QVariantAnimation::valueChanged, this,
                [this](const QVariant& value) {
                    hoverProgress_ = value.toReal();
                    update();
                });
    }

    void setHoverChangedCallback(std::function<void(bool)> callback) {
        hoverChangedCallback_ = std::move(callback);
    }

    const RoundedScrollBarAppearance& appearance() const noexcept { return appearance_; }
    void setAppearance(const RoundedScrollBarAppearance& appearance) {
        appearance_ = appearance;
        setProperty("notexHoverAnimationDuration", animationDuration(*qApp, animationRole()));
        setProperty("notexExtent", appearance.extent);
        setProperty("notexHandleThickness", appearance.hoveredThickness);
        setProperty("notexIdleHandleThickness", appearance.idleThickness);
        setProperty("notexMinimumHandleLength", appearance.minimumLength);
        setProperty("notexHandleRadius", appearance.hoveredThickness / 2.0);
        if (!appearance.hoverEnabled) {
            hoverAnimation_.stop();
            hoverProgress_ = 0;
        }
        update();
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        QStyleOptionSlider option;
        initStyleOption(&option);

        const QRect slider = style()->subControlRect(QStyle::CC_ScrollBar, &option,
                                                     QStyle::SC_ScrollBarSlider, this);
        QPainter painter(this);
        const qreal dpr = devicePixelRatioF();
        const auto origin = mapTo(window(), QPoint());
        if (appearance_.cornerArrows || appearance_.frameRadius > 0 ||
            appearance_.frameBorder > 0 || appearance_.frameShadow > 0) {
            const int stroke =
                appearance_.frameBorder > 0 ? qMax(1, qRound(appearance_.frameBorder * dpr)) : 0;
            const int inset = qRound(appearance_.frameShadow * dpr) + stroke;
            const auto size = window()->size() * dpr;
            const QRectF clip(inset / dpr - origin.x(), inset / dpr - origin.y(),
                              (size.width() - 2 * inset) / dpr, (size.height() - 2 * inset) / dpr);
            painter.setClipPath(roundedFillPath(
                painter, clip, qMax(0, qRound(appearance_.frameRadius * dpr) - stroke) / dpr,
                origin));
        }
        painter.fillRect(event->rect(), appearance_.track);
        painter.setRenderHint(QPainter::Antialiasing);

        qreal handleThickness =
            appearance_.idleThickness +
            (appearance_.hoveredThickness - appearance_.idleThickness) * hoverProgress_;
        const bool settled = hoverProgress_ == 0.0 || hoverProgress_ == 1.0;
        if (settled)
            handleThickness = qMax(1, qRound(handleThickness * dpr)) / dpr;
        const auto aligned = [=](qreal value, int offset) {
            return settled ? qRound((value + offset) * dpr) / dpr - offset : value;
        };
        QRectF handle(slider);
        if (orientation() == Qt::Vertical) {
            handle.setLeft(
                aligned((static_cast<qreal>(width()) - handleThickness) / 2.0, origin.x()));
            handle.setWidth(handleThickness);
        } else {
            handle.setTop(
                aligned((static_cast<qreal>(height()) - handleThickness) / 2.0, origin.y()));
            handle.setHeight(handleThickness);
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(scrollBarHandleColor(appearance_, hoverProgress_));
        painter.drawRoundedRect(handle, handleThickness / 2.0, handleThickness / 2.0);

        if (hoverProgress_ > 0.0) {
            painter.setOpacity(hoverProgress_);
            if (appearance_.cornerArrows) {
                drawCornerArrows(painter);
                return;
            }
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(appearance_.arrow, appearance_.arrowStroke / 10.0, Qt::SolidLine,
                                Qt::RoundCap, Qt::RoundJoin));
            const QPointF inset =
                orientation() == Qt::Vertical ? QPointF(0.0, 2.0) : QPointF(2.0, 0.0);
            const auto buttonCenter = [&](QStyle::SubControl button) {
                return QRectF(style()->subControlRect(QStyle::CC_ScrollBar, &option, button, this))
                    .center();
            };
            drawScrollChevron(painter, buttonCenter(QStyle::SC_ScrollBarSubLine) + inset,
                              orientation(), true, appearance_.arrowSize);
            if (appearance_.endArrowInBar)
                drawScrollChevron(painter, buttonCenter(QStyle::SC_ScrollBarAddLine) - inset,
                                  orientation(), false, appearance_.arrowSize);
        }
    }

    void enterEvent(QEnterEvent* event) override {
        QScrollBar::enterEvent(event);
        if (hoverChangedCallback_) {
            hoverChangedCallback_(true);
        }
        hoverDelay_.setHovered(true);
    }

    void leaveEvent(QEvent* event) override {
        QScrollBar::leaveEvent(event);
        if (hoverChangedCallback_) {
            hoverChangedCallback_(false);
        }
        hoverDelay_.setHovered(false);
    }

  private:
    void drawCornerArrows(QPainter& painter) {
        const qreal dpr = devicePixelRatioF();
        if (arrowDpr_ != dpr || arrowSize_ != appearance_.arrowSize ||
            arrowStroke_ != appearance_.arrowStroke || arrowColor_ != appearance_.arrow) {
            arrowDpr_ = dpr;
            arrowSize_ = appearance_.arrowSize;
            arrowStroke_ = appearance_.arrowStroke;
            arrowColor_ = appearance_.arrow;
            for (int index = 0; index < 2; ++index) {
                const int margin = qCeil(arrowStroke_ / 10.0 * dpr) + 2;
                const int side = qCeil(arrowSize_ * dpr) + 2 * margin;
                QImage image(side, side, QImage::Format_ARGB32_Premultiplied);
                image.setDevicePixelRatio(dpr);
                image.fill(Qt::transparent);
                QPainter raster(&image);
                raster.setRenderHint(QPainter::Antialiasing);
                raster.setPen(QPen(arrowColor_, arrowStroke_ / 10.0, Qt::SolidLine, Qt::RoundCap,
                                   Qt::RoundJoin));
                drawScrollChevron(raster, QPointF(side / (2 * dpr), side / (2 * dpr)), Qt::Vertical,
                                  index == 0, arrowSize_);
                raster.end();
                QRect ink;
                for (int y = 0; y < side; ++y)
                    for (int x = 0; x < side; ++x)
                        if (qAlpha(image.pixel(x, y)))
                            ink |= QRect(x, y, 1, 1);
                arrowImages_[index] = ink.isEmpty() ? QImage{} : image.copy(ink);
            }
        }
        const auto origin = mapTo(window(), QPoint());
        const auto size = window()->size() * dpr;
        const int stroke =
            appearance_.frameBorder > 0 ? qMax(1, qRound(appearance_.frameBorder * dpr)) : 0;
        const int inset = qRound(appearance_.frameShadow * dpr) + stroke;
        for (int index = 0; index < 2; ++index) {
            const auto& image = arrowImages_[index];
            if (image.isNull())
                continue;
            const int gap = (qRound(width() * dpr) - image.width()) / 2;
            const int x = size.width() - inset - gap - image.width();
            int bottom = size.height() - inset;
            if (auto* area = qobject_cast<QAbstractScrollArea*>(parentWidget()->parentWidget());
                area && area->horizontalScrollBar()->isVisible())
                bottom = qMin(bottom, qRound((origin.y() + height()) * dpr));
            const int shift = qRound(10 * dpr);
            const int y = index == 0 ? inset + gap + shift : bottom - gap - image.height() - shift;
            painter.drawImage(QPointF(x / dpr - origin.x(), y / dpr - origin.y()), image);
        }
    }
    qreal arrowDpr_ = 0;
    int arrowSize_ = 0;
    int arrowStroke_ = 0;
    QColor arrowColor_;
    QImage arrowImages_[2];
    [[nodiscard]] AnimationRole animationRole() const {
        if (appearance_.settingsAnimations)
            return orientation() == Qt::Vertical ? AnimationRole::SettingsVerticalScrollBar
                                                 : AnimationRole::SettingsHorizontalScrollBar;
        return orientation() == Qt::Vertical ? AnimationRole::VerticalScrollBar
                                             : AnimationRole::HorizontalScrollBar;
    }

    void animateHoverTo(const qreal target) {
        const qreal start = hoverProgress_;
        const qreal remainingDistance = std::abs(target - start);
        hoverAnimation_.stop();
        // После завершения QVariantAnimation остаётся на последнем кадре. Сначала возвращаем
        // внутреннее время в начало, чтобы новое конечное значение не применилось мгновенно.
        hoverAnimation_.setCurrentTime(0);
        hoverAnimation_.setStartValue(start);
        hoverAnimation_.setEndValue(target);
        configureAnimation(hoverAnimation_, animationRole(), remainingDistance);
        hoverAnimation_.start();
    }

    std::function<void(bool)> hoverChangedCallback_;
    RoundedScrollBarAppearance appearance_;
    QVariantAnimation hoverAnimation_;
    HoverDelay hoverDelay_;
    qreal hoverProgress_ = 0.0;
};

// Угол между полосами содержит конечную стрелку только той полосы, на которую наведён курсор.
// Так обе конечные стрелки находятся у внешней рамки, но никогда не накладываются друг на друга.
class ScrollBarCorner final : public QWidget {
  public:
    ScrollBarCorner(QScrollBar* horizontal, QScrollBar* vertical, QWidget* parent)
        : QWidget(parent), horizontal_(horizontal), vertical_(vertical), hoverAnimation_(this),
          hoverDelay_(this, [this](const HoverDelay::Target target) {
              animateArrowTo(target != 0 ? 1.0 : 0.0);
          }) {
        QPalette cornerPalette = palette();
        cornerPalette.setColor(QPalette::Base,
                               appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarTrack));
        setPalette(cornerPalette);
        setBackgroundRole(QPalette::Base);
        setAutoFillBackground(true);
        setAccessibleName(tr("Конечная стрелка прокрутки"));
        repeatTimer_.setSingleShot(true);
        hoverAnimation_.setObjectName(QStringLiteral("scrollBarCornerHoverAnimation"));
        configureAnimation(hoverAnimation_, AnimationRole::ScrollBarCorner);
        connect(&hoverAnimation_, &QVariantAnimation::valueChanged, this,
                [this](const QVariant& value) {
                    arrowOpacity_ = value.toReal();
                    update();
                });
        connect(&hoverAnimation_, &QVariantAnimation::finished, this, [this] {
            if (arrowOpacity_ <= 0.0 && !underMouse() && hoverDelay_.target() == 0) {
                activeOrientation_ = {};
                update();
            }
        });
        connect(&repeatTimer_, &QTimer::timeout, this, [this] {
            if (triggerActiveScrollBar())
                repeatTimer_.start(kScrollBarRepeatIntervalMs);
        });
    }

    void setScrollBarHovered(const Qt::Orientation orientation, const bool hovered) {
        const auto* bar = dynamic_cast<RoundedScrollBar*>(
            orientation == Qt::Vertical ? vertical_.data() : horizontal_.data());
        if (bar && (bar->appearance().endArrowInBar || !bar->appearance().hoverEnabled))
            return;
        if (hovered) {
            if (activeOrientation_.has_value() && activeOrientation_ != orientation) {
                hoverAnimation_.stop();
                arrowOpacity_ = 0.0;
                update();
            }
            activeOrientation_ = orientation;
            hoverDelay_.setTarget(orientation == Qt::Horizontal ? 1 : 2);
            return;
        }

        QTimer::singleShot(0, this, [this, orientation] {
            if (!underMouse() && activeOrientation_ == orientation) {
                repeatTimer_.stop();
                hoverDelay_.setTarget(0);
                animateArrowTo(0.0);
            }
        });
    }

  protected:
    void enterEvent(QEnterEvent* event) override {
        QWidget::enterEvent(event);
        const auto* bar = dynamic_cast<RoundedScrollBar*>(vertical_.data());
        if (bar && bar->appearance().endArrowInBar)
            return;
        if (!activeOrientation_.has_value()) {
            activeOrientation_ =
                event->position().x() <= event->position().y() ? Qt::Horizontal : Qt::Vertical;
        }
        hoverDelay_.setTarget(activeOrientation_ == Qt::Horizontal ? 1 : 2);
    }

    void leaveEvent(QEvent* event) override {
        QWidget::leaveEvent(event);
        repeatTimer_.stop();
        hoverDelay_.setHovered(false);
        animateArrowTo(0.0);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton || !activeOrientation_.has_value()) {
            QWidget::mousePressEvent(event);
            return;
        }
        if (triggerActiveScrollBar())
            repeatTimer_.start(kScrollBarInitialRepeatDelayMs);
        event->accept();
    }

    bool event(QEvent* event) override {
        if (event->type() == QEvent::Hide || event->type() == QEvent::UngrabMouse ||
            event->type() == QEvent::WindowDeactivate || event->type() == QEvent::EnabledChange)
            repeatTimer_.stop();
        return QWidget::event(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        repeatTimer_.stop();
        if (event->button() == Qt::LeftButton) {
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

    void paintEvent(QPaintEvent* event) override {
        QWidget::paintEvent(event);
        QPainter painter(this);
        const auto* vertical = dynamic_cast<RoundedScrollBar*>(vertical_.data());
        painter.fillRect(event->rect(), vertical ? vertical->appearance().track
                                                 : editorScrollBarAppearance().track);
        if (!activeOrientation_.has_value() || arrowOpacity_ <= 0.0) {
            return;
        }

        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(arrowOpacity_);
        painter.setBrush(Qt::NoBrush);
        const auto* bar = dynamic_cast<RoundedScrollBar*>(
            *activeOrientation_ == Qt::Vertical ? vertical_.data() : horizontal_.data());
        const auto appearance = bar ? bar->appearance() : editorScrollBarAppearance();
        if (!appearance.hoverEnabled)
            return;
        painter.setPen(QPen(appearance.arrow, appearance.arrowStroke / 10.0, Qt::SolidLine,
                            Qt::RoundCap, Qt::RoundJoin));
        const QPointF inset =
            *activeOrientation_ == Qt::Vertical ? QPointF(0.0, -2.0) : QPointF(-2.0, 0.0);
        drawScrollChevron(painter, QRectF(0, 0, width(), height()).center() + inset,
                          *activeOrientation_, false, appearance.arrowSize);
    }

  private:
    void animateArrowTo(const qreal target) {
        const qreal start = arrowOpacity_;
        const qreal remainingDistance = std::abs(target - start);
        hoverAnimation_.stop();
        hoverAnimation_.setCurrentTime(0);
        hoverAnimation_.setStartValue(start);
        hoverAnimation_.setEndValue(target);
        const auto* bar = dynamic_cast<RoundedScrollBar*>(vertical_.data());
        const auto role = bar && bar->appearance().settingsAnimations
                              ? AnimationRole::SettingsScrollBarCorner
                              : AnimationRole::ScrollBarCorner;
        setProperty("notexHoverAnimationDuration", animationDuration(*qApp, role));
        configureAnimation(hoverAnimation_, role, remainingDistance);
        hoverAnimation_.start();
    }

    bool triggerActiveScrollBar() {
        if (!activeOrientation_ || !isVisible() || !isEnabled())
            return false;
        QScrollBar* activeScrollBar =
            activeOrientation_ == Qt::Horizontal ? horizontal_.data() : vertical_.data();
        if (!activeScrollBar || activeScrollBar->value() == activeScrollBar->maximum())
            return false;
        activeScrollBar->triggerAction(QAbstractSlider::SliderSingleStepAdd);
        return isVisible() && activeScrollBar->value() < activeScrollBar->maximum();
    }

    QPointer<QScrollBar> horizontal_;
    QPointer<QScrollBar> vertical_;
    QTimer repeatTimer_;
    QVariantAnimation hoverAnimation_;
    HoverDelay hoverDelay_;
    std::optional<Qt::Orientation> activeOrientation_;
    qreal arrowOpacity_ = 0.0;
};

} // namespace

RoundedScrollBarAppearance editorScrollBarAppearance() {
    RoundedScrollBarAppearance result;
    result.track = appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarTrack);
    result.handle = appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarHandle);
    result.hoveredHandle = appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarHandleHover);
    result.arrow = appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarArrow);
    return result;
}

static QString scrollBarRules(const QString& objectName, Qt::Orientation direction,
                              const RoundedScrollBarAppearance& appearance) {
    const bool vertical = direction == Qt::Vertical;
    const QString selector = QLatin1Char('#') + objectName;
    const QString orientation =
        vertical ? QStringLiteral("vertical") : QStringLiteral("horizontal");
    const QString extent = vertical ? QStringLiteral("width") : QStringLiteral("height");
    const QString length = vertical ? QStringLiteral("height") : QStringLiteral("width");
    const QString track =
        appearance.track.name(appearance.track.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb);
    // Угловые стрелки сдвинуты внутрь: зона нажатия и начало ползунка следуют за ними.
    const int start = appearance.extent + (appearance.cornerArrows ? 5 : 0);
    const int end = appearance.endArrowInBar ? start : 0;
    const QString margin = vertical ? QStringLiteral("%1px 0 %2px 0").arg(start).arg(end)
                                    : QStringLiteral("0 %1px 0 %2px").arg(end).arg(start);
    return QStringLiteral(
               "%1 { %2: %3px; margin: %4; background: %5; } "
               "%1::handle:%6 { min-%7: %8px; margin: %9; border: none; background: transparent; } "
               "%1::sub-line:%6 { %7: %13px; border: none; background: %5; "
               "subcontrol-origin: margin; subcontrol-position: %10; } "
               "%1::add-line:%6 { %7: %11px; border: none; background: %5; "
               "subcontrol-origin: margin; subcontrol-position: %12; } "
               "%1::up-arrow, %1::down-arrow, %1::left-arrow, %1::right-arrow { width: 0; height: "
               "0; } "
               "%1::add-page:%6, %1::sub-page:%6 { background: %5; }")
        .arg(selector, extent)
        .arg(appearance.extent)
        .arg(margin, track, orientation, length)
        .arg(appearance.minimumLength)
        .arg(vertical ? QStringLiteral("2px 0") : QStringLiteral("0 2px"))
        .arg(vertical ? QStringLiteral("top") : QStringLiteral("left"))
        .arg(end)
        .arg(vertical ? QStringLiteral("bottom") : QStringLiteral("right"))
        .arg(start);
}

void setRoundedScrollBarsAppearance(QAbstractScrollArea& area,
                                    const RoundedScrollBarAppearance& vertical,
                                    const RoundedScrollBarAppearance& horizontal) {
    for (QScrollBar* bar : {area.verticalScrollBar(), area.horizontalScrollBar()}) {
        auto* rounded = dynamic_cast<RoundedScrollBar*>(bar);
        if (!rounded)
            continue;
        auto appearance = bar->orientation() == Qt::Vertical ? vertical : horizontal;
        appearance.extent =
            qMax(appearance.extent, qMax(appearance.idleThickness, appearance.hoveredThickness));
        rounded->setAppearance(appearance);
        const QString rules = scrollBarRules(bar->objectName(), bar->orientation(), appearance);
        if (bar->styleSheet() != rules)
            bar->setStyleSheet(rules);
        bar->setAttribute(Qt::WA_OpaquePaintEvent, appearance.track.alpha() == 255);
    }
    if (auto* corner = area.cornerWidget()) {
        corner->setProperty("notexHoverAnimationDuration",
                            animationDuration(*qApp, vertical.settingsAnimations
                                                         ? AnimationRole::SettingsScrollBarCorner
                                                         : AnimationRole::ScrollBarCorner));
        QPalette palette = corner->palette();
        palette.setColor(QPalette::Base, vertical.track);
        corner->setPalette(palette);
        corner->update();
    }
}

void installRoundedScrollBars(QAbstractScrollArea& area, bool withCorner) {
    if (dynamic_cast<RoundedScrollBar*>(area.verticalScrollBar()) &&
        dynamic_cast<RoundedScrollBar*>(area.horizontalScrollBar()))
        return;
    auto* roundedVerticalScrollBar = new RoundedScrollBar(Qt::Vertical, &area);
    auto* roundedHorizontalScrollBar = new RoundedScrollBar(Qt::Horizontal, &area);
    roundedVerticalScrollBar->setObjectName(QStringLiteral("editorVerticalScrollBar"));
    roundedHorizontalScrollBar->setObjectName(QStringLiteral("editorHorizontalScrollBar"));
    area.setVerticalScrollBar(roundedVerticalScrollBar);
    area.setHorizontalScrollBar(roundedHorizontalScrollBar);
    if (withCorner) {
        auto* scrollBarCorner =
            new ScrollBarCorner(roundedHorizontalScrollBar, roundedVerticalScrollBar, &area);
        scrollBarCorner->setObjectName(QStringLiteral("roundedScrollBarCorner"));
        scrollBarCorner->setProperty("notexHoverAnimationDuration",
                                     animationDuration(*qApp, AnimationRole::ScrollBarCorner));
        area.setCornerWidget(scrollBarCorner);
        roundedVerticalScrollBar->setHoverChangedCallback([scrollBarCorner](const bool hovered) {
            scrollBarCorner->setScrollBarHovered(Qt::Vertical, hovered);
        });
        roundedHorizontalScrollBar->setHoverChangedCallback([scrollBarCorner](const bool hovered) {
            scrollBarCorner->setScrollBarHovered(Qt::Horizontal, hovered);
        });
    }

    area.verticalScrollBar()->setProperty(
        "notexHoverAnimationDuration", animationDuration(*qApp, AnimationRole::VerticalScrollBar));
    area.horizontalScrollBar()->setProperty(
        "notexHoverAnimationDuration",
        animationDuration(*qApp, AnimationRole::HorizontalScrollBar));

    refreshRoundedScrollBars(area);
}

QString roundedScrollBarStyleSheet() {
    const auto appearance = editorScrollBarAppearance();
    return scrollBarRules(QStringLiteral("editorVerticalScrollBar"), Qt::Vertical, appearance) +
           scrollBarRules(QStringLiteral("editorHorizontalScrollBar"), Qt::Horizontal, appearance);
}

void refreshRoundedScrollBars(QAbstractScrollArea& area) {
    const auto appearance = editorScrollBarAppearance();
    setRoundedScrollBarsAppearance(area, appearance, appearance);
}

} // namespace notex::ui
