#include "ui/animation_settings.h"

#include <QApplication>
#include <QCoreApplication>
#include <QStyle>
#include <QVariantAnimation>

#include <algorithm>
#include <array>

namespace notex::ui {
namespace {

constexpr char kEnabled[] = "notexAnimationsEnabled";
constexpr char kTiming[] = "notexAnimationTiming";
constexpr char kEffects[] = "notexQtAnimationEffects";
constexpr char kEnvironment[] = "notexAnimationEnvironmentDefaults";

struct Definition final {
    const char* id;
    const char* label;
    int duration;
    QEasingCurve::Type easing;
};

constexpr std::array<Definition, static_cast<int>(AnimationRole::Count)> kDefinitions{{
    {"tabInsertion", "Создание вкладки", 160, QEasingCurve::Linear},
    {"tabRemoval", "Закрытие вкладки", 140, QEasingCurve::OutCubic},
    {"tabReorder", "Перестановка вкладок при перетаскивании", 250, QEasingCurve::Linear},
    {"tabSeparator", "Появление и исчезновение разделителей вкладок", 120, QEasingCurve::OutCubic},
    {"minimizeHighlight", "Подсветка кнопки «Свернуть»", 80, QEasingCurve::InOutSine},
    {"maximizeHighlight", "Подсветка кнопки «Развернуть / восстановить»", 80,
     QEasingCurve::InOutSine},
    {"closeHighlight", "Подсветка кнопки «Закрыть окно»", 80, QEasingCurve::InOutSine},
    {"verticalScrollBar", "Вертикальная полоса прокрутки", 200, QEasingCurve::InOutSine},
    {"horizontalScrollBar", "Горизонтальная полоса прокрутки", 200, QEasingCurve::InOutSine},
    {"scrollBarCorner", "Конечная стрелка между полосами прокрутки", 200, QEasingCurve::InOutSine},
    {"findShow", "Появление поиска и замены", 240, QEasingCurve::OutCubic},
    {"findHide", "Закрытие поиска и замены", 180, QEasingCurve::OutCubic},
    {"findExpand", "Разворачивание строки замены", 220, QEasingCurve::InOutCubic},
    {"findCollapse", "Сворачивание строки замены", 220, QEasingCurve::InOutCubic},
    {"goToLineShow", "Появление перехода к строке", 240, QEasingCurve::OutCubic},
    {"goToLineHide", "Закрытие перехода к строке", 180, QEasingCurve::OutCubic},
    {"renameShow", "Появление переименования файла", 240, QEasingCurve::OutCubic},
    {"renameHide", "Закрытие переименования файла", 180, QEasingCurve::OutCubic},
    {"messageShow", "Появление карточки сообщения и подложки", 100, QEasingCurve::OutCubic},
    {"messageHide", "Закрытие карточки сообщения и подложки", 100, QEasingCurve::OutCubic},
    {"notificationShow", "Появление уведомления", 180, QEasingCurve::OutCubic},
    {"notificationHide", "Закрытие уведомления", 180, QEasingCurve::OutCubic},
    {"qtWidget", "Стандартные элементы Qt и возврат отпущенной вкладки", 200, QEasingCurve::Linear},
    {"settingsSection", "Переход к подразделу настроек", 0, QEasingCurve::OutCubic},
    {"settingsCategory", "Переключение категорий настроек", 0, QEasingCurve::OutCubic},
    {"settingsResult", "Переход к результату поиска настроек", 0, QEasingCurve::OutCubic},
    {"settingsVerticalScrollBar", "Вертикальная прокрутка меню настроек", 200,
     QEasingCurve::InOutSine},
    {"settingsHorizontalScrollBar", "Горизонтальная прокрутка меню настроек", 200,
     QEasingCurve::InOutSine},
    {"settingsScrollBarCorner", "Конечная стрелка прокрутки меню настроек", 200,
     QEasingCurve::InOutSine},
    {"settingsCardHover", "Подсветка карточек и категорий настроек", 50, QEasingCurve::Linear},
}};

constexpr std::array<std::pair<const char*, Qt::UIEffect>, 5> kEffectsList{{
    {"menuAnimate", Qt::UI_AnimateMenu},
    {"menuFade", Qt::UI_FadeMenu},
    {"comboAnimate", Qt::UI_AnimateCombo},
    {"toolTipAnimate", Qt::UI_AnimateTooltip},
    {"toolTipFade", Qt::UI_FadeTooltip},
}};

const Definition& definition(const AnimationRole role) {
    return kDefinitions.at(static_cast<std::size_t>(role));
}

QByteArray propertyName(const AnimationRole role) {
    return QByteArray("notexAnimation_") + definition(role).id;
}

QVariantMap toValues(const AnimationSettings& settings) {
    return {{QStringLiteral("enabled"), settings.enabled},
            {QStringLiteral("durationMs"), settings.durationMs},
            {QStringLiteral("easing"), static_cast<int>(settings.easing)}};
}

} // namespace

QString animationSettingId(const AnimationRole role) {
    return QString::fromLatin1(definition(role).id);
}

QString animationLabel(const AnimationRole role) {
    return QCoreApplication::translate("AnimationSettings", definition(role).label);
}

AnimationSettings defaultAnimationSettings(const QApplication& application,
                                           const AnimationRole role) {
    const auto& item = definition(role);
    const int duration = role == AnimationRole::QtWidget
                             ? application.property(kEnvironment)
                                   .toMap()
                                   .value(QStringLiteral("qtWidgetDurationMs"), item.duration)
                                   .toInt()
                             : item.duration;
    return {true, duration, item.easing};
}

AnimationSettings animationSettings(const QApplication& application, const AnimationRole role) {
    auto result = defaultAnimationSettings(application, role);
    const auto values = application.property(propertyName(role).constData()).toMap();
    result.enabled = values.value(QStringLiteral("enabled"), result.enabled).toBool();
    result.durationMs = values.value(QStringLiteral("durationMs"), result.durationMs).toInt();
    result.easing = static_cast<QEasingCurve::Type>(
        values.value(QStringLiteral("easing"), static_cast<int>(result.easing)).toInt());
    return result;
}

void setAnimationSettings(QApplication& application, const AnimationRole role,
                          const AnimationSettings& settings) {
    auto normalized = settings;
    normalized.durationMs = std::clamp(normalized.durationMs, 0, 5000);
    // Скорость перестановки определяется геометрией слота; переходы Qt имеют свою кривую.
    if (role == AnimationRole::TabReorder || role == AnimationRole::QtWidget ||
        (normalized.easing != QEasingCurve::Linear && normalized.easing != QEasingCurve::OutCubic &&
         normalized.easing != QEasingCurve::InOutCubic &&
         normalized.easing != QEasingCurve::InOutSine)) {
        normalized.easing = defaultAnimationSettings(application, role).easing;
    }
    application.setProperty(propertyName(role).constData(), toValues(normalized));
}

bool animationsEnabled(const QApplication& application) {
    const QVariant value = application.property(kEnabled);
    return !value.isValid() || value.toBool();
}

void setAnimationsEnabled(QApplication& application, const bool enabled) {
    application.setProperty(kEnabled, enabled);
    applyAnimationEnvironment(application);
}

int animationDuration(const QApplication& application, const AnimationRole role) {
    const auto settings = animationSettings(application, role);
    return animationsEnabled(application) && settings.enabled ? settings.durationMs : 0;
}

void configureAnimation(QVariantAnimation& animation, const AnimationRole role,
                        const qreal fraction) {
    const int duration = animationDuration(*qApp, role);
    animation.setDuration(duration == 0 ? 0 : std::max(1, qRound(duration * fraction)));
    animation.setEasingCurve(animationSettings(*qApp, role).easing);
}

void initializeAnimationSettings(QApplication& application) {
    if (application.property(kEnvironment).isValid()) {
        return;
    }
    QVariantMap effects;
    for (const auto& [id, effect] : kEffectsList) {
        effects.insert(QString::fromLatin1(id), QApplication::isEffectEnabled(effect));
    }
    const int cursorTime = QApplication::cursorFlashTime();
    application.setProperty(
        kEnvironment,
        QVariantMap{
            {QStringLiteral("effects"), effects},
            {QStringLiteral("qtWidgetDurationMs"),
             application.style()->styleHint(QStyle::SH_Widget_Animation_Duration)},
            {QStringLiteral("timing"),
             QVariantMap{
                 {QStringLiteral("hoverDelayMs"), 20},
                 {QStringLiteral("notificationVisibleMs"), 5000},
                 {QStringLiteral("smoothTabScroll"), true},
                 {QStringLiteral("tabScrollSpeed"), 500},
                 {QStringLiteral("toolTipWakeUpMs"),
                  application.style()->styleHint(QStyle::SH_ToolTip_WakeUpDelay)},
                 {QStringLiteral("toolTipFallAsleepMs"),
                  application.style()->styleHint(QStyle::SH_ToolTip_FallAsleepDelay)},
                 {QStringLiteral("cursorBlink"), cursorTime > 0},
                 {QStringLiteral("cursorFlashTimeMs"), cursorTime > 0 ? cursorTime : 1000}}}});
}

QVariantMap defaultAnimationTiming(const QApplication& application) {
    return application.property(kEnvironment).toMap().value(QStringLiteral("timing")).toMap();
}

QVariantMap animationTiming(const QApplication& application) {
    auto result = defaultAnimationTiming(application);
    const auto stored = application.property(kTiming).toMap();
    for (auto it = stored.cbegin(); it != stored.cend(); ++it) {
        result.insert(it.key(), it.value());
    }
    return result;
}

void setAnimationTiming(QApplication& application, const QVariantMap& values) {
    auto normalized = defaultAnimationTiming(application);
    for (auto it = normalized.begin(); it != normalized.end(); ++it) {
        if (it.value().metaType().id() == QMetaType::Bool) {
            it.value() = values.value(it.key(), it.value()).toBool();
        } else {
            const int minimum = it.key() == QStringLiteral("tabScrollSpeed")      ? 50
                                : it.key() == QStringLiteral("cursorFlashTimeMs") ? 100
                                                                                  : 0;
            const int maximum = it.key() == QStringLiteral("notificationVisibleMs") ? 60000 : 5000;
            it.value() = std::clamp(values.value(it.key(), it.value()).toInt(), minimum, maximum);
        }
    }
    application.setProperty(kTiming, normalized);
    applyAnimationEnvironment(application);
}

QVariantMap defaultQtAnimationEffects(const QApplication& application) {
    return application.property(kEnvironment).toMap().value(QStringLiteral("effects")).toMap();
}

QVariantMap qtAnimationEffects(const QApplication& application) {
    const QVariant stored = application.property(kEffects);
    return stored.isValid() ? stored.toMap() : defaultQtAnimationEffects(application);
}

void setQtAnimationEffects(QApplication& application, const QVariantMap& values) {
    auto normalized = defaultQtAnimationEffects(application);
    for (auto it = normalized.begin(); it != normalized.end(); ++it) {
        it.value() = values.value(it.key(), it.value()).toBool();
    }
    application.setProperty(kEffects, normalized);
    applyAnimationEnvironment(application);
}

void applyAnimationEnvironment(const QApplication& application) {
    const bool enabled = animationsEnabled(application);
    const auto effects = qtAnimationEffects(application);
    bool anyEffect = false;
    for (const auto& [id, effect] : kEffectsList) {
        const bool active = enabled && effects.value(QString::fromLatin1(id)).toBool();
        QApplication::setEffectEnabled(effect, active);
        anyEffect = anyEffect || active;
    }
    QApplication::setEffectEnabled(Qt::UI_General, anyEffect);
    const auto timing = animationTiming(application);
    QApplication::setCursorFlashTime(enabled && timing.value(QStringLiteral("cursorBlink")).toBool()
                                         ? timing.value(QStringLiteral("cursorFlashTimeMs")).toInt()
                                         : 0);
}

QVariantMap animationSettingsValues(const QApplication& application) {
    QVariantMap transitions;
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
        const auto role = static_cast<AnimationRole>(i);
        transitions.insert(animationSettingId(role),
                           toValues(animationSettings(application, role)));
    }
    return {{QStringLiteral("enabled"), animationsEnabled(application)},
            {QStringLiteral("transitions"), transitions},
            {QStringLiteral("timing"), animationTiming(application)},
            {QStringLiteral("qtEffects"), qtAnimationEffects(application)}};
}

void resetAnimationSettings(QApplication& application) {
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
        application.setProperty(propertyName(static_cast<AnimationRole>(i)).constData(),
                                QVariant());
    }
    application.setProperty(kTiming, QVariant());
    application.setProperty(kEffects, QVariant());
    setAnimationsEnabled(application, true);
}

} // namespace notex::ui
