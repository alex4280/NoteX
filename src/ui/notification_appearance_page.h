#pragma once

#include "ui/notification_appearance_settings.h"

#include <QWidget>

#include <functional>
#include <vector>

class QAction;
class QFormLayout;
class QVBoxLayout;

namespace notex::ui {
class SettingsSurfaceSample;

enum class PopupAppearanceTarget { Notifications, ToolTips };

// Общий редактор независимых настроек уведомлений и подсказок с живым образцом.
class NotificationAppearancePage final : public QWidget {
    Q_OBJECT
  public:
    explicit NotificationAppearancePage(
        QAction* fontAction, QWidget* parent,
        PopupAppearanceTarget target = PopupAppearanceTarget::Notifications);

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

  private:
    void addSurface(QVBoxLayout* layout);
    void addColor(QFormLayout* form, const QString& title, const QString& id,
                  std::function<QColor(const NotificationAppearance&)> getter,
                  std::function<void(NotificationAppearance&, const QColor&)> setter);
    void change(const std::function<void(NotificationAppearance&)>& setter);
    void refresh();
    void updatePreview();
    [[nodiscard]] NotificationAppearance currentAppearance() const;

    PopupAppearanceTarget target_;
    QString prefix_;
    SettingsSurfaceSample* preview_ = nullptr;
    std::vector<std::function<void(const NotificationAppearance&)>> refreshers_;
};

} // namespace notex::ui
