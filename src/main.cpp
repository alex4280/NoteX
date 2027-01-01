#include "application/application_coordinator.h"
#include "application/portable_settings.h"
#include "application/portable_storage.h"
#include "application/single_instance_channel.h"
#ifdef Q_OS_WIN
#include "application/windows/update_service.h"
#include <QDir>
#include <QProcess>
#include <windows.h>
#endif
#include "ui/application_palette.h"
#include "ui/custom_color_palette.h"
#include "ui/in_app_message_dialog.h"
#include "ui/logical_pixel_font.h"
#include "ui/main_window.h"

#include <QApplication>
#include <QFileInfo>
#include <QIcon>
#include <QMessageBox>
#include <QPushButton>
#include <QStyleFactory>

int main(int argc, char* argv[]) {
    notex::ui::configureApplicationTextRasterization();
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("NoteX"));
    QApplication::setApplicationVersion(QStringLiteral(NOTEX_VERSION));
    QApplication::setApplicationDisplayName(QStringLiteral("NoteX"));
    const auto prepareInterface = [&application] {
        application.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
        notex::ui::registerApplicationFonts();
        notex::ui::applyLogicalPixelApplicationFont(application);
#if defined(Q_OS_WIN)
        QApplication::setWindowIcon(QIcon(QStringLiteral(":/application/NoteX.ico")));
#else
        QApplication::setWindowIcon(QIcon(QStringLiteral(":/application/NoteX.png")));
#endif
        notex::ui::setApplicationThemeMode(application, notex::ui::ApplicationThemeMode::System);
        notex::ui::restoreCustomColors({});
    };

    QString portableRoot;
    std::function<bool()> confirm;
#ifdef Q_OS_WIN
    QDir slot(QCoreApplication::applicationDirPath());
    if (slot.dirName() == QCoreApplication::applicationVersion() && slot.cdUp() &&
        slot.dirName() == ".notex" && slot.cdUp()) {
        portableRoot = slot.canonicalPath();
        auto inherited = [](const char* key) {
            auto handle = reinterpret_cast<HANDLE>(qEnvironmentVariable(key).toULongLong());
            qunsetenv(key);
            if (handle)
                SetHandleInformation(handle, HANDLE_FLAG_INHERIT, 0);
            return handle;
        };
        auto lease = inherited("NOTEX_LEASE");
        if (!lease || GetFileType(lease) != FILE_TYPE_DISK) {
            return QProcess::startDetached(slot.filePath("NoteX.exe"),
                                           application.arguments().mid(1))
                       ? 0
                       : 1;
        }
        auto ready = inherited("NOTEX_READY"), accepted = inherited("NOTEX_ACCEPTED");
        if (ready && accepted)
            confirm = [ready, accepted] {
                bool ok = SetEvent(ready) && WaitForSingleObject(accepted, 10000) == WAIT_OBJECT_0;
                CloseHandle(ready);
                CloseHandle(accepted);
                return ok;
            };
    }
#endif
    const notex::application::PortableStorage storage(portableRoot);
    storage.configureQtSettings();
    const auto showStorageError = [](const QString& error) {
        // Обычный непрозрачный диалог обеспечивает видимую ошибку до создания главного окна.
        QMessageBox dialog(QMessageBox::Critical, QObject::tr("Служебные данные NoteX недоступны"),
                           error, QMessageBox::Close);
        dialog.setTextFormat(Qt::PlainText);
        dialog.button(QMessageBox::Close)->setText(QObject::tr("Закрыть"));
        (void)dialog.exec();
        return 1;
    };
    const auto ready = storage.prepare(false);
    if (!ready.succeeded()) {
        if (confirm)
            return 1;
        prepareInterface();
        return showStorageError(ready.error);
    }

    QStringList launchArguments = QApplication::arguments().mid(1);
    for (QString& argument : launchArguments) {
        argument = QFileInfo(argument).absoluteFilePath();
    }

    notex::application::SingleInstanceChannel instanceChannel(storage);
    const notex::application::StartupDisposition startupDisposition =
        instanceChannel.startOrForward(launchArguments);
    if (startupDisposition == notex::application::StartupDisposition::Forwarded) {
        return 0;
    }
    prepareInterface();
    if (startupDisposition == notex::application::StartupDisposition::Failed) {
        notex::ui::InAppMessageDialog dialog;
        dialog.setKind(notex::ui::MessageKind::StartupError);
        (void)dialog.exec(QObject::tr("Ошибка запуска NoteX"),
                          QObject::tr("Не удалось запустить NoteX или передать команду уже "
                                      "открытому приложению. Повторите запуск. Если ошибка "
                                      "повторяется, закройте открытые окна NoteX обычным способом "
                                      "и запустите его снова."),
                          {{QObject::tr("Закрыть"), 0}}, 0, 0);
        return 1;
    }

    notex::application::PortableSettings settings(storage, application);
    const auto loaded = settings.load();
    if (!loaded.succeeded()) {
        if (confirm)
            return 1;
        showStorageError(loaded.error +
                         QObject::tr("\n\nВ этом запуске изменения настроек не будут сохранены."));
    }
    notex::application::ApplicationCoordinator coordinator;
    if (loaded.succeeded()) {
        coordinator.restoreRecentDocuments(settings.recentDocuments());
        QObject::connect(
            &coordinator, &notex::application::ApplicationCoordinator::recentDocumentsChanged,
            &coordinator, [&](const QStringList& paths) {
                const auto saved = settings.saveRecentDocuments(paths);
                if (!saved.succeeded())
                    showStorageError(
                        QObject::tr("Не удалось сохранить список последних документов.\n\n") +
                        saved.error);
            });
        QObject::connect(&coordinator, &notex::application::ApplicationCoordinator::windowCreated,
                         &coordinator, [&](notex::ui::MainWindow* window) {
                             settings.restoreWindow(*window);
                             window->setSettingsSaveHandler([&, window] {
                                 const auto saved = settings.saveWindow(*window);
                                 if (!saved.succeeded())
                                     showStorageError(
                                         QObject::tr("Не удалось сохранить настройки.\n\n") +
                                         saved.error);
                                 return true;
                             });
                         });
    }
#ifdef Q_OS_WIN
    notex::application::UpdateService updates(coordinator, storage);
    if (!updates.start())
        return 1;
#endif
    QObject::connect(&instanceChannel, &notex::application::SingleInstanceChannel::launchReceived,
                     &coordinator,
                     &notex::application::ApplicationCoordinator::handleExternalLaunch);
    coordinator.createWindow(launchArguments, std::move(confirm));

    return application.exec();
}
