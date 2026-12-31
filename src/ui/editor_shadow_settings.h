#pragma once

#include "ui/application_palette.h"

class QApplication;
class QByteArray;

namespace notex::ui {

// Настройки тени по краю текстового поля, общие для окон текущего запуска.
struct EditorShadowSettings final {
    bool enabled = true;
    int width = 6;
    QColor color{0, 0, 0};
    int intensity = 4;
};

[[nodiscard]] EditorShadowSettings
editorShadowSettings(const QApplication& application, ApplicationTheme theme = applicationTheme());
void setEditorShadowEnabled(QApplication& application, bool enabled);
void setEditorShadowWidth(QApplication& application, int width);
void setEditorShadowColor(QApplication& application, const QColor& color);
void setEditorShadowIntensity(QApplication& application, int intensity);
[[nodiscard]] bool isEditorShadowProperty(const QByteArray& propertyName);

} // namespace notex::ui
