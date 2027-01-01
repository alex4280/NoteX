#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <functional>

class QEvent;
class QPoint;

namespace notex::ui {
class MainWindow;
} // namespace notex::ui

namespace notex::application {

class ApplicationController;

// Владеет окнами одного процесса и направляет внешние запуски в последнее активное окно.
// Окна удаляются по WA_DeleteOnClose; destroyed очищает списки наблюдения.
// При завершении координатор удаляет оставшиеся окна, не создавая второго владельца.
class ApplicationCoordinator final : public QObject {
    Q_OBJECT
  public:
    explicit ApplicationCoordinator(QObject* parent = nullptr);
    ~ApplicationCoordinator() override;

    ui::MainWindow* createWindow(const QStringList& commandLineFiles = {},
                                 std::function<bool()> confirm = {});
    void handleExternalLaunch(const QStringList& commandLineFiles);
    void restoreRecentDocuments(const QStringList& paths);

    [[nodiscard]] int windowCount() const noexcept;
    [[nodiscard]] ui::MainWindow* lastActiveWindow() const noexcept;

  signals:
    // До показа и открытия документов, чтобы восстановить настройки нового окна.
    void windowCreated(ui::MainWindow* window);
    void recentDocumentsChanged(const QStringList& paths);

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    ui::MainWindow* createEmptyWindow();
    void handleWindowDrag(ui::MainWindow* source, QPoint position);
    void markActive(ui::MainWindow* window);
    void activateWindow(ui::MainWindow* window);
    void setRecentDocuments(const QStringList& paths);

    QStringList recentDocuments_;
    QList<ui::MainWindow*> windows_;
    QList<ui::MainWindow*> activationOrder_;
    QHash<ui::MainWindow*, ApplicationController*> controllers_;
    QPointer<ui::MainWindow> rejectedMergeTarget_;
};

} // namespace notex::application
