#pragma once

#include "core/document_file.h"

#include <optional>

#include <QDateTime>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QStringList>

namespace notex::ui {
class DocumentView;
class MainWindow;
} // namespace notex::ui

namespace notex::application {

// Управляет жизненным циклом нескольких документов и безопасными файловыми командами.
class ApplicationController final : public QObject {
    Q_OBJECT
  public:
    explicit ApplicationController(ui::MainWindow& window, QObject* parent = nullptr);

    void initialize(const QStringList& commandLineFiles);
    void handleExternalLaunch(const QStringList& commandLineFiles);
    void transferDocument(ui::DocumentView* document, ApplicationController& target);
    [[nodiscard]] bool mergeInto(ApplicationController& target, int index);

  signals:
    void fileOpened(const QString& path);

  private:
    enum class SaveOutcome {
        Saved,
        Cancelled,
        Failed,
    };

    void createNewDocument();
    void openFromDialog();
    void openPath(const QString& path, bool fromHistory = false);
    void watchDocument(ui::DocumentView* document, const QDateTime& modified = {},
                       qint64 size = -1);
    void stopWatching(ui::DocumentView* document);
    void transferWatch(ui::DocumentView* document, ApplicationController& target);
    void checkFile(const QString& path, bool notify = true);
    void checkMissingFiles(const QString& directory);
    void reloadActiveFile(std::optional<core::TextEncoding> encoding = std::nullopt);
    SaveOutcome save(ui::DocumentView* document = nullptr);
    void saveAll();
    SaveOutcome saveAs(ui::DocumentView* document = nullptr);
    SaveOutcome saveToPath(ui::DocumentView* document, const QString& path);
    void renameActiveFile(const QString& newName);
    [[nodiscard]] bool confirmDocumentClose(ui::DocumentView* document);
    [[nodiscard]] bool confirmAllDocuments();
    [[nodiscard]] bool confirmAndRemoveDocument(ui::DocumentView* document);
    void closeDocument(ui::DocumentView* document);
    void closeSavedDocuments();
    void closeOtherDocuments(ui::DocumentView* document);
    void closeDocumentsToRight(ui::DocumentView* document);
    void ensureDocumentExists();
    void changeEncoding(core::TextEncoding encoding);
    void changeLineEnding(core::LineEnding lineEnding);
    [[nodiscard]] ui::DocumentView*
    findOpenDocument(const QString& path, const ui::DocumentView* saving = nullptr) const;

    ui::MainWindow& window_;
    core::DocumentFile documentFile_;
    struct WatchedFile {
        QPointer<ui::DocumentView> document;
        QDateTime modified;
        qint64 size = -1;
    };
    QFileSystemWatcher watcher_{this};
    QHash<QString, WatchedFile> files_;
};

} // namespace notex::application
