#pragma once

#include <QCoreApplication>
#include <QFile>
#include <QPointer>
#include <QSettings>
#include <QUrl>
#include <functional>

class QAction;
class QNetworkAccessManager;
class QNetworkReply;
class QProcess;
class QThread;
namespace notex::ui {
class MainWindow;
}

namespace notex::application {
class ApplicationCoordinator;
class PortableStorage;

namespace updates {
struct Release {
    QString version;
    QString notes;
    QString archive;
    qint64 size = 0;
};
bool due(bool enabled, qint64 last, qint64 now);
bool enoughSpace(qint64 available, qint64 archive);

bool trusted(const QUrl& url);
QString networkError(int status, int error);
QString parse(const QByteArray& response, const QString& current, Release& release);
} // namespace updates

class UpdateService final : public QObject {
    Q_DECLARE_TR_FUNCTIONS(UpdateService)
  public:
    using NetworkFactory = std::function<QNetworkAccessManager*(QObject*)>;
    UpdateService(ApplicationCoordinator& coordinator, const PortableStorage& storage,
                  NetworkFactory factory = {});
    bool start();

    ~UpdateService() override;

  private:
    bool eventFilter(QObject*, QEvent*) override;
    void preferencesChanged();
    void check(bool manual);
    void offer(const QByteArray& response);
    void download(bool byUser);
    void transfer(bool archive);
    void runInstaller(bool cleanup);
    void initialCheck();
    void finish(const QString& detail = {}, bool retry = false);
    void message(const QString& text, std::function<void()> action = {});
    void notify();
    ApplicationCoordinator& coordinator_;
    QSettings settings_;
    const QString root_, base_, stage_;
    NetworkFactory factory_;
    QPointer<ui::MainWindow> owner_;
    QString pendingText_, ready_;
    std::function<void()> action_;
    QThread* worker_ = nullptr;
    QProcess* installer_ = nullptr;
    updates::Release release_;
    bool retriedCleanup_ = false;
    bool enabled_ = true, automatic_ = true, manual_ = false, explicit_ = false, busy_ = false,
         cancelled_ = false, cleaning_ = false, queued_ = false, resuming_ = false,
         checkDue_ = false, retryDownload_ = false;
};
} // namespace notex::application
