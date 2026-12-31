#pragma once

#include "ui/notification_appearance_settings.h"

#include <QColor>
#include <QFont>
#include <QWidget>

class QLabel;
class QPropertyAnimation;
class QTimer;

namespace notex::ui {

enum class AnimationRole;

// Неблокирующее уведомление поверх главного окна с автоматическим закрытием.
class TransientNotification final : public QWidget {
  public:
    explicit TransientNotification(QWidget* parent);

    void setMessage(const QString& message);
    void setTextAppearance(const QFont& font, const QColor& color);
    void setCornerRadius(qreal radius);
    void refreshAppearance();
    void showAnimated();
    void dismissAnimated();
    // Скрывает уведомление сразу, когда оно перестало относиться к активному документу.
    void dismissImmediately();
    [[nodiscard]] bool isDismissing() const noexcept;

  protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    void updateSize();
    void startFade(qreal targetOpacity, AnimationRole role, bool hideWhenFinished);

    QLabel* messageLabel_ = nullptr;
    QPropertyAnimation* fadeAnimation_ = nullptr;
    QTimer* hideTimer_ = nullptr;
    NotificationAppearance appearance_;
    bool hideWhenFadeFinishes_ = false;
};

} // namespace notex::ui
