#include "ui/editor_shadow_settings.h"

#include <QApplication>
#include <QByteArray>

#include <algorithm>

namespace notex::ui {
namespace {

constexpr const char* kEnabledProperty = "notexEditorShadowEnabled";
constexpr const char* kWidthProperty = "notexEditorShadowWidth";
constexpr const char* kColorProperty = "notexEditorShadowColor";
constexpr const char* kIntensityProperty = "notexEditorShadowIntensity";

} // namespace

EditorShadowSettings editorShadowSettings(const QApplication& application,
                                          const ApplicationTheme theme) {
    EditorShadowSettings settings;
    const QVariant enabled = application.property(kEnabledProperty);
    const QVariant width = application.property(kWidthProperty);
    const QVariant intensity = application.property(kIntensityProperty);
    if (enabled.isValid()) {
        settings.enabled = enabled.toBool();
    }
    if (width.isValid()) {
        settings.width = std::clamp(width.toInt(), 1, 12);
    }
    settings.color = themeColor(application, kColorProperty, settings.color, settings.color, theme);
    if (intensity.isValid()) {
        settings.intensity = std::clamp(intensity.toInt(), 0, 100);
    }
    return settings;
}

void setEditorShadowEnabled(QApplication& application, const bool enabled) {
    if (editorShadowSettings(application).enabled != enabled) {
        application.setProperty(kEnabledProperty, enabled);
    }
}

void setEditorShadowWidth(QApplication& application, const int width) {
    const int normalized = std::clamp(width, 1, 12);
    if (editorShadowSettings(application).width != normalized) {
        application.setProperty(kWidthProperty, normalized);
    }
}

void setEditorShadowColor(QApplication& application, const QColor& color) {
    if (color.isValid() && editorShadowSettings(application).color != color) {
        setThemeColor(application, kColorProperty, color, Qt::black);
    }
}

void setEditorShadowIntensity(QApplication& application, const int intensity) {
    const int normalized = std::clamp(intensity, 0, 100);
    if (editorShadowSettings(application).intensity != normalized) {
        application.setProperty(kIntensityProperty, normalized);
    }
}

bool isEditorShadowProperty(const QByteArray& propertyName) {
    return propertyName == kEnabledProperty || propertyName == kWidthProperty ||
           propertyName == kColorProperty || propertyName == kIntensityProperty;
}

} // namespace notex::ui
