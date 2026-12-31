#include "ui/platform/window_button_visual_style.h"

#include "ui/title_bar_colors.h"

namespace notex::ui {

WindowButtonVisualStyle windowButtonVisualStyle(const QPalette& palette) {
    WindowButtonVisualStyle result;
    result.hoverInset = 3.0;
    result.hoverRadius = 10.0;
    result.hoverColor = titleBarHoverColor();
    result.pressedColor = palette.color(QPalette::Mid);
    result.closeHoverColor = QColor(QStringLiteral("#e81123"));
    result.closePressedColor = QColor(QStringLiteral("#c50f1f"));
    result.iconSize = QSize(12, 12);
#ifdef Q_OS_WIN
    result.profileName = QStringLiteral("windows");
#else
    result.profileName = QStringLiteral("linux-qt");
#endif
    result.glyphProvider = QStringLiteral("notex-vector-paths");
    return result;
}

} // namespace notex::ui
