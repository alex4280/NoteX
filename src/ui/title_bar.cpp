#include "ui/title_bar.h"

#include "ui/animation_settings.h"
#include "ui/appearance_color_settings.h"
#include "ui/rounded_surface_paint.h"
#include "ui/settings_appearance.h"
#include "ui/settings_controls.h"

#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/document_tab_bar.h"
#include "ui/hover_delay.h"
#include "ui/menu_visibility_settings.h"
#include "ui/platform/window_button_visual_style.h"
#include "ui/tab_strip_animator.h"
#include "ui/title_bar_colors.h"
#include "ui/title_bar_metrics.h"

#include <QApplication>
#include <QCursor>
#include <QDynamicPropertyChangeEvent>
#include <QEnterEvent>
#include <QEvent>
#include <QHBoxLayout>
#include <QHoverEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QVariant>
#include <QVariantAnimation>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace notex::ui {

namespace {

constexpr int kMinimumDragAreaWidth = 70;
constexpr int kWindowButtonWidth = 46;
constexpr qreal kNewTabGlyphHalfExtent = 4.5;
constexpr int kSettingsCaptionGap = 7;

// Стрелка возврата занимает угол заголовка и остаётся обычной доступной кнопкой.
class SettingsBackButton final : public QPushButton {
  public:
    explicit SettingsBackButton(QWidget* parent) : QPushButton(parent) {
        setFixedSize(kTitleBarHeight, kTitleBarHeight);
        setFocusPolicy(Qt::StrongFocus);
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const int x = qMin(width() / 3,
                           settingsAppearanceNumber(QStringLiteral("Стрелка возврата.paddingX")));
        const int y = qMin(height() / 3,
                           settingsAppearanceNumber(QStringLiteral("Стрелка возврата.paddingY")));
        const QRectF bounds = QRectF(rect()).adjusted(x, y, -x, -y);
        const QString state =
            !isEnabled() ? QStringLiteral("disabled")
            : underMouse() && settingsAppearanceHoverEnabled(QStringLiteral("Стрелка возврата"))
                ? QStringLiteral("hover")
                : QStringLiteral("background");
        const int border = settingsAppearanceBorderWidth(QStringLiteral("Стрелка возврата"));
        painter.setPen(Qt::NoPen);
        painter.setBrush(settingsAppearanceColor(QStringLiteral("Стрелка возврата.") + state));
        const auto radius = settingsAppearanceNumber(QStringLiteral("Стрелка возврата.radius"));
        drawSettingsAppearanceShadow(painter, bounds, radius, QStringLiteral("Стрелка возврата"));
        painter.drawRoundedRect(bounds, radius, radius);
        paintRoundedBorder(painter, bounds, radius, border,
                           settingsAppearanceColor(QStringLiteral("Стрелка возврата.border")),
                           mapTo(window(), QPoint()));
        painter.setPen(QPen(
            settingsAppearanceColor(isEnabled() ? QStringLiteral("Стрелка возврата.text")
                                                : QStringLiteral("Стрелка возврата.disabledText")),
            settingsAppearanceNumber(QStringLiteral("Стрелка возврата.stroke")) / 10.0,
            Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPointF center = bounds.center();
        const qreal half = settingsAppearanceNumber(QStringLiteral("Стрелка возврата.size")) / 2.0;
        painter.drawLine(center + QPointF(-half, 0), center + QPointF(half, 0));
        painter.drawLine(center + QPointF(-half, 0), center + QPointF(-half / 7, -half * 6 / 7));
        painter.drawLine(center + QPointF(-half, 0), center + QPointF(-half / 7, half * 6 / 7));
    }
};

// Видимую основную высоту букв центрируем независимо от нижних выносов.
class SettingsCaption final : public QLabel {
  public:
    SettingsCaption(const QString& text, QWidget* parent) : QLabel(text, parent) { setMargin(2); }
    QSize sizeHint() const override {
        return QSize(fontMetrics().horizontalAdvance(text()) + 4, QLabel::sizeHint().height());
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

  protected:
    void paintEvent(QPaintEvent*) override {
        const qreal dpr = devicePixelRatioF();
        const QFontMetricsF metrics(font());
        QImage ink(QSize(qCeil((metrics.horizontalAdvance(text()) + 4) * dpr),
                         qCeil((metrics.height() + 4) * dpr)),
                   QImage::Format_ARGB32_Premultiplied);
        ink.setDevicePixelRatio(dpr);
        ink.fill(Qt::transparent);
        QPainter label(&ink);
        label.setFont(font());
        label.setPen(settingsAppearanceColor(QStringLiteral("Заголовок.text")));
        label.drawText(QPointF(2, metrics.ascent() + 2), text());
        label.end();
        int firstInk = ink.width();
        for (int row = 0; row < ink.height(); ++row)
            for (int column = 0; column < firstInk; ++column)
                if (qAlpha(ink.pixel(column, row)) > 0)
                    firstInk = column;
        QImage capital(
            QSize(qCeil((metrics.horizontalAdvance(QStringLiteral("H")) + 4) * dpr), ink.height()),
            ink.format());
        capital.setDevicePixelRatio(dpr);
        capital.fill(Qt::transparent);
        QPainter reference(&capital);
        reference.setFont(font());
        reference.setPen(Qt::black);
        reference.drawText(QPointF(2, metrics.ascent() + 2), QStringLiteral("H"));
        reference.end();
        int first = capital.height(), last = -1;
        for (int y = 0; y < capital.height(); ++y)
            for (int x = 0; x < capital.width(); ++x)
                if (qAlpha(capital.pixel(x, y)) > 0) {
                    first = qMin(first, y);
                    last = qMax(last, y);
                }
        const qreal origin = mapTo(window(), QPoint()).y() * dpr;
        const qreal center = (first + last + 1) / 2.0;
        const qreal target = qRound(origin) + qRound(height() * dpr) / 2.0;
        const qreal y = (std::round(target - center) - origin) / dpr;
        qreal x = 0;
        if (const auto* back =
                parentWidget()->findChild<QPushButton*>(QStringLiteral("settingsBackButton"));
            back && firstInk < ink.width()) {
            const int inset =
                qMin(back->width() / 3,
                     settingsAppearanceNumber(QStringLiteral("Стрелка возврата.paddingX")));
            const qreal edge = (back->mapTo(window(), QPoint()).x() + back->width() - inset) * dpr;
            const qreal desired = qRound(edge) + qRound(kSettingsCaptionGap * dpr);
            x = (desired - mapTo(window(), QPoint()).x() * dpr - firstInk) / dpr;
        }
        QPainter painter(this);
        painter.drawImage(QPointF(x, y), ink);
    }
};

QRectF centeredNavigationHighlightRect(const QRectF& bounds) {
    QRectF result(QPointF(),
                  QSizeF(kTitleBarNavigationHighlightExtent, kTitleBarNavigationHighlightExtent));
    result.moveCenter(bounds.center());
    return result;
}

QColor colorProperty(const QWidget* widget, const char* name, const QColor& fallback) {
    const QColor color = widget->property(name).value<QColor>();
    return color.isValid() ? color : fallback;
}

qreal radiusProperty(const QWidget* widget, const char* name, const qreal fallback) {
    const QVariant value = widget->property(name);
    return value.isValid() ? std::max(0.0, value.toReal()) : fallback;
}

QColor interpolateColor(const QColor& from, const QColor& to, const qreal progress) {
    const auto blend = [progress](const qreal start, const qreal end) {
        return start + (end - start) * progress;
    };
    return QColor::fromRgbF(blend(from.redF(), to.redF()), blend(from.greenF(), to.greenF()),
                            blend(from.blueF(), to.blueF()), blend(from.alphaF(), to.alphaF()));
}

} // namespace

class WindowControlButton final : public QPushButton {
  public:
    explicit WindowControlButton(const WindowButtonGlyph glyph, QWidget* parent)
        : QPushButton(parent), glyph_(glyph), highlightAnimation_(this),
          hoverDelay_(this, [this](HoverDelay::Target target) {
              animateHighlight(target != 0 ? 1.0 : 0.0);
          }) {
        highlightAnimation_.setObjectName(QStringLiteral("windowControlHighlightAnimation"));
        configureAnimation(highlightAnimation_, animationRole());
        highlightAnimation_.setStartValue(0.0);
        highlightAnimation_.setEndValue(0.0);
        connect(&highlightAnimation_, &QVariantAnimation::valueChanged, this, [this] { update(); });
        setFocusPolicy(Qt::TabFocus);
        setProperty("notexWindowControl", true);
        const WindowButtonVisualStyle visualStyle =
            windowButtonVisualStyle(parent ? parent->palette() : palette());
        const TitleBarColorScheme colors = defaultTitleBarColorScheme();
        setIconSize(visualStyle.iconSize);
        setProperty("notexUsesCustomVectorGlyph", true);
        setProperty("notexVisualProfile", visualStyle.profileName);
        setProperty("notexGlyphProvider", visualStyle.glyphProvider);
        setProperty("notexHoverInset", visualStyle.hoverInset);
        setProperty("notexHoverRadius", visualStyle.hoverRadius);
        setProperty("notexPointerHighlightInset", visualStyle.hoverInset);
        setProperty("notexPointerHighlightRadius", visualStyle.hoverRadius);
        setProperty("notexVectorGlyphSize", visualStyle.iconSize);
        setProperty("notexGlyphStrokeWidth", visualStyle.glyphStrokeWidth);
        setProperty("notexGlyphCornerRadius", visualStyle.glyphCornerRadius);
        setProperty("notexRestoreLayerGap", visualStyle.restoreLayerGap);
        setProperty("notexGlyphVerticallyCentered", true);
        setProperty("notexBackgroundColor", colors.panelBackground);
        setProperty("notexGlyphColor", colors.windowButtonGlyph);
        setProperty("notexHoverColor", colors.windowButtonHighlight);
        setProperty("notexCloseHoverColor", colors.closeWindowButtonHighlight);
        setProperty("notexCloseHoverGlyphColor", colors.closeWindowButtonHighlightedGlyph);
        setMouseTracking(true);
        setAttribute(Qt::WA_Hover);
    }

    void clearPointerHoverIfOutside(const QPoint& globalPosition) {
        if (hoverDelay_.target() &&
            !pointerHighlightContains(this, mapFromGlobal(globalPosition))) {
            hoverDelay_.setHovered(false);
        }
    }

  protected:
    bool event(QEvent* event) override {
        const QEvent::Type eventType = event->type();
        const bool handled = QPushButton::event(event);
        if (eventType == QEvent::Enter) {
            updatePointerHover(static_cast<QEnterEvent*>(event)->position());
        } else if (eventType == QEvent::HoverMove) {
            updatePointerHover(static_cast<QHoverEvent*>(event)->position());
        } else if (eventType == QEvent::MouseMove) {
            updatePointerHover(static_cast<QMouseEvent*>(event)->position());
        } else if (eventType == QEvent::Leave) {
            hoverDelay_.setHovered(property("nativeHover").toBool() &&
                                   !property("notexSettingsHoverDisabled").toBool() &&
                                   pointerHighlightContains(this, mapFromGlobal(QCursor::pos())));
        }
        if (eventType == QEvent::DynamicPropertyChange &&
            static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() == "nativeHover") {
            // Нативный Leave имеет приоритет над прежней координатой: Snap уже мог
            // перехватить указатель, пока он геометрически ещё внутри кнопки.
            hoverDelay_.setHovered(property("nativeHover").toBool() &&
                                   !property("notexSettingsHoverDisabled").toBool());
        }
        if (eventType == QEvent::DynamicPropertyChange &&
            static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() ==
                "notexSettingsHoverDisabled" &&
            property("notexSettingsHoverDisabled").toBool()) {
            hoverDelay_.setHovered(false);
            highlightAnimation_.stop();
            highlightAnimation_.setStartValue(0.0);
            highlightAnimation_.setEndValue(0.0);
            update();
        }
        return handled;
    }

    [[nodiscard]] bool hitButton(const QPoint& position) const override {
        return pointerHighlightContains(this, QPointF(position));
    }

    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event)

        const qreal progress = property("notexSettingsHoverDisabled").toBool()
                                   ? 0.0
                                   : highlightAnimation_.currentValue().toReal();
        const bool highlighted = progress > 0.0;
        QPalette controlPalette = parentWidget() ? parentWidget()->palette() : palette();
        WindowButtonVisualStyle visualStyle = windowButtonVisualStyle(controlPalette);
        const TitleBarColorScheme defaults = defaultTitleBarColorScheme();
        const QColor windowColor =
            colorProperty(this, "notexBackgroundColor", defaults.panelBackground);
        const QColor glyphColor =
            colorProperty(this, "notexGlyphColor", defaults.windowButtonGlyph);
        const QColor closeHoverGlyphColor = colorProperty(
            this, "notexCloseHoverGlyphColor", defaults.closeWindowButtonHighlightedGlyph);
        visualStyle.hoverColor =
            colorProperty(this, "notexHoverColor", defaults.windowButtonHighlight);
        visualStyle.closeHoverColor =
            colorProperty(this, "notexCloseHoverColor", defaults.closeWindowButtonHighlight);
        controlPalette.setColor(QPalette::Window, windowColor);
        controlPalette.setColor(QPalette::Active, QPalette::WindowText, glyphColor);
        controlPalette.setColor(QPalette::Inactive, QPalette::WindowText, glyphColor);
        controlPalette.setColor(QPalette::HighlightedText,
                                interpolateColor(glyphColor, closeHoverGlyphColor, progress));
        const QColor buttonColor =
            interpolateColor(windowColor,
                             glyph_ == WindowButtonGlyph::Close ? visualStyle.closeHoverColor
                                                                : visualStyle.hoverColor,
                             progress);
        visualStyle.hoverColor = buttonColor;
        visualStyle.closeHoverColor = buttonColor;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF buttonBounds(0.0, 0.0, width(), height());
        painter.fillRect(buttonBounds, windowColor);
        if (highlighted) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(buttonColor);
            const qreal hoverRadius =
                radiusProperty(this, "notexHoverRadius", visualStyle.hoverRadius);
            painter.drawRoundedRect(
                buttonBounds.adjusted(visualStyle.hoverInset, visualStyle.hoverInset,
                                      -visualStyle.hoverInset, -visualStyle.hoverInset),
                hoverRadius, hoverRadius);
        }

        const WindowButtonGlyph paintedGlyph =
            glyph_ == WindowButtonGlyph::Maximize && property("maximizedGlyph").toBool()
                ? WindowButtonGlyph::Restore
                : glyph_;
        paintWindowButtonGlyph(painter, buttonBounds, paintedGlyph, visualStyle, controlPalette,
                               highlighted, false, isEnabled(), this);
    }

  private:
    [[nodiscard]] AnimationRole animationRole() const {
        return glyph_ == WindowButtonGlyph::Minimize ? AnimationRole::MinimizeHighlight
               : glyph_ == WindowButtonGlyph::Close  ? AnimationRole::CloseHighlight
                                                     : AnimationRole::MaximizeHighlight;
    }

    void updatePointerHover(const QPointF& position) {
        hoverDelay_.setHovered(!property("notexSettingsHoverDisabled").toBool() &&
                               pointerHighlightContains(this, position));
    }

    void animateHighlight(const qreal target) {
        const qreal start = highlightAnimation_.currentValue().toReal();
        highlightAnimation_.stop();
        highlightAnimation_.setCurrentTime(0);
        highlightAnimation_.setStartValue(start);
        highlightAnimation_.setEndValue(target);
        configureAnimation(highlightAnimation_, animationRole());
        if (!qFuzzyCompare(start + 1.0, target + 1.0)) {
            highlightAnimation_.start();
        }
    }

    WindowButtonGlyph glyph_;
    QVariantAnimation highlightAnimation_;
    HoverDelay hoverDelay_;
};

class TabMenuButton final : public QToolButton {
  public:
    explicit TabMenuButton(QWidget* parent)
        : QToolButton(parent), hoverDelay_(this, [this](HoverDelay::Target) { update(); }) {
        const TitleBarColorScheme colors = defaultTitleBarColorScheme();
        setFocusPolicy(Qt::TabFocus);
        setProperty("notexHoverInset", kTitleBarNavigationHighlightMargin);
        setProperty("notexHighlightExtent", kTitleBarNavigationHighlightExtent);
        setProperty("notexHighlightTopMargin", kTitleBarNavigationHighlightMargin);
        setProperty("notexHoverRadius", kTitleBarNavigationHighlightRadius);
        setProperty("notexPointerHighlightRect",
                    QRectF(kTitleBarNavigationHighlightMargin, kTitleBarNavigationHighlightMargin,
                           kTitleBarNavigationHighlightExtent, kTitleBarNavigationHighlightExtent));
        setProperty("notexPointerHighlightRadius", kTitleBarNavigationHighlightRadius);
        setProperty("notexGlyphStrokeWidth", kTitleBarNavigationGlyphStrokeWidth);
        setProperty("arrowGlyphWidth", qRound(kTitleBarNavigationArrowLongHalfExtent * 2.0));
        setProperty("arrowGlyphHeight", qRound(kTitleBarNavigationArrowShortHalfExtent * 2.0));
        setProperty("notexChevronArrow", true);
        setProperty("notexBackgroundColor", colors.panelBackground);
        setProperty("notexHoverColor", colors.tabMenuHighlight);
        setProperty("notexGlyphColor", colors.tabMenuArrow);
        setProperty("notexGeometricallyCenteredGlyph", false);
        setProperty("notexVisualCenterX", kTitleBarTabMenuVisualCenterX);
        setMouseTracking(true);
        setAttribute(Qt::WA_Hover);
    }

  protected:
    bool event(QEvent* event) override {
        const QEvent::Type eventType = event->type();
        const bool handled = QToolButton::event(event);
        if (eventType == QEvent::Enter) {
            updateHoveredAt(static_cast<QEnterEvent*>(event)->position());
        } else if (eventType == QEvent::HoverMove) {
            updateHoveredAt(static_cast<QHoverEvent*>(event)->position());
        } else if (eventType == QEvent::MouseMove) {
            updateHoveredAt(static_cast<QMouseEvent*>(event)->position());
        } else if (eventType == QEvent::Leave) {
            updateHoveredFromGlobal(QCursor::pos());
        }
        return handled;
    }

    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::MouseMove) {
            updateHoveredFromGlobal(static_cast<QMouseEvent*>(event)->globalPosition());
        }
        return QToolButton::eventFilter(watched, event);
    }

    [[nodiscard]] bool hitButton(const QPoint& position) const override {
        return pointerHighlightContains(this, QPointF(position));
    }

    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event)

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const TitleBarColorScheme defaults = defaultTitleBarColorScheme();
        const QRectF buttonBounds(0.0, 0.0, width(), height());
        painter.fillRect(buttonBounds,
                         colorProperty(this, "notexBackgroundColor", defaults.panelBackground));
        const QRectF visualBounds(0.0, 0.0, kTitleBarHeight, kTitleBarHeight);
        const QRectF hoverBounds = centeredNavigationHighlightRect(visualBounds);
        if (hoverDelay_.active()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(colorProperty(this, "notexHoverColor", defaults.tabMenuHighlight));
            const qreal hoverRadius =
                radiusProperty(this, "notexHoverRadius", kTitleBarNavigationHighlightRadius);
            painter.drawRoundedRect(hoverBounds, hoverRadius, hoverRadius);
        }

        const QPalette::ColorGroup colorGroup = isEnabled() ? QPalette::Active : QPalette::Disabled;
        const QColor glyphColor =
            isEnabled() ? colorProperty(this, "notexGlyphColor", defaults.tabMenuArrow)
                        : palette().color(colorGroup, QPalette::WindowText);
        QPen pen(glyphColor, kTitleBarNavigationGlyphStrokeWidth, Qt::SolidLine, Qt::RoundCap,
                 Qt::RoundJoin);
        painter.setPen(pen);
        const QPointF center = hoverBounds.center();
        const QPointF points[] = {
            {center.x() - kTitleBarNavigationArrowLongHalfExtent,
             center.y() - kTitleBarNavigationArrowShortHalfExtent},
            {center.x(), center.y() + kTitleBarNavigationArrowShortHalfExtent},
            {center.x() + kTitleBarNavigationArrowLongHalfExtent,
             center.y() - kTitleBarNavigationArrowShortHalfExtent}};
        painter.drawPolyline(points, 3);
    }

  private:
    void updateHoveredFromGlobal(const QPointF& globalPosition) {
        hoverDelay_.setHovered(hitButton(mapFromGlobal(globalPosition.toPoint())));
    }

    void updateHoveredAt(const QPointF& localPosition) {
        hoverDelay_.setHovered(pointerHighlightContains(this, localPosition));
    }

    HoverDelay hoverDelay_;
};

class NewTabButton final : public QPushButton {
  public:
    explicit NewTabButton(QWidget* parent)
        : QPushButton(parent), hoverDelay_(this, [this](HoverDelay::Target) { update(); }) {
        const TitleBarColorScheme colors = defaultTitleBarColorScheme();
        setFocusPolicy(Qt::TabFocus);
        setProperty("notexGlyphHalfExtent", kNewTabGlyphHalfExtent);
        setProperty("notexGlyphStrokeWidth", kTitleBarNavigationGlyphStrokeWidth);
        setProperty("notexHighlightExtent", kTitleBarNavigationHighlightExtent);
        setProperty("notexHighlightTopMargin", kTitleBarNavigationHighlightMargin);
        setProperty("notexHoverRadius", kTitleBarNavigationHighlightRadius);
        setProperty("notexPointerHighlightExtent", kTitleBarNavigationHighlightExtent);
        setProperty("notexPointerHighlightRadius", kTitleBarNavigationHighlightRadius);
        setProperty("notexBackgroundColor", colors.panelBackground);
        setProperty("notexHoverColor", colors.newTabHighlight);
        setProperty("notexGlyphColor", colors.newTabGlyph);
        setProperty("notexRoundedHover", true);
        setProperty("notexGeometricallyCenteredGlyph", true);
        setMouseTracking(true);
        setAttribute(Qt::WA_Hover);
    }

  protected:
    bool event(QEvent* event) override {
        const QEvent::Type eventType = event->type();
        const bool handled = QPushButton::event(event);
        if (eventType == QEvent::Enter) {
            updateHovered(static_cast<QEnterEvent*>(event)->position());
        } else if (eventType == QEvent::HoverMove) {
            updateHovered(static_cast<QHoverEvent*>(event)->position());
        } else if (eventType == QEvent::MouseMove) {
            updateHovered(static_cast<QMouseEvent*>(event)->position());
        } else if (eventType == QEvent::Leave) {
            hoverDelay_.setHovered(false);
        }
        return handled;
    }

    [[nodiscard]] bool hitButton(const QPoint& position) const override {
        return pointerHighlightContains(this, QPointF(position));
    }

    void paintEvent(QPaintEvent* event) override {
        QPushButton::paintEvent(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const TitleBarColorScheme defaults = defaultTitleBarColorScheme();
        const QRectF buttonBounds(0.0, 0.0, width(), height());
        painter.fillRect(buttonBounds,
                         colorProperty(this, "notexBackgroundColor", defaults.panelBackground));
        const QRectF hoverBounds = centeredNavigationHighlightRect(buttonBounds);
        if (hoverDelay_.active()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(colorProperty(this, "notexHoverColor", defaults.newTabHighlight));
            const qreal hoverRadius =
                radiusProperty(this, "notexHoverRadius", kTitleBarNavigationHighlightRadius);
            painter.drawRoundedRect(hoverBounds, hoverRadius, hoverRadius);
        }
        const QPalette::ColorGroup colorGroup = isEnabled() ? QPalette::Active : QPalette::Disabled;
        const QColor glyphColor = isEnabled()
                                      ? colorProperty(this, "notexGlyphColor", defaults.newTabGlyph)
                                      : palette().color(colorGroup, QPalette::WindowText);
        painter.setPen(
            QPen(glyphColor, kTitleBarNavigationGlyphStrokeWidth, Qt::SolidLine, Qt::RoundCap));
        const QPointF center = hoverBounds.center();
        painter.drawLine(QPointF(center.x() - kNewTabGlyphHalfExtent, center.y()),
                         QPointF(center.x() + kNewTabGlyphHalfExtent, center.y()));
        painter.drawLine(QPointF(center.x(), center.y() - kNewTabGlyphHalfExtent),
                         QPointF(center.x(), center.y() + kNewTabGlyphHalfExtent));
    }

  private:
    void updateHovered(const QPointF& position) {
        hoverDelay_.setHovered(pointerHighlightContains(this, position));
    }

    HoverDelay hoverDelay_;
};

TitleBar::TitleBar(QWidget* parent) : QWidget(parent) {
    nativeToolTipTimer_.setSingleShot(true);
    connect(&nativeToolTipTimer_, &QTimer::timeout, this, [this] {
        QPushButton* button =
            nativeHoveredArea_ == WindowFrameArea::MinimizeButton   ? minimizeButton_
            : nativeHoveredArea_ == WindowFrameArea::MaximizeButton ? maximizeButton_
            : nativeHoveredArea_ == WindowFrameArea::CloseButton    ? closeButton_
                                                                    : nullptr;
        if (button && window()->isActiveWindow() && !button->isDown()) {
            QToolTip::showText(QCursor::pos(), button->toolTip(), button, button->rect());
        }
    });
    setFixedHeight(kTitleBarHeight);
    setObjectName(QStringLiteral("titleBar"));
    // Панель всегда полностью закрашивает себя в paintEvent().
    setAttribute(Qt::WA_OpaquePaintEvent);

    tabMenuButton_ = new TabMenuButton(this);
    tabMenuButton_->setObjectName(QStringLiteral("tabMenuButton"));
    tabMenuButton_->setToolTip(tr("Меню команд"));
    tabMenuButton_->setAccessibleName(tr("Меню команд"));
    tabMenuButton_->setFixedSize(kTitleBarTabMenuButtonWidth, kTitleBarHeight);

    commandMenu_ = new QMenu(tabMenuButton_);
    commandMenu_->setObjectName(QStringLiteral("titleCommandMenu"));
    setContextMenuCornerRadiusRoles(*commandMenu_, CornerRadiusRole::TabListMenu,
                                    CornerRadiusRole::TabListMenuItem);
    commandMenu_->setMouseTracking(true);
    commandMenu_->installEventFilter(tabMenuButton_);

    tabBar_ = new DocumentTabBar(this);
    tabBar_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);

    newTabButton_ = new NewTabButton(this);
    newTabButton_->setObjectName(QStringLiteral("newTabButton"));
    newTabButton_->setToolTip(tr("Новая вкладка (Ctrl+T)"));
    newTabButton_->setAccessibleName(tr("Новая вкладка"));
    newTabButton_->setFixedWidth(kTitleBarNewTabButtonWidth);
    newTabButton_->setFixedHeight(kTitleBarHeight);

    minimizeButton_ = new WindowControlButton(WindowButtonGlyph::Minimize, this);
    minimizeButton_->setObjectName(QStringLiteral("minimizeButton"));
    minimizeButton_->setToolTip(tr("Свернуть"));
    minimizeButton_->setAccessibleName(tr("Свернуть"));
    minimizeButton_->setFixedWidth(kWindowButtonWidth);
    minimizeButton_->setFixedHeight(kTitleBarHeight);

    maximizeButton_ = new WindowControlButton(WindowButtonGlyph::Maximize, this);
    maximizeButton_->setObjectName(QStringLiteral("maximizeButton"));
    maximizeButton_->setFixedWidth(kWindowButtonWidth);
    maximizeButton_->setFixedHeight(kTitleBarHeight);

    closeButton_ = new WindowControlButton(WindowButtonGlyph::Close, this);
    closeButton_->setObjectName(QStringLiteral("closeButton"));
    closeButton_->setToolTip(tr("Закрыть"));
    closeButton_->setAccessibleName(tr("Закрыть окно"));
    closeButton_->setFixedWidth(kWindowButtonWidth);
    closeButton_->setFixedHeight(kTitleBarHeight);

    dragArea_ = new QWidget(this);
    dragArea_->setObjectName(QStringLiteral("titleDragArea"));
    dragArea_->setMinimumWidth(kMinimumDragAreaWidth);
    dragArea_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    settingsHeader_ = new QWidget(this);
    settingsHeader_->setObjectName(QStringLiteral("settingsTitleControls"));
    settingsHeader_->setProperty("notexSettingsHeaderControl", true);
    settingsHeader_->hide();

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(tabMenuButton_);
    layout->addWidget(tabBar_);
    newTabGap_ = new QWidget(this);
    newTabGap_->setFixedWidth(kTitleBarNewTabButtonGap);
    layout->addWidget(newTabGap_);
    layout->addWidget(newTabButton_);
    layout->addWidget(dragArea_, 1);
    layout->addWidget(minimizeButton_, 0, Qt::AlignTop);
    layout->addWidget(maximizeButton_, 0, Qt::AlignTop);
    layout->addWidget(closeButton_, 0, Qt::AlignTop);
    settingsHeader_->raise();
    for (auto* button : {minimizeButton_, maximizeButton_, closeButton_})
        button->raise();

    tabStripAnimator_ = new TabStripAnimator(this, tabBar_, newTabButton_, dragArea_, this);

    connect(tabMenuButton_, &QToolButton::clicked, this, [this] {
        commandMenu_->popup(tabMenuButton_->mapToGlobal(QPoint(0, tabMenuButton_->height())));
    });
    connect(tabBar_, &DocumentTabBar::interactionStarted, tabStripAnimator_,
            &TabStripAnimator::cancel);
    connect(newTabButton_, &QPushButton::pressed, tabBar_, &DocumentTabBar::stopSmoothScroll);
    connect(newTabButton_, &QPushButton::clicked, this, &TitleBar::newTabRequested);
    connect(minimizeButton_, &QPushButton::clicked, this, &TitleBar::minimizeRequested);
    connect(maximizeButton_, &QPushButton::clicked, this, &TitleBar::maximizeRestoreRequested);
    connect(closeButton_, &QPushButton::clicked, this, &TitleBar::closeRequested);

    // Фильтр приложения уже получает события окна и заголовка настроек.
    qApp->installEventFilter(this);
    updateStyleSheet();
    applyColorScheme(commandBarHidden(*qApp) ? hiddenCommandBarColorScheme() : colorScheme());
    applyCornerRadiusSettings(*qApp);
    updateWindowControls();
    updateMaximizeButton();
}

DocumentTabBar* TitleBar::tabBar() const noexcept { return tabBar_; }

QMenu& TitleBar::commandMenu() const noexcept { return *commandMenu_; }

namespace {
constexpr auto kTitleColorsProperty = "titleBarColors";
constexpr auto kHiddenColorsProperty = "hiddenCommandBarColors";

TitleBarColorScheme darkTitleBarColors() {
    TitleBarColorScheme colors;
    colors.panelBackground = darkPalette::titleBar;
    colors.activeTabBackground = darkPalette::control;
    colors.inactiveTabBackground = darkPalette::titleBar;
    colors.inactiveTabHighlight = darkPalette::hover;
    colors.tabSeparator = darkPalette::border;
    colors.activeTabText = darkPalette::text;
    colors.inactiveTabText = darkPalette::secondaryText;
    colors.activeTabCloseGlyph = darkPalette::text;
    colors.inactiveTabCloseGlyph = darkPalette::secondaryText;
    colors.activeTabCloseHighlight = darkPalette::hover;
    colors.inactiveTabCloseHighlight = darkPalette::hover;
    colors.tabMenuArrow = darkPalette::text;
    colors.tabMenuHighlight = darkPalette::hover;
    colors.scrollArrow = darkPalette::text;
    colors.scrollArrowHighlight = darkPalette::hover;
    colors.newTabGlyph = darkPalette::text;
    colors.newTabHighlight = darkPalette::hover;
    colors.windowButtonGlyph = darkPalette::text;
    colors.windowButtonHighlight = darkPalette::hover;
    colors.closeWindowButtonHighlight = QColor(184, 28, 48);
    return colors;
}

QVariantMap colorSchemeValues(const TitleBarColorScheme& colors) {
    QVariantMap values;
    for (const auto& field : kTitleBarColorFields)
        values.insert(QLatin1String(field.key), colors.*field.value);
    return values;
}

QByteArray hiddenColorKey(const char* role) {
    return QByteArray(kHiddenColorsProperty) + '.' + role;
}
} // namespace

TitleBarColorScheme TitleBar::colorScheme(const ApplicationTheme theme) const {
    static const auto darkDefaults = colorSchemeValues(darkTitleBarColors());
    auto colors = defaultTitleBarColorScheme();
    const auto values = themeAppearanceValues(*this, kTitleColorsProperty, darkDefaults, theme);
    for (const auto& field : kTitleBarColorFields) {
        const auto color = values.value(QLatin1String(field.key)).value<QColor>();
        if (color.isValid())
            colors.*field.value = color;
    }
    return colors;
}

const TitleBarColorScheme& TitleBar::displayedColorScheme() const noexcept {
    return displayedColorScheme_;
}

TitleBarColorScheme TitleBar::hiddenCommandBarColorScheme() const {
    const auto scheme = colorScheme();
    const auto overrides = hiddenCommandBarColors();
    const bool dark = applicationTheme() == ApplicationTheme::Dark;
    TitleBarColorScheme colors = scheme;
    for (const auto& field : kTitleBarColorFields) {
        const auto color = overrides.value(QLatin1String(field.key)).value<QColor>();
        auto& target = colors.*field.value;
        const auto lighterChannel = [](int channel) { return qMin(channel + 10, 255); };
        target = color.isValid() ? color
                 : dark ? target
                        : QColor(lighterChannel(target.red()), lighterChannel(target.green()),
                                 lighterChannel(target.blue()), target.alpha());
    }
    const auto defaults = dark ? darkTitleBarColors() : defaultTitleBarColorScheme();
    if (!overrides.contains(QStringLiteral("panelBackground"))) {
        colors.panelBackground = dark ? defaults.panelBackground : QColor(242, 242, 242);
    }
    if (!overrides.contains(QStringLiteral("inactiveTabBackground")) &&
        (scheme.inactiveTabBackground == scheme.panelBackground ||
         scheme.inactiveTabBackground == defaults.inactiveTabBackground)) {
        colors.inactiveTabBackground = colors.panelBackground;
    }
    // Подложка редактора задаётся теми же RGB-каналами в QSS.
    colors.activeTabBackground =
        QColor::fromRgb(appearanceColor(*qApp, AppearanceColorRole::EditorBackground).rgb());
    return colors;
}

QVariantMap TitleBar::hiddenCommandBarColors(const ApplicationTheme theme) const {
    if (theme == ApplicationTheme::Light)
        return hiddenCommandBarColors_;
    QVariantMap values;
    const auto changes = darkThemeColorChanges(*this);
    for (const auto& field : kTitleBarColorFields) {
        const auto change = changes.value(QString::fromLatin1(hiddenColorKey(field.key))).toMap();
        if (!change.isEmpty())
            values.insert(QLatin1String(field.key), change.value(QStringLiteral("current")));
    }
    return values;
}

void TitleBar::setHiddenCommandBarColors(const QVariantMap& overrides) {
    QVariantMap validColors;
    for (const auto& field : kTitleBarColorFields) {
        if (field.value == &TitleBarColorScheme::activeTabBackground) {
            continue;
        }
        const auto key = QString::fromLatin1(field.key);
        const auto color = overrides.value(key).value<QColor>();
        if (color.isValid()) {
            validColors.insert(key, color);
        }
    }
    if (validColors == hiddenCommandBarColors()) {
        return;
    }
    if (applicationTheme() == ApplicationTheme::Dark) {
        const auto defaults = darkTitleBarColors();
        for (const auto& field : kTitleBarColorFields) {
            setThemeColor(*this, hiddenColorKey(field.key),
                          validColors.value(QLatin1String(field.key)).value<QColor>(),
                          defaults.*field.value);
        }
    } else {
        hiddenCommandBarColors_ = std::move(validColors);
    }
    refreshColorScheme();
    emit colorSettingsChanged();
}

QLineEdit* TitleBar::settingsSearchEdit() {
    if (settingsSearch_)
        return settingsSearch_;
    auto* settingsLayout = new QHBoxLayout(settingsHeader_);
    settingsLayout->setContentsMargins(0, 0, 0, kSettingsTitleBarHeight - kTitleBarHeight);
    settingsLayout->setSpacing(8);
    auto* back = new SettingsBackButton(settingsHeader_);
    back->setObjectName(QStringLiteral("settingsBackButton"));
    back->setAccessibleName(tr("Вернуться к документу"));
    back->setToolTip(tr("Вернуться к документу (Ctrl+W)"));
    auto* heading = new SettingsCaption(tr("Настройки"), settingsHeader_);
    heading->setObjectName(QStringLiteral("settingsHeading"));
    heading->setFixedHeight(kTitleBarHeight);
    settingsSearch_ = new SettingsLineEdit(settingsHeader_);
    settingsSearch_->setObjectName(QStringLiteral("settingsSearchEdit"));
    settingsSearch_->setPlaceholderText(tr("Поиск по всем настройкам"));
    settingsSearch_->setAccessibleName(tr("Поиск по настройкам"));
    settingsSearch_->setClearButtonEnabled(true);
    settingsSearch_->setFixedHeight(settingsAppearanceNumber(QStringLiteral("Поиск.height")));
    settingsSearch_->setMinimumWidth(0);
    settingsSearch_->setMaximumWidth(420);
    settingsSearch_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    settingsSearch_->setStyleSheet(QStringLiteral(
        "QLineEdit { background: white; color: palette(text); border: 1px solid #dcd5e7; "
        "border-radius: 7px; padding: 2px 7px; selection-background-color: #9c82ec; "
        "selection-color: white; } QLineEdit:focus { border-color: #9c82ec; }"));
    settingsLayout->addWidget(back);
    // Заголовок располагается по видимому краю выделения, а не по hit area стрелки.
    settingsLayout->addStretch();

    connect(back, &QPushButton::clicked, this, &TitleBar::settingsBackRequested);
    installSettingsAppearance(settingsHeader_);
    return settingsSearch_;
}

void TitleBar::applyCornerRadiusSettings(const QApplication& application) {
    const auto applyRadius = [&application](QWidget* button, const CornerRadiusRole role) {
        const qreal radius = cornerRadius(application, role);
        button->setProperty("notexHoverRadius", radius);
        button->setProperty("notexPointerHighlightRadius", radius);
        button->update();
    };
    applyRadius(tabMenuButton_, CornerRadiusRole::TabMenuButtonHighlight);
    applyRadius(newTabButton_, CornerRadiusRole::NewTabButtonHighlight);
    applyRadius(minimizeButton_, CornerRadiusRole::MinimizeButtonHighlight);
    applyRadius(maximizeButton_, CornerRadiusRole::MaximizeButtonHighlight);
    applyRadius(closeButton_, CornerRadiusRole::CloseButtonHighlight);
    tabBar_->applyCornerRadiusSettings(application);
    update();
}

void TitleBar::setColorScheme(const TitleBarColorScheme& colors) {
    static const auto darkDefaults = colorSchemeValues(darkTitleBarColors());
    setThemeAppearanceValues(*this, kTitleColorsProperty, colorSchemeValues(colors), darkDefaults);
    refreshColorScheme();
    emit colorSettingsChanged();
}

void TitleBar::restoreColors(const QVariantMap& light, const QVariantMap& hidden,
                             const QVariantMap& dark) {
    setProperty(kTitleColorsProperty, light);
    hiddenCommandBarColors_ = hidden;
    restoreDarkThemeColors(*this, dark);
    refreshColorScheme();
}

void TitleBar::refreshColorScheme() {
    const auto colors = commandBarHidden(*qApp) ? hiddenCommandBarColorScheme() : colorScheme();
    for (const auto& field : kTitleBarColorFields) {
        if (colors.*field.value != displayedColorScheme_.*field.value) {
            applyColorScheme(colors);
            return;
        }
    }
}

void TitleBar::applyColorScheme(const TitleBarColorScheme& colors) {
    if (tabStripAnimator_) {
        tabStripAnimator_->cancel();
    }
    displayedColorScheme_ = colors;

    setProperty("notexPanelBackgroundColor", colors.panelBackground);
    setProperty("notexActiveTabBackgroundColor", colors.activeTabBackground);
    setProperty("notexInactiveTabBackgroundColor", colors.inactiveTabBackground);
    setProperty("notexInactiveTabHighlightColor", colors.inactiveTabHighlight);
    setProperty("notexTabSeparatorColor", colors.tabSeparator);
    setProperty("notexActiveTabTextColor", colors.activeTabText);
    setProperty("notexInactiveTabTextColor", colors.inactiveTabText);
    setProperty("notexActiveTabCloseGlyphColor", colors.activeTabCloseGlyph);
    setProperty("notexInactiveTabCloseGlyphColor", colors.inactiveTabCloseGlyph);
    setProperty("notexActiveTabCloseHighlightColor", colors.activeTabCloseHighlight);
    setProperty("notexInactiveTabCloseHighlightColor", colors.inactiveTabCloseHighlight);
    setProperty("notexTabMenuArrowColor", colors.tabMenuArrow);
    setProperty("notexTabMenuHighlightColor", colors.tabMenuHighlight);
    setProperty("notexScrollArrowColor", colors.scrollArrow);
    setProperty("notexScrollArrowHighlightColor", colors.scrollArrowHighlight);
    setProperty("notexNewTabGlyphColor", colors.newTabGlyph);
    setProperty("notexNewTabHighlightColor", colors.newTabHighlight);
    setProperty("notexWindowButtonGlyphColor", colors.windowButtonGlyph);
    setProperty("notexWindowButtonHighlightColor", colors.windowButtonHighlight);
    setProperty("notexCloseWindowButtonHighlightColor", colors.closeWindowButtonHighlight);
    setProperty("notexCloseWindowButtonHighlightedGlyphColor",
                colors.closeWindowButtonHighlightedGlyph);

    tabMenuButton_->setProperty("notexBackgroundColor", colors.panelBackground);
    tabMenuButton_->setProperty("notexGlyphColor", colors.tabMenuArrow);
    tabMenuButton_->setProperty("notexHoverColor", colors.tabMenuHighlight);
    newTabButton_->setProperty("notexBackgroundColor", colors.panelBackground);
    newTabButton_->setProperty("notexGlyphColor", colors.newTabGlyph);
    newTabButton_->setProperty("notexHoverColor", colors.newTabHighlight);

    const auto applyWindowButtonColors = [&colors](QPushButton* button) {
        button->setProperty("notexBackgroundColor", colors.panelBackground);
        button->setProperty("notexGlyphColor", colors.windowButtonGlyph);
        button->setProperty("notexHoverColor", colors.windowButtonHighlight);
        button->setProperty("notexCloseHoverColor", colors.closeWindowButtonHighlight);
        button->setProperty("notexCloseHoverGlyphColor", colors.closeWindowButtonHighlightedGlyph);
        button->update();
    };
    applyWindowButtonColors(minimizeButton_);
    applyWindowButtonColors(maximizeButton_);
    applyWindowButtonColors(closeButton_);

    updateSurfaceColors();
    // Индивидуальная палитра вкладок не наследует фон всей панели.
    tabBar_->setTitleBarColorScheme(colors);
    tabMenuButton_->update();
    newTabButton_->update();
    update();
    emit colorSchemeChanged(displayedColorScheme_);
}

void TitleBar::updateStyleSheet() {
    // Структурный стиль устанавливается один раз: переполировка сбрасывает layout-шрифт вкладок.
    setStyleSheet(QStringLiteral(
        "#titleBar { border: none; }"
        "#titleBar QPushButton { border: none; background: transparent; min-height: 36px; }"
        // AlignTop использует size hint; общий min-height иначе сжимает кнопки до 36 px.
        "#titleBar QPushButton[notexWindowControl=\"true\"] { min-height: 40px; max-height: 40px; }"
        "#tabMenuButton { border: none; background: transparent; }"
        "#tabCloseButton { border: none; background: transparent; }"));
}

QColor TitleBar::displayedBackgroundColor() const {
    return settingsHeader_->isHidden()
               ? displayedColorScheme_.panelBackground
               : appearanceColor(*qApp, AppearanceColorRole::SettingsTitleBarBackground);
}

void TitleBar::updateSurfaceColors() {
    const QColor background = displayedBackgroundColor();
    QPalette titlePalette = palette();
    titlePalette.setColor(QPalette::Window, background);
    setPalette(titlePalette);
    setAttribute(Qt::WA_OpaquePaintEvent, background.alpha() == 255);
    for (auto* button : {minimizeButton_, maximizeButton_, closeButton_}) {
        button->setProperty("notexBackgroundColor", background);
        button->update();
    }
    const bool custom = !settingsHeader_->isHidden() &&
                        settingsAppearanceToggle(QStringLiteral("Кнопки окна.override"));
    for (auto* button : {minimizeButton_, maximizeButton_, closeButton_}) {
        button->setProperty("notexSettingsHoverDisabled",
                            !settingsHeader_->isHidden() &&
                                !settingsAppearanceHoverEnabled(QStringLiteral("Кнопки окна")));
        button->setProperty("notexGlyphColor",
                            custom ? settingsAppearanceColor(QStringLiteral("Кнопки окна.glyph"))
                                   : displayedColorScheme_.windowButtonGlyph);
        button->setProperty("notexHoverColor",
                            custom ? settingsAppearanceColor(QStringLiteral("Кнопки окна.hover"))
                                   : displayedColorScheme_.windowButtonHighlight);
        button->setProperty("notexCloseHoverColor",
                            custom
                                ? settingsAppearanceColor(QStringLiteral("Кнопки окна.closeHover"))
                                : displayedColorScheme_.closeWindowButtonHighlight);
        button->setProperty("notexCloseHoverGlyphColor",
                            custom
                                ? settingsAppearanceColor(QStringLiteral("Кнопки окна.closeGlyph"))
                                : displayedColorScheme_.closeWindowButtonHighlightedGlyph);
    }
    update();
}

void TitleBar::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    QPainter painter(this);
    painter.fillRect(rect(), displayedBackgroundColor());
    // Тень принадлежит контуру поля, а не тексту и кресту внутри него.
    // Рисуем её симметричными кольцами в свободной области заголовка.
    if (settingsSearch_ && settingsSearch_->isVisible())
        drawSettingsAppearanceShadow(painter, settingsSearch_->geometry(),
                                     settingsAppearanceNumber(QStringLiteral("Поиск.radius")),
                                     QStringLiteral("Поиск"));
}

bool TitleBar::event(QEvent* event) {
    const auto type = event->type();
    const bool handled = QWidget::event(event);
    // QSS может сбросить этот флаг при polish(); фон рисует сама панель.
    if ((type == QEvent::Polish || type == QEvent::StyleChange || type == QEvent::PaletteChange) &&
        settingsHeader_)
        setAttribute(Qt::WA_OpaquePaintEvent, displayedBackgroundColor().alpha() == 255);
    return handled;
}

void TitleBar::setDocumentNavigationVisible(bool visible) {
    if (!visible)
        (void)settingsSearchEdit();
    if (tabStripAnimator_)
        tabStripAnimator_->cancel();
    tabBar_->stopSmoothScroll();
    tabBar_->setVisible(visible);
    newTabButton_->setVisible(visible);
    newTabGap_->setVisible(visible);
    tabMenuButton_->setVisible(visible);
    settingsHeader_->setVisible(!visible);
    setFixedHeight(visible ? kTitleBarHeight : kSettingsTitleBarHeight);
    positionSettingsControls();
    updateSurfaceColors();
    updateGeometry();
}

void TitleBar::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    positionSettingsControls();
}

void TitleBar::scheduleSettingsLayout() {
    if (settingsLayoutPending_)
        return;
    settingsLayoutPending_ = true;
    QTimer::singleShot(0, this, [this] {
        settingsLayoutPending_ = false;
        positionSettingsControls();
    });
}

void TitleBar::positionSettingsControls() {
    if (!settingsHeader_ || !settingsSearch_ || settingsHeader_->isHidden())
        return;
    if (layout())
        layout()->activate();
    settingsHeader_->setGeometry(rect());
    settingsHeader_->layout()->activate();
    auto* caption = settingsHeader_->findChild<QLabel*>(QStringLiteral("settingsHeading"));
    auto* back = settingsHeader_->findChild<QPushButton*>(QStringLiteral("settingsBackButton"));
    const int inset = qMin(back->width() / 3,
                           settingsAppearanceNumber(QStringLiteral("Стрелка возврата.paddingX")));
    caption->setGeometry(back->geometry().right() + 1 - inset + kSettingsCaptionGap, 0,
                         qMax(caption->minimumWidth(), caption->sizeHint().width()),
                         kTitleBarHeight);
    const int leftLimit = caption->geometry().right() + 1 + 8;
    const int rightLimit = minimizeButton_->isVisible() ? minimizeButton_->x() - 8 : width();
    // Симметричное сжатие сохраняет центр всей панели и не сдвигает соседей.
    const int room = qMax(0, qMin(width() - 2 * leftLimit, 2 * rightLimit - width()));
    int searchWidth = qMin(settingsSearch_->maximumWidth(), room);
    if ((width() - searchWidth) % 2 != 0 && searchWidth > 0)
        --searchWidth;
    const int searchHeight = settingsAppearanceNumber(QStringLiteral("Поиск.height"));
    settingsSearch_->setGeometry((width() - searchWidth) / 2, (height() - searchHeight) / 2,
                                 searchWidth, searchHeight);
    const QFontMetrics placeholder(settingsAppearanceFont(QStringLiteral("Подсказка поиска")),
                                   settingsSearch_);
    // Поле оставляет справа место для кнопки очистки и при пустом запросе.
    const int textWidth =
        searchWidth - 2 * settingsAppearanceNumber(QStringLiteral("Поиск.paddingX")) - 28;
    const auto full = tr("Поиск по всем настройкам");
    const auto compact = tr("Поиск настроек");
    const auto shortHint = tr("Поиск");
    const auto current = settingsSearch_->placeholderText();
    if (current != full && current != compact && current != shortHint)
        return;
    if (placeholder.horizontalAdvance(full) <= textWidth)
        settingsSearch_->setPlaceholderText(full);
    else if (placeholder.horizontalAdvance(compact) <= textWidth)
        settingsSearch_->setPlaceholderText(compact);
    else
        settingsSearch_->setPlaceholderText(shortHint);
}

void TitleBar::prepareTabTransition() { tabStripAnimator_->prepare(); }

void TitleBar::animateTabInsertion(const int insertedIndex) {
    tabStripAnimator_->animateInsertion(insertedIndex);
}

void TitleBar::animateTabRemoval(const int removedIndex) {
    tabStripAnimator_->animateRemoval(removedIndex);
}

bool TitleBar::isOverflowingInsertionActive() const noexcept {
    return tabStripAnimator_->isOverflowingInsertionActive();
}

QPainterPath TitleBar::tabShadowExclusion() const {
    return tabStripAnimator_->tabShadowExclusion();
}

int TitleBar::tabInsertionIndex(const QPoint globalPosition) const {
    const QPoint local = mapFromGlobal(globalPosition);
    if (!tabBar_->isVisible() || !rect().contains(local) || local.x() < tabBar_->x() ||
        local.x() >= minimizeButton_->x()) {
        return -1;
    }
    const int x = local.x() - tabBar_->x();
    if (x >= tabBar_->width()) {
        return tabBar_->count();
    }
    const bool overPinned = x < tabBar_->fixedPinnedTabsArea().width();
    const int boundary = tabBar_->pinnedTabCount();
    const int end = overPinned ? boundary : tabBar_->count();
    for (int i = overPinned ? 0 : boundary; i < end; ++i) {
        if (x < tabBar_->tabDisplayRect(i).center().x()) {
            return i;
        }
    }
    return end;
}

WindowFrameArea TitleBar::frameAreaAt(const QPoint& windowPosition) const {
    // Вкладки остаются интерактивными, но весь экран не имеет зон перемещения окна.
    if (window()->isFullScreen()) {
        return WindowFrameArea::Client;
    }
    const auto containsWindowPosition = [this, &windowPosition](const QWidget* widget) {
        return widget && widget->isVisible() &&
               widget->rect().contains(widget->mapFrom(window(), windowPosition));
    };
    const auto highlightContainsWindowPosition = [this, &windowPosition](const QWidget* widget) {
        return widget && widget->isVisible() &&
               pointerHighlightContains(widget, QPointF(widget->mapFrom(window(), windowPosition)));
    };

    if (highlightContainsWindowPosition(minimizeButton_)) {
        return WindowFrameArea::MinimizeButton;
    }
    if (highlightContainsWindowPosition(maximizeButton_)) {
        return WindowFrameArea::MaximizeButton;
    }
    if (highlightContainsWindowPosition(closeButton_)) {
        return WindowFrameArea::CloseButton;
    }
    if (settingsHeader_->isVisible()) {
        if (containsWindowPosition(settingsSearch_) ||
            containsWindowPosition(
                settingsHeader_->findChild<QPushButton*>(QStringLiteral("settingsBackButton"))))
            return WindowFrameArea::Client;
        if (containsWindowPosition(settingsHeader_))
            return WindowFrameArea::Caption;
    }
    if (containsWindowPosition(dragArea_)) {
        return WindowFrameArea::Caption;
    }
    if (settingsHeader_->isVisible() && containsWindowPosition(settingsHeader_->findChild<QLabel*>(
                                            QStringLiteral("settingsHeading")))) {
        return WindowFrameArea::Caption;
    }
    return WindowFrameArea::Client;
}

void TitleBar::setNativeHoveredArea(const WindowFrameArea area) {
    if (nativeHoveredArea_ == area) {
        return;
    }
    nativeToolTipTimer_.stop();
    QToolTip::hideText();
    nativeHoveredArea_ = area;
    if (area == WindowFrameArea::MinimizeButton || area == WindowFrameArea::MaximizeButton ||
        area == WindowFrameArea::CloseButton) {
        nativeToolTipTimer_.start(
            style()->styleHint(QStyle::SH_ToolTip_WakeUpDelay, nullptr, this));
    }
    updateNativeButtonStyle(minimizeButton_, area == WindowFrameArea::MinimizeButton);
    updateNativeButtonStyle(maximizeButton_, area == WindowFrameArea::MaximizeButton);
    updateNativeButtonStyle(closeButton_, area == WindowFrameArea::CloseButton);
}

void TitleBar::setNativePressedArea(const WindowFrameArea area) {
    if (nativePressedArea_ == area) {
        return;
    }
    nativePressedArea_ = area;
    if (area != WindowFrameArea::Client) {
        nativeToolTipTimer_.stop();
        QToolTip::hideText();
    }
    const auto updatePressedProperty = [area](QPushButton* button, const WindowFrameArea role) {
        if (button->property("nativePressed").toBool() == (area == role))
            return;
        button->setProperty("nativePressed", area == role);
        button->update();
    };
    updatePressedProperty(minimizeButton_, WindowFrameArea::MinimizeButton);
    updatePressedProperty(maximizeButton_, WindowFrameArea::MaximizeButton);
    updatePressedProperty(closeButton_, WindowFrameArea::CloseButton);
}

bool TitleBar::eventFilter(QObject* watched, QEvent* event) {
    if (watched == settingsHeader_ &&
        (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Show ||
         event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange))
        scheduleSettingsLayout();
    if (watched == qApp &&
        (event->type() == applicationThemeChangeEvent() ||
         (event->type() == QEvent::DynamicPropertyChange &&
          isSettingsAppearanceProperty(
              static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName())))) {
        updateSurfaceColors();
        settingsHeader_->update();
        scheduleSettingsLayout();
    }
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
        static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() ==
            appearanceColorSettingId(AppearanceColorRole::SettingsTitleBarBackground).toUtf8()) {
        updateSurfaceColors();
    }
    if (event->type() == QEvent::MouseMove || event->type() == QEvent::Enter) {
        auto* widget = qobject_cast<QWidget*>(watched);
        if (widget && widget->window() == window()) {
            // После Snap Qt может прислать движение сразу ребёнку редактора, минуя окно.
            const QPoint position = QCursor::pos();
            if (nativeHoveredArea_ != WindowFrameArea::Client &&
                frameAreaAt(window()->mapFromGlobal(position)) != nativeHoveredArea_) {
                setNativeHoveredArea(WindowFrameArea::Client);
            }
            for (QPushButton* button : {minimizeButton_, maximizeButton_, closeButton_}) {
                static_cast<WindowControlButton*>(button)->clearPointerHoverIfOutside(position);
            }
        }
    }
    if (watched == window()) {
        if (event->type() == QEvent::WindowStateChange) {
            setNativeHoveredArea(WindowFrameArea::Client);
            setNativePressedArea(WindowFrameArea::Client);
            tabStripAnimator_->cancel();
            updateWindowControls();
            scheduleNativeHoverSynchronization();
            updateMaximizeButton();
            QTimer::singleShot(0, this, &TitleBar::updateMaximizeButton);
        } else if (event->type() == QEvent::Resize) {
            setNativeHoveredArea(WindowFrameArea::Client);
            scheduleNativeHoverSynchronization();
            // Снимок анимации содержит старую геометрию и не должен перекрывать новую раскладку.
            tabStripAnimator_->cancel();
            updateMaximizeButton();
        } else if (event->type() == QEvent::Move) {
            setNativeHoveredArea(WindowFrameArea::Client);
            scheduleNativeHoverSynchronization();
            updateMaximizeButton();
        } else if (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::Hide) {
            setNativeHoveredArea(WindowFrameArea::Client);
            setNativePressedArea(WindowFrameArea::Client);
        }
    }
    return QWidget::eventFilter(watched, event);
}

void TitleBar::scheduleNativeHoverSynchronization() {
    if (nativeHoverSynchronizationPending_) {
        return;
    }
    nativeHoverSynchronizationPending_ = true;
    QTimer::singleShot(0, this, [this] {
        nativeHoverSynchronizationPending_ = false;
        synchronizeNativeHoverWithCursor();
    });
}

void TitleBar::synchronizeNativeHoverWithCursor() {
    QWidget* topLevel = window();
    const QPoint globalPosition = QCursor::pos();
    QWidget* pointerWidget = QApplication::widgetAt(globalPosition);
    if (!topLevel->isActiveWindow() || !pointerWidget ||
        (pointerWidget != topLevel && !topLevel->isAncestorOf(pointerWidget))) {
        setNativeHoveredArea(WindowFrameArea::Client);
        return;
    }
    setNativeHoveredArea(frameAreaAt(topLevel->mapFromGlobal(globalPosition)));
}

void TitleBar::updateWindowControls() {
    const bool visible = !window()->isFullScreen();
    for (QPushButton* button : {minimizeButton_, maximizeButton_, closeButton_}) {
        button->setVisible(visible);
    }
}

void TitleBar::updateMaximizeButton() {
    const bool maximized = window()->isMaximized();
    if (maximizePresentationInitialized_ && maximizePresentation_ == maximized) {
        return;
    }
    maximizePresentationInitialized_ = true;
    maximizePresentation_ = maximized;
    maximizeButton_->setProperty("maximizedGlyph", maximized);
    maximizeButton_->update();
    maximizeButton_->setToolTip(maximized ? tr("Восстановить") : tr("Развернуть"));
    maximizeButton_->setAccessibleName(maximizeButton_->toolTip());
}

void TitleBar::updateNativeButtonStyle(QPushButton* button, const bool hovered) {
    if (button->property("nativeHover").toBool() == hovered)
        return;
    button->setProperty("nativeHover", hovered);
    button->update();
}

} // namespace notex::ui
