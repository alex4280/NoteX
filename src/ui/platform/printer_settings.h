#pragma once

#include <QUrl>

namespace notex::ui {

[[nodiscard]] inline QUrl printerSettingsUrl() {
#ifdef Q_OS_WIN
    return QUrl(QStringLiteral("ms-settings:printers"));
#else
    return {};
#endif
}

} // namespace notex::ui
