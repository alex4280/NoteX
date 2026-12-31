#include "ui/platform/window_button_visual_style.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace notex::ui {

namespace {

constexpr qreal kDesignExtent = 14.0;
constexpr qreal kMinimizeHalfExtent = 6.0;
constexpr qreal kMaximizeHalfExtent = 6.25;
constexpr qreal kRestoreWindowExtent = 10.5;
constexpr qreal kRestoreWindowOffset = 3.5;
constexpr qreal kCloseHalfExtent = 6.0;

QPen glyphPen(const QColor& color, const WindowButtonVisualStyle& visualStyle) {
    return QPen(color, visualStyle.glyphStrokeWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
}

QPainterPath glyphPath(const WindowButtonGlyph glyph,
                       const WindowButtonVisualStyle& visualStyle) {
    QPainterPath path;
    switch (glyph) {
    case WindowButtonGlyph::Minimize:
        path.moveTo(-kMinimizeHalfExtent, 0.0);
        path.lineTo(kMinimizeHalfExtent, 0.0);
        break;
    case WindowButtonGlyph::Maximize:
        path.addRoundedRect(QRectF(-kMaximizeHalfExtent, -kMaximizeHalfExtent,
                                   kMaximizeHalfExtent * 2.0, kMaximizeHalfExtent * 2.0),
                            visualStyle.glyphCornerRadius, visualStyle.glyphCornerRadius);
        break;
    case WindowButtonGlyph::Restore:
        break;
    case WindowButtonGlyph::Close:
        path.moveTo(-kCloseHalfExtent, -kCloseHalfExtent);
        path.lineTo(kCloseHalfExtent, kCloseHalfExtent);
        path.moveTo(kCloseHalfExtent, -kCloseHalfExtent);
        path.lineTo(-kCloseHalfExtent, kCloseHalfExtent);
        break;
    }
    return path;
}

void paintRestoreGlyph(QPainter& painter, const WindowButtonVisualStyle& visualStyle,
                       const QColor& glyphColor, const QColor& backgroundColor) {
    const QRectF frontWindow(-kDesignExtent / 2.0, -kDesignExtent / 4.0,
                             kRestoreWindowExtent, kRestoreWindowExtent);
    const QRectF backWindow(frontWindow.translated(kRestoreWindowOffset, -kRestoreWindowOffset));

    painter.setBrush(Qt::NoBrush);
    painter.setPen(glyphPen(glyphColor, visualStyle));
    painter.drawRoundedRect(backWindow, visualStyle.glyphCornerRadius,
                            visualStyle.glyphCornerRadius);

    // Цвет фона сначала закрывает пересечение слоёв, а широкий контур оставляет между ними
    // равномерный светлый зазор, как у значка восстановления Telegram.
    painter.setBrush(backgroundColor);
    painter.setPen(QPen(backgroundColor,
                        visualStyle.glyphStrokeWidth + visualStyle.restoreLayerGap * 2.0,
                        Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawRoundedRect(frontWindow, visualStyle.glyphCornerRadius,
                            visualStyle.glyphCornerRadius);

    painter.setBrush(Qt::NoBrush);
    painter.setPen(glyphPen(glyphColor, visualStyle));
    painter.drawRoundedRect(frontWindow, visualStyle.glyphCornerRadius,
                            visualStyle.glyphCornerRadius);
}

} // namespace

void paintWindowButtonGlyph(QPainter& painter, const QRectF& buttonRect,
                            const WindowButtonGlyph glyph,
                            const WindowButtonVisualStyle& visualStyle, const QPalette& palette,
                            const bool hovered, const bool pressed, const bool enabled,
                            const QWidget* widget) {
    Q_UNUSED(widget)

    const qreal availableWidth = std::min<qreal>(visualStyle.iconSize.width(), buttonRect.width());
    const qreal availableHeight =
        std::min<qreal>(visualStyle.iconSize.height(), buttonRect.height());
    const qreal scale = std::min(availableWidth, availableHeight) / kDesignExtent;
    if (scale <= 0.0) {
        return;
    }

    const QPalette::ColorGroup colorGroup = enabled ? QPalette::Active : QPalette::Disabled;
    const QPalette::ColorRole colorRole = glyph == WindowButtonGlyph::Close && (hovered || pressed)
                                              ? QPalette::HighlightedText
                                              : QPalette::WindowText;
    const QColor glyphColor = palette.color(colorGroup, colorRole);
    QColor backgroundColor = palette.color(colorGroup, QPalette::Window);
    if (pressed) {
        backgroundColor = glyph == WindowButtonGlyph::Close ? visualStyle.closePressedColor
                                                             : visualStyle.pressedColor;
    } else if (hovered) {
        backgroundColor = glyph == WindowButtonGlyph::Close ? visualStyle.closeHoverColor
                                                             : visualStyle.hoverColor;
    }

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(buttonRect.center());
    painter.scale(scale, scale);
    if (glyph == WindowButtonGlyph::Restore) {
        paintRestoreGlyph(painter, visualStyle, glyphColor, backgroundColor);
    } else {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(glyphPen(glyphColor, visualStyle));
        painter.drawPath(glyphPath(glyph, visualStyle));
    }
    painter.restore();
}

} // namespace notex::ui
