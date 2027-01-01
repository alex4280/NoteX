#include "application/windows/update_service.h"

#include "application/application_coordinator.h"
#include "application/portable_storage.h"
#include "ui/in_app_message_dialog.h"
#include "ui/main_window.h"

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QDynamicPropertyChangeEvent>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QScopeGuard>
#include <QThread>

#include <QRegularExpression>
#include <QStorageInfo>
#include <QTimer>
#include <QVersionNumber>
#include <windows.h>

namespace notex::application {
namespace {
const QString repo = QStringLiteral("alex4280/NoteX");
const QString version = QStringLiteral(NOTEX_VERSION);

QString asset(const QString& number, const QString& name) {
    return QStringLiteral("https://github.com/%1/releases/download/v%2/%3").arg(repo, number, name);
}

QByteArray read(const QString& name) {
    QFile file(name);
    return file.open(QIODevice::ReadOnly) ? file.read(65536) : QByteArray();
}

bool plain(const QString& path) {
    const QFileInfo info(path);
    return !info.isSymbolicLink() && !info.isJunction();
}

QString text(const char* s) { return QCoreApplication::translate("UpdateService", s); }
} // namespace

namespace updates {
bool enoughSpace(qint64 available, qint64 archive) {
    return available >= archive + 256 * 1024 * 1024;
}

bool due(bool enabled, qint64 last, qint64 now) {
    return enabled && (last <= 0 || last > now || now - last >= 86400);
}

bool trusted(const QUrl& url) {
    return url.isValid() && url.scheme() == "https" && url.port(443) == 443 &&
           url.userInfo().isEmpty() &&
           (url.host() == "api.github.com" || url.host() == "github.com" ||
            url.host() == "release-assets.githubusercontent.com" ||
            url.host() == "objects.githubusercontent.com");
}

QString networkError(int status, int error) {
    if (error == QNetworkReply::SslHandshakeFailedError)
        return text("Не удалось установить защищённое соединение с GitHub.");
    if (status >= 500)
        return text("Сервер GitHub временно недоступен.");
    if (status == 403 || status == 429)
        return text("GitHub ограничил доступ. Повторите проверку позже.");
    if (error == QNetworkReply::TimeoutError)
        return text("GitHub не ответил вовремя. Повторите проверку позже.");
    if (error || status != 200)
        return text("Не удалось получить данные с GitHub. Проверьте подключение к интернету и "
                    "повторите попытку.");
    return {};
}

QString parse(const QByteArray& response, const QString& current, Release& release) {
    release = {};
    const auto json = QJsonDocument::fromJson(response).object();
    const QString invalid = text("Некорректные данные выпуска NoteX на GitHub.");
    const auto tag = json["tag_name"].toString();
    static const QRegularExpression format(
        QStringLiteral(R"(^v(0|[1-9]\d{0,4})\.(0|[1-9]\d{0,4})\.(0|[1-9]\d{0,4})\z)"));
    if (json["draft"].toBool(true) || json["prerelease"].toBool(true) ||
        !format.match(tag).hasMatch() || json["published_at"].toString().isEmpty())
        return invalid;
    const auto number = tag.mid(1);
    if (QVersionNumber::fromString(number) <= QVersionNumber::fromString(current))
        return {};
    const auto archive = QStringLiteral("NoteX-%1-windows-x64.zip").arg(number);
    QStringList names = {archive, "update.json", "update.sig"};
    qint64 size = 0;
    for (const auto& item : json["assets"].toArray()) {
        const auto obj = item.toObject();
        const auto name = obj["name"].toString();
        if ((name == archive || name == "update.json" || name == "update.sig") &&
            !names.contains(name))
            return invalid;
        if (!names.removeOne(name))
            continue;
        if (obj["browser_download_url"].toString() != asset(number, name) ||
            obj["state"].toString() != "uploaded")
            return invalid;
        if (name == archive)
            size = obj["size"].toInteger();
    }
    if (!names.isEmpty() || size <= 0 || size > 100 * 1024 * 1024)
        return text("В выпуске нет полного пакета для Windows x64.");
    const auto notes =
        json["body"].toString().section(QStringLiteral("\n---"), 0, 0).trimmed().left(2000);
    if (notes.isEmpty())
        return invalid;
    release = {number, notes, archive, size};
    return {};
}
} // namespace updates

UpdateService::UpdateService(ApplicationCoordinator& coordinator, const PortableStorage& storage,
                             NetworkFactory factory)
    : coordinator_(coordinator), settings_(storage.updatesFilePath(), QSettings::IniFormat),
      root_(storage.applicationDirectory()), base_(root_ + "/.notex"), stage_(base_ + "/staging"),
      factory_(std::move(factory)) {
    settings_.setFallbacksEnabled(false);
    enabled_ = plain(settings_.fileName()) && settings_.value("automatic", true).toBool();
    automatic_ = settings_.value("install", true).toBool();
    qApp->setProperty("updates.disableChecks", !enabled_);
    qApp->setProperty("updates.disableInstall", !automatic_);
    qApp->installEventFilter(this);
    connect(&coordinator_, &ApplicationCoordinator::windowCreated, this,
            [this](ui::MainWindow* window) {
                auto* checkAction = new QAction(tr("Проверить обновления"), window);
                checkAction->setShortcut(QKeySequence(Qt::Key_F6));
                connect(checkAction, &QAction::triggered, this, [this] { check(true); });
                window->addHelpAction(checkAction);
                auto* activate = new QAction(window);
                activate->setShortcut(QKeySequence(Qt::ALT | Qt::Key_F6));
                connect(activate, &QAction::triggered, window,
                        &ui::MainWindow::activateUpdateNotification);
                window->addAction(activate);

                auto* about = new QAction(tr("О программе"), window);
                about->setShortcut(QKeySequence::HelpContents);
                connect(about, &QAction::triggered, window, [window] {
                    (void)window->messageDialog().exec(
                        tr("О программе"),
                        tr("NoteX %1\nДата сборки — %2\nРедактор текста для Windows x64\nQt %3 "
                           "(LGPLv3) · "
                           "NoteX-LICENSES.txt")
                            .arg(version, QStringLiteral(NOTEX_BUILD_DATE),
                                 QString::fromLatin1(qVersion())),
                        {{tr("Закрыть"), 0}}, 0, 0);
                });
                window->addHelpAction(about);
            });
}

namespace {
struct TransferResult {
    QString error;
    QByteArray bytes;
};
QString fetch(QNetworkAccessManager& network, QUrl url, qint64 limit, QByteArray& data,
              QFile* file = nullptr) {
    for (int redirects = 0; redirects <= 4; ++redirects) {
        if (!updates::trusted(url))
            break;
        QNetworkRequest request(url);
        request.setRawHeader("User-Agent", "NoteX/" + version.toLatin1());
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                             QNetworkRequest::ManualRedirectPolicy);
        request.setTransferTimeout(20000);
        QEventLoop loop;
        auto* reply = network.get(request);
        const auto dispose = qScopeGuard([&] { delete reply; });
        reply->setReadBufferSize(65536);
        bool overflow = false, timeout = false;
        auto consume = [&] {
            bool payload =
                reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200;
            while (reply->bytesAvailable() > 0) {
                auto bytes = reply->read(65536);
                if (bytes.isEmpty())
                    break;
                if (!payload)
                    continue;
                if ((file ? file->pos() : data.size()) + bytes.size() > limit ||
                    (file && file->write(bytes) != bytes.size())) {
                    overflow = true;
                    reply->abort();
                    return;
                }
                if (!file)
                    data += bytes;
            }
        };
        QObject::connect(reply, &QNetworkReply::readyRead, &loop, consume);
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QTimer::singleShot(180000, &loop, [&] {
            timeout = true;
            reply->abort();
        });
        if (!reply->isFinished() && !QThread::currentThread()->isInterruptionRequested())
            loop.exec();
        if (QThread::currentThread()->isInterruptionRequested())
            return text("Загрузка прервана.");
        consume();
        if (overflow)
            return text("Превышен размер файла или недоступна запись на диск.");
        if (timeout)
            return text("Истекло время ожидания ответа.");
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto redirect = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        if (status >= 300 && status < 400 && !redirect.isEmpty()) {
            url = url.resolved(redirect);
            continue;
        }
        return updates::networkError(status, reply->error());
    }
    return text("Отклонён недоверенный адрес скачивания.");
}
bool writeNew(const QString& path, const QByteArray& data) {
    QFile file(path);
    return file.open(QIODevice::NewOnly | QIODevice::WriteOnly) &&
           file.write(data) == data.size() && file.flush();
}
QString downloadFiles(QNetworkAccessManager& net, const updates::Release& release,
                      const QString& stage) {
    if (!QDir().mkdir(stage) ||
        !writeNew(stage + "/owner", "NoteX/2:" + release.version.toLatin1()))
        return text("Не удалось создать папку обновления.");
    QByteArray data;
    for (const auto& name : QStringList{"update.json", "update.sig", release.archive}) {
        data.clear();
        bool zip = name == release.archive;
        QFile out(stage + "/package.zip");
        if (zip && !out.open(QIODevice::NewOnly | QIODevice::WriteOnly))
            return text("Не удалось создать архив.");
        auto error = fetch(net, QUrl(asset(release.version, name)), zip ? release.size : 65536,
                           data, zip ? &out : nullptr);
        if (!error.isEmpty())
            return error;
        if (zip ? (out.pos() != release.size || !out.flush()) : !writeNew(stage + "/" + name, data))
            return text("Обновление записано не полностью.");
    }
    return {};
}
} // namespace
UpdateService::~UpdateService() {
    qApp->removeEventFilter(this);
    if (worker_) {
        worker_->requestInterruption();
        worker_->quit();
        worker_->wait();
    }
    if (installer_) {
        installer_->disconnect(this);
        installer_->kill();
        installer_->waitForFinished();
    }
}
bool UpdateService::eventFilter(QObject* obj, QEvent* event) {
    if (obj == qApp && event->type() == QEvent::DynamicPropertyChange) {
        const auto key = static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName();
        if (key == "updates.disableChecks" || key == "updates.disableInstall")
            preferencesChanged();
    }
    if (event->type() == QEvent::WindowActivate && !pendingText_.isEmpty() &&
        qobject_cast<ui::MainWindow*>(obj))
        QTimer::singleShot(0, this, &UpdateService::notify);
    return false;
}
void UpdateService::preferencesChanged() {
    enabled_ = !qApp->property("updates.disableChecks").toBool();
    automatic_ = !qApp->property("updates.disableInstall").toBool();
    if (plain(settings_.fileName())) {
        settings_.setValue("automatic", enabled_);
        settings_.setValue("install", automatic_);
        settings_.sync();
    }
    if (!plain(settings_.fileName()) || settings_.status() != QSettings::NoError)
        message(tr("Не удалось сохранить настройки обновлений."));
    if (!enabled_ && !manual_ && !explicit_) {
        if (owner_)
            owner_->dismissUpdateNotification();
        pendingText_.clear();
        action_ = {};
    }
    if (!explicit_ && !cleaning_ && busy_ &&
        ((!enabled_ && !manual_) || (!release_.version.isEmpty() && (!enabled_ || !automatic_)))) {
        cancelled_ = true;
        settings_.remove("pending");
        if (worker_) {
            worker_->requestInterruption();
            worker_->quit();
        }
        if (installer_)
            installer_->kill();
    }
    if (enabled_ && !busy_)
        QTimer::singleShot(0, this, [this] { check(false); });
}
void UpdateService::message(const QString& value, std::function<void()> action) {
    if (owner_)
        owner_->dismissUpdateNotification();
    pendingText_ = value;
    action_ = std::move(action);
    notify();
}
void UpdateService::notify() {
    if (pendingText_.isEmpty())
        return;
    auto* w = coordinator_.lastActiveWindow();
    if (!w || !w->isVisible() || w->isMinimized() || !w->isActiveWindow())
        return;
    owner_ = w;
    w->showUpdateNotification(std::exchange(pendingText_, {}), std::exchange(action_, {}));
}
bool UpdateService::start() {
    if (!plain(base_) || !plain(settings_.fileName())) {
        enabled_ = false;
        return true;
    }
    const auto active = base_ + "/" + version;
    const bool recovered = qEnvironmentVariableIsSet("NOTEX_RECOVERED");
    qunsetenv("NOTEX_RECOVERED");
    bool activated = qEnvironmentVariableIsSet("NOTEX_ACTIVATED");
    qunsetenv("NOTEX_ACTIVATED");
    const auto legacy = root_ + "/.notex-update";
    if (qEnvironmentVariable("NOTEX_ACK") == version && plain(legacy) &&
        read(legacy + "/NoteX.transaction") == "NoteX/1" &&
        read(legacy + "/target") == version.toLatin1()) {
        qunsetenv("NOTEX_ACK");
        QTimer::singleShot(0, this, [legacy] { writeNew(legacy + "/ack", {}); });
        activated = true;
    }
    if (recovered || activated) {
        settings_.remove("pending");
        QTimer::singleShot(0, this, [this, recovered] {
            message(
                recovered
                    ? tr("Не удалось запустить обновление. Восстановлена версия %1.").arg(version)
                    : tr("NoteX обновлён до версии %1.").arg(version));
        });
    }
    bool clean = QFileInfo::exists(active + "/initial") || QFileInfo::exists(stage_);
    for (const auto& name :
         QDir(base_).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
        const auto path = base_ + "/" + name;
        if (name.startsWith("init-"))
            clean = true;
        if (name == version || !QRegularExpression(QStringLiteral(R"(^\d{1,5}\.\d{1,5}\.\d{1,5}$)"))
                                    .match(name)
                                    .hasMatch())
            continue;
        if (read(path + "/ready") == "NoteX/2:" + name.toLatin1())
            ready_ = name;
        if (QFileInfo::exists(path + "/NoteX.files.json") &&
            (QFileInfo::exists(path + "/bad") || QFileInfo::exists(path + "/confirmed")))
            clean = true;
    }
    if (!ready_.isEmpty())
        settings_.remove("pending");
    if (clean)
        QTimer::singleShot(400, this, [this] {
            if (!busy_)
                runInstaller(true);
        });
    QTimer::singleShot(2500, this, &UpdateService::initialCheck);
    return true;
}
void UpdateService::initialCheck() {
    if (cleaning_) {
        checkDue_ = true;
        return;
    }
    if (busy_ || !ready_.isEmpty())
        return;
    const auto now = QDateTime::currentSecsSinceEpoch();
    const auto retryAt = settings_.value("retryAt").toLongLong();
    if (retryAt > now && retryAt <= now + 86400)
        return;
    auto pending = settings_.value("pending").toString();
    if (!pending.isEmpty() && (settings_.value("explicit").toBool() || (enabled_ && automatic_))) {
        resuming_ = true;
        check(false);
    } else
        check(false);
}
void UpdateService::check(bool manual) {
    if (cleaning_) {
        queued_ |= manual;
        return;
    }
    if (busy_) {
        manual_ |= manual;
        return;
    }
    if (!ready_.isEmpty()) {
        if (manual)
            message(tr("Версия %1 откроется при следующем запуске.").arg(ready_));
        return;
    }
    if (!plain(base_) || !plain(settings_.fileName())) {
        if (manual)
            message(tr("Недоступна папка обновлений."));
        return;
    }
    const auto now = QDateTime::currentSecsSinceEpoch();
    if (!manual && !resuming_) {
        if (!updates::due(enabled_, settings_.value("last").toLongLong(), now))
            return;
        settings_.setValue("last", now);
        settings_.sync();
    }
    if (owner_)
        owner_->dismissUpdateNotification();
    pendingText_.clear();
    action_ = {};
    manual_ = manual;
    busy_ = true;
    cancelled_ = false;
    explicit_ = false;
    release_ = {};
    transfer(false);
}
void UpdateService::transfer(bool archive) {
    auto result = std::make_shared<TransferResult>();
    worker_ =
        QThread::create([result, factory = factory_, archive, release = release_, stage = stage_] {
            QObject scope;
            auto* net = factory ? factory(&scope) : new QNetworkAccessManager(&scope);
            if (archive)
                result->error = downloadFiles(*net, release, stage);
            else
                result->error =
                    fetch(*net, QUrl("https://api.github.com/repos/" + repo + "/releases/latest"),
                          512 * 1024, result->bytes);
        });
    worker_->setParent(this);
    connect(worker_, &QThread::finished, this, [this, result, archive] {
        worker_->deleteLater();
        worker_ = nullptr;
        if (cancelled_) {
            finish();
            return;
        }
        if (!result->error.isEmpty()) {
            if (!manual_ && !explicit_) {
                if (archive || resuming_) {
                    const int attempts = qBound(0, settings_.value("failures").toInt(), 3) + 1;
                    settings_.setValue("failures", attempts);
                    const int wait[] = {0, 300, 1800, 7200, 86400};
                    settings_.setValue("retryAt",
                                       QDateTime::currentSecsSinceEpoch() + wait[attempts]);
                }
                finish();
                return;
            }
            finish(result->error, archive);
            return;
        }
        if (!archive) {
            offer(result->bytes);
            return;
        }
        message(tr("Устанавливается обновление %1.").arg(release_.version));
        runInstaller(false);
    });
    worker_->start(QThread::LowPriority);
}
void UpdateService::offer(const QByteArray& response) {
    auto error = updates::parse(response, version, release_);
    if (!error.isEmpty()) {
        finish(error);
        return;
    }
    if (resuming_ && settings_.value("pending").toString() != release_.version)
        settings_.remove("pending");
    if (release_.version.isEmpty()) {
        finish(tr("Установлена последняя версия NoteX."));
        return;
    }
    if (QFileInfo::exists(base_ + "/" + release_.version + "/bad")) {
        finish(tr("Эта версия не запустилась ранее. Дождитесь следующего выпуска."));
        return;
    }
    if (resuming_ && settings_.value("pending").toString() == release_.version) {
        download(settings_.value("explicit").toBool());
        return;
    }
    if (enabled_ && automatic_) {
        download(false);
        return;
    }
    busy_ = false;
    resuming_ = false;
    message(tr("Доступна версия %1. Нажмите для обновления (Alt+F6).").arg(release_.version),
            [this] { download(true); });
}
void UpdateService::download(bool byUser) {
    if (worker_ || installer_ || !ready_.isEmpty())
        return;
    busy_ = true;
    explicit_ = byUser;
    if (!updates::enoughSpace(QStorageInfo(root_).bytesAvailable(), release_.size)) {
        finish(tr("Недостаточно места для обновления."));
        return;
    }
    if (!plain(base_) || !plain(stage_) ||
        !QFileInfo::exists(base_ + "/" + version + "/NoteX.files.json")) {
        finish(tr("Для обновления нужна полная портативная сборка NoteX."));
        return;
    }
    if (QFileInfo::exists(stage_)) {
        retryDownload_ = true;
        runInstaller(true);
        return;
    }
    settings_.setValue("pending", release_.version);
    settings_.setValue("explicit", byUser);
    settings_.sync();
    message(tr("Скачивается обновление %1.").arg(release_.version));
    transfer(true);
}
void UpdateService::runInstaller(bool clean) {
    busy_ = true;
    cleaning_ = clean;
    installer_ = new QProcess(this);
    wchar_t system[MAX_PATH] = {};
    GetSystemDirectoryW(system, MAX_PATH);
    installer_->setProgram(QString::fromWCharArray(system) +
                           "/WindowsPowerShell/v1.0/powershell.exe");
    installer_->setWorkingDirectory(root_);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("NOTEX_MODE", clean ? "clean" : "prepare");
    env.insert("NOTEX_CURRENT", version);
    env.insert("NOTEX_TARGET", release_.version);
    env.insert("NOTEX_KEY", QString::fromLatin1(read(":/update-key.xml")));
    // Скрипт передаётся дочернему процессу целиком: нет зависимости от EOF
    // асинхронного канала при закрытии окна или повторном запуске.
    env.insert("NOTEX_INSTALL_SCRIPT", QString::fromUtf8(read(":/install.ps1")));
    installer_->setProcessEnvironment(env);
    installer_->setStandardInputFile(QProcess::nullDevice());
    installer_->setArguments(
        {"-NoLogo", "-NoProfile", "-NonInteractive", "-WindowStyle", "Hidden", "-Command",
         "$ErrorActionPreference='Stop'; & ([scriptblock]::Create($env:NOTEX_INSTALL_SCRIPT))"});
    installer_->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments* args) { args->flags |= CREATE_NO_WINDOW; });
    connect(installer_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            finish(tr("Не удалось запустить проверку обновления."));
    });
    connect(
        installer_, &QProcess::finished, this,
        [this, clean](int code, QProcess::ExitStatus status) {
            bool success = !code && status == QProcess::NormalExit;
            if (clean) {
                if (!success && !retriedCleanup_) {
                    retriedCleanup_ = true;
                    QTimer::singleShot(60000, this, [this] {
                        if (!busy_ && ready_.isEmpty())
                            runInstaller(true);
                    });
                }
                const bool requested = std::exchange(queued_, false);
                const bool retry = std::exchange(retryDownload_, false);
                const bool due = std::exchange(checkDue_, false);
                const bool authorized = explicit_;
                finish();
                if (retry) {
                    if (QFileInfo::exists(stage_))
                        message(tr("Не удалось освободить папку обновления. Повторите позже."));
                    else if (authorized || (enabled_ && automatic_))
                        download(authorized);
                } else if (requested)
                    check(true);
                else if (due)
                    initialCheck();
                return;
            }
            if (read(base_ + "/" + release_.version + "/ready") ==
                "NoteX/2:" + release_.version.toLatin1()) {
                ready_ = release_.version;
                cancelled_ = false;
                finish(
                    tr("Обновление %1 установлено. Новая версия откроется при следующем запуске.")
                        .arg(ready_));
            } else
                finish(tr("Не удалось установить обновление. Текущая версия сохранена."));
        });
    QTimer::singleShot(180000, installer_, [process = installer_] {
        if (process->state() != QProcess::NotRunning)
            process->kill();
    });
    installer_->start();
}
void UpdateService::finish(const QString& detail, bool retry) {
    if (installer_) {
        installer_->deleteLater();
        installer_ = nullptr;
    }
    bool wasCleaning = std::exchange(cleaning_, false);
    if (!wasCleaning && !release_.version.isEmpty() && (!detail.isEmpty() || cancelled_)) {
        settings_.remove("pending");
        settings_.remove("retryAt");
        settings_.remove("failures");
    }
    if (!cancelled_ && !detail.isEmpty() && (manual_ || explicit_ || !release_.version.isEmpty())) {
        if (retry)
            message(detail + tr(" Нажмите, чтобы повторить (Alt+F6)."), [this] { download(true); });
        else
            message(detail);
    }
    busy_ = false;
    resuming_ = false;
    explicit_ = false;
    cancelled_ = false;
}
} // namespace notex::application
