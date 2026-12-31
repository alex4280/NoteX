#pragma once

#include "ui/application_palette.h"

class QApplication;
class QByteArray;
class QString;

namespace notex::ui {

// Цвета поверхностей и выделений, общие для всех окон текущего запуска NoteX.
enum class AppearanceColorRole {
    CommandBarBackground,
    CommandBarHighlight,
    CommandBarSeparator,
    StatusBarBackground,
    StatusBarHighlight,
    EditorBackground,
    EditorCurrentLine,
    EditorSelection,
    EditorCaret,
    EditorScrollBarHandle,
    EditorScrollBarHandleHover,
    EditorScrollBarArrow,
    EditorScrollBarTrack,
    CommandOverflowHighlight,
    CommandOverflowArrow,
    SettingsBackground,
    SettingsTitleBarBackground,
    Count,
};

[[nodiscard]] bool isValidAppearanceColorRole(int value) noexcept;
// Стабильный ключ настройки для отчёта об изменениях.
[[nodiscard]] QString appearanceColorSettingId(AppearanceColorRole role);
[[nodiscard]] QColor appearanceColor(const QApplication& application, AppearanceColorRole role,
                                     ApplicationTheme theme = applicationTheme());
[[nodiscard]] QColor defaultAppearanceColor(AppearanceColorRole role, ApplicationTheme theme);
void setAppearanceColor(QApplication& application, AppearanceColorRole role, const QColor& color);
[[nodiscard]] bool isAppearanceColorProperty(const QByteArray& propertyName);
// Для свойств, не связанных с цветом, возвращает Count.
[[nodiscard]] AppearanceColorRole appearanceColorRole(const QByteArray& propertyName);

} // namespace notex::ui
