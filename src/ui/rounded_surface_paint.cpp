#include "ui/rounded_surface_paint.h"

#include <QPainter>
#include <QPainterPath>

namespace notex::ui {
namespace {
QRectF alignedBounds(const QPainter& painter, const QRectF& bounds, const QPointF& origin) {
    const qreal dpr = painter.device()->devicePixelRatioF();
    const auto snap = [dpr](qreal value, qreal offset) {
        return qRound((value + offset) * dpr) / dpr - offset;
    };
    return QRectF(QPointF(snap(bounds.left(), origin.x()), snap(bounds.top(), origin.y())),
                  QPointF(snap(bounds.right(), origin.x()), snap(bounds.bottom(), origin.y())));
}
QPainterPath ring(const QRectF& outer, qreal radius, qreal width) {
    radius = qBound(0.0, radius, qMin(outer.width(), outer.height()) / 2.0);
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    path.addRoundedRect(outer, radius, radius);
    const auto inner = outer.adjusted(width, width, -width, -width);
    if (!inner.isEmpty())
        path.addRoundedRect(inner, qMax(0.0, radius - width), qMax(0.0, radius - width));
    return path;
}
} // namespace

QPainterPath roundedFillPath(const QPainter& painter, const QRectF& bounds, qreal radius,
                             const QPointF& pixelOrigin) {
    const auto area = alignedBounds(painter, bounds, pixelOrigin);
    const qreal dpr = painter.device()->devicePixelRatioF();
    radius = qBound(0.0, qRound(radius * dpr) / dpr, qMin(area.width(), area.height()) / 2.0);
    QPainterPath path;
    path.addRoundedRect(area, radius, radius);
    return path;
}

void paintRoundedFill(QPainter& painter, const QRectF& bounds, qreal radius, const QColor& color,
                      const QPointF& pixelOrigin) {
    if (color.alpha() == 0 || bounds.isEmpty())
        return;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillPath(roundedFillPath(painter, bounds, radius, pixelOrigin), color);
    painter.restore();
}

void paintRoundedBorder(QPainter& painter, const QRectF& bounds, qreal radius, qreal width,
                        const QColor& color, const QPointF& pixelOrigin) {
    if (width <= 0 || color.alpha() == 0 || bounds.isEmpty())
        return;
    const qreal dpr = painter.device()->devicePixelRatioF();
    const qreal stroke = qMax(1, qRound(width * dpr)) / dpr;
    const qreal roundedRadius = qMax(0, qRound(radius * dpr)) / dpr;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillPath(ring(alignedBounds(painter, bounds, pixelOrigin), roundedRadius, stroke),
                     color);
    painter.restore();
}

void paintRoundedShadow(QPainter& painter, const QRectF& bounds, qreal radius, int extent,
                        int intensity, const QColor& color, const QPointF& pixelOrigin) {
    if (extent <= 0 || intensity <= 0 || color.alpha() == 0 || bounds.isEmpty())
        return;
    const qreal dpr = painter.device()->devicePixelRatioF();
    const int layers = qMax(1, qRound(extent * dpr));
    const qreal step = 1 / dpr;
    const auto aligned = alignedBounds(painter, bounds, pixelOrigin);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    for (int layer = layers; layer > 0; --layer) {
        const qreal spread = layer * step;
        QColor shade = color;
        shade.setAlphaF(color.alphaF() * qBound(0, intensity, 100) / 100.0 * (layers - layer + 1) /
                        layers);
        painter.fillPath(
            ring(aligned.adjusted(-spread, -spread, spread, spread), radius + spread, step), shade);
    }
    painter.restore();
}

} // namespace notex::ui
