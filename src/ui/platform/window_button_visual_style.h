#pragma once

#include <QColor>
#include <QPalette>
#include <QRectF>
#include <QSize>
#include <QString>

class QPainter;
class QWidget;

namespace notex::ui {

enum class WindowButtonGlyph { Minimize, Maximize, Restore, Close };

// Профиль управляет подсветкой и размером собственного векторного контура NoteX.
struct WindowButtonVisualStyle {
    qreal hoverInset = 0.0;
    qreal hoverRadius = 0.0;
    QColor hoverColor;
    QColor pressedColor;
    QColor closeHoverColor;
    QColor closePressedColor;
    QSize iconSize;
    qreal glyphStrokeWidth = 1.5;
    qreal glyphCornerRadius = 1.5;
    qreal restoreLayerGap = 0.75;
    QString profileName;
    QString glyphProvider;
};

[[nodiscard]] WindowButtonVisualStyle windowButtonVisualStyle(const QPalette& palette);
void paintWindowButtonGlyph(QPainter& painter, const QRectF& buttonRect, WindowButtonGlyph glyph,
                            const WindowButtonVisualStyle& visualStyle, const QPalette& palette,
                            bool hovered, bool pressed, bool enabled, const QWidget* widget);

} // namespace notex::ui
