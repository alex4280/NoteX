#pragma once

#include <QColor>
#include <QFont>
#include <QTextEdit>
#include <QTimer>

class QKeyEvent;
class QPaintEvent;
class QResizeEvent;
class QShowEvent;

namespace notex::ui {

class EditorCornerOverlay;
class LineNumberArea;
class SearchResultHighlighter;

// Поле редактирования использует штатную попиксельную прокрутку Qt и дополняет её номерами строк
// и закруглёнными углами без видимой рамки.
class TextEditor final : public QTextEdit {
    Q_OBJECT

  public:
    explicit TextEditor(QWidget* parent = nullptr);

    void setTextDirection(Qt::LayoutDirection direction);
    [[nodiscard]] Qt::LayoutDirection textDirection() const;
    void setLineNumbersVisible(bool visible);
    [[nodiscard]] bool lineNumbersVisible() const noexcept;
    void setLineNumberAppearance(const QFont& font, const QColor& color);
    void setTextColor(const QColor& color);
    void setCurrentLineHighlightEnabled(bool enabled);
    [[nodiscard]] bool currentLineHighlightEnabled() const noexcept;
    // Подсвечивает совпадения без изменения текста и истории отмены.
    void setSearchHighlights(const QString& text, bool caseSensitive, bool wholeWords);
    void clearSearchHighlights();
    void setInteractiveResizeActive(bool active);
    void applyCornerRadiusSettings();
    void applyAppearanceSettings();
    void applyThemeAppearance(const QColor& text, const QColor& lineNumbers);
    // Цвета соседних панелей за скруглениями редактора.
    void setCornerBackgroundColors(const QColor& top, const QColor& bottom);
    [[nodiscard]] QColor topCornerBackgroundColor() const;
    [[nodiscard]] QColor bottomCornerBackgroundColor() const;

  public slots:
    // Умное копирование меняет только буфер обмена; вырезание остаётся штатным.
    void copy();

  signals:
    void overwriteModeChanged(bool overwriteMode);

  protected:
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    bool viewportEvent(QEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void scrollContentsBy(int dx, int dy) override;
    void showEvent(QShowEvent* event) override;

  private:
    friend class EditorCornerOverlay;
    friend class LineNumberArea;

    [[nodiscard]] int lineNumberAreaWidth() const;
    void updateLineNumberAreaGeometry();
    void updateLineNumberAreaWidth();
    void updateViewportPadding();
    void paintLineNumberArea(QPaintEvent* event);
    [[nodiscard]] QRectF currentVisualLineRect() const;
    void updateCurrentLineHighlight();
    void updateEditorOverlayGeometry();
    void updateEditorStyleSheet();
    [[nodiscard]] QRect caretPaintRect(QRect caret) const;
    void updateCaret();
    void restartCaretBlink();

    LineNumberArea* lineNumberArea_ = nullptr;
    SearchResultHighlighter* searchHighlighter_ = nullptr;
    EditorCornerOverlay* cornerOverlay_ = nullptr;
    // Визуальная фаза каретки использует системную частоту мигания Qt.
    QTimer caretBlinkTimer_;
    bool caretVisible_ = true;
    bool paddingUpdatePending_ = false;
    bool dragCursorActive_ = false;
    QFont lineNumberFont_;
    QColor lineNumberTextColor_;
    QColor textColor_{QStringLiteral("#0b0b0b")};
    QColor topCornerBackgroundColor_;
    QColor bottomCornerBackgroundColor_;
    bool updatingViewportPadding_ = false;
    bool lineNumbersVisible_ = true;
    bool currentLineHighlightEnabled_ = false;
    bool interactiveResizeActive_ = false;
};

} // namespace notex::ui
