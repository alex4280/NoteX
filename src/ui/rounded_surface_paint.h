#pragma once

#include <QColor>
#include <QPointF>
#include <QRectF>

class QPainter;
class QPainterPath;

namespace notex::ui {

// Та же привязанная к пикселям граница для заливки и отсечения содержимого.
QPainterPath roundedFillPath(const QPainter& painter, const QRectF& bounds, qreal radius,
                             const QPointF& pixelOrigin = {});

void paintRoundedFill(QPainter& painter, const QRectF& bounds, qreal radius, const QColor& color,
                      const QPointF& pixelOrigin = {});

// Рамка целиком внутри bounds: один замкнутый контур с одинаковой толщиной.
void paintRoundedBorder(QPainter& painter, const QRectF& bounds, qreal radius, qreal width,
                        const QColor& color, const QPointF& pixelOrigin = {});
// Непересекающиеся кольца сохраняют одинаковую плотность тени вдоль скругления.
void paintRoundedShadow(QPainter& painter, const QRectF& bounds, qreal radius, int extent,
                        int intensity, const QColor& color, const QPointF& pixelOrigin = {});

} // namespace notex::ui
