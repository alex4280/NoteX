#include "application/windows/update_service.h"

#include "application/application_coordinator.h"
#include "application/portable_storage.h"
#include "ui/in_app_message_dialog.h"
#include "ui/main_window.h"

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QTimer>
#include <QVersionNumber>
#include <windows.h>

namespace notex::application {
namespace {
const QString repo = QStringLiteral("alex4280/NoteX");
const QString version = QStringLiteral(NOTEX_VERSION);
const QString marker = QStringLiteral("/NoteX.transaction");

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
      root_(storage.applicationDirectory()), stage_(root_ + "/.notex-update"),
      automatic_(new QAction(tr("Проверять обновления при запуске"), this)),
      factory_(std::move(factory)), archive_(stage_ + "/package.zip") {
    settings_.setFallbacksEnabled(false);
    automatic_->setCheckable(true);
    automatic_->setChecked(settings_.value("automatic", true).toBool());
    connect(automatic_, &QAction::triggered, this, [this](bool on) {
        settings_.setValue("automatic", on);
        settings_.sync();
        if (settings_.status() != QSettings::NoError)
            message(tr("Не удалось сохранить выбор в data/updates.ini."));
        if (!on && busy_ && !manual_ && reply_)
            reply_->abort();
    });
    connect(&coordinator_, &ApplicationCoordinator::windowCreated, this,
            [this](ui::MainWindow* window) {
                auto* checkAction = new QAction(tr("Проверить обновления"), window);
                checkAction->setShortcut(QKeySequence(Qt::Key_F6));
                connect(checkAction, &QAction::triggered, this, [this] { check(true); });
                window->addHelpAction(checkAction);
                window->addHelpAction(automatic_);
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

bool UpdateService::start() {
    if (!plain(settings_.fileName())) {
        automatic_->setEnabled(false);
        automatic_->setChecked(false);
    }
    if (plain(stage_) && read(stage_ + marker) == "NoteX/1") {
        ownsStage_ = true;
        if (QFileInfo::exists(stage_ + "/journal") || QFileInfo::exists(stage_ + "/new0") ||
            QFileInfo::exists(stage_ + "/old0") || QFileInfo::exists(stage_ + "/pending")) {
            if (qEnvironmentVariable("NOTEX_ACK") == version &&
                read(stage_ + "/target") == version.toUtf8()) {
                qunsetenv("NOTEX_ACK");
                QTimer::singleShot(0, this, [this] {
                    QFile ack(stage_ + "/ack");
                    if (ack.open(QIODevice::NewOnly | QIODevice::WriteOnly)) {
                        ack.close();
                        message(tr("NoteX успешно обновлён до версии %1.").arg(version));
                    }
                });
                return true;
            } else {
                QProcess helper;
                configure(helper, "recover");
                if (!helper.startDetached())
                    QMessageBox::warning(
                        nullptr, tr("Обновление NoteX"),
                        tr("Восстановление не запущено. Распакуйте NoteX в новую папку."));
            }
            return false;
        }
        QFile lock(stage_ + "/lock");
        if (lock.exists() && !lock.open(QIODevice::ReadOnly))
            return false;
        lock.close();
        const bool failed = QFileInfo::exists(stage_ + "/failed");
        cleanup();
        if (failed)
            QTimer::singleShot(0, this, [this] {
                message(
                    tr("Не удалось установить обновление. Восстановлена прежняя версия NoteX."));
            });
    }
    QTimer::singleShot(2500, this, [this] { check(false); });
    return true;
}

int UpdateService::message(const QString& value, bool question) {
    auto* w = coordinator_.lastActiveWindow();
    if (!w || w->messageDialog().isActive())
        return 0;
    const auto title = tr("Обновление NoteX");
    if (question)
        return w->messageDialog().exec(title, value, {{tr("Установить"), 1}, {tr("Позже"), 0}}, 0,
                                       0);
    return w->messageDialog().exec(title, value, {{tr("Закрыть"), 0}}, 0, 0);
}

void UpdateService::check(bool manual) {
    if (busy_) {
        if (manual)
            manual_ = true;
        return;
    }
    const auto now = QDateTime::currentSecsSinceEpoch();
    if (!manual) {
        if (!updates::due(automatic_->isChecked(), settings_.value("last").toLongLong(), now))
            return;
        settings_.setValue("last", now);
        settings_.sync();
    }
    busy_ = true;
    manual_ = manual;
    network_ = factory_ ? factory_(this) : new QNetworkAccessManager(this);
    get(QUrl("https://api.github.com/repos/" + repo + "/releases/latest"), 512 * 1024,
        [this](const QByteArray& bytes) { offer(bytes); });
}

void UpdateService::get(const QUrl& url, qint64 limit, Receiver receive, int redirects) {
    if (!updates::trusted(url) || redirects > 4) {
        finish(tr("Отклонён недоверенный адрес скачивания."));
        return;
    }
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "NoteX/" + version.toLatin1());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(20000);
    auto* reply = network_->get(request);
    reply_ = reply;
    QTimer::singleShot(180000, reply, [reply] {
        if (!reply->isFinished())
            reply->abort();
    });
    connect(reply, &QNetworkReply::readyRead, this, [this, reply, limit] {
        if (reply->bytesAvailable() > limit) {
            reply->abort();
            return;
        }
        if (archive_.isOpen() &&
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200) {
            const auto part = reply->readAll();
            if (archive_.pos() + part.size() > limit || archive_.write(part) != part.size())
                reply->abort();
        }
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this, limit](qint64 n, qint64) {
        if (progress_ && archive_.isOpen() && limit == release_.size)
            progress_->setValue(int(qBound(0LL, 100 * n / limit, 99LL)));
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, limit, receive, redirects] {
        reply->deleteLater();
        reply_ = nullptr;
        if (progress_ && progress_->wasCanceled()) {
            finish();
            return;
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto redirect = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        if (status >= 300 && status < 400 && !redirect.isEmpty()) {
            get(reply->url().resolved(redirect), limit, receive, redirects + 1);
            return;
        }
        const auto error = updates::networkError(status, reply->error());
        if (!error.isEmpty() || reply->bytesAvailable() > limit) {
            finish(error.isEmpty() ? tr("Превышен размер файла.") : error);
            return;
        }
        receive(reply->readAll());
    });
}

void UpdateService::offer(const QByteArray& response) {
    const auto error = updates::parse(response, version, release_);
    if (!error.isEmpty()) {
        finish(error);
        return;
    }
    if (release_.version.isEmpty()) {
        finish(tr("Установлена актуальная версия NoteX %1.").arg(version));
        return;
    }
    if (!message(tr("Установлена версия %1. Доступна %2.\n\n%3\n\nПосле загрузки NoteX закроет все "
                    "окна и предложит сохранить правки. Вкладки, временные настройки и история "
                    "отмены не восстановятся.")
                     .arg(version, release_.version, release_.notes),
                 true)) {
        finish();
        return;
    }
    manual_ = true;
    if (!updates::enoughSpace(QStorageInfo(root_).bytesAvailable(), release_.size)) {
        finish(tr("Не хватает места для загрузки и резервной копии."));
        return;
    }
    if (!QDir().mkdir(stage_)) {
        finish(tr("Папка недоступна для записи или уже идёт обновление."));
        return;
    }
    QFile identity(stage_ + marker);
    if (!identity.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
        identity.write("NoteX/1") != 7) {
        finish(tr("Невозможно создать журнал обновления."));
        return;
    }
    identity.close();
    ownsStage_ = true;
    progress_ = new QProgressDialog(tr("Скачивание NoteX %1").arg(release_.version), tr("Отмена"),
                                    0, 100, coordinator_.lastActiveWindow());
    progress_->setWindowTitle(tr("Обновление NoteX"));
    progress_->setWindowModality(Qt::ApplicationModal);
    progress_->setMinimumDuration(0);
    progress_->setAutoClose(false);
    progress_->setValue(0);
    connect(progress_, &QProgressDialog::canceled, this, [this] {
        if (reply_)
            reply_->abort();
        if (verifier_)
            verifier_->kill();
    });
    download(0);
}

void UpdateService::download(int index) {
    const QStringList names = {"update.json", "update.sig", release_.archive};
    if (index == names.size()) {
        prepare();
        return;
    }
    if (index == 2 && !archive_.open(QIODevice::NewOnly | QIODevice::WriteOnly)) {
        finish(tr("Не удалось создать файл архива."));
        return;
    }
    get(QUrl(asset(release_.version, names[index])), index == 2 ? release_.size : 65536,
        [this, index, names](const QByteArray& bytes) {
            QFile metadata(stage_ + "/" + names[index]);
            auto& out = index == 2 ? archive_ : metadata;
            if ((!out.isOpen() && !out.open(QIODevice::NewOnly | QIODevice::WriteOnly)) ||
                out.write(bytes) != bytes.size() || !out.flush()) {
                out.close();
                finish(tr("Не удалось записать обновление."));
                return;
            }
            if (index == 2 && out.pos() != release_.size) {
                finish(tr("Архив скачан не полностью."));
                return;
            }
            out.close();
            download(index + 1);
        });
}

void UpdateService::configure(QProcess& process, const QString& mode) {
    wchar_t system[MAX_PATH] = {};
    GetSystemDirectoryW(system, MAX_PATH);
    process.setProgram(QString::fromWCharArray(system) + "/WindowsPowerShell/v1.0/powershell.exe");
    process.setWorkingDirectory(root_);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("NOTEX_MODE", mode);
    env.insert("NOTEX_CURRENT", version);
    env.insert("NOTEX_TARGET", release_.version);
    env.insert("NOTEX_PARENT", QString::number(QCoreApplication::applicationPid()));
    env.insert("NOTEX_KEY", QString::fromLatin1(read(":/update-key.xml")));
    process.setProcessEnvironment(env);
    const auto script = QString::fromUtf8(read(":/install.ps1"));
    const QByteArray utf16(reinterpret_cast<const char*>(script.utf16()), script.size() * 2);
    process.setArguments({"-NoLogo", "-NoProfile", "-NonInteractive", "-WindowStyle", "Hidden",
                          "-EncodedCommand", QString::fromLatin1(utf16.toBase64())});
    process.setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments* args) { args->flags |= CREATE_NO_WINDOW; });
}

void UpdateService::prepare() {
    progress_->setLabelText(tr("Проверка подписи и файлов…"));
    verifier_ = new QProcess(this);
    configure(*verifier_, "verify");
    connect(verifier_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(tr("Не удалось запустить Windows PowerShell."));
    });
    connect(verifier_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (!progress_ || progress_->wasCanceled()) {
            finish();
            return;
        }
        if (code != 0 || status != QProcess::NormalExit) {
            finish(tr("Проверка не пройдена. Проверьте целостность установки, права записи и "
                      "подпись пакета. Файлы программы не изменены."));
            return;
        }
        progress_->hide();
        install();
    });
    verifier_->start();
}

bool updates::closeEditors() {
    const auto windows = QApplication::topLevelWidgets();
    QList<QPointer<ui::MainWindow>> editors;
    for (auto* w : windows)
        if (auto* editor = qobject_cast<ui::MainWindow*>(w))
            editors.append(editor);
    for (const auto& editor : editors)
        if (editor && !editor->close()) {
            return false;
        }
    for (auto* w : QApplication::topLevelWidgets())
        if (qobject_cast<ui::MainWindow*>(w) && w->isVisible())
            return false;
    return true;
}

void UpdateService::install() {
    if (!updates::closeEditors()) {
        finish(tr("Обновление отложено."));
        return;
    }
    QProcess helper;
    configure(helper, "apply");
    if (!helper.startDetached()) {
        cleanup();
        QMessageBox::warning(nullptr, tr("Обновление NoteX"),
                             tr("Не удалось запустить установку. Снова откройте NoteX."));
    }
}

void UpdateService::cleanup() {
    if (!ownsStage_ || !plain(stage_) || read(stage_ + marker) != "NoteX/1" ||
        QFileInfo::exists(stage_ + "/journal"))
        return;
    for (const auto& file :
         {"update.json", "update.sig", "package.zip", "failed", "lock", "target", "ack"})
        QFile::remove(stage_ + "/" + file);
    QFile::remove(stage_ + marker);
    QDir().rmdir(stage_);
    ownsStage_ = false;
}

void UpdateService::finish(const QString& detail) {
    archive_.close();
    if (progress_) {
        progress_->hide();
        progress_->deleteLater();
        progress_ = nullptr;
    }
    if (verifier_) {
        verifier_->deleteLater();
        verifier_ = nullptr;
    }
    if (network_) {
        network_->deleteLater();
        network_ = nullptr;
    }
    cleanup();
    if (manual_ && !detail.isEmpty())
        message(detail);
    busy_ = false;
}
} // namespace notex::application
