#pragma once

#include <QApplication>
#include <QSet>
#include <QStringList>
#include <QVariantMap>

namespace notex::ui {

inline constexpr char kStatusBarSettingsProperty[] = "notexStatusBarSettings";

struct StatusBarGroup {
    bool visible = true;
    QStringList order;
    QSet<QString> hidden;

    [[nodiscard]] QVariantMap values() const {
        QVariantMap items;
        for (const auto& name : order)
            items.insert(name, !hidden.contains(name));
        return {{QStringLiteral("visible"), visible},
                {QStringLiteral("order"), order},
                {QStringLiteral("items"), items}};
    }
};

struct StatusBarSettings {
    bool pathOnRight = false;
    bool showPath = true;
    bool reloadOnClick = false;
    StatusBarGroup statistics{true,
                              {QStringLiteral("inputModeLabel"), QStringLiteral("positionLabel"),
                               QStringLiteral("characterCountLabel"),
                               QStringLiteral("wordCountLabel"), QStringLiteral("lineCountLabel")},
                              {}};
    StatusBarGroup format{true,
                          {QStringLiteral("encodingLabel"), QStringLiteral("lineEndingLabel"),
                           QStringLiteral("zoomLabel")},
                          {}};

    [[nodiscard]] QVariantMap values() const {
        return {{QStringLiteral("pathOnRight"), pathOnRight},
                {QStringLiteral("showPath"), showPath},
                {QStringLiteral("reloadOnClick"), reloadOnClick},
                {QStringLiteral("statistics"), statistics.values()},
                {QStringLiteral("format"), format.values()}};
    }
};

inline StatusBarSettings statusBarSettings(const QApplication& app) {
    return app.property(kStatusBarSettingsProperty).value<StatusBarSettings>();
}

inline void setStatusBarSettings(QApplication& app, const StatusBarSettings& settings) {
    app.setProperty(kStatusBarSettingsProperty, QVariant::fromValue(settings));
}

} // namespace notex::ui
