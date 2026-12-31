#include "ui/appearance_color_settings.h"

#include <QApplication>
#include <QByteArray>

#include <algorithm>
#include <array>

namespace notex::ui {
namespace {

struct ColorDefinition final {
    const char* propertyName;
    const char* defaultColor;
};

constexpr std::array<ColorDefinition, static_cast<int>(AppearanceColorRole::Count)> kDefinitions{{
    {"notexCommandBarBackgroundColor", "#f4f4f5"},
    {"notexCommandBarHighlightColor", "#dcdcdc"},
    {"notexCommandBarSeparatorColor", "#b4b4b4"},
    {"notexStatusBarBackgroundColor", "#f4f4f5"},
    {"notexStatusBarHighlightColor", "#dcdcdc"},
    {"notexEditorBackgroundColor", "#fafafa"},
    {"notexEditorCurrentLineColor", "#e6e6f4"},
    {"notexEditorSelectionColor", "#9c82ec"},
    {"notexEditorCaretColor", "#191912"},
    {"notexEditorScrollBarHandleColor", "#dcdcdc"},
    {"notexEditorScrollBarHandleHoverColor", "#d2d2d2"},
    {"notexEditorScrollBarArrowColor", "#828282"},
    {"notexEditorScrollBarTrackColor", "#fafafa"},
    {"notexCommandOverflowHighlightColor", "#dcdcdc"},
    {"notexCommandOverflowArrowColor", "#1e1e1e"},
    {"notexSettingsBackgroundColor", "#fafafa"},
    {"notexSettingsTitleBarBackgroundColor", "#fafafa"},
}};

const std::array<QColor, static_cast<int>(AppearanceColorRole::Count)> kDarkColors{{
    darkPalette::panel,
    darkPalette::hover,
    darkPalette::border,
    darkPalette::panel,
    darkPalette::hover,
    darkPalette::editor,
    darkPalette::currentLine,
    darkPalette::selection,
    darkPalette::text,
    darkPalette::border,
    darkPalette::secondaryText,
    darkPalette::secondaryText,
    darkPalette::editor,
    darkPalette::hover,
    darkPalette::text,
    darkPalette::editor,
    darkPalette::titleBar,
}};

[[nodiscard]] const ColorDefinition& definition(const AppearanceColorRole role) noexcept {
    const int index = static_cast<int>(role);
    return isValidAppearanceColorRole(index) ? kDefinitions[static_cast<std::size_t>(index)]
                                             : kDefinitions.front();
}

} // namespace

bool isValidAppearanceColorRole(const int value) noexcept {
    return value >= 0 && value < static_cast<int>(AppearanceColorRole::Count);
}

QString appearanceColorSettingId(const AppearanceColorRole role) {
    return QString::fromLatin1(definition(role).propertyName);
}

QColor defaultAppearanceColor(const AppearanceColorRole role, const ApplicationTheme theme) {
    return theme == ApplicationTheme::Dark && isValidAppearanceColorRole(static_cast<int>(role))
               ? kDarkColors[static_cast<std::size_t>(role)]
               : QColor(QLatin1String(definition(role).defaultColor));
}

QColor appearanceColor(const QApplication& application, const AppearanceColorRole role,
                       const ApplicationTheme theme) {
    return themeColor(application, definition(role).propertyName,
                      defaultAppearanceColor(role, ApplicationTheme::Light),
                      defaultAppearanceColor(role, ApplicationTheme::Dark), theme);
}

void setAppearanceColor(QApplication& application, const AppearanceColorRole role,
                        const QColor& color) {
    if (!color.isValid()) {
        return;
    }
    const ColorDefinition& item = definition(role);
    if (appearanceColor(application, role) != color) {
        setThemeColor(application, item.propertyName, color,
                      defaultAppearanceColor(role, ApplicationTheme::Dark));
    }
}

bool isAppearanceColorProperty(const QByteArray& propertyName) {
    return appearanceColorRole(propertyName) != AppearanceColorRole::Count;
}

AppearanceColorRole appearanceColorRole(const QByteArray& propertyName) {
    const auto it = std::find_if(
        kDefinitions.cbegin(), kDefinitions.cend(),
        [&propertyName](const ColorDefinition& item) { return propertyName == item.propertyName; });
    return static_cast<AppearanceColorRole>(it - kDefinitions.cbegin());
}

} // namespace notex::ui
