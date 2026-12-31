#include "ui/document_tab_bar.h"
#include "ui/document_settings.h"

#include "ui/animation_settings.h"

#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/logical_pixel_font.h"
#include "ui/title_bar_metrics.h"

#include "ui/smooth_scroll.h"
#include <QAbstractButton>
#include <QApplication>
#include <QContextMenuEvent>
#include <QCursor>
#include <QEnterEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QHideEvent>
#include <QHoverEvent>
#include <QInputDevice>
#include <QLinearGradient>
#include <QMenu>
#include <QMouseEvent>
#include <QMoveEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointingDevice>
#include <QProxyStyle>
#include <QRegion>
#include <QResizeEvent>
#include <QShowEvent>
#include <QStyle>
#include <QStyleOption>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include <QWheelEvent>

#include <algorithm>
#include <functional>
#include <utility>

namespace notex::ui {

namespace {

constexpr int kOverflowMinimumWidth = 224;
constexpr int kScrollButtonWidth = kTitleBarNavigationButtonWidth;
constexpr int kScrollHighlightWidth = kTitleBarNavigationHighlightExtent - 1;
constexpr qreal kScrollHighlightGap = 2.0;
constexpr int kLeftEdgeGuardWidth = 0;
constexpr qreal kMaximumSmoothScrollElapsedMs = 32.0;
constexpr int kDragAutoScrollEdgeWidth = 20;
constexpr int kTabHorizontalTrim = 3;
constexpr int kPinnedTabWidth = 64 - kTabHorizontalTrim * 2;
constexpr int kUnpinnedTabMinimumWidth = 150;
constexpr int kUnpinnedTabMaximumWidth = 220;
constexpr int kTabHighlightHorizontalInset = 3;
constexpr int kTabHighlightVerticalInset = 5;
constexpr int kTabLabelLeftInset = 12;
constexpr int kTabEdgeContentShift = 2;
constexpr int kTabEdgeContentGuard = kTabHighlightHorizontalInset - kTabEdgeContentShift;
constexpr int kTabEdgeFadeInset = 5;
static_assert(kTitleBarNavigationHighlightHorizontalMargin == kTabEdgeFadeNeighborGap);
static_assert(kTabEdgeContentGuard > 0);
constexpr int kActiveTabLabelVerticalOffset = -1;
constexpr int kInactiveTabLabelVerticalOffset = -2;
constexpr int kPinnedTabLabelVerticalOffset = 0;
constexpr int kTabCloseButtonExtent = 24;
constexpr qreal kTabCloseGlyphHalfExtent = 3.0;
constexpr qreal kTabCloseGlyphStrokeWidth = 1.5;
constexpr int kTabCloseGlyphVisibilityHalfExtent = 4;
constexpr int kTabCloseHighlightInset = 3;
constexpr qreal kTabCloseHighlightRadius = 6.5;
constexpr int kTabCloseHighlightRightGap = 6;
constexpr qreal kTabHighlightRadius = 12.0;
constexpr int kInactiveTabCloseVerticalOffset = -1;
constexpr int kInactiveTabSeparatorWidth = 2;
constexpr int kInactiveTabSeparatorHeight = 12;
constexpr qreal kInactiveTabSeparatorRadius = 1.0;

bool isScrollButton(const QWidget* widget) {
    return widget && qobject_cast<const QToolButton*>(widget) &&
           widget->objectName().startsWith(QStringLiteral("Scroll"));
}

QRect tabVisualRect(const QRect& tabRect, const int index, const int count) {
    QRect result = tabRect;
    if (index < 0 || index >= count) {
        return result;
    }
    if (index == 0) {
        result.adjust(kTabEdgeContentGuard, 0, 0, 0);
    }
    if (index == count - 1) {
        result.adjust(0, 0, -kTabEdgeContentGuard, 0);
    }
    return result;
}

QColor colorProperty(const QWidget* widget, const char* name, const QColor& fallback) {
    const QColor color = widget ? widget->property(name).value<QColor>() : QColor();
    return color.isValid() ? color : fallback;
}

qreal radiusProperty(const QWidget* widget, const char* name, const qreal fallback) {
    const QVariant value = widget ? widget->property(name) : QVariant();
    return value.isValid() ? std::max(0.0, value.toReal()) : fallback;
}

QRectF centeredNavigationHighlightRect(const QWidget* widget) {
    const QRectF bounds(widget->rect());
    QRectF result(QPointF(), QSizeF(kScrollHighlightWidth, kTitleBarNavigationHighlightExtent));
    result.moveCenter(bounds.center() + QPointF(0.5, 0.0));
    return result;
}

bool roundedRectContains(const QRectF& bounds, const qreal radius, const QPointF& position) {
    if (!bounds.contains(position)) {
        return false;
    }
    QPainterPath path;
    path.addRoundedRect(bounds, radius, radius);
    return path.contains(position);
}

void drawTabCloseGlyph(QPainter& painter, const QRectF& bounds, const QColor& color) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, kTabCloseGlyphStrokeWidth, Qt::SolidLine, Qt::RoundCap));
    const QPointF center = bounds.center();
    painter.drawLine(center - QPointF(kTabCloseGlyphHalfExtent, kTabCloseGlyphHalfExtent),
                     center + QPointF(kTabCloseGlyphHalfExtent, kTabCloseGlyphHalfExtent));
    painter.drawLine(center + QPointF(kTabCloseGlyphHalfExtent, -kTabCloseGlyphHalfExtent),
                     center + QPointF(-kTabCloseGlyphHalfExtent, kTabCloseGlyphHalfExtent));
    painter.restore();
}

} // namespace

class TabBarStyle final : public QProxyStyle {
  public:
    TabBarStyle() : QProxyStyle(QStringLiteral("Fusion")) {}

    void setSyntheticPixelScrollActive(const bool active) noexcept {
        syntheticPixelScrollActive_ = active;
    }

    [[nodiscard]] int pixelMetric(const PixelMetric metric, const QStyleOption* option,
                                  const QWidget* widget) const override {
        if (metric == QStyle::PM_TabBarScrollButtonWidth) {
            return kScrollButtonWidth;
        }
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

    [[nodiscard]] QRect subElementRect(const SubElement element, const QStyleOption* option,
                                       const QWidget* widget) const override {
        if (element == QStyle::SE_TabBarTearIndicatorLeft ||
            element == QStyle::SE_TabBarTearIndicatorRight) {
            return {};
        }
        QRect result = QProxyStyle::subElementRect(element, option, widget);
        const auto* tabOption = qstyleoption_cast<const QStyleOptionTab*>(option);
        const auto* tabBar = qobject_cast<const DocumentTabBar*>(widget);
        if (element == QStyle::SE_TabBarTabRightButton && tabOption && tabBar) {
            const bool selected = tabOption->state.testFlag(QStyle::State_Selected);
            const QRect tabHighlightRect =
                tabVisualRect(tabOption->rect, tabOption->tabIndex, tabBar->count())
                    .adjusted(kTabHighlightHorizontalInset, kTabHighlightVerticalInset,
                              -kTabHighlightHorizontalInset, -kTabHighlightVerticalInset);
            const QRect closeHighlightRect =
                result.adjusted(kTabCloseHighlightInset, kTabCloseHighlightInset,
                                -kTabCloseHighlightInset, -kTabCloseHighlightInset);
            result.translate(tabHighlightRect.right() - kTabCloseHighlightRightGap -
                                 closeHighlightRect.right(),
                             selected ? 0 : kInactiveTabCloseVerticalOffset);
        }
        return result;
    }

    [[nodiscard]] int styleHint(const StyleHint hint, const QStyleOption* option,
                                const QWidget* widget,
                                QStyleHintReturn* returnData) const override {
        if (hint == QStyle::SH_TabBar_AllowWheelScrolling && widget &&
            syntheticPixelScrollActive_) {
            return 1;
        }
        const auto* tabBar = qobject_cast<const DocumentTabBar*>(widget);
        if (hint == QStyle::SH_Widget_Animation_Duration && tabBar &&
            tabBar->property("notexTabDragActive").toBool()) {
            // Qt запускает отдельную анимацию для каждой вытесненной вкладки. При быстрых
            // перестановках они стартуют в разное время и визуально наезжают друг на друга.
            // Во время перетаскивания их заменяет единая анимация DocumentTabBar.
            return 0;
        }
        if (hint == QStyle::SH_Widget_Animation_Duration) {
            return animationDuration(*qApp, AnimationRole::QtWidget);
        }
        if (hint == QStyle::SH_ToolTip_WakeUpDelay || hint == QStyle::SH_ToolTip_FallAsleepDelay) {
            return animationTiming(*qApp)
                .value(hint == QStyle::SH_ToolTip_WakeUpDelay
                           ? QStringLiteral("toolTipWakeUpMs")
                           : QStringLiteral("toolTipFallAsleepMs"))
                .toInt();
        }
        return QProxyStyle::styleHint(hint, option, widget, returnData);
    }

    void drawControl(const ControlElement element, const QStyleOption* option, QPainter* painter,
                     const QWidget* widget) const override {
        const auto* sourceTabOption = qstyleoption_cast<const QStyleOptionTab*>(option);
        const auto* tabBar = qobject_cast<const DocumentTabBar*>(widget);
        QStyleOptionTab positionedTabOption;
        const QStyleOption* positionedOption = option;
        if (sourceTabOption && tabBar) {
            const int offset = tabBar->tabVisualOffset(sourceTabOption->tabIndex);
            if (offset != 0) {
                positionedTabOption = *sourceTabOption;
                positionedTabOption.rect.translate(offset, 0);
                positionedOption = &positionedTabOption;
            }
        }

        if (element == QStyle::CE_TabBarTabLabel && painter) {
            const auto* tabOption = qstyleoption_cast<const QStyleOptionTab*>(positionedOption);
            if (tabOption && tabBar) {
                const bool selected = tabOption->state.testFlag(QStyle::State_Selected);
                const QFont visualFont =
                    selected ? tabBar->activeTabLabelFont() : tabBar->inactiveTabLabelFont();
                const QColor visualColor =
                    selected ? tabBar->activeTabLabelColor() : tabBar->inactiveTabLabelColor();
                QStyleOptionTab visualOption(*tabOption);
                visualOption.fontMetrics = QFontMetrics(visualFont);
                visualOption.palette.setColor(QPalette::WindowText, visualColor);
                const QRect contentRect =
                    tabVisualRect(tabOption->rect, tabOption->tabIndex, tabBar->count());
                visualOption.rect = contentRect;
                int verticalOffset =
                    selected ? kActiveTabLabelVerticalOffset : kInactiveTabLabelVerticalOffset;
                if (tabBar->isTabPinned(tabOption->tabIndex)) {
                    verticalOffset = kPinnedTabLabelVerticalOffset;
                }
                visualOption.rect.translate(0, verticalOffset);
                painter->save();
                painter->setFont(visualFont);
                if (visualOption.icon.isNull() && !visualOption.text.isEmpty()) {
                    const QRect textRect = QProxyStyle::subElementRect(QStyle::SE_TabBarTabText,
                                                                       &visualOption, widget);
                    const int requestedInkLeft =
                        contentRect.left() + kTabHighlightHorizontalInset + kTabLabelLeftInset;
                    const int availableWidth = textRect.right() - requestedInkLeft + 1;
                    const QString elidedText = visualOption.fontMetrics.elidedText(
                        visualOption.text, Qt::ElideRight, qMax(0, availableWidth));
                    const int inkLeftBearing =
                        visualOption.fontMetrics.tightBoundingRect(elidedText).left();
                    const QRect leftAlignedTextRect(
                        requestedInkLeft - inkLeftBearing, textRect.top(),
                        textRect.right() - requestedInkLeft + inkLeftBearing + 1,
                        textRect.height());
                    QProxyStyle::drawItemText(painter, leftAlignedTextRect,
                                              Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                                              visualOption.palette,
                                              visualOption.state.testFlag(QStyle::State_Enabled),
                                              elidedText, QPalette::WindowText);
                } else {
                    QProxyStyle::drawControl(element, &visualOption, painter, widget);
                }
                painter->restore();
                // Во время перетаскивания Qt поднимает дочернюю кнопку закрытия над всеми
                // вкладками. Рисуем крестик в слое его вкладки, чтобы порядок перекрытия
                // совпадал с текстом и подсветкой.
                if (tabBar->property("notexCloseButtonVisualsSuppressed").toBool() &&
                    tabOption->tabIndex >= 0 && !tabBar->isTabPinned(tabOption->tabIndex)) {
                    const QWidget* closeButton =
                        tabBar->tabButton(tabOption->tabIndex, QTabBar::RightSide);
                    if (closeButton && closeButton->isVisible() &&
                        closeButton->property("notexVisualSuppressed").toBool()) {
                        const QRect closeRect =
                            subElementRect(QStyle::SE_TabBarTabRightButton, tabOption, widget);
                        drawTabCloseGlyph(
                            *painter, closeRect,
                            selected ? tabBar->titleBarColorScheme().activeTabCloseGlyph
                                     : tabBar->titleBarColorScheme().inactiveTabCloseGlyph);
                    }
                }
                return;
            }
        }
        if (element == QStyle::CE_TabBarTabShape) {
            const auto* tabOption = qstyleoption_cast<const QStyleOptionTab*>(positionedOption);
            if (!tabOption || !painter)
                return;
            const int tabIndex = tabOption->tabIndex;
            const auto closeButtonHovered = [tabBar](const int index) {
                if (!tabBar || index < 0 || index >= tabBar->count()) {
                    return false;
                }
                const QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
                return closeButton && closeButton->property("notexHovered").toBool();
            };

            const int pointerHoveredTab =
                tabBar ? tabBar->property("notexPointerHoveredTabIndex").toInt() : -1;
            const bool tabDragActive = tabBar && tabBar->property("notexTabDragActive").toBool();
            const bool navigationHoverActive =
                tabBar && tabBar->property("notexNavigationHoverActive").toBool();
            const auto tabHovered = [pointerHoveredTab, &closeButtonHovered](const int index) {
                return index == pointerHoveredTab || closeButtonHovered(index);
            };

            const bool moving = tabOption->position == QStyleOptionTab::Moving;
            if (!moving) {
                painter->fillRect(tabOption->rect, tabOption->palette.color(QPalette::Window));
            }
            const bool selected = tabOption->state.testFlag(QStyle::State_Selected);
            const bool hovered = !tabDragActive && !navigationHoverActive && tabHovered(tabIndex);
            if (selected || hovered) {
                const QRectF highlightRect =
                    QRectF(tabVisualRect(tabOption->rect, tabIndex, tabBar ? tabBar->count() : 0))
                        .adjusted(kTabHighlightHorizontalInset, kTabHighlightVerticalInset,
                                  -kTabHighlightHorizontalInset, -kTabHighlightVerticalInset);
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing);
                painter->setPen(Qt::NoPen);
                painter->setBrush(
                    tabOption->palette.color(selected ? QPalette::Base : QPalette::Midlight));
                const qreal highlightRadius = radiusProperty(
                    tabBar,
                    selected ? "notexActiveTabHighlightRadius" : "notexInactiveTabHighlightRadius",
                    kTabHighlightRadius);
                painter->drawRoundedRect(highlightRect, highlightRadius, highlightRadius);
                painter->restore();
            }

            const int leftIndex = tabIndex - 1;
            if (!tabBar || leftIndex < 0 || tabIndex >= tabBar->count()) {
                return;
            }
            const qreal separatorOpacity = tabBar->separatorOpacity(leftIndex);
            if (separatorOpacity <= 0.0) {
                return;
            }
            // Линия всегда рисуется вместе с правой вкладкой и потому не перекрывается её
            // фоном. Во время движения влево координата всё равно берётся у левой вкладки,
            // за которой линия должна следовать. Половина ширины с каждой стороны границы
            // сохраняет одинаковое расстояние до обеих подсветок.
            const bool followsLeftTab = tabBar->separatorFollowsLeftTab(leftIndex);
            const qreal boundary = followsLeftTab ? tabBar->tabDisplayRect(leftIndex).right() +
                                                        1.0 + tabBar->tabVisualOffset(leftIndex)
                                                  : tabOption->rect.left();
            const qreal separatorLeft = boundary - kInactiveTabSeparatorWidth / 2.0;
            const QRectF separatorRect(
                separatorLeft,
                tabOption->rect.top() +
                    (tabOption->rect.height() - kInactiveTabSeparatorHeight) / 2.0,
                kInactiveTabSeparatorWidth, kInactiveTabSeparatorHeight);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            QColor separatorColor = tabBar->titleBarColorScheme().tabSeparator;
            separatorColor.setAlphaF(separatorColor.alphaF() * separatorOpacity);
            painter->setBrush(separatorColor);
            painter->drawRoundedRect(separatorRect, kInactiveTabSeparatorRadius,
                                     kInactiveTabSeparatorRadius);
            painter->restore();
            return;
        }
        QProxyStyle::drawControl(element, option, painter, widget);
    }

    void drawPrimitive(const PrimitiveElement element, const QStyleOption* option,
                       QPainter* painter, const QWidget* widget) const override {
        if (element == QStyle::PE_PanelButtonTool && painter && isScrollButton(widget)) {
            const TitleBarColorScheme defaults = defaultTitleBarColorScheme();
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->fillRect(widget->rect(), colorProperty(widget, "notexBackgroundColor",
                                                            defaults.panelBackground));
            if (widget->isEnabled() && widget->property("notexDelayedHover").toBool()) {
                painter->setPen(Qt::NoPen);
                painter->setBrush(
                    colorProperty(widget, "notexHoverColor", defaults.scrollArrowHighlight));
                const qreal highlightRadius =
                    radiusProperty(widget, "notexHoverRadius", kTitleBarNavigationHighlightRadius);
                painter->drawRoundedRect(centeredNavigationHighlightRect(widget), highlightRadius,
                                         highlightRadius);
            }
            painter->restore();
            return;
        }
        if (element == QStyle::PE_IndicatorTabTearLeft ||
            element == QStyle::PE_IndicatorTabTearRight) {
            // Системный tear-indicator имеет волнистую форму. Полоса NoteX
            // использует прямое обрезание вкладок без декоративного края.
            return;
        }
        if (element != QStyle::PE_IndicatorArrowLeft && element != QStyle::PE_IndicatorArrowRight) {
            QProxyStyle::drawPrimitive(element, option, painter, widget);
            return;
        }

        const QPointF center = isScrollButton(widget)
                                   ? centeredNavigationHighlightRect(widget).center()
                                   : QRectF(option->rect).center();
        QPolygonF arrow;
        if (element == QStyle::PE_IndicatorArrowLeft) {
            arrow << QPointF(center.x() + kTitleBarNavigationArrowShortHalfExtent,
                             center.y() - kTitleBarNavigationArrowLongHalfExtent)
                  << QPointF(center.x() - kTitleBarNavigationArrowShortHalfExtent, center.y())
                  << QPointF(center.x() + kTitleBarNavigationArrowShortHalfExtent,
                             center.y() + kTitleBarNavigationArrowLongHalfExtent);
        } else {
            arrow << QPointF(center.x() - kTitleBarNavigationArrowShortHalfExtent,
                             center.y() - kTitleBarNavigationArrowLongHalfExtent)
                  << QPointF(center.x() + kTitleBarNavigationArrowShortHalfExtent, center.y())
                  << QPointF(center.x() - kTitleBarNavigationArrowShortHalfExtent,
                             center.y() + kTitleBarNavigationArrowLongHalfExtent);
        }

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const QPalette::ColorGroup colorGroup =
            option->state.testFlag(QStyle::State_Enabled) ? QPalette::Active : QPalette::Disabled;
        painter->setPen(QPen(option->palette.color(colorGroup, QPalette::ButtonText),
                             kTitleBarNavigationGlyphStrokeWidth, Qt::SolidLine, Qt::RoundCap,
                             Qt::RoundJoin));
        painter->setBrush(Qt::NoBrush);
        painter->drawPolyline(arrow);
        painter->restore();
    }

  private:
    bool syntheticPixelScrollActive_ = false;
};

namespace {

class TabCloseButton final : public QAbstractButton {
  public:
    explicit TabCloseButton(QWidget* parent, std::function<void()> hoverStateChanged)
        : QAbstractButton(parent), hoverStateChanged_(std::move(hoverStateChanged)),
          hoverDelay_(this, [this](const HoverDelay::Target target) {
              setProperty("notexHovered", target != 0);
              update();
              if (parentWidget()) {
                  parentWidget()->update();
              }
              hoverStateChanged_();
          }) {
        setFixedSize(kTabCloseButtonExtent, kTabCloseButtonExtent);
        setProperty("notexGlyphHalfExtent", kTabCloseGlyphHalfExtent);
        setProperty("notexGlyphStrokeWidth", kTabCloseGlyphStrokeWidth);
        setProperty("notexHoverInset", kTabCloseHighlightInset);
        setProperty("notexHoverRadius", kTabCloseHighlightRadius);
        setProperty("notexPointerHighlightInset", kTabCloseHighlightInset);
        setProperty("notexPointerHighlightRadius", kTabCloseHighlightRadius);
        setProperty("notexActiveTab", false);
        setProperty("notexHovered", false);
        setProperty("notexVisualSuppressed", false);
        setFocusPolicy(Qt::NoFocus);
        setMouseTracking(true);
        setAttribute(Qt::WA_Hover);
        setVisualColors(defaultTitleBarColorScheme());
    }

    void setVisualColors(const TitleBarColorScheme& colors) {
        activeGlyphColor_ = colors.activeTabCloseGlyph;
        inactiveGlyphColor_ = colors.inactiveTabCloseGlyph;
        activeHoverColor_ = colors.activeTabCloseHighlight;
        inactiveHoverColor_ = colors.inactiveTabCloseHighlight;
        setProperty("notexActiveGlyphColor", activeGlyphColor_);
        setProperty("notexInactiveGlyphColor", inactiveGlyphColor_);
        setProperty("notexActiveHoverColor", activeHoverColor_);
        setProperty("notexInactiveHoverColor", inactiveHoverColor_);
        updateCurrentColorProperties();
        update();
    }

    void setHighlightCornerRadii(const qreal activeRadius, const qreal inactiveRadius) {
        setProperty("notexActiveHoverRadius", normalizedCornerRadius(activeRadius));
        setProperty("notexInactiveHoverRadius", normalizedCornerRadius(inactiveRadius));
        updateCurrentRadiusProperties();
        update();
    }

    void setVisualSuppressed(const bool suppressed) {
        if (visualSuppressed_ == suppressed) {
            return;
        }
        visualSuppressed_ = suppressed;
        hoverDelay_.setHovered(false);
        setProperty("notexHovered", false);
        setProperty("notexVisualSuppressed", suppressed);
        update();
    }

    void clearHover() { hoverDelay_.setHovered(false); }

    void setActiveTab(const bool active) {
        if (activeTab_ == active) {
            updateCurrentRadiusProperties();
            return;
        }
        activeTab_ = active;
        setProperty("notexActiveTab", activeTab_);
        updateCurrentColorProperties();
        updateCurrentRadiusProperties();
        update();
    }

  protected:
    void enterEvent(QEnterEvent* event) override {
        QAbstractButton::enterEvent(event);
        updateHover(event->position());
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        QAbstractButton::mouseMoveEvent(event);
        updateHover(event->position());
    }

    void leaveEvent(QEvent* event) override {
        QAbstractButton::leaveEvent(event);
        hoverDelay_.setHovered(false);
    }

    [[nodiscard]] bool hitButton(const QPoint& position) const override {
        return pointerHighlightContains(this, QPointF(position));
    }

    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event)
        if (visualSuppressed_) {
            return;
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (hoverDelay_.active()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(activeTab_ ? activeHoverColor_ : inactiveHoverColor_);
            const qreal highlightRadius = radiusProperty(
                this, activeTab_ ? "notexActiveHoverRadius" : "notexInactiveHoverRadius",
                kTabCloseHighlightRadius);
            painter.drawRoundedRect(
                rect().adjusted(kTabCloseHighlightInset, kTabCloseHighlightInset,
                                -kTabCloseHighlightInset, -kTabCloseHighlightInset),
                highlightRadius, highlightRadius);
        }
        drawTabCloseGlyph(painter, rect(), activeTab_ ? activeGlyphColor_ : inactiveGlyphColor_);
    }

  private:
    void updateCurrentColorProperties() {
        setProperty("notexGlyphColor", activeTab_ ? activeGlyphColor_ : inactiveGlyphColor_);
        setProperty("notexHoverColor", activeTab_ ? activeHoverColor_ : inactiveHoverColor_);
    }

    void updateCurrentRadiusProperties() {
        const qreal radius =
            radiusProperty(this, activeTab_ ? "notexActiveHoverRadius" : "notexInactiveHoverRadius",
                           kTabCloseHighlightRadius);
        setProperty("notexHoverRadius", radius);
        setProperty("notexPointerHighlightRadius", radius);
    }

    void updateHover(const QPointF& position) {
        auto* tabBar = static_cast<DocumentTabBar*>(parentWidget());
        hoverDelay_.setHovered(!visualSuppressed_ && pointerHighlightContains(this, position) &&
                               tabBar->acceptsPointerHover());
    }

    std::function<void()> hoverStateChanged_;
    HoverDelay hoverDelay_;
    QColor activeGlyphColor_;
    QColor inactiveGlyphColor_;
    QColor activeHoverColor_;
    QColor inactiveHoverColor_;
    bool visualSuppressed_ = false;
    bool activeTab_ = false;
};

enum class TabEdgeFadeDirection {
    Left,
    Right,
};

class TabEdgeFadeOverlay final : public QWidget {
  public:
    TabEdgeFadeOverlay(const TabEdgeFadeDirection direction, QWidget* parent)
        : QWidget(parent), direction_(direction) {
        setObjectName(direction == TabEdgeFadeDirection::Left ? QStringLiteral("leftTabEdgeFade")
                                                              : QStringLiteral("rightTabEdgeFade"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setProperty("notexFadeDirection", direction == TabEdgeFadeDirection::Left
                                              ? QStringLiteral("left")
                                              : QStringLiteral("right"));
        setProperty("notexBoundaryIsOpaque", true);
        setProperty("notexInteriorIsTransparent", true);
        setProperty("notexTabEdgeFadeOverlay", true);
        setProperty("notexFadeWidth", kTabEdgeFadeWidth);
        setProperty("notexFadeInset", kTabEdgeFadeInset);
        setProperty("notexFadeColor", defaultTitleBarColorScheme().panelBackground);
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event)
        const QColor opaque =
            colorProperty(this, "notexFadeColor", defaultTitleBarColorScheme().panelBackground);
        QColor transparent = opaque;
        transparent.setAlpha(0);

        const int fadeWidth = std::min(kTabEdgeFadeWidth, width());
        QRect fadeRect = rect();
        if (direction_ == TabEdgeFadeDirection::Left) {
            fadeRect.setLeft(fadeRect.right() - fadeWidth + 1);
        } else {
            fadeRect.setRight(fadeRect.left() + fadeWidth - 1);
        }
        QLinearGradient gradient(QPointF(fadeRect.left(), fadeRect.center().y()),
                                 QPointF(fadeRect.right(), fadeRect.center().y()));
        if (direction_ == TabEdgeFadeDirection::Left) {
            gradient.setColorAt(0.0, opaque);
            gradient.setColorAt(1.0, transparent);
        } else {
            gradient.setColorAt(0.0, transparent);
            gradient.setColorAt(1.0, opaque);
        }

        QPainter painter(this);
        QRect backgroundRect = rect();
        if (direction_ == TabEdgeFadeDirection::Left) {
            backgroundRect.setRight(fadeRect.left() - 1);
        } else {
            backgroundRect.setLeft(fadeRect.right() + 1);
        }
        painter.fillRect(backgroundRect, opaque);
        painter.fillRect(fadeRect, gradient);
    }

  private:
    TabEdgeFadeDirection direction_;
};

} // namespace

class FixedPinnedTabOverlay final : public QWidget {
  public:
    FixedPinnedTabOverlay(DocumentTabBar* owner, QWidget* parent) : QWidget(parent), owner_(owner) {
        setObjectName(QStringLiteral("fixedPinnedTabOverlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_OpaquePaintEvent);
        setProperty("notexSeparatePinnedList", true);
        hide();
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event)
        QPainter painter(this);
        owner_->paintFixedPinnedTabs(painter);
    }

  private:
    DocumentTabBar* owner_ = nullptr;
};

DocumentTabBar::DocumentTabBar(QWidget* parent)
    : QTabBar(parent), pointerHoverDelay_(this, [this](const HoverDelay::Target target) {
          applyPointerHoveredTab(target == 0 ? -1 : static_cast<int>(target - 1));
      }) {
    tabBarStyle_ = new TabBarStyle;
    tabBarStyle_->setParent(this);
    setStyle(tabBarStyle_);

    setObjectName(QStringLiteral("documentTabBar"));
    // Собственная отложенная подсветка вкладок не должна зависеть от того,
    // включает ли базовый стиль Qt события наведения при polish().
    setAttribute(Qt::WA_Hover);
    setMouseTracking(true);
    setFixedHeight(kTitleBarHeight);
    // Явный layout-шрифт не наследует последующие изменения общего шрифта интерфейса.
    // Названия рисуются отдельным визуальным шрифтом через TabBarStyle.
    setFont(font());
    activeTabLabelFont_ = defaultSegoeFont(12, QFont::DemiBold);
    inactiveTabLabelFont_ = activeTabLabelFont_;
    activeTabLabelColor_ = titleBarColorScheme_.activeTabText;
    inactiveTabLabelColor_ = titleBarColorScheme_.inactiveTabText;
    QPalette tabPalette = palette();
    // У названий собственный цвет, включая окна, открытые после настройки интерфейса.
    tabPalette.setColor(QPalette::Window, titleBarColorScheme_.inactiveTabBackground);
    tabPalette.setColor(QPalette::Base, titleBarColorScheme_.activeTabBackground);
    tabPalette.setColor(QPalette::Midlight, titleBarColorScheme_.inactiveTabHighlight);
    tabPalette.setColor(QPalette::WindowText, titleBarColorScheme_.activeTabText);
    tabPalette.setColor(QPalette::Active, QPalette::ButtonText, titleBarColorScheme_.scrollArrow);
    tabPalette.setColor(QPalette::Inactive, QPalette::ButtonText, titleBarColorScheme_.scrollArrow);
    setPalette(tabPalette);
    setProperty("notexTabLabelVisualFont", activeTabLabelFont_);
    setProperty("notexActiveTabLabelVisualFont", activeTabLabelFont_);
    setProperty("notexInactiveTabLabelVisualFont", inactiveTabLabelFont_);
    setProperty("notexActiveTabLabelColor", activeTabLabelColor_);
    setProperty("notexInactiveTabLabelColor", inactiveTabLabelColor_);
    setProperty("notexTabFontKeepsGeometry", true);
    setProperty("notexTabHorizontalTrim", kTabHorizontalTrim);
    setProperty("notexTabHighlightHorizontalInset", kTabHighlightHorizontalInset);
    setProperty("notexTabHighlightVerticalInset", kTabHighlightVerticalInset);
    setProperty("notexTabHighlightRadius", kTabHighlightRadius);
    setProperty("notexActiveTabHighlightRadius", kTabHighlightRadius);
    setProperty("notexInactiveTabHighlightRadius", kTabHighlightRadius);
    setProperty("notexTabCloseHighlightRadius", kTabCloseHighlightRadius);
    setProperty("notexActiveTabCloseHighlightRadius", kTabCloseHighlightRadius);
    setProperty("notexInactiveTabCloseHighlightRadius", kTabCloseHighlightRadius);
    setProperty("notexTabLabelLeftInset", kTabLabelLeftInset);
    setProperty("notexTabLabelsLeftAligned", true);
    setProperty("notexTabLabelVerticalOffset", kInactiveTabLabelVerticalOffset);
    setProperty("notexActiveTabLabelVerticalOffset", kActiveTabLabelVerticalOffset);
    setProperty("notexInactiveTabLabelVerticalOffset", kInactiveTabLabelVerticalOffset);
    setProperty("notexPinnedTabLabelVerticalOffset", kPinnedTabLabelVerticalOffset);
    setProperty("notexPinnedTabsPaintedAboveUnpinned", true);
    setProperty("notexFirstFixedPinnedCloseRect", QRect());
    setProperty("notexTabCloseHighlightRightGap", kTabCloseHighlightRightGap);
    setProperty("notexActiveTabCloseVerticalOffset", 0);
    setProperty("notexInactiveTabCloseVerticalOffset", kInactiveTabCloseVerticalOffset);
    setProperty("notexInactiveTabSeparatorColor", titleBarColorScheme_.tabSeparator);
    setProperty("notexInactiveTabSeparatorWidth", kInactiveTabSeparatorWidth);
    setProperty("notexInactiveTabSeparatorHeight", kInactiveTabSeparatorHeight);
    setProperty("notexInactiveTabSeparatorRadius", kInactiveTabSeparatorRadius);
    setProperty("notexInactiveTabSeparatorFadeDuration",
                animationDuration(*qApp, AnimationRole::TabSeparator));
    setProperty("notexSeparatorsFollowTabGeometry", true);
    setProperty("notexPointerHoveredTabIndex", -1);
    setProperty("notexFixedPinnedCloseHoveredIndex", -1);
    setProperty("notexNavigationHoverActive", false);
    setProperty("notexTabDragActive", false);
    setProperty("notexFixedPinnedDragOffset", 0);
    setProperty("notexTabDragDirection", 0);
    setProperty("notexDragAutoScrollDirection", 0);
    setProperty("notexDragAutoScrollActive", false);
    setProperty("notexDragAutoScrollEdgeWidth", kDragAutoScrollEdgeWidth);
    setProperty("notexDragAutoScrollVisualOffset", 0);
    setProperty("notexCloseButtonVisualsSuppressed", false);
    setProperty("notexMovingSeparatorBoundaryCount", 0);
    setProperty("notexLeftOwnedSeparatorBoundaryCount", 0);
    setProperty("notexUnifiedTabReorderAnimation", true);
    setProperty("notexUnifiedTabReorderAnimationActive", false);
    const int reorderDuration = animationDuration(*qApp, AnimationRole::TabReorder);
    setProperty("notexTabReorderAnimationDuration", reorderDuration);
    setProperty("notexTabReorderPixelsPerMillisecond",
                reorderDuration > 0
                    ? static_cast<qreal>(kUnpinnedTabMaximumWidth - kTabHorizontalTrim * 2) /
                          reorderDuration
                    : 0.0);
    setProperty("notexPinnedTabReorderPixelsPerMillisecond",
                reorderDuration > 0 ? static_cast<qreal>(kPinnedTabWidth) / reorderDuration : 0.0);
    setProperty("notexMovingTabElementCount", 0);
    setProperty("notexSeparatorFadeActive", false);
    setProperty("notexScrollButtonCacheEnabled", true);
    setProperty("notexScrollArrowColor", titleBarColorScheme_.scrollArrow);
    setProperty("notexScrollArrowHighlightColor", titleBarColorScheme_.scrollArrowHighlight);
    setProperty("notexNavigationHighlightExtent", kTitleBarNavigationHighlightExtent);
    setProperty("notexNavigationHighlightTopMargin", kTitleBarNavigationHighlightMargin);
    setProperty("notexNavigationHighlightRadius", kTitleBarNavigationHighlightRadius);
    setProperty("notexLeftNavigationHighlightRadius", kTitleBarNavigationHighlightRadius);
    setProperty("notexRightNavigationHighlightRadius", kTitleBarNavigationHighlightRadius);
    setProperty("notexNavigationHighlightWidth", kScrollHighlightWidth);
    setProperty("notexNavigationHighlightGap", kScrollHighlightGap);
    setProperty("notexSizeHintCacheEnabled", true);
    setProperty("notexSizeHintRebuildCount", 0);
    setDrawBase(false);
    setDocumentMode(true);
    setElideMode(Qt::ElideRight);
    setExpanding(false);
    setMovable(true);
    setTabsClosable(false);
    setUsesScrollButtons(true);
    installSmoothTabScroll(*this, QStringLiteral("documentTabs"),
                           [this](int distance) { scrollByPixels(distance); });
    setSelectionBehaviorOnRemove(QTabBar::SelectRightTab);

    leftEdgeFade_ = new TabEdgeFadeOverlay(TabEdgeFadeDirection::Left, this);
    rightEdgeFade_ = new TabEdgeFadeOverlay(TabEdgeFadeDirection::Right, this);
    setProperty("notexTabEdgeFadeWidth", kTabEdgeFadeWidth);
    setProperty("notexTabEdgeFadeInset", kTabEdgeFadeInset);
    setProperty("notexTabEdgeFadeNeighborGap", kTabEdgeFadeNeighborGap);
    setProperty("notexTabEdgeContentShift", kTabEdgeContentShift);
    setProperty("notexTabEdgeContentGuard", kTabEdgeContentGuard);
    setProperty("notexTabBoundaryLinesVisible", false);
    updateEdgeFadeGeometry();

    pixelScrollDevice_ = new QPointingDevice(
        QStringLiteral("NoteX smooth tab scrolling"), 0x4E6F746558,
        QInputDevice::DeviceType::TouchPad, QPointingDevice::PointerType::Finger,
        QInputDevice::Capability::Position | QInputDevice::Capability::PixelScroll, 1, 0, QString(),
        QPointingDeviceUniqueId(), this);
    smoothScrollAnimation_ = new QVariantAnimation(this);
    smoothScrollAnimation_->setStartValue(0.0);
    smoothScrollAnimation_->setEndValue(1.0);
    smoothScrollAnimation_->setDuration(1000);
    smoothScrollAnimation_->setLoopCount(-1);
    connect(smoothScrollAnimation_, &QVariantAnimation::valueChanged, this,
            [this] { performSmoothScrollFrame(); });
    separatorFadeAnimation_ = new QVariantAnimation(this);
    separatorFadeAnimation_->setObjectName(QStringLiteral("tabSeparatorFadeAnimation"));
    separatorFadeAnimation_->setStartValue(0.0);
    separatorFadeAnimation_->setEndValue(1.0);
    configureAnimation(*separatorFadeAnimation_, AnimationRole::TabSeparator);
    connect(separatorFadeAnimation_, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& value) { updateSeparatorFadeFrame(value.toReal()); });
    connect(separatorFadeAnimation_, &QVariantAnimation::finished, this, [this] {
        updateSeparatorFadeFrame(1.0);
        setProperty("notexSeparatorFadeActive", false);
    });
    tabReorderAnimation_ = new QVariantAnimation(this);
    tabReorderAnimation_->setStartValue(0.0);
    tabReorderAnimation_->setEndValue(1.0);
    tabReorderAnimation_->setDuration(1000);
    tabReorderAnimation_->setLoopCount(-1);
    connect(tabReorderAnimation_, &QVariantAnimation::valueChanged, this,
            [this] { updateTabReorderAnimationFrame(); });
    connect(this, &QTabBar::tabMoved, this, &DocumentTabBar::enforcePinnedBoundary);
    connect(this, &QTabBar::tabMoved, this, &DocumentTabBar::handleVisualTabMoved);
    connect(this, &QTabBar::currentChanged, this, [this] {
        updateCloseButtonActiveStates();
        scheduleTabButtonSynchronization();
        if (fixedPinnedOverlay_) {
            fixedPinnedOverlay_->update();
        }
    });
    connect(this, &QTabBar::currentChanged, this, [this] { updateSeparatorFadeTargets(); });

    if (parentWidget()) {
        fixedPinnedOverlay_ = new FixedPinnedTabOverlay(this, parentWidget());
    }
    setProperty("notexSeparatePinnedList", true);
    setProperty("notexFixedPinnedTabsWidth", 0);
    applyCornerRadiusSettings(*qApp);
    updateFixedPinnedLayerGeometry();
}

DocumentTabBar::~DocumentTabBar() { delete fixedPinnedOverlay_; }

bool DocumentTabBar::event(QEvent* event) {
    if (!tabDragActive_ &&
        (event->type() == QEvent::HoverEnter || event->type() == QEvent::HoverMove)) {
        const QPoint position = static_cast<QHoverEvent*>(event)->position().toPoint();
        setNavigationHoverActive(navigationArea().contains(position));
        updatePointerHoveredTab(position);
    } else if (!tabDragActive_ && event->type() == QEvent::HoverLeave) {
        setNavigationHoverActive(navigationArea().contains(mapFromGlobal(QCursor::pos())));
        updatePointerHoveredTab(QPoint(-1, -1));
    }
    return QTabBar::event(event);
}

bool DocumentTabBar::eventFilter(QObject* watched, QEvent* event) {
    auto* button = qobject_cast<QToolButton*>(watched);
    if (button && button->objectName().startsWith(QStringLiteral("Scroll"))) {
        QPointF pointerPosition(-1.0, -1.0);
        if (event->type() == QEvent::Enter) {
            pointerPosition = static_cast<QEnterEvent*>(event)->position();
        } else if (event->type() == QEvent::HoverMove) {
            pointerPosition = static_cast<QHoverEvent*>(event)->position();
        } else if (event->type() == QEvent::MouseMove ||
                   event->type() == QEvent::MouseButtonPress ||
                   event->type() == QEvent::MouseButtonRelease) {
            pointerPosition = static_cast<QMouseEvent*>(event)->position();
        }
        const bool pointerInHighlight = pointerHighlightContains(button, pointerPosition);
        if (event->type() == QEvent::EnabledChange || event->type() == QEvent::Show ||
            event->type() == QEvent::Hide) {
            updateEdgeFadeGeometry();
        }
        if (event->type() == QEvent::Enter || event->type() == QEvent::HoverMove ||
            event->type() == QEvent::MouseMove) {
            setNavigationHoverActive(pointerInHighlight);
            updatePointerHoveredTab(QPoint(-1, -1));
        } else if (event->type() == QEvent::Leave) {
            setNavigationHoverActive(false);
        } else if (event->type() == QEvent::MouseButtonPress) {
            const auto* mouseEvent = static_cast<QMouseEvent*>(event);
            if (mouseEvent->button() == Qt::LeftButton && !pointerInHighlight) {
                event->accept();
                return true;
            }
            if (mouseEvent->button() == Qt::LeftButton && button->isEnabled() &&
                animationsEnabled(*qApp) &&
                scrollSettings(QStringLiteral("documentTabs"), Qt::Horizontal).enabled &&
                animationTiming(*qApp).value(QStringLiteral("smoothTabScroll")).toBool()) {
                beginSmoothScroll(button);
                event->accept();
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            const auto* mouseEvent = static_cast<QMouseEvent*>(event);
            if (mouseEvent->button() == Qt::LeftButton && smoothScrollButton_ == button) {
                smoothScrollButtonHeld_ = false;
                button->setDown(false);
                if (QWidget::mouseGrabber() == button) {
                    button->releaseMouse();
                }
                releasePixelsRemaining_ =
                    !pointerInHighlight || smoothScrollHasMoved_ ? 0 : releaseAlignmentDistance();
                if (releasePixelsRemaining_ <= 0) {
                    finishSmoothScroll();
                }
                event->accept();
                return true;
            }
        } else if (event->type() == QEvent::UngrabMouse && smoothScrollButton_ == button &&
                   smoothScrollButtonHeld_) {
            finishSmoothScroll();
        }
    }
    return QTabBar::eventFilter(watched, event);
}

bool DocumentTabBar::isTabPinned(const int index) const {
    return index >= 0 && index < count() && tabData(index).toBool();
}

int DocumentTabBar::pinnedTabCount() const {
    int result = 0;
    for (int index = 0; index < count(); ++index) {
        if (isTabPinned(index)) {
            ++result;
        }
    }
    return result;
}

int DocumentTabBar::fixedPinnedTabsWidth() const {
    const int pinned = pinnedTabCount();
    return pinned == 0 ? 0
                       : pinned * kPinnedTabWidth + kTabEdgeContentGuard +
                             (pinned == count() ? kTabEdgeContentGuard : 0);
}

QRect DocumentTabBar::fixedPinnedCloseButtonRect(const int index) const {
    if (!isTabPinned(index)) {
        return {};
    }

    QStyleOptionTab option;
    initStyleOption(&option, index);
    option.rect = tabDisplayRect(index);
    option.rightButtonSize = QSize(kTabCloseButtonExtent, kTabCloseButtonExtent);
    QRect result = style()->subElementRect(QStyle::SE_TabBarTabRightButton, &option, this);
    result.translate(tabVisualOffset(index), 0);
    return result;
}

int DocumentTabBar::fixedPinnedCloseButtonAt(const QPoint& position) const {
    const int pinned = pinnedTabCount();
    for (int index = 0; index < pinned; ++index) {
        const QRect highlightRect = fixedPinnedCloseButtonRect(index).adjusted(
            kTabCloseHighlightInset, kTabCloseHighlightInset, -kTabCloseHighlightInset,
            -kTabCloseHighlightInset);
        const qreal radius = index == currentIndex() ? activeTabCloseHighlightRadius_
                                                     : inactiveTabCloseHighlightRadius_;
        if (roundedRectContains(QRectF(highlightRect), radius, QPointF(position))) {
            return index;
        }
    }
    return -1;
}

QRect DocumentTabBar::fixedPinnedTabsArea() const {
    int availableWidth = width();
    const QRect buttonsArea = navigationButtonsArea();
    if (buttonsArea.isValid()) {
        availableWidth = buttonsArea.left();
    }
    return {0, 0, std::min(fixedPinnedTabsWidth(), std::max(0, availableWidth)), height()};
}

QRect DocumentTabBar::tabDisplayRect(const int index) const {
    if (!isTabPinned(index)) {
        return tabRect(index);
    }

    const int left = index * kPinnedTabWidth + (index > 0 ? kTabEdgeContentGuard : 0);
    return {left, 0, tabSizeHint(index).width(), height()};
}

QPainterPath DocumentTabBar::activeTabShadowExclusion() const {
    const int index = currentIndex();
    if (index < 0 || !isVisible()) {
        return {};
    }
    QPainterPath outline;
    // Запас в один физический пиксель сохраняет сглаживание по контуру вкладки.
    const qreal fringe = 1.0 / devicePixelRatioF();
    const qreal dy = kTabHighlightVerticalInset - fringe;
    if (tabDragActive_) {
        outline.addRect(QRectF(rect()).adjusted(0, dy, 0, -dy));
        return outline;
    }
    const QRect tab = tabDisplayRect(index).translated(tabVisualOffset(index), 0);
    const qreal dx = kTabHighlightHorizontalInset - fringe;
    const QRectF bounds = QRectF(tabVisualRect(tab, index, count())).adjusted(dx, dy, -dx, -dy);
    const qreal radius = cornerRadius(*qApp, CornerRadiusRole::ActiveTabHighlight) + fringe;
    outline.addRoundedRect(bounds, radius, radius);
    if (QRectF(rect()).contains(bounds)) {
        return outline;
    }
    QPainterPath clip;
    clip.addRect(rect());
    return outline.intersected(clip);
}

QRect DocumentTabBar::leftEdgeGuardArea() const {
    return {0, 0, std::min(kLeftEdgeGuardWidth, width()), height()};
}

QRect DocumentTabBar::navigationButtonsArea() const {
    ensureScrollButtonsCached();
    QRect result;
    for (const QPointer<QToolButton>& guardedButton : scrollButtons_) {
        const QToolButton* button = guardedButton.data();
        if (button && button->isVisible()) {
            result = result.united(button->geometry());
        }
    }
    return result;
}

QRect DocumentTabBar::navigationArea() const { return navigationButtonsArea(); }

QFont DocumentTabBar::activeTabLabelFont() const { return activeTabLabelFont_; }

QColor DocumentTabBar::activeTabLabelColor() const { return activeTabLabelColor_; }

QFont DocumentTabBar::inactiveTabLabelFont() const { return inactiveTabLabelFont_; }

QColor DocumentTabBar::inactiveTabLabelColor() const { return inactiveTabLabelColor_; }

const TitleBarColorScheme& DocumentTabBar::titleBarColorScheme() const noexcept {
    return titleBarColorScheme_;
}

QFont DocumentTabBar::tabLabelFont() const { return activeTabLabelFont_; }

QPixmap DocumentTabBar::tabContentPixmap(const int index) const {
    if (index < 0 || index >= count()) {
        return {};
    }

    QStyleOptionTab option;
    initStyleOption(&option, index);
    if (isTabPinned(index)) {
        option.rect = tabDisplayRect(index);
    }
    const QRect originalRect = option.rect;
    const QSize logicalSize = originalRect.size();
    const qreal scale = devicePixelRatioF();
    QPixmap result(logicalSize * scale);
    result.setDevicePixelRatio(scale);
    result.fill(Qt::transparent);

    option.rect = QRect(QPoint(), logicalSize);
    QPainter painter(&result);
    style()->drawControl(QStyle::CE_TabBarTabLabel, &option, &painter, this);
    QWidget* closeButton = tabButton(index, QTabBar::RightSide);
    if (closeButton && closeButton->isVisible()) {
        const QPoint closePosition = closeButton->geometry().topLeft() - originalRect.topLeft();
        painter.drawPixmap(closePosition, closeButton->grab());
    }
    return result;
}

int DocumentTabBar::tabVisualOffset(const int index) const {
    if (fixedPinnedPress_ && tabDragActive_ && tabVisualId(index) == draggedTabVisualId_) {
        return fixedPinnedDragOffset_;
    }
    if (tabMotionStates_.isEmpty()) {
        return 0;
    }
    const quint32 id = tabVisualId(index);
    const auto iterator = tabMotionStates_.constFind(id);
    return iterator == tabMotionStates_.cend() ? 0 : qRound(iterator->offset);
}

qreal DocumentTabBar::separatorOpacity(const int leftIndex) const {
    const auto iterator = separatorFadeStates_.constFind(separatorKey(leftIndex));
    return iterator == separatorFadeStates_.cend() ? 0.0 : iterator->opacity;
}

void DocumentTabBar::finishSeparatorFade() {
    // MainWindow выбирает замену закрытой вкладке с заблокированными сигналами Qt.
    // tabRemoved() мог увидеть промежуточный currentIndex, поэтому обновляем цели ещё раз.
    updateSeparatorFadeTargets();
    separatorFadeAnimation_->stop();
    updateSeparatorFadeFrame(1.0);
    setProperty("notexSeparatorFadeActive", false);
}

bool DocumentTabBar::separatorFollowsLeftTab(const int leftIndex) const {
    const quint64 key = separatorKey(leftIndex);
    const auto iterator = separatorMotionStates_.constFind(key);
    return key != 0 && iterator != separatorMotionStates_.cend() && iterator->followsLeftTab;
}

bool DocumentTabBar::separatorIsMoving(const int leftIndex) const {
    const quint64 key = separatorKey(leftIndex);
    return key != 0 && separatorMotionStates_.contains(key);
}

void DocumentTabBar::setActiveTabLabelFont(const QFont& font) {
    if (activeTabLabelFont_ == font) {
        return;
    }
    activeTabLabelFont_ = font;
    setProperty("notexTabLabelVisualFont", activeTabLabelFont_);
    setProperty("notexActiveTabLabelVisualFont", activeTabLabelFont_);
    update();
    updateFixedPinnedLayerGeometry();
}

void DocumentTabBar::setActiveTabLabelColor(const QColor& color) {
    if (activeTabLabelColor_ == color) {
        return;
    }
    activeTabLabelColor_ = color;
    titleBarColorScheme_.activeTabText = color;
    setProperty("notexActiveTabLabelColor", activeTabLabelColor_);
    update();
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::setInactiveTabLabelFont(const QFont& font) {
    if (inactiveTabLabelFont_ == font) {
        return;
    }
    inactiveTabLabelFont_ = font;
    setProperty("notexInactiveTabLabelVisualFont", inactiveTabLabelFont_);
    update();
    updateFixedPinnedLayerGeometry();
}

void DocumentTabBar::setInactiveTabLabelColor(const QColor& color) {
    if (inactiveTabLabelColor_ == color) {
        return;
    }
    inactiveTabLabelColor_ = color;
    titleBarColorScheme_.inactiveTabText = color;
    setProperty("notexInactiveTabLabelColor", inactiveTabLabelColor_);
    update();
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::setTitleBarColorScheme(const TitleBarColorScheme& colors) {
    titleBarColorScheme_ = colors;
    activeTabLabelColor_ = colors.activeTabText;
    inactiveTabLabelColor_ = colors.inactiveTabText;

    QPalette tabPalette = palette();
    tabPalette.setColor(QPalette::Window, colors.inactiveTabBackground);
    tabPalette.setColor(QPalette::Base, colors.activeTabBackground);
    tabPalette.setColor(QPalette::Midlight, colors.inactiveTabHighlight);
    tabPalette.setColor(QPalette::WindowText, colors.activeTabText);
    tabPalette.setColor(QPalette::Active, QPalette::ButtonText, colors.scrollArrow);
    tabPalette.setColor(QPalette::Inactive, QPalette::ButtonText, colors.scrollArrow);
    setPalette(tabPalette);

    setProperty("notexInactiveTabBackgroundColor", colors.inactiveTabBackground);
    setProperty("notexActiveTabBackgroundColor", colors.activeTabBackground);
    setProperty("notexInactiveTabHighlightColor", colors.inactiveTabHighlight);
    setProperty("notexTabSeparatorColor", colors.tabSeparator);
    setProperty("notexInactiveTabSeparatorColor", colors.tabSeparator);
    setProperty("notexScrollArrowColor", colors.scrollArrow);
    setProperty("notexScrollArrowHighlightColor", colors.scrollArrowHighlight);
    setProperty("notexActiveTabLabelColor", activeTabLabelColor_);
    setProperty("notexInactiveTabLabelColor", inactiveTabLabelColor_);

    for (int index = 0; index < count(); ++index) {
        if (auto* closeButton = static_cast<TabCloseButton*>(tabButton(index, RightSide))) {
            closeButton->setVisualColors(colors);
        }
    }
    ensureScrollButtonsCached();
    for (const QPointer<QToolButton>& guardedButton : scrollButtons_) {
        if (QToolButton* button = guardedButton.data()) {
            button->setProperty("notexBackgroundColor", colors.panelBackground);
            button->setProperty("notexHoverColor", colors.scrollArrowHighlight);
            button->update();
        }
    }
    leftEdgeFade_->setProperty("notexFadeColor", colors.panelBackground);
    rightEdgeFade_->setProperty("notexFadeColor", colors.panelBackground);
    leftEdgeFade_->update();
    rightEdgeFade_->update();
    update();
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::applyCornerRadiusSettings(const QApplication& application) {
    activeTabHighlightRadius_ = cornerRadius(application, CornerRadiusRole::ActiveTabHighlight);
    inactiveTabHighlightRadius_ = cornerRadius(application, CornerRadiusRole::InactiveTabHighlight);
    activeTabCloseHighlightRadius_ =
        cornerRadius(application, CornerRadiusRole::ActiveTabCloseHighlight);
    inactiveTabCloseHighlightRadius_ =
        cornerRadius(application, CornerRadiusRole::InactiveTabCloseHighlight);
    const qreal leftNavigationRadius =
        cornerRadius(application, CornerRadiusRole::TabScrollLeftHighlight);
    const qreal rightNavigationRadius =
        cornerRadius(application, CornerRadiusRole::TabScrollRightHighlight);
    setProperty("notexTabHighlightRadius", activeTabHighlightRadius_);
    setProperty("notexActiveTabHighlightRadius", activeTabHighlightRadius_);
    setProperty("notexInactiveTabHighlightRadius", inactiveTabHighlightRadius_);
    setProperty("notexTabCloseHighlightRadius", activeTabCloseHighlightRadius_);
    setProperty("notexActiveTabCloseHighlightRadius", activeTabCloseHighlightRadius_);
    setProperty("notexInactiveTabCloseHighlightRadius", inactiveTabCloseHighlightRadius_);
    setProperty("notexNavigationHighlightRadius", leftNavigationRadius);
    setProperty("notexLeftNavigationHighlightRadius", leftNavigationRadius);
    setProperty("notexRightNavigationHighlightRadius", rightNavigationRadius);

    for (int index = 0; index < count(); ++index) {
        if (auto* button = static_cast<TabCloseButton*>(tabButton(index, QTabBar::RightSide))) {
            button->setHighlightCornerRadii(activeTabCloseHighlightRadius_,
                                            inactiveTabCloseHighlightRadius_);
        }
    }
    ensureScrollButtonsCached();
    for (const QPointer<QToolButton>& guardedButton : scrollButtons_) {
        if (QToolButton* button = guardedButton.data()) {
            const qreal navigationRadius = button->objectName().contains(QStringLiteral("Left"))
                                               ? leftNavigationRadius
                                               : rightNavigationRadius;
            button->setProperty("notexHoverRadius", navigationRadius);
            button->setProperty("notexPointerHighlightRadius", navigationRadius);
            button->update();
        }
    }
    update();
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::setEdgeFadesSuppressed(const bool suppressed) {
    if (edgeFadesSuppressed_ == suppressed) {
        return;
    }
    edgeFadesSuppressed_ = suppressed;
    setProperty("notexTabEdgeFadesSuppressed", suppressed);
    updateEdgeFadeGeometry();
    if (!suppressed) {
        keepScrollButtonsAboveTabs();
    }
}

void DocumentTabBar::setTabLabelFont(const QFont& font) {
    if (activeTabLabelFont_ == font && inactiveTabLabelFont_ == font) {
        return;
    }
    activeTabLabelFont_ = font;
    inactiveTabLabelFont_ = font;
    setProperty("notexTabLabelVisualFont", activeTabLabelFont_);
    setProperty("notexActiveTabLabelVisualFont", activeTabLabelFont_);
    setProperty("notexInactiveTabLabelVisualFont", inactiveTabLabelFont_);
    update();
    updateFixedPinnedLayerGeometry();
}

void DocumentTabBar::refreshTabButtonVisibility() {
    if (currentIndex() >= 0) {
        (void)tabRect(currentIndex());
    }
    keepScrollButtonsAboveTabs();
    synchronizeTabButtons(0);
    updateFixedPinnedLayerGeometry();
}

void DocumentTabBar::setTabText(const int index, const QString& text) {
    if (tabText(index) == text) {
        return;
    }
    invalidateSizeHintCache();
    QTabBar::setTabText(index, text);
    if (isTabPinned(index) && fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::setTabIcon(const int index, const QIcon& icon) {
    if (tabIcon(index).cacheKey() == icon.cacheKey()) {
        return;
    }
    invalidateSizeHintCache();
    QTabBar::setTabIcon(index, icon);
    if (isTabPinned(index) && fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::setTabPinned(const int index, const bool pinned) {
    if (index < 0 || index >= count() || isTabPinned(index) == pinned) {
        return;
    }

    stopSmoothScroll();
    invalidateSizeHintCache();
    setTabData(index, pinned);
    const int targetIndex = pinned ? pinnedTabCount() - 1 : pinnedTabCount();
    // При вставке из другого окна вкладка уже может стоять внутри закреплённой группы.
    if (index != targetIndex && (!pinned || index > targetIndex)) {
        moveTab(index, targetIndex);
    }
    updateGeometry();
    update();
    updateFixedPinnedLayerGeometry();
    scheduleTabButtonSynchronization();
}

QSize DocumentTabBar::sizeHint() const {
    if (sizeHintCacheValid_) {
        return cachedSizeHint_;
    }

    QSize result(0, kTitleBarHeight);
    for (int index = 0; index < count(); ++index) {
        const QSize tabSize = tabSizeHint(index);
        result.rwidth() += tabSize.width();
        result.setHeight(std::max(result.height(), tabSize.height()));
    }
    cachedSizeHint_ = result;
    sizeHintCacheValid_ = true;
    ++sizeHintRebuildCount_;
    const_cast<DocumentTabBar*>(this)->setProperty("notexSizeHintRebuildCount",
                                                   sizeHintRebuildCount_);
    return cachedSizeHint_;
}

QSize DocumentTabBar::tabSizeHint(const int index) const {
    QSize size(kPinnedTabWidth, kTitleBarHeight);
    if (!isTabPinned(index)) {
        size.setWidth(qBound(kUnpinnedTabMinimumWidth, QTabBar::tabSizeHint(index).width(),
                             kUnpinnedTabMaximumWidth) -
                      kTabHorizontalTrim * 2);
    }
    if (index == 0) {
        size.rwidth() += kTabEdgeContentGuard;
    }
    if (index == count() - 1) {
        size.rwidth() += kTabEdgeContentGuard;
    }
    return size;
}

void DocumentTabBar::changeEvent(QEvent* event) {
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange ||
        event->type() == QEvent::ApplicationFontChange) {
        invalidateSizeHintCache();
    }
    QTabBar::changeEvent(event);
}

void DocumentTabBar::contextMenuEvent(QContextMenuEvent* event) {
    const int index = tabIndexAtHighlight(event->pos());
    if (index < 0) {
        return;
    }

    // Меню принадлежит окну, чтобы не наследовать отдельный стиль QTabBar.
    QMenu menu(window());
    menu.setObjectName(QStringLiteral("tabContextMenu"));
    menu.setProperty("notexSymmetricTextMargins", true);
    setContextMenuCornerRadiusRoles(menu, CornerRadiusRole::TabContextMenu,
                                    CornerRadiusRole::TabContextMenuItem);
    QAction* pinAction =
        menu.addAction(isTabPinned(index) ? tr("Открепить вкладку") : tr("Закрепить вкладку"));
    QAction* closeAction = menu.addAction(tr("Закрыть"));
    closeAction->setEnabled(count() > 1 || documentSettings(*qApp).allowClosingLastTab);
    menu.addSeparator();
    QAction* closeOthersAction = menu.addAction(tr("Закрыть другие вкладки"));
    QAction* closeRightAction = menu.addAction(tr("Закрыть вкладки справа"));
    closeOthersAction->setEnabled(count() > 1);
    closeRightAction->setEnabled(index < count() - 1);
    emit contextMenuAboutToShow(&menu);

    QAction* selected = menu.exec(event->globalPos());
    if (selected == pinAction) {
        emit togglePinRequested(index);
    } else if (selected == closeAction) {
        requestTabClose(index);
    } else if (selected == closeOthersAction) {
        emit closeOthersRequested(index);
    } else if (selected == closeRightAction) {
        emit closeRightRequested(index);
    }
}

void DocumentTabBar::hideEvent(QHideEvent* event) {
    stopSmoothScroll();
    finishTabReorderAnimation();
    setNavigationHoverActive(false);
    setTabDragActive(false);
    fixedPinnedDragOffset_ = 0;
    setProperty("notexFixedPinnedDragOffset", 0);
    fixedPinnedClosePressedIndex_ = -1;
    fixedPinnedClosePressedRect_ = {};
    ++closeButtonSuppressionGeneration_;
    setCloseButtonVisualsSuppressed(false);
    updatePointerHoveredTab(QPoint(-1, -1));
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->hide();
    }
    QTabBar::hideEvent(event);
}

void DocumentTabBar::leaveEvent(QEvent* event) {
    if (!tabDragActive_) {
        updatePointerHoveredTab(QPoint(-1, -1));
    }
    QTabBar::leaveEvent(event);
}

void DocumentTabBar::resumeTabDrag() {
    if (!isVisible() || currentIndex() < 0 ||
        !QApplication::mouseButtons().testFlag(Qt::LeftButton)) {
        return;
    }
    // После системного перемещения исходное окно уже закрыто. Продолжаем
    // тот же жест на вставленной вкладке, минуя кнопку закрытия.
    QPoint anchor = mapFromGlobal(QCursor::pos());
    if (tabIndexAtHighlight(anchor) != currentIndex() || fixedPinnedCloseButtonAt(anchor) >= 0) {
        anchor = tabDisplayRect(currentIndex()).center();
    }
    if (tabIndexAtHighlight(anchor) != currentIndex() || fixedPinnedCloseButtonAt(anchor) >= 0) {
        return;
    }
    QMouseEvent press(QEvent::MouseButtonPress, anchor, mapToGlobal(anchor), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    mousePressEvent(&press);
    grabMouse();
}

void DocumentTabBar::mouseMoveEvent(QMouseEvent* event) {
    const QPoint position = event->position().toPoint();
    if (fixedPinnedClosePressedIndex_ >= 0) {
        updatePointerHoveredTab(position);
        event->accept();
        return;
    }
    const int margin = QApplication::startDragDistance();
    if (draggedTabVisualId_ != 0 && event->buttons().testFlag(Qt::LeftButton) &&
        (position.y() < -margin || position.y() >= height() + margin)) {
        const quint32 id = draggedTabVisualId_;
        const QPoint grabOffset(tabDragGrabOffset_, tabDragStartPosition_.y());
        // Завершаем перестановку Qt до удаления вкладки. После горизонтального
        // движения её исходный индекс уже может принадлежать соседней вкладке.
        QMouseEvent release(QEvent::MouseButtonRelease, event->position(), event->globalPosition(),
                            Qt::LeftButton, event->buttons() & ~Qt::LeftButton, event->modifiers(),
                            event->pointingDevice());
        mouseReleaseEvent(&release);
        finishTabReorderAnimation();
        event->accept();
        for (int index = 0; index < count(); ++index) {
            if (tabVisualId(index) == id) {
                emit detachRequested(index, event->globalPosition().toPoint(), grabOffset);
                break;
            }
        }
        return;
    }
    if (fixedPinnedPress_) {
        if (!tabDragActive_ && event->buttons().testFlag(Qt::LeftButton) &&
            (position - tabDragStartPosition_).manhattanLength() >
                QApplication::startDragDistance()) {
            setTabDragActive(true);
        }
        if (tabDragActive_ && position.x() != tabDragLastPosition_.x()) {
            setTabDragDirection(position.x() < tabDragLastPosition_.x() ? -1 : 1);
            reorderFixedPinnedTab(position);
        }
        tabDragLastPosition_ = position;
        event->accept();
        return;
    }
    if (!tabDragActive_ && pressedTabIndex_ >= 0 && event->buttons().testFlag(Qt::LeftButton) &&
        (position - tabDragStartPosition_).manhattanLength() > QApplication::startDragDistance()) {
        setTabDragActive(true);
    }
    if (tabDragActive_ && position.x() != tabDragLastPosition_.x()) {
        const int horizontalDelta = position.x() - tabDragLastPosition_.x();
        setTabDragDirection(horizontalDelta < 0 ? -1 : 1);
    }
    if (!tabDragActive_) {
        updatePointerHoveredTab(position);
    }
    tabDragLastPosition_ = position;
    if (tabDragActive_ && dragAutoScrollVisualOffset_ != 0) {
        forwardAdjustedTabDragMove(position, event->modifiers(), event->pointingDevice());
        advanceDraggedTabForAutoScroll();
    } else {
        QTabBar::mouseMoveEvent(event);
    }
    if (tabDragActive_) {
        hideMovableTabProxy();
        updateDragAutoScroll(position);
    }
}

void DocumentTabBar::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::MiddleButton) {
        const int index = tabIndexAtHighlight(event->position().toPoint());
        if (index >= 0) {
            requestTabClose(index);
            event->accept();
            return;
        }
    }
    if (event->button() == Qt::LeftButton) {
        if (mouseGrabber() == this) {
            releaseMouse();
        }
        if (fixedPinnedClosePressedIndex_ >= 0) {
            const int pressedIndex = fixedPinnedClosePressedIndex_;
            const QRect pressedRect = fixedPinnedClosePressedRect_;
            fixedPinnedClosePressedIndex_ = -1;
            fixedPinnedClosePressedRect_ = {};
            updatePointerHoveredTab(event->position().toPoint());
            const QRect pressedHighlight =
                pressedRect.adjusted(kTabCloseHighlightInset, kTabCloseHighlightInset,
                                     -kTabCloseHighlightInset, -kTabCloseHighlightInset);
            const qreal pressedRadius = pressedIndex == currentIndex()
                                            ? activeTabCloseHighlightRadius_
                                            : inactiveTabCloseHighlightRadius_;
            if (roundedRectContains(QRectF(pressedHighlight), pressedRadius, event->position())) {
                requestTabClose(pressedIndex);
            }
            event->accept();
            return;
        }
        if (fixedPinnedPress_) {
            fixedPinnedPress_ = false;
            fixedPinnedDragOffset_ = 0;
            setProperty("notexFixedPinnedDragOffset", 0);
            pressedTabIndex_ = -1;
            setTabDragActive(false);
            draggedTabVisualId_ = 0;
            updatePointerHoveredTab(event->position().toPoint());
            synchronizeTabButtons(0);
            event->accept();
            return;
        }
        if (tabDragActive_ && dragAutoScrollVisualOffset_ != 0) {
            tabDragLastPosition_ = event->position().toPoint();
            forwardAdjustedTabDragMove(tabDragLastPosition_, event->modifiers(),
                                       event->pointingDevice());
            advanceDraggedTabForAutoScroll();
        }
        pressedTabIndex_ = -1;
        setTabDragActive(false);
    }
    QTabBar::mouseReleaseEvent(event);
    if (event->button() == Qt::LeftButton) {
        draggedTabVisualId_ = 0;
        updatePointerHoveredTab(event->position().toPoint());
    }
    keepScrollButtonsAboveTabs();
    synchronizeTabButtons(0);
}

void DocumentTabBar::mousePressEvent(QMouseEvent* event) {
    const QPoint pressPosition = event->position().toPoint();
    const int fixedCloseIndex =
        event->button() == Qt::LeftButton ? fixedPinnedCloseButtonAt(pressPosition) : -1;
    const QRect fixedCloseRect =
        fixedCloseIndex >= 0 ? fixedPinnedCloseButtonRect(fixedCloseIndex) : QRect();
    const int fixedPinnedIndex =
        event->button() == Qt::LeftButton ? fixedPinnedTabAt(pressPosition) : -1;
    stopSmoothScroll();
    finishTabReorderAnimation();
    emit interactionStarted();
    if (event->button() == Qt::LeftButton) {
        if (fixedCloseIndex >= 0) {
            fixedPinnedClosePressedIndex_ = fixedCloseIndex;
            fixedPinnedClosePressedRect_ = fixedCloseRect;
            setNavigationHoverActive(false);
            event->accept();
            return;
        }
        pressedTabIndex_ =
            fixedPinnedIndex >= 0 ? fixedPinnedIndex : tabIndexAtHighlight(pressPosition);
        if (pressedTabIndex_ >= 0 && isTabPinned(pressedTabIndex_)) {
            fixedPinnedPress_ = true;
            fixedPinnedDragOffset_ = 0;
            setProperty("notexFixedPinnedDragOffset", 0);
            draggedTabVisualId_ = tabVisualId(pressedTabIndex_);
            tabDragStartPosition_ = pressPosition;
            tabDragLastPosition_ = pressPosition;
            tabDragGrabOffset_ = pressPosition.x() - tabDisplayRect(pressedTabIndex_).left();
            dragAutoScrollVisualOffset_ = 0;
            setProperty("notexDragAutoScrollVisualOffset", 0);
            setNavigationHoverActive(false);
            setTabDragDirection(0);
            setTabDragActive(false);
            setCurrentIndex(pressedTabIndex_);
            event->accept();
            return;
        }
        if (tabAt(pressPosition) >= 0 && pressedTabIndex_ < 0) {
            event->ignore();
            return;
        }
        draggedTabVisualId_ = tabVisualId(pressedTabIndex_);
        tabDragStartPosition_ = event->position().toPoint();
        tabDragLastPosition_ = tabDragStartPosition_;
        tabDragGrabOffset_ = pressedTabIndex_ >= 0
                                 ? tabDragStartPosition_.x() - tabRect(pressedTabIndex_).left()
                                 : 0;
        dragAutoScrollVisualOffset_ = 0;
        setProperty("notexDragAutoScrollVisualOffset", 0);
        setNavigationHoverActive(false);
        setTabDragDirection(0);
        setTabDragActive(false);
    }
    QTabBar::mousePressEvent(event);
    keepScrollButtonsAboveTabs();
}

void DocumentTabBar::reorderFixedPinnedTab(const QPoint& position) {
    if (!tabDragActive_ || pressedTabIndex_ < 0 || !isTabPinned(pressedTabIndex_)) {
        return;
    }

    const int pinnedCount = pinnedTabCount();
    const int tabWidth = tabDisplayRect(pressedTabIndex_).width();
    const int maximumLeft = std::max(0, fixedPinnedTabsWidth() - tabWidth);
    const int heldLeft = qBound(0, position.x() - tabDragGrabOffset_, maximumLeft);
    const int heldRight = heldLeft + tabWidth - 1;

    for (int step = 0; step < pinnedCount; ++step) {
        const int leftNeighbour = pressedTabIndex_ - 1;
        if (leftNeighbour >= 0 && heldLeft < tabDisplayRect(leftNeighbour).center().x()) {
            moveTab(leftNeighbour, pressedTabIndex_);
            --pressedTabIndex_;
            continue;
        }

        const int rightNeighbour = pressedTabIndex_ + 1;
        if (rightNeighbour < pinnedCount &&
            heldRight > tabDisplayRect(rightNeighbour).center().x()) {
            moveTab(rightNeighbour, pressedTabIndex_);
            ++pressedTabIndex_;
            continue;
        }
        break;
    }

    fixedPinnedDragOffset_ = heldLeft - tabDisplayRect(pressedTabIndex_).left();
    setProperty("notexFixedPinnedDragOffset", fixedPinnedDragOffset_);
    update();
    updateFixedPinnedLayerGeometry();
}

void DocumentTabBar::paintEvent(QPaintEvent* event) {
    QTabBar::paintEvent(event);
    if (!isTabPinned(0))
        return;
    // QTabBar пересчитывает дочерние кнопки по прокрученной геометрии. Убираем настоящие
    // кнопки закреплённых вкладок за край и рисуем их в неподвижных координатах сами.
    synchronizeFixedPinnedTabButtons();
    QPainter painter(this);
    paintFixedPinnedCloseButtons(painter);
}

void DocumentTabBar::paintFixedPinnedCloseButton(QPainter& painter, const int index,
                                                 const QRect& navigationRect) const {
    const QRect buttonRect = fixedPinnedCloseButtonRect(index);
    const QRect glyphRect(buttonRect.center() - QPoint(kTabCloseGlyphVisibilityHalfExtent,
                                                       kTabCloseGlyphVisibilityHalfExtent),
                          QSize(kTabCloseGlyphVisibilityHalfExtent * 2 + 1,
                                kTabCloseGlyphVisibilityHalfExtent * 2 + 1));
    if (!rect().contains(glyphRect) || navigationRect.intersects(glyphRect)) {
        return;
    }

    const bool active = index == currentIndex();
    if (!tabDragActive_ && index == fixedPinnedCloseHoveredIndex_) {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(active ? titleBarColorScheme_.activeTabCloseHighlight
                                : titleBarColorScheme_.inactiveTabCloseHighlight);
        const qreal radius =
            active ? activeTabCloseHighlightRadius_ : inactiveTabCloseHighlightRadius_;
        painter.drawRoundedRect(
            buttonRect.adjusted(kTabCloseHighlightInset, kTabCloseHighlightInset,
                                -kTabCloseHighlightInset, -kTabCloseHighlightInset),
            radius, radius);
        painter.restore();
    }
    drawTabCloseGlyph(painter, buttonRect,
                      active ? titleBarColorScheme_.activeTabCloseGlyph
                             : titleBarColorScheme_.inactiveTabCloseGlyph);
}

void DocumentTabBar::paintFixedPinnedCloseButtons(QPainter& painter) const {
    const QRect navigationRect = navigationArea();
    const int pinned = pinnedTabCount();
    for (int index = 0; index < pinned; ++index) {
        paintFixedPinnedCloseButton(painter, index, navigationRect);
    }
}

void DocumentTabBar::paintFixedPinnedTabs(QPainter& painter) {
    painter.fillRect(fixedPinnedOverlay_->rect(), palette().color(QPalette::Window));
    const QRect navigationRect = navigationArea();
    const auto paintPinnedTabs = [this, &painter, &navigationRect](const bool selected) {
        const int pinned = pinnedTabCount();
        for (int index = 0; index < pinned; ++index) {
            if ((index == currentIndex()) != selected) {
                continue;
            }
            QStyleOptionTab option;
            initStyleOption(&option, index);
            option.rect = tabDisplayRect(index);
            style()->drawControl(QStyle::CE_TabBarTab, &option, &painter, this);
            // Крестик принадлежит слою своей вкладки: активная закреплённая вкладка должна
            // перекрывать неактивную целиком во время перетаскивания.
            paintFixedPinnedCloseButton(painter, index, navigationRect);
        }
    };
    paintPinnedTabs(false);
    paintPinnedTabs(true);
}

void DocumentTabBar::raiseFixedPinnedLayer() {
    updateFixedPinnedLayerGeometry();
    if (fixedPinnedOverlay_ && fixedPinnedOverlay_->isVisible()) {
        fixedPinnedOverlay_->raise();
    }
}

void DocumentTabBar::updateFixedPinnedLayerGeometry() {
    const QRect pinnedArea = fixedPinnedTabsArea();
    setProperty("notexFixedPinnedTabsWidth", pinnedArea.width());
    if (!fixedPinnedOverlay_) {
        return;
    }
    if (pinnedArea.isEmpty()) {
        setProperty("notexFirstFixedPinnedCloseRect", QRect());
        fixedPinnedOverlay_->hide();
        return;
    }

    const QPoint origin = mapTo(parentWidget(), pinnedArea.topLeft());
    const QRect bounds(origin, pinnedArea.size());
    if (fixedPinnedOverlay_->geometry() != bounds)
        fixedPinnedOverlay_->setGeometry(bounds);
    fixedPinnedOverlay_->setProperty("notexPinnedTabCount", pinnedTabCount());
    fixedPinnedOverlay_->show();
    fixedPinnedOverlay_->raise();
    fixedPinnedOverlay_->update();
}

void DocumentTabBar::moveEvent(QMoveEvent* event) {
    QTabBar::moveEvent(event);
    updateFixedPinnedLayerGeometry();
}

void DocumentTabBar::resizeEvent(QResizeEvent* event) {
    stopSmoothScroll();
    finishTabReorderAnimation();
    QTabBar::resizeEvent(event);
    if (scrollButtons_.size() < 2) {
        scrollButtonCacheComplete_ = false;
    }
    updateEdgeFadeGeometry();
    updateFixedPinnedLayerGeometry();
    scheduleTabButtonSynchronization();
}

void DocumentTabBar::showEvent(QShowEvent* event) {
    QTabBar::showEvent(event);
    updateFixedPinnedLayerGeometry();
}

void DocumentTabBar::tabInserted(const int index) {
    stopSmoothScroll();
    invalidateSizeHintCache();
    QTabBar::tabInserted(index);
    if (scrollButtons_.size() < 2) {
        scrollButtonCacheComplete_ = false;
    }

    auto* closeButton = new TabCloseButton(this, [this] {
        updateSeparatorFadeTargets();
        if (fixedPinnedOverlay_) {
            fixedPinnedOverlay_->update();
        }
    });
    closeButton->setVisualColors(titleBarColorScheme_);
    closeButton->setHighlightCornerRadii(activeTabCloseHighlightRadius_,
                                         inactiveTabCloseHighlightRadius_);
    closeButton->setObjectName(QStringLiteral("tabCloseButton"));
    closeButton->setProperty("notexTabVisualId", nextTabVisualId_++);
    closeButton->setToolTip(tr("Закрыть вкладку"));
    closeButton->setAccessibleName(tr("Закрыть вкладку"));
    connect(closeButton, &QAbstractButton::clicked, this, [this, closeButton] {
        for (int tabIndex = 0; tabIndex < count(); ++tabIndex) {
            if (tabButton(tabIndex, QTabBar::RightSide) == closeButton) {
                requestTabClose(tabIndex);
                return;
            }
        }
    });
    connect(closeButton, &QAbstractButton::pressed, this, &DocumentTabBar::stopSmoothScroll);
    setTabButton(index, QTabBar::RightSide, closeButton);
    updateCloseButtonActiveStates();
    if (count() <= 2) {
        refreshClosePolicy();
    }
    invalidateSizeHintCache();
    updateOverflowMinimumWidth();
    updateFixedPinnedLayerGeometry();
    // Синхронный снимок анимации вызывает refreshTabButtonVisibility(), а без анимации
    // достаточно одного объединённого прохода в следующем цикле событий.
    scheduleTabButtonSynchronization();
    updateSeparatorFadeTargets();
}

void DocumentTabBar::tabLayoutChange() {
    QTabBar::tabLayoutChange();
    updateFixedPinnedLayerGeometry();
    scheduleTabButtonSynchronization();
}

void DocumentTabBar::tabRemoved(const int index) {
    stopSmoothScroll();
    invalidateSizeHintCache();
    QTabBar::tabRemoved(index);
    if (count() == 1) {
        refreshClosePolicy();
    }
    hoverBlockedAtGlobalPosition_ = QCursor::pos();
    pointerHoverDelay_.setTarget(0);
    for (int tabIndex = 0; tabIndex < count(); ++tabIndex) {
        if (auto* closeButton = static_cast<TabCloseButton*>(tabButton(tabIndex, RightSide))) {
            closeButton->clearHover();
        }
    }
    updateOverflowMinimumWidth();
    updateFixedPinnedLayerGeometry();
    scheduleTabButtonSynchronization();
    updateSeparatorFadeTargets();
}

void DocumentTabBar::enforcePinnedBoundary(const int from, const int to) {
    Q_UNUSED(from)
    if (correctingMove_ || to < 0 || to >= count()) {
        return;
    }

    const bool pinned = isTabPinned(to);
    const int boundary = pinned ? pinnedTabCount() - 1 : pinnedTabCount();
    const bool violatesBoundary = pinned ? to > boundary : to < boundary;
    if (!violatesBoundary) {
        return;
    }

    correctingMove_ = true;
    moveTab(to, boundary);
    correctingMove_ = false;
}

void DocumentTabBar::ensureScrollButtonsCached() const {
    const bool cachedButtonsAreAlive =
        std::all_of(scrollButtons_.cbegin(), scrollButtons_.cend(),
                    [](const QPointer<QToolButton>& button) { return !button.isNull(); });
    if (scrollButtonCacheComplete_ && cachedButtonsAreAlive) {
        return;
    }

    scrollButtons_.clear();
    const QList<QToolButton*> buttons =
        findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolButton* button : buttons) {
        if (button->objectName().startsWith(QStringLiteral("Scroll"))) {
            scrollButtons_.append(button);
        }
    }
    scrollButtonCacheComplete_ = true;
}

void DocumentTabBar::invalidateSizeHintCache() noexcept { sizeHintCacheValid_ = false; }

int DocumentTabBar::releaseAlignmentDistance() const {
    if (!smoothScrollButton_ || count() == 0) {
        return 0;
    }

    const QRect navigationRect = navigationArea();
    const int visibleLeft = fixedPinnedTabsArea().right() + 1;
    const int visibleRight = navigationRect.isValid() ? navigationRect.left() - 1 : width() - 1;
    if (smoothScrollPixelDirection_ < 0) {
        for (int index = 0; index < count(); ++index) {
            const QRect tabRectangle = tabRect(index);
            if (tabRectangle.right() > visibleRight) {
                return std::min(tabRectangle.width(), tabRectangle.right() - visibleRight);
            }
        }
    } else {
        for (int index = count() - 1; index >= 0; --index) {
            const QRect tabRectangle = tabRect(index);
            if (tabRectangle.left() < visibleLeft) {
                return std::min(tabRectangle.width(), visibleLeft - tabRectangle.left());
            }
        }
    }
    return 0;
}

void DocumentTabBar::advanceDraggedTabForAutoScroll() {
    if (!tabDragActive_ || dragAutoScrollVisualOffset_ == 0 || currentIndex() < 0) {
        return;
    }

    const int heldLeft = tabDragLastPosition_.x() - tabDragGrabOffset_;
    for (int step = 0; step < count(); ++step) {
        const int draggedIndex = currentIndex();
        const QRect draggedRect = tabRect(draggedIndex);
        const int heldRight = heldLeft + draggedRect.width() - 1;
        const int leftNeighbourIndex = draggedIndex - 1;
        if (leftNeighbourIndex >= 0 &&
            isTabPinned(leftNeighbourIndex) == isTabPinned(draggedIndex) &&
            heldLeft < tabRect(leftNeighbourIndex).center().x()) {
            moveTab(leftNeighbourIndex, draggedIndex);
            continue;
        }

        const int rightNeighbourIndex = draggedIndex + 1;
        if (rightNeighbourIndex < count() &&
            isTabPinned(rightNeighbourIndex) == isTabPinned(draggedIndex) &&
            heldRight > tabRect(rightNeighbourIndex).center().x()) {
            moveTab(rightNeighbourIndex, draggedIndex);
            continue;
        }
        return;
    }
}

void DocumentTabBar::beginSmoothScroll(QToolButton* button) {
    stopSmoothScroll();
    emit interactionStarted();

    smoothScrollButton_ = button;
    smoothScrollPixelDirection_ = button->arrowType() == Qt::RightArrow ? -1 : 1;
    releasePixelsRemaining_ = 0;
    smoothScrollPixelRemainder_ = 0.0;
    smoothScrollActive_ = true;
    smoothScrollButtonHeld_ = true;
    smoothScrollHasMoved_ = false;
    smoothScrollLastFrameNanoseconds_ = 0;
    button->grabMouse();
    button->setDown(true);
    smoothScrollClock_.start();
    smoothScrollAnimation_->start();
    emit smoothScrollStarted();
}

void DocumentTabBar::beginDragAutoScroll(const int direction) {
    const int normalizedDirection = direction < 0 ? -1 : direction > 0 ? 1 : 0;
    if (normalizedDirection == 0 ||
        (dragAutoScrollDirection_ == normalizedDirection && smoothScrollActive_)) {
        return;
    }

    finishSmoothScroll();
    const int pixelDirection = -normalizedDirection;
    QToolButton* button = scrollButtonForPixelDirection(pixelDirection);
    if (!button || !button->isEnabled()) {
        return;
    }

    smoothScrollButton_ = nullptr;
    smoothScrollPixelDirection_ = pixelDirection;
    releasePixelsRemaining_ = 0;
    smoothScrollPixelRemainder_ = 0.0;
    smoothScrollActive_ = true;
    smoothScrollButtonHeld_ = true;
    smoothScrollHasMoved_ = false;
    smoothScrollLastFrameNanoseconds_ = 0;
    dragAutoScrollDirection_ = normalizedDirection;
    setProperty("notexDragAutoScrollDirection", normalizedDirection);
    setProperty("notexDragAutoScrollActive", true);
    smoothScrollClock_.start();
    smoothScrollAnimation_->start();
    emit smoothScrollStarted();
}

void DocumentTabBar::finishSmoothScroll() {
    if (!smoothScrollActive_) {
        return;
    }
    smoothScrollAnimation_->stop();
    QToolButton* button = smoothScrollButton_;
    smoothScrollButton_ = nullptr;
    smoothScrollActive_ = false;
    smoothScrollButtonHeld_ = false;
    smoothScrollHasMoved_ = false;
    tabBarStyle_->setSyntheticPixelScrollActive(false);
    releasePixelsRemaining_ = 0;
    smoothScrollPixelRemainder_ = 0.0;
    smoothScrollLastFrameNanoseconds_ = 0;
    dragAutoScrollDirection_ = 0;
    setProperty("notexDragAutoScrollDirection", 0);
    setProperty("notexDragAutoScrollActive", false);
    if (button) {
        button->setDown(false);
        if (QWidget::mouseGrabber() == button) {
            button->releaseMouse();
        }
    }
    emit smoothScrollFinished();
}

void DocumentTabBar::forwardAdjustedTabDragMove(const QPoint& position,
                                                const Qt::KeyboardModifiers modifiers,
                                                const QPointingDevice* device) {
    const QPoint adjustedPosition = position + QPoint(dragAutoScrollVisualOffset_, 0);
    const QPointF localPosition(adjustedPosition);
    const QPointF windowPosition(mapTo(window(), adjustedPosition));
    const QPointF globalPosition(mapToGlobal(adjustedPosition));
    QMouseEvent dragMoveEvent(QEvent::MouseMove, localPosition, windowPosition, globalPosition,
                              Qt::NoButton, Qt::LeftButton, modifiers,
                              device ? device : QPointingDevice::primaryPointingDevice());
    QTabBar::mouseMoveEvent(&dragMoveEvent);
}

quint32 DocumentTabBar::tabVisualId(const int index) const {
    if (index < 0 || index >= count()) {
        return 0;
    }
    const QWidget* button = tabButton(index, QTabBar::RightSide);
    return button ? button->property("notexTabVisualId").toUInt() : 0;
}

void DocumentTabBar::startTabReorderAnimation() {
    setProperty("notexMovingTabElementCount", tabMotionStates_.size());
    if (tabMotionStates_.isEmpty()) {
        finishTabReorderAnimation();
        return;
    }
    if (tabReorderAnimation_->state() != QAbstractAnimation::Stopped) {
        update();
        return;
    }

    tabReorderLastFrameNanoseconds_ = 0;
    tabReorderClock_.start();
    setProperty("notexUnifiedTabReorderAnimationActive", true);
    tabReorderAnimation_->start();
    update();
}

void DocumentTabBar::updateTabReorderAnimationFrame() {
    const qint64 currentNanoseconds = tabReorderClock_.nsecsElapsed();
    const qreal elapsed = std::min(
        static_cast<qreal>(currentNanoseconds - tabReorderLastFrameNanoseconds_) / 1'000'000.0,
        kMaximumSmoothScrollElapsedMs);
    tabReorderLastFrameNanoseconds_ = currentNanoseconds;
    if (elapsed <= 0.0) {
        return;
    }

    for (auto iterator = tabMotionStates_.begin(); iterator != tabMotionStates_.end();) {
        TabMotionState& state = iterator.value();
        const qreal distance = elapsed * state.pixelsPerMillisecond;
        if (qAbs(state.offset) <= distance) {
            iterator = tabMotionStates_.erase(iterator);
        } else {
            state.offset += state.offset < 0.0 ? distance : -distance;
            ++iterator;
        }
    }
    setProperty("notexMovingTabElementCount", tabMotionStates_.size());
    if (tabMotionStates_.isEmpty()) {
        finishTabReorderAnimation();
        return;
    }
    update();
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::finishTabReorderAnimation() {
    if (tabMotionStates_.isEmpty() && separatorMotionStates_.isEmpty() &&
        !property("notexUnifiedTabReorderAnimationActive").toBool())
        return;
    if (tabReorderAnimation_ && tabReorderAnimation_->state() != QAbstractAnimation::Stopped) {
        tabReorderAnimation_->stop();
    }
    tabMotionStates_.clear();
    separatorMotionStates_.clear();
    tabReorderLastFrameNanoseconds_ = 0;
    setProperty("notexUnifiedTabReorderAnimationActive", false);
    setProperty("notexMovingTabElementCount", 0);
    setProperty("notexMovingSeparatorBoundaryCount", 0);
    setProperty("notexLeftOwnedSeparatorBoundaryCount", 0);
    update();
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::handleVisualTabMoved(const int from, const int to) {
    updateSeparatorFadeTargets();
    const int duration = animationDuration(*qApp, AnimationRole::TabReorder);
    setProperty("notexTabReorderAnimationDuration", duration);
    if (duration == 0) {
        finishTabReorderAnimation();
        return;
    }
    if (!tabDragActive_ || from == to) {
        return;
    }

    // При ручном перемещении Qt меняет местами удерживаемую вкладку и соседнюю. Скорость
    // зависит от ширины слота: и узкая закреплённая, и обычная вкладка проходят его за одно
    // время. Новое смещение добавляется без перезапуска уже идущей анимации.
    if (qAbs(from - to) == 1) {
        const quint32 movedTabId = tabVisualId(to);
        if (movedTabId != 0 && movedTabId != draggedTabVisualId_) {
            const qreal displacement =
                (from < to ? -1.0 : 1.0) * static_cast<qreal>(tabRect(from).width());
            const qreal pixelsPerMillisecond = qAbs(displacement) / duration;
            auto iterator = tabMotionStates_.find(movedTabId);
            if (iterator == tabMotionStates_.end()) {
                tabMotionStates_.insert(movedTabId, {displacement, pixelsPerMillisecond});
            } else {
                iterator->offset += displacement;
                iterator->pixelsPerMillisecond = pixelsPerMillisecond;
                if (qAbs(iterator->offset) < 0.5) {
                    tabMotionStates_.erase(iterator);
                }
            }
        }
    } else {
        // Коррекция границы закреплённых вкладок может быть не соседней и должна завершиться
        // без промежуточной геометрии от прежнего порядка.
        finishTabReorderAnimation();
    }

    // Линия получает ту же геометрию, что и вытесненная вкладка. Состояние хранится до
    // завершения общей анимации, поэтому быстрая следующая перестановка не меняет владельца
    // разделителя посреди движения.
    const int movingBoundary = from < to ? to : to - 1;
    const quint64 movingSeparatorKey = separatorKey(movingBoundary);
    if (movingSeparatorKey != 0) {
        separatorMotionStates_.insert(movingSeparatorKey, {from < to});
    }
    int leftOwnedCount = 0;
    for (const SeparatorMotionState& state : std::as_const(separatorMotionStates_)) {
        leftOwnedCount += state.followsLeftTab ? 1 : 0;
    }
    setProperty("notexMovingSeparatorBoundaryCount", separatorMotionStates_.size());
    setProperty("notexLeftOwnedSeparatorBoundaryCount", leftOwnedCount);
    startTabReorderAnimation();
    update();
}

void DocumentTabBar::keepScrollButtonsAboveTabs() {
    ensureScrollButtonsCached();
    updateEdgeFadeGeometry();
    leftEdgeFade_->raise();
    rightEdgeFade_->raise();
    for (const QPointer<QToolButton>& guardedButton : scrollButtons_) {
        QToolButton* button = guardedButton.data();
        if (!button) {
            continue;
        }
        if (!button->property("notexScrollButtonConfigured").toBool()) {
            button->setProperty("notexScrollButtonConfigured", true);
            button->setProperty("arrowGlyphWidth",
                                qRound(kTitleBarNavigationArrowShortHalfExtent * 2.0));
            button->setProperty("arrowGlyphHeight",
                                qRound(kTitleBarNavigationArrowLongHalfExtent * 2.0));
            button->setProperty("notexChevronArrow", true);
            button->setProperty("notexGlyphStrokeWidth", kTitleBarNavigationGlyphStrokeWidth);
            button->setProperty("notexHighlightExtent", kTitleBarNavigationHighlightExtent);
            button->setProperty("notexHighlightWidth", kScrollHighlightWidth);
            button->setProperty("notexHighlightTopMargin", kTitleBarNavigationHighlightMargin);
            const CornerRadiusRole radiusRole =
                button->objectName().contains(QStringLiteral("Left"))
                    ? CornerRadiusRole::TabScrollLeftHighlight
                    : CornerRadiusRole::TabScrollRightHighlight;
            const qreal navigationRadius = cornerRadius(*qApp, radiusRole);
            button->setProperty("notexHoverRadius", navigationRadius);
            // Qt создаёт служебные кнопки до окончательной раскладки QTabBar. Нельзя сохранять
            // здесь готовый QRect: после изменения размера он перестаёт совпадать со стрелкой,
            // из-за чего наведение и нажатие срабатывают только случайно. Extent пересчитывает
            // активную область от актуального rect() при каждом событии, как до изменения зазоров.
            button->setProperty("notexPointerHighlightExtent", kTitleBarNavigationHighlightExtent);
            button->setProperty("notexPointerHighlightRadius", navigationRadius);
            button->setProperty("notexGeometricallyCenteredGlyph", true);
            button->setProperty("notexBackgroundColor", titleBarColorScheme_.panelBackground);
            button->setProperty("notexHoverColor", titleBarColorScheme_.scrollArrowHighlight);
            button->setAutoRepeat(false);
            button->installEventFilter(this);
        }
        button->raise();
    }
}

void DocumentTabBar::updateEdgeFadeGeometry() {
    if (!leftEdgeFade_ || !rightEdgeFade_) {
        return;
    }

    const QRect buttonsArea = navigationButtonsArea();
    const int rightBoundary = buttonsArea.isValid() ? buttonsArea.left() : width();
    const int leftBoundary = fixedPinnedTabsArea().right() + 1;
    const int availableWidth = std::max(0, rightBoundary - leftBoundary);
    const int fadeExtent = std::min(kTabEdgeFadeInset + kTabEdgeFadeWidth, availableWidth / 2);
    const int fadeWidth = std::min(kTabEdgeFadeWidth, fadeExtent);
    leftEdgeFade_->setGeometry(leftBoundary, 0, fadeExtent, height());
    rightEdgeFade_->setGeometry(std::max(0, rightBoundary - fadeExtent), 0, fadeExtent, height());

    bool canScrollLeft = false;
    bool canScrollRight = false;
    for (const QPointer<QToolButton>& guardedButton : scrollButtons_) {
        const QToolButton* button = guardedButton.data();
        if (!button || !button->isVisible()) {
            continue;
        }
        if (button->arrowType() == Qt::LeftArrow) {
            canScrollLeft = button->isEnabled();
        } else if (button->arrowType() == Qt::RightArrow) {
            canScrollRight = button->isEnabled();
        }
    }

    const bool fadeCanBeShown =
        !edgeFadesSuppressed_ && fadeWidth > 0 && height() > 0 && buttonsArea.isValid();
    const bool leftFadeVisible = fadeCanBeShown && canScrollLeft;
    const bool rightFadeVisible = fadeCanBeShown && canScrollRight;
    leftEdgeFade_->setVisible(leftFadeVisible);
    rightEdgeFade_->setVisible(rightFadeVisible);
    setProperty("notexLeftTabEdgeFadeVisible", leftFadeVisible);
    setProperty("notexRightTabEdgeFadeVisible", rightFadeVisible);
}

void DocumentTabBar::hideMovableTabProxy() {
    bool proxyFound = false;
    const QList<QWidget*> directChildren =
        findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget* child : directChildren) {
        if (qobject_cast<QAbstractButton*>(child) ||
            child->property("notexTabEdgeFadeOverlay").toBool() || !child->isVisible()) {
            continue;
        }
        // QTabBar создаёт второй снимок перетаскиваемой вкладки поверх своей обычной
        // отрисовки. При нескольких быстрых перестановках этот снимок отстаёт и
        // накладывает текст на соседей, поэтому оставляем единственный основной слой.
        child->hide();
        proxyFound = true;
    }
    if (proxyFound) {
        setProperty("notexMovableTabProxySuppressed", true);
    }
}

void DocumentTabBar::setCloseButtonVisualsSuppressed(const bool suppressed) {
    closeButtonVisualsSuppressed_ = suppressed;
    setProperty("notexCloseButtonVisualsSuppressed", suppressed);
    for (int index = 0; index < count(); ++index) {
        auto* closeButton = dynamic_cast<TabCloseButton*>(tabButton(index, QTabBar::RightSide));
        if (closeButton) {
            // Дочерние кнопки всегда находятся выше содержимого QTabBar. Во время
            // перетаскивания переносим все крестики в слой своих вкладок, чтобы активная
            // вкладка могла корректно перекрыть соседнюю вместе с её крестиком.
            closeButton->setVisualSuppressed(suppressed);
        }
    }
    update();
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::setTabDragActive(const bool active) {
    if (tabDragActive_ == active) {
        return;
    }
    tabDragActive_ = active;
    setProperty("notexTabDragActive", active);
    if (active) {
        ++closeButtonSuppressionGeneration_;
        setCloseButtonVisualsSuppressed(true);
        setNavigationHoverActive(false);
        updatePointerHoveredTab(QPoint(-1, -1));
        updateSeparatorFadeTargets();
    } else {
        stopDragAutoScroll();
        setTabDragDirection(0);
        dragAutoScrollVisualOffset_ = 0;
        setProperty("notexDragAutoScrollVisualOffset", 0);
        const quint32 generation = ++closeButtonSuppressionGeneration_;
        QTimer::singleShot(
            animationDuration(*qApp, AnimationRole::TabReorder), this, [this, generation] {
                if (generation == closeButtonSuppressionGeneration_ && !tabDragActive_) {
                    synchronizeTabButtons(0);
                    setCloseButtonVisualsSuppressed(false);
                }
            });
    }
    update();
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

QToolButton* DocumentTabBar::scrollButtonForPixelDirection(const int direction) const {
    ensureScrollButtonsCached();
    const Qt::ArrowType arrowType = direction < 0 ? Qt::RightArrow : Qt::LeftArrow;
    for (const QPointer<QToolButton>& guardedButton : scrollButtons_) {
        QToolButton* button = guardedButton.data();
        if (button && button->isVisible() && button->arrowType() == arrowType) {
            return button;
        }
    }
    return nullptr;
}

void DocumentTabBar::stopDragAutoScroll() {
    if (dragAutoScrollDirection_ != 0) {
        finishSmoothScroll();
    }
}

void DocumentTabBar::updateDragAutoScroll(const QPoint& position) {
    int direction = 0;
    const QRect navigationRect = navigationArea();
    if (tabDragActive_ && navigationRect.isValid()) {
        QRect visibleTabsRect = rect();
        visibleTabsRect.setLeft(fixedPinnedTabsArea().right() + 1);
        visibleTabsRect.setRight(navigationRect.left() - 1);
        if (visibleTabsRect.contains(position)) {
            if (position.x() < visibleTabsRect.left() + kDragAutoScrollEdgeWidth) {
                direction = -1;
            } else if (position.x() > visibleTabsRect.right() - kDragAutoScrollEdgeWidth) {
                direction = 1;
            }
        }
    }

    if (direction == 0) {
        stopDragAutoScroll();
    } else {
        beginDragAutoScroll(direction);
    }
}

void DocumentTabBar::setNavigationHoverActive(const bool active) {
    if (navigationHoverActive_ == active) {
        return;
    }
    navigationHoverActive_ = active;
    setProperty("notexNavigationHoverActive", active);
    if (active) {
        updatePointerHoveredTab(QPoint(-1, -1));
    }
    update();
}

void DocumentTabBar::setTabDragDirection(const int direction) {
    const int normalizedDirection = direction < 0 ? -1 : direction > 0 ? 1 : 0;
    if (tabDragDirection_ == normalizedDirection) {
        return;
    }
    tabDragDirection_ = normalizedDirection;
    setProperty("notexTabDragDirection", normalizedDirection);
}

quint64 DocumentTabBar::separatorKey(const int leftIndex) const {
    if (leftIndex < 0 || leftIndex + 1 >= count()) {
        return 0;
    }
    const QWidget* leftButton = tabButton(leftIndex, QTabBar::RightSide);
    const QWidget* rightButton = tabButton(leftIndex + 1, QTabBar::RightSide);
    if (!leftButton || !rightButton) {
        return 0;
    }
    const quint64 leftId = leftButton->property("notexTabVisualId").toUInt();
    const quint64 rightId = rightButton->property("notexTabVisualId").toUInt();
    return (leftId << 32U) | rightId;
}

bool DocumentTabBar::separatorShouldBeVisible(const int leftIndex) const {
    if (leftIndex < 0 || leftIndex + 1 >= count() || currentIndex() == leftIndex ||
        currentIndex() == leftIndex + 1) {
        return false;
    }
    const auto tabHovered = [this](const int index) {
        const QWidget* closeButton = tabButton(index, QTabBar::RightSide);
        return pointerHoveredTabIndex_ == index ||
               (closeButton && closeButton->property("notexHovered").toBool());
    };
    return !tabHovered(leftIndex) && !tabHovered(leftIndex + 1);
}

void DocumentTabBar::updateSeparatorFadeTargets() {
    QHash<quint64, SeparatorFadeState> nextStates;
    bool targetChanged = false;
    const bool animate =
        isVisible() && !tabDragActive_ && animationDuration(*qApp, AnimationRole::TabSeparator) > 0;
    for (int leftIndex = 0; leftIndex + 1 < count(); ++leftIndex) {
        const quint64 key = separatorKey(leftIndex);
        if (key == 0) {
            continue;
        }
        const qreal targetOpacity = separatorShouldBeVisible(leftIndex) ? 1.0 : 0.0;
        const auto previous = separatorFadeStates_.constFind(key);
        SeparatorFadeState state;
        if (previous != separatorFadeStates_.cend()) {
            state = *previous;
            if (!qFuzzyCompare(state.targetOpacity + 1.0, targetOpacity + 1.0)) {
                state.targetOpacity = targetOpacity;
                targetChanged = true;
            }
        } else {
            state.opacity = animate ? 0.0 : targetOpacity;
            state.startOpacity = state.opacity;
            state.targetOpacity = targetOpacity;
            targetChanged = targetChanged || !qFuzzyIsNull(state.opacity - targetOpacity);
        }
        state.rightIndex = leftIndex + 1;
        nextStates.insert(key, state);
    }

    separatorFadeStates_ = std::move(nextStates);
    if (!animate) {
        separatorFadeAnimation_->stop();
        for (SeparatorFadeState& state : separatorFadeStates_) {
            state.opacity = state.targetOpacity;
            state.startOpacity = state.targetOpacity;
        }
        setProperty("notexSeparatorFadeActive", false);
        update();
        return;
    }
    if (!targetChanged) {
        return;
    }

    separatorFadeAnimation_->stop();
    for (SeparatorFadeState& state : separatorFadeStates_) {
        state.startOpacity = state.opacity;
    }
    setProperty("notexSeparatorFadeActive", true);
    configureAnimation(*separatorFadeAnimation_, AnimationRole::TabSeparator);
    setProperty("notexInactiveTabSeparatorFadeDuration", separatorFadeAnimation_->duration());
    separatorFadeAnimation_->start();
}

void DocumentTabBar::updateSeparatorFadeFrame(const qreal progress) {
    QRegion dirty;
    const bool moving =
        tabDragActive_ || !tabMotionStates_.isEmpty() || !separatorMotionStates_.isEmpty();
    for (SeparatorFadeState& state : separatorFadeStates_) {
        const qreal opacity =
            state.startOpacity + (state.targetOpacity - state.startOpacity) * progress;
        if (state.opacity == opacity)
            continue;
        state.opacity = opacity;
        // При перестановке линия может следовать за любой из двух вкладок.
        if (moving) {
            dirty = rect();
            continue;
        }
        const QRect right = tabDisplayRect(state.rightIndex);
        const int half = kInactiveTabSeparatorWidth / 2 + 1;
        dirty += QRect(right.left() - half, right.top(), 2 * half, right.height());
    }
    if (dirty.isEmpty())
        return;
    update(dirty);
    if (fixedPinnedOverlay_)
        fixedPinnedOverlay_->update(dirty);
}

void DocumentTabBar::updatePointerHoveredTab(const QPoint& position) {
    int hoveredIndex = -1;
    int hoveredCloseIndex = -1;
    if (!tabDragActive_ && rect().contains(position) && !navigationArea().contains(position) &&
        acceptsPointerHover()) {
        hoveredIndex = tabIndexAtHighlight(position);
        hoveredCloseIndex = fixedPinnedCloseButtonAt(position);
    }
    if (fixedPinnedCloseHoveredIndex_ != hoveredCloseIndex) {
        fixedPinnedCloseHoveredIndex_ = hoveredCloseIndex;
        setProperty("notexFixedPinnedCloseHoveredIndex", hoveredCloseIndex);
        update();
        if (fixedPinnedOverlay_) {
            fixedPinnedOverlay_->update();
        }
    }
    pointerHoverDelay_.setTarget(static_cast<quintptr>(hoveredIndex + 1));
}

int DocumentTabBar::tabIndexAtHighlight(const QPoint& position) const {
    const int pinnedIndex = fixedPinnedTabAt(position);
    if (pinnedIndex >= 0) {
        return pinnedIndex;
    }
    if (fixedPinnedTabsArea().contains(position)) {
        return -1;
    }

    for (int index = pinnedTabCount(); index < count(); ++index) {
        QRect visualRect = tabVisualRect(tabDisplayRect(index), index, count());
        visualRect.translate(tabVisualOffset(index), 0);
        const QRectF highlightRect =
            QRectF(visualRect)
                .adjusted(kTabHighlightHorizontalInset, kTabHighlightVerticalInset,
                          -kTabHighlightHorizontalInset, -kTabHighlightVerticalInset);
        const qreal radius =
            index == currentIndex() ? activeTabHighlightRadius_ : inactiveTabHighlightRadius_;
        if (roundedRectContains(highlightRect, radius, QPointF(position))) {
            return index;
        }
    }
    return -1;
}

int DocumentTabBar::fixedPinnedTabAt(const QPoint& position) const {
    const int pinned = pinnedTabCount();
    for (int index = 0; index < pinned; ++index) {
        QRect visualRect = tabVisualRect(tabDisplayRect(index), index, count());
        visualRect.translate(tabVisualOffset(index), 0);
        const QRectF highlightRect =
            QRectF(visualRect)
                .adjusted(kTabHighlightHorizontalInset, kTabHighlightVerticalInset,
                          -kTabHighlightHorizontalInset, -kTabHighlightVerticalInset);
        const qreal radius =
            index == currentIndex() ? activeTabHighlightRadius_ : inactiveTabHighlightRadius_;
        if (roundedRectContains(highlightRect, radius, QPointF(position))) {
            return index;
        }
    }
    return -1;
}

bool DocumentTabBar::acceptsPointerHover() {
    if (!hoverBlockedAtGlobalPosition_) {
        return true;
    }
    // Проверяем сам курсор: отложенное событие Qt может содержать старую позицию,
    // а пересчёт дробных DPI-координат — отличаться на пиксель без движения мыши.
    if (*hoverBlockedAtGlobalPosition_ == QCursor::pos()) {
        return false;
    }
    hoverBlockedAtGlobalPosition_.reset();
    return true;
}

void DocumentTabBar::applyPointerHoveredTab(const int hoveredIndex) {
    if (pointerHoveredTabIndex_ == hoveredIndex) {
        return;
    }
    QRegion repaintArea;
    const auto includeTabAndRightSeparator = [this, &repaintArea](const int index) {
        if (index < 0 || index >= count()) {
            return;
        }
        repaintArea += tabDisplayRect(index);
        if (index + 1 < count()) {
            repaintArea += tabDisplayRect(index + 1);
        }
    };
    includeTabAndRightSeparator(pointerHoveredTabIndex_);
    includeTabAndRightSeparator(hoveredIndex);
    pointerHoveredTabIndex_ = hoveredIndex;
    setProperty("notexPointerHoveredTabIndex", hoveredIndex);
    // Правый разделитель принадлежит следующей вкладке, поэтому обновляем и её, но не всю полосу.
    update(repaintArea);
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
    updateSeparatorFadeTargets();
}

void DocumentTabBar::scheduleTabButtonSynchronization() {
    if (tabButtonSynchronizationPending_) {
        return;
    }
    tabButtonSynchronizationPending_ = true;
    QTimer::singleShot(0, this, [this] {
        tabButtonSynchronizationPending_ = false;
        keepScrollButtonsAboveTabs();
        synchronizeTabButtons(0);
    });
}

void DocumentTabBar::synchronizeTabButtons(const int horizontalDistance) {
    QRect visibleRect = rect();
    visibleRect.setLeft(fixedPinnedTabsArea().right() + 1);
    const QRect navigationRect = navigationArea();
    if (navigationRect.isValid()) {
        visibleRect.setRight(navigationRect.left() - 1);
    }

    for (int index = 0; index < count(); ++index) {
        QWidget* closeButton = tabButton(index, QTabBar::RightSide);
        if (!closeButton) {
            continue;
        }
        static_cast<TabCloseButton*>(closeButton)->setActiveTab(index == currentIndex());
        QRect buttonRect;
        const bool heldTabKeepsDragGeometry =
            tabDragActive_ && tabVisualId(index) == draggedTabVisualId_;
        if (isTabPinned(index)) {
            buttonRect = fixedPinnedCloseButtonRect(index);
            closeButton->move(-closeButton->width(), buttonRect.top());
        } else if (horizontalDistance == 0 && !heldTabKeepsDragGeometry) {
            QStyleOptionTab option;
            initStyleOption(&option, index);
            buttonRect = style()->subElementRect(QStyle::SE_TabBarTabRightButton, &option, this);
            if (closeButton->geometry() != buttonRect)
                closeButton->setGeometry(buttonRect);
        } else {
            buttonRect = closeButton->geometry();
            if (horizontalDistance != 0) {
                buttonRect.translate(horizontalDistance, 0);
                closeButton->move(buttonRect.topLeft());
            }
        }
        const QRect glyphRect(buttonRect.center() - QPoint(kTabCloseGlyphVisibilityHalfExtent,
                                                           kTabCloseGlyphVisibilityHalfExtent),
                              QSize(kTabCloseGlyphVisibilityHalfExtent * 2 + 1,
                                    kTabCloseGlyphVisibilityHalfExtent * 2 + 1));
        const bool shouldBeVisible =
            isTabPinned(index) ? rect().contains(glyphRect) && !navigationRect.intersects(glyphRect)
                               : visibleRect.contains(glyphRect);
        if (closeButton->isVisible() != shouldBeVisible) {
            closeButton->setVisible(shouldBeVisible);
        }
    }
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::synchronizeFixedPinnedTabButtons() {
    const QRect navigationRect = navigationArea();
    const int pinned = pinnedTabCount();
    for (int index = 0; index < pinned; ++index) {
        QWidget* closeButton = tabButton(index, QTabBar::RightSide);
        if (!closeButton) {
            continue;
        }

        const QRect buttonRect = fixedPinnedCloseButtonRect(index);
        if (index == 0) {
            setProperty("notexFirstFixedPinnedCloseRect", buttonRect);
        }
        const QPoint hiddenPosition(-closeButton->width(), buttonRect.top());
        if (closeButton->pos() != hiddenPosition) {
            closeButton->move(hiddenPosition);
        }
        const QRect glyphRect(buttonRect.center() - QPoint(kTabCloseGlyphVisibilityHalfExtent,
                                                           kTabCloseGlyphVisibilityHalfExtent),
                              QSize(kTabCloseGlyphVisibilityHalfExtent * 2 + 1,
                                    kTabCloseGlyphVisibilityHalfExtent * 2 + 1));
        const bool shouldBeVisible =
            rect().contains(glyphRect) && !navigationRect.intersects(glyphRect);
        if (closeButton->isVisible() != shouldBeVisible) {
            closeButton->setVisible(shouldBeVisible);
        }
    }
}

void DocumentTabBar::updateCloseButtonActiveStates() {
    for (int index = 0; index < count(); ++index) {
        if (auto* closeButton = static_cast<TabCloseButton*>(tabButton(index, RightSide))) {
            closeButton->setActiveTab(index == currentIndex());
        }
    }
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::refreshClosePolicy() {
    const bool enabled = count() > 1 || documentSettings(*qApp).allowClosingLastTab;
    for (int index = 0; index < count(); ++index) {
        if (auto* closeButton = tabButton(index, RightSide);
            closeButton && closeButton->isEnabled() != enabled) {
            closeButton->setEnabled(enabled);
        }
    }
    if (fixedPinnedOverlay_) {
        fixedPinnedOverlay_->update();
    }
}

void DocumentTabBar::requestTabClose(const int index) {
    if (count() > 1 || documentSettings(*qApp).allowClosingLastTab) {
        emit tabCloseRequested(index);
    }
}

void DocumentTabBar::performSmoothScrollFrame() {
    QToolButton* button = smoothScrollButton_;
    const bool dragAutoScrollActive = dragAutoScrollDirection_ != 0;
    QToolButton* controllingButton =
        dragAutoScrollActive ? scrollButtonForPixelDirection(smoothScrollPixelDirection_) : button;
    if (!smoothScrollActive_ || !controllingButton || !controllingButton->isEnabled() ||
        (dragAutoScrollActive && !tabDragActive_) || count() == 0) {
        finishSmoothScroll();
        return;
    }

    const qint64 currentNanoseconds = smoothScrollClock_.nsecsElapsed();
    const qreal elapsed = std::min(
        static_cast<qreal>(currentNanoseconds - smoothScrollLastFrameNanoseconds_) / 1'000'000.0,
        kMaximumSmoothScrollElapsedMs);
    smoothScrollLastFrameNanoseconds_ = currentNanoseconds;
    if (elapsed <= 0.0) {
        return;
    }
    const qreal speed =
        animationTiming(*qApp).value(QStringLiteral("tabScrollSpeed")).toInt() / 1000.0;
    smoothScrollPixelRemainder_ += elapsed * speed;
    int pixelCount = static_cast<int>(smoothScrollPixelRemainder_);
    if (pixelCount <= 0) {
        return;
    }
    smoothScrollPixelRemainder_ -= pixelCount;
    if (!smoothScrollButtonHeld_) {
        pixelCount = std::min(pixelCount, releasePixelsRemaining_);
    }

    const int oldPosition = tabRect(0).x();
    const int pixelDelta = smoothScrollPixelDirection_ * pixelCount;
    const QPointF localPosition = rect().center();
    QWheelEvent wheelEvent(localPosition, mapToGlobal(localPosition.toPoint()),
                           QPoint(pixelDelta, 0), QPoint(pixelDelta, 0), Qt::NoButton,
                           Qt::NoModifier, Qt::ScrollUpdate, false,
                           Qt::MouseEventSynthesizedByApplication, pixelScrollDevice_);
    wheelEvent.setAccepted(false);
    tabBarStyle_->setSyntheticPixelScrollActive(true);
    QTabBar::wheelEvent(&wheelEvent);
    tabBarStyle_->setSyntheticPixelScrollActive(false);
    updateEdgeFadeGeometry();

    const int newPosition = tabRect(0).x();
    const int actualDistance = std::abs(newPosition - oldPosition);
    if (!wheelEvent.isAccepted() || actualDistance == 0) {
        finishSmoothScroll();
        return;
    }

    const int scrollDistance = newPosition - oldPosition;
    synchronizeTabButtons(scrollDistance);
    smoothScrollHasMoved_ = true;
    emit smoothScrollPositionChanged(newPosition);
    if (dragAutoScrollActive) {
        // Передаём Qt координату с накопленной компенсацией прокрутки. Так внутреннее положение
        // удерживаемой вкладки, её место в списке и финальная позиция после отпускания совпадают.
        dragAutoScrollVisualOffset_ -= scrollDistance;
        setProperty("notexDragAutoScrollVisualOffset", dragAutoScrollVisualOffset_);
        forwardAdjustedTabDragMove(tabDragLastPosition_, QApplication::keyboardModifiers(),
                                   QPointingDevice::primaryPointingDevice());
        advanceDraggedTabForAutoScroll();
        hideMovableTabProxy();
        update();
    } else if (smoothScrollButtonHeld_) {
        button->setDown(true);
    } else {
        releasePixelsRemaining_ -= actualDistance;
        if (releasePixelsRemaining_ <= 0) {
            finishSmoothScroll();
        }
    }
}

void DocumentTabBar::stopSmoothScroll() {
    finishSmoothScroll();
    stopSmoothTabScroll(*this);
}

void DocumentTabBar::scrollByPixels(const int distance) {
    if (!distance || !count())
        return;
    finishSmoothScroll();
    const int previous = tabRect(0).x();
    const QPointF localPosition = rect().center();
    QWheelEvent wheel(localPosition, mapToGlobal(localPosition.toPoint()), QPoint(distance, 0),
                      QPoint(distance, 0), Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate, false,
                      Qt::MouseEventSynthesizedByApplication, pixelScrollDevice_);
    tabBarStyle_->setSyntheticPixelScrollActive(true);
    QTabBar::wheelEvent(&wheel);
    tabBarStyle_->setSyntheticPixelScrollActive(false);
    updateEdgeFadeGeometry();
    synchronizeTabButtons(tabRect(0).x() - previous);
    emit smoothScrollPositionChanged(tabRect(0).x());
}

void DocumentTabBar::updateOverflowMinimumWidth() {
    if (count() <= 1) {
        if (minimumWidth() != 0) {
            setMinimumWidth(0);
        }
        setProperty("notexOverflowWidthScanCount", count());
        return;
    }

    int totalTabWidth = 0;
    int scannedTabCount = 0;
    for (int index = 0; index < count(); ++index) {
        totalTabWidth += tabSizeHint(index).width();
        ++scannedTabCount;
        if (totalTabWidth >= kOverflowMinimumWidth) {
            totalTabWidth = kOverflowMinimumWidth;
            break;
        }
    }
    setProperty("notexOverflowWidthScanCount", scannedTabCount);
    if (minimumWidth() != totalTabWidth) {
        setMinimumWidth(totalTabWidth);
    }
}

} // namespace notex::ui
