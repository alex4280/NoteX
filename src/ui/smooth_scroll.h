#pragma once

#include <QList>
#include <QString>
#include <QVariantAnimation>
#include <functional>

class QAbstractScrollArea;
class QApplication;
class QTabBar;
class QWidget;

namespace notex::ui {

// Профиль относится к месту интерфейса; окна и документы используют общие настройки сеанса.
struct ScrollProfile final {
    QString id;
    QString label;
    Qt::Orientations directions = Qt::Vertical | Qt::Horizontal;
};
struct ScrollSettings final {
    bool enabled = true;
    int durationMs = 200;
    int step = 100;
};
[[nodiscard]] const QList<ScrollProfile>& scrollProfiles();
[[nodiscard]] ScrollSettings scrollSettings(const QString& profile, Qt::Orientation direction);
void setScrollSettings(const QString& profile, Qt::Orientation direction, ScrollSettings settings);
void resetScrollSettings();
[[nodiscard]] QVariantMap scrollSettingsValues();
[[nodiscard]] QWidget* createScrollSettingsPage(QWidget* parent,
                                                std::function<void()> openAnimations);
[[nodiscard]] QString scrollSectionProfile(const QString& sectionName);

// Общая браузерная кривая. В кадре меняется только позиция; настроек и текста здесь не читаем.
// Тачпад передаёт готовые пиксели без дополнительной анимации. Объект не запускает таймер в
// простое.
class SmoothScrollAnimation final : public QVariantAnimation {
  public:
    SmoothScrollAnimation(Qt::Orientation direction, QObject* parent,
                          std::function<void(int)> writePosition);
    ~SmoothScrollAnimation() override;
    void moveBy(qreal distance, const ScrollSettings& settings, int current, int minimum,
                int maximum, bool pixelInput = false);
    void finish();

  private:
    std::function<void(int)> writePosition_;
};

// Вызывать после установки собственных полос. Повторный вызов с тем же профилем безопасен.
void installSmoothScroll(QAbstractScrollArea& area, const QString& profile);
void finishSmoothScroll(QAbstractScrollArea& area);
void installSmoothTabScroll(QTabBar& tabs, const QString& profile,
                            std::function<void(int)> scrollPixels = {});
void stopSmoothTabScroll(QTabBar& tabs);
// Стиль разрешает пиксельное движение только во время нашего события, сохраняя
// штатное колесо Qt, когда вкладки целиком помещаются в окне.
[[nodiscard]] bool isSmoothTabScrollEvent(const QTabBar& tabs);

} // namespace notex::ui
