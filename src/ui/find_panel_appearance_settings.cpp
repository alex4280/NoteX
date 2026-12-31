#include "ui/find_panel_appearance_settings.h"
#include "ui/logical_pixel_font.h"

#include <QApplication>
#include <QByteArray>

#include <algorithm>
#include <array>

namespace notex::ui {
namespace {

constexpr std::array<const char*, 13> kColorProperties{
    "notexFindPanelBackgroundColor",       "notexFindPanelBorderColor",
    "notexFindPanelFieldBackgroundColor",  "notexFindPanelFieldBorderColor",
    "notexFindPanelButtonBackgroundColor", "notexFindPanelTextColor",
    "notexFindPanelPlaceholderColor",      "notexFindPanelGlyphColor",
    "notexFindPanelShadowColor",           "notexFindPanelFieldShadowColor",
    "notexFindPanelFieldFocusBorderColor", "notexFindPanelDisabledGlyphColor",
    "notexFindPanelFieldSelectionColor"};
const std::array<QColor, kColorProperties.size()> kDarkColors{darkPalette::panel,
                                                              darkPalette::border,
                                                              darkPalette::editor,
                                                              darkPalette::border,
                                                              darkPalette::control,
                                                              darkPalette::text,
                                                              darkPalette::secondaryText,
                                                              darkPalette::text,
                                                              Qt::black,
                                                              Qt::black,
                                                              darkPalette::accent,
                                                              darkPalette::disabledText,
                                                              darkPalette::selection};
constexpr std::array<QColor FindPanelAppearance::*, kColorProperties.size()> kColorFields{
    &FindPanelAppearance::background,       &FindPanelAppearance::border,
    &FindPanelAppearance::fieldBackground,  &FindPanelAppearance::fieldBorder,
    &FindPanelAppearance::buttonBackground, &FindPanelAppearance::text,
    &FindPanelAppearance::placeholder,      &FindPanelAppearance::glyph,
    &FindPanelAppearance::shadowColor,      &FindPanelAppearance::fieldShadowColor,
    &FindPanelAppearance::fieldFocusBorder, &FindPanelAppearance::disabledGlyph,
    &FindPanelAppearance::fieldSelection};

constexpr const char* kBorderEnabledProperty = "notexFindPanelBorderEnabled";
constexpr const char* kBorderWidthProperty = "notexFindPanelBorderWidth";
constexpr const char* kFieldBorderEnabledProperty = "notexFindPanelFieldBorderEnabled";
constexpr const char* kFieldBorderWidthProperty = "notexFindPanelFieldBorderWidth";
constexpr const char* kShadowEnabledProperty = "notexFindPanelShadowEnabled";
constexpr const char* kShadowWidthProperty = "notexFindPanelShadowWidth";
constexpr const char* kShadowIntensityProperty = "notexFindPanelShadowIntensity";
constexpr const char* kFieldShadowEnabledProperty = "notexFindPanelFieldShadowEnabled";
constexpr const char* kFieldShadowWidthProperty = "notexFindPanelFieldShadowWidth";
constexpr const char* kFieldShadowIntensityProperty = "notexFindPanelFieldShadowIntensity";
constexpr const char* kFieldFontProperty = "notexFindPanelFieldFont";
constexpr const char* kPlaceholderFontProperty = "notexFindPanelPlaceholderFont";

constexpr std::array<const char*, 10> kOtherProperties{
    kBorderEnabledProperty,       kBorderWidthProperty,        kFieldBorderEnabledProperty,
    kFieldBorderWidthProperty,    kShadowEnabledProperty,      kShadowWidthProperty,
    kShadowIntensityProperty,     kFieldShadowEnabledProperty, kFieldShadowWidthProperty,
    kFieldShadowIntensityProperty};

bool boolValue(const QApplication& application, const char* name, const bool fallback) {
    const QVariant value = application.property(name);
    return value.isValid() ? value.toBool() : fallback;
}

int intValue(const QApplication& application, const char* name, const int fallback, const int low,
             const int high) {
    const QVariant value = application.property(name);
    return value.isValid() ? std::clamp(value.toInt(), low, high) : fallback;
}

QFont fontValue(const QApplication& application, const char* name, const QFont& fallback) {
    const QVariant value = application.property(name);
    return value.canConvert<QFont>() ? toLogicalPixelFont(value.value<QFont>()) : fallback;
}

} // namespace

FindPanelAppearance findPanelAppearance(const QApplication& application,
                                        const ApplicationTheme theme) {
    FindPanelAppearance appearance;
    for (std::size_t index = 0; index < kColorFields.size(); ++index) {
        auto& current = appearance.*kColorFields[index];
        current =
            themeColor(application, kColorProperties[index], current, kDarkColors[index], theme);
    }
    const QFont baseFont = defaultSegoeFont(14);
    appearance.fieldFont = fontValue(application, kFieldFontProperty, baseFont);
    appearance.placeholderFont = fontValue(application, kPlaceholderFontProperty, baseFont);
    appearance.borderEnabled =
        boolValue(application, kBorderEnabledProperty, appearance.borderEnabled);
    appearance.borderWidth =
        intValue(application, kBorderWidthProperty, appearance.borderWidth, 1, 6);
    appearance.fieldBorderEnabled =
        boolValue(application, kFieldBorderEnabledProperty, appearance.fieldBorderEnabled);
    appearance.fieldBorderWidth =
        intValue(application, kFieldBorderWidthProperty, appearance.fieldBorderWidth, 1, 4);
    appearance.shadowEnabled =
        boolValue(application, kShadowEnabledProperty, appearance.shadowEnabled);
    appearance.shadowWidth =
        intValue(application, kShadowWidthProperty, appearance.shadowWidth, 1, 20);
    appearance.shadowIntensity =
        intValue(application, kShadowIntensityProperty, appearance.shadowIntensity, 0, 100);
    appearance.fieldShadowEnabled =
        boolValue(application, kFieldShadowEnabledProperty, appearance.fieldShadowEnabled);
    appearance.fieldShadowWidth =
        intValue(application, kFieldShadowWidthProperty, appearance.fieldShadowWidth, 1, 12);
    appearance.fieldShadowIntensity = intValue(application, kFieldShadowIntensityProperty,
                                               appearance.fieldShadowIntensity, 0, 100);
    return appearance;
}

void setFindPanelColor(QApplication& application, const FindPanelColorPart part,
                       const QColor& color) {
    if (!color.isValid()) {
        return;
    }
    const auto index = static_cast<std::size_t>(part);
    setThemeColor(application, kColorProperties[index], color, kDarkColors[index]);
}

void setFindPanelShadowEnabled(QApplication& application, const bool enabled) {
    if (findPanelAppearance(application).shadowEnabled != enabled) {
        application.setProperty(kShadowEnabledProperty, enabled);
    }
}

void setFindPanelShadowWidth(QApplication& application, const int width) {
    const int normalized = std::clamp(width, 1, 20);
    if (findPanelAppearance(application).shadowWidth != normalized) {
        application.setProperty(kShadowWidthProperty, normalized);
    }
}

void setFindPanelShadowIntensity(QApplication& application, const int intensity) {
    const int normalized = std::clamp(intensity, 0, 100);
    if (findPanelAppearance(application).shadowIntensity != normalized) {
        application.setProperty(kShadowIntensityProperty, normalized);
    }
}

void setFindPanelBorderEnabled(QApplication& application, const bool enabled) {
    if (findPanelAppearance(application).borderEnabled != enabled) {
        application.setProperty(kBorderEnabledProperty, enabled);
    }
}

void setFindPanelBorderWidth(QApplication& application, const int width) {
    const int normalized = std::clamp(width, 1, 6);
    if (findPanelAppearance(application).borderWidth != normalized) {
        application.setProperty(kBorderWidthProperty, normalized);
    }
}

void setFindPanelFieldBorderEnabled(QApplication& application, const bool enabled) {
    if (findPanelAppearance(application).fieldBorderEnabled != enabled) {
        application.setProperty(kFieldBorderEnabledProperty, enabled);
    }
}

void setFindPanelFieldBorderWidth(QApplication& application, const int width) {
    const int normalized = std::clamp(width, 1, 4);
    if (findPanelAppearance(application).fieldBorderWidth != normalized) {
        application.setProperty(kFieldBorderWidthProperty, normalized);
    }
}

void setFindPanelFieldShadowEnabled(QApplication& application, const bool enabled) {
    if (findPanelAppearance(application).fieldShadowEnabled != enabled) {
        application.setProperty(kFieldShadowEnabledProperty, enabled);
    }
}

void setFindPanelFieldShadowWidth(QApplication& application, const int width) {
    const int normalized = std::clamp(width, 1, 12);
    if (findPanelAppearance(application).fieldShadowWidth != normalized) {
        application.setProperty(kFieldShadowWidthProperty, normalized);
    }
}

void setFindPanelFieldShadowIntensity(QApplication& application, const int intensity) {
    const int normalized = std::clamp(intensity, 0, 100);
    if (findPanelAppearance(application).fieldShadowIntensity != normalized) {
        application.setProperty(kFieldShadowIntensityProperty, normalized);
    }
}

void setFindPanelFieldFont(QApplication& application, const QFont& font) {
    const QFont normalized = toLogicalPixelFont(font);
    if (!application.property(kFieldFontProperty).isValid() ||
        findPanelAppearance(application).fieldFont != normalized) {
        application.setProperty(kFieldFontProperty, normalized);
    }
}

void setFindPanelPlaceholderFont(QApplication& application, const QFont& font) {
    const QFont normalized = toLogicalPixelFont(font);
    if (!application.property(kPlaceholderFontProperty).isValid() ||
        findPanelAppearance(application).placeholderFont != normalized) {
        application.setProperty(kPlaceholderFontProperty, normalized);
    }
}

bool isFindPanelAppearanceProperty(const QByteArray& propertyName) {
    if (propertyName == kFieldFontProperty || propertyName == kPlaceholderFontProperty ||
        std::find(kOtherProperties.begin(), kOtherProperties.end(), propertyName) !=
            kOtherProperties.end()) {
        return true;
    }
    return std::find_if(kColorProperties.begin(), kColorProperties.end(),
                        [&propertyName](const char* name) { return propertyName == name; }) !=
           kColorProperties.end();
}

} // namespace notex::ui
