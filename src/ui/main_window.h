#pragma once

#include "core/document_file.h"
#include "core/document_types.h"
#include "ui/document_settings.h"
#include "ui/find_replace_dialog.h"

#include "ui/application_palette.h"

#include <QColor>
#include <QElapsedTimer>
#include <QFont>
#include <QHash>
#include <QMainWindow>
#include <QPointer>
#include <QVariantMap>

#include <functional>

class QAction;
class QFileSystemWatcher;
class QLabel;
class QMenu;
class QMoveEvent;
class QResizeEvent;
class QSlider;
class QSpinBox;
class QStackedWidget;

namespace notex::ui {

class CommandBar;
class DocumentTabBar;
class DocumentActionPanel;
class DocumentView;
class EditorShadowOverlay;
class InAppMessageDialog;
class SettingsPage;
class TextEditor;
class TitleBar;
class TransientNotification;
class WindowFrameController;
enum class MessageKind;

enum class UnsavedChoice {
    Save,
    Discard,
    Cancel,
};

enum class FileOperation {
    Open,
    Save,
    Rename,
    Reload,
};

// Главное окно владеет независимыми страницами документов и всей визуальной оболочкой.
class MainWindow final : public QMainWindow {
    Q_OBJECT

  public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    DocumentView* addUntitledDocument();
    DocumentView* addDocument(const QString& text, const QString& displayName,
                              const QString& filePath, core::TextEncoding encoding,
                              core::LineEnding lineEnding);
    void removeDocument(DocumentView* document);
    void transferDocument(DocumentView* document, MainWindow& target);
    void mergeDocumentsInto(MainWindow& target, int index);
    [[nodiscard]] bool canDragDocuments() const;
    [[nodiscard]] int tabInsertionIndex(QPoint globalPosition) const;
    void startTabWindowMove(QPoint globalPosition, QPoint grabOffset);
    void activateDocument(DocumentView* document);
    void activateDocument(int index);
    void setDocumentPinned(DocumentView* document, bool pinned);

    [[nodiscard]] int documentCount() const;
    [[nodiscard]] DocumentView* documentAt(int index) const;
    [[nodiscard]] DocumentView* activeDocument() const;
    [[nodiscard]] int indexOf(DocumentView* document) const;

    [[nodiscard]] QString documentText() const;
    [[nodiscard]] bool isDocumentModified() const;
    [[nodiscard]] QString displayName() const;
    void setDocumentModified(bool modified);
    void setDisplayName(const QString& displayName);
    void setFilePath(const QString& filePath);
    void setEncoding(core::TextEncoding encoding);
    void setLineEnding(core::LineEnding lineEnding);
    void refreshDocument(DocumentView* document);
    void setCloseRequestHandler(std::function<bool()> handler);

    // Настройки этого окна для общего отчёта; состояние и содержимое документов не включаются.
    [[nodiscard]] QVariantMap settingsValues(ApplicationTheme theme = applicationTheme()) const;
    [[nodiscard]] QVariantMap darkColorChanges() const;
    // Обе темы без геометрии и состояния документов.
    [[nodiscard]] QVariantMap persistentSettingsValues() const;
    void restoreSettings(const QVariantMap& values);
    void showSettingsPage();
    // Страница создаётся при первом обращении, чтобы не нагружать обычный запуск редактора.
    // Возврат к редактору освобождает страницу; ссылка не переживает новое открытие.
    SettingsPage* settingsPage();
    void returnToEditor();
    [[nodiscard]] bool isSettingsPageOpen() const noexcept;
    void setSettingsSaveHandler(std::function<bool()> handler);

    [[nodiscard]] QString chooseFileToOpen();
    [[nodiscard]] QString chooseFileToSave(const QString& suggestedPath);
    [[nodiscard]] UnsavedChoice askAboutUnsavedChanges();
    void showFileError(FileOperation operation, const core::FileError& error);
    void showReloadRequiresSaveError();
    void showNewWindowError();
    void showFolderOpenError(const QString& folderPath);
    void showFileAlreadyOpenNotification();
    void showMergeConflictNotification();
    void showUpdateNotification(const QString& text, std::function<void()> action = {});
    void dismissUpdateNotification();
    void activateUpdateNotification();
    void setFileChangedOnDisk(DocumentView* document, bool changed);
    [[nodiscard]] QString fileRenameValidationError(const QString& name) const;
    void setFileRenameValidationError(const QString& error);

    InAppMessageDialog& messageDialog();
    void addHelpAction(QAction* action);
    void setRecentDocuments(const QStringList& paths);

  signals:
    void windowSettingsChanged();
    void newRequested();
    void openRequested();
    void recentDocumentRequested(const QString& path);
    void clearRecentDocumentsRequested();
    void saveRequested();
    void saveAllRequested();
    void saveAsRequested();
    void newWindowRequested();
    void windowDragMoved(QPoint globalPosition);
    void detachDocumentRequested(DocumentView* document, QPoint globalPosition, QPoint grabOffset);
    void encodingChangeRequested(core::TextEncoding encoding);
    void fileReloadWithEncodingRequested(core::TextEncoding encoding);
    void lineEndingChangeRequested(core::LineEnding lineEnding);
    void fileRenameRequested(const QString& newName);
    void fileReloadRequested();
    void fileDropped(const QString& path);
    void documentCloseRequested(DocumentView* document);
    void closeSavedDocumentsRequested();
    void closeOtherDocumentsRequested(DocumentView* document);
    void closeDocumentsToRightRequested(DocumentView* document);
    void documentPinToggleRequested(DocumentView* document);

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

  private:
    QList<QAction*> helpActions_;
    void showMessage(MessageKind kind, const QString& title, const QString& text);
    void requestNewDocument();
    void printDocuments(bool all);
    void createWindowChrome();
    void createActions();
    void restoreWindowPresentation(Qt::WindowStates state, const QRect& normalBounds);
    void createSettingsPage();
    void createCommandBar();
    void applyMenuVisibilitySettings();
    void updateCommandBarVisibility();
    void createStatusBar();
    void configureEditor(DocumentView* document);
    void insertDocument(DocumentView* document, int index);
    void transferEditor(DocumentView* document, MainWindow& target, int index);
    void unlinkDocument(DocumentView* document);
    void saveDocumentPanels();
    void handleActiveTabChanged(int index);
    void switchDocumentPanels(DocumentView* document);
    void handleTabMoved(int from, int to);
    void updateTabPresentation(DocumentView* document);
    void updateWindowTitle();
    void updateStatusBar();
    void updateCursorPosition();
    void updateTextStatistics(const DocumentView& document);
    void scheduleEditorShadowUpdate();
    void updateEditActions();
    void showFilePathStatusMenu();
    void updateFileChangeIndicator();
    void showFileNotification(const QString& message);
    void showSaveRequiredNotification();
    void dismissSaveRequiredNotification();
    void positionSaveRequiredNotification();
    void showZoomStatusMenu();
    void refreshZoomMenuInputAppearance();
    void showEncodingStatusMenu();
    void showLineEndingStatusMenu();
    void showStatusMenu(QMenu* menu, QLabel* anchor);
    void populateEncodingMenu(QMenu& menu, bool reload);
    void populateRecentDocumentsMenu(QMenu& menu);
    void copyActiveDocumentPath();
    void copyActiveDocumentName();
    void renameActiveDocumentFile();
    void openActiveDocumentFolder();
    void showEditorContextMenu(const QPoint& position);
    void showFindDialog();
    void showReplaceDialog();
    [[nodiscard]] QRect editorPanelArea() const;
    void updateEditorPanelMinimum();
    void positionFindPanel();
    void positionDocumentActionPanels();
    void updateFileRenameValidation();
    void positionFileNotification();
    void positionUpdateNotification();
    void showSearchNotification(const QString& message);
    void positionSearchNotification();
    void findNext();
    void findPrevious();
    bool findText(const QString& text, SearchDirection direction, bool caseSensitive,
                  bool wholeWords, bool showNotFoundMessage = true);
    void replaceText(const QString& text, const QString& replacement, bool caseSensitive,
                     bool wholeWords);
    void replaceAllText(const QString& text, const QString& replacement, bool caseSensitive,
                        bool wholeWords);
    [[nodiscard]] bool selectionMatches(const QString& text, bool caseSensitive,
                                        bool wholeWords) const;
    void goToLine();
    void chooseFont();
    void chooseLineNumberFont();
    void chooseInterfaceFont();
    void chooseStatusBarFont();
    void chooseActiveTabFont();
    void chooseInactiveTabFont();
    void chooseContextMenuFont();
    void chooseInactiveContextMenuFont();
    void chooseNotificationFont();
    void chooseToolTipFont();
    void applyCornerRadiusSettings();
    void applyAppearanceSettings(bool themeChanged = false);
    void applyStatusBarColors();
    void applyThemeAppearance();
    [[nodiscard]] QColor editorTextColor(ApplicationTheme theme = applicationTheme()) const;
    [[nodiscard]] QColor lineNumberTextColor(ApplicationTheme theme = applicationTheme()) const;
    [[nodiscard]] QColor statusTextColor(ApplicationTheme theme = applicationTheme()) const;
    [[nodiscard]] QColor notificationTextColor(ApplicationTheme theme = applicationTheme()) const;
    [[nodiscard]] QColor editorTopBackgroundColor() const;
    [[nodiscard]] QColor statusBarBackgroundColor() const;
    void applyPanelBackgroundColors();
    void updateEditorShadowOverlay();
    void applyStatusBarFont(const QFont& font);
    void setZoomPercent(int percent);
    void applyViewSettings(TextEditor* editor);
    void activateNextTab();
    void activatePreviousTab();
    [[nodiscard]] QString encodingLabel(core::TextEncoding encoding) const;
    [[nodiscard]] QString lineEndingLabel(core::LineEnding lineEnding) const;

    QStackedWidget* workspaceStack_ = nullptr;
    QPointer<QWidget> settingsReturnFocus_;
    QPointer<DocumentView> settingsReturnDocument_;
    QPoint settingsReturnScroll_;
    bool settingsRenameWasVisible_ = false;
    QString settingsRenameInput_;
    QStackedWidget* documentStack_ = nullptr;
    TitleBar* titleBar_ = nullptr;
    DocumentTabBar* tabBar_ = nullptr;
    CommandBar* commandBar_ = nullptr;
    WindowFrameController* windowFrameController_ = nullptr;
    TextEditor* editor_ = nullptr;
    EditorShadowOverlay* editorShadowOverlay_ = nullptr;
    bool editorShadowUpdatePending_ = false;
    QPointer<TextEditor> interactiveResizeEditor_;
    FindReplaceDialog* findDialog_ = nullptr;
    DocumentActionPanel* goToLinePanel_ = nullptr;
    DocumentActionPanel* renameFilePanel_ = nullptr;
    DocumentPanelPosition findPanelPosition_;
    DocumentPanelPosition goToLinePanelPosition_;
    QFileSystemWatcher* renameDirectoryWatcher_ = nullptr;
    InAppMessageDialog* messageDialog_ = nullptr;
    SettingsPage* settingsPage_ = nullptr;
    // Навигация хранится здесь только пока сама страница освобождена.
    QVariantMap settingsPageNavigation_;
    QLabel* filePathLabel_ = nullptr;
    QLabel* fileChangeLabel_ = nullptr;
    QLabel* positionLabel_ = nullptr;
    QLabel* characterCountLabel_ = nullptr;
    QLabel* wordCountLabel_ = nullptr;
    QLabel* lineCountLabel_ = nullptr;
    struct DisplayedStatistics {
        int line = -1;
        int column = -1;
        int characters = -1;
        int words = -1;
        int lines = -1;
        bool selection = false;
    } displayed_;
    QLabel* inputModeLabel_ = nullptr;
    QLabel* zoomLabel_ = nullptr;
    QLabel* encodingLabel_ = nullptr;
    QLabel* lineEndingLabel_ = nullptr;
    QStringList recentDocuments_;
    QMenu* zoomMenu_ = nullptr;
    QSlider* zoomSlider_ = nullptr;
    QSpinBox* zoomPercentInput_ = nullptr;
    QMenu* filePathStatusMenu_ = nullptr;
    QMenu* fileChangeMenu_ = nullptr;
    QMenu* encodingStatusMenu_ = nullptr;
    QMenu* lineEndingStatusMenu_ = nullptr;
    TransientNotification* saveRequiredNotification_ = nullptr;
    TransientNotification* searchNotification_ = nullptr;
    TransientNotification* updateNotification_ = nullptr;
    TransientNotification* fileNotification_ = nullptr;

    QAction* undoAction_ = nullptr;
    QAction* selectAllAction_ = nullptr;
    QAction* cutAction_ = nullptr;
    QAction* copyAction_ = nullptr;
    QAction* pasteAction_ = nullptr;
    QAction* deleteAction_ = nullptr;
    QAction* rightToLeftAction_ = nullptr;
    QAction* wordWrapAction_ = nullptr;
    QAction* fontAction_ = nullptr;
    QAction* lineNumberFontAction_ = nullptr;
    QAction* interfaceFontAction_ = nullptr;
    QAction* statusBarFontAction_ = nullptr;
    QAction* activeTabFontAction_ = nullptr;
    QAction* inactiveTabFontAction_ = nullptr;
    QAction* contextMenuFontAction_ = nullptr;
    QAction* inactiveContextMenuFontAction_ = nullptr;
    QAction* notificationFontAction_ = nullptr;
    QAction* toolTipFontAction_ = nullptr;
    QAction* lineNumbersAction_ = nullptr;
    QAction* currentLineHighlightAction_ = nullptr;
    QAction* statusBarAction_ = nullptr;
    QAction* fullScreenAction_ = nullptr;
    QAction* alwaysOnTopAction_ = nullptr;
    QAction* closeDocumentPanelsOnSwitchAction_ = nullptr;
    QAction* copyFilePathAction_ = nullptr;
    QAction* copyFileNameAction_ = nullptr;
    QAction* renameFileAction_ = nullptr;
    QAction* reloadFileAction_ = nullptr;
    QMenu* reloadEncodingMenu_ = nullptr;
    QAction* openFileFolderAction_ = nullptr;
    QHash<core::TextEncoding, QAction*> encodingActions_;
    QAction* crlfAction_ = nullptr;
    QAction* lfAction_ = nullptr;
    QAction* crAction_ = nullptr;

    QString lastSearchText_;
    bool lastSearchCaseSensitive_ = false;
    bool lastSearchWholeWords_ = false;
    enum class FileChange { None, Pending, Notified };
    struct DocumentPanelState {
        FileChange fileChange = FileChange::None;
        FindReplaceDialog::DocumentState search;
        QString lineInput;
        bool lineVisible = false;
        QString lastSearchText;
        bool lastSearchCaseSensitive = false;
        bool lastSearchWholeWords = false;
    };
    // Активная панель хранится в виджетах, при переключении её состояние передаётся документу.
    QHash<DocumentView*, DocumentPanelState> documentPanels_;
    QPointer<DocumentView> panelDocument_;
    QElapsedTimer newDocumentRequestClock_;
    QFont baseFont_;
    QFont lineNumberFont_;
    QFont notificationFont_;
    int zoomPercent_ = 100;
    // Снимок для возврата из полноэкранного режима, без записи на диск.
    Qt::WindowStates windowStateBeforeFullScreen_ = Qt::WindowNoState;
    QRect normalGeometryBeforeFullScreen_;
    std::function<bool()> closeRequestHandler_;
    std::function<bool()> settingsSaveHandler_;
};

} // namespace notex::ui
