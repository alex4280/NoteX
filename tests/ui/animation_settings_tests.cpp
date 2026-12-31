#include "support/settings_test_support.h"
#include "support/test_artifacts.h"

#include "ui/animation_settings.h"
#include "ui/animation_settings_page.h"
#include "ui/application_palette.h"
#include "ui/document_action_panel.h"
#include "ui/document_tab_bar.h"
#include "ui/find_replace_dialog.h"
#include "ui/hover_delay.h"
#include "ui/in_app_message_dialog.h"
#include "ui/logical_pixel_font.h"
#include "ui/main_window.h"
#include "ui/settings_changes.h"
#include "ui/settings_page.h"
#include "ui/title_bar.h"
#include "ui/transient_notification.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QGraphicsOpacityEffect>
#include <QJsonObject>
#include <QListWidget>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <QToolButton>

using namespace notex::ui;

class AnimationSettingsTests final : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase();
    void cleanup();
    void controlsCoverEveryTransitionAndReset();
    void panelsUseIndependentSettingsAndCompleteWithoutAnimation();
    void hoversUseIndependentSettings_data();
    void hoversUseIndependentSettings();
    void messagesCompleteWithAnimationAndWithoutIt_data();
    void messagesCompleteWithAnimationAndWithoutIt();
    void notificationsUseTimingAndCompleteWithoutAnimation();
    void tabsUseSettingsAndSkipDisabledTransitions();
    void tabReorderSeparatorsAndScrollSwitchUseSettings();
    void qtEffectsCursorAndDelaysUseProcessSettings();
    void settingsEntryAndRealWidgetScreenshots();

  private:
    QVariantMap originalProperties_;
};

void AnimationSettingsTests::initTestCase() {
    qApp->setQuitOnLastWindowClosed(false);
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    registerApplicationFonts();
    applyLogicalPixelApplicationFont(*qApp);
    applyApplicationPalette(*qApp);
    MainWindow pristine;
    for (const auto& name : qApp->dynamicPropertyNames()) {
        originalProperties_.insert(QString::fromLatin1(name), qApp->property(name.constData()));
    }
}

void AnimationSettingsTests::cleanup() {
    for (const auto& name : qApp->dynamicPropertyNames()) {
        if (!originalProperties_.contains(QString::fromLatin1(name))) {
            qApp->setProperty(name.constData(), QVariant());
        }
    }
    for (auto it = originalProperties_.cbegin(); it != originalProperties_.cend(); ++it) {
        qApp->setProperty(it.key().toLatin1().constData(), it.value());
    }
    applyAnimationEnvironment(*qApp);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

void AnimationSettingsTests::controlsCoverEveryTransitionAndReset() {
    MainWindow window;
    AnimationSettingsPage dialog(&window);
    // Исходные ожидания взяты из прежних переходов, независимо от новой таблицы настроек.
    const int durations[] = {160, 140, 250, 120, 80,  80,  80,  200, 200, 200,
                             240, 180, 220, 220, 240, 180, 240, 180, 100, 100,
                             180, 180, 200, 0,   0,   0,   200, 200, 200, 50};
    QCOMPARE(static_cast<int>(AnimationRole::Count), static_cast<int>(std::size(durations)));
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
        const auto role = static_cast<AnimationRole>(i);
        const auto id = animationSettingId(role);
        auto* duration = dialog.findChild<QSpinBox*>(QStringLiteral("animationDuration_") + id);
        auto* enabled = dialog.findChild<QCheckBox*>(QStringLiteral("animationEnabled_") + id);
        auto* curve = dialog.findChild<QComboBox*>(QStringLiteral("animationEasing_") + id);
        QVERIFY(duration && enabled && curve);
        QCOMPARE(duration->value(), durations[i]);
        if (role == AnimationRole::SettingsCardHover)
            QCOMPARE(curve->currentData().toInt(), static_cast<int>(QEasingCurve::Linear));
        duration->setValue(431 + i);
        QCOMPARE(animationSettings(*qApp, role).durationMs, 431 + i);
        enabled->setChecked(false);
        QCOMPARE(animationDuration(*qApp, role), 0);
        enabled->setChecked(true);
        if (curve->isEnabled()) {
            curve->setCurrentIndex(curve->findData(QEasingCurve::InOutSine));
            QCOMPARE(animationSettings(*qApp, role).easing, QEasingCurve::InOutSine);
        }
    }
    dialog.findChild<QSpinBox*>(QStringLiteral("animationTiming_hoverDelayMs"))->setValue(123);
    dialog.findChild<QSpinBox*>(QStringLiteral("animationTiming_tabScrollSpeed"))->setValue(1200);
    dialog.findChild<QCheckBox*>(QStringLiteral("animationsEnabledCheckBox"))->setChecked(false);
    QVERIFY(!settingsChanges(*qApp).value(QStringLiteral("application")).toObject().isEmpty());
    dialog.findChild<QPushButton*>(QStringLiteral("resetAnimationsButton"))->click();
    QCoreApplication::processEvents();
    QVERIFY(animationsEnabled(*qApp));
    QCOMPARE(animationTiming(*qApp), defaultAnimationTiming(*qApp));
    QCOMPARE(qtAnimationEffects(*qApp), defaultQtAnimationEffects(*qApp));
    QVERIFY(settingsChanges(*qApp).value(QStringLiteral("application")).toObject().isEmpty());
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
        QCOMPARE(animationDuration(*qApp, static_cast<AnimationRole>(i)), durations[i]);
    }
}

void AnimationSettingsTests::panelsUseIndependentSettingsAndCompleteWithoutAnimation() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    FindReplaceDialog find(&window);
    setAnimationSettings(*qApp, AnimationRole::FindShow, {true, 411, QEasingCurve::InOutSine});
    find.showForFind({});
    auto* fade = find.findChild<QPropertyAnimation*>(QStringLiteral("findPanelFadeAnimation"));
    QVERIFY(fade);
    QCOMPARE(fade->duration(), 411);
    QCOMPARE(fade->easingCurve().type(), QEasingCurve::InOutSine);
    fade->setCurrentTime(fade->duration());
    setAnimationSettings(*qApp, AnimationRole::FindExpand, {true, 317, QEasingCurve::OutCubic});
    find.showForReplace({});
    auto* expansion =
        find.findChild<QVariantAnimation*>(QStringLiteral("findPanelExpansionAnimation"));
    QVERIFY(expansion);
    QCOMPARE(expansion->duration(), 317);
    expansion->setCurrentTime(expansion->duration());
    setAnimationSettings(*qApp, AnimationRole::FindCollapse, {true, 213, QEasingCurve::Linear});
    find.showForFind({});
    QCOMPARE(expansion->duration(), 213);
    setAnimationSettings(*qApp, AnimationRole::FindHide, {true, 129, QEasingCurve::Linear});
    QTest::keyClick(&find, Qt::Key_Escape);
    QCOMPARE(fade->duration(), 129);
    fade->setCurrentTime(fade->duration());
    QVERIFY(find.isHidden());
    for (const auto mode :
         {DocumentActionPanel::Mode::GoToLine, DocumentActionPanel::Mode::RenameFile}) {
        const bool line = mode == DocumentActionPanel::Mode::GoToLine;
        const auto showRole = line ? AnimationRole::GoToLineShow : AnimationRole::RenameShow;
        const auto hideRole = line ? AnimationRole::GoToLineHide : AnimationRole::RenameHide;
        DocumentActionPanel panel(mode, &window);
        setAnimationSettings(*qApp, showRole, {true, 333, QEasingCurve::InOutCubic});
        setAnimationSettings(*qApp, hideRole, {true, 222, QEasingCurve::InOutSine});
        if (line) {
            panel.showForLine(1, 10);
        } else {
            panel.showForFile(QStringLiteral("test.txt"));
        }
        auto* animation = panel.findChild<QPropertyAnimation*>();
        QVERIFY(animation);
        QCOMPARE(animation->duration(), 333);
        QCOMPARE(animation->easingCurve().type(), QEasingCurve::InOutCubic);
        animation->setCurrentTime(animation->duration());
        QTest::keyClick(&panel, Qt::Key_Escape);
        QCOMPARE(animation->duration(), 222);
        QCOMPARE(animation->easingCurve().type(), QEasingCurve::InOutSine);
        animation->setCurrentTime(animation->duration());
        QVERIFY(panel.isHidden());
        setAnimationsEnabled(*qApp, false);
        if (line) {
            panel.showForLine(1, 10);
        } else {
            panel.showForFile(QStringLiteral("test.txt"));
        }
        QVERIFY(panel.isVisible());
        QCOMPARE(panel.graphicsEffect()->property("opacity").toReal(), 1.0);
        QTest::keyClick(&panel, Qt::Key_Escape);
        QVERIFY(panel.isHidden());
        setAnimationsEnabled(*qApp, true);
    }
    setAnimationsEnabled(*qApp, false);
    find.showForReplace({});
    QVERIFY(find.isVisible());
    QCOMPARE(find.graphicsEffect()->property("opacity").toReal(), 1.0);
    find.showForFind({});
    QTest::keyClick(&find, Qt::Key_Escape);
    QVERIFY(find.isHidden());
}

void AnimationSettingsTests::hoversUseIndependentSettings_data() {
    QTest::addColumn<int>("roleValue");
    QTest::addColumn<QString>("widgetName");
    QTest::addColumn<QString>("animationName");
    const auto row = [](const AnimationRole role, const char* widget, const char* animation) {
        QTest::newRow(widget) << static_cast<int>(role) << QString::fromLatin1(widget)
                              << QString::fromLatin1(animation);
    };
    row(AnimationRole::MinimizeHighlight, "minimizeButton", "windowControlHighlightAnimation");
    row(AnimationRole::MaximizeHighlight, "maximizeButton", "windowControlHighlightAnimation");
    row(AnimationRole::CloseHighlight, "closeButton", "windowControlHighlightAnimation");
    row(AnimationRole::VerticalScrollBar, "editorVerticalScrollBar", "scrollBarHoverAnimation");
    row(AnimationRole::HorizontalScrollBar, "editorHorizontalScrollBar", "scrollBarHoverAnimation");
    row(AnimationRole::ScrollBarCorner, "editorScrollBarCorner", "scrollBarCornerHoverAnimation");
    row(AnimationRole::SettingsVerticalScrollBar, "settingsVerticalScrollBar",
        "scrollBarHoverAnimation");
    row(AnimationRole::SettingsHorizontalScrollBar, "settingsHorizontalScrollBar",
        "scrollBarHoverAnimation");
    row(AnimationRole::SettingsScrollBarCorner, "settingsScrollBarCorner",
        "scrollBarCornerHoverAnimation");
}

void AnimationSettingsTests::hoversUseIndependentSettings() {
    QFETCH(int, roleValue);
    QFETCH(QString, widgetName);
    QFETCH(QString, animationName);
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto timing = animationTiming(*qApp);
    timing.insert(QStringLiteral("hoverDelayMs"), 0);
    setAnimationTiming(*qApp, timing);
    const auto role = static_cast<AnimationRole>(roleValue);
    setAnimationSettings(*qApp, role, {true, 420, QEasingCurve::Linear});
    auto* widget = window.findChild<QWidget*>(widgetName);
    if (role >= AnimationRole::SettingsVerticalScrollBar) {
        window.showSettingsPage();
        auto* categories = window.findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
        categories->setCurrentRow(categories->count() - 1);
        auto* pages = window.findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
        auto* area = qobject_cast<QScrollArea*>(pages->currentWidget());
        QVERIFY(area);
        area->verticalScrollBar()->setRange(0, 100);
        area->horizontalScrollBar()->setRange(0, 100);
        widget = role == AnimationRole::SettingsVerticalScrollBar
                     ? static_cast<QWidget*>(area->verticalScrollBar())
                 : role == AnimationRole::SettingsHorizontalScrollBar
                     ? static_cast<QWidget*>(area->horizontalScrollBar())
                     : area->cornerWidget();
    }
    QVERIFY(widget);
    HoverDelay* hover = nullptr;
    for (QObject* object : widget->findChildren<QObject*>(QString(), Qt::FindDirectChildrenOnly)) {
        if (auto* delay = dynamic_cast<HoverDelay*>(object)) {
            hover = delay;
            break;
        }
    }
    QVERIFY(hover);
    hover->setHovered(false);
    auto* animation = widget->findChild<QVariantAnimation*>(animationName);
    QVERIFY(animation);
    if (animation->state() == QAbstractAnimation::Running) {
        animation->setCurrentTime(animation->duration());
    }
    hover->setHovered(true);
    QCOMPARE(animation->duration(), 420);
    QCOMPARE(animation->easingCurve().type(), QEasingCurve::Linear);
    QCOMPARE(animation->state(), QAbstractAnimation::Running);
    animation->pause();
    animation->setCurrentTime(210);
    QVERIFY(animation->currentValue().toReal() > 0.0 && animation->currentValue().toReal() < 1.0);
    animation->resume();
    animation->setCurrentTime(animation->duration());
    setAnimationSettings(*qApp, role, {false, 420, QEasingCurve::Linear});
    hover->setHovered(false);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QCOMPARE(animation->currentValue().toReal(), 0.0);
}

void AnimationSettingsTests::messagesCompleteWithAnimationAndWithoutIt_data() {
    QTest::addColumn<bool>("enabled");
    QTest::newRow("animated") << true;
    QTest::newRow("instant") << false;
}

void AnimationSettingsTests::messagesCompleteWithAnimationAndWithoutIt() {
    QFETCH(bool, enabled);
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    setAnimationSettings(*qApp, AnimationRole::MessageShow,
                         {enabled, 310, QEasingCurve::InOutSine});
    setAnimationSettings(*qApp, AnimationRole::MessageHide, {enabled, 430, QEasingCurve::Linear});
    InAppMessageDialog dialog(&window);
    bool inspected = false;
    QTimer::singleShot(0, &dialog, [&] {
        auto* animation =
            dialog.findChild<QVariantAnimation*>(QStringLiteral("inAppMessageAppearanceAnimation"));
        QVERIFY(animation);
        QCOMPARE(animation->duration(), enabled ? 310 : 0);
        animation->setCurrentTime(animation->duration());
        QTest::keyClick(&dialog, Qt::Key_Escape);
        QCOMPARE(animation->duration(), enabled ? 430 : 0);
        if (enabled) {
            animation->setCurrentTime(animation->duration());
        }
        inspected = true;
    });
    QCOMPARE(dialog.exec(QStringLiteral("Проверка"), QStringLiteral("Анимация сообщения"),
                         {{QStringLiteral("Закрыть"), 0}}, 0, 0),
             0);
    QVERIFY(inspected);
    QVERIFY(dialog.isHidden());
    QVERIFY(!dialog.isActive());
}

void AnimationSettingsTests::notificationsUseTimingAndCompleteWithoutAnimation() {
    MainWindow window;
    window.show();
    TransientNotification notification(&window);
    notification.setMessage(QStringLiteral("Проверка уведомления"));
    auto timing = animationTiming(*qApp);
    timing.insert(QStringLiteral("notificationVisibleMs"), 2500);
    setAnimationTiming(*qApp, timing);
    setAnimationSettings(*qApp, AnimationRole::NotificationShow, {true, 315, QEasingCurve::Linear});
    setAnimationSettings(*qApp, AnimationRole::NotificationHide,
                         {true, 215, QEasingCurve::InOutSine});
    notification.showAnimated();
    auto* animation = notification.findChild<QPropertyAnimation*>();
    auto* timer = notification.findChild<QTimer*>();
    QVERIFY(animation && timer);
    QCOMPARE(animation->duration(), 315);
    QCOMPARE(timer->interval(), 2500);
    notification.dismissAnimated();
    QCOMPARE(animation->duration(), 215);
    animation->setCurrentTime(animation->duration());
    QVERIFY(notification.isHidden());
    setAnimationsEnabled(*qApp, false);
    notification.showAnimated();
    QVERIFY(notification.isVisible());
    QCOMPARE(notification.windowOpacity(), 1.0);
    notification.dismissAnimated();
    QVERIFY(notification.isHidden());
    QVERIFY(!notification.isDismissing());
}

void AnimationSettingsTests::tabsUseSettingsAndSkipDisabledTransitions() {
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    setAnimationSettings(*qApp, AnimationRole::TabInsertion, {true, 345, QEasingCurve::InOutSine});
    auto* second = window.addUntitledDocument();
    auto* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay);
    auto* animation = overlay->findChild<QVariantAnimation*>();
    QVERIFY(animation);
    QCOMPARE(animation->duration(), 345);
    QCOMPARE(animation->easingCurve().type(), QEasingCurve::InOutSine);
    animation->setCurrentTime(animation->duration());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    setAnimationSettings(*qApp, AnimationRole::TabRemoval, {true, 245, QEasingCurve::Linear});
    window.removeDocument(second);
    overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay);
    animation = overlay->findChild<QVariantAnimation*>();
    QVERIFY(animation);
    QCOMPARE(animation->duration(), 245);
    animation->setCurrentTime(animation->duration());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    setAnimationsEnabled(*qApp, false);
    auto* instant = window.addUntitledDocument();
    QVERIFY(!window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")));
    QVERIFY(!window.findChild<TitleBar*>()->isOverflowingInsertionActive());
    window.removeDocument(instant);
    QVERIFY(!window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")));
}

void AnimationSettingsTests::tabReorderSeparatorsAndScrollSwitchUseSettings() {
    MainWindow window;
    window.resize(1100, 650);
    for (int i = 0; i < 4; ++i) {
        window.addUntitledDocument();
    }
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* bar = window.findChild<DocumentTabBar*>();
    QVERIFY(bar);
    setAnimationSettings(*qApp, AnimationRole::TabSeparator, {true, 900, QEasingCurve::Linear});
    bar->setCurrentIndex(1);
    auto* fade = bar->findChild<QVariantAnimation*>(QStringLiteral("tabSeparatorFadeAnimation"));
    QVERIFY(fade);
    QCOMPARE(fade->duration(), 900);
    fade->setCurrentTime(fade->duration());
    setAnimationSettings(*qApp, AnimationRole::TabSeparator, {false, 900, QEasingCurve::Linear});
    bar->setCurrentIndex(3);
    QCOMPARE(fade->state(), QAbstractAnimation::Stopped);
    QVERIFY(!bar->property("notexSeparatorFadeActive").toBool());

    setAnimationSettings(*qApp, AnimationRole::TabReorder, {true, 400, QEasingCurve::Linear});
    QSignalSpy moved(bar, &QTabBar::tabMoved);
    const auto point = [bar](const int index) {
        const auto bounds = bar->tabRect(index);
        return QPoint(bounds.left() + 24, bounds.center().y());
    };
    const QPoint start = point(1);
    const QPoint finish = point(3);
    QTest::mousePress(bar, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(bar, start + QPoint(QApplication::startDragDistance() + 1, 0), 20);
    QTest::mouseMove(bar, finish, 20);
    QTRY_VERIFY(!moved.isEmpty());
    QCOMPARE(bar->property("notexTabReorderAnimationDuration").toInt(), 400);
    QVERIFY(bar->property("notexUnifiedTabReorderAnimationActive").toBool());
    QTest::mouseRelease(bar, Qt::LeftButton, Qt::NoModifier, finish);
    QTRY_VERIFY(!bar->property("notexUnifiedTabReorderAnimationActive").toBool());

    setAnimationSettings(*qApp, AnimationRole::TabReorder, {false, 400, QEasingCurve::Linear});
    moved.clear();
    const QPoint disabledStart = point(1);
    const QPoint disabledFinish = point(3);
    QTest::mousePress(bar, Qt::LeftButton, Qt::NoModifier, disabledStart);
    QTest::mouseMove(bar, disabledStart + QPoint(QApplication::startDragDistance() + 1, 0), 20);
    QTest::mouseMove(bar, disabledFinish, 20);
    QTRY_VERIFY(!moved.isEmpty());
    QVERIFY(!bar->property("notexUnifiedTabReorderAnimationActive").toBool());
    QCOMPARE(bar->property("notexMovingTabElementCount").toInt(), 0);
    QTest::mouseRelease(bar, Qt::LeftButton, Qt::NoModifier, disabledFinish);

    setAnimationSettings(*qApp, AnimationRole::TabInsertion, {false, 160, QEasingCurve::Linear});
    window.resize(650, 650);
    for (int i = 0; i < 12; ++i) {
        window.addUntitledDocument();
    }
    QCoreApplication::processEvents();
    QToolButton* left = nullptr;
    for (auto* button : bar->findChildren<QToolButton*>()) {
        if (button->arrowType() == Qt::LeftArrow && button->isVisible() && button->isEnabled()) {
            left = button;
            break;
        }
    }
    QVERIFY(left);
    auto timing = animationTiming(*qApp);
    timing.insert(QStringLiteral("smoothTabScroll"), false);
    setAnimationTiming(*qApp, timing);
    QSignalSpy started(bar, &DocumentTabBar::smoothScrollStarted);
    const int before = bar->tabRect(0).left();
    QTest::mouseClick(left, Qt::LeftButton);
    QVERIFY(started.isEmpty());
    QVERIFY(bar->tabRect(0).left() != before);
    timing.insert(QStringLiteral("smoothTabScroll"), true);
    timing.insert(QStringLiteral("tabScrollSpeed"), 750);
    setAnimationTiming(*qApp, timing);
    QSignalSpy positions(bar, &DocumentTabBar::smoothScrollPositionChanged);
    QTest::mousePress(left, Qt::LeftButton);
    QCOMPARE(started.size(), 1);
    QTRY_VERIFY(!positions.isEmpty());
    QTest::mouseRelease(left, Qt::LeftButton);
}

void AnimationSettingsTests::qtEffectsCursorAndDelaysUseProcessSettings() {
    auto timing = animationTiming(*qApp);
    timing.insert(QStringLiteral("cursorBlink"), true);
    timing.insert(QStringLiteral("cursorFlashTimeMs"), 800);
    timing.insert(QStringLiteral("toolTipWakeUpMs"), 1200);
    timing.insert(QStringLiteral("toolTipFallAsleepMs"), 3000);
    setAnimationTiming(*qApp, timing);
    QCOMPARE(QApplication::cursorFlashTime(), 800);
    QCOMPARE(qApp->style()->styleHint(QStyle::SH_ToolTip_WakeUpDelay), 1200);
    QCOMPARE(qApp->style()->styleHint(QStyle::SH_ToolTip_FallAsleepDelay), 3000);
    setAnimationSettings(*qApp, AnimationRole::QtWidget, {true, 470, QEasingCurve::Linear});
    QCOMPARE(qApp->style()->styleHint(QStyle::SH_Widget_Animation_Duration), 470);
    MainWindow window;
    const auto* bar = window.findChild<DocumentTabBar*>();
    QVERIFY(bar);
    QCOMPARE(bar->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, bar), 470);
    QCOMPARE(bar->style()->styleHint(QStyle::SH_ToolTip_WakeUpDelay, nullptr, bar), 1200);
    QCOMPARE(bar->style()->styleHint(QStyle::SH_ToolTip_FallAsleepDelay, nullptr, bar), 3000);
    auto effects = qtAnimationEffects(*qApp);
    effects.insert(QStringLiteral("toolTipFade"), false);
    setQtAnimationEffects(*qApp, effects);
    QVERIFY(!QApplication::isEffectEnabled(Qt::UI_FadeTooltip));
    setAnimationsEnabled(*qApp, false);
    QCOMPARE(QApplication::cursorFlashTime(), 0);
    QCOMPARE(qApp->style()->styleHint(QStyle::SH_Widget_Animation_Duration), 0);
    QCOMPARE(bar->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, bar), 0);
    QVERIFY(!QApplication::isEffectEnabled(Qt::UI_AnimateMenu));
    setAnimationsEnabled(*qApp, true);
    QCOMPARE(QApplication::cursorFlashTime(), 800);
    QCOMPARE(qApp->style()->styleHint(QStyle::SH_Widget_Animation_Duration), 470);
}

void AnimationSettingsTests::settingsEntryAndRealWidgetScreenshots() {
    MainWindow window;
    window.show();
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(settings);
    notex::test::showEmbeddedSettingsPage(settings);
    QVERIFY(QTest::qWaitForWindowExposed(settings));
    auto* button = settings->findChild<QPushButton*>(QStringLiteral("settingsAnimationsButton"));
    QVERIFY(button);
    bool captured = false;
    QTimer::singleShot(0, settings, [&] {
        auto* dialog = settings->findChild<AnimationSettingsPage*>();
        QVERIFY(dialog);
        QVERIFY(QTest::qWaitForWindowExposed(dialog));
        auto* tabs = dialog->findChild<QTabWidget*>();
        QVERIFY(tabs);
        QCOMPARE(tabs->count(), 6);
        QCOMPARE(tabs->tabText(2), QStringLiteral("Меню настроек"));
        const auto directory =
            notex::test::testArtifactDirectory() + QStringLiteral("/animation-settings");
        QVERIFY(QDir().mkpath(directory));
        for (int i = 0; i < tabs->count(); ++i) {
            tabs->setCurrentIndex(i);
            QCoreApplication::processEvents();
            // Снимок фиксирует завершённое состояние стандартных контролов Qt.
            QTest::qWait(250);
            for (int roleIndex = 0; roleIndex < static_cast<int>(AnimationRole::Count);
                 ++roleIndex) {
                const auto role = static_cast<AnimationRole>(roleIndex);
                const auto* toggle = dialog->findChild<QCheckBox*>(
                    QStringLiteral("animationEnabled_") + animationSettingId(role));
                QVERIFY(toggle);
                QCOMPARE(toggle->isChecked(), animationSettings(*qApp, role).enabled);
            }
            const auto image = dialog->grab().toImage();
            QVERIFY(!image.isNull());
            QVERIFY(image.save(directory + QStringLiteral("/page-%1.png").arg(i)));
        }
        captured = true;
        notex::test::closeSettingsEditor(dialog);
    });
    button->click();
    QCoreApplication::processEvents();
    QVERIFY(captured);
}

QTEST_MAIN(AnimationSettingsTests)
#include "animation_settings_tests.moc"
