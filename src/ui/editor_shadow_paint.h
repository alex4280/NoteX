#pragma once

#include "ui/editor_shadow_settings.h"

#include <QRectF>

class QPainter;

namespace notex::ui {

// Рисует внешнюю тень сверху и снизу вокруг скруглённых углов редактора.
void paintEditorShadow(QPainter& painter, const QRectF& editorRect, qreal radius,
                       const EditorShadowSettings& settings);

} // namespace notex::ui
