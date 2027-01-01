#pragma once

#include "application/portable_storage.h"

class QApplication;
namespace notex::ui {
class MainWindow;
}

namespace notex::application {

// Адаптер UI к INI. Снимок запуска одинаков для всех вновь создаваемых окон.
// Живые значения принадлежат QApplication/окну, снимок не создаёт второй модели настроек.
class PortableSettings final {
  public:
    explicit PortableSettings(const PortableStorage& storage, QApplication& application);
    [[nodiscard]] StorageResult load();
    void restoreWindow(ui::MainWindow& window) const;
    [[nodiscard]] StorageResult saveWindow(const ui::MainWindow& window);
    [[nodiscard]] QStringList recentDocuments() const;
    [[nodiscard]] StorageResult saveRecentDocuments(const QStringList& paths);

  private:
    [[nodiscard]] StorageResult save(QVariantMap values);
    [[nodiscard]] QVariantMap applicationValues() const;
    const PortableStorage& storage_;
    QApplication& application_;
    QVariantMap windowValues_;
    QVariantMap savedValues_;
    bool loaded_ = false;
};

} // namespace notex::application
