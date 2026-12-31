#pragma once

#include <QRect>
#include <QVariantMap>
#include <QWidget>

class QAction;
class QKeyEvent;
class QPaintEvent;
class QShowEvent;
class QAbstractButton;
class QGraphicsOpacityEffect;
class QMenu;
class QPropertyAnimation;
class QVariantAnimation;
class QVBoxLayout;

namespace notex::ui {

class FindPanelLineEdit;

enum class SearchDirection {
    Forward,
    Backward,
};

// Встроенная панель хранит параметры общего поиска и замены.
class FindReplaceDialog final : public QWidget {
    Q_OBJECT

  public:
    struct DocumentState {
        QString findText;
        QString replacement;
        bool expanded = false;
        bool visible = false;
    };
    explicit FindReplaceDialog(QWidget* parent = nullptr);

    void showForFind(const QString& selectedText);
    void showForReplace(const QString& selectedText);
    void refreshAppearance();
    [[nodiscard]] QSize expandedPanelSize() const;
    [[nodiscard]] QRect panelRect() const noexcept;
    [[nodiscard]] bool cyclicSearchEnabled() const noexcept;
    // Только переключатели поиска, без текста запросов и замены.
    [[nodiscard]] QVariantMap settingsValues() const;
    void restoreSettings(const QVariantMap& values);
    // Содержимое панели принадлежит документу; переключатели поиска общие для окна.
    [[nodiscard]] DocumentState documentState() const;
    void restoreDocumentState(const DocumentState& state);

  signals:
    void findRequested(const QString& text, SearchDirection direction, bool caseSensitive,
                       bool wholeWords);
    void findAllRequested(const QString& text, bool caseSensitive, bool wholeWords);
    void searchParametersChanged();
    void replaceRequested(const QString& text, const QString& replacement, bool caseSensitive,
                          bool wholeWords);
    void replaceAllRequested(const QString& text, const QString& replacement, bool caseSensitive,
                             bool wholeWords);

  protected:
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;

  private:
    void showWithSelection(const QString& selectedText);
    void setExpanded(bool expanded);
    void applyExpansionProgress(qreal progress);
    [[nodiscard]] int expandedContentHeight() const;
    void dismissAnimated();
    void updateButtons();

    FindPanelLineEdit* findEdit_ = nullptr;
    FindPanelLineEdit* replaceEdit_ = nullptr;
    QAction* cyclicAction_ = nullptr;
    QAction* caseAction_ = nullptr;
    QAction* wholeWordAction_ = nullptr;
    QMenu* filterMenu_ = nullptr;
    QAbstractButton* findAllButton_ = nullptr;
    QAbstractButton* nextButton_ = nullptr;
    QAbstractButton* previousButton_ = nullptr;
    QAbstractButton* disclosureButton_ = nullptr;
    QAbstractButton* closeButton_ = nullptr;
    QWidget* expandedContent_ = nullptr;
    QVBoxLayout* layout_ = nullptr;
    QGraphicsOpacityEffect* opacityEffect_ = nullptr;
    QPropertyAnimation* fadeAnimation_ = nullptr;
    QVariantAnimation* expansionAnimation_ = nullptr;
    qreal expansionProgress_ = 0.0;
    int shadowExtent_ = 6;
    QAbstractButton* replaceButton_ = nullptr;
    QAbstractButton* replaceAllButton_ = nullptr;
    QAbstractButton* filterButton_ = nullptr;
};

} // namespace notex::ui
