#include "application/application_coordinator.h"

#include "application/application_controller.h"
#include "ui/document_settings.h"
#include "ui/document_view.h"
#include "ui/main_window.h"
#include "ui/window_frame_controller.h"

#include <QApplication>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QTimer>

namespace notex::application {
namespace {
constexpr qsizetype kRecentDocumentLimit = 20;
#ifdef Q_OS_WIN
constexpr auto kPathCase = Qt::CaseInsensitive;
#else
constexpr auto kPathCase = Qt::CaseSensitive;
#endif
} // namespace

ApplicationCoordinator::ApplicationCoordinator(QObject* parent) : QObject(parent) {}

ApplicationCoordinator::~ApplicationCoordinator() {
    const QList<ui::MainWindow*> remainingWindows = windows_;
    for (ui::MainWindow* window : remainingWindows) {
        window->removeEventFilter(this);
        delete window;
    }
}

ui::MainWindow* ApplicationCoordinator::createWindow(const QStringList& commandLineFiles,
                                                     std::function<bool()> confirm) {
    auto* window = createEmptyWindow();
    if (confirm) {
        // До подтверждения загрузчика не принимаем ввод и не открываем большие документы.
        QTimer::singleShot(0, window,
                           [this, window, confirm = std::move(confirm), commandLineFiles] {
                               if (!confirm()) {
                                   QCoreApplication::exit(1);
                                   return;
                               }
                               window->show();
                               controllers_.value(window)->initialize(commandLineFiles);
                               markActive(window);
                           });
        return window;
    }
    window->show();
    controllers_.value(window)->initialize(commandLineFiles);
    markActive(window);
    return window;
}

void ApplicationCoordinator::restoreRecentDocuments(const QStringList& paths) {
    // Не разрешаем ссылки и не обращаемся к дискам при восстановлении списка.
    QStringList restored;
    for (const auto& path : paths) {
        if (QDir::isAbsolutePath(path) && !restored.contains(path, kPathCase))
            restored.append(path);
        if (restored.size() == kRecentDocumentLimit)
            break;
    }
    recentDocuments_ = restored;
}

void ApplicationCoordinator::setRecentDocuments(const QStringList& paths) {
    if (paths == recentDocuments_)
        return;
    recentDocuments_ = paths;
    for (auto* window : windows_)
        window->setRecentDocuments(paths);
    emit recentDocumentsChanged(paths);
}

ui::MainWindow* ApplicationCoordinator::createEmptyWindow() {
    auto* window = new ui::MainWindow;
    window->setAttribute(Qt::WA_DeleteOnClose);
    auto* controller = new ApplicationController(*window, window);
    windows_.append(window);
    controllers_.insert(window, controller);
    window->installEventFilter(this);
    window->setRecentDocuments(recentDocuments_);
    connect(controller, &ApplicationController::fileOpened, this, [this](const QString& path) {
        const QString absolute = QFileInfo(path).absoluteFilePath();
        auto paths = recentDocuments_;
        paths.removeIf([&](const QString& item) { return item.compare(absolute, kPathCase) == 0; });
        paths.prepend(absolute);
        if (paths.size() > kRecentDocumentLimit)
            paths.removeLast();
        setRecentDocuments(paths);
    });
    connect(window, &ui::MainWindow::clearRecentDocumentsRequested, this,
            [this] { setRecentDocuments({}); });

    connect(window, &ui::MainWindow::newWindowRequested, this, [this] { createWindow(); });
    connect(window, &ui::MainWindow::windowDragMoved, this,
            [this, window](QPoint position) { handleWindowDrag(window, position); });
    connect(window, &ui::MainWindow::detachDocumentRequested, this,
            [this, window, controller](ui::DocumentView* document, QPoint globalPosition,
                                       QPoint grabOffset) {
                if (window->documentCount() < 2 || window->indexOf(document) < 0) {
                    return;
                }
                auto* target = createEmptyWindow();
                target->resize(window->normalGeometry().size());
                controller->transferDocument(document, *controllers_.value(target));
                target->show();
                activateWindow(target);
                target->startTabWindowMove(globalPosition, grabOffset);
            });
    connect(window, &QObject::destroyed, this, [this, window] {
        windows_.removeAll(window);
        activationOrder_.removeAll(window);
        controllers_.remove(window);
    });

    emit windowCreated(window);
    return window;
}

void ApplicationCoordinator::handleWindowDrag(ui::MainWindow* source, const QPoint position) {
    if (!source->canDragDocuments() || QApplication::activeModalWidget()) {
        return;
    }
    for (auto it = activationOrder_.crbegin(); it != activationOrder_.crend(); ++it) {
        auto* target = *it;
        if (target == source || !target->canDragDocuments() ||
            !target->frameGeometry().contains(position)) {
            continue;
        }
        const int index = target->tabInsertionIndex(position);
        if (index < 0 || !ui::isWindowBelowDrag(*source, *target, position)) {
            continue;
        }
        // Пока курсор над тем же заголовком, не проверяем пути повторно.
        if (target == rejectedMergeTarget_) {
            return;
        }
        if (!controllers_.value(source)->mergeInto(*controllers_.value(target), index)) {
            rejectedMergeTarget_ = target;
            return;
        }
        source->close();
        activateWindow(target);
        return;
    }
    rejectedMergeTarget_.clear();
}

void ApplicationCoordinator::handleExternalLaunch(const QStringList& commandLineFiles) {
    ui::MainWindow* target = lastActiveWindow();
    if (!target ||
        (!commandLineFiles.isEmpty() && ui::documentSettings(*qApp).externalFilesInNewWindow)) {
        createWindow(commandLineFiles);
        return;
    }

    ApplicationController* controller = controllers_.value(target);
    if (!controller) {
        return;
    }
    controller->handleExternalLaunch(commandLineFiles);
    activateWindow(target);
}

int ApplicationCoordinator::windowCount() const noexcept { return windows_.size(); }

ui::MainWindow* ApplicationCoordinator::lastActiveWindow() const noexcept {
    for (auto iterator = activationOrder_.crbegin(); iterator != activationOrder_.crend();
         ++iterator) {
        if (*iterator && (*iterator)->isVisible()) {
            return *iterator;
        }
    }
    return nullptr;
}

bool ApplicationCoordinator::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::WindowActivate) {
        if (auto* window = qobject_cast<ui::MainWindow*>(watched)) {
            markActive(window);
        }
    }
    return QObject::eventFilter(watched, event);
}

void ApplicationCoordinator::markActive(ui::MainWindow* window) {
    rejectedMergeTarget_.clear();
    activationOrder_.removeAll(window);
    activationOrder_.append(window);
}

void ApplicationCoordinator::activateWindow(ui::MainWindow* window) {
    Qt::WindowStates state = window->windowState();
    if (state.testFlag(Qt::WindowMinimized)) {
        state.setFlag(Qt::WindowMinimized, false);
        window->setWindowState(state);
        window->show();
    }
    window->raise();
    window->activateWindow();
    markActive(window);
}

} // namespace notex::application
