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
class QProgressDialog;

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
bool closeEditors();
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

  private:
    using Receiver = std::function<void(const QByteArray&)>;
    void check(bool manual);
    void get(const QUrl& url, qint64 limit, Receiver receive, int redirects = 0);
    void offer(const QByteArray& response);
    void download(int index);
    void prepare();
    void install();
    void finish(const QString& message = {});
    int message(const QString& text, bool question = false);
    void configure(QProcess& process, const QString& mode);
    void cleanup();

    ApplicationCoordinator& coordinator_;
    QSettings settings_;
    const QString root_;
    const QString stage_;
    QAction* automatic_;
    NetworkFactory factory_;
    QFile archive_;
    QPointer<QNetworkAccessManager> network_;
    QPointer<QNetworkReply> reply_;
    QPointer<QProgressDialog> progress_;
    QPointer<QProcess> verifier_;
    updates::Release release_;
    bool manual_ = false;
    bool busy_ = false;
    bool ownsStage_ = false;
};
} // namespace notex::application
