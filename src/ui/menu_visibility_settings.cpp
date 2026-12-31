#include "ui/menu_visibility_settings.h"

#include <QApplication>

namespace notex::ui {

namespace {

constexpr auto kRightToLeftAction = "rightToLeftAction";

QStringList withCurrentCommands(MenuSurface surface, QStringList order) {
    if (surface == MenuSurface::CommandBar && order.contains(QStringLiteral("saveAction")) &&
        !order.contains(QStringLiteral("saveAllAction"))) {
        order.insert(order.indexOf(QStringLiteral("saveAction")) + 1,
                     QStringLiteral("saveAllAction"));
    }
    if (surface == MenuSurface::CommandBar && order.contains(QStringLiteral("saveAsAction")) &&
        !order.contains(QStringLiteral("printAction")) &&
        !order.contains(QStringLiteral("printAllAction"))) {
        const auto index = order.indexOf(QStringLiteral("saveAsAction")) + 1;
        order.insert(index, QStringLiteral("printAction"));
        order.insert(index + 1, QStringLiteral("printAllAction"));
    }
    // До появления переключателя направления сохранённый порядок был на одну команду короче.
    if (surface == MenuSurface::EditorContextMenu && !order.isEmpty() &&
        order.constLast() != kMenuSeparatorId && !order.contains(kRightToLeftAction)) {
        order.append(QString::fromLatin1(kRightToLeftAction));
    }
    return order;
}

} // namespace

QString menuSurfaceId(MenuSurface surface) {
    return surface == MenuSurface::CommandBar ? QStringLiteral("commandBar")
                                              : QStringLiteral("editorContextMenu");
}

QList<QStringList> menuFunctionGroups(MenuSurface surface) {
    if (surface == MenuSurface::EditorContextMenu) {
        return {{QStringLiteral("undoAction")},
                {QStringLiteral("cutAction"), QStringLiteral("copyAction"),
                 QStringLiteral("pasteAction"), QStringLiteral("deleteAction")},
                {QStringLiteral("selectAllAction"), QString::fromLatin1(kRightToLeftAction)}};
    }
    return {{QStringLiteral("newAction"), QStringLiteral("newWindowAction"),
             QStringLiteral("openAction"), QStringLiteral("saveAction"),
             QStringLiteral("saveAllAction"), QStringLiteral("saveAsAction"),
             QStringLiteral("printAction"), QStringLiteral("printAllAction")},
            {QStringLiteral("undoAction"), QStringLiteral("cutAction"),
             QStringLiteral("copyAction"), QStringLiteral("pasteAction"),
             QStringLiteral("deleteAction"), QStringLiteral("findAction"),
             QStringLiteral("replaceAction"), QStringLiteral("goToAction"),
             QStringLiteral("selectAllAction")},
            {QStringLiteral("fullScreenAction"), QStringLiteral("alwaysOnTopAction"),
             QStringLiteral("settingsAction")}};
}

QStringList defaultMenuFunctionOrder(MenuSurface surface) {
    QStringList order;
    for (const auto& group : menuFunctionGroups(surface)) {
        if (!order.isEmpty()) {
            order.append(QString::fromLatin1(kMenuSeparatorId));
        }
        order.append(group);
    }
    return order;
}

bool validMenuFunctionOrder(MenuSurface surface, const QStringList& order) {
    const auto defaults = defaultMenuFunctionOrder(surface);
    if (order.size() != defaults.size() || order.isEmpty() ||
        order.constFirst() == kMenuSeparatorId || order.constLast() == kMenuSeparatorId) {
        return false;
    }
    QStringList seen;
    int separators = 0;
    for (const auto& name : order) {
        if (name == kMenuSeparatorId) {
            ++separators;
        } else if (!defaults.contains(name) || seen.contains(name)) {
            return false;
        } else {
            seen.append(name);
        }
    }
    return separators == defaults.count(QString::fromLatin1(kMenuSeparatorId));
}

QStringList menuFunctionOrder(const QApplication& application, MenuSurface surface) {
    const auto stored = application.property(kMenuVisibilityProperty)
                            .toMap()
                            .value(QStringLiteral("order"))
                            .toMap()
                            .value(menuSurfaceId(surface))
                            .toStringList();
    if (stored.isEmpty())
        return defaultMenuFunctionOrder(surface);
    const auto order = withCurrentCommands(surface, stored);
    return validMenuFunctionOrder(surface, order) ? order : defaultMenuFunctionOrder(surface);
}

bool commandBarHidden(const QApplication& application) {
    return application.property(kMenuVisibilityProperty)
        .toMap()
        .value(QStringLiteral("hideCommandBar"), false)
        .toBool();
}

void setCommandBarHidden(QApplication& application, bool hidden) {
    if (commandBarHidden(application) == hidden) {
        return;
    }
    auto values = menuVisibilityValues(application);
    values.insert(QStringLiteral("hideCommandBar"), hidden);
    application.setProperty(kMenuVisibilityProperty, values);
}

bool setMenuFunctionOrder(QApplication& application, MenuSurface surface,
                          const QStringList& order) {
    if (!validMenuFunctionOrder(surface, order)) {
        return false;
    }
    if (menuFunctionOrder(application, surface) != order) {
        auto values = menuVisibilityValues(application);
        auto orders = values.value(QStringLiteral("order")).toMap();
        orders.insert(menuSurfaceId(surface), order);
        values.insert(QStringLiteral("order"), orders);
        application.setProperty(kMenuVisibilityProperty, values);
    }
    return true;
}

QStringList visibleMenuFunctionOrder(const QApplication& application, MenuSurface surface) {
    QStringList result;
    bool pendingSeparator = false;
    for (const auto& name : menuFunctionOrder(application, surface)) {
        if (name == kMenuSeparatorId) {
            pendingSeparator = true;
        } else if (menuFunctionVisible(application, surface, name)) {
            if (pendingSeparator && !result.isEmpty()) {
                result.append(QString::fromLatin1(kMenuSeparatorId));
            }
            result.append(name);
            pendingSeparator = false;
        }
    }
    return result;
}

bool validMenuVisibilityValues(const QVariantMap& values) {
    const auto hidden = values.constFind(QStringLiteral("hideCommandBar"));
    if (hidden != values.cend() && hidden->metaType().id() != QMetaType::Bool) {
        return false;
    }
    const auto orders = values.constFind(QStringLiteral("order"));
    if (orders != values.cend() && orders->metaType().id() != QMetaType::QVariantMap) {
        return false;
    }
    for (const auto surface : {MenuSurface::CommandBar, MenuSurface::EditorContextMenu}) {
        if (orders != values.cend()) {
            const auto orderValues = orders->toMap();
            const auto order = orderValues.constFind(menuSurfaceId(surface));
            if (order != orderValues.cend() &&
                (order->metaType().id() != QMetaType::QStringList ||
                 !validMenuFunctionOrder(surface,
                                         withCurrentCommands(surface, order->toStringList())))) {
                return false;
            }
        }
        const auto stored = values.constFind(menuSurfaceId(surface));
        if (stored == values.cend()) {
            continue;
        }
        if (stored->metaType().id() != QMetaType::QVariantMap) {
            return false;
        }
        const auto commands = stored->toMap();
        for (const auto& group : menuFunctionGroups(surface)) {
            for (const auto& name : group) {
                const auto command = commands.constFind(name);
                if (command != commands.cend() && command->metaType().id() != QMetaType::Bool) {
                    return false;
                }
            }
        }
    }
    return true;
}

QVariantMap menuVisibilityValues(const QApplication& application) {
    const auto stored = application.property(kMenuVisibilityProperty).toMap();
    QVariantMap values{{QStringLiteral("hideCommandBar"), commandBarHidden(application)}};
    QVariantMap orders;
    for (const auto surface : {MenuSurface::CommandBar, MenuSurface::EditorContextMenu}) {
        const auto commands = stored.value(menuSurfaceId(surface)).toMap();
        QVariantMap normalized;
        for (const auto& group : menuFunctionGroups(surface)) {
            for (const auto& name : group) {
                normalized.insert(name, commands.value(name, true).toBool());
            }
        }
        values.insert(menuSurfaceId(surface), normalized);
        orders.insert(menuSurfaceId(surface), menuFunctionOrder(application, surface));
    }
    values.insert(QStringLiteral("order"), orders);
    return values;
}

bool menuFunctionVisible(const QApplication& application, MenuSurface surface,
                         const QString& actionName) {
    return application.property(kMenuVisibilityProperty)
        .toMap()
        .value(menuSurfaceId(surface))
        .toMap()
        .value(actionName, true)
        .toBool();
}

void setMenuFunctionVisible(QApplication& application, MenuSurface surface,
                            const QString& actionName, bool visible) {
    auto values = menuVisibilityValues(application);
    auto commands = values.value(menuSurfaceId(surface)).toMap();
    if (!commands.contains(actionName) || commands.value(actionName).toBool() == visible) {
        return;
    }
    commands.insert(actionName, visible);
    values.insert(menuSurfaceId(surface), commands);
    application.setProperty(kMenuVisibilityProperty, values);
}

void resetMenuVisibility(QApplication& application) {
    application.setProperty(kMenuVisibilityProperty, QVariant{});
}

void showAllMenuFunctions(QApplication& application) {
    auto values = menuVisibilityValues(application);
    for (const auto surface : {MenuSurface::CommandBar, MenuSurface::EditorContextMenu}) {
        auto commands = values.value(menuSurfaceId(surface)).toMap();
        for (auto it = commands.begin(); it != commands.end(); ++it) {
            it.value() = true;
        }
        values.insert(menuSurfaceId(surface), commands);
    }
    application.setProperty(kMenuVisibilityProperty, values);
}

} // namespace notex::ui
