#pragma once

#include <QWidget>

class QAbstractButton;
class QGraphicsOpacityEffect;
class QHBoxLayout;
class QLabel;
class QVBoxLayout;
class QPropertyAnimation;

namespace notex::ui {

class FindPanelLineEdit;

// Немодальный ввод для перехода к строке и переименования активного документа.
class DocumentActionPanel final : public QWidget {
    Q_OBJECT

  public:
    enum class Mode { GoToLine, RenameFile };
    explicit DocumentActionPanel(Mode mode, QWidget* parent);
    void showForLine(int currentLine, int maximumLine);
    void showForFile(const QString& fileName);
    void setMaximumLine(int maximumLine);
    void setAvailableWidth(int width);
    void setValidationError(const QString& error);
    [[nodiscard]] QString fileName() const;
    [[nodiscard]] QString inputText() const;
    [[nodiscard]] bool isDismissing() const;
    void restoreForLine(const QString& text, int maximumLine, bool visible);
    void refreshAppearance();
    [[nodiscard]] QRect panelRect() const noexcept;

  signals:
    void lineRequested(int line);
    void renameRequested(const QString& name);
    void fileNameChanged(const QString& name);
    void dismissed();

  protected:
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void hideEvent(QHideEvent* event) override;

  private:
    void showInput();
    void submit();
    void dismissAnimated();
    void updateButton();
    void updatePanelSize();

    Mode mode_;
    FindPanelLineEdit* input_ = nullptr;
    QAbstractButton* submitButton_ = nullptr;
    QAbstractButton* closeButton_ = nullptr;
    QVBoxLayout* layout_ = nullptr;
    QLabel* errorLabel_ = nullptr;
    QGraphicsOpacityEffect* opacityEffect_ = nullptr;
    QPropertyAnimation* fadeAnimation_ = nullptr;
    int maximumLine_ = 1;
    int shadowExtent_ = 0;
};

} // namespace notex::ui
