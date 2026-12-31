#include "support/test_artifacts.h"
#include "support/ui_test_support.h"
#include "ui/animation_settings.h"
#include "ui/application_palette.h"
#include "ui/context_menu_style.h"
#include "ui/document_tab_bar.h"
#include "ui/document_view.h"
#include "ui/logical_pixel_font.h"
#include "ui/main_window.h"
#include "ui/rounded_scroll_bar.h"
#include "ui/settings_changes.h"
#include "ui/settings_controls.h"
#include "ui/settings_page.h"
#include "ui/smooth_scroll.h"
#include "ui/text_editor.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalSpy>
#include <QStyleFactory>
#include <QStyleOptionSlider>
#include <QTabWidget>
#include <QTest>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <cstdio>
#include <memory>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <qt_windows.h>

#include <psapi.h>
#undef small
#endif

using namespace notex::ui;

static void wheel(QWidget* target, QPoint angles = QPoint(0, -120), QPoint pixels = {},
                  Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    const QPointF point = target->rect().center();
    QWheelEvent event(point, target->mapToGlobal(point.toPoint()), pixels, angles, Qt::NoButton,
                      modifiers, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(target, &event);
}
static QVariantAnimation* movement(QObject& root, Qt::Orientation direction = Qt::Vertical) {
    return root.findChild<QVariantAnimation*>(
        direction == Qt::Vertical ? QStringLiteral("smoothVerticalScrollAnimation")
                                  : QStringLiteral("smoothHorizontalScrollAnimation"));
}
static void prepare(QScrollArea& area, const QString& profile = QStringLiteral("editor")) {
    auto* content = new QWidget;
    content->setMinimumSize(4000, 6000);
    area.setWidget(content);
    area.resize(500, 320);
    installRoundedScrollBars(area);
    installSmoothScroll(area, profile);
    area.show();
}

class SmoothScrollTests final : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() { QVERIFY(notex::test::verifyExpectedDevicePixelRatio()); }
    void init() {
        resetScrollSettings();
        setAnimationsEnabled(*qApp, true);
    }
    void cleanup() {
        resetScrollSettings();
        setAnimationsEnabled(*qApp, true);
    }
    void defaultsAndIndependentDirections();
    void wheelAccumulatesAndReverses();
    void directInputAndCancellation();
    void scrollBarTrackAnimatesAndDraggingStaysDirect();
    void nestedAreaHandsWheelToParent();
    void settingsAreSearchableAndLive();
    void documentAndSettingsTabsScrollInPixels();
    void everyCreatedAreaHasAProfile();
    void editorScrollReusesPixels();
};

void SmoothScrollTests::defaultsAndIndependentDirections() {
    QSet<QString> ids;
    for (const auto& profile : scrollProfiles()) {
        QVERIFY2(!ids.contains(profile.id), qPrintable(profile.id));
        ids.insert(profile.id);
        for (const auto direction : {Qt::Vertical, Qt::Horizontal}) {
            const auto value = scrollSettings(profile.id, direction);
            QVERIFY(value.enabled);
            QCOMPARE(value.durationMs, 200);
            QCOMPARE(value.step, 100);
        }
    }
    setScrollSettings(QStringLiteral("editor"), Qt::Vertical, {false, 320, 210});
    QCOMPARE(scrollSettings(QStringLiteral("editor"), Qt::Vertical).step, 210);
    QCOMPARE(scrollSettings(QStringLiteral("editor"), Qt::Horizontal).step, 100);
    QCOMPARE(scrollSettings(QStringLiteral("settingsAppearancePage"), Qt::Vertical).step, 100);
    QCOMPARE(scrollSettingsValues()
                 .value(QStringLiteral("editor"))
                 .toMap()
                 .value(QStringLiteral("vertical"))
                 .toMap()
                 .value(QStringLiteral("enabled"))
                 .toBool(),
             false);
}

void SmoothScrollTests::wheelAccumulatesAndReverses() {
    QScrollArea area;
    prepare(area);
    QVERIFY(QTest::qWaitForWindowExposed(&area));
    auto* bar = area.verticalScrollBar();
    QSignalSpy frames(bar, &QScrollBar::valueChanged);
    wheel(area.viewport());
    auto* animation = movement(area);
    QVERIFY(animation);
    QCOMPARE(bar->value(), 0);
    QCOMPARE(animation->state(), QAbstractAnimation::Running);
    QTRY_VERIFY(bar->value() > 0 && bar->value() < 100);
    QTRY_COMPARE(bar->value(), 100);
    QVERIFY(frames.size() > 2);
    wheel(area.viewport());
    wheel(area.viewport());
    QCOMPARE(animation->endValue().toInt(), 300);
    animation->setCurrentTime(90);
    wheel(area.viewport(), QPoint(0, 120));
    QCOMPARE(animation->endValue().toInt(), 200);
    wheel(area.viewport(), QPoint(0, 120));
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), 100);
    wheel(area.viewport(), QPoint(-120, 0));
    auto* horizontal = movement(area, Qt::Horizontal);
    QVERIFY(horizontal);
    horizontal->setCurrentTime(horizontal->duration());
    QCOMPARE(area.horizontalScrollBar()->value(), 100);
    wheel(area.viewport(), QPoint(0, -120), {}, Qt::ShiftModifier);
    horizontal->setCurrentTime(horizontal->duration());
    QCOMPARE(area.horizontalScrollBar()->value(), 200);
    bar->setValue(bar->maximum() - 10);
    wheel(bar);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), bar->maximum());
    wheel(bar);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
}

void SmoothScrollTests::directInputAndCancellation() {
    QScrollArea area;
    prepare(area);
    QVERIFY(QTest::qWaitForWindowExposed(&area));
    wheel(area.viewport());
    auto* animation = movement(area);
    auto* bar = area.verticalScrollBar();
    bar->setValue(300);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    wheel(area.viewport());
    wheel(area.viewport(), {}, QPoint(0, -37));
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QCOMPARE(bar->value(), 337);
    wheel(area.viewport());
    QTest::keyClick(&area, Qt::Key_PageDown);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    wheel(area.viewport());
    bar->setMaximum(bar->maximum() - 200);
    QCOMPARE(animation->state(), QAbstractAnimation::Running);
    bar->setMaximum(bar->value() + 5);
    QCOMPARE(animation->endValue().toInt(), bar->maximum());
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), bar->maximum());
    bar->setMaximum(6000);
    wheel(area.viewport());
    area.hide();
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    area.show();
    wheel(area.viewport());
    setScrollSettings(QStringLiteral("editor"), Qt::Vertical, {false, 200, 210});
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    const int before = bar->value();
    wheel(area.viewport());
    QCOMPARE(bar->value(), before + 210);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    setScrollSettings(QStringLiteral("editor"), Qt::Vertical, {true, 0, 100});
    wheel(area.viewport());
    QCOMPARE(bar->value(), before + 310);
    setScrollSettings(QStringLiteral("editor"), Qt::Vertical, {});
    wheel(area.viewport());
    bar->setSliderDown(true);
    bar->setValue(77);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    bar->setSliderDown(false);
    wheel(area.viewport());
    setAnimationsEnabled(*qApp, false);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    wheel(area.viewport());
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
}

void SmoothScrollTests::nestedAreaHandsWheelToParent() {
    QScrollArea outer;
    auto* content = new QWidget;
    content->setMinimumSize(400, 1600);
    auto* layout = new QVBoxLayout(content);
    auto* inner = new QScrollArea(content);
    auto* inside = new QWidget;
    inside->setMinimumSize(300, 1200);
    inner->setWidget(inside);
    inner->setFixedHeight(200);
    layout->addWidget(inner);
    layout->addStretch();
    outer.setWidget(content);
    outer.resize(600, 400);
    installSmoothScroll(outer, QStringLiteral("messageCard"));
    installSmoothScroll(*inner, QStringLiteral("messageText"));
    outer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&outer));
    inner->verticalScrollBar()->setValue(inner->verticalScrollBar()->maximum());
    // Qt пересылает непринятое колесо родителю при доставке через QApplication.
    const auto point = inner->viewport()->rect().center();
    QWheelEvent event(point, inner->viewport()->mapToGlobal(point), {}, QPoint(0, -120),
                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(inner->viewport(), &event);
    QVERIFY(movement(outer));
    QCOMPARE(movement(outer)->state(), QAbstractAnimation::Running);
    QCOMPARE(movement(outer)->endValue().toInt(), 100);
    movement(outer)->setCurrentTime(movement(outer)->duration());
    QCOMPARE(outer.verticalScrollBar()->value(), 100);
}

void SmoothScrollTests::scrollBarTrackAnimatesAndDraggingStaysDirect() {
    QScrollArea area;
    prepare(area);
    QVERIFY(QTest::qWaitForWindowExposed(&area));
    auto* bar = area.verticalScrollBar();
    QStyleOptionSlider option;
    option.initFrom(bar);
    option.orientation = Qt::Vertical;
    option.minimum = bar->minimum();
    option.maximum = bar->maximum();
    option.pageStep = bar->pageStep();
    option.sliderPosition = bar->sliderPosition();
    const auto track = bar->style()->subControlRect(QStyle::CC_ScrollBar, &option,
                                                    QStyle::SC_ScrollBarAddPage, bar);
    QVERIFY(!track.isEmpty());
    QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, track.center());
    auto* animation = movement(area);
    QVERIFY(animation);
    QCOMPARE(animation->state(), QAbstractAnimation::Running);
    QTRY_COMPARE(bar->value(), bar->pageStep());
    option.sliderPosition = bar->sliderPosition();
    const auto handle = bar->style()->subControlRect(QStyle::CC_ScrollBar, &option,
                                                     QStyle::SC_ScrollBarSlider, bar);
    wheel(area.viewport());
    QTest::mousePress(bar, Qt::LeftButton, Qt::NoModifier, handle.center());
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QTest::mouseMove(bar, handle.center() + QPoint(0, 40));
    QTest::mouseRelease(bar, Qt::LeftButton, Qt::NoModifier, handle.center() + QPoint(0, 40));
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
}

void SmoothScrollTests::settingsAreSearchableAndLive() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1100, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    search->setText(QStringLiteral("Текст документа расстояние за шаг"));
    QCOMPARE(results->count(), 1);
    emit results->itemActivated(results->item(0));
    auto* step = page->findChild<QSpinBox*>(QStringLiteral("scrollStep_editor_vertical"));
    auto* duration = page->findChild<QSpinBox*>(QStringLiteral("scrollDuration_editor_vertical"));
    auto* enabled = page->findChild<QCheckBox*>(QStringLiteral("scrollEnabled_editor_vertical"));
    QVERIFY(step && duration && enabled);
    QCOMPARE(step->value(), 100);
    QVERIFY(enabled->isChecked());
    step->setValue(210);
    duration->setValue(320);
    QVERIFY(settingsChanges(*qApp)
                .value(QStringLiteral("application"))
                .toObject()
                .contains(QStringLiteral("scrolling.editor.vertical.step")));
    QCOMPARE(scrollSettings(QStringLiteral("editor"), Qt::Vertical).step, 210);
    QCOMPARE(scrollSettings(QStringLiteral("editor"), Qt::Horizontal).step, 100);
    QCoreApplication::processEvents();
    QTest::qWait(250);
    for (auto* label : page->currentSection()->content()->findChildren<QLabel*>()) {
        if (label->isVisible() && label->hasHeightForWidth())
            QVERIFY2(label->height() >= label->heightForWidth(label->width()),
                     qPrintable(label->text()));
    }
    QVERIFY(enabled->height() >= enabled->heightForWidth(enabled->width()));
    const QDir artifacts(notex::test::testArtifactDirectory());
    const auto snapshot = window.grab();
    qInfo() << "SCROLL_SETTINGS_GEOMETRY" << "dpr" << snapshot.devicePixelRatio() << "logical"
            << window.size() << "pixels" << snapshot.size();
    QVERIFY(snapshot.save(artifacts.filePath(QStringLiteral("scroll-settings.png"))));
    search->setText(QStringLiteral("Текст документа горизонтальная длительность"));
    QCOMPARE(results->count(), 1);
    emit results->itemActivated(results->item(0));
    auto* horizontalDuration =
        page->findChild<QSpinBox*>(QStringLiteral("scrollDuration_editor_horizontal"));
    QVERIFY(horizontalDuration);
    QTRY_VERIFY(window.focusWidget() == horizontalDuration ||
                horizontalDuration->isAncestorOf(window.focusWidget()));
    QCOMPARE(horizontalDuration->value(), 200);
    QCOMPARE(duration->value(), 320);
    window.returnToEditor();
    auto* editor = window.activeDocument()->editor();
    editor->setPlainText(QStringLiteral("Строка для прокрутки\n").repeated(2000));
    QCoreApplication::processEvents();
    editor->verticalScrollBar()->setValue(0);
    wheel(editor->viewport());
    auto* animation = movement(*editor);
    QVERIFY(animation);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(editor->verticalScrollBar()->value(), 210);
    const auto originalFont = editor->font();
    wheel(editor->viewport(), QPoint(0, 120), {}, Qt::ControlModifier);
    QVERIFY(editor->font().pointSizeF() > originalFont.pointSizeF() ||
            editor->font().pixelSize() > originalFont.pixelSize());
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
}

void SmoothScrollTests::documentAndSettingsTabsScrollInPixels() {
    MainWindow window;
    for (int i = 0; i < 14; ++i)
        window.addUntitledDocument();
    window.resize(800, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* documents = window.findChild<DocumentTabBar*>();
    documents->setCurrentIndex(0);
    QCoreApplication::processEvents();
    const int selected = documents->currentIndex();
    const int before = documents->tabRect(0).x();
    wheel(documents);
    auto* animation = movement(*documents, Qt::Horizontal);
    QVERIFY(animation);
    animation->setCurrentTime(animation->duration());
    QVERIFY(documents->tabRect(0).x() < before);
    QCOMPARE(documents->currentIndex(), selected);
    documents->setTabPinned(0, true);
    QCoreApplication::processEvents();
    const QRect pinned = documents->tabDisplayRect(0);
    wheel(documents);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(documents->tabDisplayRect(0), pinned);
    SettingsTabWidget settings;
    for (int i = 0; i < 8; ++i)
        settings.addTab(new QWidget, QStringLiteral("Длинная вкладка %1").arg(i));
    installSmoothTabScroll(*settings.tabBar(), QStringLiteral("animationTabs"));
    settings.resize(400, 260);
    settings.show();
    QVERIFY(QTest::qWaitForWindowExposed(&settings));
    const std::unique_ptr<QStyle> nativeStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QCOMPARE(
        settings.tabBar()->style()->styleHint(QStyle::SH_TabBar_AllowWheelScrolling, nullptr,
                                              settings.tabBar()),
        nativeStyle->styleHint(QStyle::SH_TabBar_AllowWheelScrolling, nullptr, settings.tabBar()));
    const int start = settings.tabBar()->tabRect(0).x();
    wheel(settings.tabBar());
    animation = movement(*settings.tabBar(), Qt::Horizontal);
    QVERIFY(animation);
    animation->setCurrentTime(animation->duration());
    QVERIFY(settings.tabBar()->tabRect(0).x() < start);
    QCOMPARE(settings.currentIndex(), 0);
    QToolButton* right = nullptr;
    for (auto* button : settings.tabBar()->findChildren<QToolButton*>())
        if (button->arrowType() == Qt::RightArrow && button->isVisible())
            right = button;
    QVERIFY(right && right->isEnabled());
    const int beforeButton = settings.tabBar()->tabRect(0).x();
    QTest::mouseClick(right, Qt::LeftButton);
    QTRY_VERIFY(settings.tabBar()->tabRect(0).x() < beforeButton);
}

void SmoothScrollTests::everyCreatedAreaHasAProfile() {
    QSet<QString> profiles;
    for (const auto& profile : scrollProfiles())
        profiles.insert(profile.id);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1000, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    const auto sections = page->findChildren<SettingsSection*>();
    for (auto* section : sections) {
        page->openSection(section);
        QCoreApplication::processEvents();
        for (auto* area : page->findChildren<QAbstractScrollArea*>()) {
            if (!area->isVisibleTo(page))
                continue;
            QVERIFY2(!area->property("notexScrollProfile").toString().isEmpty(),
                     qPrintable(area->objectName()));
            QVERIFY2(profiles.contains(area->property("notexScrollProfile").toString()),
                     qPrintable(area->property("notexScrollProfile").toString()));
        }
    }
}

void SmoothScrollTests::editorScrollReusesPixels() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(640, 480);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* editor = window.activeDocument()->editor();
    editor->setLineWrapMode(QTextEdit::NoWrap);
    editor->setReadOnly(true);
    editor->setPlainText(
        (QStringLiteral("Строка с нижними выносами руф ").repeated(15) + QLatin1Char('\n'))
            .repeated(1000));
    (void)editor->document()->documentLayout()->documentSize();
    auto* viewport = editor->viewport();
    auto* vertical = editor->verticalScrollBar();
    vertical->setValue(1000);
    // Отложенный подсчёт слов меняет ширины строки состояния и геометрию окна.
    // Измеряем саму прокрутку после завершения этой независимой операции.
    QTRY_VERIFY(window.activeDocument()->wordCount() > 0);
    QTest::qWait(30);
    notex::test::PaintRegionRecorder paints;
    viewport->installEventFilter(&paints);
    for (auto* bar : {vertical, editor->horizontalScrollBar()}) {
        const auto position = bar->value();
        paints.clear();
        bar->setValue(position + 80);
        QTest::qWait(30);
        const auto area = qint64(viewport->width()) * viewport->height();
        QVERIFY(paints.paintCount() > 0);
        qInfo() << "EDITOR_SCROLL_REGION" << bar->orientation() << paints.paintCount()
                << paints.paintedArea() << paints.paintedRegion() << viewport->autoFillBackground();
        QVERIFY2(
            paints.paintedArea() < area / 2,
            qPrintable(
                QStringLiteral("painted %1, viewport %2").arg(paints.paintedArea()).arg(area)));
        const auto reference = viewport->grab().toImage();
        bar->setValue(position + 160);
        QTest::qWait(30);
        bar->setValue(position + 80);
        QTest::qWait(30);
        QCOMPARE(viewport->grab().toImage(), reference);
    }
    editor->setCurrentLineHighlightEnabled(true);
    editor->setTextCursor(editor->cursorForPosition(viewport->rect().center()));
    QTest::qWait(30);
    const auto position = vertical->value();
    const auto highlighted = viewport->grab().toImage();
    vertical->setValue(position + 80);
    QTest::qWait(30);
    vertical->setValue(position);
    QTest::qWait(30);
    const auto restored = viewport->grab().toImage();
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(highlighted.save(artifacts.filePath(QStringLiteral("scroll-highlight-before.png"))));
    QVERIFY(restored.save(artifacts.filePath(QStringLiteral("scroll-highlight-after.png"))));
    QCOMPARE(restored, highlighted);
}

static int performanceProbe() {
    notex::test::PaintRegionRecorder viewportPaints, overlayPaints;
    const auto cpu = [] {
#ifdef Q_OS_WIN
        FILETIME creation{}, exit{}, kernel{}, user{};
        GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user);
        const auto ticks = [](FILETIME v) {
            return (quint64(v.dwHighDateTime) << 32) | v.dwLowDateTime;
        };
        return (ticks(kernel) + ticks(user)) / 10000.0;
#else
        return 0.0;
#endif
    };
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1100, 760);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window))
        return 1;
    auto* editor = window.activeDocument()->editor();
    editor->viewport()->installEventFilter(&viewportPaints);
    window.findChild<QWidget*>(QStringLiteral("editorCornerOverlay"))
        ->installEventFilter(&overlayPaints);
    editor->setPlainText(QStringLiteral("Строка для замера прокрутки документа\n").repeated(20000));
    QCoreApplication::processEvents();
    for (bool smooth : {false, true}) {
        setScrollSettings(QStringLiteral("editor"), Qt::Vertical, {smooth, 200, 100});
        editor->verticalScrollBar()->setValue(10000);
        QTest::qWait(300);
        QElapsedTimer timer;
        const qreal before = cpu();
        timer.start();
        for (int i = 0; i < 400; ++i) {
            wheel(editor->viewport(), QPoint(0, i % 4 == 0 ? 120 : -120));
            if (auto* animation = movement(*editor))
                animation->setCurrentTime(qMin(16, animation->duration()));
            QCoreApplication::processEvents();
        }
        finishSmoothScroll(*editor);
        qInfo() << "EDITOR_WHEEL" << smooth << "elapsed_ms" << timer.nsecsElapsed() / 1000000.0
                << "cpu_ms" << cpu() - before;
        editor->verticalScrollBar()->setValue(10000);
        QTest::qWait(250);
        const qreal pacedCpu = cpu();
        viewportPaints.clear();
        overlayPaints.clear();
        timer.restart();
        for (int i = 0; i < 20; ++i) {
            wheel(editor->viewport());
            QTest::qWait(80);
        }
        QTest::qWait(250);
        qInfo() << "EDITOR_PACED_WHEEL" << smooth << "elapsed_ms"
                << timer.nsecsElapsed() / 1000000.0 << "cpu_ms" << cpu() - pacedCpu
                << "final_position" << editor->verticalScrollBar()->value();
        qInfo() << "EDITOR_PAINTS" << viewportPaints.paintCount() << viewportPaints.paintedArea()
                << overlayPaints.paintCount() << overlayPaints.paintedArea();
        const qreal idle = cpu();
        QTest::qWait(2000);
        qInfo() << "EDITOR_IDLE" << smooth << "cpu_ms" << cpu() - idle;
    }
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS_EX memory{};
    K32GetProcessMemoryInfo(GetCurrentProcess(),
                            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory));
    qInfo() << "EDITOR_MEMORY_MB" << memory.PrivateUsage / 1048576.0;
#endif
    return 0;
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    registerApplicationFonts();
    applyLogicalPixelApplicationFont(app);
    applyApplicationPalette(app);
    installContextMenuStyle(app);
    initializeAnimationSettings(app);
    if (app.arguments().contains(QStringLiteral("--scroll-performance-probe"))) {
        qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& message) {
            const auto line = message.toUtf8();
            std::fwrite(line.constData(), 1, size_t(line.size()), stderr);
            std::fputc('\n', stderr);
            std::fflush(stderr);
        });
        return performanceProbe();
    }
    SmoothScrollTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "smooth_scroll_tests.moc"
