#pragma once

#include "ui/message_appearance_settings.h"

#include <QImage>
#include <QList>
#include <QPointer>
#include <QWidget>

#include <initializer_list>
#include <optional>

class QAbstractButton;
class QBoxLayout;
class QEventLoop;
class QLabel;
class QScrollArea;
class QSpacerItem;
class QTimer;
class QGraphicsOpacityEffect;
class QPainter;
class QVariantAnimation;

namespace notex::ui {

class MessageTextLabel;

// Карточка сообщения внутри своего окна: общий вид и поведение для разных действий UI.
// Результаты кнопок задаёт вызывающий код; диалог ничего не знает о документах и файлах.
class InAppMessageDialog final : public QWidget {
    Q_OBJECT

  public:
    struct Button final {
        QString text;
        int result;
    };

    // Без parent показывает ту же карточку отдельно (например, при ошибке запуска).
    explicit InAppMessageDialog(QWidget* parent = nullptr);
    ~InAppMessageDialog() override;
    void setKind(MessageKind kind);
    // На время показа помещает форму в карточку. Вызывающий код владеет формой.
    [[nodiscard]] bool execForm(const QString& title, const QString& message, QWidget& form,
                                const QString& acceptText);
    void setFormAcceptEnabled(bool enabled);
    [[nodiscard]] bool isActive() const noexcept { return eventLoop_ != nullptr; }

    // Ждёт ответа через обработку событий Qt, блокируя только действия в своём окне.
    // Кнопки управления окном доступны; сворачивание сохраняет открытое сообщение.
    // Escape, повторное закрытие окна и его скрытие (кроме сворачивания) возвращают cancelResult.
    // Эффекты фона задаются отдельно для этого вида сообщения; по умолчанию выключены.
    [[nodiscard]] int exec(const QString& title, const QString& message,
                           std::initializer_list<Button> buttons, int defaultResult,
                           int cancelResult);

    // Отмена не возвращает введённое значение и не запускает действие вызывающего кода.
    [[nodiscard]] std::optional<QString> getText(const QString& title, const QString& label,
                                                 const QString& initialText,
                                                 const QString& acceptText);
    [[nodiscard]] std::optional<int> getInt(const QString& title, const QString& label,
                                            int initialValue, int minimum, int maximum,
                                            const QString& acceptText);

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

  private:
    void finish(int result);
    [[nodiscard]] int run(const QString& title, const QString& message,
                          std::initializer_list<Button> buttons, int defaultResult,
                          int cancelResult);
    void clearInput();
    void styleInput();
    void applyAppearance();
    void refreshBackdrop();
    void paintBackdrop(QPainter& painter);
    void updateWindowControlMask();
    void focusInputOrDefaultButton();
    void positionCard();
    void focusControl(bool next);
    [[nodiscard]] bool belongsToHost(const QObject* object) const;

    QWidget* card_ = nullptr;
    MessageTextLabel* titleLabel_ = nullptr;
    MessageTextLabel* messageLabel_ = nullptr;
    QScrollArea* messageArea_ = nullptr;
    QBoxLayout* buttonLayout_ = nullptr;
    QBoxLayout* cardLayout_ = nullptr;
    QBoxLayout* controlsLayout_ = nullptr;
    QSpacerItem* titleMessageGap_ = nullptr;
    QSpacerItem* messageControlsGap_ = nullptr;
    QBoxLayout* cardOuterLayout_ = nullptr;
    QScrollArea* cardArea_ = nullptr;
    QWidget* cardContent_ = nullptr;
    QWidget* input_ = nullptr;
    bool formActive_ = false;
    bool acceptingChoice_ = false;
    QList<QAbstractButton*> buttons_;
    QAbstractButton* defaultButton_ = nullptr;
    // Указатель на локальный цикл exec одновременно является признаком активного диалога.
    QEventLoop* eventLoop_ = nullptr;
    // Ответ также отмечает фазу исчезновения: повторные действия уже не меняют его.
    std::optional<int> result_;
    int cancelResult_ = 0;
    MessageKind kind_ = MessageKind::UnsavedChanges;
    MessageAppearance appearance_;
    // Полный фон пропускает мышь; маска карточки отдельно оставляет доступ к кнопкам окна.
    QPointer<QWidget> backdrop_;
    QImage backdropImage_;
    QTimer* backdropTimer_ = nullptr;
    QGraphicsOpacityEffect* cardOpacity_ = nullptr;
    QVariantAnimation* appearanceAnimation_ = nullptr;
};

} // namespace notex::ui
