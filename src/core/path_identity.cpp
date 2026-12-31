#include "core/path_identity.h"

#include <QDir>
#include <QFileInfo>

namespace notex::core {

QString normalizedFileIdentity(const QString& filePath) {
    if (filePath.isEmpty()) {
        return {};
    }

    const QFileInfo information(filePath);
    QString normalized = information.canonicalFilePath();
    if (normalized.isEmpty()) {
        normalized = information.absoluteFilePath();
    }
    normalized = QDir::cleanPath(normalized);

#ifdef Q_OS_WIN
    normalized = normalized.toCaseFolded();
#endif

    return normalized;
}

} // namespace notex::core
