#pragma once

#include "ui/application_palette.h"

#include <QCache>
#include <QIcon>
#include <QString>

namespace notex::ui {

[[nodiscard]] inline QString themeIconResource(const QString& fileName,
                                               ApplicationTheme theme = applicationTheme()) {
    return (theme == ApplicationTheme::Dark ? QStringLiteral(":/icons/dark/")
                                            : QStringLiteral(":/icons/light/")) +
           fileName;
}

// У нового SVG-движка свой ключ в QPixmapCache даже для того же ресурса.
// Делим QIcon между окнами и повторными открытиями обеих тем. Размеры,
// состояния и масштаб растров по-прежнему выбирает Qt.
[[nodiscard]] inline QIcon sharedThemeIcon(const QString& resource) {
    static QCache<QString, QIcon> icons(64);
    if (const auto* icon = icons.object(resource))
        return *icon;
    const QIcon icon(resource);
    icons.insert(resource, new QIcon(icon));
    return icon;
}

} // namespace notex::ui
