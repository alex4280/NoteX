#pragma once

#include <QWidget>

namespace notex::ui {

// Настройки переходов сгруппированы по элементам; применяются к следующим
// переходам во всех окнах без перезапуска программы.
class AnimationSettingsPage final : public QWidget {
    Q_OBJECT
  public:
    explicit AnimationSettingsPage(QWidget* parent = nullptr);
};

} // namespace notex::ui
