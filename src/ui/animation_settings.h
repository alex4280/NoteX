#pragma once

#include <QEasingCurve>
#include <QVariantMap>

class QApplication;
class QVariantAnimation;

namespace notex::ui {

// Единые параметры всех переходов NoteX. Нулевое время означает
// мгновенный переход с обычным завершением и сигналом finished.
enum class AnimationRole {
    TabInsertion,
    TabRemoval,
    TabReorder,
    TabSeparator,
    MinimizeHighlight,
    MaximizeHighlight,
    CloseHighlight,
    VerticalScrollBar,
    HorizontalScrollBar,
    ScrollBarCorner,
    FindShow,
    FindHide,
    FindExpand,
    FindCollapse,
    GoToLineShow,
    GoToLineHide,
    RenameShow,
    RenameHide,
    MessageShow,
    MessageHide,
    NotificationShow,
    NotificationHide,
    QtWidget,
    SettingsSection,
    SettingsCategory,
    SettingsResult,
    SettingsVerticalScrollBar,
    SettingsHorizontalScrollBar,
    SettingsScrollBarCorner,
    SettingsCardHover,
    Count
};

struct AnimationSettings final {
    bool enabled = true;
    int durationMs = 100;
    QEasingCurve::Type easing = QEasingCurve::Linear;
};

[[nodiscard]] QString animationSettingId(AnimationRole role);
[[nodiscard]] QString animationLabel(AnimationRole role);
[[nodiscard]] AnimationSettings defaultAnimationSettings(const QApplication& application,
                                                         AnimationRole role);
[[nodiscard]] AnimationSettings animationSettings(const QApplication& application,
                                                  AnimationRole role);
void setAnimationSettings(QApplication& application, AnimationRole role,
                          const AnimationSettings& settings);
[[nodiscard]] bool animationsEnabled(const QApplication& application);
void setAnimationsEnabled(QApplication& application, bool enabled);
[[nodiscard]] int animationDuration(const QApplication& application, AnimationRole role);
// fraction сохраняет скорость прерванного перехода.
void configureAnimation(QVariantAnimation& animation, AnimationRole role, qreal fraction = 1.0);

// Задержки подсказок и мигание курсора исходно берутся из текущего Qt/окружения.
void initializeAnimationSettings(QApplication& application);
[[nodiscard]] QVariantMap defaultAnimationTiming(const QApplication& application);
[[nodiscard]] QVariantMap animationTiming(const QApplication& application);
void setAnimationTiming(QApplication& application, const QVariantMap& values);
[[nodiscard]] QVariantMap defaultQtAnimationEffects(const QApplication& application);
[[nodiscard]] QVariantMap qtAnimationEffects(const QApplication& application);
void setQtAnimationEffects(QApplication& application, const QVariantMap& values);
void applyAnimationEnvironment(const QApplication& application);
[[nodiscard]] QVariantMap animationSettingsValues(const QApplication& application);
void resetAnimationSettings(QApplication& application);

} // namespace notex::ui
