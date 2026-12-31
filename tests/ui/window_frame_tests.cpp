#include "support/test_artifacts.h"

#include "application/application_controller.h"
#include "application/application_coordinator.h"
#include "application/single_instance_channel.h"
#include "ui/appearance_color_settings.h"
#include "ui/application_palette.h"
#include "ui/command_bar.h"
#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/document_action_panel.h"
#include "ui/document_tab_bar.h"
#include "ui/document_view.h"
#include "ui/editor_shadow_settings.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/find_replace_dialog.h"
#include "ui/hover_delay.h"
#include "ui/in_app_message_dialog.h"
#include "ui/logical_pixel_font.h"
#include "ui/logical_pixel_font_editor.h"
#include "ui/main_window.h"
#include "ui/notification_appearance_page.h"
#include "ui/notification_appearance_settings.h"
#include "ui/rounded_scroll_bar.h"
#include "ui/settings_changes.h"
#include "ui/settings_page.h"
#include "ui/text_editor.h"
#include "ui/title_bar.h"
#include "ui/transient_notification.h"
#include "ui/window_frame_controller.h"

#include <QAbstractButton>
#include <QAbstractNativeEventFilter>
#include <QAction>
#include <QApplication>
#include <QBackingStore>
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QEnterEvent>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFont>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QGroupBox>
#include <QHelpEvent>
#include <QHoverEvent>
#include <QImage>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPropertyAnimation>
#include <QProxyStyle>
#include <QPushButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOption>
#include <QStyleOptionSlider>
#include <QStyleOptionSpinBox>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QUuid>
#include <QVariant>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QWindow>
#include <QtTest>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <thread>
#include <utility>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <dwmapi.h>
#include <windows.h>
#include <windowsx.h>
#endif

#include "support/ui_test_support.h"

using namespace notex::test;

// Проверяет платформенную рамку, кнопки окна, DPI и полноэкранный режим.
class WindowFrameTests final : public QObject {
    Q_OBJECT

  public:
    static void initMain() { notex::ui::configureApplicationTextRasterization(); }

  private slots:
    void initTestCase();
    void nativeWindowButtonsUseCommonToolTips();
    void windowControlHoverClearsAcrossNativePopup();
    void windowControlHighlightsAnimateFor80Milliseconds();
    void windowModesRestoreGeometryAndStayIndependent();
    void fullScreenTransitionsKeepWindowVisible_data();
    void fullScreenTransitionsKeepWindowVisible();
    void fullScreenReturnsDirectlyToPreviousState_data();
    void fullScreenReturnsDirectlyToPreviousState();
    void fullScreenDisablesFrameDraggingAndWindowControls();
    void nativeActivationKeepsCustomTitleBar();
    void nativeCaptionPaintIsSuppressedDuringStyleChanges();
    void fullScreenTransitionDoesNotExposeResizeBorder();
    void nativeFrameAndShadowRemainVisibleAfterFullScreen();
    void windowsUsesPerMonitorV2DpiAwareness();
    void windowControlButtonsUseConsistentRoundedDesign();
    void titleBarSingleClickDoesNotToggleMaximized();
    void titleBarDoubleClickTogglesMaximized();
    void maximizedTitleBarReachesTopEdge();
    void windowsHybridFrameUsesNativeHitTesting();
    void nativeResizeUpdatesBackingStoreImmediately();
    void nativeMouseLeaveClearsWindowHover();
};

void WindowFrameTests::initTestCase() {
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    notex::ui::registerApplicationFonts();
    notex::ui::applyLogicalPixelApplicationFont(*qApp);
    notex::ui::applyApplicationPalette(*qApp);
}

void WindowFrameTests::nativeWindowButtonsUseCommonToolTips() {
    using namespace notex::ui;
    QToolTip::hideText();
    QTRY_VERIFY(!QToolTip::isVisible());
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    const QPoint oldCursor = QCursor::pos();
    const auto restoreCursor = qScopeGuard([oldCursor] {
        QCursor::setPos(oldCursor);
        QToolTip::hideText();
    });
    auto* title = window.findChild<TitleBar*>();
    QVERIFY(title);
    for (const bool maximized : {false, true}) {
        maximized ? window.showMaximized() : window.showNormal();
        QTRY_COMPARE(window.isMaximized(), maximized);
        for (const auto area : {WindowFrameArea::MinimizeButton, WindowFrameArea::CloseButton}) {
            auto* button = title->findChild<QPushButton*>(area == WindowFrameArea::MinimizeButton
                                                              ? QStringLiteral("minimizeButton")
                                                              : QStringLiteral("closeButton"));
            QVERIFY(button);
#ifdef Q_OS_WIN
            // Windows не должна считать центр этих кнопок системной областью заголовка:
            // иначе DefWindowProc может независимо запустить жёлтую подсказку.
            QCOMPARE(nativeHitTest(window, button->mapToGlobal(button->rect().center())),
                     LRESULT(HTCLIENT));
#endif
            qInfo() << "Caption tooltip" << button->objectName() << "maximized:" << maximized;
            // Переводим курсор из поля: SetCursorPos в ту же точку не создаёт нового наведения.
            QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
            QTest::mouseMove(button, button->rect().center());
            const QString expected = area == WindowFrameArea::MinimizeButton
                                         ? QString::fromUtf8("Свернуть")
                                         : QString::fromUtf8("Закрыть");
            const auto hoverContext = [&] {
                const auto cursor = QCursor::pos();
                const auto center = button->mapToGlobal(button->rect().center());
                const auto* hovered = QApplication::widgetAt(cursor);
                return QStringLiteral("cursor=%1,%2 center=%3,%4 active=%5 underMouse=%6 "
                                      "nativeHover=%7 widget=%8 expected=%9 actual=%10")
                    .arg(cursor.x())
                    .arg(cursor.y())
                    .arg(center.x())
                    .arg(center.y())
                    .arg(window.isActiveWindow())
                    .arg(button->underMouse())
                    .arg(button->property("nativeHover").toBool())
                    .arg(hovered ? hovered->objectName() : QStringLiteral("<none>"))
                    .arg(expected, QToolTip::text());
            };
            QTRY_VERIFY2(QToolTip::text() == expected, qPrintable(hoverContext()));
            QPointer<QWidget> tip;
            const auto findCurrentTip = [&] {
                for (QWidget* widget : QApplication::topLevelWidgets()) {
                    auto* label = qobject_cast<QLabel*>(widget);
                    if (label && widget->windowType() == Qt::ToolTip && widget->isVisible() &&
                        label->text() == expected && widget->width() > 0 && widget->height() > 0) {
                        tip = widget;
                        return true;
                    }
                }
                return false;
            };
            // Qt может ещё удалять подсказку предыдущего окна. Ищем актуальный текст,
            // а не сохраняем первую попавшуюся подсказку до завершения её замены.
            QTRY_VERIFY(findCurrentTip());
            QVERIFY(tip);
            QVERIFY(tip->property("notexToolTipStyled").toBool());
            QCOMPARE(tip->property("notexToolTipCornerRadius").toDouble(), 9.0);
            QVERIFY(tip->grab().save(QDir(notex::test::testArtifactDirectory())
                                         .filePath(area == WindowFrameArea::MinimizeButton
                                                       ? "minimize-tooltip.png"
                                                       : "close-tooltip.png")));
#ifdef Q_OS_WIN
            // Проверяем также окна Win32: обычная подсказка не входит в topLevelWidgets Qt.
            const auto nativeToolTipCount = [] {
                int count = 0;
                EnumWindows(
                    [](HWND handle, LPARAM parameter) -> BOOL {
                        DWORD process = 0;
                        GetWindowThreadProcessId(handle, &process);
                        wchar_t className[64]{};
                        GetClassNameW(handle, className, 64);
                        if (process == GetCurrentProcessId() && IsWindowVisible(handle) &&
                            QString::fromWCharArray(className) ==
                                QStringLiteral("tooltips_class32")) {
                            ++*reinterpret_cast<int*>(parameter);
                        }
                        return TRUE;
                    },
                    reinterpret_cast<LPARAM>(&count));
                return count;
            };
            QTest::qWait(1500);
            QCOMPARE(nativeToolTipCount(), 0);
#endif
            title->setNativeHoveredArea(WindowFrameArea::Client);
            QCursor::setPos(window.mapToGlobal(QPoint(window.width() / 2, window.height() / 2)));
            QTRY_VERIFY(!QToolTip::isVisible());
        }
    }
    QToolTip::hideText();
#ifdef Q_OS_WIN
    auto* minimize = title->findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    auto* close = title->findChild<QPushButton*>(QStringLiteral("closeButton"));
    QVERIFY(minimize && close);
    clickNativeSystemButton(window, minimize);
    QTRY_VERIFY(window.isMinimized());
    window.showNormal();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTRY_VERIFY(!window.isMinimized());
    clickNativeSystemButton(window, close);
    QTRY_VERIFY(!window.isVisible());
#endif
}

void WindowFrameTests::windowControlHoverClearsAcrossNativePopup() {
#ifndef Q_OS_WIN
    QSKIP("Windows Snap Layouts hover regression");
#else
    using namespace notex::ui;
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    auto* title = window.findChild<TitleBar*>();
    QVERIFY(title);
    auto* maximize = title->findChild<QPushButton*>(QStringLiteral("maximizeButton"));
    auto* frame = window.findChild<WindowFrameController*>();
    QVERIFY(maximize && frame);
    auto* delayTimer = maximize->findChild<QTimer*>(QStringLiteral("hoverDelayTimer"));
    QVERIFY(delayTimer);
    (void)window.winId();
    const QPoint oldCursor = QCursor::pos();
    const auto restore = qScopeGuard([oldCursor] { QCursor::setPos(oldCursor); });
    const auto sendNative = [&](const UINT type, const WPARAM hit = 0) {
        MSG message{};
        message.hwnd = reinterpret_cast<HWND>(window.winId());
        message.message = type;
        message.wParam = hit;
        message.lParam = screenPointParameter(maximize->mapToGlobal(maximize->rect().center()));
        qintptr result = 0;
        frame->handleNativeEvent(QByteArrayLiteral("windows_generic_MSG"), &message, &result);
    };
    for (const int width : {420, 1000}) {
        window.resize(width, 500);
        // Скрытое окно исключает конкуренцию с реальным Snap и с пользователем.
        window.move(200, 180);
        QCoreApplication::processEvents();
        QCursor::setPos(maximize->mapToGlobal(maximize->rect().center()));
        QVERIFY(pointerHighlightContains(maximize, maximize->mapFromGlobal(QCursor::pos())));
        sendNative(WM_NCMOUSEMOVE, HTMAXBUTTON);
        // Проверяем последовательность событий атомарно, без конкуренции с очередью Win32.
        QVERIFY(QMetaObject::invokeMethod(delayTimer, "timeout", Qt::DirectConnection));
        QVERIFY(maximize->property("notexDelayedHover").toBool());
        // Snap может перехватить указатель, пока его координата ещё внутри кнопки.
        // Событие выхода должно сбросить наведение без повторного включения по координате.
        sendNative(WM_NCMOUSELEAVE);
        QVERIFY(!maximize->property("nativeHover").toBool());
        QVERIFY(!maximize->property("notexDelayedHover").toBool());
        QTest::qWait(120);
        QVERIFY(!maximize->property("notexDelayedHover").toBool());

        sendNative(WM_NCMOUSEMOVE, HTMAXBUTTON);
        QVERIFY(QMetaObject::invokeMethod(delayTimer, "timeout", Qt::DirectConnection));
        QVERIFY(maximize->property("notexDelayedHover").toBool());
        // Возврат в ребёнка окна тоже снимает старое наведение, даже без нативного Leave.
        QCursor::setPos(editor->viewport()->mapToGlobal(editor->viewport()->rect().center()));
        QEnterEvent enter(editor->viewport()->rect().center(), QPointF(), QCursor::pos());
        QApplication::sendEvent(editor->viewport(), &enter);
        QTRY_VERIFY(!maximize->property("nativeHover").toBool());
        QTRY_VERIFY(!maximize->property("notexDelayedHover").toBool());
    }
#endif
}

void WindowFrameTests::windowControlHighlightsAnimateFor80Milliseconds() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    const QPoint oldCursor = QCursor::pos();
    const auto restore = qScopeGuard([oldCursor] { QCursor::setPos(oldCursor); });
    for (const char* name : {"minimizeButton", "maximizeButton", "closeButton"}) {
        auto* button = window.findChild<QPushButton*>(QString::fromLatin1(name));
        QVERIFY(button);
        auto* animation = button->findChild<QVariantAnimation*>(
            QStringLiteral("windowControlHighlightAnimation"));
        QVERIFY(animation);
        QCOMPARE(animation->duration(), 80);
        notex::ui::HoverDelay* delay = nullptr;
        for (QObject* child : button->children()) {
            if (auto* candidate = dynamic_cast<notex::ui::HoverDelay*>(child)) {
                delay = candidate;
            }
        }
        QVERIFY(delay);
        delay->setHovered(false);
        animation->setCurrentTime(80);
        const qreal dpr = button->devicePixelRatioF();
        const QPoint sample(qRound(12 * dpr), qRound(10 * dpr));
        const QColor background = button->property("notexBackgroundColor").value<QColor>();
        const QColor highlight =
            button
                ->property(name == QByteArray("closeButton") ? "notexCloseHoverColor"
                                                             : "notexHoverColor")
                .value<QColor>();
        QTest::mouseMove(button, button->rect().center());
        delay->setHovered(true);
        QTRY_VERIFY(button->property("notexDelayedHover").toBool());
        animation->setCurrentTime(0);
        QCOMPARE(button->grab().toImage().pixelColor(sample), background);
        animation->setCurrentTime(40);
        const QImage appearingImage = button->grab().toImage();
        const QColor appearing = appearingImage.pixelColor(sample);
        QVERIFY(appearing != background && appearing != highlight);
        QVERIFY(appearingImage.save(
            QDir(notex::test::testArtifactDirectory())
                .filePath(QStringLiteral("%1-highlight-40ms.png").arg(QString::fromLatin1(name)))));
        animation->setCurrentTime(80);
        QCOMPARE(button->grab().toImage().pixelColor(sample), highlight);
        delay->setHovered(false);
        animation->setCurrentTime(0);
        QCOMPARE(button->grab().toImage().pixelColor(sample), highlight);
        animation->setCurrentTime(40);
        const QImage disappearingImage = button->grab().toImage();
        const QColor disappearing = disappearingImage.pixelColor(sample);
        QVERIFY(disappearing != background && disappearing != highlight);
        QVERIFY(disappearingImage.save(
            QDir(notex::test::testArtifactDirectory())
                .filePath(QStringLiteral("%1-fade-40ms.png").arg(QString::fromLatin1(name)))));
        animation->setCurrentTime(80);
        QCOMPARE(button->grab().toImage().pixelColor(sample), background);
        QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    }
}

void WindowFrameTests::windowModesRestoreGeometryAndStayIndependent() {
    using namespace notex::ui;
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("Несохранённый текст"));
    window.resize(920, 640);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateWindow();
    editor->setFocus();
    QTRY_VERIFY(window.isActiveWindow());
    const QRect normal = window.geometry();
    auto* full = window.findChild<QToolButton*>(QStringLiteral("fullScreenCommandButton"));
    auto* top = window.findChild<QToolButton*>(QStringLiteral("alwaysOnTopCommandButton"));
    QVERIFY(full && top);
    QVERIFY(!full->isChecked());
    QVERIFY(!top->isChecked());
    QCOMPARE(full->size(), QSize(32, 32));
    QCOMPARE(top->iconSize(), QSize(20, 20));
    QVERIFY(full->toolTip().contains(QStringLiteral("F11")));
    QVERIFY(top->toolTip().contains(QStringLiteral("F12")));
    const QDir folder(notex::test::testArtifactDirectory());
    QVERIFY(window.grab().save(folder.filePath("window-modes-normal.png")));
    QTest::keyClick(editor, Qt::Key_F12);
    QTRY_VERIFY(top->isChecked());
    QVERIFY(window.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
#ifdef Q_OS_WIN
    QVERIFY(GetWindowLongPtrW(reinterpret_cast<HWND>(window.winId()), GWL_EXSTYLE) & WS_EX_TOPMOST);
#endif
    QTRY_COMPARE(window.geometry(), normal);
    QVERIFY(window.grab().save(folder.filePath("window-modes-top.png")));
    QTest::keyClick(editor, Qt::Key_F11);
    QTRY_VERIFY(window.isFullScreen());
    QVERIFY(full->isChecked());
    QTRY_COMPARE(window.geometry(), window.screen()->geometry());
    QVERIFY(top->isChecked());
    QVERIFY(window.grab().save(folder.filePath("window-modes-full-screen.png")));
    top->click();
    QVERIFY(!top->isChecked());
    QVERIFY(window.isFullScreen());
    QTRY_COMPARE(window.geometry(), window.screen()->geometry());
    full->click();
    QTRY_VERIFY(!window.isFullScreen());
    QTRY_COMPARE(window.geometry(), normal);
    QVERIFY(!full->isChecked());
    window.showMaximized();
    QTRY_VERIFY(window.isMaximized());
    full->click();
    QTRY_VERIFY(window.isFullScreen());
    top->click();
    QTRY_VERIFY(top->isChecked());
    QTRY_VERIFY(window.isActiveWindow());
    QSignalSpy fullTriggered(full->defaultAction(), &QAction::triggered);
    editor->setFocus();
    QTRY_VERIFY(editor->hasFocus());
    QTest::qWait(50); // Завершаем показ панели после смены нативного окна.
    QTest::keyClick(editor, Qt::Key_F11);
    QCOMPARE(fullTriggered.count(), 1);
    QTRY_VERIFY(!window.isFullScreen());
    QTRY_VERIFY(window.isMaximized());
    QTRY_VERIFY(window.isActiveWindow());
    QTest::qWait(50); // После смены режима завершаем активацию и показ.
    QTest::keyClick(editor, Qt::Key_F12);
    QVERIFY(!top->isChecked());
    QVERIFY(window.isMaximized());
    window.showNormal();
    QTRY_COMPARE(window.geometry(), normal);
    QCOMPARE(editor->toPlainText(), QStringLiteral("Несохранённый текст"));
    QVERIFY(window.isDocumentModified());
    MainWindow other;
    QVERIFY(!other.isFullScreen());
    QVERIFY(!other.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
}

void WindowFrameTests::fullScreenTransitionsKeepWindowVisible_data() {
    QTest::addColumn<bool>("maximized");
    QTest::addColumn<bool>("topmost");
    QTest::newRow("normal") << false << false;
    QTest::newRow("normal-topmost") << false << true;
    QTest::newRow("maximized") << true << false;
    QTest::newRow("maximized-topmost") << true << true;
}

void WindowFrameTests::fullScreenTransitionsKeepWindowVisible() {
    QFETCH(bool, maximized);
    QFETCH(bool, topmost);
    notex::ui::MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("Текст не исчезает при F11"));
    window.setWindowFlag(Qt::WindowStaysOnTopHint, topmost);
    window.resize(920, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QRect normal = window.geometry();
    if (maximized) {
        window.showMaximized();
        QTRY_VERIFY(window.isMaximized());
        QTest::qWait(250); // Геометрия приходит после синхронной смены состояния QWidget.
    }
    const QRect previous = window.geometry();
    auto* full = window.findChild<QAction*>(QStringLiteral("fullScreenAction"));
    QVERIFY(full);
    const WId handle = window.winId();

    // Проверяем весь синхронный переход, а не только видимость в его конце.
    class VisibilityProbe final : public QObject, public QAbstractNativeEventFilter {
      public:
        explicit VisibilityProbe(WId handle) : handle_(handle) {}
        int qtHides = 0;
        int nativeHides = 0;
        int hiddenStyles = 0;
        int destroyedWindows = 0;
        int nativePositionChanges = 0;

        bool eventFilter(QObject*, QEvent* event) override {
            if (event->type() == QEvent::Hide) {
                ++qtHides;
            }
            return false;
        }

        bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override {
#ifdef Q_OS_WIN
            if (type == QByteArrayLiteral("windows_generic_MSG") && message) {
                const auto* native = static_cast<const MSG*>(message);
                if (native->hwnd != reinterpret_cast<HWND>(handle_)) {
                    return false;
                }
                if (native->message == WM_SHOWWINDOW && native->wParam == FALSE) {
                    ++nativeHides;
                } else if (native->message == WM_WINDOWPOSCHANGING) {
                    ++nativePositionChanges;
                    const auto* position = reinterpret_cast<const WINDOWPOS*>(native->lParam);
                    if (position && (position->flags & SWP_HIDEWINDOW)) {
                        ++nativeHides;
                    }
                } else if (native->message == WM_STYLECHANGED &&
                           static_cast<LONG>(native->wParam) == GWL_STYLE) {
                    const auto* style = reinterpret_cast<const STYLESTRUCT*>(native->lParam);
                    if (style && !(style->styleNew & WS_VISIBLE)) {
                        ++hiddenStyles;
                    }
                } else if (native->message == WM_DESTROY) {
                    ++destroyedWindows;
                }
            }
#else
            Q_UNUSED(type)
            Q_UNUSED(message)
            Q_UNUSED(handle_)
#endif
            return false;
        }

      private:
        WId handle_;
    } probe(handle);
    window.installEventFilter(&probe);
    qApp->installNativeEventFilter(&probe);
    const auto removeProbe = qScopeGuard([&] {
        window.removeEventFilter(&probe);
        qApp->removeNativeEventFilter(&probe);
    });

    for (int phase = 0; phase < 4; ++phase) {
        full->trigger();
        QTRY_COMPARE(window.isFullScreen(), phase % 2 == 0);
        QCOMPARE(probe.qtHides, 0);
        QCOMPARE(probe.nativeHides, 0);
        QCOMPARE(probe.hiddenStyles, 0);
        QCOMPARE(probe.destroyedWindows, 0);
        QCOMPARE(window.winId(), handle);
        QVERIFY(window.isVisible());
        if (phase % 2 == 0) {
            QTRY_COMPARE(window.geometry(), window.screen()->geometry());
        } else {
            QCOMPARE(window.isMaximized(), maximized);
            QTRY_COMPARE(window.geometry(), previous);
        }
        QCOMPARE(window.windowFlags().testFlag(Qt::WindowStaysOnTopHint), topmost);
#ifdef Q_OS_WIN
        QVERIFY(IsWindowVisible(reinterpret_cast<HWND>(handle)) != FALSE);
        QCOMPARE((GetWindowLongPtrW(reinterpret_cast<HWND>(handle), GWL_EXSTYLE) & WS_EX_TOPMOST) !=
                     0,
                 topmost);
#endif
        QTest::qWait(50);
        QVERIFY(
            window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("fullscreen-visible-%1-%2.png")
                                                 .arg(QString::fromLatin1(QTest::currentDataTag()))
                                                 .arg(phase))));
    }
#ifdef Q_OS_WIN
    QVERIFY(probe.nativePositionChanges >= 4);
#endif
    qInfo() << "Full-screen visibility: Qt hides" << probe.qtHides << "native hides"
            << probe.nativeHides << "hidden styles" << probe.hiddenStyles;
    QCOMPARE(editor->toPlainText(), QStringLiteral("Текст не исчезает при F11"));
    QVERIFY(window.isDocumentModified());
    window.showNormal();
    QTRY_COMPARE(window.geometry(), normal);
}

void WindowFrameTests::fullScreenReturnsDirectlyToPreviousState_data() {
    QTest::addColumn<bool>("maximized");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("normal-keyboard") << false << true;
    QTest::newRow("normal-icon") << false << false;
    QTest::newRow("maximized-keyboard") << true << true;
    QTest::newRow("maximized-icon") << true << false;
}

void WindowFrameTests::fullScreenReturnsDirectlyToPreviousState() {
    QFETCH(bool, maximized);
    QFETCH(bool, keyboard);
    using namespace notex::ui;
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("Текст остаётся в документе"));
    window.resize(920, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QRect normal = window.geometry();
    auto* frame = window.findChild<WindowFrameController*>();
    auto* icon = window.findChild<QToolButton*>(QStringLiteral("fullScreenCommandButton"));
    QVERIFY(frame && icon);
    if (maximized) {
        frame->toggleMaximizedWindow();
        QTRY_VERIFY(window.isMaximized());
    }
    window.activateWindow();
    editor->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTest::qWait(250);
    const QRect previous = window.geometry();
    const auto toggle = [&] {
        if (keyboard) {
            editor->setFocus();
            QTest::keyClick(editor, Qt::Key_F11);
        } else {
            icon->click();
        }
    };
    toggle();
    QTRY_VERIFY(window.isFullScreen());
    QTest::qWait(350);
    QVERIFY(window.isFullScreen());
    QVERIFY(!window.findChild<QPushButton*>(QStringLiteral("closeButton"))->isVisible());

    class VisibleStateObserver final : public QObject {
      public:
        explicit VisibleStateObserver(QWidget& window) : window_(window) {}
        QList<Qt::WindowStates> states;
        QList<QRect> geometries;
        bool eventFilter(QObject*, QEvent* event) override {
            if (window_.isVisible() && window_.updatesEnabled() && event->type() == QEvent::Paint) {
                states.append(window_.windowState());
                geometries.append(window_.geometry());
            }
            return false;
        }

      private:
        QWidget& window_;
    } observer(window);
    window.installEventFilter(&observer);
    auto* title = window.findChild<TitleBar*>();
    QVERIFY(title);
    title->installEventFilter(&observer);
    toggle();
    QTRY_VERIFY(!window.isFullScreen());
    if (keyboard) {
        // Повтор уже нажатой F11 не должен снова включать полноэкранный режим.
        for (int repeat = 0; repeat < 3; ++repeat) {
            QKeyEvent press(QEvent::KeyPress, Qt::Key_F11, Qt::NoModifier, QString(), true, 1);
            QApplication::sendEvent(editor, &press);
            QKeyEvent release(QEvent::KeyRelease, Qt::Key_F11, Qt::NoModifier, QString(), true, 1);
            QApplication::sendEvent(editor, &release);
        }
    }
    QTest::qWait(650); // Учитываем отложенные сообщения Windows после возврата рамки.
    QVERIFY(!window.isFullScreen());
    QCOMPARE(window.isMaximized(), maximized);
    QCOMPARE(window.geometry(), previous);
    QVERIFY(!icon->isChecked());
    QVERIFY(window.findChild<QPushButton*>(QStringLiteral("closeButton"))->isVisible());
#ifdef Q_OS_WIN
    const HWND handle = reinterpret_cast<HWND>(window.winId());
    const bool wasTopmost = (GetWindowLongPtrW(handle, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    QVERIFY(SetWindowPos(handle, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) != FALSE);
    const auto restoreZOrder = qScopeGuard([&] {
        if (!wasTopmost) {
            SetWindowPos(handle, HWND_NOTOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    });
    QTest::qWait(100);
    DwmFlush();
    const QPoint origin = window.mapToGlobal(QPoint());
    const QImage screen =
        window.screen()
            ->grabWindow(0, origin.x(), origin.y(), window.width(), window.height())
            .toImage();
    QVERIFY(!screen.isNull());
    QVERIFY(screen.save(QDir(notex::test::testArtifactDirectory())
                            .filePath(QStringLiteral("fullscreen-return-%1.png")
                                          .arg(QString::fromLatin1(QTest::currentDataTag())))));
    const qreal dpr = screen.devicePixelRatio();
    for (const int y : {4, 12, 20}) {
        const QColor pixel = screen.pixelColor(qRound(window.width() / 2.0 * dpr), qRound(y * dpr));
        QVERIFY2(qAbs(pixel.red() - 228) <= 2 && qAbs(pixel.green() - 228) <= 2 &&
                     qAbs(pixel.blue() - 228) <= 2,
                 qPrintable(pixel.name()));
    }
#endif
    QVERIFY(!observer.states.isEmpty());
    for (const auto state : observer.states) {
        QVERIFY(!state.testFlag(Qt::WindowFullScreen));
        if (maximized) {
            QVERIFY2(state.testFlag(Qt::WindowMaximized),
                     "Выход из F11 показал промежуточное обычное окно перед развёрнутым");
        }
    }
    if (maximized) {
        for (const QRect& geometry : observer.geometries) {
            QCOMPARE(geometry, previous);
        }
    }
    QCOMPARE(editor->toPlainText(), QStringLiteral("Текст остаётся в документе"));
    QVERIFY(window.isDocumentModified());
    window.showNormal();
    QTRY_COMPARE(window.geometry(), normal);
}

void WindowFrameTests::fullScreenDisablesFrameDraggingAndWindowControls() {
    using namespace notex::ui;
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("Несохранённый текст"));
    window.resize(900, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QRect normal = window.geometry();
    auto* title = window.findChild<TitleBar*>();
    auto* drag = window.findChild<QWidget*>(QStringLiteral("titleDragArea"));
    auto* full = window.findChild<QAction*>(QStringLiteral("fullScreenAction"));
    auto* top = window.findChild<QAction*>(QStringLiteral("alwaysOnTopAction"));
    QVERIFY(title && drag && full && top);
    full->trigger();
    QTRY_VERIFY(window.isFullScreen());
    QTRY_COMPARE(window.geometry(), window.screen()->geometry());
    QCOMPARE(title->frameAreaAt(drag->mapTo(&window, drag->rect().center())),
             WindowFrameArea::Client);
    for (const auto* name : {"minimizeButton", "maximizeButton", "closeButton"}) {
        auto* button = window.findChild<QPushButton*>(QString::fromLatin1(name));
        QVERIFY(button);
        QVERIFY2(!button->isVisible(), name);
    }
    const QRect screen = window.screen()->geometry();
    const QPoint press = drag->rect().center();
    QTest::mousePress(drag, Qt::LeftButton, Qt::NoModifier, press);
    QTest::mouseMove(drag, press + QPoint(80, 150), 50);
    QTest::mouseRelease(drag, Qt::LeftButton, Qt::NoModifier, press + QPoint(80, 150));
    QTest::mouseDClick(drag, Qt::LeftButton, Qt::NoModifier, press);
    QTRY_COMPARE(window.geometry(), screen);
#ifdef Q_OS_WIN
    QCOMPARE(nativeHitTest(window, drag->mapToGlobal(press)), LRESULT(HTCLIENT));
    QCOMPARE(nativeHitTest(window, window.mapToGlobal(QPoint(1, 1))), LRESULT(HTCLIENT));
    auto* frame = window.findChild<WindowFrameController*>();
    QVERIFY(frame);
    for (const WPARAM command :
         {WPARAM(SC_MOVE | 2), WPARAM(SC_SIZE | 1), WPARAM(SC_MAXIMIZE), WPARAM(SC_RESTORE)}) {
        MSG message{};
        message.hwnd = reinterpret_cast<HWND>(window.winId());
        message.message = WM_SYSCOMMAND;
        message.wParam = command;
        qintptr result = -1;
        // Не запускаем модальный цикл SC_MOVE при ошибке: проверяем маршрутизацию сообщения.
        QVERIFY(
            frame->handleNativeEvent(QByteArrayLiteral("windows_generic_MSG"), &message, &result));
        QCOMPARE(result, qintptr(0));
        QCOMPARE(window.geometry(), screen);
    }
#endif
    for (int i = 0; i < 4; ++i) {
        top->trigger();
        QTRY_COMPARE(window.geometry(), screen);
        QVERIFY(!window.findChild<QPushButton*>(QStringLiteral("closeButton"))->isVisible());
    }
#ifdef Q_OS_WIN
    const HWND captureHandle = reinterpret_cast<HWND>(window.winId());
    const bool wasTopmost = (GetWindowLongPtrW(captureHandle, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    QVERIFY(SetWindowPos(captureHandle, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) != FALSE);
    const auto restoreZOrder = qScopeGuard([&] {
        if (!wasTopmost) {
            SetWindowPos(captureHandle, HWND_NOTOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    });
#endif
    QTest::qWait(100); // Захватываем своё окно, а не перекрывающее его приложение.
    const QPoint origin = window.mapToGlobal(QPoint());
    QVERIFY(window.screen()
                ->grabWindow(0, origin.x(), origin.y(), window.width(), window.height())
                .save(QDir(notex::test::testArtifactDirectory())
                          .filePath("fullscreen-fixed-screen.png")));
    full->trigger();
    QTRY_COMPARE(window.geometry(), normal);
    for (const auto* name : {"minimizeButton", "maximizeButton", "closeButton"}) {
        QVERIFY(window.findChild<QPushButton*>(QString::fromLatin1(name))->isVisible());
    }
    QCOMPARE(title->frameAreaAt(drag->mapTo(&window, drag->rect().center())),
             WindowFrameArea::Caption);
    QCOMPARE(editor->toPlainText(), QStringLiteral("Несохранённый текст"));
    QVERIFY(window.isDocumentModified());
}

void WindowFrameTests::nativeActivationKeepsCustomTitleBar() {
#ifndef Q_OS_WIN
    QSKIP("Проверка нативной отрисовки Windows.");
#else
    using namespace notex::ui;
    MainWindow window;
    window.addUntitledDocument();
    window.resize(900, 650);
    window.show();
    window.raise();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    const auto oldCursor = QCursor::pos();
    const auto restoreCursor = qScopeGuard([&] { QCursor::setPos(oldCursor); });
    QCursor::setPos(window.mapToGlobal(QPoint(300, 200)));
    auto* frame = window.findChild<WindowFrameController*>();
    auto* full = window.findChild<QAction*>(QStringLiteral("fullScreenAction"));
    auto* top = window.findChild<QAction*>(QStringLiteral("alwaysOnTopAction"));
    QVERIFY(frame && full && top);
    const QDir folder(notex::test::testArtifactDirectory());
    for (int phase = 0; phase < 6; ++phase) {
        if (phase == 1 || phase == 4) {
            full->trigger();
        } else if (phase == 2 || phase == 3 || phase == 5) {
            top->trigger();
        }
        const HWND captureHandle = reinterpret_cast<HWND>(window.winId());
        const bool wasTopmost =
            (GetWindowLongPtrW(captureHandle, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
        QVERIFY(SetWindowPos(captureHandle, HWND_TOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) != FALSE);
        const auto restoreZOrder = qScopeGuard([&] {
            if (!wasTopmost) {
                SetWindowPos(captureHandle, HWND_NOTOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
        });
        QTest::qWait(100);
        for (const WPARAM active : {WPARAM(FALSE), WPARAM(TRUE)}) {
            MSG message{};
            message.hwnd = reinterpret_cast<HWND>(window.winId());
            message.message = WM_NCACTIVATE;
            message.wParam = active;
            qintptr result = 0;
            QVERIFY(frame->handleNativeEvent(QByteArrayLiteral("windows_generic_MSG"), &message,
                                             &result));
            // Реальные NC-сообщения не должны рисовать поверх Qt классическую полосу Windows.
            QImage screen;
            const auto captureReadySurface = [&] {
                // После пересоздания HWND возможен пустой кадр композиции. Повторяем
                // NC-сообщения при каждом захвате, чтобы ожидание не скрыло лишнюю полосу.
                SendMessageW(message.hwnd, WM_NCACTIVATE, active, 0);
                SendMessageW(message.hwnd, WM_NCPAINT, 1, 0);
                DwmFlush();
                const QPoint origin = window.mapToGlobal(QPoint());
                screen =
                    window.screen()
                        ->grabWindow(0, origin.x(), origin.y(), window.width(), window.height())
                        .toImage();
                if (screen.isNull()) {
                    return false;
                }
                return screen.pixelColor(screen.width() / 2, screen.height() / 2) != Qt::black ||
                       screen.pixelColor(screen.width() / 3, screen.height() / 3) != Qt::black;
            };
            QTRY_VERIFY_WITH_TIMEOUT(captureReadySurface(), 2000);
            QVERIFY(screen.save(folder.filePath(
                QStringLiteral("native-caption-phase-%1-%2.png").arg(phase).arg(active))));
            qInfo() << "Native caption capture" << phase << active << window.geometry()
                    << screen.size() << screen.devicePixelRatio();
            const qreal dpr = screen.devicePixelRatio();
            const int x = qRound(window.width() / 2.0 * dpr);
            for (const int y : {4, 12, 20}) {
                const QColor pixel = screen.pixelColor(x, qRound(y * dpr));
                // Нативный снимок иногда округляет фон 228 до 229. Допуск 2 уровня
                // не пропускает контрастную системную полосу, текст или значки Windows.
                QVERIFY2(qAbs(pixel.red() - 228) <= 2 && qAbs(pixel.green() - 228) <= 2 &&
                             qAbs(pixel.blue() - 228) <= 2,
                         qPrintable(pixel.name()));
            }
        }
    }
#endif
}

void WindowFrameTests::nativeCaptionPaintIsSuppressedDuringStyleChanges() {
#ifndef Q_OS_WIN
    QSKIP("Проверка нативной отрисовки Windows.");
#else
    using namespace notex::ui;
    // Независимые значения сообщений Windows: обычная и тематическая отрисовка рамки.
    constexpr std::array<UINT, 3> captionMessages{WM_NCPAINT, 0x00AE, 0x00AF};
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("Несохранённый текст"));
    window.resize(900, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* frame = window.findChild<WindowFrameController*>();
    auto* full = window.findChild<QAction*>(QStringLiteral("fullScreenAction"));
    auto* top = window.findChild<QAction*>(QStringLiteral("alwaysOnTopAction"));
    QVERIFY(frame && full && top);

    // В обычном режиме Windows должна рисовать рамку; только её заголовок принадлежит Qt.
    QVERIFY(SetWindowPos(reinterpret_cast<HWND>(window.winId()), HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) != FALSE);
    window.activateWindow();
    QTest::qWait(100);
    for (const UINT id : captionMessages) {
        MSG native{};
        native.hwnd = reinterpret_cast<HWND>(window.winId());
        native.message = id;
        native.wParam = id == WM_NCPAINT ? 1 : 0;
        qintptr result = -1;
        const bool handled =
            frame->handleNativeEvent(QByteArrayLiteral("windows_generic_MSG"), &native, &result);
        QCOMPARE(handled, id == 0x00AE);
        if (handled) {
            QCOMPARE(result, 0);
        }
    }

    class StylePaintProbe final : public QAbstractNativeEventFilter {
      public:
        StylePaintProbe(QWidget& window, WindowFrameController& frame)
            : window_(window), frame_(frame) {}
        int styleChanges = 0;
        int paintRequests = 0;
        int systemRenderingChecks = 0;
        int systemRenderingFailures = 0;
        QList<UINT> defaultPaintRequests;

        bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override {
            if (type == QByteArrayLiteral("windows_generic_MSG") && message) {
                const auto* native = static_cast<const MSG*>(message);
                if (native->hwnd != reinterpret_cast<HWND>(window_.internalWinId())) {
                    return false;
                }
                if (!window_.property(kChangingWindowPresentationProperty).toBool()) {
                    return false;
                }
                if (native->message == WM_NCPAINT || native->message == 0x00AE ||
                    native->message == 0x00AF) {
                    ++paintRequests;
                    qintptr result = -1;
                    const bool handled = frame_.handleNativeEvent(type, message, &result);
                    // Даже без места для заголовка Windows может нарисовать цветную рамку.
                    if (!handled) {
                        defaultPaintRequests.append(native->message);
                    }
                } else if (native->message == WM_STYLECHANGED &&
                           static_cast<LONG>(native->wParam) == GWL_STYLE) {
                    ++styleChanges;
                    BOOL rendering = TRUE;
                    ++systemRenderingChecks;
                    if (FAILED(DwmGetWindowAttribute(native->hwnd, DWMWA_NCRENDERING_ENABLED,
                                                     &rendering, sizeof(rendering))) ||
                        rendering != FALSE) {
                        ++systemRenderingFailures;
                    }
                    // Стиль уже сменился, но следующий NCCALCSIZE ещё не исправил рамку.
                    // Заставляем Windows запросить её отрисовку именно в этот момент.
                    SendMessageW(native->hwnd, WM_NCPAINT, 1, 0);
                    SendMessageW(native->hwnd, 0x00AE, 0, 0);
                    SendMessageW(native->hwnd, 0x00AF, 0, 0);
                    DwmFlush();
                    RECT bounds{};
                    if (GetWindowRect(native->hwnd, &bounds)) {
                        const qreal dpr = window_.devicePixelRatioF();
                        window_.screen()
                            ->grabWindow(0, qRound(bounds.left / dpr) - 16,
                                         qRound(bounds.top / dpr) - 16,
                                         qRound((bounds.right - bounds.left) / dpr) + 32,
                                         qRound((bounds.bottom - bounds.top) / dpr) + 32)
                            .save(QDir(notex::test::testArtifactDirectory())
                                      .filePath(QStringLiteral("transition-style-%1.png")
                                                    .arg(styleChanges)));
                    }
                }
            }
            return false;
        }

      private:
        QWidget& window_;
        WindowFrameController& frame_;
    } probe(window, *frame);
    qApp->installNativeEventFilter(&probe);
    const auto removeProbe = qScopeGuard([&] { qApp->removeNativeEventFilter(&probe); });
    for (int cycle = 0; cycle < 3; ++cycle) {
        if (cycle == 1) {
            frame->toggleMaximizedWindow();
            QTRY_VERIFY(window.isMaximized());
        }
        full->trigger();
        QTRY_VERIFY(window.isFullScreen());
        if (cycle == 2) {
            top->trigger();
            QTRY_VERIFY(window.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
        }
        full->trigger();
        QTRY_VERIFY(!window.isFullScreen());
        if (cycle >= 1) {
            QTRY_VERIFY(window.isMaximized());
        }
    }
    QVERIFY(probe.styleChanges >= 6);
    QVERIFY(probe.paintRequests >= 3 * probe.styleChanges);
    QVERIFY(probe.systemRenderingChecks >= 6);
    QCOMPARE(probe.systemRenderingFailures, 0);
    QVERIFY2(probe.defaultPaintRequests.isEmpty(),
             "Системная полоса может отрисоваться во время перехода между режимами");
    QCOMPARE(editor->toPlainText(), QStringLiteral("Несохранённый текст"));
    QVERIFY(window.isDocumentModified());
    qInfo() << "Native style changes" << probe.styleChanges << "caption paint requests"
            << probe.paintRequests << "default painting" << probe.defaultPaintRequests.size()
            << "DWM rendering failures" << probe.systemRenderingFailures;
#endif
}

void WindowFrameTests::fullScreenTransitionDoesNotExposeResizeBorder() {
#ifndef Q_OS_WIN
    QSKIP("Проверка невидимой resize-рамки Windows.");
#else
    QWidget background(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    QPalette palette = background.palette();
    palette.setColor(QPalette::Window, QColor(240, 240, 240));
    background.setPalette(palette);
    background.setAutoFillBackground(true);
    background.setGeometry(250, 80, 1100, 850);
    background.show();
    QVERIFY(QTest::qWaitForWindowExposed(&background));

    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.setWindowFlag(Qt::WindowStaysOnTopHint);
    window.resize(700, 450);
    window.move(400, 220);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateWindow();
    QTest::qWait(100);
    const HWND handle = reinterpret_cast<HWND>(window.winId());
    BOOL rendering = FALSE;
    QVERIFY(SUCCEEDED(
        DwmGetWindowAttribute(handle, DWMWA_NCRENDERING_ENABLED, &rendering, sizeof(rendering))));
    QVERIFY(rendering != FALSE);

    // Яркий тестовый цвет делает даже однопиксельную вспышку контура различимой.
    const COLORREF blue = RGB(0, 120, 215);
    if (FAILED(DwmSetWindowAttribute(handle, DWMWA_BORDER_COLOR, &blue, sizeof(blue)))) {
        QSKIP("Цвет контура не поддерживается этой версией Windows.");
    }
    QImage borderPixels;
    const auto captureBorder = [&](const QString& name) {
        RECT bounds{};
        DwmGetWindowAttribute(handle, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds));
        const POINT edge{bounds.right - 1, (bounds.top + bounds.bottom) / 2};
        const qreal dpr = window.devicePixelRatioF();
        borderPixels =
            window.screen()
                ->grabWindow(0, qRound(edge.x / dpr) - 4, qRound(edge.y / dpr) - 4, 12, 8)
                .toImage();
        borderPixels.save(QDir(notex::test::testArtifactDirectory())
                              .filePath(QStringLiteral("transition-border-%1.png").arg(name)));
        int bluePixels = 0;
        for (int y = 0; y < borderPixels.height(); ++y) {
            for (int x = 0; x < borderPixels.width(); ++x) {
                const QColor color = borderPixels.pixelColor(x, y);
                if (color.blue() > color.red() + 30 && color.blue() > color.green() + 30) {
                    ++bluePixels;
                }
            }
        }
        return bluePixels;
    };
    RedrawWindow(handle, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
    DwmFlush();
    int blueBefore = 0;
    QTRY_VERIFY((blueBefore = captureBorder(QStringLiteral("before"))) > 0);
    window.setProperty(notex::ui::kChangingWindowPresentationProperty, true);
    const auto finishTransition = qScopeGuard(
        [&] { window.setProperty(notex::ui::kChangingWindowPresentationProperty, false); });
    QVERIFY(SUCCEEDED(
        DwmGetWindowAttribute(handle, DWMWA_NCRENDERING_ENABLED, &rendering, sizeof(rendering))));
    const int blueDuring = captureBorder(QStringLiteral("during"));
    QCOMPARE(blueDuring, 0);
    // Поля resize-рамки должны полностью исчезнуть, включая классическую чёрную рамку.
    int framePixels = 0;
    for (int y = 0; y < borderPixels.height(); ++y) {
        for (int x = 0; x < borderPixels.width(); ++x) {
            if (borderPixels.pixelColor(x, y) != QColor(240, 240, 240)) {
                ++framePixels;
            }
        }
    }
    QCOMPARE(framePixels, 0);
    QVERIFY(IsWindowVisible(handle) != FALSE);
    window.setProperty(notex::ui::kChangingWindowPresentationProperty, false);
    QVERIFY(SUCCEEDED(
        DwmGetWindowAttribute(handle, DWMWA_NCRENDERING_ENABLED, &rendering, sizeof(rendering))));
    QVERIFY(rendering != FALSE);
    qInfo() << "Transition border: blue pixels before" << blueBefore << "during" << blueDuring
            << "frame pixels" << framePixels << "DWM restored" << rendering;
#endif
}

void WindowFrameTests::nativeFrameAndShadowRemainVisibleAfterFullScreen() {
#ifndef Q_OS_WIN
    QSKIP("Проверка системной рамки и тени Windows.");
#else
    QWidget background(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    QPalette palette = background.palette();
    palette.setColor(QPalette::Window, QColor(240, 240, 240));
    background.setPalette(palette);
    background.setAutoFillBackground(true);
    background.setGeometry(250, 80, 1100, 850);
    background.show();
    QVERIFY(QTest::qWaitForWindowExposed(&background));

    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.resize(700, 450);
    window.move(background.pos() + QPoint(150, 140));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const HWND handle = reinterpret_cast<HWND>(window.winId());
    QVERIFY(SetWindowPos(handle, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) != FALSE);
    auto* full = window.findChild<QAction*>(QStringLiteral("fullScreenAction"));
    QVERIFY(full);
    for (int phase = 0; phase < 2; ++phase) {
        if (phase == 1) {
            full->trigger();
            QTRY_VERIFY(window.isFullScreen());
            full->trigger();
            QTRY_VERIFY(!window.isFullScreen());
        }
        BOOL nativeRendering = FALSE;
        QVERIFY(SUCCEEDED(DwmGetWindowAttribute(handle, DWMWA_NCRENDERING_ENABLED, &nativeRendering,
                                                sizeof(nativeRendering))));
        QVERIFY(nativeRendering != FALSE);
        QTest::qWait(250);
        DwmFlush();
        RECT bounds{};
        QVERIFY(SUCCEEDED(
            DwmGetWindowAttribute(handle, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds))));
        const qreal dpr = window.devicePixelRatioF();
        const int padding = 24;
        const QImage screen =
            window.screen()
                ->grabWindow(0, qRound(bounds.left / dpr) - padding,
                             qRound(bounds.top / dpr) - padding,
                             qRound((bounds.right - bounds.left) / dpr) + 2 * padding,
                             qRound((bounds.bottom - bounds.top) / dpr) + 2 * padding)
                .toImage();
        QVERIFY(
            screen.save(QDir(notex::test::testArtifactDirectory())
                            .filePath(QStringLiteral("native-frame-shadow-%1.png").arg(phase))));
        const int right =
            qRound((padding + (bounds.right - bounds.left) / dpr) * screen.devicePixelRatio());
        const int y = screen.height() / 2;
        const QColor border = screen.pixelColor(right - 1, y);
        const QColor nearShadow =
            screen.pixelColor(right + qRound(4 * screen.devicePixelRatio()), y);
        const QColor farBackground =
            screen.pixelColor(right + qRound(20 * screen.devicePixelRatio()), y);
        qInfo() << "Native frame/shadow" << phase << nativeRendering << border << nearShadow
                << farBackground;
        QVERIFY(border != QColor(250, 250, 250));
        QVERIFY(nearShadow.lightness() + 2 < farBackground.lightness());
    }
#endif
}

void WindowFrameTests::windowsUsesPerMonitorV2DpiAwareness() {
#ifdef Q_OS_WIN
    notex::ui::MainWindow window;
    const HWND handle = reinterpret_cast<HWND>(window.winId());
    const DPI_AWARENESS_CONTEXT context = GetWindowDpiAwarenessContext(handle);
    QVERIFY(context != nullptr);
    QVERIFY(AreDpiAwarenessContextsEqual(context, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2));
#else
    QSKIP("Per-Monitor V2 относится только к Windows");
#endif
}

void WindowFrameTests::windowControlButtonsUseConsistentRoundedDesign() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.ensurePolished();

    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* minimizeButton = window.findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    auto* maximizeButton = window.findChild<QPushButton*>(QStringLiteral("maximizeButton"));
    auto* closeButton = window.findChild<QPushButton*>(QStringLiteral("closeButton"));
    QVERIFY(titleBar != nullptr);
    QVERIFY(minimizeButton != nullptr);
    QVERIFY(maximizeButton != nullptr);
    QVERIFY(closeButton != nullptr);

    QCOMPARE(minimizeButton->size(), QSize(46, 40));
    QCOMPARE(maximizeButton->size(), minimizeButton->size());
    QCOMPARE(closeButton->size(), minimizeButton->size());
    QVERIFY(minimizeButton->property("notexUsesCustomVectorGlyph").toBool());
    QVERIFY(maximizeButton->property("notexUsesCustomVectorGlyph").toBool());
    QVERIFY(closeButton->property("notexUsesCustomVectorGlyph").toBool());
    QVERIFY(!minimizeButton->property("notexUsesNativeGlyph").isValid());
#ifdef Q_OS_WIN
    QCOMPARE(minimizeButton->property("notexVisualProfile").toString(), QStringLiteral("windows"));
#else
    QCOMPARE(minimizeButton->property("notexVisualProfile").toString(), QStringLiteral("linux-qt"));
#endif
    QCOMPARE(minimizeButton->property("notexGlyphProvider").toString(),
             QStringLiteral("notex-vector-paths"));
    QCOMPARE(minimizeButton->property("notexVectorGlyphSize").toSize(), QSize(12, 12));
    QCOMPARE(maximizeButton->property("notexVisualProfile"),
             minimizeButton->property("notexVisualProfile"));
    QCOMPARE(closeButton->property("notexVisualProfile"),
             minimizeButton->property("notexVisualProfile"));
    QCOMPARE(maximizeButton->property("notexVectorGlyphSize"),
             minimizeButton->property("notexVectorGlyphSize"));
    QCOMPARE(closeButton->property("notexVectorGlyphSize"),
             minimizeButton->property("notexVectorGlyphSize"));
    QCOMPARE(minimizeButton->property("notexHoverInset"),
             maximizeButton->property("notexHoverInset"));
    QCOMPARE(closeButton->property("notexHoverInset"), maximizeButton->property("notexHoverInset"));
    QCOMPARE(minimizeButton->property("notexHoverRadius"),
             maximizeButton->property("notexHoverRadius"));
    QCOMPARE(closeButton->property("notexHoverRadius"),
             maximizeButton->property("notexHoverRadius"));
    QCOMPARE(maximizeButton->property("notexHoverRadius").toReal(), 10.0);
    QCOMPARE(minimizeButton->property("notexGlyphStrokeWidth").toReal(), 1.5);
    QCOMPARE(closeButton->property("notexGlyphStrokeWidth").toReal(), 1.5);
    QCOMPARE(maximizeButton->property("notexGlyphCornerRadius").toReal(), 1.5);
    QCOMPARE(maximizeButton->property("notexRestoreLayerGap").toReal(), 0.75);
    QVERIFY(minimizeButton->property("notexGlyphVerticallyCentered").toBool());
    QVERIFY(maximizeButton->property("notexGlyphVerticallyCentered").toBool());
    QVERIFY(closeButton->property("notexGlyphVerticallyCentered").toBool());
    QVERIFY(!maximizeButton->property("notexRestoreOffset").isValid());
    QCOMPARE(closeButton->property("notexCloseHoverColor").value<QColor>(),
             QColor(QStringLiteral("#e81123")));

#ifdef Q_OS_WIN
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    for (QPushButton* button : {minimizeButton, maximizeButton, closeButton}) {
        const QImage image = button->grab().toImage();
        const QColor background = image.pixelColor(0, 0);
        const QRect glyphBounds = contrastingPixelBounds(image, background);
        QVERIFY(glyphBounds.isValid());
        const qreal scale = image.devicePixelRatio();
        QVERIFY(glyphBounds.width() <= qCeil(18.0 * scale));
        QVERIFY(glyphBounds.height() <= qCeil(18.0 * scale));
        const QPointF glyphCenter((glyphBounds.left() + glyphBounds.right()) / 2.0,
                                  (glyphBounds.top() + glyphBounds.bottom()) / 2.0);
        const QPointF buttonCenter((image.width() - 1) / 2.0, (image.height() - 1) / 2.0);
        QVERIFY(qAbs(glyphCenter.x() - buttonCenter.x()) <= scale / 2.0);
        QVERIFY(qAbs(glyphCenter.y() - buttonCenter.y()) <= scale / 2.0);
    }

    maximizeButton->setProperty("maximizedGlyph", true);
    maximizeButton->update();
    QCoreApplication::processEvents();
    const QImage restoreImage = maximizeButton->grab().toImage();
    const QRect restoreBounds = contrastingPixelBounds(restoreImage, restoreImage.pixelColor(0, 0));
    QVERIFY(restoreBounds.isValid());
    const qreal restoreScale = restoreImage.devicePixelRatio();
    const QPointF restoreCenter((restoreBounds.left() + restoreBounds.right()) / 2.0,
                                (restoreBounds.top() + restoreBounds.bottom()) / 2.0);
    const QPointF restoreButtonCenter((restoreImage.width() - 1) / 2.0,
                                      (restoreImage.height() - 1) / 2.0);
    QVERIFY(qAbs(restoreCenter.y() - restoreButtonCenter.y()) <= restoreScale / 2.0);
    maximizeButton->setProperty("maximizedGlyph", false);
#endif

    const auto pixelColorAt = [](QPushButton* button, const QPointF& point) {
        const QPixmap image = button->grab();
        const qreal scale = image.devicePixelRatio();
        return image.toImage().pixelColor(qRound(point.x() * scale), qRound(point.y() * scale));
    };
    const QPointF hoverSamplePoint(minimizeButton->width() / 2.0, 7.0);
#ifdef Q_OS_WIN
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    const QPoint oldCursor = QCursor::pos();
    const auto restoreCursor = qScopeGuard([oldCursor] { QCursor::setPos(oldCursor); });
    QCursor::setPos(window.mapToGlobal(window.rect().center()));
    QTest::mouseMove(window.windowHandle(), window.rect().center());
    QCoreApplication::processEvents();
#endif
    // Системная сверка указателя не должна отменять искусственно заданное наведение.
    const auto hoverButton = [&](QPushButton* button, notex::ui::WindowFrameArea area) {
#ifdef Q_OS_WIN
        QCursor::setPos(button->mapToGlobal(button->rect().center()));
        QTest::mouseMove(window.windowHandle(), button->mapTo(&window, button->rect().center()));
#else
        Q_UNUSED(button)
#endif
        titleBar->setNativeHoveredArea(area);
    };
    const QColor idleColor = pixelColorAt(minimizeButton, hoverSamplePoint);
    QCOMPARE(idleColor, QColor(QStringLiteral("#e4e4e4")));
    hoverButton(minimizeButton, notex::ui::WindowFrameArea::MinimizeButton);
    QTRY_VERIFY(minimizeButton->property("notexDelayedHover").toBool());
    QTRY_COMPARE(pixelColorAt(minimizeButton, hoverSamplePoint), QColor(212, 212, 212));
    const QColor minimizeHoverColor = pixelColorAt(minimizeButton, hoverSamplePoint);
    hoverButton(maximizeButton, notex::ui::WindowFrameArea::MaximizeButton);
    QTRY_VERIFY(maximizeButton->property("notexDelayedHover").toBool());
    QTRY_COMPARE(pixelColorAt(maximizeButton, hoverSamplePoint), QColor(212, 212, 212));
    const QColor maximizeHoverColor = pixelColorAt(maximizeButton, hoverSamplePoint);
    hoverButton(closeButton, notex::ui::WindowFrameArea::CloseButton);
    QTRY_VERIFY(closeButton->property("notexDelayedHover").toBool());
    QTRY_COMPARE(pixelColorAt(closeButton, hoverSamplePoint), QColor(QStringLiteral("#e81123")));
    const QColor closeHoverColor = pixelColorAt(closeButton, hoverSamplePoint);
    titleBar->setNativeHoveredArea(notex::ui::WindowFrameArea::Client);
    titleBar->setNativePressedArea(notex::ui::WindowFrameArea::MinimizeButton);
    QTRY_COMPARE(pixelColorAt(minimizeButton, hoverSamplePoint), idleColor);
    titleBar->setNativePressedArea(notex::ui::WindowFrameArea::Client);

    QVERIFY(minimizeHoverColor != idleColor);
    QCOMPARE(maximizeHoverColor, minimizeHoverColor);
    QCOMPARE(minimizeHoverColor, QColor(212, 212, 212));
    QVERIFY(minimizeHoverColor != QColor(Qt::black));
    QVERIFY(qAbs(minimizeHoverColor.red() - minimizeHoverColor.green()) <= 2);
    QVERIFY(qAbs(minimizeHoverColor.green() - minimizeHoverColor.blue()) <= 2);
    QCOMPARE(closeHoverColor, QColor(QStringLiteral("#e81123")));
}

void WindowFrameTests::titleBarDoubleClickTogglesMaximized() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* dragArea = window.findChild<QWidget*>(QStringLiteral("titleDragArea"));
    QVERIFY(titleBar != nullptr);
    QVERIFY(dragArea != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

#ifdef Q_OS_WIN
    const HWND handle = reinterpret_cast<HWND>(window.winId());
    QPoint screenPoint = dragArea->mapToGlobal(dragArea->rect().center());
    SendMessageW(handle, WM_NCLBUTTONDBLCLK, HTCAPTION, screenPointParameter(screenPoint));
#else
    QTest::mouseDClick(dragArea, Qt::LeftButton, Qt::NoModifier, dragArea->rect().center());
#endif
    QTRY_VERIFY(window.isMaximized());
    auto* maximizeButton = window.findChild<QPushButton*>(QStringLiteral("maximizeButton"));
    QVERIFY(maximizeButton != nullptr);
    QTRY_COMPARE(maximizeButton->toolTip(), QString::fromUtf8("Восстановить"));
#ifdef Q_OS_WIN
    screenPoint = dragArea->mapToGlobal(dragArea->rect().center());
    SendMessageW(handle, WM_NCLBUTTONDBLCLK, HTCAPTION, screenPointParameter(screenPoint));
#else
    QTest::mouseDClick(dragArea, Qt::LeftButton, Qt::NoModifier, dragArea->rect().center());
#endif
    QTRY_VERIFY(!window.isMaximized());
    QTRY_COMPARE(maximizeButton->toolTip(), QString::fromUtf8("Развернуть"));
}

void WindowFrameTests::titleBarSingleClickDoesNotToggleMaximized() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* dragArea = window.findChild<QWidget*>(QStringLiteral("titleDragArea"));
    QVERIFY(dragArea != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QTest::mouseClick(dragArea, Qt::LeftButton, Qt::NoModifier, dragArea->rect().center());
    QTest::qWait(QApplication::doubleClickInterval() + 50);

    QVERIFY(!window.isMaximized());
}

void WindowFrameTests::maximizedTitleBarReachesTopEdge() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    auto* minimizeButton = window.findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    QVERIFY(titleBar != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(newTabButton != nullptr);
    QVERIFY(minimizeButton != nullptr);
    window.showMaximized();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QTRY_COMPARE(titleBar->mapTo(&window, QPoint()).y(), 0);
    QCOMPARE(tabBar->geometry().top(), 0);
    QCOMPARE(tabBar->height(), titleBar->height());
    QCOMPARE(tabBar->tabRect(0).top(), 0);
    QCOMPARE(tabBar->tabRect(0).bottom(), tabBar->height() - 1);
    QCOMPARE(newTabButton->geometry().top(), 0);
    QCOMPARE(minimizeButton->geometry().top(), 0);
    QCOMPARE(tabBar->tabAt(QPoint(tabBar->width() / 2, 0)), 0);
}

void WindowFrameTests::nativeResizeUpdatesBackingStoreImmediately() {
#ifndef Q_OS_WIN
    QSKIP("Проверка относится к Windows.");
#else
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.resize(800, 450);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const HWND handle = reinterpret_cast<HWND>(window.winId());
    RECT bounds{};
    QVERIFY(GetWindowRect(handle, &bounds));
    const QSize initial = window.size();
    // Windows может прислать размер и вне пары WM_ENTERSIZEMOVE / WM_EXITSIZEMOVE.
    QVERIFY(SetWindowPos(handle, nullptr, 0, 0, bounds.right - bounds.left + 20,
                         bounds.bottom - bounds.top + 8,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
    QVERIFY(window.windowHandle()->height() > initial.height());
    QCOMPARE(window.size(), window.windowHandle()->size());
    QCOMPARE(window.backingStore()->size(), window.size());
#endif
}

void WindowFrameTests::windowsHybridFrameUsesNativeHitTesting() {
#ifndef Q_OS_WIN
    QSKIP("Проверка относится к Windows.");
#else
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const HWND handle = reinterpret_cast<HWND>(window.winId());
    // WindowFromPoint проверяет реальный рабочий стол: другое окно не должно
    // перекрывать исследуемую невидимую рамку во время этой проверки.
    const HWND foregroundBefore = GetForegroundWindow();
    const auto activateNativeWindow = [](const HWND target) {
        const DWORD currentThread = GetCurrentThreadId();
        const DWORD foregroundThread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
        const bool attached = foregroundThread != 0 && foregroundThread != currentThread &&
                              AttachThreadInput(currentThread, foregroundThread, TRUE) != FALSE;
        const auto detach = qScopeGuard([&] {
            if (attached) {
                AttachThreadInput(currentThread, foregroundThread, FALSE);
            }
        });
        return SetForegroundWindow(target) != FALSE;
    };
    const bool wasTopmost = (GetWindowLongPtrW(handle, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    QVERIFY(SetWindowPos(handle, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) != FALSE);
    const auto restoreZOrder = qScopeGuard([&] {
        if (!wasTopmost) {
            SetWindowPos(handle, HWND_NOTOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        if (foregroundBefore && foregroundBefore != handle && IsWindow(foregroundBefore) &&
            GetForegroundWindow() == handle) {
            activateNativeWindow(foregroundBefore);
        }
    });
    window.activateWindow();
    QVERIFY(activateNativeWindow(handle));
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTRY_COMPARE(GetForegroundWindow(), handle);
    DwmFlush();
    const LONG_PTR style = GetWindowLongPtrW(handle, GWL_STYLE);
    const UINT dpi = GetDpiForWindow(handle);
    const int horizontalBorder = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) +
                                 GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
    const int verticalBorder = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) +
                               GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
    const int horizontalInset = horizontalBorder;
    const int verticalInset = verticalBorder;
    QVERIFY((style & WS_CAPTION) == WS_CAPTION);
    QVERIFY((style & WS_THICKFRAME) == WS_THICKFRAME);
    QVERIFY((style & WS_SYSMENU) == WS_SYSMENU);
    QVERIFY((style & WS_MINIMIZEBOX) == WS_MINIMIZEBOX);
    QVERIFY((style & WS_MAXIMIZEBOX) == WS_MAXIMIZEBOX);

    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QVERIFY(titleBar != nullptr);
    MINMAXINFO nativeLimits{};
    SendMessageW(handle, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&nativeLimits));
    QSize layoutMinimum = window.minimumSize().expandedTo(window.minimumSizeHint());
    layoutMinimum.setWidth(std::max(layoutMinimum.width(), titleBar->minimumSizeHint().width()));
    const qreal scale = window.devicePixelRatioF();
    const int expectedMinimumWidth = qCeil(static_cast<qreal>(layoutMinimum.width()) * scale);
    const int expectedMinimumHeight = qCeil(static_cast<qreal>(layoutMinimum.height()) * scale);
    QVERIFY(titleBar->minimumSizeHint().width() >= 491);
    QCOMPARE(static_cast<int>(nativeLimits.ptMinTrackSize.x),
             expectedMinimumWidth + 2 * horizontalInset);
    QCOMPARE(static_cast<int>(nativeLimits.ptMinTrackSize.y),
             expectedMinimumHeight + verticalInset);

    QStatusBar* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    QVERIFY(statusBar != nullptr);
    statusBar->hide();
    QCoreApplication::processEvents();
    MINMAXINFO hiddenStatusLimits{};
    SendMessageW(handle, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&hiddenStatusLimits));
    QSize hiddenStatusMinimum = window.minimumSize().expandedTo(window.minimumSizeHint());
    hiddenStatusMinimum.setWidth(
        std::max(hiddenStatusMinimum.width(), titleBar->minimumSizeHint().width()));
    const int expectedHiddenStatusWidth =
        qCeil(static_cast<qreal>(hiddenStatusMinimum.width()) * scale);
    const int expectedHiddenStatusHeight =
        qCeil(static_cast<qreal>(hiddenStatusMinimum.height()) * scale);
    QCOMPARE(static_cast<int>(hiddenStatusLimits.ptMinTrackSize.x),
             expectedHiddenStatusWidth + 2 * horizontalInset);
    QCOMPARE(static_cast<int>(hiddenStatusLimits.ptMinTrackSize.y),
             expectedHiddenStatusHeight + verticalInset);
    QVERIFY(hiddenStatusLimits.ptMinTrackSize.y <= nativeLimits.ptMinTrackSize.y);
    statusBar->show();
    QCoreApplication::processEvents();

    RECT nativeWindowRect{};
    RECT nativeClientRect{};
    QVERIFY(GetWindowRect(handle, &nativeWindowRect) != FALSE);
    QVERIFY(GetClientRect(handle, &nativeClientRect) != FALSE);
    RECT visibleBounds{};
    QVERIFY(SUCCEEDED(DwmGetWindowAttribute(handle, DWMWA_EXTENDED_FRAME_BOUNDS, &visibleBounds,
                                            sizeof(visibleBounds))));
    QCOMPARE(nativeClientRect.right - nativeClientRect.left,
             nativeWindowRect.right - nativeWindowRect.left - 2 * horizontalInset);
    QCOMPARE(nativeClientRect.bottom - nativeClientRect.top,
             nativeWindowRect.bottom - nativeWindowRect.top - verticalInset);
    QCOMPARE(nativeClientRect.right - nativeClientRect.left,
             qRound(static_cast<qreal>(window.width()) * scale));
    QCOMPARE(nativeClientRect.bottom - nativeClientRect.top,
             qRound(static_cast<qreal>(window.height()) * scale));
    QVERIFY(visibleBounds.left > nativeWindowRect.left);
    QVERIFY(visibleBounds.right < nativeWindowRect.right);
    QVERIFY(visibleBounds.bottom < nativeWindowRect.bottom);
    POINT clientOrigin{0, 0};
    QVERIFY(ClientToScreen(handle, &clientOrigin) != FALSE);
    QVERIFY(clientOrigin.x >= visibleBounds.left && clientOrigin.x <= visibleBounds.left + 1);
    QCOMPARE(clientOrigin.y, visibleBounds.top);
    QVERIFY(clientOrigin.x + nativeClientRect.right <= visibleBounds.right &&
            clientOrigin.x + nativeClientRect.right >= visibleBounds.right - 1);
    QVERIFY(clientOrigin.y + nativeClientRect.bottom <= visibleBounds.bottom &&
            clientOrigin.y + nativeClientRect.bottom >= visibleBounds.bottom - 1);
    COLORREF borderColor = DWMWA_COLOR_DEFAULT;
    if (SUCCEEDED(
            DwmGetWindowAttribute(handle, DWMWA_BORDER_COLOR, &borderColor, sizeof(borderColor)))) {
        QVERIFY(borderColor != static_cast<COLORREF>(DWMWA_COLOR_NONE));
    }

    const int contentRight = clientOrigin.x + nativeClientRect.right;
    const int contentBottom = clientOrigin.y + nativeClientRect.bottom;
    const int middleX = (clientOrigin.x + contentRight) / 2;
    const int middleY = (clientOrigin.y + contentBottom) / 2;
    QCOMPARE(WindowFromPoint(POINT{clientOrigin.x - 1, middleY}), handle);
    QCOMPARE(WindowFromPoint(POINT{contentRight, middleY}), handle);
    QCOMPARE(WindowFromPoint(POINT{middleX, contentBottom}), handle);
    QCOMPARE(nativeHitTest(window, QPoint(clientOrigin.x - 1, middleY)),
             static_cast<LRESULT>(HTLEFT));
    QVERIFY(!isResizeHit(nativeHitTest(window, QPoint(clientOrigin.x, middleY))));
    QCOMPARE(nativeHitTest(window, QPoint(contentRight, middleY)), static_cast<LRESULT>(HTRIGHT));
    QVERIFY(!isResizeHit(nativeHitTest(window, QPoint(contentRight - 1, middleY))));
    QCOMPARE(nativeHitTest(window, QPoint(middleX, contentBottom)), static_cast<LRESULT>(HTBOTTOM));
    QVERIFY(!isResizeHit(nativeHitTest(window, QPoint(middleX, contentBottom - 1))));
    QCOMPARE(nativeHitTest(window, QPoint(middleX, clientOrigin.y)), static_cast<LRESULT>(HTTOP));
    QCOMPARE(nativeHitTest(window, QPoint(middleX, clientOrigin.y + verticalBorder - 1)),
             static_cast<LRESULT>(HTTOP));
    QVERIFY(!isResizeHit(nativeHitTest(window, QPoint(middleX, clientOrigin.y + verticalBorder))));

    auto* dragArea = window.findChild<QWidget*>(QStringLiteral("titleDragArea"));
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* tabMenuButton = window.findChild<QToolButton*>(QStringLiteral("tabMenuButton"));
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    auto* minimizeButton = window.findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    auto* maximizeButton = window.findChild<QPushButton*>(QStringLiteral("maximizeButton"));
    auto* closeButton = window.findChild<QPushButton*>(QStringLiteral("closeButton"));
    QVERIFY(dragArea != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(tabMenuButton != nullptr);
    QVERIFY(newTabButton != nullptr);
    QVERIFY(minimizeButton != nullptr);
    QVERIFY(maximizeButton != nullptr);
    QVERIFY(closeButton != nullptr);
    QCOMPARE(closeButton->mapTo(&window, QPoint()).y(), 0);
    QCOMPARE(closeButton->mapTo(&window, QPoint(closeButton->width(), 0)).x(), window.width());

    QCOMPARE(nativeHitTest(window, dragArea->mapToGlobal(dragArea->rect().center())),
             static_cast<LRESULT>(HTCAPTION));
    QCOMPARE(nativeHitTest(window, tabBar->mapToGlobal(pointInsideTab(tabBar, 0))),
             static_cast<LRESULT>(HTCLIENT));
    QCOMPARE(nativeHitTest(window, tabMenuButton->mapToGlobal(tabMenuButton->rect().center())),
             static_cast<LRESULT>(HTCLIENT));
    QCOMPARE(nativeHitTest(window, newTabButton->mapToGlobal(newTabButton->rect().center())),
             static_cast<LRESULT>(HTCLIENT));
    QCOMPARE(nativeHitTest(window, minimizeButton->mapToGlobal(minimizeButton->rect().center())),
             static_cast<LRESULT>(HTCLIENT));
    QCOMPARE(nativeHitTest(window, maximizeButton->mapToGlobal(maximizeButton->rect().center())),
             static_cast<LRESULT>(HTMAXBUTTON));
    QCOMPARE(nativeHitTest(window, closeButton->mapToGlobal(closeButton->rect().center())),
             static_cast<LRESULT>(HTCLIENT));

    const QPoint maximizeScreenPoint = maximizeButton->mapToGlobal(maximizeButton->rect().center());
    SendMessageW(handle, WM_NCMOUSEMOVE, HTMAXBUTTON, screenPointParameter(maximizeScreenPoint));
    QTRY_VERIFY(maximizeButton->property("nativeHover").toBool());
    SendMessageW(handle, WM_NCMOUSELEAVE, 0, 0);
    QTRY_VERIFY(!maximizeButton->property("nativeHover").toBool());

    QVERIFY(GetWindowRect(handle, &nativeWindowRect) != FALSE);
    QCOMPARE(nativeHitTest(window, QPoint(nativeWindowRect.left + 1, nativeWindowRect.top + 1)),
             static_cast<LRESULT>(HTTOPLEFT));
    QCOMPARE(nativeHitTest(window, QPoint(nativeWindowRect.right - 2, nativeWindowRect.top + 1)),
             static_cast<LRESULT>(HTTOPRIGHT));
    QCOMPARE(nativeHitTest(window, QPoint(nativeWindowRect.left + 1, nativeWindowRect.bottom - 2)),
             static_cast<LRESULT>(HTBOTTOMLEFT));
    QCOMPARE(nativeHitTest(window, QPoint(nativeWindowRect.right - 2, nativeWindowRect.bottom - 2)),
             static_cast<LRESULT>(HTBOTTOMRIGHT));

    const QPoint beforeMaximizePoint = maximizeButton->mapToGlobal(maximizeButton->rect().center());
    SendMessageW(handle, WM_NCMOUSEMOVE, HTMAXBUTTON, screenPointParameter(beforeMaximizePoint));
    QTRY_VERIFY(maximizeButton->property("nativeHover").toBool());
    clickNativeSystemButton(window, maximizeButton);
    QTRY_VERIFY(window.isMaximized());
    QTRY_VERIFY(!maximizeButton->property("nativeHover").toBool());
    QTRY_VERIFY(!maximizeButton->property("notexDelayedHover").toBool());
    const LRESULT maximizedTopHit =
        nativeHitTest(window, dragArea->mapToGlobal(QPoint(dragArea->width() / 2, 0)));
    QCOMPARE(maximizedTopHit, static_cast<LRESULT>(HTCAPTION));
    QVERIFY(GetWindowRect(handle, &nativeWindowRect) != FALSE);
    QVERIFY(!isResizeHit(
        nativeHitTest(window, QPoint(nativeWindowRect.left + 1, nativeWindowRect.top + 1))));

    clickNativeSystemButton(window, maximizeButton);
    QTRY_VERIFY(!window.isMaximized());
#endif
}

void WindowFrameTests::nativeMouseLeaveClearsWindowHover() {
#ifndef Q_OS_WIN
    QSKIP("Windows native mouse tracking test");
#else
    notex::ui::MainWindow window;
    window.resize(800, 500);
    window.move(QCursor::pos() + QPoint(1000, 1000));
    window.addUntitledDocument();
    QVERIFY(!window.rect().contains(window.mapFromGlobal(QCursor::pos())));

    QWidget* statusControl = window.findChild<QWidget*>(QStringLiteral("zoomLabel"));
    QWidget* titleControl = window.findChild<QWidget*>(QStringLiteral("tabMenuButton"));
    auto* frame = window.findChild<notex::ui::WindowFrameController*>();
    QVERIFY(statusControl);
    QVERIFY(titleControl);
    QVERIFY(frame);
    const auto findDelay = [](QWidget* control) -> notex::ui::HoverDelay* {
        for (QObject* child : control->children()) {
            if (auto* delay = dynamic_cast<notex::ui::HoverDelay*>(child)) {
                return delay;
            }
        }
        return nullptr;
    };
    auto* statusDelay = findDelay(statusControl);
    auto* titleDelay = findDelay(titleControl);
    QVERIFY(statusDelay);
    QVERIFY(titleDelay);

    const auto sendNativeLeave = [&](const UINT nativeEvent) {
        MSG message{};
        message.hwnd = reinterpret_cast<HWND>(window.winId());
        message.message = nativeEvent;
        qintptr result = 0;
        frame->handleNativeEvent(QByteArrayLiteral("windows_generic_MSG"), &message, &result);
    };

    // Windows может сообщить о выходе из клиентской или нативной части без Qt Leave детям.
    statusDelay->setHovered(true);
    titleDelay->setHovered(true);
    QTRY_VERIFY(statusControl->property("notexHighlighted").toBool());
    QTRY_VERIFY(titleControl->property("notexDelayedHover").toBool());
    sendNativeLeave(WM_MOUSELEAVE);
    QVERIFY(!statusControl->property("notexHighlighted").toBool());
    QVERIFY(!titleControl->property("notexDelayedHover").toBool());

    statusDelay->setHovered(true);
    titleDelay->setHovered(true);
    QTRY_VERIFY(statusControl->property("notexHighlighted").toBool());
    QTRY_VERIFY(titleControl->property("notexDelayedHover").toBool());
    sendNativeLeave(WM_NCMOUSELEAVE);
    QVERIFY(!statusControl->property("notexHighlighted").toBool());
    QVERIFY(!titleControl->property("notexDelayedHover").toBool());
#endif
}

QTEST_MAIN(WindowFrameTests)

#include "window_frame_tests.moc"
