#pragma once

#include <QLabel>

#include <memory>

class QTextLayout;

namespace notex::ui {

// Обычный текст сообщения с переносами, выделением и отступами по видимым буквам.
// Служебные поля шрифта не входят в высоту; между строками по высоте заглавных и цифр — 10 px.
// Строки имеют общий шаг базовой линии независимо от регистра букв и знаков в тексте.
// Нижний выступ измеряется отдельно: отступ карточки считают от основной линии букв.
class MessageTextLabel final : public QLabel {
  public:
    explicit MessageTextLabel(QWidget* parent);
    ~MessageTextLabel() override;

    [[nodiscard]] int naturalTextWidth() const;
    [[nodiscard]] int firstLineHeight(int width) const;
    [[nodiscard]] int bottomOverhang(int width) const;
    [[nodiscard]] int heightForWidth(int width) const override;
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

  protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

  private:
    void prepareLayout(int width) const;
    [[nodiscard]] int textPosition(const QPointF& position) const;
    void copySelection();

    mutable std::unique_ptr<QTextLayout> layout_;
    mutable QString layoutText_;
    mutable QFont layoutFont_;
    mutable int layoutWidth_ = -1;
    mutable qreal layoutDpr_ = 0;
    mutable int textHeight_ = 0;
    mutable int firstLineHeight_ = 0;
    mutable int bottomOverhang_ = 0;
    int selectionAnchor_ = 0;
};

} // namespace notex::ui
