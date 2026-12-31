#include "ui/animation_settings_page.h"

#include "ui/animation_settings.h"

#include "ui/settings_appearance.h"
#include "ui/settings_controls.h"
#include "ui/smooth_scroll.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

namespace notex::ui {
namespace {

QString text(const char* value) {
    return QCoreApplication::translate("AnimationSettingsPage", value);
}

QGridLayout* page(QTabWidget& tabs, const QString& title) {
    auto* content = new QWidget(&tabs);
    auto* grid = new QGridLayout(content);
    grid->setColumnStretch(0, 1);
    auto* scroll = new QScrollArea(&tabs);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    installSmoothScroll(*scroll, QStringLiteral("animationPage.") + title);
    tabs.addTab(scroll, title);
    return grid;
}

void addTransition(QGridLayout& grid, const AnimationRole role) {
    const auto settings = animationSettings(*qApp, role);
    const auto id = animationSettingId(role);
    const int row = grid.rowCount();
    auto* enabled = new SettingsSwitch(animationLabel(role));
    enabled->setObjectName(QStringLiteral("animationEnabled_") + id);
    enabled->setChecked(settings.enabled);
    auto* duration = new SettingsSpinBox;
    duration->setObjectName(QStringLiteral("animationDuration_") + id);
    duration->setRange(0, 5000);
    duration->setSuffix(text(" мс"));
    duration->setSpecialValueText(text("Мгновенно"));
    duration->setValue(settings.durationMs);
    duration->setAccessibleName(animationLabel(role) + text(": длительность"));
    auto* easing = new SettingsComboBox;
    easing->setObjectName(QStringLiteral("animationEasing_") + id);
    easing->addItem(text("Равномерно"), QEasingCurve::Linear);
    easing->addItem(text("С замедлением"), QEasingCurve::OutCubic);
    easing->addItem(text("Плавный разгон и остановка"), QEasingCurve::InOutCubic);
    easing->addItem(text("Мягкий разгон и остановка"), QEasingCurve::InOutSine);
    easing->setCurrentIndex(easing->findData(settings.easing));
    easing->setAccessibleName(animationLabel(role) + text(": плавность"));
    const bool fixedCurve = role == AnimationRole::TabReorder || role == AnimationRole::QtWidget;
    easing->setEnabled(settings.enabled && !fixedCurve);
    duration->setEnabled(settings.enabled);
    if (fixedCurve) {
        easing->setToolTip(
            role == AnimationRole::TabReorder
                ? text("Равномерное движение сохраняет согласованность вкладок и разделителей.")
                : text("Плавность стандартных элементов определяет Qt."));
    }
    const auto apply = [role, enabled, duration, easing] {
        setAnimationSettings(*qApp, role,
                             {enabled->isChecked(), duration->value(),
                              static_cast<QEasingCurve::Type>(easing->currentData().toInt())});
    };
    QObject::connect(enabled, &QCheckBox::toggled, duration, [=](const bool checked) {
        duration->setEnabled(checked);
        easing->setEnabled(checked && !fixedCurve);
        apply();
    });
    QObject::connect(duration, &QSpinBox::valueChanged, duration, [apply] { apply(); });
    QObject::connect(easing, &QComboBox::currentIndexChanged, easing, [apply] { apply(); });
    grid.addWidget(enabled, row, 0);
    grid.addWidget(duration, row, 1, Qt::AlignRight | Qt::AlignVCenter);
    grid.addWidget(easing, row, 2, Qt::AlignRight | Qt::AlignVCenter);
}

void addTiming(QGridLayout& grid, const char* key, const char* label, const int minimum,
               const int maximum, const char* suffix = " мс") {
    auto* spin = new SettingsSpinBox;
    spin->setObjectName(QStringLiteral("animationTiming_") + QString::fromLatin1(key));
    spin->setRange(minimum, maximum);
    spin->setSuffix(text(suffix));
    spin->setValue(animationTiming(*qApp).value(QString::fromLatin1(key)).toInt());
    spin->setAccessibleName(text(label));
    const int row = grid.rowCount();
    grid.addWidget(new QLabel(text(label)), row, 0);
    grid.addWidget(spin, row, 1, 1, 2, Qt::AlignRight | Qt::AlignVCenter);
    QObject::connect(spin, &QSpinBox::valueChanged, spin, [key](const int value) {
        auto timing = animationTiming(*qApp);
        timing.insert(QString::fromLatin1(key), value);
        setAnimationTiming(*qApp, timing);
    });
}

void addTimingToggle(QGridLayout& grid, const char* key, const char* label) {
    auto* toggle = new SettingsSwitch(text(label));
    toggle->setObjectName(QStringLiteral("animationTiming_") + QString::fromLatin1(key));
    toggle->setChecked(animationTiming(*qApp).value(QString::fromLatin1(key)).toBool());
    grid.addWidget(toggle, grid.rowCount(), 0, 1, 3);
    QObject::connect(toggle, &QCheckBox::toggled, toggle, [key](const bool enabled) {
        auto timing = animationTiming(*qApp);
        timing.insert(QString::fromLatin1(key), enabled);
        setAnimationTiming(*qApp, timing);
    });
}

} // namespace

AnimationSettingsPage::AnimationSettingsPage(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("animationSettingsPage"));
    setWindowTitle(tr("Анимации NoteX"));

    auto* layout = new QVBoxLayout(this);
    auto* enabled = new SettingsSwitch(tr("Включить анимации"), this);
    enabled->setObjectName(QStringLiteral("animationsEnabledCheckBox"));
    enabled->setChecked(animationsEnabled(*qApp));
    layout->addWidget(enabled);
    installSettingsSwitchWarning(*enabled, *enabled,
                                 tr("Пока анимации выключены, плавная прокрутка тоже отключена."),
                                 [] { return !animationsEnabled(*qApp); });
    auto* notice = new QLabel(tr("Изменения применяются к следующим переходам во всех окнах. "
                                 "Настройки действуют только в текущем запуске NoteX. "
                                 "0 мс — мгновенный переход."),
                              this);
    notice->setWordWrap(true);
    setSettingsTextRole(notice, QStringLiteral("Пояснения"));
    layout->addWidget(notice);
    auto* tabs = new SettingsTabWidget(this);
    tabs->setObjectName(QStringLiteral("animationSettingsTabs"));
    installSmoothTabScroll(*tabs->tabBar(), QStringLiteral("animationTabs"));
    layout->addWidget(tabs, 1);
    auto* tabPage = page(*tabs, tr("Вкладки"));
    for (const auto role : {AnimationRole::TabInsertion, AnimationRole::TabRemoval,
                            AnimationRole::TabReorder, AnimationRole::TabSeparator}) {
        addTransition(*tabPage, role);
    }
    addTimingToggle(*tabPage, "smoothTabScroll", "Плавная прокрутка вкладок кнопками");
    addTiming(*tabPage, "tabScrollSpeed", "Скорость прокрутки и автопрокрутки при перетаскивании",
              50, 5000, " px/с");
    auto* panelPage = page(*tabs, tr("Панели"));
    for (const auto role :
         {AnimationRole::FindShow, AnimationRole::FindHide, AnimationRole::FindExpand,
          AnimationRole::FindCollapse, AnimationRole::GoToLineShow, AnimationRole::GoToLineHide,
          AnimationRole::RenameShow, AnimationRole::RenameHide}) {
        addTransition(*panelPage, role);
    }
    auto* settingsPage = page(*tabs, tr("Меню настроек"));
    for (const auto role :
         {AnimationRole::SettingsSection, AnimationRole::SettingsCategory,
          AnimationRole::SettingsResult, AnimationRole::SettingsVerticalScrollBar,
          AnimationRole::SettingsHorizontalScrollBar, AnimationRole::SettingsScrollBarCorner,
          AnimationRole::SettingsCardHover})
        addTransition(*settingsPage, role);
    auto* popupPage = page(*tabs, tr("Сообщения"));
    for (const auto role : {AnimationRole::MessageShow, AnimationRole::MessageHide,
                            AnimationRole::NotificationShow, AnimationRole::NotificationHide}) {
        addTransition(*popupPage, role);
    }
    addTiming(*popupPage, "notificationVisibleMs", "Время до автоматического закрытия уведомления",
              0, 60000);
    auto* hoverPage = page(*tabs, tr("Наведение"));
    for (const auto role : {AnimationRole::MinimizeHighlight, AnimationRole::MaximizeHighlight,
                            AnimationRole::CloseHighlight, AnimationRole::VerticalScrollBar,
                            AnimationRole::HorizontalScrollBar, AnimationRole::ScrollBarCorner}) {
        addTransition(*hoverPage, role);
    }
    addTiming(*hoverPage, "hoverDelayMs", "Задержка подсветки при наведении", 0, 5000);
    auto* qtPage = page(*tabs, tr("Qt и курсор"));
    addTransition(*qtPage, AnimationRole::QtWidget);
    const std::pair<const char*, const char*> effects[] = {
        {"menuAnimate", "Анимация появления меню"},
        {"menuFade", "Плавное появление меню"},
        {"comboAnimate", "Анимация выпадающих списков"},
        {"toolTipAnimate", "Анимация появления подсказок"},
        {"toolTipFade", "Плавное появление подсказок"}};
    for (const auto& [key, label] : effects) {
        auto* toggle = new SettingsSwitch(tr(label));
        toggle->setObjectName(QStringLiteral("animationQtEffect_") + QString::fromLatin1(key));
        toggle->setChecked(qtAnimationEffects(*qApp).value(QString::fromLatin1(key)).toBool());
        qtPage->addWidget(toggle, qtPage->rowCount(), 0, 1, 3);
        connect(toggle, &QCheckBox::toggled, this, [key](const bool active) {
            auto values = qtAnimationEffects(*qApp);
            values.insert(QString::fromLatin1(key), active);
            setQtAnimationEffects(*qApp, values);
        });
    }
    addTiming(*qtPage, "toolTipWakeUpMs", "Задержка первой подсказки", 0, 5000);
    addTiming(*qtPage, "toolTipFallAsleepMs", "Время быстрого перехода между подсказками", 0, 5000);
    addTimingToggle(*qtPage, "cursorBlink", "Мигание текстового курсора");
    addTiming(*qtPage, "cursorFlashTimeMs", "Полный период мигания курсора", 100, 5000);
    auto* qtNotice = new QLabel(tr("Длительность и плавность эффектов меню, списков и подсказок "
                                   "задаёт Qt. Их доступность зависит от платформы."));
    qtNotice->setWordWrap(true);
    setSettingsTextRole(qtNotice, QStringLiteral("Пояснения"));
    qtPage->addWidget(qtNotice, qtPage->rowCount(), 0, 1, 3);
    for (auto* grid : {tabPage, panelPage, settingsPage, popupPage, hoverPage, qtPage}) {
        grid->setRowStretch(grid->rowCount(), 1);
    }
    tabs->setEnabled(enabled->isChecked());
    connect(enabled, &QCheckBox::toggled, this, [tabs](const bool active) {
        setAnimationsEnabled(*qApp, active);
        tabs->setEnabled(active);
    });
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    auto* reset = new SettingsPushButton(tr("Сбросить все анимации"), this);
    reset->setObjectName(QStringLiteral("resetAnimationsButton"));
    connect(reset, &QPushButton::clicked, this, [this] {
        resetAnimationSettings(*qApp);
        // Возвращаем значения в существующих контролах без создания второй модели.
        findChild<QCheckBox*>(QStringLiteral("animationsEnabledCheckBox"))->setChecked(true);
        for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
            const auto role = static_cast<AnimationRole>(i);
            const auto id = animationSettingId(role);
            const auto defaults = defaultAnimationSettings(*qApp, role);
            findChild<QCheckBox*>(QStringLiteral("animationEnabled_") + id)
                ->setChecked(defaults.enabled);
            findChild<QSpinBox*>(QStringLiteral("animationDuration_") + id)
                ->setValue(defaults.durationMs);
            auto* curve = findChild<QComboBox*>(QStringLiteral("animationEasing_") + id);
            curve->setCurrentIndex(curve->findData(defaults.easing));
        }
        const auto timing = defaultAnimationTiming(*qApp);
        for (auto it = timing.cbegin(); it != timing.cend(); ++it) {
            const auto name = QStringLiteral("animationTiming_") + it.key();
            if (auto* spin = findChild<QSpinBox*>(name)) {
                spin->setValue(it.value().toInt());
            } else if (auto* toggle = findChild<QCheckBox*>(name)) {
                toggle->setChecked(it.value().toBool());
            }
        }
        const auto effects = defaultQtAnimationEffects(*qApp);
        for (auto it = effects.cbegin(); it != effects.cend(); ++it) {
            findChild<QCheckBox*>(QStringLiteral("animationQtEffect_") + it.key())
                ->setChecked(it.value().toBool());
        }
    });
    addSettingsResetCard(layout, tr("Настройки анимаций"), reset);
    layout->addWidget(buttons);
    watchSettings(this, [this] {
        auto* master = findChild<QCheckBox*>(QStringLiteral("animationsEnabledCheckBox"));
        const QSignalBlocker masterBlocker(master);
        master->setChecked(animationsEnabled(*qApp));
        for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
            const auto role = static_cast<AnimationRole>(i);
            const auto value = animationSettings(*qApp, role);
            const auto id = animationSettingId(role);
            auto* enabled = findChild<QCheckBox*>(QStringLiteral("animationEnabled_") + id);
            auto* duration = findChild<QSpinBox*>(QStringLiteral("animationDuration_") + id);
            auto* easing = findChild<QComboBox*>(QStringLiteral("animationEasing_") + id);
            const QSignalBlocker a(enabled), b(duration), c(easing);
            enabled->setChecked(value.enabled);
            duration->setValue(value.durationMs);
            duration->setEnabled(value.enabled);
            easing->setCurrentIndex(easing->findData(value.easing));
            easing->setEnabled(value.enabled && role != AnimationRole::TabReorder &&
                               role != AnimationRole::QtWidget);
        }
        for (const auto values : {animationTiming(*qApp), qtAnimationEffects(*qApp)}) {
            for (auto it = values.cbegin(); it != values.cend(); ++it) {
                for (const QString& prefix :
                     {QStringLiteral("animationTiming_"), QStringLiteral("animationQtEffect_")}) {
                    if (auto* spin = findChild<QSpinBox*>(prefix + it.key())) {
                        const QSignalBlocker blocker(spin);
                        spin->setValue(it.value().toInt());
                    } else if (auto* toggle = findChild<QCheckBox*>(prefix + it.key())) {
                        const QSignalBlocker blocker(toggle);
                        toggle->setChecked(it.value().toBool());
                    }
                }
            }
        }
    });
}

} // namespace notex::ui
