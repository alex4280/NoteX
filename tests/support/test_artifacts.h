#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QString>

namespace notex::test {

// Снимки и временные данные отделены от программы и тестовых исполняемых файлов.
inline QString testArtifactDirectory() {
    const QString suite = QFileInfo(QCoreApplication::applicationFilePath()).completeBaseName();
    const QString scale = qEnvironmentVariable("QT_SCALE_FACTOR", QStringLiteral("system"));
    const QString directory = QDir(QString::fromUtf8(NOTEX_TEST_ARTIFACT_ROOT))
                                  .filePath(suite + QLatin1Char('/') + scale);
    if (!QDir().mkpath(directory)) {
        qFatal("Cannot create test artifact directory: %s", qPrintable(directory));
    }
    return directory;
}

} // namespace notex::test
