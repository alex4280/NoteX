#pragma once
#include <QColor>
#include <QHash>
#include <QPointer>
#include <QStringList>
#include <QVariantMap>
#include <QWidget>
#include <functional>
class QAction;
class QApplication;
class QFont;
class QLineEdit;
class QHBoxLayout;
class QListWidget;
class QListWidgetItem;
class QStackedWidget;
class QScrollArea;
class QPushButton;
class QVBoxLayout;
namespace notex::ui {
class TitleBar;
class SettingsSection;
// Встроенная навигация и редакторы. Значения принадлежат QAction, окнам и QApplication.
class SettingsPage final : public QWidget {
    Q_OBJECT
  public:
    SettingsPage(QAction* wordWrapAction, QAction* fontAction, QAction* lineNumberFontAction,
                 QAction* lineNumbersAction, QAction* currentLineHighlightAction,
                 QAction* statusBarAction, QAction* interfaceFontAction,
                 QAction* statusBarFontAction, QAction* activeTabFontAction,
                 QAction* inactiveTabFontAction, QAction* contextMenuFontAction,
                 QAction* inactiveContextMenuFontAction, QAction* notificationFontAction,
                 QAction* toolTipFontAction, QAction* closeDocumentPanelsOnSwitchAction,
                 TitleBar* titleBar, QWidget* parent = nullptr);
    void refreshCornerRadiusValues(const QApplication& application);
    void editColor(const QString& title, const QColor& initial,
                   std::function<void(const QColor&)> apply);
    void editFont(const QString& title, const QFont& initial, const QColor& color,
                  std::function<void(const QFont&, const QColor&)> apply, bool editColor = true);
    void showChanges();
    void returnToCategory();
    void openSection(SettingsSection* section);
    [[nodiscard]] SettingsSection* currentSection() const noexcept;
    // Только навигация: значения параметров не копируются в снимок страницы.
    [[nodiscard]] QVariantMap navigationState() const;
    void restoreNavigationState(const QVariantMap& state);
  signals:
    void backRequested();

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

  private:
    struct SearchEntry {
        QPointer<QWidget> control;
        QString title;
        QString path;
        QString description;
        int category = 0;
        QString controlName;
        QStringList sectionNames;
    };
    struct SectionLocation {
        SettingsSection* parent = nullptr;
        int category = 0;
        QPointer<QScrollArea> page;
        int restoredScroll = 0;
    };
    void addToggle(QVBoxLayout* layout, QAction* action, const QString& objectName,
                   const QString& description = {});
    void indexSettings();
    void observeSections(QWidget* root, SettingsSection* owner = nullptr);
    void prepareSectionContent(QWidget* content);
    [[nodiscard]] QList<SettingsSection*> sectionPath(SettingsSection* section) const;
    [[nodiscard]] SettingsSection* sectionForControl(QWidget* control) const;
    void restoreSectionPath(const QStringList& names);
    void updateBreadcrumbs();
    void updateBreadcrumbLayout();
    void navigateBreadcrumb(int index);
    void clearEditors();
    void search(const QString& query);
    void cancelSearch();
    void showSearchResults();
    void showCategory(int row);
    void updateCategoryWidth();
    void activateResult(QListWidgetItem* item);
    void pushEditor(const QString& title, QWidget* editor);
    void popEditor();
    void refreshBackgroundColor();
    void restoreCategoryScroll();
    QListWidget* categories_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    int developerCategory_ = 0;
    QWidget* changesReport_ = nullptr;
    QStackedWidget* rightStack_ = nullptr;
    QLineEdit* search_ = nullptr;
    QListWidget* results_ = nullptr;
    QList<SearchEntry> entries_;
    QString lastSearch_;
    QList<int> matchingEntries_;
    // Единственный текущий путь; кнопки пути и показанная страница производны от него.
    QList<SettingsSection*> currentSections_;
    QHash<SettingsSection*, SectionLocation> sectionLocations_;
    QVariantMap restoredSectionStates_;
    QList<QWidget*> editorPages_;
    QWidget* breadcrumbs_ = nullptr;
    QHBoxLayout* breadcrumbRowLayout_ = nullptr;
    QHBoxLayout* breadcrumbLayout_ = nullptr;
    QList<QPushButton*> breadcrumbButtons_;
    QList<QWidget*> breadcrumbSeparators_;
    QPushButton* breadcrumbOverflow_ = nullptr;
    QWidget* breadcrumbOverflowSeparator_ = nullptr;
    QHash<int, int> restoredScroll_;
    int beforeSearchCategory_ = -1;
    int beforeSearchScroll_ = 0;
    QStringList beforeSearchSections_;
    QString resultQuery_;
    int resultScroll_ = 0;
    int resultRow_ = -1;
};
} // namespace notex::ui
