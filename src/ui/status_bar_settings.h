#pragma once

#include <QApplication>
#include <QSet>
#include <QStringList>
#include <QVariantMap>
#include <optional>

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

inline std::optional<StatusBarSettings> statusBarSettingsFromValues(const QVariantMap& values) {
    StatusBarSettings result;
    const auto flag = [](const QVariantMap& map, const QString& name, bool& target) {
        const auto it = map.constFind(name);
        if (it == map.cend())
            return true;
        if (it->metaType().id() != QMetaType::Bool)
            return false;
        target = it->toBool();
        return true;
    };
    const auto readGroup = [&](const QString& name, StatusBarGroup& group) {
        const auto stored = values.value(name, QVariantMap{});
        const auto map = stored.toMap();
        const auto order = map.value(QStringLiteral("order"), group.order);
        const auto items = map.value(QStringLiteral("items"), QVariantMap{});
        if (stored.metaType().id() != QMetaType::QVariantMap ||
            order.metaType().id() != QMetaType::QStringList ||
            items.metaType().id() != QMetaType::QVariantMap ||
            !flag(map, QStringLiteral("visible"), group.visible))
            return false;
        auto remaining = group.order;
        for (const auto& key : order.toStringList())
            if (!remaining.removeOne(key))
                return false;
        // Новые показатели, отсутствующие в прежнем порядке, добавляются в конец.
        group.order = order.toStringList() + remaining;
        for (const auto& key : group.order) {
            bool visible = true;
            if (!flag(items.toMap(), key, visible))
                return false;
            if (!visible)
                group.hidden.insert(key);
        }
        return true;
    };
    if (!flag(values, QStringLiteral("pathOnRight"), result.pathOnRight) ||
        !flag(values, QStringLiteral("showPath"), result.showPath) ||
        !flag(values, QStringLiteral("reloadOnClick"), result.reloadOnClick) ||
        !readGroup(QStringLiteral("statistics"), result.statistics) ||
        !readGroup(QStringLiteral("format"), result.format))
        return std::nullopt;
    return result;
}

inline void setStatusBarSettings(QApplication& app, const StatusBarSettings& settings) {
    app.setProperty(kStatusBarSettingsProperty, QVariant::fromValue(settings));
}

} // namespace notex::ui
