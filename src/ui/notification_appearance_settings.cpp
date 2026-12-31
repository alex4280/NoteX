#include "ui/notification_appearance_settings.h"

#include "ui/corner_radius_settings.h"

#include <QApplication>
#include <QByteArray>

#include <algorithm>
#include <utility>

namespace notex::ui {
namespace {
constexpr char kProperty[] = "notexNotificationAppearance";
constexpr char kToolTipProperty[] = "notexToolTipAppearance";

QVariantMap surfaceValues(const NotificationSurfaceAppearance& value) {
    return {{QStringLiteral("background"), value.background},
            {QStringLiteral("borderEnabled"), value.borderEnabled},
            {QStringLiteral("borderColor"), value.borderColor},
            {QStringLiteral("borderWidth"), value.borderWidth},
            {QStringLiteral("shadowEnabled"), value.shadowEnabled},
            {QStringLiteral("shadowColor"), value.shadowColor},
            {QStringLiteral("shadowWidth"), value.shadowWidth},
            {QStringLiteral("shadowIntensity"), value.shadowIntensity}};
}

QColor color(const QVariantMap& values, const char* key, const QColor& fallback) {
    const QColor selected = values.value(QString::fromLatin1(key)).value<QColor>();
    return selected.isValid() ? selected : fallback;
}

int number(const QVariantMap& values, const char* key, const int fallback, const int low,
           const int high) {
    bool valid = false;
    const int selected = values.value(QString::fromLatin1(key)).toInt(&valid);
    return valid ? std::clamp(selected, low, high) : fallback;
}

NotificationSurfaceAppearance surface(const QVariantMap& values,
                                      NotificationSurfaceAppearance value) {
    value.background = color(values, "background", value.background);
    value.borderColor = color(values, "borderColor", value.borderColor);
    value.shadowColor = color(values, "shadowColor", value.shadowColor);
    for (const auto& field : {std::pair{"borderEnabled", &value.borderEnabled},
                              std::pair{"shadowEnabled", &value.shadowEnabled}}) {
        const QVariant selected = values.value(QString::fromLatin1(field.first));
        if (selected.isValid()) {
            *field.second = selected.toBool();
        }
    }
    value.borderWidth = number(values, "borderWidth", value.borderWidth, 1, 6);
    value.shadowWidth = number(values, "shadowWidth", value.shadowWidth, 1, 20);
    value.shadowIntensity = number(values, "shadowIntensity", value.shadowIntensity, 0, 100);
    return value;
}
} // namespace

NotificationAppearance defaultNotificationAppearance(const ApplicationTheme theme) {
    NotificationAppearance value;
    if (theme == ApplicationTheme::Dark) {
        value.panel.background = darkPalette::control;
        value.panel.borderColor = darkPalette::border;
    }
    return value;
}

QVariantMap notificationAppearanceValues(const NotificationAppearance& value) {
    return {{QStringLiteral("panel"), surfaceValues(value.panel)}};
}

NotificationAppearance notificationAppearance(const QApplication& application,
                                              const ApplicationTheme theme) {
    NotificationAppearance value = defaultNotificationAppearance(theme);
    const auto stored = themeAppearanceValues(
        application, kProperty,
        notificationAppearanceValues(defaultNotificationAppearance(ApplicationTheme::Dark)), theme);
    value.panel = surface(stored.value(QStringLiteral("panel")).toMap(), value.panel);
    value.panel.radius = cornerRadius(application, CornerRadiusRole::SaveRequiredNotification);
    return value;
}

void setNotificationAppearance(QApplication& application, const NotificationAppearance& value) {
    setThemeAppearanceValues(
        application, kProperty, notificationAppearanceValues(value),
        notificationAppearanceValues(defaultNotificationAppearance(ApplicationTheme::Dark)));
    setCornerRadius(application, CornerRadiusRole::SaveRequiredNotification, value.panel.radius);
}

bool isNotificationAppearanceProperty(const QByteArray& name) { return name == kProperty; }

NotificationAppearance defaultToolTipAppearance(const ApplicationTheme theme) {
    NotificationAppearance value = defaultNotificationAppearance(theme);
    if (theme == ApplicationTheme::Light)
        value.panel.borderColor = QColor(QStringLiteral("#e4e4e4"));
    value.panel.borderEnabled = false;
    value.panel.radius = 9.0;
    value.panel.shadowWidth = 5;
    value.panel.shadowIntensity = 20;
    return value;
}

QVariantMap toolTipAppearanceValues(const NotificationAppearance& value) {
    auto panel = surfaceValues(value.panel);
    panel.insert(QStringLiteral("radius"), value.panel.radius);
    return {{QStringLiteral("panel"), panel}};
}

NotificationAppearance toolTipAppearance(const QApplication& application,
                                         const ApplicationTheme theme) {
    auto value = defaultToolTipAppearance(theme);
    const auto panel =
        themeAppearanceValues(
            application, kToolTipProperty,
            toolTipAppearanceValues(defaultToolTipAppearance(ApplicationTheme::Dark)), theme)
            .value(QStringLiteral("panel"))
            .toMap();
    value.panel = surface(panel, value.panel);
    bool valid = false;
    const qreal radius = panel.value(QStringLiteral("radius")).toDouble(&valid);
    if (valid && qIsFinite(radius)) {
        value.panel.radius = std::clamp(radius, 0.0, 48.0);
    }
    return value;
}

void setToolTipAppearance(QApplication& application, const NotificationAppearance& value) {
    setThemeAppearanceValues(
        application, kToolTipProperty, toolTipAppearanceValues(value),
        toolTipAppearanceValues(defaultToolTipAppearance(ApplicationTheme::Dark)));
}

bool isToolTipAppearanceProperty(const QByteArray& name) { return name == kToolTipProperty; }

} // namespace notex::ui
