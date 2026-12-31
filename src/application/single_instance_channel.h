#pragma once

#include <QHash>
#include <QLockFile>
#include <QObject>
#include <QString>
#include <QStringList>

class QLocalServer;
class QLocalSocket;

namespace notex::application {

class PortableStorage;

enum class StartupDisposition {
    Primary,
    Forwarded,
    Failed,
};

// Передаёт аргументы повторного запуска уже работающему процессу NoteX.
class SingleInstanceChannel final : public QObject {
    Q_OBJECT

  public:
    explicit SingleInstanceChannel(const PortableStorage& storage, QObject* parent = nullptr);
    ~SingleInstanceChannel() override;

    [[nodiscard]] StartupDisposition startOrForward(const QStringList& arguments);
    [[nodiscard]] QString serverName() const;
    [[nodiscard]] QString errorString() const;

  signals:
    void launchReceived(const QStringList& arguments);

  private:
    [[nodiscard]] bool forwardToExisting(const QStringList& arguments, int timeoutMilliseconds);
    void acceptConnections();
    void readFrom(QLocalSocket* socket);
    void processMessage(const QByteArray& message, QLocalSocket* socket);
    [[nodiscard]] static QByteArray serialize(const QStringList& arguments);

    QString serverName_;
    QString errorString_;
    QLockFile instanceGuard_;
    QLocalServer* server_ = nullptr;
    QHash<QLocalSocket*, QByteArray> buffers_;
    bool ownsServer_ = false;
};

} // namespace notex::application
