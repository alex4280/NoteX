#pragma once

#include <QString>
#include <QVariantMap>

namespace notex::application {

struct StorageResult final {
    QVariantMap values;
    QString error;
    [[nodiscard]] bool succeeded() const noexcept { return error.isEmpty(); }
};

// Единственное место определения служебных путей. Явный каталог нужен изолированным тестам.
// Документы пользователя не проходят через это хранилище.
class PortableStorage final {
  public:
    explicit PortableStorage(QString applicationDirectory = {});
    [[nodiscard]] QString applicationDirectory() const;
    [[nodiscard]] QString dataDirectory() const;
    [[nodiscard]] QString updatesFilePath() const;
    [[nodiscard]] QString settingsFilePath() const;
    [[nodiscard]] QString legacyMessagesFilePath() const;
    [[nodiscard]] QString instanceLockPath() const;
    [[nodiscard]] QString serverName() const;
    // Направляет неявные QSettings компонентов Qt в ту же папку data.
    void configureQtSettings() const;
    // Без checkSettingsFile подготавливается только служебная папка текущего запуска.
    [[nodiscard]] StorageResult prepare(bool checkSettingsFile = true) const;
    [[nodiscard]] StorageResult load() const;
    [[nodiscard]] StorageResult save(const QVariantMap& values) const;
    [[nodiscard]] StorageResult loadLegacyMessages() const;

  private:
    QString applicationDirectory_;
};

} // namespace notex::application
