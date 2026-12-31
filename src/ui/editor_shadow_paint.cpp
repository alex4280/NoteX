#include "ui/editor_shadow_paint.h"

#include <QPainter>
#include <QPainterPath>

namespace notex::ui {
namespace {

[[nodiscard]] QColor shadowColorAtDepth(const EditorShadowSettings& settings, const int depth) {
    QColor color = settings.color;
    color.setAlphaF(settings.color.alphaF() * settings.intensity / 100.0 *
                    (settings.width - depth + 1) / settings.width);
    return color;
}

} // namespace

void paintEditorShadow(QPainter& painter, const QRectF& editorRect, const qreal radius,
                       const EditorShadowSettings& settings) {
    if (!settings.enabled || settings.intensity <= 0 || settings.color.alpha() <= 0 ||
        editorRect.isEmpty()) {
        return;
    }

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    for (int depth = settings.width; depth >= 1; --depth) {
        const qreal outer = static_cast<qreal>(depth);
        const qreal inner = outer - 1.0;
        QPainterPath ring;
        ring.setFillRule(Qt::OddEvenFill);
        ring.addRoundedRect(editorRect.adjusted(-outer, -outer, outer, outer), radius + outer,
                            radius + outer);
        ring.addRoundedRect(editorRect.adjusted(-inner, -inner, inner, inner), radius + inner,
                            radius + inner);
        painter.fillPath(ring, shadowColorAtDepth(settings, depth));
    }
    painter.restore();
}

} // namespace notex::ui
