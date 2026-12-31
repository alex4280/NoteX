#include "application/single_instance_channel.h"
#include "application/portable_storage.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QThread>

namespace notex::application {

namespace {

constexpr int kInitialConnectionTimeoutMilliseconds = 1000;
constexpr int kRaceConnectionAttempts = 10;
constexpr int kRaceConnectionTimeoutMilliseconds = 100;
constexpr int kRaceRetryDelayMilliseconds = 25;
constexpr qsizetype kMaximumMessageSize = 1024 * 1024;

} // namespace

SingleInstanceChannel::SingleInstanceChannel(const PortableStorage& storage, QObject* parent)
    : QObject(parent), serverName_(storage.serverName()),
      instanceGuard_(storage.instanceLockPath()), server_(new QLocalServer(this)) {
    instanceGuard_.setStaleLockTime(0);
#ifdef Q_OS_LINUX
    server_->setSocketOptions(QLocalServer::AbstractNamespaceOption);
#else
    server_->setSocketOptions(QLocalServer::UserAccessOption);
#endif
    connect(server_, &QLocalServer::newConnection, this, &SingleInstanceChannel::acceptConnections);
}

SingleInstanceChannel::~SingleInstanceChannel() {
    if (ownsServer_) {
        server_->close();
        QLocalServer::removeServer(serverName_);
    }
}

StartupDisposition SingleInstanceChannel::startOrForward(const QStringList& arguments) {
    if (forwardToExisting(arguments, kInitialConnectionTimeoutMilliseconds)) {
        return StartupDisposition::Forwarded;
    }

    if (!instanceGuard_.tryLock()) {
        if (instanceGuard_.error() != QLockFile::LockFailedError) {
            return StartupDisposition::Failed;
        }
        for (int attempt = 0; attempt < kRaceConnectionAttempts; ++attempt) {
            QThread::msleep(kRaceRetryDelayMilliseconds);
            if (forwardToExisting(arguments, kRaceConnectionTimeoutMilliseconds)) {
                return StartupDisposition::Forwarded;
            }
        }

        // Копия папки может содержать lock с PID/именем другого компьютера.
        // ОС не даст удалить реально удерживаемый lock; скопированный файл не удерживается.
        if (!instanceGuard_.tryLock() &&
            (!instanceGuard_.removeStaleLockFile() || !instanceGuard_.tryLock())) {
            return StartupDisposition::Failed;
        }
    }

    QLocalServer::removeServer(serverName_);
    if (server_->listen(serverName_)) {
        ownsServer_ = true;
        return StartupDisposition::Primary;
    }
    if (server_->serverError() == QAbstractSocket::AddressInUseError) {
        if (forwardToExisting(arguments, kRaceConnectionTimeoutMilliseconds)) {
            return StartupDisposition::Forwarded;
        }
    }
    return StartupDisposition::Failed;
}

QString SingleInstanceChannel::serverName() const { return serverName_; }
QString SingleInstanceChannel::errorString() const { return errorString_; }

bool SingleInstanceChannel::forwardToExisting(const QStringList& arguments,
                                              const int timeoutMilliseconds) {
    QLocalSocket socket;
#ifdef Q_OS_LINUX
    socket.setSocketOptions(QLocalSocket::AbstractNamespaceOption);
#endif
    socket.connectToServer(serverName_, QIODevice::ReadWrite);
    if (!socket.waitForConnected(timeoutMilliseconds)) {
        errorString_ = socket.errorString();
        return false;
    }

    const QByteArray message = serialize(arguments);
    if (socket.write(message) != message.size()) {
        errorString_ = socket.errorString();
        return false;
    }
    if (socket.bytesToWrite() > 0 && !socket.waitForBytesWritten(timeoutMilliseconds) &&
        socket.bytesToWrite() > 0) {
        errorString_ = socket.errorString();
        return false;
    }
    // На Windows закрытие клиента до приёма сервером может потерять содержимое pipe.
    // Подтверждение означает, что полный запрос принят, до выполнения команды в UI.
    if (socket.bytesAvailable() == 0 && !socket.waitForReadyRead(timeoutMilliseconds)) {
        errorString_ = socket.errorString();
        return false;
    }
    const bool accepted = socket.read(1) == QByteArray(1, '\x06');
    socket.disconnectFromServer();
    return accepted;
}

void SingleInstanceChannel::acceptConnections() {
    while (server_->hasPendingConnections()) {
        QLocalSocket* socket = server_->nextPendingConnection();
        if (!socket) {
            continue;
        }
        buffers_.insert(socket, {});
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] { readFrom(socket); });
        connect(socket, &QLocalSocket::disconnected, this, [this, socket] {
            readFrom(socket);
            buffers_.remove(socket);
            socket->deleteLater();
        });
        readFrom(socket);
    }
}

void SingleInstanceChannel::readFrom(QLocalSocket* socket) {
    const QPointer<QLocalSocket> guard(socket);
    auto iterator = buffers_.find(socket);
    if (iterator == buffers_.end()) {
        return;
    }
    iterator.value().append(socket->readAll());
    if (iterator.value().size() > kMaximumMessageSize) {
        buffers_.erase(iterator);
        socket->disconnectFromServer();
        return;
    }

    while (guard) {
        // launchReceived может открыть модальный UI и доставить disconnected/DeferredDelete.
        // Не держим итератор QHash или незащищённый socket через этот вложенный цикл событий.
        iterator = buffers_.find(guard.data());
        if (iterator == buffers_.end())
            return;
        const qsizetype newlinePosition = iterator.value().indexOf('\n');
        if (newlinePosition < 0)
            return;
        const QByteArray message = iterator.value().left(newlinePosition);
        iterator.value().remove(0, newlinePosition + 1);
        processMessage(message, socket);
    }
}

void SingleInstanceChannel::processMessage(const QByteArray& message, QLocalSocket* socket) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(message, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return;
    }

    const QJsonValue argumentsValue = document.object().value(QStringLiteral("arguments"));
    if (!argumentsValue.isArray()) {
        return;
    }
    QStringList arguments;
    const QJsonArray values = argumentsValue.toArray();
    arguments.reserve(values.size());
    for (const QJsonValue& value : values) {
        if (!value.isString()) {
            return;
        }
        arguments.append(value.toString());
    }
    socket->write(QByteArray(1, '\x06'));
    socket->flush();
    emit launchReceived(arguments);
}

QByteArray SingleInstanceChannel::serialize(const QStringList& arguments) {
    QJsonArray values;
    for (const QString& argument : arguments) {
        values.append(argument);
    }
    const QJsonObject root{{QStringLiteral("arguments"), values}};
    return QJsonDocument(root).toJson(QJsonDocument::Compact) + '\n';
}

} // namespace notex::application
