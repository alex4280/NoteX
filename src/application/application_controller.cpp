#include "application/application_controller.h"

#include "core/path_identity.h"
#include "ui/document_settings.h"
#include "ui/document_view.h"
#include "ui/main_window.h"
#include "ui/text_editor.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QTextBlock>
#include <QTimeZone>

namespace notex::application {

ApplicationController::ApplicationController(ui::MainWindow& window, QObject* parent)
    : QObject(parent), window_(window) {
    connect(&watcher_, &QFileSystemWatcher::fileChanged, this,
            [this](const QString& path) { checkFile(path); });
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, this,
            &ApplicationController::checkMissingFiles);
    connect(&window_, &ui::MainWindow::newRequested, this,
            &ApplicationController::createNewDocument);
    connect(&window_, &ui::MainWindow::openRequested, this, &ApplicationController::openFromDialog);
    connect(&window_, &ui::MainWindow::recentDocumentRequested, this,
            [this](const QString& path) { openPath(path, true); });
    connect(&window_, &ui::MainWindow::saveRequested, this, [this] { save(); });
    connect(&window_, &ui::MainWindow::saveAllRequested, this, &ApplicationController::saveAll);
    connect(&window_, &ui::MainWindow::saveAsRequested, this, [this] { saveAs(); });
    connect(&window_, &ui::MainWindow::encodingChangeRequested, this,
            &ApplicationController::changeEncoding);
    connect(&window_, &ui::MainWindow::lineEndingChangeRequested, this,
            &ApplicationController::changeLineEnding);
    connect(&window_, &ui::MainWindow::fileRenameRequested, this,
            &ApplicationController::renameActiveFile);
    connect(&window_, &ui::MainWindow::fileReloadRequested, this, [this] { reloadActiveFile(); });
    connect(&window_, &ui::MainWindow::fileReloadWithEncodingRequested, this,
            [this](const core::TextEncoding encoding) { reloadActiveFile(encoding); });
    connect(&window_, &ui::MainWindow::fileDropped, this,
            [this](const QString& path) { openPath(path); });
    connect(&window_, &ui::MainWindow::documentCloseRequested, this,
            &ApplicationController::closeDocument);
    connect(&window_, &ui::MainWindow::closeSavedDocumentsRequested, this,
            &ApplicationController::closeSavedDocuments);
    connect(&window_, &ui::MainWindow::closeOtherDocumentsRequested, this,
            &ApplicationController::closeOtherDocuments);
    connect(&window_, &ui::MainWindow::closeDocumentsToRightRequested, this,
            &ApplicationController::closeDocumentsToRight);
    connect(&window_, &ui::MainWindow::documentPinToggleRequested, this,
            [this](ui::DocumentView* document) {
                window_.setDocumentPinned(document, !document->isPinned());
            });

    window_.setCloseRequestHandler([this] { return confirmAllDocuments(); });
}

void ApplicationController::initialize(const QStringList& commandLineFiles) {
    handleExternalLaunch(commandLineFiles);
    ensureDocumentExists();
}

void ApplicationController::handleExternalLaunch(const QStringList& commandLineFiles) {
    if (commandLineFiles.isEmpty()) {
        createNewDocument();
        return;
    }

    openPath(commandLineFiles.constFirst());
}

void ApplicationController::createNewDocument() { window_.addUntitledDocument(); }

void ApplicationController::transferDocument(ui::DocumentView* document,
                                             ApplicationController& target) {
    window_.transferDocument(document, target.window_);
    transferWatch(document, target);
}

bool ApplicationController::mergeInto(ApplicationController& target, const int index) {
    // Один путь не может принадлежать двум вкладкам одного окна. Сначала
    // проверяем всю группу, чтобы при конфликте оба окна остались как были.
    QSet<QString> paths;
    for (int i = 0; i < target.window_.documentCount(); ++i) {
        const auto& state = target.window_.documentAt(i)->state();
        if (state.hasFilePath()) {
            paths.insert(core::normalizedFileIdentity(state.filePath()));
        }
    }
    QList<ui::DocumentView*> moved;
    for (int i = 0; i < window_.documentCount(); ++i) {
        auto* document = window_.documentAt(i);
        if (document->state().hasFilePath() &&
            paths.contains(core::normalizedFileIdentity(document->state().filePath()))) {
            window_.showMergeConflictNotification();
            return false;
        }
        moved.append(document);
    }
    window_.mergeDocumentsInto(target.window_, index);
    for (auto* document : moved) {
        transferWatch(document, target);
    }
    return true;
}

void ApplicationController::transferWatch(ui::DocumentView* document,
                                          ApplicationController& target) {
    if (!document->state().hasFilePath()) {
        return;
    }

    // Сохраняем прежние метаданные, чтобы заметить замену файла во время переноса.
    const QString path = QFileInfo(document->state().filePath()).absoluteFilePath();
    target.files_.insert(path, files_.value(path, {document, {}}));
    stopWatching(document);
    target.checkFile(path);
}

void ApplicationController::openFromDialog() {
    const QString path = window_.chooseFileToOpen();
    if (!path.isEmpty()) {
        openPath(path);
    }
}

void ApplicationController::openPath(const QString& path, bool fromHistory) {
    if (ui::DocumentView* existing = findOpenDocument(path)) {
        // Активация вкладки не читает файл. Для истории проверяем доступ, не заменяя правки.
        if (fromHistory) {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) {
                window_.showFileError(ui::FileOperation::Open,
                                      {core::FileErrorKind::Open, path, file.errorString()});
                return;
            }
        }
        window_.activateDocument(existing);
        window_.showFileAlreadyOpenNotification();
        emit fileOpened(existing->state().filePath());
        return;
    }

    // Внешняя запись возможна и пока редактор устанавливает прочитанный текст.
    // Сравниваем состояние после подключения наблюдателя с началом чтения.
    const QFileInfo before(path);
    const auto modified = before.lastModified(QTimeZone::UTC);
    const qint64 size = before.size();
    const core::LoadResult result =
        documentFile_.load(path, ui::documentSettings(*qApp).encodingFallback);
    if (!result.success) {
        window_.showFileError(ui::FileOperation::Open, result.error);
        return;
    }

    auto* document = window_.addDocument(result.document.text, QFileInfo(path).fileName(),
                                         result.document.filePath, result.document.encoding,
                                         result.document.lineEnding);
    watchDocument(document, modified, size);
    emit fileOpened(result.document.filePath);
}

void ApplicationController::watchDocument(ui::DocumentView* document, const QDateTime& modified,
                                          const qint64 size) {
    const QString path = QFileInfo(document->state().filePath()).absoluteFilePath();
    files_.insert(path, {document, modified, size});
    checkFile(path, size >= 0);
}

void ApplicationController::stopWatching(ui::DocumentView* document) {
    if (!document->state().hasFilePath())
        return;
    const QString path = QFileInfo(document->state().filePath()).absoluteFilePath();
    files_.remove(path);
    if (watcher_.files().contains(path)) {
        watcher_.removePath(path);
        return;
    }
    const QString directory = QFileInfo(path).absolutePath();
    if (watcher_.directories().contains(directory))
        checkMissingFiles(directory);
}

void ApplicationController::checkFile(const QString& path, const bool notify) {
    auto it = files_.find(path);
    if (it == files_.end() || !it->document)
        return;

    // После атомарной замены Qt может снять наблюдение. Если нового файла ещё
    // нет, следим за каталогом только до повторного появления файла.
    QFileInfo current(path);
    if (!watcher_.files().contains(path) && (!current.isFile() || !watcher_.addPath(path))) {
        const QString directory = current.absolutePath();
        if (!watcher_.directories().contains(directory) && watcher_.addPath(directory)) {
            // Файл мог вернуться между проверкой и подключением каталога.
            current.refresh();
            if (current.isFile() && watcher_.addPath(path))
                watcher_.removePath(directory);
        }
    }
    const auto modified = current.lastModified(QTimeZone::UTC);
    const qint64 size = current.isFile() ? current.size() : -1;
    const bool changed = it->modified != modified || it->size != size;
    it->modified = modified;
    it->size = size;
    if (notify && changed && size >= 0)
        window_.setFileChangedOnDisk(it->document, true);
}

void ApplicationController::checkMissingFiles(const QString& directory) {
    const auto paths = watcher_.files();
    const QSet<QString> watched(paths.cbegin(), paths.cend());
    bool missing = false;
    for (auto it = files_.cbegin(); it != files_.cend(); ++it) {
        if (!watched.contains(it.key()) && QFileInfo(it.key()).absolutePath() == directory) {
            checkFile(it.key());
            if (!missing)
                missing = !watcher_.files().contains(it.key());
        }
    }
    if (!missing && watcher_.directories().contains(directory))
        watcher_.removePath(directory);
}

void ApplicationController::reloadActiveFile(const std::optional<core::TextEncoding> encoding) {
    ui::DocumentView* document = window_.activeDocument();
    if (!document || !document->state().hasFilePath()) {
        return;
    }
    if (document->isModified()) {
        window_.showReloadRequiresSaveError();
        return;
    }

    const QString& path = document->state().filePath();
    const QFileInfo before(path);
    const auto modified = before.lastModified(QTimeZone::UTC);
    const qint64 size = before.size();
    const auto result =
        encoding ? documentFile_.load(path, *encoding)
                 : documentFile_.load(path, ui::documentSettings(*qApp).encodingFallback);
    if (!result.success) {
        window_.showFileError(ui::FileOperation::Reload, result.error);
        return;
    }

    ui::TextEditor* editor = document->editor();
    const int cursorPosition = editor->textCursor().position();
    document->state().setEncoding(result.document.encoding);
    document->state().setLineEnding(result.document.lineEnding);
    document->loadText(result.document.text);

    QTextCursor cursor = editor->textCursor();
    cursor.setPosition(qMin(cursorPosition, editor->document()->characterCount() - 1));
    editor->setTextCursor(cursor);
    window_.setFileChangedOnDisk(document, false);
    watchDocument(document, modified, size);
}

ApplicationController::SaveOutcome ApplicationController::save(ui::DocumentView* document) {
    if (!document) {
        document = window_.activeDocument();
    }
    if (!document) {
        return SaveOutcome::Cancelled;
    }

    return document->state().hasFilePath() ? saveToPath(document, document->state().filePath())
                                           : saveAs(document);
}

void ApplicationController::saveAll() {
    auto* original = window_.activeDocument();
    const int count = window_.documentCount();
    for (int index = 0; index < count; ++index) {
        auto* document = window_.documentAt(index);
        if (document->isModified() && save(document) != SaveOutcome::Saved) {
            return;
        }
    }
    if (original && original != window_.activeDocument()) {
        window_.activateDocument(original);
    }
}

ApplicationController::SaveOutcome ApplicationController::saveAs(ui::DocumentView* document) {
    if (!document) {
        document = window_.activeDocument();
    }
    if (!document) {
        return SaveOutcome::Cancelled;
    }

    window_.activateDocument(document);
    const QString path = window_.chooseFileToSave(document->state().filePath());
    if (path.isEmpty()) {
        return SaveOutcome::Cancelled;
    }
    return saveToPath(document, path);
}

ApplicationController::SaveOutcome ApplicationController::saveToPath(ui::DocumentView* document,
                                                                     const QString& path) {
    auto* existing = findOpenDocument(path, document);
    if (existing && existing != document) {
        window_.activateDocument(document);
        window_.showFileError(ui::FileOperation::Save,
                              {core::FileErrorKind::Write, path,
                               tr("Этот файл открыт в другой вкладке. Сохраните его в той вкладке "
                                  "или выберите другой путь.")});
        return SaveOutcome::Failed;
    }

    // QTextEdit::toPlainText создаёт копию всего документа и подменяет
    // неразрывные пробелы. Собираем порции из исходного текста абзацев.
    const auto* text = document->editor()->document();
    auto block = text->begin();
    QString snapshot;
    const auto next = [&block, text, &snapshot]() {
        constexpr int batchSize = 256 * 1024;
        if (!block.isValid())
            return QString();
        // Для множества коротких строк миллионы вызовов QTextBlock::text()
        // при записи и построении эталона дороже одного общего снимка.
        // Ограничиваем только буфер этого пути, большие тексты идут порциями.
        constexpr int snapshotLimit = 16 * 1024 * 1024;
        if (text->blockCount() >= 4096 && text->characterCount() < snapshotLimit &&
            text->characterCount() / text->blockCount() < 32) {
            block = {};
            snapshot = text->toRawText();
            snapshot.replace(QChar::ParagraphSeparator, u'\n');
            return snapshot;
        }
        QString batch;
        if (block.length() < batchSize)
            batch.reserve(qMin(batchSize, text->characterCount() - block.position()));
        do {
            if (batch.isEmpty() && block.length() >= batchSize)
                batch = block.text();
            else
                batch += block.text();
            block = block.next();
            if (block.isValid())
                batch += u'\n';
        } while (block.isValid() && batch.size() + block.length() <= batchSize);
        return batch;
    };
    // В Windows наблюдатель Qt при создании временного файла проверяет
    // соседние файлы и может помешать их атомарной замене. Переподключаем
    // только заменяемый путь, сохраняя прежние метаданные до результата.
    const auto watchedPath =
        existing ? QFileInfo(document->state().filePath()).absoluteFilePath() : QString();
    const bool released =
        existing && watcher_.files().contains(watchedPath) && watcher_.removePath(watchedPath);
    const auto result =
        documentFile_.saveBlocks(path, text->characterCount() - 1, next,
                                 document->state().encoding(), document->state().lineEnding());
    if (!result.success) {
        if (released)
            checkFile(watchedPath);
        window_.activateDocument(document);
        window_.showFileError(ui::FileOperation::Save, result.error);
        return SaveOutcome::Failed;
    }

    if (released)
        files_.remove(watchedPath);
    else
        stopWatching(document);
    document->state().setFilePath(path);
    watchDocument(document);
    window_.setFileChangedOnDisk(document, false);
    document->setDisplayName(QFileInfo(path).fileName());
    if (snapshot.isNull() || !document->isModified())
        document->setModified(false);
    else
        document->markSaved(snapshot);
    return SaveOutcome::Saved;
}

void ApplicationController::renameActiveFile(const QString& newName) {
    ui::DocumentView* document = window_.activeDocument();
    if (!document || !document->state().hasFilePath()) {
        return;
    }

    const QString validationError = window_.fileRenameValidationError(newName);
    if (!validationError.isEmpty()) {
        window_.setFileRenameValidationError(validationError);
        return;
    }

    const QFileInfo sourceInformation(document->state().filePath());
    if (newName == sourceInformation.fileName()) {
        return;
    }

    const QString targetPath = sourceInformation.absoluteDir().filePath(newName);
    const core::RenameResult result =
        documentFile_.renameFile(document->state().filePath(), targetPath);
    if (!result.success) {
        const QString updatedError = window_.fileRenameValidationError(newName);
        if (!updatedError.isEmpty()) {
            window_.setFileRenameValidationError(updatedError);
        } else {
            window_.showFileError(ui::FileOperation::Rename, result.error);
        }
        return;
    }

    stopWatching(document);
    document->state().setFilePath(targetPath);
    watchDocument(document);
    document->setDisplayName(newName);
    window_.refreshDocument(document);
}

bool ApplicationController::confirmDocumentClose(ui::DocumentView* document) {
    if (!document || !document->isModified()) {
        return true;
    }

    window_.activateDocument(document);
    switch (window_.askAboutUnsavedChanges()) {
    case ui::UnsavedChoice::Save:
        return save(document) == SaveOutcome::Saved;
    case ui::UnsavedChoice::Discard:
        return true;
    case ui::UnsavedChoice::Cancel:
        return false;
    }
    return false;
}

bool ApplicationController::confirmAllDocuments() {
    for (int index = 0; index < window_.documentCount(); ++index) {
        if (!confirmDocumentClose(window_.documentAt(index))) {
            return false;
        }
    }
    return true;
}

bool ApplicationController::confirmAndRemoveDocument(ui::DocumentView* document) {
    if (!confirmDocumentClose(document)) {
        return false;
    }
    stopWatching(document);
    window_.removeDocument(document);
    return true;
}

void ApplicationController::closeDocument(ui::DocumentView* document) {
    if (!document || window_.indexOf(document) < 0) {
        return;
    }
    if (window_.documentCount() == 1) {
        if (ui::documentSettings(*qApp).allowClosingLastTab) {
            window_.close();
        }
        return;
    }
    (void)confirmAndRemoveDocument(document);
}

void ApplicationController::closeSavedDocuments() {
    auto* original = window_.activeDocument();
    const auto closeIfSaved = [this](ui::DocumentView* document) {
        // Если файл удалили извне, во вкладке может остаться единственная копия.
        if (document->isSavedFile() && QFileInfo(document->state().filePath()).isFile()) {
            closeDocument(document);
        }
    };
    for (int index = window_.documentCount() - 1; index >= 0; --index) {
        auto* document = window_.documentAt(index);
        if (document != original) {
            closeIfSaved(document);
        }
    }
    if (original) {
        window_.activateDocument(original);
        closeIfSaved(original);
    }
}

void ApplicationController::closeOtherDocuments(ui::DocumentView* document) {
    for (int index = window_.documentCount() - 1; index >= 0; --index) {
        ui::DocumentView* candidate = window_.documentAt(index);
        if (candidate != document && !confirmAndRemoveDocument(candidate)) {
            return;
        }
    }
    window_.activateDocument(document);
}

void ApplicationController::closeDocumentsToRight(ui::DocumentView* document) {
    const int documentIndex = window_.indexOf(document);
    if (documentIndex < 0) {
        return;
    }

    for (int index = window_.documentCount() - 1; index > documentIndex; --index) {
        if (!confirmAndRemoveDocument(window_.documentAt(index))) {
            return;
        }
    }
    window_.activateDocument(document);
}

void ApplicationController::ensureDocumentExists() {
    if (window_.documentCount() == 0) {
        createNewDocument();
    }
}

void ApplicationController::changeEncoding(const core::TextEncoding encoding) {
    ui::DocumentView* document = window_.activeDocument();
    if (!document || document->state().encoding() == encoding) {
        return;
    }
    document->state().setEncoding(encoding);
    window_.refreshDocument(document);
}

void ApplicationController::changeLineEnding(const core::LineEnding lineEnding) {
    ui::DocumentView* document = window_.activeDocument();
    if (!document || document->state().lineEnding() == lineEnding) {
        return;
    }
    document->state().setLineEnding(lineEnding);
    window_.refreshDocument(document);
}

ui::DocumentView* ApplicationController::findOpenDocument(const QString& path,
                                                          const ui::DocumentView* saving) const {
    if (!saving) {
        const auto exact = files_.constFind(QFileInfo(path).absoluteFilePath());
        if (exact != files_.cend() && exact->document)
            return exact->document;
    }
    const QString identity = core::normalizedFileIdentity(path);
    const QString name = QFileInfo(identity).fileName();
    for (int index = 0; index < window_.documentCount(); ++index) {
        ui::DocumentView* document = window_.documentAt(index);
        if (!document->state().hasFilePath())
            continue;
        const auto& other = document->state().filePath();
        if (other == path)
            return document;
        // Разные конечные имена обычных файлов не могут совпасть после
        // разрешения каталогов. Ссылки и сомнительные пути проверяем полностью.
        const QFileInfo info(other);
        if (info.fileName().compare(name, Qt::CaseInsensitive) != 0 && info.isFile() &&
            !info.isSymLink())
            continue;
        if (core::normalizedFileIdentity(other) == identity) {
            return document;
        }
    }
    return nullptr;
}

} // namespace notex::application
