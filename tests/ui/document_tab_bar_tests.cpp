#include "support/settings_test_support.h"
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

// Проверяет вкладки, их геометрию, прокрутку, наведение и анимации.
class DocumentTabBarTests final : public QObject {
    Q_OBJECT

  public:
    static void initMain() { notex::ui::configureApplicationTextRasterization(); }

  private slots:
    void initTestCase();
    void tabContextMenuUsesApplicationStyleAndCommands_data();
    void tabContextMenuUsesApplicationStyleAndCommands();
    void tabContextMenuClosesOnlySavedFiles();
    void tabContextMenuTextMatchesFilePathStyle_data();
    void tabContextMenuTextMatchesFilePathStyle();
    void tabFontsCanBeSelectedIndependentlyWithoutChangingGeometry();
    void pinnedDocumentsStayOnTheLeft();
    void pinnedTabsUseCenteredIconAndTopVisualLayer();
    void pinnedTabsStayVisibleWhenMainListScrolls();
    void pinnedTabsDragSmoothlyAndKeepNormalCloseButtons();
    void titleBarContainsTabsAndSystemButtons();
    void titleBarNavigationControlsShareDesign();
    void tabLabelsAreVerticallyCentered();
    void tabLabelsUseFixedLeftInset();
    void inactiveTabsUseMenuStyleSeparators();
    void overflowingTabsLeaveDraggableSpace();
    void scrollButtonsAnimateTabMovement();
    void holdingScrollButtonRepeatsSmoothly();
    void draggingOverflowingTabsAutoScrollsAtEdges();
    void scrolledTabBarUsesEdgeFades();
    void hoveringScrollButtonDoesNotHoverTab();
    void draggedTabElementsMoveTogether();
    void fastTabDraggingKeepsSingleVisualLayer();
    void dragWithoutReorderKeepsSeparatorsFixed();
    void separatorMovesSmoothlyWhenTabIsDraggedLeft();
    void separatorMovesSmoothlyWhenTabIsDraggedRight();
    void selectingHoveredTabClearsHoverColor();
    void hoveringCloseButtonHighlightsItsArea();
    void tabsAnimateCreationAndClosing();
    void tabSeparatorsFollowAnimatedTabs();
    void manyTabsKeepAnimationWorkBounded();
    void resizingWindowCancelsTabTransition();
    void firstOverflowingInsertionKeepsControlsStable();
    void insertionUsesGentlePhaseBoundaries_data();
    void insertionUsesGentlePhaseBoundaries();
    void rapidInsertionContinuesVisiblePositions();
    void userTabCreationHasMinimumInterval();
    void overflowingCreationWaitsForAnimation();
    void tabTransitionCoversLivePainting();
    void insertionPreservesRightNeighbor_data();
    void insertionPreservesRightNeighbor();
    void insertionFinishesWithMatchingPixels_data();
    void insertionFinishesWithMatchingPixels();
    void overflowingInsertionKeepsNewTabVisible();
    void overflowingRemovalKeepsAnimationContinuous();
    void rightEdgeClosingSelectsReplacementAndAnimates();
    void closingTabsSynchronizeSeparators_data();
    void closingTabsSynchronizeSeparators();
    void closingTabsClearStationaryHover_data();
    void closingTabsClearStationaryHover();
    void closingManyTabsRestoresCloseButtons();
    void draggingCancelsRunningTabAnimation();
    void tabShortcutsSelectAndRequestDocuments();
    void middleClickRequestsTabClose();
    void draggingRespectsPinnedBoundary();
};

void DocumentTabBarTests::initTestCase() {
    QVERIFY(notex::test::verifyExpectedDevicePixelRatio());
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    notex::ui::registerApplicationFonts();
    notex::ui::applyLogicalPixelApplicationFont(*qApp);
    notex::ui::applyApplicationPalette(*qApp);
}

void DocumentTabBarTests::tabContextMenuUsesApplicationStyleAndCommands_data() {
    QTest::addColumn<bool>("customAppearance");
    QTest::newRow("default") << false;
    QTest::newRow("custom") << true;
}

void DocumentTabBarTests::tabContextMenuUsesApplicationStyleAndCommands() {
    QFETCH(bool, customAppearance);
    using namespace notex::ui;
    const auto role = CornerRadiusRole::TabContextMenu;
    const auto original = contextMenuAppearance(*qApp, role);
    const auto restore = qScopeGuard([&] {
        setContextMenuColor(*qApp, role, ContextMenuColorPart::Background, original.background);
    });
    if (customAppearance) {
        setContextMenuColor(*qApp, role, ContextMenuColorPart::Background, QColor("#e0f0ff"));
    }
    MainWindow window;
    notex::application::ApplicationController controller(window);
    window.addUntitledDocument();
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* tabs = window.findChild<DocumentTabBar*>();
    QVERIFY(tabs);
    QSignalSpy pinned(tabs, &DocumentTabBar::togglePinRequested);
    bool inspected = false;
    QTimer::singleShot(0, &window, [&] {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        const auto close = qScopeGuard([&] {
            if (menu) {
                menu->close();
            }
        });
        QVERIFY(menu);
        QVERIFY(QTest::qWaitForWindowExposed(menu));
        QCOMPARE(menu->objectName(), QStringLiteral("tabContextMenu"));
        QCOMPARE(menu->style(), QApplication::style());
        QVERIFY(menu->property("notexContextMenuStyled").toBool());
        QVERIFY(menu->windowFlags().testFlag(Qt::FramelessWindowHint));
        QVERIFY(menu->windowFlags().testFlag(Qt::NoDropShadowWindowHint));
        QCOMPARE(menu->property("notexMenuCornerRadius").toDouble(), cornerRadius(*qApp, role));
        QCOMPARE(menu->actions().size(), 6);
        QVERIFY(menu->actions().at(3)->isEnabled());
        QVERIFY(menu->actions().at(4)->isEnabled());
        QVERIFY(!menu->actions().at(5)->isEnabled());
        menu->setActiveAction(menu->actions().front());
        const auto image = menu->grab().toImage();
        const int extent = menu->property("notexMenuShadowExtent").toInt();
        const qreal dpr = image.devicePixelRatio();
        QVERIFY(image.pixelColor(0, 0).alpha() < 32);
        QCOMPARE(image.pixelColor(image.width() / 2, qRound((extent + 3) * dpr)),
                 contextMenuAppearance(*qApp, role).background);
        if (!customAppearance) {
            QVERIFY(image.save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("tab-context-menu.png"))));
        }
        inspected = true;
        QTest::keyClick(menu, Qt::Key_Return);
    });
    const QPoint position = tabs->tabRect(0).center();
    QContextMenuEvent event(QContextMenuEvent::Mouse, position, tabs->mapToGlobal(position));
    QApplication::sendEvent(tabs, &event);
    QVERIFY(inspected);
    QCOMPARE(pinned.count(), 1);
    QCOMPARE(pinned.at(0).at(0).toInt(), 0);
    QVERIFY(tabs->isTabPinned(0));
}

void DocumentTabBarTests::tabContextMenuClosesOnlySavedFiles() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    MainWindow window;
    notex::application::ApplicationController controller(window);
    for (const auto& name : {"saved.txt", "modified.txt", "missing.txt", "other.txt"}) {
        QFile file(directory.filePath(QString::fromLatin1(name)));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        window.fileDropped(file.fileName());
    }
    auto* modified = window.documentAt(1);
    modified->editor()->insertPlainText(QStringLiteral("правка"));
    auto* missing = window.documentAt(2);
    QVERIFY(QFile::remove(missing->state().filePath()));
    auto* empty = window.addUntitledDocument();
    auto* draft = window.addUntitledDocument();
    draft->editor()->insertPlainText(QStringLiteral("черновик"));
    window.activateDocument(modified);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* tabs = window.findChild<DocumentTabBar*>();
    QVERIFY(tabs);
    QTimer::singleShot(0, &window, [&] {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        QVERIFY(menu);
        const auto close = qScopeGuard([&] { menu->close(); });
        auto* action = menu->actions().last();
        QCOMPARE(action->text(), QStringLiteral("Закрыть сохранённые файлы"));
        QVERIFY(action->isEnabled());
        menu->setActiveAction(action);
        QTest::keyClick(menu, Qt::Key_Return);
    });
    const QPoint position = tabs->tabRect(0).center();
    QContextMenuEvent event(QContextMenuEvent::Mouse, position, tabs->mapToGlobal(position));
    QApplication::sendEvent(tabs, &event);
    QCOMPARE(window.documentCount(), 4);
    QCOMPARE(window.activeDocument(), modified);
    QCOMPARE(window.documentAt(0), modified);
    QCOMPARE(window.documentAt(1), missing);
    QCOMPARE(window.documentAt(2), empty);
    QCOMPARE(window.documentAt(3), draft);
    QVERIFY(modified->isModified());
    QVERIFY(draft->isModified());
}

void DocumentTabBarTests::tabContextMenuTextMatchesFilePathStyle_data() {
    QTest::addColumn<int>("pixelSize");
    QTest::addColumn<bool>("multipleTabs");
    QTest::addColumn<bool>("pinned");
    QTest::addColumn<QString>("caption");
    QTest::newRow("default-enabled") << 14 << true << false << QString();
    QTest::newRow("default-disabled") << 14 << false << false << QString();
    QTest::newRow("default-pinned") << 14 << true << true << QString();
    QTest::newRow("small-enabled") << 12 << true << false << QString();
    QTest::newRow("medium-enabled") << 18 << true << false << QString();
    QTest::newRow("large-enabled") << 22 << true << false << QString();
    QTest::newRow("large-disabled") << 22 << false << false << QString();
    QTest::newRow("without-descenders") << 14 << true << false << QStringLiteral("ЗАКРЫТЬ");
    QTest::newRow("with-descenders") << 14 << true << false << QStringLiteral("Зруфу");
}

void DocumentTabBarTests::tabContextMenuTextMatchesFilePathStyle() {
    QFETCH(int, pixelSize);
    QFETCH(bool, multipleTabs);
    QFETCH(bool, pinned);
    QFETCH(QString, caption);
    using namespace notex::ui;
    const QFont original = contextMenuFont(*qApp);
    const auto restore = qScopeGuard([&] { setContextMenuFont(*qApp, original); });
    const QFont font = defaultSegoeFont(pixelSize);
    setContextMenuFont(*qApp, font);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("пример.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    MainWindow window;
    window.addDocument({}, QStringLiteral("пример.txt"), path, notex::core::TextEncoding::Utf8,
                       notex::core::LineEnding::Crlf);
    if (multipleTabs) {
        window.addUntitledDocument();
        window.activateDocument(window.documentAt(0));
    }
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* reference = window.findChild<QMenu*>(QStringLiteral("statusFilePathMenu"));
    auto* anchor = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    auto* tabs = window.findChild<DocumentTabBar*>();
    QVERIFY(reference && anchor && tabs);
    tabs->setTabPinned(0, pinned);
    QTest::mouseClick(anchor, Qt::LeftButton, Qt::NoModifier, QPoint(20, anchor->height() / 2));
    QTRY_VERIFY(reference->isVisible());
    reference->setActiveAction(reference->actions().front());
    const auto output =
        QDir(QDir(notex::test::testArtifactDirectory()).filePath(QStringLiteral("text-geometry")));
    QVERIFY(output.mkpath(QStringLiteral(".")));
    const QString suffix = QStringLiteral("%1-dpr%2")
                               .arg(QString::fromLatin1(QTest::currentDataTag()))
                               .arg(window.devicePixelRatioF(), 0, 'f', 2);
    QVERIFY(reference->grab().save(
        output.filePath(QStringLiteral("file-path-menu-reference-%1.png").arg(suffix))));
    reference->hide();
    bool inspected = false;
    QTimer::singleShot(0, &window, [&] {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        const auto close = qScopeGuard([&] {
            if (menu) {
                menu->close();
            }
        });
        QVERIFY(menu);
        QVERIFY(QTest::qWaitForWindowExposed(menu));
        QCOMPARE(menu->actions().front()->text(), pinned ? QStringLiteral("Открепить вкладку")
                                                         : QStringLiteral("Закрепить вкладку"));
        for (const char* property :
             {"notexSymmetricTextMargins", "notexMenuGeometryLockedToLayoutFont",
              "notexMenuVisualFont", "notexMenuCornerRadius", "notexMenuItemCornerRadius",
              "notexMenuShadowExtent", "notexMenuBackgroundColor", "notexMenuSelectionColor",
              "notexMenuItemHorizontalInset", "notexMenuItemVerticalInset",
              "notexMenuSeparatorHorizontalInset", "notexMenuVerticalMargin"}) {
            QCOMPARE(menu->property(property), reference->property(property));
        }
        QAction* closeAction = menu->actions().at(1);
        if (!caption.isEmpty()) {
            closeAction->setText(caption);
            menu->adjustSize();
        }
        menu->setActiveAction(closeAction);
        const QImage image = menu->grab().toImage();
        QVERIFY(
            image.save(output.filePath(QStringLiteral("tab-menu-alignment-%1.png").arg(suffix))));
        // Сравниваем готовый снимок с тем же меню без текста, включая светлое сглаживание.
        const QPalette originalPalette = menu->palette();
        QPalette blankPalette = originalPalette;
        blankPalette.setColor(QPalette::ButtonText, Qt::transparent);
        menu->setPalette(blankPalette);
        const QImage blankImage = menu->grab().toImage();
        menu->setPalette(originalPalette);
        const qreal dpr = image.devicePixelRatio();
        const auto centeredMargins = [](const int top, const int bottom) {
            // Положение не участвует в ожидании: сумма свободных пикселей задаёт чётность.
            return top >= 0 && bottom >= 0 && qAbs(top - bottom) == (top + bottom) % 2;
        };
        int longestWidth = 0;
        QAction* longest = nullptr;
        for (QAction* action : menu->actions()) {
            if (action->isSeparator()) {
                continue;
            }
            const QRect row = menu->actionGeometry(action);
            QCOMPARE(row.height(),
                     reference->actionGeometry(reference->actions().front()).height());
            QRect ink;
            QRect capitalInk;
            const int firstLetterEnd = qRound(
                (row.left() + 15 + QFontMetricsF(font).horizontalAdvance(action->text().left(1))) *
                dpr);
            for (int y = qRound(row.top() * dpr); y < qRound((row.bottom() + 1) * dpr); ++y) {
                for (int x = qRound((row.left() + 15) * dpr); x < qRound((row.right() - 14) * dpr);
                     ++x) {
                    if (image.pixel(x, y) != blankImage.pixel(x, y)) {
                        ink |= QRect(x, y, 1, 1);
                        if (x < firstLetterEnd) {
                            capitalInk |= QRect(x, y, 1, 1);
                        }
                    }
                }
            }
            QVERIFY(!ink.isEmpty());
            QVERIFY(!capitalInk.isEmpty());
            const int top = capitalInk.top() - qCeil((row.top() + 2) * dpr);
            const int bottom = qFloor((row.bottom() - 1) * dpr) - capitalInk.bottom() - 1;
            if (action == menu->activeAction()) {
                const QColor selection = menu->property("notexMenuSelectionColor").value<QColor>();
                int selectionTop = -1;
                int selectionBottom = -1;
                const int x = qRound(row.center().x() * dpr);
                for (int y = qRound(row.top() * dpr); y < qRound((row.bottom() + 1) * dpr); ++y) {
                    if (blankImage.pixelColor(x, y) == selection) {
                        if (selectionTop < 0) {
                            selectionTop = y;
                        }
                        selectionBottom = y;
                    }
                }
                QVERIFY(selectionTop >= 0);
                const int selectedTop = capitalInk.top() - selectionTop;
                const int selectedBottom = selectionBottom - capitalInk.bottom();
                qInfo().noquote() << QStringLiteral(
                                         "%1, шрифт %2 px, DPR %3: сверху %4 px, снизу %5 px")
                                         .arg(action->text())
                                         .arg(pixelSize)
                                         .arg(dpr)
                                         .arg(selectedTop)
                                         .arg(selectedBottom);
                QVERIFY2(centeredMargins(selectedTop, selectedBottom),
                         qPrintable(QStringLiteral("%1: сверху %2 px, снизу %3 px")
                                        .arg(action->text())
                                        .arg(selectedTop)
                                        .arg(selectedBottom)));
#ifdef Q_OS_WIN
                if (pixelSize == 14 && qFuzzyCompare(dpr, 1.0)) {
                    // Числа закреплены по принятому образцу, без расчёта из метрик шрифта.
                    QCOMPARE(selectedTop, 11);
                    QCOMPARE(selectedBottom, 11);
                }
#endif
            }
            QVERIFY2(centeredMargins(top, bottom),
                     qPrintable(QStringLiteral("%1: сверху %2 px, снизу %3 px")
                                    .arg(action->text())
                                    .arg(top)
                                    .arg(bottom)));
            const int width = qCeil(QFontMetricsF(font).horizontalAdvance(action->text()));
            if (width > longestWidth) {
                longestWidth = width;
                longest = action;
            }
        }
        QVERIFY(longest);
        const int right = menu->actionGeometry(longest).width() - 15 - longestWidth;
        QVERIFY(qAbs(right - 15) <= 1);
        inspected = true;
    });
    const QPoint position = tabs->tabRect(0).center();
    QContextMenuEvent event(QContextMenuEvent::Mouse, position, tabs->mapToGlobal(position));
    QApplication::sendEvent(tabs, &event);
    QVERIFY(inspected);
}

void DocumentTabBarTests::tabFontsCanBeSelectedIndependentlyWithoutChangingGeometry() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    window.setDisplayName(QString::fromUtf8("Короткая вкладка"));
    window.addUntitledDocument();
    window.setDisplayName(QString::fromUtf8("Длинное название второй вкладки"));

    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* activeTabFontAction = window.findChild<QAction*>(QStringLiteral("activeTabFontAction"));
    auto* inactiveTabFontAction =
        window.findChild<QAction*>(QStringLiteral("inactiveTabFontAction"));
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    QVERIFY(editor != nullptr);
    QVERIFY(titleBar != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(activeTabFontAction != nullptr);
    QVERIFY(inactiveTabFontAction != nullptr);
    QVERIFY(newTabButton != nullptr);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QCoreApplication::processEvents();

    const QFont windowFont = window.font();
    const QFont editorFont = editor->font();
    const QFont layoutFont = tabBar->font();
    const QSize titleBarSize = titleBar->size();
    const QSize tabBarSize = tabBar->size();
    const QRect firstTabGeometry = tabBar->tabRect(0);
    const QRect secondTabGeometry = tabBar->tabRect(1);
    QWidget* firstCloseButton = tabBar->tabButton(0, QTabBar::RightSide);
    QWidget* secondCloseButton = tabBar->tabButton(1, QTabBar::RightSide);
    QVERIFY(firstCloseButton != nullptr);
    QVERIFY(secondCloseButton != nullptr);
    const QRect firstCloseGeometry = firstCloseButton->geometry();
    const QRect secondCloseGeometry = secondCloseButton->geometry();
    const QRect newTabGeometry = newTabButton->geometry();
    const QImage beforeFontChange = tabBar->grab().toImage();
    const QFont initialInactiveFont = tabBar->inactiveTabLabelFont();

    QFont selectedActiveFont(QStringLiteral("Consolas"));
    selectedActiveFont.setStyleName(QStringLiteral("Regular"));
    selectedActiveFont.setPixelSize(20);
    selectedActiveFont.setHintingPreference(QFont::PreferFullHinting);
    selectedActiveFont.setStretch(QFont::Expanded);
    selectedActiveFont.setLetterSpacing(QFont::PercentageSpacing, 125.0);

    QFont acceptedActiveFont;
    bool activeDialogAccepted = false;
    QTimer::singleShot(0, &window, [&] {
        for (QWidget* widget : QApplication::allWidgets()) {
            auto* dialog = qobject_cast<notex::ui::LogicalPixelFontEditor*>(widget);
            if (!dialog || !dialog->isVisibleTo(dialog->window())) {
                continue;
            }
            QCOMPARE(dialog->windowTitle(), QString::fromUtf8("Шрифт активной вкладки"));
            dialog->setCurrentFont(selectedActiveFont);
            acceptedActiveFont = dialog->currentFont();
            activeDialogAccepted = true;
            notex::test::applySettingsEditor(dialog);
            return;
        }
    });
    activeTabFontAction->trigger();
    QCoreApplication::processEvents();

    QVERIFY(activeDialogAccepted);
    const QFont activeVisualFont = tabBar->activeTabLabelFont();
    QCOMPARE(activeVisualFont.family(), acceptedActiveFont.family());
    QCOMPARE(activeVisualFont.styleName(), acceptedActiveFont.styleName());
    QCOMPARE(activeVisualFont.pixelSize(), acceptedActiveFont.pixelSize());
    QCOMPARE(activeVisualFont.pointSizeF(), -1.0);
    QCOMPARE(activeVisualFont.hintingPreference(), QFont::PreferFullHinting);
    QVERIFY(usesGrayscaleTextAntialiasing(activeVisualFont));
    QCOMPARE(activeVisualFont.stretch(), static_cast<int>(QFont::Unstretched));
    QCOMPARE(activeVisualFont.letterSpacing(), 100.0);
    QCOMPARE(tabBar->inactiveTabLabelFont(), initialInactiveFont);
    QVERIFY(tabBar->property("notexTabFontKeepsGeometry").toBool());
    QCOMPARE(tabBar->property("notexTabLabelVisualFont").value<QFont>(), activeVisualFont);
    QCOMPARE(tabBar->property("notexActiveTabLabelVisualFont").value<QFont>(), activeVisualFont);
    QCOMPARE(tabBar->property("notexInactiveTabLabelVisualFont").value<QFont>(),
             initialInactiveFont);
    QCOMPARE(tabBar->font(), layoutFont);
    QCOMPARE(window.font(), windowFont);
    QCOMPARE(editor->font(), editorFont);

    QCOMPARE(titleBar->size(), titleBarSize);
    QCOMPARE(tabBar->size(), tabBarSize);
    QCOMPARE(tabBar->height(), 40);
    QCOMPARE(tabBar->tabRect(0), firstTabGeometry);
    QCOMPARE(tabBar->tabRect(1), secondTabGeometry);
    QCOMPARE(firstCloseButton->geometry(), firstCloseGeometry);
    QCOMPARE(secondCloseButton->geometry(), secondCloseGeometry);
    QCOMPARE(newTabButton->geometry(), newTabGeometry);
    const QImage afterActiveFontChange = tabBar->grab().toImage();
    QVERIFY(afterActiveFontChange != beforeFontChange);

    QFont selectedInactiveFont(QStringLiteral("Consolas"));
    selectedInactiveFont.setStyleName(QStringLiteral("Regular"));
    selectedInactiveFont.setPixelSize(18);
    selectedInactiveFont.setHintingPreference(QFont::PreferNoHinting);
    QFont acceptedInactiveFont;
    bool inactiveDialogAccepted = false;
    QTimer::singleShot(0, &window, [&] {
        for (QWidget* widget : QApplication::allWidgets()) {
            auto* dialog = qobject_cast<notex::ui::LogicalPixelFontEditor*>(widget);
            if (!dialog || !dialog->isVisibleTo(dialog->window())) {
                continue;
            }
            QCOMPARE(dialog->windowTitle(), QString::fromUtf8("Шрифт неактивных вкладок"));
            dialog->setCurrentFont(selectedInactiveFont);
            acceptedInactiveFont = dialog->currentFont();
            inactiveDialogAccepted = true;
            notex::test::applySettingsEditor(dialog);
            return;
        }
    });
    inactiveTabFontAction->trigger();
    QCoreApplication::processEvents();

    QVERIFY(inactiveDialogAccepted);
    const QFont inactiveVisualFont = tabBar->inactiveTabLabelFont();
    QCOMPARE(inactiveVisualFont.family(), acceptedInactiveFont.family());
    QCOMPARE(inactiveVisualFont.styleName(), acceptedInactiveFont.styleName());
    QCOMPARE(inactiveVisualFont.pixelSize(), acceptedInactiveFont.pixelSize());
    QCOMPARE(inactiveVisualFont.pointSizeF(), -1.0);
    QCOMPARE(inactiveVisualFont.hintingPreference(), QFont::PreferNoHinting);
    QVERIFY(usesGrayscaleTextAntialiasing(inactiveVisualFont));
    QCOMPARE(tabBar->activeTabLabelFont(), activeVisualFont);
    QCOMPARE(tabBar->property("notexActiveTabLabelVisualFont").value<QFont>(), activeVisualFont);
    QCOMPARE(tabBar->property("notexInactiveTabLabelVisualFont").value<QFont>(),
             inactiveVisualFont);
    QCOMPARE(titleBar->size(), titleBarSize);
    QCOMPARE(tabBar->size(), tabBarSize);
    QCOMPARE(tabBar->tabRect(0), firstTabGeometry);
    QCOMPARE(tabBar->tabRect(1), secondTabGeometry);
    QCOMPARE(firstCloseButton->geometry(), firstCloseGeometry);
    QCOMPARE(secondCloseButton->geometry(), secondCloseGeometry);
    QCOMPARE(newTabButton->geometry(), newTabGeometry);
    QVERIFY(tabBar->grab().toImage() != afterActiveFontChange);
}

void DocumentTabBarTests::pinnedDocumentsStayOnTheLeft() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* first = window.addUntitledDocument();
    notex::ui::DocumentView* second = window.addUntitledDocument();
    notex::ui::DocumentView* third = window.addUntitledDocument();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);

    window.setDocumentPinned(third, true);
    QCOMPARE(window.documentAt(0), third);
    QVERIFY(QFile::exists(QStringLiteral(":/icons/light/pinned-document.svg")));
    QVERIFY(QFile::exists(QStringLiteral(":/icons/dark/pinned-document.svg")));
    const QIcon pinnedIcon = tabBar->tabIcon(0);
    QVERIFY(!pinnedIcon.isNull());
    QVERIFY(!pinnedIcon.pixmap(QSize(16, 16)).isNull());
    window.setDocumentPinned(second, true);
    QCOMPARE(window.documentAt(0), third);
    QCOMPARE(window.documentAt(1), second);
    QCOMPARE(window.documentAt(2), first);

    window.setDocumentPinned(third, false);
    QCOMPARE(window.documentAt(0), second);
    QCOMPARE(window.documentAt(1), third);
    QCOMPARE(window.documentAt(2), first);
}

void DocumentTabBarTests::pinnedTabsUseCenteredIconAndTopVisualLayer() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* pinned = window.addUntitledDocument();
    notex::ui::DocumentView* normal = window.addUntitledDocument();
    window.setDocumentPinned(pinned, true);
    window.activateDocument(normal);
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    QCOMPARE(tabBar->property("notexPinnedTabLabelVerticalOffset").toInt(), 0);
    QVERIFY(tabBar->property("notexPinnedTabsPaintedAboveUnpinned").toBool());

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QCoreApplication::processEvents();

    QWidget* pinnedOverlay = window.findChild<QWidget*>(QStringLiteral("fixedPinnedTabOverlay"));
    QVERIFY(pinnedOverlay != nullptr);
    QVERIFY(pinnedOverlay->isVisible());
    QVERIFY(pinnedOverlay->property("notexSeparatePinnedList").toBool());
    QCOMPARE(pinnedOverlay->property("notexPinnedTabCount").toInt(), 1);
    QCOMPARE(pinnedOverlay->size(), tabBar->fixedPinnedTabsArea().size());

    const QImage pinnedImage = pinnedOverlay->grab().toImage();
    const qreal scale = pinnedImage.devicePixelRatio();
    const QIcon icon = tabBar->tabIcon(0);
    tabBar->setTabIcon(0, {});
    const QImage background = pinnedOverlay->grab().toImage();
    tabBar->setTabIcon(0, icon);
    QCOMPARE(pinnedImage.size(), background.size());
    QRect iconBounds;
    for (int y = 0; y < pinnedImage.height(); ++y) {
        for (int x = 0; x < pinnedImage.width(); ++x) {
            if (pinnedImage.pixel(x, y) != background.pixel(x, y)) {
                iconBounds |= QRect(x, y, 1, 1);
            }
        }
    }
    const QDir output(notex::test::testArtifactDirectory());
    QVERIFY(pinnedImage.save(output.filePath(QStringLiteral("pinned-document-icon.png"))));
    qInfo() << "Pinned icon, DPR" << scale << "bounds" << iconBounds << "in" << pinnedImage.size();
    QVERIFY(iconBounds.isValid());
    const qreal iconCenterY = (iconBounds.top() + iconBounds.bottom()) / 2.0;
    const qreal panelCenterY = (pinnedImage.height() - 1) / 2.0;
    QVERIFY2(
        qAbs(iconCenterY - panelCenterY) <= qCeil(scale),
        qPrintable(
            QStringLiteral("Центр значка %1, центр панели %2").arg(iconCenterY).arg(panelCenterY)));

    window.addUntitledDocument();
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) != nullptr);
    QVERIFY(pinnedOverlay->isVisible());
}

void DocumentTabBarTests::pinnedTabsStayVisibleWhenMainListScrolls() {
    notex::ui::MainWindow window;
    window.resize(730, 700);
    window.addUntitledDocument();
    window.addUntitledDocument();
    notex::ui::DocumentView* pinned = window.addUntitledDocument();
    window.addUntitledDocument();
    notex::ui::DocumentView* secondPinned = window.addUntitledDocument();
    window.addUntitledDocument();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QWidget* pinnedOverlay = window.findChild<QWidget*>(QStringLiteral("fixedPinnedTabOverlay"));
    QVERIFY(tabBar != nullptr);
    QVERIFY(titleBar != nullptr);
    QVERIFY(pinnedOverlay != nullptr);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateDocument(window.documentCount() - 1);
    window.setDocumentPinned(pinned, true);
    window.setDocumentPinned(secondPinned, true);
    QCoreApplication::processEvents();

    QVERIFY(tabBar->navigationArea().isValid());
    QVERIFY(tabBar->tabRect(0).right() < 0);
    QCOMPARE(tabBar->tabDisplayRect(0).left(), 0);
    QCOMPARE(pinnedOverlay->size(), tabBar->fixedPinnedTabsArea().size());
    QVERIFY(pinnedOverlay->isVisible());

    const auto blueIconIsVisible = [](const QImage& image) {
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor color = image.pixelColor(x, y);
                if (color.alpha() >= 64 && color.blue() - color.red() >= 20) {
                    return true;
                }
            }
        }
        return false;
    };
    QVERIFY(blueIconIsVisible(pinnedOverlay->grab().toImage()));

    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, tabBar->tabDisplayRect(0).center());
    QCOMPARE(window.activeDocument(), pinned);

    window.activateDocument(window.documentCount() - 1);
    QCoreApplication::processEvents();
    const QImage expectedPinnedLayer = pinnedOverlay->grab().toImage();
    const QRect pinnedInTitleBar(pinnedOverlay->mapTo(titleBar, QPoint()), pinnedOverlay->size());
    const QImage titleBarImage = titleBar->grab().toImage();
    const qreal titleBarScale = titleBarImage.devicePixelRatio();
    const QRect pinnedPixelRect(qRound(pinnedInTitleBar.left() * titleBarScale),
                                qRound(pinnedInTitleBar.top() * titleBarScale),
                                qRound(pinnedInTitleBar.width() * titleBarScale),
                                qRound(pinnedInTitleBar.height() * titleBarScale));
    const QImage composedPinnedLayer = titleBarImage.copy(pinnedPixelRect);
    QCOMPARE(composedPinnedLayer, expectedPinnedLayer);
    const QPoint firstPinnedCenter = tabBar->tabDisplayRect(0).center();
    const QPoint secondPinnedCenter = tabBar->tabDisplayRect(1).center();
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, firstPinnedCenter);
    QTest::mouseMove(tabBar, secondPinnedCenter, 50);
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, secondPinnedCenter);
    QCOMPARE(window.documentAt(0), secondPinned);
    QCOMPARE(window.documentAt(1), pinned);

    window.activateDocument(window.documentCount() - 1);
    window.addUntitledDocument();
    QWidget* transition = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(transition != nullptr);
    QVERIFY(blueIconIsVisible(titleBar->grab(pinnedInTitleBar).toImage()));

    const QRect fixedCloseRect = tabBar->property("notexFirstFixedPinnedCloseRect").toRect();
    QVERIFY(fixedCloseRect.isValid());
    QSignalSpy closeRequested(tabBar, &QTabBar::tabCloseRequested);
    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, fixedCloseRect.center());
    QCOMPARE(closeRequested.count(), 1);
    QCOMPARE(closeRequested.constFirst().constFirst().toInt(), 0);
}

void DocumentTabBarTests::pinnedTabsDragSmoothlyAndKeepNormalCloseButtons() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    notex::ui::DocumentView* firstPinned = window.addUntitledDocument();
    notex::ui::DocumentView* secondPinned = window.addUntitledDocument();
    notex::ui::DocumentView* thirdPinned = window.addUntitledDocument();
    window.addUntitledDocument();
    window.addUntitledDocument();
    window.setDocumentPinned(firstPinned, true);
    window.setDocumentPinned(secondPinned, true);
    window.setDocumentPinned(thirdPinned, true);
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    notex::ui::TitleBarColorScheme testColors = tabBar->titleBarColorScheme();
    testColors.inactiveTabCloseGlyph = QColor(255, 0, 255);
    tabBar->setTitleBarColorScheme(testColors);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QCoreApplication::processEvents();

    const auto closeButtonHasInk = [](QWidget* button) {
        const QImage image = button->grab().toImage();
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (image.pixelColor(x, y).alpha() > 0) {
                    return true;
                }
            }
        }
        return false;
    };
    const auto verifyNormalCloseButtons = [tabBar, &closeButtonHasInk](const int excludedIndex) {
        for (int index = tabBar->pinnedTabCount(); index < tabBar->count(); ++index) {
            if (index == excludedIndex) {
                continue;
            }
            QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
            if (!closeButton || !closeButton->property("notexVisualSuppressed").toBool() ||
                closeButtonHasInk(closeButton)) {
                return false;
            }

            const QRect buttonRect(closeButton->mapTo(tabBar, QPoint()), closeButton->size());
            const QImage tabLayer = tabBar->grab(buttonRect).toImage();
            int glyphPixels = 0;
            const QRect glyphArea =
                tabLayer.rect().adjusted(tabLayer.width() / 2 - 5, tabLayer.height() / 2 - 5,
                                         -(tabLayer.width() / 2 - 5), -(tabLayer.height() / 2 - 5));
            for (int y = glyphArea.top(); y <= glyphArea.bottom(); ++y) {
                for (int x = glyphArea.left(); x <= glyphArea.right(); ++x) {
                    glyphPixels += tabLayer.pixelColor(x, y).lightness() < 160 ? 1 : 0;
                }
            }
            if (glyphPixels < 4) {
                return false;
            }
        }
        return true;
    };

    const QPoint pinnedStart = tabBar->tabDisplayRect(0).center();
    const QPoint pinnedTarget =
        tabBar->tabDisplayRect(1).center() + QPoint(tabBar->tabDisplayRect(1).width() / 4, 0);
    QSignalSpy pinnedMoved(tabBar, &QTabBar::tabMoved);
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, pinnedStart);
    QTest::mouseMove(tabBar, pinnedStart + QPoint(QApplication::startDragDistance() + 1, 0), 20);
    QTest::mouseMove(tabBar, pinnedTarget, 20);
    QCoreApplication::processEvents();

    QVERIFY(tabBar->property("notexTabDragActive").toBool());
    QVERIFY(!pinnedMoved.isEmpty());
    QCOMPARE(window.documentAt(0), secondPinned);
    QCOMPARE(window.documentAt(1), firstPinned);
    QVERIFY(tabBar->tabVisualOffset(0) > 0);
    QVERIFY(tabBar->tabVisualOffset(1) != 0);
    QVERIFY(tabBar->property("notexUnifiedTabReorderAnimationActive").toBool());
    const int reorderDuration = tabBar->property("notexTabReorderAnimationDuration").toInt();
    QCOMPARE(reorderDuration, 250);
    QVERIFY(tabBar->property("notexPinnedTabReorderPixelsPerMillisecond").toReal() <
            tabBar->property("notexTabReorderPixelsPerMillisecond").toReal());
    QVERIFY(verifyNormalCloseButtons(-1));

    const QRect inactiveCloseRect = tabBar->property("notexFirstFixedPinnedCloseRect").toRect();
    QRect activeHighlightRect = tabBar->tabDisplayRect(tabBar->currentIndex());
    activeHighlightRect.translate(tabBar->tabVisualOffset(tabBar->currentIndex()), 0);
    const int horizontalHighlightInset =
        tabBar->property("notexTabHighlightHorizontalInset").toInt();
    const int verticalHighlightInset = tabBar->property("notexTabHighlightVerticalInset").toInt();
    activeHighlightRect.adjust(horizontalHighlightInset, verticalHighlightInset,
                               -horizontalHighlightInset, -verticalHighlightInset);
    const QRect coveredCloseArea = inactiveCloseRect.intersected(activeHighlightRect);
    QVERIFY(coveredCloseArea.contains(inactiveCloseRect.center()));
    QWidget* pinnedOverlay = window.findChild<QWidget*>(QStringLiteral("fixedPinnedTabOverlay"));
    QVERIFY(pinnedOverlay != nullptr);
    const QImage pinnedDragFrame = pinnedOverlay->grab().toImage();
    const qreal scale = pinnedDragFrame.devicePixelRatio();
    const QRect coveredClosePixels(
        qRound(coveredCloseArea.left() * scale), qRound(coveredCloseArea.top() * scale),
        qRound(coveredCloseArea.width() * scale), qRound(coveredCloseArea.height() * scale));
    int uncoveredInactiveClosePixels = 0;
    for (int y = coveredClosePixels.top(); y <= coveredClosePixels.bottom(); ++y) {
        for (int x = coveredClosePixels.left(); x <= coveredClosePixels.right(); ++x) {
            const QColor color = pinnedDragFrame.pixelColor(x, y);
            uncoveredInactiveClosePixels +=
                color.red() > 200 && color.blue() > 200 && color.green() < 80 ? 1 : 0;
        }
    }
    QCOMPARE(uncoveredInactiveClosePixels, 0);

    const int initialNeighbourOffset = qAbs(tabBar->tabVisualOffset(0));
    QTest::qWait(reorderDuration / 2);
    const int intermediateNeighbourOffset = qAbs(tabBar->tabVisualOffset(0));
    QVERIFY(intermediateNeighbourOffset > 0);
    QVERIFY(intermediateNeighbourOffset < initialNeighbourOffset);

    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, pinnedTarget);
    QTRY_VERIFY_WITH_TIMEOUT(!tabBar->property("notexCloseButtonVisualsSuppressed").toBool(), 500);

    const int normalIndex = tabBar->pinnedTabCount();
    const QPoint normalStart = pointInsideTab(tabBar, normalIndex);
    QVERIFY(!normalStart.isNull());
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, normalStart);
    QTest::mouseMove(tabBar, normalStart + QPoint(QApplication::startDragDistance() + 24, 0), 20);
    QCoreApplication::processEvents();

    QVERIFY(tabBar->property("notexTabDragActive").toBool());
    QVERIFY(verifyNormalCloseButtons(tabBar->currentIndex()));
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier,
                        normalStart + QPoint(QApplication::startDragDistance() + 24, 0));
}

void DocumentTabBarTests::titleBarContainsTabsAndSystemButtons() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

#ifdef Q_OS_WIN
    QVERIFY(!window.windowFlags().testFlag(Qt::FramelessWindowHint));
    QVERIFY(window.findChild<QObject*>(QStringLiteral("windowsWindowFrameController")) != nullptr);
    QVERIFY(window.property("notexSystemShadowEnabled").toBool());
#else
    QVERIFY(window.windowFlags().testFlag(Qt::FramelessWindowHint));
    QVERIFY(window.findChild<QObject*>(QStringLiteral("qtWindowFrameController")) != nullptr);
#endif
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QVERIFY(titleBar != nullptr);
    auto* commandBar = window.findChild<notex::ui::CommandBar*>();
    QVERIFY(commandBar != nullptr);
    QVERIFY(!titleBar->property("notexBottomCornerRadius").isValid());
    QVERIFY(!commandBar->property("notexTopShadowHeight").isValid());
    QVERIFY(!titleBar->tabBar()->property("notexActiveTabTopRadius").isValid());
    QVERIFY(!titleBar->tabBar()->property("notexActiveTabShadowColor").isValid());
    QCOMPARE(titleBar->tabBar()->property("notexTabHorizontalTrim").toInt(), 3);
    QCOMPARE(titleBar->tabBar()->property("notexTabHighlightHorizontalInset").toInt(), 3);
    QCOMPARE(titleBar->tabBar()->property("notexTabHighlightVerticalInset").toInt(), 5);
    QCOMPARE(titleBar->tabBar()->property("notexTabHighlightRadius").toReal(), 12.0);
    QCOMPARE(commandBar->property("notexTopCornerRadius").toInt(), 7);
    QWidget* chrome = window.findChild<QWidget*>(QStringLiteral("windowChrome"));
    QVERIFY(chrome != nullptr);
    QWidget* commandBarShadow = chrome->findChild<QWidget*>(QStringLiteral("commandBarTopShadow"),
                                                            Qt::FindDirectChildrenOnly);
    QVERIFY(commandBarShadow == nullptr);
    const QImage titleBarImage = titleBar->grab().toImage();
    const QColor titleBarCenterColor =
        titleBarImage.pixelColor(titleBarImage.width() / 2, titleBarImage.height() / 2);
    const QColor bottomCenterColor =
        titleBarImage.pixelColor(titleBarImage.width() / 2, titleBarImage.height() - 1);
    QCOMPARE(titleBarImage.pixelColor(0, titleBarImage.height() - 1), titleBarCenterColor);
    QCOMPARE(titleBarImage.pixelColor(titleBarImage.width() - 1, titleBarImage.height() - 1),
             titleBarCenterColor);
    QCOMPARE(titleBarImage.pixelColor(commandBar->property("notexTopCornerRadius").toInt() - 1,
                                      titleBarImage.height() - 1),
             titleBarCenterColor);
    QCOMPARE(bottomCenterColor, titleBarCenterColor);
    const QImage commandBarImage = commandBar->grab().toImage();
    const QColor commandTopCenterColor = commandBarImage.pixelColor(commandBarImage.width() / 2, 0);
    const QImage chromeImage = chrome->grab().toImage();
    const qreal chromePixelRatio = chromeImage.devicePixelRatio();
    const QColor composedCommandColor = chromeImage.pixelColor(
        qRound((commandBar->x() + commandBar->width() / 2.0) * chromePixelRatio),
        qRound(commandBar->y() * chromePixelRatio));
    QCOMPARE(composedCommandColor, commandTopCenterColor);
    const QColor commandCornerColor = commandBarImage.pixelColor(0, 0);
    QVERIFY(commandCornerColor != commandTopCenterColor);
    QVERIFY(commandBarImage.pixelColor(commandBarImage.width() - 1, 0) != commandTopCenterColor);
    const QPoint leftCornerShadowPoint(1, 2);
    const QPoint rightCornerShadowPoint(commandBarImage.width() - 1 - leftCornerShadowPoint.x(),
                                        leftCornerShadowPoint.y());
    const QColor leftCornerShadowColor = commandBarImage.pixelColor(leftCornerShadowPoint);
    const QColor rightCornerShadowColor = commandBarImage.pixelColor(rightCornerShadowPoint);
    QCOMPARE(leftCornerShadowColor.alpha(), rightCornerShadowColor.alpha());
    QVERIFY(qAbs(leftCornerShadowColor.lightness() - rightCornerShadowColor.lightness()) <= 1);
    QVERIFY(leftCornerShadowColor.lightness() < commandTopCenterColor.lightness());
    QVERIFY(commandTopCenterColor.lightness() - leftCornerShadowColor.lightness() >= 11);
    QVERIFY(window.findChild<notex::ui::DocumentTabBar*>() != nullptr);
    QVERIFY(window.findChild<QPushButton*>(QStringLiteral("minimizeButton")) != nullptr);
    QVERIFY(window.findChild<QPushButton*>(QStringLiteral("maximizeButton")) != nullptr);
    QVERIFY(window.findChild<QPushButton*>(QStringLiteral("closeButton")) != nullptr);
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    QVERIFY(newTabButton != nullptr);
    auto* tabMenuButton = window.findChild<QToolButton*>(QStringLiteral("tabMenuButton"));
    auto* tabMenuSeparator = window.findChild<QWidget*>(QStringLiteral("tabMenuSeparator"));
    auto* leftTabEdgeFade = window.findChild<QWidget*>(QStringLiteral("leftTabEdgeFade"));
    auto* rightTabEdgeFade = window.findChild<QWidget*>(QStringLiteral("rightTabEdgeFade"));
    auto* tabMenu = window.findChild<QMenu*>(QStringLiteral("titleCommandMenu"));
    QVERIFY(tabMenuButton != nullptr);
    QVERIFY(tabMenuSeparator == nullptr);
    QVERIFY(leftTabEdgeFade != nullptr);
    QVERIFY(rightTabEdgeFade != nullptr);
    QVERIFY(tabMenu != nullptr);
    QCOMPARE(tabMenuButton->toolTip(), QString::fromUtf8("Меню команд"));
    QCOMPARE(tabMenuButton->geometry().left(), 0);
    QCOMPARE(tabMenuButton->geometry().right() + 1, titleBar->tabBar()->geometry().left());
    QCOMPARE(tabMenuButton->geometry().top(), 0);
    QCOMPARE(tabMenuButton->size(), QSize(35, 40));
    QCOMPARE(tabMenuButton->property("notexHoverInset").toReal(), 6.0);
    QCOMPARE(tabMenuButton->property("notexHighlightExtent").toInt(), 28);
    QCOMPARE(tabMenuButton->property("notexHighlightTopMargin").toInt(), 6);
    QCOMPARE(tabMenuButton->property("notexHoverRadius").toReal(), 10.0);
    QCOMPARE(tabMenuButton->property("notexGlyphStrokeWidth").toReal(), 1.4);
    QCOMPARE(tabMenuButton->property("arrowGlyphWidth").toInt(), 8);
    QCOMPARE(tabMenuButton->property("arrowGlyphHeight").toInt(), 4);
    QVERIFY(tabMenuButton->property("notexChevronArrow").toBool());
    QCOMPARE(tabMenuButton->property("notexHoverColor").value<QColor>(), QColor(210, 210, 210));
    QCOMPARE(tabMenuButton->property("notexGlyphColor").value<QColor>(), QColor(30, 30, 30));
    QVERIFY(!tabMenuButton->property("notexGeometricallyCenteredGlyph").toBool());
    QCOMPARE(tabMenuButton->property("notexVisualCenterX").toReal(), 20.0);
    QCOMPARE(tabMenuButton->focusPolicy(), Qt::TabFocus);
    QCOMPARE(static_cast<qreal>(tabMenuButton->geometry().left()) +
                 static_cast<qreal>(tabMenuButton->width()) / 2.0,
             static_cast<qreal>(titleBar->tabBar()->geometry().left()) / 2.0);
    QCOMPARE(static_cast<qreal>(tabMenuButton->geometry().top()) +
                 static_cast<qreal>(tabMenuButton->height()) / 2.0,
             static_cast<qreal>(titleBar->height()) / 2.0);
    QCOMPARE(leftTabEdgeFade->width(), 7);
    QCOMPARE(rightTabEdgeFade->width(), 7);
    QCOMPARE(leftTabEdgeFade->property("notexFadeWidth").toInt(), 2);
    QCOMPARE(rightTabEdgeFade->property("notexFadeWidth").toInt(), 2);
    QCOMPARE(titleBar->tabBar()->property("notexTabEdgeFadeInset").toInt(), 5);
    QCOMPARE(titleBar->tabBar()->property("notexTabEdgeFadeNeighborGap").toInt(), 1);
    QCOMPARE(titleBar->tabBar()->property("notexTabEdgeContentShift").toInt(), 2);
    QCOMPARE(titleBar->tabBar()->property("notexTabEdgeContentGuard").toInt(), 1);
    const QRect leftFadeGeometry(leftTabEdgeFade->mapTo(titleBar, QPoint()),
                                 leftTabEdgeFade->size());
    const QRect rightFadeGeometry(rightTabEdgeFade->mapTo(titleBar, QPoint()),
                                  rightTabEdgeFade->size());
    QCOMPARE(leftTabEdgeFade->geometry(), QRect(0, 0, 7, titleBar->height()));
    QCOMPARE(rightTabEdgeFade->geometry(),
             QRect(titleBar->tabBar()->width() - 7, 0, 7, titleBar->height()));
    const QRect tabMenuHighlight = tabMenuButton->geometry().adjusted(6, 6, -1, -6);
    const QRect newTabHighlight = newTabButton->geometry().adjusted(1, 6, -1, -6);
    QCOMPARE(leftFadeGeometry.left() - tabMenuHighlight.right() - 1, 1);
    QCOMPARE(newTabHighlight.left() - rightFadeGeometry.right() - 1, 3);
    QVERIFY(!leftTabEdgeFade->isVisible());
    QVERIFY(!rightTabEdgeFade->isVisible());
    QVERIFY(!titleBar->tabBar()->property("notexLeftTabEdgeFadeVisible").toBool());
    QVERIFY(!titleBar->tabBar()->property("notexRightTabEdgeFadeVisible").toBool());
    QVERIFY(leftTabEdgeFade->property("notexBoundaryIsOpaque").toBool());
    QVERIFY(rightTabEdgeFade->property("notexBoundaryIsOpaque").toBool());
    QCOMPARE(newTabButton->width(), 30);
    QCOMPARE(newTabButton->height(), 40);
    QCOMPARE(newTabButton->property("notexGlyphHalfExtent").toReal(), 4.5);
    QCOMPARE(newTabButton->property("notexGlyphStrokeWidth").toReal(), 1.4);
    QCOMPARE(newTabButton->property("notexHighlightExtent").toInt(), 28);
    QCOMPARE(newTabButton->property("notexHighlightTopMargin").toInt(), 6);
    QCOMPARE(newTabButton->property("notexHoverRadius").toReal(), 10.0);
    QCOMPARE(newTabButton->property("notexHoverColor").value<QColor>(), QColor(210, 210, 210));
    QCOMPARE(newTabButton->property("notexGlyphColor").value<QColor>(), QColor(30, 30, 30));
    QVERIFY(newTabButton->property("notexRoundedHover").toBool());
    QVERIFY(newTabButton->property("notexGeometricallyCenteredGlyph").toBool());
    QCOMPARE(newTabButton->focusPolicy(), Qt::TabFocus);
    QCOMPARE(static_cast<qreal>(newTabButton->geometry().top()) +
                 static_cast<qreal>(newTabButton->height()) / 2.0,
             static_cast<qreal>(titleBar->height()) / 2.0);

    tabMenuButton->clearFocus();
    newTabButton->clearFocus();
    QCoreApplication::processEvents();
    const auto verifyCenteredGlyph = [](QWidget* button, const qreal logicalCenterX) {
        const QImage image = button->grab().toImage();
        const QColor background = image.pixelColor(0, 0);
        const QRect glyphBounds = contrastingPixelBounds(image, background);
        QVERIFY(glyphBounds.isValid());
        const QPointF glyphCenter((glyphBounds.left() + glyphBounds.right()) / 2.0,
                                  (glyphBounds.top() + glyphBounds.bottom()) / 2.0);
        const QPointF buttonCenter(logicalCenterX * image.devicePixelRatio() - 0.5,
                                   (image.height() - 1) / 2.0);
        const qreal tolerance = image.devicePixelRatio() / 2.0;
        QVERIFY(qAbs(glyphCenter.x() - buttonCenter.x()) <= tolerance);
        QVERIFY(qAbs(glyphCenter.y() - buttonCenter.y()) <= tolerance);
    };
    verifyCenteredGlyph(tabMenuButton, 20.0);
    verifyCenteredGlyph(newTabButton, newTabButton->width() / 2.0);

    const QImage idleTabMenuButton = tabMenuButton->grab().toImage();
    QCOMPARE(idleTabMenuButton.pixelColor(idleTabMenuButton.width() / 2, 0),
             QColor(QStringLiteral("#e4e4e4")));
    const QPointF tabMenuCenter(tabMenuButton->width() / 2.0, tabMenuButton->height() / 2.0);
    QEnterEvent tabMenuEnter(tabMenuCenter, tabMenuCenter,
                             tabMenuButton->mapToGlobal(tabMenuCenter.toPoint()));
    QApplication::sendEvent(tabMenuButton, &tabMenuEnter);
    QTRY_VERIFY(tabMenuButton->property("notexDelayedHover").toBool());
    const QImage hoveredTabMenuButton = tabMenuButton->grab().toImage();
    const qreal imageScale = hoveredTabMenuButton.devicePixelRatio();
    const auto colorAt = [imageScale](const QImage& image, const QPointF& point) {
        return image.pixelColor(qRound(point.x() * imageScale), qRound(point.y() * imageScale));
    };
    const auto darkestColor = [](const QImage& image) {
        QColor darkest = image.pixelColor(0, 0);
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor color = image.pixelColor(x, y);
                if (color.lightness() < darkest.lightness()) {
                    darkest = color;
                }
            }
        }
        return darkest;
    };
    QCOMPARE(darkestColor(idleTabMenuButton), QColor(30, 30, 30));
    QCOMPARE(hoveredTabMenuButton.pixelColor(hoveredTabMenuButton.width() / 2, 0),
             idleTabMenuButton.pixelColor(idleTabMenuButton.width() / 2, 0));
    QCOMPARE(hoveredTabMenuButton.pixelColor(0, hoveredTabMenuButton.height() / 2),
             idleTabMenuButton.pixelColor(0, idleTabMenuButton.height() / 2));
    QCOMPARE(colorAt(hoveredTabMenuButton, QPointF(5.0, 5.0)),
             colorAt(idleTabMenuButton, QPointF(5.0, 5.0)));
    QCOMPARE(colorAt(hoveredTabMenuButton, QPointF(tabMenuCenter.x(), 6.0)), QColor(210, 210, 210));
    tabMenuButton->setDown(true);
    QCOMPARE(colorAt(tabMenuButton->grab().toImage(), QPointF(tabMenuCenter.x(), 6.0)),
             colorAt(hoveredTabMenuButton, QPointF(tabMenuCenter.x(), 6.0)));
    tabMenuButton->setDown(false);
    QEvent tabMenuLeave(QEvent::Leave);
    QApplication::sendEvent(tabMenuButton, &tabMenuLeave);
    tabMenuButton->setFocus(Qt::TabFocusReason);
    QVERIFY(tabMenuButton->hasFocus());
    QCOMPARE(colorAt(tabMenuButton->grab().toImage(), QPointF(tabMenuCenter.x(), 6.0)),
             colorAt(idleTabMenuButton, QPointF(tabMenuCenter.x(), 6.0)));
    tabMenuButton->setDown(true);
    QCOMPARE(colorAt(tabMenuButton->grab().toImage(), QPointF(tabMenuCenter.x(), 6.0)),
             colorAt(idleTabMenuButton, QPointF(tabMenuCenter.x(), 6.0)));
    tabMenuButton->setDown(false);
    tabMenuButton->clearFocus();

    const QImage idleNewTabButton = newTabButton->grab().toImage();
    const QColor renderedNewTabGlyphColor = darkestColor(idleNewTabButton);
    QVERIFY(qAbs(renderedNewTabGlyphColor.red() - 30) <= 20);
    QCOMPARE(renderedNewTabGlyphColor.red(), renderedNewTabGlyphColor.green());
    QCOMPARE(renderedNewTabGlyphColor.green(), renderedNewTabGlyphColor.blue());
    QCOMPARE(colorAt(idleNewTabButton, QPointF(6.0, 6.0)), QColor(QStringLiteral("#e4e4e4")));
    const QPointF newTabCenter(newTabButton->width() / 2.0, newTabButton->height() / 2.0);
    QEnterEvent newTabEnter(newTabCenter, newTabCenter,
                            newTabButton->mapToGlobal(newTabCenter.toPoint()));
    QApplication::sendEvent(newTabButton, &newTabEnter);
    QTRY_VERIFY(newTabButton->property("notexDelayedHover").toBool());
    const QImage hoveredNewTabButton = newTabButton->grab().toImage();
    QCOMPARE(hoveredNewTabButton.pixelColor(0, 0), idleNewTabButton.pixelColor(0, 0));
    QCOMPARE(colorAt(hoveredNewTabButton, QPointF(newTabCenter.x(), 7.0)), QColor(210, 210, 210));
    newTabButton->setDown(true);
    QCOMPARE(colorAt(newTabButton->grab().toImage(), QPointF(newTabCenter.x(), 7.0)),
             colorAt(hoveredNewTabButton, QPointF(newTabCenter.x(), 7.0)));
    newTabButton->setDown(false);
    QEvent newTabLeave(QEvent::Leave);
    QApplication::sendEvent(newTabButton, &newTabLeave);
    newTabButton->setDown(true);
    QCOMPARE(colorAt(newTabButton->grab().toImage(), QPointF(newTabCenter.x(), 7.0)),
             colorAt(idleNewTabButton, QPointF(newTabCenter.x(), 7.0)));
    newTabButton->setDown(false);

    const QRect firstTabRect = titleBar->tabBar()->tabRect(0);
    QVERIFY(firstTabRect.width() >= 146);
    QCOMPARE(titleBar->tabBar()->mapTo(titleBar, firstTabRect.topRight()).x() + 3,
             newTabButton->geometry().left());
    const QWidget* closeButton = titleBar->tabBar()->tabButton(0, QTabBar::RightSide);
    QVERIFY(closeButton != nullptr);
    QVERIFY(firstTabRect.contains(closeButton->geometry()));

    const QImage tabImage = titleBar->tabBar()->grab().toImage();
    const QColor titleBackground = titleBar->palette().color(QPalette::Window);
    const QColor activeTabColor = titleBar->tabBar()->palette().color(QPalette::Base);
    const int edgeGuard = titleBar->tabBar()->property("notexTabEdgeContentGuard").toInt();
    const QRect activeHighlight(
        titleBar->tabBar()->mapTo(
            titleBar, firstTabRect.adjusted(3 + edgeGuard, 5, -3 - edgeGuard, -5).topLeft()),
        firstTabRect.adjusted(3 + edgeGuard, 5, -3 - edgeGuard, -5).size());
    const QRect leftShadowBand(leftFadeGeometry.right() - 1, leftFadeGeometry.top(), 2,
                               leftFadeGeometry.height());
    const QRect rightShadowBand(rightFadeGeometry.left(), rightFadeGeometry.top(), 2,
                                rightFadeGeometry.height());
    QCOMPARE(leftShadowBand.left(), activeHighlight.left() + 1);
    QCOMPARE(rightShadowBand.right(), activeHighlight.right() - 1);
    QVERIFY(qAbs(tabImage.pixelColor(firstTabRect.left(), firstTabRect.center().y()).lightness() -
                 titleBackground.lightness()) <= 1);
    QVERIFY(
        qAbs(tabImage.pixelColor(firstTabRect.left() + 3, firstTabRect.center().y()).lightness() -
             titleBackground.lightness()) <= 1);
    QCOMPARE(tabImage.pixelColor(firstTabRect.left() + 4, firstTabRect.center().y()),
             activeTabColor);
    QCOMPARE(tabImage.pixelColor(firstTabRect.center().x(), firstTabRect.top() + 4),
             titleBackground);
    QCOMPARE(tabImage.pixelColor(firstTabRect.center().x(), firstTabRect.top() + 7),
             activeTabColor);

    QEnterEvent tabMenuReenter(tabMenuCenter, tabMenuCenter,
                               tabMenuButton->mapToGlobal(tabMenuCenter.toPoint()));
    QApplication::sendEvent(tabMenuButton, &tabMenuReenter);
    QTRY_COMPARE(colorAt(tabMenuButton->grab().toImage(), QPointF(tabMenuCenter.x(), 6.0)),
                 QColor(210, 210, 210));
    QTest::mouseClick(tabMenuButton, Qt::LeftButton, Qt::NoModifier,
                      tabMenuButton->rect().center());
    QTRY_VERIFY(tabMenu->isVisible());
    QVERIFY(!tabMenuButton->hasFocus());
    QEnterEvent tabMenuPopupEnter(tabMenuCenter, tabMenuCenter,
                                  tabMenuButton->mapToGlobal(tabMenuCenter.toPoint()));
    QApplication::sendEvent(tabMenuButton, &tabMenuPopupEnter);
    QCOMPARE(colorAt(tabMenuButton->grab().toImage(), QPointF(tabMenuCenter.x(), 6.0)),
             QColor(210, 210, 210));
    const QPoint menuActionPoint =
        tabMenu->actionGeometry(tabMenu->actions().constFirst()).center();
    QMouseEvent menuMove(QEvent::MouseMove, menuActionPoint, menuActionPoint,
                         tabMenu->mapToGlobal(menuActionPoint), Qt::NoButton, Qt::NoButton,
                         Qt::NoModifier);
    QApplication::sendEvent(tabMenu, &menuMove);
    QTRY_COMPARE(colorAt(tabMenuButton->grab().toImage(), QPointF(tabMenuCenter.x(), 6.0)),
                 colorAt(idleTabMenuButton, QPointF(tabMenuCenter.x(), 6.0)));
    tabMenu->hide();

    QWidget* freeArea = titleBar->childAt(QPoint(titleBar->width() / 2, titleBar->height() / 2));
    QVERIFY(freeArea != nullptr);
    QCOMPARE(freeArea->objectName(), QStringLiteral("titleDragArea"));
}

void DocumentTabBarTests::titleBarNavigationControlsShareDesign() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }

    auto* titleBar = window.findChild<notex::ui::TitleBar*>(QStringLiteral("titleBar"));
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* tabMenuButton = window.findChild<QToolButton*>(QStringLiteral("tabMenuButton"));
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    QVERIFY(titleBar != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(tabMenuButton != nullptr);
    QVERIFY(newTabButton != nullptr);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());

    QList<QToolButton*> scrollButtons;
    for (QToolButton* button :
         tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly)) {
        if (button->isVisible() && button->objectName().startsWith(QStringLiteral("Scroll"))) {
            scrollButtons.append(button);
        }
    }
    QCOMPARE(scrollButtons.size(), 2);
    QCOMPARE(tabBar->property("notexNavigationHighlightExtent").toInt(), 28);
    QCOMPARE(tabBar->property("notexNavigationHighlightTopMargin").toInt(), 6);
    QCOMPARE(tabBar->property("notexNavigationHighlightRadius").toReal(), 10.0);

    QList<QWidget*> navigationControls{tabMenuButton, newTabButton};
    for (QToolButton* button : scrollButtons) {
        navigationControls.append(button);
        QVERIFY(button->property("notexChevronArrow").toBool());
        QVERIFY(!button->property("notexPointerHighlightRect").isValid());
        QCOMPARE(button->property("notexPointerHighlightExtent").toInt(), 28);
        QCOMPARE(button->property("notexGlyphStrokeWidth").toReal(),
                 tabMenuButton->property("notexGlyphStrokeWidth").toReal());
        QCOMPARE(button->property("arrowGlyphWidth").toInt(),
                 tabMenuButton->property("arrowGlyphHeight").toInt());
        QCOMPARE(button->property("arrowGlyphHeight").toInt(),
                 tabMenuButton->property("arrowGlyphWidth").toInt());
    }

    const QColor background(QStringLiteral("#e4e4e4"));
    const QColor highlight(QStringLiteral("#d2d2d2"));
    const auto colorAt = [](const QImage& image, const QPointF& point) {
        const qreal scale = image.devicePixelRatio();
        return image.pixelColor(qRound(point.x() * scale), qRound(point.y() * scale));
    };

    for (QWidget* control : navigationControls) {
        QCOMPARE(control->height(), 40);
        QCOMPARE(control->property("notexHighlightExtent").toInt(), 28);
        QCOMPARE(control->property("notexHighlightTopMargin").toInt(), 6);
        QCOMPARE(control->property("notexHoverRadius").toReal(), 10.0);
        QCOMPARE(control->property("notexGeometricallyCenteredGlyph").toBool(),
                 control != tabMenuButton);
        QCOMPARE(control->mapTo(titleBar, control->rect().center()).y(),
                 titleBar->rect().center().y());

        const QImage idle = control->grab().toImage();
        const QRect glyphBounds = contrastingPixelBounds(idle, background);
        QVERIFY(glyphBounds.isValid());
        const QPointF glyphCenter((glyphBounds.left() + glyphBounds.right()) / 2.0,
                                  (glyphBounds.top() + glyphBounds.bottom()) / 2.0);
        const qreal logicalCenterX = control == tabMenuButton ? 20.0 : control->width() / 2.0;
        const QPointF controlCenter(logicalCenterX * idle.devicePixelRatio() - 0.5,
                                    (idle.height() - 1) / 2.0);
        const qreal centeringTolerance = idle.devicePixelRatio();
        QVERIFY(qAbs(glyphCenter.x() - controlCenter.x()) <= centeringTolerance);
        QVERIFY(qAbs(glyphCenter.y() - controlCenter.y()) <= centeringTolerance);

        if (!control->isEnabled()) {
            continue;
        }
        const QPointF localCenter = QRectF(control->rect()).center();
        QEnterEvent enter(localCenter, localCenter, control->mapToGlobal(localCenter.toPoint()));
        QApplication::sendEvent(control, &enter);
        QTRY_VERIFY(control->property("notexDelayedHover").toBool());
        const QImage hovered = control->grab().toImage();
        const int leftHorizontalMargin = control == tabMenuButton ? 6 : 1;
        const int rightHorizontalMargin = 1;
        QCOMPARE(colorAt(hovered, QPointF(localCenter.x(), 5.0)), background);
        QCOMPARE(colorAt(hovered, QPointF(localCenter.x(), 7.0)), highlight);
        QCOMPARE(colorAt(hovered, QPointF(localCenter.x(), 32.0)), highlight);
        QCOMPARE(colorAt(hovered, QPointF(localCenter.x(), 35.0)), background);
        QCOMPARE(colorAt(hovered, QPointF(leftHorizontalMargin - 1.0, localCenter.y())),
                 background);
        QCOMPARE(colorAt(hovered, QPointF(leftHorizontalMargin + 1.0, localCenter.y())), highlight);
        QCOMPARE(colorAt(hovered,
                         QPointF(control->width() - rightHorizontalMargin - 2.0, localCenter.y())),
                 highlight);
        QCOMPARE(colorAt(hovered, QPointF(std::min(control->width() - 1,
                                                   control->width() - rightHorizontalMargin + 1),
                                          localCenter.y())),
                 background);
        QCOMPARE(colorAt(hovered, QPointF(leftHorizontalMargin, 6.0)), background);
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(control, &leave);
    }

    for (QToolButton* button : scrollButtons) {
        const QImage idle = button->grab().toImage();
        const QPointF center = QRectF(button->rect()).center();
        const qreal interiorOffset = button->arrowType() == Qt::LeftArrow ? 1.0 : -1.0;
        QCOMPARE(colorAt(idle, QPointF(center.x() + interiorOffset, center.y())), background);
    }
}

void DocumentTabBarTests::tabLabelsAreVerticallyCentered() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.setDisplayName(QStringLiteral("H"));
    window.addUntitledDocument();
    window.setDisplayName(QStringLiteral("H"));
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    tabBar->setCurrentIndex(0);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QCoreApplication::processEvents();

    QCOMPARE(tabBar->height(), 40);
    QCOMPARE(tabBar->property("notexActiveTabLabelVerticalOffset").toInt(), -1);
    QCOMPARE(tabBar->property("notexInactiveTabLabelVerticalOffset").toInt(), -2);

    const QImage tabBarImage = tabBar->grab().toImage();
    const qreal pixelRatio = tabBarImage.devicePixelRatio();
    const auto labelInk = [&](const int index) {
        const QRect tabRect = tabBar->tabRect(index);
        const QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
        if (!closeButton) {
            return QRect();
        }
        const QColor background = index == tabBar->currentIndex()
                                      ? tabBar->palette().color(QPalette::Base)
                                      : tabBar->palette().color(QPalette::Window);
        QRect ink;
        const int rightLimit = qFloor(closeButton->geometry().left() * pixelRatio) - 1;
        for (int y = qFloor(tabRect.top() * pixelRatio);
             y < qCeil((tabRect.bottom() + 1) * pixelRatio); ++y) {
            for (int x = qFloor(tabRect.left() * pixelRatio); x <= rightLimit; ++x) {
                const QColor color = tabBarImage.pixelColor(x, y);
                const int distance = qAbs(color.red() - background.red()) +
                                     qAbs(color.green() - background.green()) +
                                     qAbs(color.blue() - background.blue());
                if (distance >= 300) {
                    ink |= QRect(x, y, 1, 1);
                }
            }
        }
        return ink;
    };
    const qreal tolerance = 0.25;
    for (int index = 0; index < 2; ++index) {
        const QRect ink = labelInk(index);
        QVERIFY(ink.isValid());
        const QRect tabRect = tabBar->tabRect(index);
        const qreal topMargin = ink.top() / pixelRatio - tabRect.top();
        const qreal bottomMargin = tabRect.bottom() + 1 - (ink.bottom() + 1) / pixelRatio;
        QVERIFY2(qAbs(topMargin - 16.0) <= tolerance,
                 qPrintable(
                     QStringLiteral("Вкладка %1, верхнее поле: %2 px").arg(index).arg(topMargin)));
        QVERIFY2(
            qAbs(bottomMargin - 16.0) <= tolerance,
            qPrintable(
                QStringLiteral("Вкладка %1, нижнее поле: %2 px").arg(index).arg(bottomMargin)));
    }
}

void DocumentTabBarTests::tabLabelsUseFixedLeftInset() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    const QStringList names{QStringLiteral("H"), QStringLiteral("H — среднее название.txt"),
                            QStringLiteral("H — очень длинное название текстового файла.txt")};
    for (const QString& name : names) {
        window.addUntitledDocument();
        window.setDisplayName(name);
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    tabBar->setCurrentIndex(0);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QCoreApplication::processEvents();

    QCOMPARE(tabBar->property("notexTabLabelLeftInset").toInt(), 12);
    QVERIFY(tabBar->property("notexTabLabelsLeftAligned").toBool());
    const QImage tabBarImage = tabBar->grab().toImage();
    const qreal pixelRatio = tabBarImage.devicePixelRatio();
    const qreal tolerance = 0.25;
    for (int index = 0; index < names.size(); ++index) {
        const QRect tabRect = tabBar->tabRect(index);
        const QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(closeButton != nullptr);
        const QColor background = index == tabBar->currentIndex()
                                      ? tabBar->palette().color(QPalette::Base)
                                      : tabBar->palette().color(QPalette::Window);
        QRect ink;
        const int searchLeft = qFloor((tabRect.left() + 4) * pixelRatio);
        const int searchRight = qFloor(closeButton->geometry().left() * pixelRatio) - 1;
        const int searchTop = qFloor((tabRect.top() + 10) * pixelRatio);
        const int searchBottom = qCeil((tabRect.bottom() - 9) * pixelRatio);
        for (int y = searchTop; y <= searchBottom; ++y) {
            for (int x = searchLeft; x <= searchRight; ++x) {
                const QColor color = tabBarImage.pixelColor(x, y);
                const int distance = qAbs(color.red() - background.red()) +
                                     qAbs(color.green() - background.green()) +
                                     qAbs(color.blue() - background.blue());
                if (distance >= 300) {
                    ink |= QRect(x, y, 1, 1);
                }
            }
        }
        QVERIFY(ink.isValid());
        const int edgeGuard = index == 0 ? tabBar->property("notexTabEdgeContentGuard").toInt() : 0;
        const qreal leftInset = ink.left() / pixelRatio -
                                (tabRect.left() + edgeGuard +
                                 tabBar->property("notexTabHighlightHorizontalInset").toInt());
        QVERIFY2(qAbs(leftInset - 12.0) <= tolerance,
                 qPrintable(
                     QStringLiteral("Вкладка %1, левый отступ: %2 px").arg(index).arg(leftInset)));
    }
}

void DocumentTabBarTests::inactiveTabsUseMenuStyleSeparators() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 5; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    tabBar->setCurrentIndex(0);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTest::qWait(50);
    const QImage tabImage = tabBar->grab().toImage();
    const QColor separatorColor =
        tabBar->property("notexInactiveTabSeparatorColor").value<QColor>();
    QCOMPARE(separatorColor, QColor(QStringLiteral("#bebebe")));
    QCOMPARE(tabBar->property("notexInactiveTabSeparatorWidth").toInt(), 2);
    QCOMPARE(tabBar->property("notexInactiveTabSeparatorHeight").toInt(), 12);
    QCOMPARE(tabBar->property("notexInactiveTabSeparatorRadius").toReal(), 1.0);
    QVERIFY(tabBar->property("notexSeparatorsFollowTabGeometry").toBool());

    const QRect fourthTabRect = tabBar->tabRect(3);
    const int inactiveBoundary = fourthTabRect.left();
    const int highlightInset = tabBar->property("notexTabHighlightHorizontalInset").toInt();
    const QRect thirdHighlight = tabBar->tabRect(2).adjusted(highlightInset, 0, -highlightInset, 0);
    const QRect fourthHighlight = fourthTabRect.adjusted(highlightInset, 0, -highlightInset, 0);
    QCOMPARE(fourthHighlight.left() - thirdHighlight.right() - 1, 6);
    QCOMPARE((inactiveBoundary - 1) - thirdHighlight.right() - 1,
             fourthHighlight.left() - inactiveBoundary - 1);
    QCOMPARE(tabImage.pixelColor(inactiveBoundary - 1, tabBar->height() / 2), separatorColor);
    QCOMPARE(tabImage.pixelColor(inactiveBoundary, tabBar->height() / 2), separatorColor);

    const int activeBoundary = tabBar->tabRect(1).left();
    QCOMPARE(tabImage.pixelColor(activeBoundary, tabBar->height() / 2),
             tabBar->palette().color(QPalette::Window));

    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);
    PaintRegionRecorder paintRecorder;
    tabBar->installEventFilter(&paintRecorder);
    paintRecorder.clear();
    const QRect hoveredTabRect = tabBar->tabRect(2);
    QTest::mouseMove(tabBar, hoveredTabRect.center());
    QHoverEvent tabHover(QEvent::HoverMove, hoveredTabRect.center(),
                         tabBar->mapToGlobal(hoveredTabRect.center()), QPointF(-1.0, -1.0));
    QApplication::sendEvent(tabBar, &tabHover);
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), 2);
    QVERIFY(tabBar->property("notexSeparatorFadeActive").toBool());
    auto* separatorAnimation =
        tabBar->findChild<QVariantAnimation*>(QStringLiteral("tabSeparatorFadeAnimation"));
    QVERIFY(separatorAnimation != nullptr);
    separatorAnimation->pause();
    separatorAnimation->setCurrentTime(35);
    QTRY_VERIFY(paintRecorder.paintCount() > 0);
    QVERIFY(paintRecorder.paintedRegion().contains(
        QPoint(tabBar->tabRect(3).left(), tabBar->height() / 2)));
    QVERIFY(tabBar->separatorOpacity(1) > 0.0);
    QVERIFY(tabBar->separatorOpacity(1) < 1.0);
    QVERIFY(tabBar->separatorOpacity(2) > 0.0);
    QVERIFY(tabBar->separatorOpacity(2) < 1.0);
    separatorAnimation->resume();
    QTRY_VERIFY_WITH_TIMEOUT(!tabBar->property("notexSeparatorFadeActive").toBool(), 500);
    const QImage hoveredTabImage = tabBar->grab().toImage();
    QCOMPARE(hoveredTabImage.pixelColor(hoveredTabRect.left(), tabBar->height() / 2),
             tabBar->palette().color(QPalette::Window));
    QCOMPARE(hoveredTabImage.pixelColor(tabBar->tabRect(3).left(), tabBar->height() / 2),
             tabBar->palette().color(QPalette::Window));
    QCOMPARE(hoveredTabImage.pixelColor(tabBar->tabRect(4).left(), tabBar->height() / 2),
             separatorColor);

    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QHoverEvent tabLeave(QEvent::HoverLeave, QPointF(-1.0, -1.0), QPointF(-1.0, -1.0),
                         hoveredTabRect.center());
    QApplication::sendEvent(tabBar, &tabLeave);
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);
    QVERIFY(tabBar->property("notexSeparatorFadeActive").toBool());
    separatorAnimation->pause();
    separatorAnimation->setCurrentTime(35);
    QVERIFY(tabBar->separatorOpacity(1) > 0.0);
    QVERIFY(tabBar->separatorOpacity(1) < 1.0);
    separatorAnimation->resume();
    QTRY_VERIFY_WITH_TIMEOUT(!tabBar->property("notexSeparatorFadeActive").toBool(), 500);
    QCOMPARE(tabBar->separatorOpacity(1), 1.0);
}

void DocumentTabBarTests::overflowingTabsLeaveDraggableSpace() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int number = 1; number <= 20; ++number) {
        window.addUntitledDocument();
    }
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* dragArea = window.findChild<QWidget*>(QStringLiteral("titleDragArea"));
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    auto* minimizeButton = window.findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    QVERIFY(titleBar != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(dragArea != nullptr);
    QVERIFY(newTabButton != nullptr);
    QVERIFY(minimizeButton != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QTRY_COMPARE(dragArea->width(), 70);
    QCOMPARE(tabBar->geometry().right() + 3, newTabButton->geometry().left());
    QCOMPARE(newTabButton->geometry().right() + 1, dragArea->geometry().left());
    QCOMPARE(dragArea->geometry().right() + 1, minimizeButton->geometry().left());

    int visibleScrollButtons = 0;
    int totalScrollButtonWidth = 0;
    QRect scrollButtonArea;
    const QList<QToolButton*> buttons =
        tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (const QToolButton* button : buttons) {
        if (button->isVisible() && button->objectName().startsWith(QStringLiteral("Scroll"))) {
            ++visibleScrollButtons;
            QCOMPARE(button->width(), 30);
            QCOMPARE(button->property("arrowGlyphWidth").toInt(), 4);
            QCOMPARE(button->property("arrowGlyphHeight").toInt(), 8);
            QVERIFY(button->property("notexChevronArrow").toBool());
            totalScrollButtonWidth += button->width();
            QVERIFY(tabBar->rect().contains(button->geometry()));
            scrollButtonArea = scrollButtonArea.united(button->geometry());
        }
    }
    QCOMPARE(visibleScrollButtons, 2);
    QCOMPARE(totalScrollButtonWidth, 60);
    const QRect navigationArea = tabBar->navigationArea();
    QVERIFY(navigationArea.isValid());
    QCOMPARE(scrollButtonArea, navigationArea);
    QList<const QToolButton*> orderedScrollButtons;
    for (const QToolButton* button : buttons) {
        if (button->isVisible() && button->objectName().startsWith(QStringLiteral("Scroll"))) {
            orderedScrollButtons.append(button);
        }
    }
    std::sort(orderedScrollButtons.begin(), orderedScrollButtons.end(),
              [](const QToolButton* left, const QToolButton* right) {
                  return left->geometry().left() < right->geometry().left();
              });
    QCOMPARE(orderedScrollButtons.size(), 2);
    QCOMPARE(tabBar->property("notexNavigationHighlightWidth").toInt(), 27);
    const QRectF leftNavigationHighlight(orderedScrollButtons.constFirst()->geometry().left() + 2.0,
                                         orderedScrollButtons.constFirst()->geometry().top() + 6.0,
                                         27.0, 28.0);
    const QRectF rightNavigationHighlight(orderedScrollButtons.constLast()->geometry().left() + 2.0,
                                          orderedScrollButtons.constLast()->geometry().top() + 6.0,
                                          27.0, 28.0);
    const QPoint tabBarOrigin = tabBar->mapTo(titleBar, QPoint());
    const QRectF rightNavigationHighlightInTitleBar =
        rightNavigationHighlight.translated(tabBarOrigin);
    const QRectF plusHighlight = QRectF(newTabButton->geometry()).adjusted(1.0, 6.0, -1.0, -6.0);
    QCOMPARE(rightNavigationHighlight.left() - leftNavigationHighlight.right(), 2.0);
    QCOMPARE(plusHighlight.left() - rightNavigationHighlightInTitleBar.right(), 4.0);
    auto* rightTabEdgeFade = window.findChild<QWidget*>(QStringLiteral("rightTabEdgeFade"));
    QVERIFY(rightTabEdgeFade != nullptr);
    QCOMPARE(rightTabEdgeFade->width(), 7);
    const QRect rightFadeInTabBar = rightTabEdgeFade->geometry();
    QCOMPARE(rightFadeInTabBar, QRect(navigationArea.left() - 7, 0, 7, tabBar->height()));
    const QToolButton* leftScrollButton = nullptr;
    for (const QToolButton* button : buttons) {
        if (button->isVisible() && (!leftScrollButton || button->geometry().left() <
                                                             leftScrollButton->geometry().left())) {
            leftScrollButton = button;
        }
    }
    QVERIFY(leftScrollButton != nullptr);
    const QRect leftScrollHighlight = leftScrollButton->geometry().adjusted(1, 6, -1, -6);
    QCOMPARE(leftScrollHighlight.left() - rightFadeInTabBar.right() - 1, 1);
    const QImage navigationImage = tabBar->grab().toImage();
    QCOMPARE(navigationImage.pixelColor(navigationArea.left(), navigationArea.center().y()),
             titleBar->colorScheme().panelBackground);
    QVERIFY(!tabBar->tabRect(tabBar->currentIndex()).intersects(scrollButtonArea));
    for (int index = 0; index < tabBar->count(); ++index) {
        const QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(closeButton != nullptr);
        QVERIFY(!closeButton->geometry().intersects(scrollButtonArea));
    }

    window.resize(1, 700);
    QCoreApplication::processEvents();
    QTRY_VERIFY(tabBar->width() >= 224);
    QRect narrowScrollButtonArea;
    for (const QToolButton* button : buttons) {
        if (button->isVisible() && button->objectName().startsWith(QStringLiteral("Scroll"))) {
            narrowScrollButtonArea = narrowScrollButtonArea.united(button->geometry());
        }
    }
    QVERIFY(!tabBar->tabRect(tabBar->currentIndex()).intersects(narrowScrollButtonArea));
    for (int index = 0; index < tabBar->count(); ++index) {
        const QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(!closeButton->geometry().intersects(narrowScrollButtonArea));
    }

    QToolButton* rightScrollButton = nullptr;
    for (QToolButton* button : buttons) {
        if (button->isVisible() && button->objectName().startsWith(QStringLiteral("Scroll")) &&
            (!rightScrollButton ||
             button->geometry().right() > rightScrollButton->geometry().right())) {
            rightScrollButton = button;
        }
    }
    QVERIFY(rightScrollButton != nullptr);
    const QPoint dragStart = pointInsideTab(tabBar, tabBar->currentIndex());
    const QPoint dragFinish = rightScrollButton->geometry().center();
    QVERIFY(!dragStart.isNull());
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, dragStart);
    QTest::mouseMove(tabBar, (dragStart + dragFinish) / 2, 50);
    QTest::mouseMove(tabBar, dragFinish, 50);
    QCoreApplication::processEvents();
    QCOMPARE(tabBar->childAt(dragFinish), rightScrollButton);
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, dragFinish);
}

void DocumentTabBarTests::scrollButtonsAnimateTabMovement() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QToolButton* leftScrollButton = nullptr;
    QToolButton* rightScrollButton = nullptr;
    const QList<QToolButton*> buttons =
        tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolButton* button : buttons) {
        if (button->isVisible() && button->arrowType() == Qt::LeftArrow) {
            leftScrollButton = button;
        } else if (button->isVisible() && button->arrowType() == Qt::RightArrow) {
            rightScrollButton = button;
        }
    }
    QVERIFY(leftScrollButton != nullptr);
    QVERIFY(rightScrollButton != nullptr);
    QVERIFY(leftScrollButton->isEnabled());

    const int currentIndex = tabBar->currentIndex();
    const int startingPosition = tabBar->tabRect(0).x();
    const int tabWidth = tabBar->tabRect(0).width();
    QSignalSpy positions(tabBar, &notex::ui::DocumentTabBar::smoothScrollPositionChanged);
    QSignalSpy started(tabBar, &notex::ui::DocumentTabBar::smoothScrollStarted);
    QSignalSpy finished(tabBar, &notex::ui::DocumentTabBar::smoothScrollFinished);
    QTest::mouseClick(leftScrollButton, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 1500);

    QCOMPARE(started.count(), 1);
    QVERIFY(positions.count() >= 3);
    int previousPosition = startingPosition;
    for (const QList<QVariant>& arguments : positions) {
        const int position = arguments.constFirst().toInt();
        QVERIFY(position > previousPosition);
        QVERIFY(position - previousPosition < tabWidth / 2);
        previousPosition = position;
    }
    QCOMPARE(tabBar->currentIndex(), currentIndex);
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr);

    QTRY_VERIFY(rightScrollButton->isEnabled());
    positions.clear();
    started.clear();
    finished.clear();
    const int positionBeforeScrollingRight = tabBar->tabRect(0).x();
    QTest::mouseClick(rightScrollButton, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 1500);

    QCOMPARE(started.count(), 1);
    QVERIFY(positions.count() >= 3);
    previousPosition = positionBeforeScrollingRight;
    for (const QList<QVariant>& arguments : positions) {
        const int position = arguments.constFirst().toInt();
        QVERIFY(position < previousPosition);
        QVERIFY(previousPosition - position < tabWidth / 2);
        previousPosition = position;
    }
    QCOMPARE(tabBar->currentIndex(), currentIndex);
}

void DocumentTabBarTests::holdingScrollButtonRepeatsSmoothly() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QToolButton* leftScrollButton = nullptr;
    const QList<QToolButton*> buttons =
        tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolButton* button : buttons) {
        if (button->isVisible() && button->arrowType() == Qt::LeftArrow) {
            leftScrollButton = button;
            break;
        }
    }
    QVERIFY(leftScrollButton != nullptr);
    QVERIFY(leftScrollButton->isEnabled());

    const int currentIndex = tabBar->currentIndex();
    const int startingPosition = tabBar->tabRect(0).x();
    const int tabWidth = tabBar->tabRect(0).width();
    QSignalSpy positions(tabBar, &notex::ui::DocumentTabBar::smoothScrollPositionChanged);
    QSignalSpy finished(tabBar, &notex::ui::DocumentTabBar::smoothScrollFinished);
    QTest::mousePress(leftScrollButton, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(!positions.isEmpty() &&
                                 positions.constLast().constFirst().toInt() - startingPosition >
                                     tabWidth,
                             1200);
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr);
    QTest::mouseRelease(leftScrollButton, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 1500);

    int previousPosition = startingPosition;
    for (const QList<QVariant>& arguments : positions) {
        const int position = arguments.constFirst().toInt();
        QVERIFY(position > previousPosition);
        QVERIFY(position - previousPosition <= 16);
        previousPosition = position;
    }
    QCOMPARE(tabBar->currentIndex(), currentIndex);
    const int stoppedPosition = tabBar->tabRect(0).x();
    QTest::qWait(100);
    QCOMPARE(tabBar->tabRect(0).x(), stoppedPosition);

    const QRect navigationArea = tabBar->navigationArea();
    QRect visibleRect = tabBar->rect();
    visibleRect.setLeft(tabBar->leftEdgeGuardArea().right() + 1);
    visibleRect.setRight(navigationArea.left() - 1);
    int hiddenIndex = -1;
    for (int index = 0; index < tabBar->count(); ++index) {
        const QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(closeButton != nullptr);
        if (closeButton->isVisible()) {
            QVERIFY(tabBar->tabRect(index).contains(closeButton->geometry()));
            const QRect glyphRect(closeButton->geometry().center() - QPoint(4, 4), QSize(9, 9));
            QVERIFY(visibleRect.contains(glyphRect));
            QVERIFY(!glyphRect.intersects(navigationArea));
        } else if (index != tabBar->currentIndex()) {
            hiddenIndex = index;
        }
    }
    QVERIFY(hiddenIndex >= 0);
    QWidget* hiddenCloseButton = tabBar->tabButton(hiddenIndex, QTabBar::RightSide);
    tabBar->setCurrentIndex(hiddenIndex);
    QTRY_VERIFY(hiddenCloseButton->isVisible());
    QVERIFY(tabBar->tabRect(hiddenIndex).contains(hiddenCloseButton->geometry()));

    // Шаг прокрутки может перескочить узкую полосу между краями крестика и кнопки.
    // Проверяем саму границу видимости точно, независимо от времени очередного кадра.
    tabBar->setCurrentIndex(0);
    tabBar->setFixedWidth(600);
    QCoreApplication::processEvents();
    tabBar->refreshTabButtonVisibility();
    QWidget* edgeCloseButton = tabBar->tabButton(2, QTabBar::RightSide);
    QVERIFY(edgeCloseButton != nullptr);
    const QRect edgeGlyphRect(edgeCloseButton->geometry().center() - QPoint(4, 4), QSize(9, 9));
    tabBar->setFixedWidth(tabBar->width() + edgeGlyphRect.right() -
                          (tabBar->navigationArea().left() - 1));
    QCoreApplication::processEvents();
    tabBar->refreshTabButtonVisibility();
    QRect edgeViewport = tabBar->rect();
    edgeViewport.setRight(tabBar->navigationArea().left() - 1);
    QVERIFY(edgeViewport.contains(edgeGlyphRect));
    QVERIFY(!edgeViewport.contains(edgeCloseButton->geometry()));
    QVERIFY(edgeCloseButton->isVisible());

    tabBar->setFixedWidth(tabBar->width() - 1);
    QCoreApplication::processEvents();
    tabBar->refreshTabButtonVisibility();
    edgeViewport.setRight(tabBar->navigationArea().left() - 1);
    QVERIFY(!edgeViewport.contains(edgeGlyphRect));
    QVERIFY(!edgeCloseButton->isVisible());
}

void DocumentTabBarTests::draggingOverflowingTabsAutoScrollsAtEdges() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(tabBar->navigationArea().isValid());
    QCOMPARE(tabBar->property("notexDragAutoScrollEdgeWidth").toInt(), 20);

    const auto visibleTabsRect = [tabBar] {
        QRect result = tabBar->rect();
        result.setLeft(tabBar->leftEdgeGuardArea().right() + 1);
        result.setRight(tabBar->navigationArea().left() - 1);
        return result;
    };
    const auto dragAtEdge = [tabBar, &visibleTabsRect](const int index, const int direction) {
        tabBar->setCurrentIndex(index);
        QCoreApplication::processEvents();
        QWidget* draggedCloseButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(draggedCloseButton != nullptr);
        const QPoint start = pointInsideTab(tabBar, index);
        QVERIFY(!start.isNull());
        const QRect viewport = visibleTabsRect();
        const QPoint outsideEdgePosition(
            direction < 0 ? viewport.left() + 20 : viewport.right() - 20, viewport.center().y());
        const QPoint edgePosition(direction < 0 ? viewport.left() + 9 : viewport.right() - 9,
                                  viewport.center().y());
        const int startingPosition = tabBar->tabRect(0).x();
        QSignalSpy positions(tabBar, &notex::ui::DocumentTabBar::smoothScrollPositionChanged);
        QSignalSpy moved(tabBar, &QTabBar::tabMoved);

        QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(tabBar, outsideEdgePosition, 1);
        QTRY_VERIFY_WITH_TIMEOUT(tabBar->property("notexTabDragActive").toBool(), 500);
        QVERIFY(!tabBar->property("notexDragAutoScrollActive").toBool());
        QTest::mouseMove(tabBar, edgePosition, 1);
        QTRY_VERIFY_WITH_TIMEOUT(tabBar->property("notexDragAutoScrollActive").toBool(), 500);
        QCOMPARE(tabBar->property("notexDragAutoScrollDirection").toInt(), direction);
        const int draggedIndexBeforeScroll = tabBar->currentIndex();
        const int heldCloseCenterBeforeScroll = draggedCloseButton->geometry().center().x();
        QTRY_VERIFY_WITH_TIMEOUT(positions.count() >= 3, 1000);
        const int scrolledPosition = positions.constLast().constFirst().toInt();
        QVERIFY(direction < 0 ? scrolledPosition > startingPosition
                              : scrolledPosition < startingPosition);
        QTRY_VERIFY_WITH_TIMEOUT(direction < 0 ? tabBar->currentIndex() < draggedIndexBeforeScroll
                                               : tabBar->currentIndex() > draggedIndexBeforeScroll,
                                 1500);
        QVERIFY(moved.count() > 0);
        QCOMPARE(tabBar->tabButton(tabBar->currentIndex(), QTabBar::RightSide), draggedCloseButton);
        QTRY_VERIFY_WITH_TIMEOUT(
            qAbs(draggedCloseButton->geometry().center().x() - heldCloseCenterBeforeScroll) <= 2,
            500);
        const int visualOffset = tabBar->property("notexDragAutoScrollVisualOffset").toInt();
        QVERIFY(direction < 0 ? visualOffset < 0 : visualOffset > 0);

        QTest::mouseMove(tabBar, outsideEdgePosition, 1);
        QTRY_VERIFY_WITH_TIMEOUT(!tabBar->property("notexDragAutoScrollActive").toBool(), 500);
        const int stoppedPosition = tabBar->tabRect(0).x();
        QTest::qWait(80);
        QCOMPARE(tabBar->tabRect(0).x(), stoppedPosition);
        QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, outsideEdgePosition);
        QCOMPARE(tabBar->tabButton(tabBar->currentIndex(), QTabBar::RightSide), draggedCloseButton);
        const QRect releasedTabRect = tabBar->tabRect(tabBar->currentIndex());
        QVERIFY(releasedTabRect.left() <= outsideEdgePosition.x());
        QVERIFY(releasedTabRect.right() >= outsideEdgePosition.x());
        QVERIFY(qAbs(releasedTabRect.center().x() - outsideEdgePosition.x()) <
                qAbs(start.x() - outsideEdgePosition.x()));
        QCOMPARE(tabBar->property("notexDragAutoScrollVisualOffset").toInt(), 0);
    };

    tabBar->setCurrentIndex(0);
    QCoreApplication::processEvents();
    dragAtEdge(0, 1);
    tabBar->setCurrentIndex(tabBar->count() - 1);
    QCoreApplication::processEvents();
    dragAtEdge(tabBar->count() - 1, -1);
}

void DocumentTabBarTests::scrolledTabBarUsesEdgeFades() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QVERIFY(tabBar != nullptr);
    QVERIFY(titleBar != nullptr);
    notex::ui::TitleBarColorScheme colors = titleBar->colorScheme();
    colors.panelBackground = Qt::black;
    colors.activeTabBackground = Qt::white;
    colors.inactiveTabBackground = Qt::white;
    colors.inactiveTabHighlight = Qt::white;
    titleBar->setColorScheme(colors);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QCOMPARE(tabBar->currentIndex(), tabBar->count() - 1);
    const QRect guard = tabBar->leftEdgeGuardArea();
    QCOMPARE(guard.width(), 0);
    bool tabTouchesLeftEdge = false;
    for (int index = 0; index < tabBar->count(); ++index) {
        const QRect tabRectangle = tabBar->tabRect(index);
        if (tabRectangle.left() <= 0 && tabRectangle.right() >= 0) {
            tabTouchesLeftEdge = true;
            break;
        }
    }
    QVERIFY(tabTouchesLeftEdge);

    auto* leftFade = window.findChild<QWidget*>(QStringLiteral("leftTabEdgeFade"));
    auto* rightFade = window.findChild<QWidget*>(QStringLiteral("rightTabEdgeFade"));
    QVERIFY(leftFade != nullptr);
    QVERIFY(rightFade != nullptr);
    QCOMPARE(tabBar->property("notexTabEdgeFadeWidth").toInt(), 2);
    QCOMPARE(tabBar->property("notexTabEdgeFadeInset").toInt(), 5);
    QCOMPARE(tabBar->property("notexTabEdgeFadeNeighborGap").toInt(), 1);
    QVERIFY(!tabBar->property("notexTabBoundaryLinesVisible").toBool());
    const QRect leftFadeInTabBar = leftFade->geometry();
    const QRect rightFadeInTabBar = rightFade->geometry();
    QCOMPARE(leftFadeInTabBar, QRect(0, 0, 7, tabBar->height()));
    QCOMPARE(rightFadeInTabBar, QRect(tabBar->navigationArea().left() - 7, 0, 7, tabBar->height()));
    QVERIFY(leftFade->isVisible());
    QVERIFY(!rightFade->isVisible());
    QVERIFY(tabBar->property("notexLeftTabEdgeFadeVisible").toBool());
    QVERIFY(!tabBar->property("notexRightTabEdgeFadeVisible").toBool());

    const int highlightInset = tabBar->property("notexTabHighlightHorizontalInset").toInt();
    const int edgeGuard = tabBar->property("notexTabEdgeContentGuard").toInt();
    const QRect lastHighlight = tabBar->tabRect(tabBar->count() - 1)
                                    .adjusted(highlightInset, 0, -highlightInset - edgeGuard, 0);
    const QRect rightShadowBand(rightFadeInTabBar.left(), 0, 2, tabBar->height());
    QCOMPARE(rightShadowBand.right(), lastHighlight.right() - 1);
    tabBar->setCurrentIndex(0);
    QCoreApplication::processEvents();
    QTRY_VERIFY(!leftFade->isVisible());
    QTRY_VERIFY(rightFade->isVisible());
    QVERIFY(!tabBar->property("notexLeftTabEdgeFadeVisible").toBool());
    QVERIFY(tabBar->property("notexRightTabEdgeFadeVisible").toBool());
    const QRect firstHighlight =
        tabBar->tabRect(0).adjusted(highlightInset + edgeGuard, 0, -highlightInset, 0);
    const QRect leftShadowBand(leftFadeInTabBar.right() - 1, 0, 2, tabBar->height());
    QCOMPARE(leftShadowBand.left(), firstHighlight.left() + 1);

    const QImage rightFadedTabs = titleBar->grab().toImage();
    const qreal scale = rightFadedTabs.devicePixelRatio();
    const QPoint tabOrigin = tabBar->mapTo(titleBar, QPoint());
    const auto lightnessAt = [&rightFadedTabs, scale, tabOrigin](const int x, const int y) {
        return rightFadedTabs
            .pixelColor(qRound((tabOrigin.x() + x) * scale), qRound((tabOrigin.y() + y) * scale))
            .lightness();
    };
    const int sampleY = 7;
    const int rightBoundary = tabBar->navigationArea().left();
    QVERIFY(lightnessAt(rightBoundary - 7, sampleY) > lightnessAt(rightBoundary - 6, sampleY));
    QCOMPARE(lightnessAt(rightBoundary - 5, sampleY), colors.panelBackground.lightness());
    QCOMPARE(lightnessAt(rightBoundary - 1, sampleY), colors.panelBackground.lightness());

    tabBar->setCurrentIndex(tabBar->count() / 2);
    QCoreApplication::processEvents();
    QTRY_VERIFY(leftFade->isVisible());
    QTRY_VERIFY(rightFade->isVisible());
    QVERIFY(tabBar->property("notexLeftTabEdgeFadeVisible").toBool());
    QVERIFY(tabBar->property("notexRightTabEdgeFadeVisible").toBool());

    const QImage fadedTabs = titleBar->grab().toImage();
    const auto middleLightnessAt = [&fadedTabs, scale, tabOrigin](const int x, const int y) {
        return fadedTabs
            .pixelColor(qRound((tabOrigin.x() + x) * scale), qRound((tabOrigin.y() + y) * scale))
            .lightness();
    };
    QCOMPARE(middleLightnessAt(0, sampleY), colors.panelBackground.lightness());
    QCOMPARE(middleLightnessAt(4, sampleY), colors.panelBackground.lightness());
    QVERIFY(middleLightnessAt(5, sampleY) < middleLightnessAt(6, sampleY));

    QStyleOption indicatorOption;
    indicatorOption.initFrom(tabBar);
    indicatorOption.rect = QRect(0, 0, 16, tabBar->height());
    const QStyle::SubElement tearSubElements[] = {
        QStyle::SE_TabBarTearIndicatorLeft,
        QStyle::SE_TabBarTearIndicatorRight,
    };
    for (const QStyle::SubElement element : tearSubElements) {
        QVERIFY(tabBar->style()->subElementRect(element, &indicatorOption, tabBar).isNull());
    }
    const QStyle::PrimitiveElement tearElements[] = {
        QStyle::PE_IndicatorTabTearLeft,
        QStyle::PE_IndicatorTabTearRight,
    };
    for (const QStyle::PrimitiveElement element : tearElements) {
        QImage tearIndicator(indicatorOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
        tearIndicator.fill(Qt::transparent);
        {
            QPainter painter(&tearIndicator);
            tabBar->style()->drawPrimitive(element, &indicatorOption, &painter, tabBar);
        }
        for (int y = 0; y < tearIndicator.height(); ++y) {
            for (int x = 0; x < tearIndicator.width(); ++x) {
                QCOMPARE(tearIndicator.pixelColor(x, y).alpha(), 0);
            }
        }
    }
}

void DocumentTabBarTests::hoveringScrollButtonDoesNotHoverTab() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QToolButton* leftScrollButton = nullptr;
    QToolButton* rightScrollButton = nullptr;
    const QList<QToolButton*> buttons =
        tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolButton* button : buttons) {
        if (button->isVisible() && button->arrowType() == Qt::LeftArrow) {
            leftScrollButton = button;
        } else if (button->isVisible() && button->arrowType() == Qt::RightArrow) {
            rightScrollButton = button;
        }
    }
    QVERIFY(leftScrollButton != nullptr);
    QVERIFY(rightScrollButton != nullptr);

    QSignalSpy finished(tabBar, &notex::ui::DocumentTabBar::smoothScrollFinished);
    int underlyingTab = -1;
    QRect visibleTabPart;
    for (int attempt = 0; attempt < 4; ++attempt) {
        const int expectedFinishedCount = finished.count() + 1;
        QTest::mouseClick(leftScrollButton, Qt::LeftButton);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), expectedFinishedCount, 1500);
        QTRY_VERIFY(leftScrollButton->isEnabled() && rightScrollButton->isEnabled());

        underlyingTab = tabBar->tabAt(leftScrollButton->geometry().center());
        const QRect tabViewport(0, 0, tabBar->navigationArea().left(), tabBar->height());
        if (underlyingTab >= 0 && underlyingTab != tabBar->currentIndex()) {
            visibleTabPart = tabBar->tabRect(underlyingTab).intersected(tabViewport);
            if (visibleTabPart.width() >= 8) {
                break;
            }
        }
    }
    QVERIFY(underlyingTab >= 0);
    QVERIFY(underlyingTab != tabBar->currentIndex());
    QVERIFY(visibleTabPart.width() >= 8);

    const QPoint tabSample(visibleTabPart.right() - 2, visibleTabPart.center().y());
    const QPoint arrowSample =
        leftScrollButton->mapTo(tabBar, QPoint(leftScrollButton->width() / 2, 7));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QEvent scrollButtonLeave(QEvent::Leave);
    QApplication::sendEvent(leftScrollButton, &scrollButtonLeave);
    QTRY_VERIFY(!leftScrollButton->property("notexDelayedHover").toBool());
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);
    const QImage beforeHover = tabBar->grab().toImage();

    QCOMPARE(tabBar->tabAt(tabSample), underlyingTab);
    tabBar->setAttribute(Qt::WA_UnderMouse, true);
    QTest::mouseMove(tabBar, tabSample);
    QHoverEvent tabHover(QEvent::HoverMove, tabSample, tabBar->mapToGlobal(tabSample),
                         QPointF(-1.0, -1.0));
    QApplication::sendEvent(tabBar, &tabHover);
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), underlyingTab);

    leftScrollButton->setAttribute(Qt::WA_UnderMouse, true);
    QTest::mouseMove(leftScrollButton, leftScrollButton->rect().center());
    const QPointF scrollButtonCenter = leftScrollButton->rect().center();
    QEnterEvent scrollButtonEnter(scrollButtonCenter, scrollButtonCenter,
                                  leftScrollButton->mapToGlobal(scrollButtonCenter.toPoint()));
    QApplication::sendEvent(leftScrollButton, &scrollButtonEnter);
    QTRY_VERIFY(leftScrollButton->property("notexDelayedHover").toBool());
    QTRY_VERIFY(tabBar->property("notexNavigationHoverActive").toBool());
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);
    QVERIFY(leftScrollButton->underMouse());
    const QImage afterHover = tabBar->grab().toImage();

    QCOMPARE(afterHover.pixelColor(tabSample), beforeHover.pixelColor(tabSample));
    QCOMPARE(beforeHover.pixelColor(arrowSample), QColor(QStringLiteral("#e4e4e4")));
    QVERIFY(afterHover.pixelColor(arrowSample) != beforeHover.pixelColor(arrowSample));
    QCOMPARE(afterHover.pixelColor(arrowSample), QColor(210, 210, 210));
}

void DocumentTabBarTests::draggedTabElementsMoveTogether() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 4; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    constexpr int draggedIndex = 1;
    tabBar->setCurrentIndex(draggedIndex);
    QWidget* closeButton = tabBar->tabButton(draggedIndex, QTabBar::RightSide);
    QVERIFY(closeButton != nullptr);
    const QPoint dragStart = pointInsideTab(tabBar, draggedIndex);
    QVERIFY(!dragStart.isNull());
    const int closeButtonStartX = closeButton->x();
    const int dragDistance = QApplication::startDragDistance() + 24;
    QVERIFY(dragDistance < tabBar->tabRect(draggedIndex).width() / 2);
    const QPoint dragFinish = dragStart + QPoint(dragDistance, 0);

    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, dragStart);
    QTest::mouseMove(tabBar, dragStart + QPoint(QApplication::startDragDistance() + 1, 0), 20);
    QTest::mouseMove(tabBar, dragFinish, 20);
    QCoreApplication::processEvents();
    tabBar->repaint();
    const int closeButtonDraggedX = closeButton->x();

    QVERIFY(tabBar->property("notexTabDragActive").toBool());
    QVERIFY(tabBar->property("notexCloseButtonVisualsSuppressed").toBool());
    for (int index = 0; index < tabBar->count(); ++index) {
        QWidget* tabCloseButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(tabCloseButton != nullptr);
        QVERIFY2(tabCloseButton->property("notexVisualSuppressed").toBool(),
                 "Крестик соседней вкладки остался поверх активной вкладки");
    }
    const QImage raisedCloseLayer = closeButton->grab().toImage();
    int raisedCloseInkPixels = 0;
    for (int y = 0; y < raisedCloseLayer.height(); ++y) {
        for (int x = 0; x < raisedCloseLayer.width(); ++x) {
            raisedCloseInkPixels += raisedCloseLayer.pixelColor(x, y).alpha() > 0 ? 1 : 0;
        }
    }
    QCOMPARE(raisedCloseInkPixels, 0);
    const QRect closeButtonRect(closeButton->mapTo(tabBar, QPoint()), closeButton->size());
    const QImage closeInTabLayer = tabBar->grab(closeButtonRect).toImage();
    int closeInTabInkPixels = 0;
    for (int y = 0; y < closeInTabLayer.height(); ++y) {
        for (int x = 0; x < closeInTabLayer.width(); ++x) {
            closeInTabInkPixels += closeInTabLayer.pixelColor(x, y).lightness() < 160 ? 1 : 0;
        }
    }
    QVERIFY(closeInTabInkPixels >= 4);
    QCOMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);
    QVERIFY(tabBar->property("notexMovableTabProxySuppressed").toBool());
    const QList<QWidget*> directChildren =
        tabBar->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (const QWidget* child : directChildren) {
        if (!qobject_cast<const QAbstractButton*>(child) &&
            !child->property("notexTabEdgeFadeOverlay").toBool()) {
            QVERIFY(!child->isVisible());
        }
    }

    QStyleOptionTab movingOption;
    movingOption.initFrom(tabBar);
    movingOption.rect = QRect(QPoint(), tabBar->tabRect(draggedIndex).size());
    movingOption.state |= QStyle::State_Selected;
    movingOption.position = QStyleOptionTab::Moving;
    movingOption.tabIndex = draggedIndex;
    QImage movingShape(movingOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
    movingShape.fill(Qt::transparent);
    {
        QPainter painter(&movingShape);
        tabBar->style()->drawControl(QStyle::CE_TabBarTabShape, &movingOption, &painter, tabBar);
    }
    QCOMPARE(movingShape.pixelColor(1, movingShape.height() / 2).alpha(), 0);
    QCOMPARE(movingShape.pixelColor(movingShape.width() / 2, 7),
             tabBar->palette().color(QPalette::Base));

    QStyleOptionTab hoveredInactiveOption(movingOption);
    hoveredInactiveOption.state &= ~QStyle::State_Selected;
    hoveredInactiveOption.state |= QStyle::State_MouseOver;
    hoveredInactiveOption.position = QStyleOptionTab::Middle;
    hoveredInactiveOption.tabIndex = 2;
    QImage inactiveShape(hoveredInactiveOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
    inactiveShape.fill(Qt::transparent);
    {
        QPainter painter(&inactiveShape);
        tabBar->style()->drawControl(QStyle::CE_TabBarTabShape, &hoveredInactiveOption, &painter,
                                     tabBar);
    }
    QCOMPARE(inactiveShape.pixelColor(inactiveShape.width() / 2, 7),
             tabBar->palette().color(QPalette::Window));

    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, dragFinish);

    QVERIFY(qAbs((closeButtonDraggedX - closeButtonStartX) - dragDistance) <= 2);
    QVERIFY(!tabBar->property("notexTabDragActive").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!tabBar->property("notexCloseButtonVisualsSuppressed").toBool(), 500);
}

void DocumentTabBarTests::fastTabDraggingKeepsSingleVisualLayer() {
    notex::ui::MainWindow window;
    window.resize(1400, 700);
    for (int index = 0; index < 7; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(tabBar->property("notexTabReorderPixelsPerMillisecond").toReal() >= 0.8);

    const QPoint dragStart = pointInsideTab(tabBar, 1);
    QVERIFY(!dragStart.isNull());
    QSignalSpy moved(tabBar, &QTabBar::tabMoved);
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, dragStart);

    const QList<int> crossedTabIndexes{5, 2, 6, 1};
    QPoint dragPosition = dragStart;
    int maximumMovingSeparatorCount = 0;
    for (const int targetIndex : crossedTabIndexes) {
        const int moveCountBeforeFrame = moved.count();
        dragPosition = pointInsideTab(tabBar, targetIndex);
        QVERIFY(!dragPosition.isNull());
        QTest::mouseMove(tabBar, dragPosition, 1);
        QCoreApplication::processEvents();
        QVERIFY(tabBar->property("notexMovableTabProxySuppressed").toBool());
        if (moved.count() > moveCountBeforeFrame) {
            QVERIFY(tabBar->property("notexUnifiedTabReorderAnimation").toBool());
            const int movingTabElementCount =
                tabBar->property("notexMovingTabElementCount").toInt();
            QCOMPARE(tabBar->property("notexUnifiedTabReorderAnimationActive").toBool(),
                     movingTabElementCount > 0);
            const int movingSeparatorCount =
                tabBar->property("notexMovingSeparatorBoundaryCount").toInt();
            QVERIFY(movingTabElementCount == 0 || movingSeparatorCount >= 1);
            maximumMovingSeparatorCount =
                std::max(maximumMovingSeparatorCount, movingSeparatorCount);
        }
        if (targetIndex == crossedTabIndexes.constFirst()) {
            QList<int> movingOffsets;
            for (int index = 0; index < tabBar->count(); ++index) {
                const int offset = tabBar->tabVisualOffset(index);
                if (offset != 0) {
                    movingOffsets.append(offset);
                    QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
                    QVERIFY(closeButton != nullptr);
                    QVERIFY2(closeButton->property("notexVisualSuppressed").toBool(),
                             "Крестик вытесненной вкладки остался в конечном слоте");
                }
            }
            QVERIFY(movingOffsets.size() >= 3);
            QCOMPARE(movingOffsets.size(), tabBar->property("notexMovingTabElementCount").toInt());
            const auto [minimumOffset, maximumOffset] =
                std::minmax_element(movingOffsets.cbegin(), movingOffsets.cend());
            QVERIFY(*maximumOffset - *minimumOffset <= 1);
        }
        const QList<QWidget*> directChildren =
            tabBar->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
        for (const QWidget* child : directChildren) {
            if (!qobject_cast<const QAbstractButton*>(child) &&
                !child->property("notexTabEdgeFadeOverlay").toBool()) {
                QVERIFY(!child->isVisible());
            }
        }
    }

    QVERIFY(moved.count() >= 3);
    QVERIFY(maximumMovingSeparatorCount >= 2);
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, dragPosition);
    QVERIFY(!tabBar->property("notexTabDragActive").toBool());
}

void DocumentTabBarTests::dragWithoutReorderKeepsSeparatorsFixed() {
    notex::ui::MainWindow window;
    window.resize(1400, 700);
    for (int index = 0; index < 7; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    tabBar->setCurrentIndex(3);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);
    QTest::qWait(tabBar->property("notexInactiveTabSeparatorFadeDuration").toInt() + 20);

    const QColor separatorColor =
        tabBar->property("notexInactiveTabSeparatorColor").value<QColor>();
    const int separatorY = tabBar->height() / 2;
    const auto separatorPixels = [tabBar, separatorColor, separatorY](const QImage& image) {
        QList<int> result;
        for (int leftIndex = 0; leftIndex + 1 < tabBar->count(); ++leftIndex) {
            if (tabBar->separatorOpacity(leftIndex) < 1.0) {
                continue;
            }
            const int separatorLeft = tabBar->tabRect(leftIndex + 1).left() - 1;
            for (int x = separatorLeft; x < separatorLeft + 2; ++x) {
                if (image.pixelColor(x, separatorY) == separatorColor) {
                    result.append(x);
                }
            }
        }
        return result;
    };
    const auto captureSeparatorPixels = [tabBar, &separatorPixels] {
        tabBar->setEdgeFadesSuppressed(true);
        const QList<int> result = separatorPixels(tabBar->grab().toImage());
        tabBar->setEdgeFadesSuppressed(false);
        return result;
    };
    const QList<int> before = captureSeparatorPixels();
    QVERIFY(before.size() >= 4);

    const QPoint dragStart = pointInsideTab(tabBar, 3);
    QVERIFY(!dragStart.isNull());
    const int dragDistance = QApplication::startDragDistance() + 2;
    QVERIFY(dragDistance < tabBar->tabRect(3).width() / 2);
    QSignalSpy moved(tabBar, &QTabBar::tabMoved);
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, dragStart);
    QTest::mouseMove(tabBar, dragStart + QPoint(dragDistance, 0), 1);
    QCoreApplication::processEvents();

    QCOMPARE(moved.count(), 0);
    QCOMPARE(tabBar->property("notexMovingSeparatorBoundaryCount").toInt(), 0);
    QCOMPARE(captureSeparatorPixels(), before);

    QTest::mouseMove(tabBar, dragStart - QPoint(dragDistance, 0), 1);
    QCoreApplication::processEvents();
    QCOMPARE(moved.count(), 0);
    QCOMPARE(tabBar->property("notexMovingSeparatorBoundaryCount").toInt(), 0);
    QCOMPARE(captureSeparatorPixels(), before);
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier,
                        dragStart - QPoint(dragDistance, 0));
}

void DocumentTabBarTests::separatorMovesSmoothlyWhenTabIsDraggedLeft() {
    notex::ui::MainWindow window;
    window.resize(1400, 700);
    for (int index = 0; index < 6; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    tabBar->setCurrentIndex(3);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);

    const QPoint dragStart = pointInsideTab(tabBar, 3);
    const QPoint leftTabPoint = pointInsideTab(tabBar, 2);
    QVERIFY(!dragStart.isNull());
    QVERIFY(!leftTabPoint.isNull());
    QSignalSpy moved(tabBar, &QTabBar::tabMoved);

    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, dragStart);
    QTest::mouseMove(tabBar, dragStart - QPoint(QApplication::startDragDistance() + 1, 0), 1);
    QTest::mouseMove(tabBar, leftTabPoint + QPoint(tabBar->tabRect(2).width() / 4, 0), 1);
    QTRY_VERIFY(!moved.isEmpty());
    QCOMPARE(tabBar->property("notexTabDragDirection").toInt(), -1);
    QCOMPARE(tabBar->property("notexMovingSeparatorBoundaryCount").toInt(), 1);
    QCOMPARE(tabBar->property("notexLeftOwnedSeparatorBoundaryCount").toInt(), 1);
    const int movedFrom = moved.constLast().at(0).toInt();
    const int movedTo = moved.constLast().at(1).toInt();
    QVERIFY(movedFrom < movedTo);
    QVERIFY(tabBar->separatorFollowsLeftTab(movedTo));
    QVERIFY(tabBar->separatorIsMoving(movedTo));
    const QColor separatorColor =
        tabBar->property("notexInactiveTabSeparatorColor").value<QColor>();
    const int separatorY = tabBar->height() / 2;
    const auto movingSeparatorIsVisible = [tabBar, separatorColor,
                                           separatorY](const int leftIndex) {
        tabBar->repaint();
        const QImage frame = tabBar->grab().toImage();
        const int separatorX =
            tabBar->tabRect(leftIndex).right() + 1 + tabBar->tabVisualOffset(leftIndex);
        return frame.pixelColor(separatorX - 1, separatorY) == separatorColor ||
               frame.pixelColor(separatorX, separatorY) == separatorColor;
    };
    const int initialSeparatorX = tabBar->tabRect(3).left();
    const int finalSeparatorX = tabBar->tabRect(4).left();
    QVERIFY(initialSeparatorX < finalSeparatorX);
    // Сразу после перестановки разделитель закономерно скрыт под активной вкладкой. Проверяем
    // его уже после выхода из-под неё, пока анимация соседней вкладки ещё продолжается.
    QTest::qWait(160);
    QCOMPARE(tabBar->separatorOpacity(movedTo), 1.0);
    QVERIFY(tabBar->separatorFollowsLeftTab(movedTo));
    const QImage dragFrame = tabBar->grab().toImage();
    const auto separatorX = [separatorColor, separatorY](const QImage& image, const int from,
                                                         const int to) {
        for (int x = to; x >= from; --x) {
            if (image.pixelColor(x, separatorY) == separatorColor) {
                return x;
            }
        }
        return -1;
    };
    const int earlySeparatorX = separatorX(dragFrame, initialSeparatorX - 2, finalSeparatorX - 3);
    QVERIFY(earlySeparatorX >= initialSeparatorX - 2);

    if (earlySeparatorX < finalSeparatorX - 2) {
        int laterSeparatorX = -1;
        QTRY_VERIFY_WITH_TIMEOUT(
            (laterSeparatorX = separatorX(tabBar->grab().toImage(), initialSeparatorX - 2,
                                          finalSeparatorX + 2)) > earlySeparatorX + 2,
            500);
    }

    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier,
                        leftTabPoint + QPoint(tabBar->tabRect(2).width() / 4, 0));
    QVERIFY(!tabBar->property("notexTabDragActive").toBool());
    QCoreApplication::processEvents();
    QVERIFY(movingSeparatorIsVisible(movedTo));
}

void DocumentTabBarTests::separatorMovesSmoothlyWhenTabIsDraggedRight() {
    notex::ui::MainWindow window;
    window.resize(1400, 700);
    for (int index = 0; index < 6; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    tabBar->setCurrentIndex(2);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);

    const QPoint dragStart = pointInsideTab(tabBar, 2);
    const QPoint rightTabPoint = pointInsideTab(tabBar, 3);
    QVERIFY(!dragStart.isNull());
    QVERIFY(!rightTabPoint.isNull());
    QSignalSpy moved(tabBar, &QTabBar::tabMoved);

    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, dragStart);
    QTest::mouseMove(tabBar, dragStart + QPoint(QApplication::startDragDistance() + 1, 0), 1);
    const QPoint dragFinish = rightTabPoint - QPoint(tabBar->tabRect(3).width() / 4, 0);
    QTest::mouseMove(tabBar, dragFinish, 1);
    QTRY_VERIFY(!moved.isEmpty());
    QCOMPARE(tabBar->property("notexTabDragDirection").toInt(), 1);
    QCOMPARE(tabBar->property("notexMovingSeparatorBoundaryCount").toInt(), 1);
    QCOMPARE(tabBar->property("notexLeftOwnedSeparatorBoundaryCount").toInt(), 0);
    const int movedFrom = moved.constLast().at(0).toInt();
    const int movedTo = moved.constLast().at(1).toInt();
    QVERIFY(movedFrom > movedTo);
    QVERIFY(tabBar->separatorIsMoving(movedTo - 1));

    const int startSeparatorX = tabBar->tabRect(movedFrom).left();
    const int finishSeparatorX = tabBar->tabRect(movedTo).left();
    QVERIFY(startSeparatorX > finishSeparatorX);
    QTest::qWait(160);
    QCOMPARE(tabBar->separatorOpacity(movedTo - 1), 1.0);
    QVERIFY(tabBar->separatorIsMoving(movedTo - 1));
    const QImage dragFrame = tabBar->grab().toImage();
    const QColor separatorColor =
        tabBar->property("notexInactiveTabSeparatorColor").value<QColor>();
    const int separatorY = tabBar->height() / 2;
    const auto separatorX = [separatorColor, separatorY](const QImage& image, const int from,
                                                         const int to) {
        for (int x = from; x <= to; ++x) {
            if (image.pixelColor(x, separatorY) == separatorColor) {
                return x;
            }
        }
        return -1;
    };
    const int earlySeparatorX = separatorX(dragFrame, finishSeparatorX + 3, startSeparatorX - 3);
    QVERIFY(earlySeparatorX > finishSeparatorX + 2);

    QTest::qWait(60);
    const QImage laterDragFrame = tabBar->grab().toImage();
    const int laterSeparatorX =
        separatorX(laterDragFrame, finishSeparatorX - 2, startSeparatorX + 2);
    QVERIFY(laterSeparatorX >= finishSeparatorX - 2);
    QVERIFY(laterSeparatorX < earlySeparatorX - 2);

    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, dragFinish);
    QVERIFY(!tabBar->property("notexTabDragActive").toBool());
}

void DocumentTabBarTests::selectingHoveredTabClearsHoverColor() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.addUntitledDocument();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    tabBar->setCurrentIndex(0);
    const QPoint secondTabPoint = pointInsideTab(tabBar, 1);
    QVERIFY(!secondTabPoint.isNull());
    tabBar->setAttribute(Qt::WA_UnderMouse, true);
    QTest::mouseMove(tabBar, secondTabPoint);
    QHoverEvent tabHover(QEvent::HoverMove, secondTabPoint, tabBar->mapToGlobal(secondTabPoint),
                         QPointF(-1.0, -1.0));
    QApplication::sendEvent(tabBar, &tabHover);
    QTest::qWait(50);
    const QRect secondRect = tabBar->tabRect(1);
    const QPoint outerSamplePoint(secondRect.left() + 3, secondRect.top() + 3);
    const QPoint innerSamplePoint(secondRect.center().x(), secondRect.top() + 8);
    const QImage hoveredImage = tabBar->grab().toImage();
    const QColor hoveredColor = hoveredImage.pixelColor(innerSamplePoint);
    QCOMPARE(hoveredColor, tabBar->palette().color(QPalette::Midlight));
    QCOMPARE(hoveredColor, QColor(210, 210, 210));
    QCOMPARE(hoveredImage.pixelColor(outerSamplePoint), tabBar->palette().color(QPalette::Window));

    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, secondTabPoint);
    QTRY_COMPARE(tabBar->currentIndex(), 1);
    const QImage selectedImage = tabBar->grab().toImage();
    const QColor selectedColor = selectedImage.pixelColor(innerSamplePoint);
    QCOMPARE(selectedColor, tabBar->palette().color(QPalette::Base));
    QVERIFY(selectedColor != hoveredColor);
    QCOMPARE(selectedImage.pixelColor(outerSamplePoint), tabBar->palette().color(QPalette::Window));
}

void DocumentTabBarTests::hoveringCloseButtonHighlightsItsArea() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.addUntitledDocument();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    tabBar->setCurrentIndex(0);
    QWidget* activeCloseButton = tabBar->tabButton(0, QTabBar::RightSide);
    QWidget* closeButton = tabBar->tabButton(1, QTabBar::RightSide);
    QVERIFY(activeCloseButton != nullptr);
    QVERIFY(closeButton != nullptr);
    QCOMPARE(closeButton->objectName(), QStringLiteral("tabCloseButton"));
    QCOMPARE(closeButton->size(), QSize(24, 24));
    QCOMPARE(closeButton->property("notexGlyphHalfExtent").toReal(), 3.0);
    QCOMPARE(closeButton->property("notexGlyphStrokeWidth").toReal(), 1.5);
    QCOMPARE(activeCloseButton->property("notexGlyphColor").value<QColor>(), QColor(30, 30, 30));
    QCOMPARE(closeButton->property("notexGlyphColor").value<QColor>(), QColor(30, 30, 30));
    QCOMPARE(closeButton->property("notexActiveGlyphColor").value<QColor>(), QColor(30, 30, 30));
    QCOMPARE(closeButton->property("notexInactiveGlyphColor").value<QColor>(), QColor(30, 30, 30));
    QCOMPARE(closeButton->property("notexHoverInset").toInt(), 3);
    QCOMPARE(closeButton->property("notexHoverRadius").toReal(), 6.5);
    QCOMPARE(tabBar->property("notexTabHighlightRadius").toReal(), 12.0);
    QCOMPARE(tabBar->property("notexTabHighlightRadius").toReal() -
                 closeButton->property("notexHoverRadius").toReal(),
             5.5);
    QCOMPARE(tabBar->property("notexActiveTabCloseVerticalOffset").toInt(), 0);
    QCOMPARE(tabBar->property("notexInactiveTabCloseVerticalOffset").toInt(), -1);
    QCOMPARE(activeCloseButton->property("notexActiveHoverColor").value<QColor>(),
             QColor(210, 210, 210));
    QCOMPARE(activeCloseButton->property("notexHoverColor").value<QColor>(), QColor(210, 210, 210));
    QVERIFY(activeCloseButton->property("notexActiveTab").toBool());
    QCOMPARE(closeButton->property("notexHoverColor").value<QColor>(),
             QColor(QStringLiteral("#b9b9b9")));
    QVERIFY(!closeButton->property("notexActiveTab").toBool());
    QCOMPARE(tabBar->property("notexTabCloseHighlightRightGap").toInt(), 6);

    for (int index = 0; index < tabBar->count(); ++index) {
        const QWidget* currentCloseButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(currentCloseButton != nullptr);
        const QRect currentTabRect = tabBar->tabRect(index);
        QCOMPARE(currentCloseButton->geometry().top() - currentTabRect.top(),
                 currentTabRect.bottom() - currentCloseButton->geometry().bottom());
    }

    for (int index = 0; index < tabBar->count(); ++index) {
        const QWidget* currentCloseButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(currentCloseButton != nullptr);
        const int tabHighlightInset = tabBar->property("notexTabHighlightHorizontalInset").toInt();
        const int edgeGuard = tabBar->property("notexTabEdgeContentGuard").toInt();
        const QRect tabHighlight = tabBar->tabRect(index).adjusted(
            tabHighlightInset + (index == 0 ? edgeGuard : 0), 5,
            -tabHighlightInset - (index == tabBar->count() - 1 ? edgeGuard : 0), -5);
        const QRect closeHighlight = currentCloseButton->geometry().adjusted(3, 3, -3, -3);
        QCOMPARE(tabHighlight.right() - closeHighlight.right(), 6);
        QCOMPARE(closeHighlight.top() - tabHighlight.top(), 6);
        QCOMPARE(tabHighlight.bottom() - closeHighlight.bottom(), 6);
    }

    const QRect activeCloseRect(activeCloseButton->mapTo(tabBar, QPoint()),
                                activeCloseButton->size());
    const QPointF activeCloseCenter(activeCloseButton->width() / 2.0,
                                    activeCloseButton->height() / 2.0);
    QEnterEvent activeCloseEnter(activeCloseCenter, activeCloseCenter,
                                 activeCloseButton->mapToGlobal(activeCloseCenter.toPoint()));
    QApplication::sendEvent(activeCloseButton, &activeCloseEnter);
    QTRY_VERIFY(activeCloseButton->property("notexHovered").toBool());
    const QImage activeCloseAfterHover = tabBar->grab(activeCloseRect).toImage();
    const qreal activeCloseImageScale = activeCloseAfterHover.devicePixelRatio();
    QCOMPARE(activeCloseAfterHover.pixelColor(activeCloseAfterHover.width() / 2,
                                              qRound(4.0 * activeCloseImageScale)),
             QColor(210, 210, 210));
    QEvent activeCloseLeave(QEvent::Leave);
    QApplication::sendEvent(activeCloseButton, &activeCloseLeave);
    QTRY_VERIFY(!activeCloseButton->property("notexHovered").toBool());

    const QImage closeBeforeHover = closeButton->grab().toImage();
    const QPointF closeCenter(closeButton->width() / 2.0, closeButton->height() / 2.0);
    QEnterEvent closeEnter(closeCenter, closeCenter,
                           closeButton->mapToGlobal(closeCenter.toPoint()));
    QApplication::sendEvent(closeButton, &closeEnter);
    QTRY_VERIFY(closeButton->property("notexHovered").toBool());
    const QImage closeAfterHover = closeButton->grab().toImage();
    QVERIFY(closeAfterHover != closeBeforeHover);
    const qreal closeImageScale = closeAfterHover.devicePixelRatio();
    QCOMPARE(closeAfterHover.pixelColor(closeAfterHover.width() / 2, qRound(4.0 * closeImageScale)),
             QColor(QStringLiteral("#b9b9b9")));
    const QRect inactiveTabRect = tabBar->tabRect(1);
    const QImage tabBarWithHoveredClose = tabBar->grab().toImage();
    QCOMPARE(
        tabBarWithHoveredClose.pixelColor(inactiveTabRect.center().x(), inactiveTabRect.top() + 7),
        tabBar->palette().color(QPalette::Midlight));
    QEvent closeLeave(QEvent::Leave);
    QApplication::sendEvent(closeButton, &closeLeave);

    bool closeRequested = false;
    connect(tabBar, &QTabBar::tabCloseRequested, this,
            [&closeRequested](int) { closeRequested = true; });
    QTest::mouseClick(closeButton, Qt::LeftButton);
    QVERIFY(closeRequested);
}

void DocumentTabBarTests::tabsAnimateCreationAndClosing() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* first = window.addUntitledDocument();
    notex::ui::DocumentView* second = window.addUntitledDocument();
    window.addUntitledDocument();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    auto* dragArea = window.findChild<QWidget*>(QStringLiteral("titleDragArea"));
    QVERIFY(tabBar != nullptr);
    QVERIFY(titleBar != nullptr);
    QVERIFY(newTabButton != nullptr);
    QVERIFY(dragArea != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);
    const QRect stableTabRect(tabBar->mapTo(titleBar, tabBar->tabRect(0).topLeft()),
                              tabBar->tabRect(0).size());
    const QImage stableTabBefore = titleBar->grab(stableTabRect).toImage();

    window.addUntitledDocument();
    QWidget* creationOverlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(creationOverlay != nullptr);
    QCOMPARE(creationOverlay->parentWidget(), titleBar);
    QCOMPARE(creationOverlay->property("transitionKind").toString(), QStringLiteral("insertion"));
    QVERIFY(creationOverlay->property("transitionStartedSynchronously").toBool());
    QCOMPARE(creationOverlay->property("transitionDuration").toInt(), 160);
    QCOMPARE(creationOverlay->property("transitionBackgroundColor").value<QColor>(),
             QColor(QStringLiteral("#e4e4e4")));
    QCOMPARE(creationOverlay->property("survivorBaseOpacity").toReal(), 1.0);
    QCOMPARE(creationOverlay->property("survivorVisualLayerCount").toInt(), 1);
    QCOMPARE(creationOverlay->property("transitionProgress").toDouble(), 0.0);
    QVERIFY(creationOverlay->property("changedTabVisible").toBool());
    QVERIFY(creationOverlay->geometry().contains(newTabButton->geometry()));
    const QList<QToolButton*> scrollButtons =
        tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (const QToolButton* button : scrollButtons) {
        if (button->objectName().startsWith(QStringLiteral("Scroll"))) {
            QVERIFY(!button->isVisible());
        }
    }
    const QPoint overlayBackgroundPoint = dragArea->mapTo(titleBar, dragArea->rect().center());
    QCOMPARE(creationOverlay->grab().toImage().pixelColor(overlayBackgroundPoint),
             QColor(QStringLiteral("#e4e4e4")));
    const QImage stableTabDuring = creationOverlay->grab(stableTabRect).toImage();
    QCOMPARE(stableTabDuring.size(), stableTabBefore.size());
    int comparedDarkPixels = 0;
    int maximumLightening = 0;
    for (int y = 0; y < stableTabBefore.height(); ++y) {
        for (int x = 0; x < stableTabBefore.width(); ++x) {
            const QColor before = stableTabBefore.pixelColor(x, y);
            if (before.alpha() < 192 || before.red() > 96 || before.green() > 96 ||
                before.blue() > 96) {
                continue;
            }
            const QColor during = stableTabDuring.pixelColor(x, y);
            maximumLightening =
                std::max({maximumLightening, during.red() - before.red(),
                          during.green() - before.green(), during.blue() - before.blue()});
            ++comparedDarkPixels;
        }
    }
    QVERIFY(comparedDarkPixels > 10);
    QVERIFY(maximumLightening <= 3);
    QTest::qWait(90);
    QVERIFY(creationOverlay->isVisible());
    QVERIFY(creationOverlay->property("transitionProgress").toDouble() > 0.0);
    QVERIFY(creationOverlay->property("transitionProgress").toDouble() < 1.0);
    QCOMPARE(creationOverlay->grab().toImage().pixelColor(overlayBackgroundPoint),
             QColor(QStringLiteral("#e4e4e4")));
    for (const QToolButton* button : scrollButtons) {
        if (button->objectName().startsWith(QStringLiteral("Scroll"))) {
            QVERIFY(!button->isVisible());
        }
    }
    QTRY_VERIFY_WITH_TIMEOUT(
        window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);

    const int plusBeforeClosing = newTabButton->geometry().left();
    window.removeDocument(second);
    QWidget* closingOverlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(closingOverlay != nullptr);
    QCOMPARE(closingOverlay->property("transitionKind").toString(), QStringLiteral("removal"));
    QCOMPARE(closingOverlay->property("transitionBackgroundColor").value<QColor>(),
             QColor(QStringLiteral("#e4e4e4")));
    QVERIFY(closingOverlay->property("transitionStartedSynchronously").toBool());
    QVERIFY(closingOverlay->property("transitionProgress").toDouble() >= 0.04);
    QVERIFY(closingOverlay->property("changedTabVisible").toBool());
    QCOMPARE(closingOverlay->property("beforePlusX").toInt(), plusBeforeClosing);
    QVERIFY(closingOverlay->property("afterPlusX").toInt() < plusBeforeClosing);
    QVERIFY(closingOverlay->property("survivorMotionCount").toInt() > 0);
    QCOMPARE(closingOverlay->property("animatedLeftTabCount").toInt(), 0);
    QVERIFY(closingOverlay->property("animatedRightToLeftTabCount").toInt() > 0);
    QCOMPARE(closingOverlay->property("animatedLeftToRightTabCount").toInt(), 0);
    QTest::qWait(90);
    QVERIFY(closingOverlay->isVisible());
    QCOMPARE(closingOverlay->grab().toImage().pixelColor(overlayBackgroundPoint),
             QColor(QStringLiteral("#e4e4e4")));
    const int animatedPlusX = closingOverlay->property("animatedPlusX").toInt();
    QVERIFY(animatedPlusX < closingOverlay->property("beforePlusX").toInt());
    QVERIFY(animatedPlusX > closingOverlay->property("afterPlusX").toInt());
    QTRY_VERIFY_WITH_TIMEOUT(
        window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);
    QCOMPARE(window.documentAt(0), first);
}

void DocumentTabBarTests::tabSeparatorsFollowAnimatedTabs() {
    notex::ui::MainWindow window;
    window.resize(1400, 700);
    for (int index = 0; index < 6; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QVERIFY(tabBar != nullptr);
    QVERIFY(titleBar != nullptr);
    tabBar->setCurrentIndex(0);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);

    const int separatorBefore = tabBar->mapTo(titleBar, QPoint(tabBar->tabRect(5).left(), 0)).x();
    window.removeDocument(window.documentAt(2));
    QWidget* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay != nullptr);
    const int separatorAfter = tabBar->mapTo(titleBar, QPoint(tabBar->tabRect(4).left(), 0)).x();
    QVERIFY(separatorAfter < separatorBefore);

    QTRY_VERIFY_WITH_TIMEOUT(overlay->property("transitionProgress").toReal() > 0.1, 500);
    QVERIFY(overlay->isVisible());
    const qreal progress = overlay->property("transitionProgress").toReal();
    QVERIFY(progress < 1.0);
    const qreal animatedSeparator = separatorBefore + (separatorAfter - separatorBefore) * progress;
    const int separatorY = tabBar->mapTo(titleBar, QPoint(0, tabBar->height() / 2)).y();
    const QImage frame = overlay->grab().toImage();
    const QColor separatorColor =
        tabBar->property("notexInactiveTabSeparatorColor").value<QColor>();
    const QColor background = overlay->property("transitionBackgroundColor").value<QColor>();
    const auto colorDistance = [](const QColor& first, const QColor& second) {
        return qAbs(first.red() - second.red()) + qAbs(first.green() - second.green()) +
               qAbs(first.blue() - second.blue());
    };
    bool movingSeparatorVisible = false;
    for (int x = qFloor(animatedSeparator) - 3; x <= qCeil(animatedSeparator) + 4; ++x) {
        const QColor pixel = frame.pixelColor(x, separatorY);
        if (colorDistance(pixel, separatorColor) < colorDistance(pixel, background)) {
            movingSeparatorVisible = true;
            break;
        }
    }
    QVERIFY(movingSeparatorVisible);
    QTRY_VERIFY_WITH_TIMEOUT(
        window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);
}

void DocumentTabBarTests::manyTabsKeepAnimationWorkBounded() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    constexpr int initialTabCount = 120;
    for (int index = 0; index < initialTabCount; ++index) {
        window.addUntitledDocument();
    }

    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(titleBar != nullptr);
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(tabBar->navigationArea().isValid());
    QVERIFY(tabBar->property("notexScrollButtonCacheEnabled").toBool());
    QVERIFY(tabBar->property("notexSizeHintCacheEnabled").toBool());
    QVERIFY(tabBar->property("notexOverflowWidthScanCount").toInt() <= 4);

    (void)static_cast<QWidget*>(tabBar)->sizeHint();
    const int sizeHintRebuildsBeforeRepeatedReads =
        tabBar->property("notexSizeHintRebuildCount").toInt();
    for (int read = 0; read < 10; ++read) {
        (void)static_cast<QWidget*>(tabBar)->sizeHint();
    }
    QCOMPARE(tabBar->property("notexSizeHintRebuildCount").toInt(),
             sizeHintRebuildsBeforeRepeatedReads);

    QElapsedTimer creationTimer;
    creationTimer.start();
    constexpr int rapidlyCreatedTabCount = 12;
    for (int index = 0; index < rapidlyCreatedTabCount; ++index) {
        window.addUntitledDocument();
        QWidget* overlay = titleBar->findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"),
                                                         Qt::FindDirectChildrenOnly);
        QVERIFY(overlay != nullptr);
        QVERIFY(overlay->isVisible());
        QVERIFY(overlay->property("transitionStartedSynchronously").toBool());
        QVERIFY(overlay->property("usesSingleStripPixmapPerState").toBool());
        QVERIFY(!overlay->property("holdsUnusedFullTitleBarPixmap").toBool());
        QCOMPARE(overlay->property("captureOverscanWidth").toInt(), 660);
        QVERIFY(overlay->property("capturedBeforeTabCount").toInt() <= 24);
        QVERIFY(overlay->property("capturedAfterTabCount").toInt() <= 24);
        QCOMPARE(titleBar
                     ->findChildren<QWidget*>(QStringLiteral("tabTransitionOverlay"),
                                              Qt::FindDirectChildrenOnly)
                     .size(),
                 1);
        QCoreApplication::processEvents();
    }
    QVERIFY(tabBar->property("notexSizeHintRebuildCount").toInt() -
                sizeHintRebuildsBeforeRepeatedReads <=
            rapidlyCreatedTabCount + 2);
    QVERIFY2(creationTimer.elapsed() < 3000,
             qPrintable(
                 QStringLiteral("Создание 12 вкладок заняло %1 мс").arg(creationTimer.elapsed())));

    QWidget* lastOverlay = titleBar->findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"),
                                                         Qt::FindDirectChildrenOnly);
    QVERIFY(lastOverlay != nullptr);
    const qreal initialProgress = lastOverlay->property("transitionProgress").toReal();
    QTest::qWait(50);
    QVERIFY(lastOverlay->isVisible());
    QVERIFY(lastOverlay->property("transitionProgress").toReal() > initialProgress);
    QTRY_VERIFY_WITH_TIMEOUT(titleBar->findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"),
                                                           Qt::FindDirectChildrenOnly) == nullptr,
                             1000);

    QToolButton* leftScrollButton = nullptr;
    const QList<QToolButton*> buttons =
        tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolButton* button : buttons) {
        if (button->isVisible() && button->arrowType() == Qt::LeftArrow) {
            leftScrollButton = button;
            break;
        }
    }
    QVERIFY(leftScrollButton != nullptr);
    QVERIFY(leftScrollButton->isEnabled());

    const int startingPosition = tabBar->tabRect(0).x();
    const int tabWidth = tabBar->tabRect(0).width();
    QSignalSpy positions(tabBar, &notex::ui::DocumentTabBar::smoothScrollPositionChanged);
    QSignalSpy scrollFinished(tabBar, &notex::ui::DocumentTabBar::smoothScrollFinished);
    QElapsedTimer scrollTimer;
    scrollTimer.start();
    QTest::mouseClick(leftScrollButton, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(scrollFinished.count(), 1, 1500);
    QVERIFY2(scrollTimer.elapsed() < 1000,
             qPrintable(
                 QStringLiteral("Прокрутка 132 вкладок заняла %1 мс").arg(scrollTimer.elapsed())));
    QVERIFY(positions.count() >= 3);
    int previousPosition = startingPosition;
    for (const QList<QVariant>& arguments : positions) {
        const int position = arguments.constFirst().toInt();
        QVERIFY(position > previousPosition);
        QVERIFY(position - previousPosition < tabWidth / 2);
        previousPosition = position;
    }
}

void DocumentTabBarTests::resizingWindowCancelsTabTransition() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    window.addUntitledDocument();
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    window.addUntitledDocument();
    QWidget* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay != nullptr);
    QVERIFY(overlay->isVisible());

    window.resize(900, 640);
    QCoreApplication::processEvents();
    QTRY_VERIFY_WITH_TIMEOUT(
        window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 500);
}

void DocumentTabBarTests::insertionPreservesRightNeighbor_data() {
    QTest::addColumn<int>("initialCount");
    QTest::newRow("without-overflow") << 3;
    QTest::newRow("first-overflow") << 1;
    QTest::newRow("already-overflowing") << 20;
}

void DocumentTabBarTests::insertionPreservesRightNeighbor() {
    QFETCH(int, initialCount);
    const bool firstOverflow = initialCount == 1;
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < initialCount; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QVERIFY(tabBar);
    QVERIFY(titleBar);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTest::qWait(150);
    int neighborIndex = -1;
    QRect beforeRect;
    bool hadNavigation = false;
    for (int attempt = 0; attempt < 12; ++attempt) {
        neighborIndex = tabBar->count() - 1;
        beforeRect = tabBar->tabRect(neighborIndex);
        hadNavigation = tabBar->navigationArea().isValid();
        window.addUntitledDocument();
        if (!firstOverflow || tabBar->navigationArea().isValid()) {
            break;
        }
        QTRY_VERIFY_WITH_TIMEOUT(
            window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);
    }
    QCOMPARE(hadNavigation, initialCount == 20);
    auto* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay);
    auto* animation = overlay->findChild<QVariantAnimation*>();
    QVERIFY(animation);
    animation->pause();
    QCOMPARE(tabBar->navigationArea().isValid(), initialCount != 3);
    const QRect afterRect = tabBar->tabRect(neighborIndex);
    QVERIFY(afterRect.right() <= beforeRect.right());
    const QPoint origin = tabBar->mapTo(titleBar, QPoint());
    // Живые линии успевают достичь конечной видимости, а снимок остаётся на первом кадре.
    // Так проверяется и задержка линии, которую раньше скрывал слой всей анимации.
    QTest::qWait(150);
    overlay->hide();
    tabBar->setEdgeFadesSuppressed(true);
    const QPixmap referenceStrip = titleBar->grab();
    tabBar->setEdgeFadesSuppressed(false);
    overlay->show();
    const qreal scale = referenceStrip.devicePixelRatio();
    const QRect referenceRect(qRound((origin.x() + afterRect.x()) * scale),
                              qRound((origin.y() + afterRect.y()) * scale),
                              qRound((origin.x() + afterRect.x() + afterRect.width()) * scale) -
                                  qRound((origin.x() + afterRect.x()) * scale),
                              qRound(afterRect.height() * scale));
    const QPixmap reference = referenceStrip.copy(referenceRect);
    const QColor separatorColor =
        tabBar->property("notexInactiveTabSeparatorColor").value<QColor>();
    const QColor background = tabBar->palette().color(QPalette::Window);
    QCOMPARE(tabBar->separatorOpacity(neighborIndex - 1), 1.0);
    QCOMPARE(tabBar->separatorOpacity(neighborIndex), 0.0);
    const QString frameDirectory = qEnvironmentVariable("NOTEX_TAB_FRAME_DIR");
    if (!frameDirectory.isEmpty()) {
        QVERIFY(QDir().mkpath(frameDirectory));
    }

    // Сверяем реальные буквы и крестик во всех фазах движения, а не только конечный кадр.
    for (const int time : {0, 16, 32, 48, 64, 80, 112, 139}) {
        animation->setCurrentTime(time);
        const qreal progress = overlay->property("insertedGeometryProgress").toReal();
        const QRectF target(origin.x() + beforeRect.x() +
                                (afterRect.x() - beforeRect.x()) * progress,
                            origin.y() + afterRect.y(), afterRect.width(), afterRect.height());
        const QImage actual = overlay->grab().toImage();
        if (!frameDirectory.isEmpty()) {
            const QImage visibleFrame = overlay->grab(overlay->mask().boundingRect()).toImage();
            QVERIFY(visibleFrame.save(
                QDir(frameDirectory)
                    .filePath(QStringLiteral("%1-%2.png").arg(initialCount).arg(time))));
        }
        const int separatorY = qRound(target.center().y() * scale);
        // Берём внутренний пиксель: край линии при дробном DPI может быть сглажен.
        const int separatorX = qRound(target.left() * scale);
        // Крайняя линия видна с того же кадра, что и остальные, и следует за соседом.
        QCOMPARE(actual.pixelColor(separatorX, separatorY), separatorColor);
        const int revealLeft = qCeil(overlay->property("insertedRevealLeft").toReal() * scale);
        const int revealRight =
            std::min(qFloor(overlay->property("insertedRevealRight").toReal() * scale),
                     qFloor((origin.x() + (tabBar->navigationArea().isValid()
                                               ? tabBar->navigationArea().left()
                                               : tabBar->width())) *
                            scale));
        for (int x = revealLeft; x < std::min(revealLeft + qFloor(3 * scale), revealRight); ++x) {
            QVERIFY(actual.pixelColor(x, separatorY).lightness() >= background.lightness() - 1);
        }
        QImage expected(actual.size(), QImage::Format_ARGB32_Premultiplied);
        expected.setDevicePixelRatio(scale);
        expected.fill(tabBar->palette().color(QPalette::Window));
        {
            QPainter painter(&expected);
            painter.drawPixmap(
                QPointF(qRound(target.x() * scale) / scale, qRound(target.y() * scale) / scale),
                reference);
        }
        QRect inkArea(qCeil((target.left() + 8) * scale), qCeil((target.top() + 8) * scale),
                      qFloor((target.width() - 16) * scale),
                      qFloor((target.height() - 16) * scale));
        const int fadeWidth = tabBar->property("notexTabEdgeFadeWidth").toInt();
        const int fadeRight = tabBar->navigationArea().isValid()
                                  ? origin.x() + tabBar->navigationArea().left()
                                  : overlay->property("animatedPlusX").toInt();
        inkArea.setLeft(std::max(inkArea.left(), qCeil((origin.x() + fadeWidth) * scale)));
        inkArea.setRight(std::min(inkArea.right(), qCeil((fadeRight - fadeWidth) * scale) - 1));
        int inkPixels = 0;
        int damagedPixels = 0;
        for (int y = inkArea.top(); y <= inkArea.bottom(); ++y) {
            for (int x = inkArea.left(); x <= inkArea.right(); ++x) {
                const QColor referenceColor = expected.pixelColor(x, y);
                if (referenceColor.lightness() >= 120) {
                    continue;
                }
                ++inkPixels;
                damagedPixels +=
                    qAbs(actual.pixelColor(x, y).lightness() - referenceColor.lightness()) > 8 ? 1
                                                                                               : 0;
            }
        }
        QVERIFY(inkPixels > 20);
        QVERIFY2(damagedPixels == 0,
                 qPrintable(QStringLiteral("Кадр %1 мс: повреждено %2 пикселей текста и крестика")
                                .arg(time)
                                .arg(damagedPixels)));
    }
}

void DocumentTabBarTests::insertionUsesGentlePhaseBoundaries_data() {
    QTest::addColumn<int>("initialCount");
    QTest::newRow("without-overflow") << 3;
    QTest::newRow("already-overflowing") << 20;
}

void DocumentTabBarTests::insertionUsesGentlePhaseBoundaries() {
    QFETCH(int, initialCount);
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < initialCount; ++index) {
        window.addUntitledDocument();
    }
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTest::qWait(150);
    window.addUntitledDocument();
    auto* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay);
    auto* animation = overlay->findChild<QVariantAnimation*>();
    QVERIFY(animation);
    animation->pause();
    QCOMPARE(animation->duration(), 160);
    animation->setCurrentTime(0);
    QCOMPARE(overlay->property("insertedGeometryProgress").toReal(), 0.0);
    QCOMPARE(overlay->property("insertedContentOpacity").toReal(), initialCount == 20 ? 1.0 : 0.0);

    qreal previousGeometry = 0.0;
    qreal previousOpacity = initialCount == 20 ? 1.0 : 0.0;
    qreal previousGeometryStep = 0.0;
    qreal previousOpacityStep = 0.0;
    // Проверяем величину скачков и смену скорости, а не название или формулу кривой.
    for (int time = 1; time < animation->duration(); ++time) {
        animation->setCurrentTime(time);
        const qreal geometry = overlay->property("insertedGeometryProgress").toReal();
        const qreal opacity = overlay->property("insertedContentOpacity").toReal();
        const qreal geometryStep = geometry - previousGeometry;
        const qreal opacityStep = opacity - previousOpacity;
        QVERIFY(geometryStep >= 0.0);
        QVERIFY(opacityStep >= 0.0);
        QVERIFY(geometryStep < 0.025);
        QVERIFY(opacityStep < 0.025);
        QVERIFY(qAbs(geometryStep - previousGeometryStep) < 0.002);
        QVERIFY(qAbs(opacityStep - previousOpacityStep) < 0.002);
        QCOMPARE(opacity, initialCount == 20 ? 1.0 : geometry);
        if (time == 16) {
            QVERIFY(geometry > 0.0);
            QVERIFY(geometry < 0.2);
        }
        previousGeometry = geometry;
        previousOpacity = opacity;
        previousGeometryStep = geometryStep;
        previousOpacityStep = opacityStep;
    }
    QVERIFY(previousGeometry > 0.999);
    QVERIFY(1.0 - previousOpacity < 0.002);
}

void DocumentTabBarTests::rapidInsertionContinuesVisiblePositions() {
    for (const int initialCount : {3, 20}) {
        notex::ui::MainWindow window;
        window.resize(1000, 700);
        for (int index = 0; index < initialCount; ++index) {
            window.addUntitledDocument();
        }
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
        window.addUntitledDocument();
        for (int insertion = 0; insertion < 4; ++insertion) {
            auto* before = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
            QVERIFY(before);
            auto* animation = before->findChild<QVariantAnimation*>();
            QVERIFY(animation);
            animation->pause();
            animation->setCurrentTime(50);
            const qreal visibleRight = before->property("insertedRevealRight").toReal();
            window.addUntitledDocument();
            auto* after = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
            QVERIFY(after);
            QVERIFY(after->property("resumesVisibleGeometry").toBool());
            QVERIFY(qAbs(after->property("beforeTrailingTabRight").toReal() - visibleRight) <= 0.5);
            QCOMPARE(after->property("insertedVisualLayerCount").toInt(), 1);
            QVERIFY(after->property("insertedRevealLeft").toReal() >= visibleRight - 0.5);
            QCOMPARE(window.findChildren<QWidget*>(QStringLiteral("tabTransitionOverlay")).size(),
                     1);
        }
    }
}

void DocumentTabBarTests::userTabCreationHasMinimumInterval() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* action = window.findChild<QAction*>(QStringLiteral("newAction"));
    auto* button = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    QVERIFY(action);
    QVERIFY(button);
    QSignalSpy requests(&window, &notex::ui::MainWindow::newRequested);
    action->trigger();
    button->click();
    action->trigger();
    QCOMPARE(requests.count(), 1);
    QTest::qWait(60);
    button->click();
    action->trigger();
    QCOMPARE(requests.count(), 2);
}

void DocumentTabBarTests::overflowingCreationWaitsForAnimation() {
    for (const int initialCount : {1, 20}) {
        notex::ui::MainWindow window;
        window.resize(1000, 700);
        for (int index = 0; index < initialCount; ++index) {
            window.addUntitledDocument();
        }
        auto* titleBar = window.findChild<notex::ui::TitleBar*>();
        auto* action = window.findChild<QAction*>(QStringLiteral("newAction"));
        auto* button = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
        QVERIFY(titleBar);
        QVERIFY(action);
        QVERIFY(button);
        connect(&window, &notex::ui::MainWindow::newRequested, &window,
                [&window] { window.addUntitledDocument(); });
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        // Проверяем и первое переполнение, и уже переполненную панель.
        do {
            window.addUntitledDocument();
            QVERIFY(window.documentCount() < 32);
        } while (!titleBar->tabBar()->navigationArea().isValid());

        QPointer<QWidget> overlay =
            window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
        QVERIFY(overlay);
        auto* animation = overlay->findChild<QVariantAnimation*>();
        QVERIFY(animation);
        animation->pause();
        animation->setCurrentTime(80);
        QTest::qWait(70); // Обычный интервал 50 мс уже прошёл, но анимация ещё не закончена.
        const int count = window.documentCount();
        const QRect coveredArea = overlay->mask().boundingRect();
        const QImage frame = overlay->grab(coveredArea).toImage();
        QVERIFY(titleBar->isOverflowingInsertionActive());
        button->click();
        action->trigger();
        QTest::keyClick(window.activeDocument()->editor(), Qt::Key_T, Qt::ControlModifier);
        QCOMPARE(window.documentCount(), count);
        QCOMPARE(window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")),
                 overlay.data());
        QCOMPARE(overlay->grab(coveredArea).toImage(), frame);

        animation->setCurrentTime(animation->duration() - 1);
        action->trigger();
        QCOMPARE(window.documentCount(), count);
        animation->setCurrentTime(animation->duration());
        QTRY_VERIFY(overlay.isNull());
        QVERIFY(!titleBar->isOverflowingInsertionActive());
        action->trigger();
        QCOMPARE(window.documentCount(), count + 1);
    }
}

void DocumentTabBarTests::tabTransitionCoversLivePainting() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QVERIFY(titleBar);
    auto* tabBar = titleBar->tabBar();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTest::qWait(150);
    const QRect tabArea(tabBar->mapTo(titleBar, QPoint()), tabBar->size());
    const auto visibleTabImage = [&] {
        const QImage image = titleBar->grab().toImage();
        const qreal scale = image.devicePixelRatio();
        // Сначала общий кадр: дробная DPI-фаза должна совпадать с видимой панелью.
        const int left = qRound(tabArea.left() * scale);
        const int right = qRound((tabArea.right() + 1) * scale);
        return image.copy(QRect(left, 0, right - left, qRound(tabArea.height() * scale)));
    };
    const QImage before = visibleTabImage();
    titleBar->prepareTabTransition();
    auto* cover = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(cover);
    QVERIFY(cover->isVisible());
    QVERIFY(cover->testAttribute(Qt::WA_OpaquePaintEvent));
    QVERIFY(cover->mask().contains(tabArea));
    tabBar->setTabText(tabBar->count() - 1, QStringLiteral("Изменённая подпись"));
    tabBar->repaint();
    QCOMPARE(visibleTabImage(), before);

    window.addUntitledDocument();
    cover = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(cover);
    auto* animation = cover->findChild<QVariantAnimation*>();
    QVERIFY(animation);
    animation->pause();
    auto* closeButton = tabBar->tabButton(tabBar->currentIndex(), QTabBar::RightSide);
    QVERIFY(closeButton);
    PaintRegionRecorder liveTabPaints;
    PaintRegionRecorder liveButtonPaints;
    tabBar->installEventFilter(&liveTabPaints);
    closeButton->installEventFilter(&liveButtonPaints);
    tabBar->repaint();
    closeButton->repaint();
    QCoreApplication::processEvents();
    QCOMPARE(liveTabPaints.paintCount(), 0);
    QCOMPARE(liveButtonPaints.paintCount(), 0);
    QVERIFY(cover->isVisible());
    QCOMPARE(window.findChildren<QWidget*>(QStringLiteral("tabTransitionOverlay")).size(), 1);
}

void DocumentTabBarTests::insertionFinishesWithMatchingPixels_data() {
    QTest::addColumn<int>("initialCount");
    QTest::addColumn<int>("activeIndex");
    QTest::newRow("without-overflow") << 3 << 2;
    QTest::newRow("at-right-edge") << 20 << 19;
    QTest::newRow("from-start") << 20 << 0;
    QTest::newRow("from-middle") << 20 << 10;
}

void DocumentTabBarTests::insertionFinishesWithMatchingPixels() {
    QFETCH(int, initialCount);
    QFETCH(int, activeIndex);
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < initialCount; ++index) {
        window.addDocument({}, QStringLiteral("Документ %1").arg(index + 1), {},
                           notex::core::TextEncoding::Utf8, notex::core::LineEnding::Crlf);
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QVERIFY(tabBar);
    QVERIFY(titleBar);
    tabBar->setCurrentIndex(activeIndex);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QTest::qWait(150);

    window.addUntitledDocument();
    auto* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay);
    auto* animation = overlay->findChild<QVariantAnimation*>();
    QVERIFY(animation);
    animation->pause();
    animation->setCurrentTime(animation->duration() - 1);
    const QImage actual = overlay->grab().toImage();
    overlay->hide();
    const QImage expected = titleBar->grab().toImage();
    QCOMPARE(actual.size(), expected.size());
    const qreal scale = expected.devicePixelRatio();
    const QPoint origin = tabBar->mapTo(titleBar, QPoint());
    const QRect tabBarArea(qRound(origin.x() * scale), qRound(origin.y() * scale),
                           qRound(tabBar->width() * scale), qRound(tabBar->height() * scale));
    int changedInkPixels = 0;
    for (int y = tabBarArea.top(); y <= tabBarArea.bottom(); ++y) {
        for (int x = tabBarArea.left(); x <= tabBarArea.right(); ++x) {
            const QColor reference = expected.pixelColor(x, y);
            const QColor animated = actual.pixelColor(x, y);
            if (reference.lightness() < 120 || animated.lightness() < 120) {
                changedInkPixels += qAbs(reference.lightness() - animated.lightness()) > 4 ? 1 : 0;
            }
        }
    }
    const QString frameDirectory = qEnvironmentVariable("NOTEX_TAB_FRAME_DIR");
    if (!frameDirectory.isEmpty() && changedInkPixels != 0) {
        QDir directory(frameDirectory);
        QVERIFY(directory.mkpath(QStringLiteral(".")));
        QVERIFY(
            actual.copy(tabBarArea).save(directory.filePath(QStringLiteral("finish-actual.png"))));
        QVERIFY(expected.copy(tabBarArea)
                    .save(directory.filePath(QStringLiteral("finish-expected.png"))));
    }
    QVERIFY2(
        changedInkPixels == 0,
        qPrintable(QStringLiteral("При завершении анимации меняется %1 пикселей текста и кнопок")
                       .arg(changedInkPixels)));
}

void DocumentTabBarTests::firstOverflowingInsertionKeepsControlsStable() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    window.addUntitledDocument();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    QVERIFY(tabBar != nullptr);
    QVERIFY(titleBar != nullptr);
    QVERIFY(newTabButton != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());

    QWidget* overflowOverlay = nullptr;
    for (int attempt = 0; attempt < 12 && !overflowOverlay; ++attempt) {
        QTRY_VERIFY_WITH_TIMEOUT(
            window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);
        QVERIFY(!tabBar->navigationArea().isValid());
        window.addUntitledDocument();
        QWidget* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
        QVERIFY(overlay != nullptr);
        if (tabBar->navigationArea().isValid()) {
            overflowOverlay = overlay;
        }
    }
    QVERIFY(overflowOverlay != nullptr);
    QVERIFY(overflowOverlay->property("navigationLayoutChanged").toBool());
    QVERIFY(overflowOverlay->property("persistentControlsUseFullOpacity").toBool());
    QVERIFY(overflowOverlay->property("persistentControlsFixed").toBool());
    QVERIFY(overflowOverlay->property("usesFinalTabViewport").toBool());
    QVERIFY(!overflowOverlay->property("insertedContentWaitsForGeometry").toBool());
    QCOMPARE(overflowOverlay->property("insertedContentOpacity").toReal(), 1.0);
    QCOMPARE(overflowOverlay->property("persistentControlLayerCount").toInt(), 1);
    QCOMPARE(overflowOverlay->property("navigationDividerLayerCount").toInt(), 0);
    QCOMPARE(overflowOverlay->property("tabEdgeFadeLayerCount").toInt(), 2);
    QCOMPARE(overflowOverlay->property("tabEdgeFadeWidth").toInt(), 2);
    QCOMPARE(overflowOverlay->property("tabEdgeFadeInset").toInt(), 5);
    QCOMPARE(overflowOverlay->property("leftTabEdgeFadeVisible").toBool(),
             tabBar->property("notexLeftTabEdgeFadeVisible").toBool());
    QCOMPARE(overflowOverlay->property("rightTabEdgeFadeVisible").toBool(),
             tabBar->property("notexRightTabEdgeFadeVisible").toBool());

    const QRect navigationRect = tabBar->navigationArea();
    QVERIFY(navigationRect.isValid());
    const QRect navigationRectInTitleBar(tabBar->mapTo(titleBar, navigationRect.topLeft()),
                                         navigationRect.size());
    const QImage expectedNavigation =
        tabBar->grab(navigationRect).toImage().convertToFormat(QImage::Format_RGB32);
    const QRect plusRect = newTabButton->geometry();
    const QImage expectedPlus =
        newTabButton->grab().toImage().convertToFormat(QImage::Format_RGB32);
    const auto verifyPersistentControls = [&] {
        const QImage overlayFrame = overflowOverlay->grab().toImage();
        QCOMPARE(overlayFrame.copy(navigationRectInTitleBar), expectedNavigation);
        QCOMPARE(overlayFrame.copy(plusRect), expectedPlus);
        QCOMPARE(overlayFrame.pixelColor(navigationRectInTitleBar.left(),
                                         navigationRectInTitleBar.center().y()),
                 titleBar->colorScheme().panelBackground);
        QCOMPARE(overflowOverlay->property("animatedPlusX").toInt(), plusRect.x());
    };
    verifyPersistentControls();
    QTest::qWait(55);
    QVERIFY(overflowOverlay->isVisible());
    verifyPersistentControls();
    QTRY_VERIFY_WITH_TIMEOUT(
        window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);
}

void DocumentTabBarTests::overflowingInsertionKeepsNewTabVisible() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QVERIFY(tabBar != nullptr);
    QVERIFY(titleBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    window.addUntitledDocument();
    QWidget* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay != nullptr);
    QTRY_COMPARE(overlay->property("transitionKind").toString(), QStringLiteral("insertion"));
    auto* animation = overlay->findChild<QVariantAnimation*>();
    QVERIFY(animation);
    animation->pause();
    QCOMPARE(tabBar->currentIndex(), tabBar->count() - 1);
    QVERIFY(overlay->property("changedTabVisible").toBool());
    QVERIFY(overlay->property("survivorMotionCount").toInt() > 0);
    QWidget* insertedCloseButton = tabBar->tabButton(tabBar->currentIndex(), QTabBar::RightSide);
    QVERIFY(insertedCloseButton != nullptr);
    QVERIFY(insertedCloseButton->isVisible());

    QRect scrollButtonArea;
    const QList<QToolButton*> buttons =
        tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (const QToolButton* button : buttons) {
        if (button->isVisible() && button->objectName().startsWith(QStringLiteral("Scroll"))) {
            scrollButtonArea = scrollButtonArea.united(button->geometry());
        }
    }
    QVERIFY(scrollButtonArea.isValid());
    const QRect insertedTabRect = tabBar->tabRect(tabBar->currentIndex());
    QVERIFY(insertedTabRect.intersects(tabBar->rect()));
    QVERIFY(!insertedTabRect.intersects(scrollButtonArea));

    const QPoint tabBarOrigin = tabBar->mapTo(titleBar, QPoint());
    const int expectedRevealRight =
        tabBarOrigin.x() + insertedTabRect.x() + insertedTabRect.width();
    QVERIFY(overlay->property("insertedRevealRight").toInt() > expectedRevealRight);
    QVERIFY(overlay->property("insertedRevealLeft").toInt() >
            tabBarOrigin.x() + insertedTabRect.left());
    QVERIFY(!overlay->property("insertedContentWaitsForGeometry").toBool());
    QCOMPARE(overlay->property("insertedContentOpacity").toReal(), 1.0);
    QVERIFY(overlay->property("insertedRevealLeft").toReal() >=
            tabBarOrigin.x() + tabBar->navigationArea().left());

    const QRect navigationArea = tabBar->navigationArea();
    const QPoint navigationBoundaryPoint =
        tabBar->mapTo(titleBar, QPoint(navigationArea.left(), navigationArea.center().y()));
    const qreal scale = overlay->devicePixelRatioF();
    const QPoint navigationBoundaryPixel(qRound(navigationBoundaryPoint.x() * scale),
                                         qRound(navigationBoundaryPoint.y() * scale));
    QCOMPARE(overlay->grab().toImage().pixelColor(navigationBoundaryPixel),
             titleBar->colorScheme().panelBackground);

    animation->setCurrentTime(45);
    QVERIFY(overlay->isVisible());
    QVERIFY(overlay->property("transitionProgress").toDouble() > 0.0);
    QVERIFY(overlay->property("transitionProgress").toDouble() < 1.0);
    QVERIFY(overlay->property("insertedRevealRight").toInt() > expectedRevealRight);
    QCOMPARE(overlay->grab().toImage().pixelColor(navigationBoundaryPixel),
             titleBar->colorScheme().panelBackground);

    const QRect closeRect(insertedCloseButton->mapTo(titleBar, QPoint()),
                          insertedCloseButton->size());
    animation->setCurrentTime(animation->duration() - 1);
    QVERIFY(overlay->property("insertedContentOpacity").toReal() > 0.5);
    const QImage contentFrame = overlay->grab().toImage();
    int visibleCloseInkPixels = 0;
    for (int y = qCeil(closeRect.top() * scale); y < qFloor((closeRect.bottom() + 1) * scale);
         ++y) {
        for (int x = qCeil(closeRect.left() * scale); x < qFloor((closeRect.right() + 1) * scale);
             ++x) {
            if (contentFrame.pixelColor(x, y).lightness() < 160) {
                ++visibleCloseInkPixels;
            }
        }
    }
    QVERIFY(visibleCloseInkPixels >= 4);
    animation->resume();
    QTRY_VERIFY_WITH_TIMEOUT(
        window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);
}

void DocumentTabBarTests::overflowingRemovalKeepsAnimationContinuous() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QToolButton* leftScrollButton = nullptr;
    const QList<QToolButton*> buttons =
        tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolButton* button : buttons) {
        if (button->isVisible() && button->arrowType() == Qt::LeftArrow) {
            leftScrollButton = button;
            break;
        }
    }
    QVERIFY(leftScrollButton != nullptr);
    QSignalSpy scrollFinished(tabBar, &notex::ui::DocumentTabBar::smoothScrollFinished);
    QTest::mouseClick(leftScrollButton, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(scrollFinished.count(), 1, 1500);
    QTRY_VERIFY(leftScrollButton->isEnabled());

    const QRect viewport(0, 0, tabBar->navigationArea().left(), tabBar->height());
    int removedIndex = -1;
    for (int index = tabBar->count() - 2; index >= 0; --index) {
        if (viewport.contains(tabBar->tabRect(index).center()) &&
            tabBar->tabRect(index + 1).intersects(viewport)) {
            removedIndex = index;
            break;
        }
    }
    QVERIFY(removedIndex >= 0);

    notex::ui::DocumentView* expectedActiveDocument = window.documentAt(removedIndex + 1);
    window.removeDocument(window.documentAt(removedIndex));
    QCOMPARE(window.activeDocument(), expectedActiveDocument);
    QWidget* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay != nullptr);
    QCOMPARE(overlay->property("transitionKind").toString(), QStringLiteral("removal"));
    QVERIFY(overlay->property("changedTabVisible").toBool());
    QCOMPARE(overlay->property("unmatchedAfterTabCount").toInt(), 0);
    QVERIFY(overlay->property("animatedRightToLeftTabCount").toInt() > 0);
    QCOMPARE(overlay->property("animatedLeftToRightTabCount").toInt(), 0);

    QTest::qWait(70);
    QVERIFY(overlay->isVisible());
    const qreal progress = overlay->property("transitionProgress").toReal();
    QVERIFY(progress > 0.04);
    QVERIFY(progress < 1.0);
    QTRY_VERIFY_WITH_TIMEOUT(
        window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);
}

void DocumentTabBarTests::rightEdgeClosingSelectsReplacementAndAnimates() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
        window.setDisplayName(QStringLiteral("Документ %1").arg(index + 1));
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QToolButton* rightScrollButton = nullptr;
    const QList<QToolButton*> buttons =
        tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolButton* button : buttons) {
        if (button->isVisible() && button->arrowType() == Qt::RightArrow) {
            rightScrollButton = button;
            break;
        }
    }
    QVERIFY(rightScrollButton != nullptr);
    QVERIFY(!rightScrollButton->isEnabled());

    const auto closeAndVerify = [&window, tabBar](const int removedIndex) {
        const QRect removedRect = tabBar->tabRect(removedIndex);
        QVERIFY(removedRect.intersects(tabBar->rect()));
        window.removeDocument(window.documentAt(removedIndex));

        int replacementIndex = -1;
        int largestOverlap = 0;
        for (int index = 0; index < tabBar->count(); ++index) {
            const int overlap = tabBar->tabRect(index).intersected(removedRect).width();
            if (overlap > largestOverlap) {
                largestOverlap = overlap;
                replacementIndex = index;
            }
        }
        QVERIFY(replacementIndex >= 0);
        QCOMPARE(window.activeDocument(), window.documentAt(replacementIndex));

        QWidget* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
        QVERIFY(overlay != nullptr);
        QCOMPARE(overlay->property("transitionKind").toString(), QStringLiteral("removal"));
        QVERIFY(overlay->property("changedTabVisible").toBool());
        QVERIFY(overlay->property("changedTabPixmapAvailable").toBool());
        QVERIFY(overlay->property("animatedLeftToRightTabCount").toInt() > 0);
        QCOMPARE(overlay->property("animatedRightToLeftTabCount").toInt(), 0);
        const QRect coveredArea = overlay->mask().boundingRect();
        const QImage firstFrame = overlay->grab(coveredArea).toImage();
        QTRY_VERIFY_WITH_TIMEOUT(overlay->grab(coveredArea).toImage() != firstFrame, 500);
        QVERIFY(overlay->isVisible());
        const qreal progress = overlay->property("transitionProgress").toReal();
        QVERIFY(progress > 0.04);
        QVERIFY(progress < 1.0);
        QTRY_VERIFY_WITH_TIMEOUT(
            window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);
    };

    const int firstRemovedIndex = tabBar->count() - 3;
    window.activateDocument(firstRemovedIndex);
    QVERIFY(!rightScrollButton->isEnabled());
    closeAndVerify(firstRemovedIndex);
    QVERIFY(!rightScrollButton->isEnabled());
    closeAndVerify(tabBar->count() - 1);
}

void DocumentTabBarTests::closingTabsSynchronizeSeparators_data() {
    QTest::addColumn<bool>("overflow");
    QTest::newRow("left-to-right-overflow") << true;
    QTest::newRow("right-to-left-no-overflow") << false;
}

void DocumentTabBarTests::closingTabsSynchronizeSeparators() {
    QFETCH(bool, overflow);
    notex::ui::MainWindow window;
    window.resize(overflow ? 1000 : 1400, 700);
    const int count = overflow ? 20 : 4;
    for (int index = 0; index < count; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    QVERIFY(tabBar != nullptr);
    QVERIFY(titleBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    const int removedIndex = count - 3;
    window.activateDocument(removedIndex);
    QCOMPARE(tabBar->navigationArea().isValid(), overflow);
    QTRY_VERIFY(!tabBar->property("notexSeparatorFadeActive").toBool());
    // Справа налево исчезает крайняя линия; слева направо — линия у новой активной вкладки.
    const int trackedIndex = overflow ? removedIndex - 1 : count - 1;
    auto* trackedDocument = window.documentAt(trackedIndex);
    const QPoint origin = tabBar->mapTo(titleBar, QPoint());
    const QRect before = tabBar->tabRect(trackedIndex).translated(origin);
    QCOMPARE(tabBar->separatorOpacity(trackedIndex - 1), 1.0);
    const qreal scale = titleBar->devicePixelRatioF();
    const auto captureLiveTabs = [titleBar, tabBar, origin, scale] {
        QPixmap snapshot(titleBar->size() * scale);
        snapshot.setDevicePixelRatio(scale);
        snapshot.fill(tabBar->palette().color(QPalette::Window));
        QPainter painter(&snapshot);
        tabBar->render(&painter, origin);
        painter.end();
        return snapshot.toImage().convertToFormat(QImage::Format_RGB32);
    };
    const QImage beforeFrame = captureLiveTabs();
    connect(&window, &notex::ui::MainWindow::documentCloseRequested, &window,
            [&window](notex::ui::DocumentView* document) { window.removeDocument(document); });
    QTest::keyClick(&window, Qt::Key_W, Qt::ControlModifier);
    QCOMPARE(tabBar->count(), count - 1);
    QWidget* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay != nullptr);
    auto* animation = overlay->findChild<QVariantAnimation*>();
    QVERIFY(animation != nullptr);
    animation->pause();
    const int afterIndex = overflow ? trackedIndex : trackedIndex - 1;
    QCOMPARE(window.documentAt(afterIndex), trackedDocument);
    const QRect after = tabBar->tabRect(afterIndex).translated(origin);
    QVERIFY(overflow ? after.left() > before.left() : after.left() < before.left());
    QCOMPARE(tabBar->separatorOpacity(afterIndex - 1), 0.0);
    QVERIFY(!tabBar->property("notexSeparatorFadeActive").toBool());
    const QImage finalFrame = captureLiveTabs();
    const int sourceX = qRound(after.left() * scale);
    const int y = qRound((origin.y() + tabBar->height() / 2.0) * scale);
    const QColor background = tabBar->palette().color(QPalette::Window);
    const QColor initialLine = beforeFrame.pixelColor(qRound(before.left() * scale), y);
    QVERIFY(initialLine.lightness() < background.lightness() - 15);
    for (const int time : {0, 28, 70, 112, 139}) {
        animation->setCurrentTime(time);
        const qreal progress = overlay->property("transitionProgress").toReal();
        const int targetX =
            qRound((before.left() + (after.left() - before.left()) * progress) * scale);
        const QImage frame = overlay->grab().toImage().convertToFormat(QImage::Format_RGB32);
        // Буквы и крестик должны переноситься на ровно то же число физических пикселей,
        // что и линия, без растяжения и отдельной скорости.
        const int inset = qCeil(8 * scale);
        const QSize contentSize(qFloor((after.width() - 16) * scale),
                                qFloor((after.height() - 4) * scale));
        const int top = qRound((after.top() + 2) * scale);
        QCOMPARE(frame.copy(QRect(QPoint(targetX + inset, top), contentSize)),
                 finalFrame.copy(QRect(QPoint(sourceX + inset, top), contentSize)));
        const int sourceLineLeft = qFloor((before.left() - 1.0) * scale);
        const int lineWidth = qCeil((before.left() + 1.0) * scale) - sourceLineLeft;
        const int targetLineLeft = sourceLineLeft + targetX - qRound(before.left() * scale);
        for (int offset = 0; offset < lineWidth; ++offset) {
            const QColor sourceLine = beforeFrame.pixelColor(sourceLineLeft + offset, y);
            const QColor line = frame.pixelColor(targetLineLeft + offset, y);
            const int expectedLightness =
                qRound(background.lightness() +
                       (sourceLine.lightness() - background.lightness()) * (1.0 - progress));
            QVERIFY2(qAbs(line.lightness() - expectedLightness) <= 3,
                     qPrintable(QStringLiteral("Кадр %1 мс, пиксель %2: линия %3, ожидалось %4")
                                    .arg(time)
                                    .arg(offset)
                                    .arg(line.lightness())
                                    .arg(expectedLightness)));
        }
    }
    animation->setCurrentTime(animation->duration());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr);
    const QImage finishedFrame = captureLiveTabs();
    QCOMPARE(finishedFrame, finalFrame);
    for (int index = 0; index + 1 < tabBar->count(); ++index) {
        const bool adjacentToActive =
            index == tabBar->currentIndex() || index + 1 == tabBar->currentIndex();
        QCOMPARE(tabBar->separatorOpacity(index), adjacentToActive ? 0.0 : 1.0);
    }
}

void DocumentTabBarTests::closingTabsClearStationaryHover_data() {
    QTest::addColumn<bool>("overCloseButton");
    QTest::addColumn<bool>("waitForHover");
    QTest::newRow("tab") << false << true;
    QTest::newRow("close-button") << true << true;
    QTest::newRow("pending-hover") << false << false;
}

void DocumentTabBarTests::closingTabsClearStationaryHover() {
    QFETCH(bool, overCloseButton);
    QFETCH(bool, waitForHover);
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateDocument(tabBar->count() - 3);
    auto* closeButton = tabBar->tabButton(tabBar->currentIndex(), QTabBar::RightSide);
    QVERIFY(closeButton != nullptr);
    const QPoint position = overCloseButton ? closeButton->geometry().center()
                                            : pointInsideTab(tabBar, tabBar->currentIndex());
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    if (overCloseButton) {
        QTest::mouseMove(closeButton, closeButton->rect().center());
    } else {
        QTest::mouseMove(tabBar, position);
    }
    if (waitForHover) {
        QTRY_VERIFY(overCloseButton ? closeButton->property("notexHovered").toBool()
                                    : tabBar->property("notexPointerHoveredTabIndex").toInt() ==
                                          tabBar->currentIndex());
    }
    const QPoint stationaryCursor = QCursor::pos();
    connect(&window, &notex::ui::MainWindow::documentCloseRequested, &window,
            [&window](notex::ui::DocumentView* document) { window.removeDocument(document); });
    for (int closed = 0; closed < 4; ++closed) {
        QTest::keyClick(&window, Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(tabBar->count(), 19 - closed);
        QCOMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);
        QWidget* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
        QVERIFY(overlay != nullptr);
        QVERIFY(overlay->property("animatedLeftToRightTabCount").toInt() > 0);
        // Qt может прислать наведение при перемещении дочерних кнопок без движения мыши.
        const QPoint localPosition = tabBar->mapFromGlobal(stationaryCursor);
        QHoverEvent hover(QEvent::HoverMove, localPosition, stationaryCursor, localPosition);
        QCoreApplication::sendEvent(tabBar, &hover);
        for (int index = 0; index < tabBar->count(); ++index) {
            QWidget* button = tabBar->tabButton(index, QTabBar::RightSide);
            if (button->geometry().contains(localPosition)) {
                const QPoint local = button->mapFromGlobal(stationaryCursor);
                QEnterEvent enter(local, button->mapTo(&window, local), stationaryCursor);
                QCoreApplication::sendEvent(button, &enter);
            }
        }
        QTRY_VERIFY_WITH_TIMEOUT(
            window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")) == nullptr, 1000);
        QTest::qWait(30);
        QCOMPARE(QCursor::pos(), stationaryCursor);
        QCOMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), -1);
        for (int index = 0; index < tabBar->count(); ++index) {
            QVERIFY(
                !tabBar->tabButton(index, QTabBar::RightSide)->property("notexHovered").toBool());
        }
    }
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QPoint renewedHoverPosition = pointInsideTab(tabBar, tabBar->currentIndex());
    if (tabBar->mapToGlobal(renewedHoverPosition) == stationaryCursor) {
        renewedHoverPosition.rx() += 8;
    }
    QCOMPARE(tabBar->tabAt(renewedHoverPosition), tabBar->currentIndex());
    QTest::mouseMove(tabBar, renewedHoverPosition);
    QTRY_COMPARE(tabBar->property("notexPointerHoveredTabIndex").toInt(), tabBar->currentIndex());
}

void DocumentTabBarTests::closingManyTabsRestoresCloseButtons() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 20; ++index) {
        window.addUntitledDocument();
    }
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    connect(tabBar, &QTabBar::tabCloseRequested, &window,
            [&window](const int index) { window.removeDocument(window.documentAt(index)); });
    while (tabBar->count() > 3) {
        const int countBeforeClosing = tabBar->count();
        QWidget* closeButton = tabBar->tabButton(tabBar->currentIndex(), QTabBar::RightSide);
        QVERIFY(closeButton != nullptr);
        QVERIFY(closeButton->isVisible());
        QTest::mouseClick(closeButton, Qt::LeftButton);
        QTRY_COMPARE(tabBar->count(), countBeforeClosing - 1);
    }

    QTRY_VERIFY_WITH_TIMEOUT(!tabBar->navigationArea().isValid(), 1000);
    for (int index = 0; index < tabBar->count(); ++index) {
        QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(closeButton != nullptr);
        QTRY_VERIFY(closeButton->isVisible());
        QVERIFY(tabBar->tabRect(index).contains(closeButton->geometry()));
    }
}

void DocumentTabBarTests::draggingCancelsRunningTabAnimation() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    window.addUntitledDocument();
    QWidget* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay != nullptr);
    QVERIFY(overlay->isVisible());

    const QPoint start = pointInsideTab(tabBar, tabBar->currentIndex());
    QVERIFY(!start.isNull());
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, start);
    QVERIFY(!overlay->isVisible());
    QTest::mouseMove(tabBar, start - QPoint(40, 0), 50);
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, start - QPoint(40, 0));
    QCoreApplication::processEvents();

    for (int index = 0; index < tabBar->count(); ++index) {
        const QWidget* closeButton = tabBar->tabButton(index, QTabBar::RightSide);
        QVERIFY(closeButton != nullptr);
        QVERIFY(tabBar->tabRect(index).contains(closeButton->geometry()));
    }
}

void DocumentTabBarTests::tabShortcutsSelectAndRequestDocuments() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* first = window.addUntitledDocument();
    notex::ui::DocumentView* second = window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QTest::keyClick(&window, Qt::Key_Tab, Qt::ControlModifier);
    QCOMPARE(window.activeDocument(), first);
    QTest::keyClick(&window, Qt::Key_Tab, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(window.activeDocument(), second);

    bool newRequested = false;
    bool closeRequested = false;
    connect(&window, &notex::ui::MainWindow::newRequested, this,
            [&newRequested] { newRequested = true; });
    connect(&window, &notex::ui::MainWindow::documentCloseRequested, this,
            [&closeRequested](notex::ui::DocumentView*) { closeRequested = true; });
    QTest::keyClick(&window, Qt::Key_T, Qt::ControlModifier);
    QTest::keyClick(&window, Qt::Key_W, Qt::ControlModifier);

    QVERIFY(newRequested);
    QVERIFY(closeRequested);
}

void DocumentTabBarTests::middleClickRequestsTabClose() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    bool closeRequested = false;
    connect(&window, &notex::ui::MainWindow::documentCloseRequested, this,
            [&closeRequested](notex::ui::DocumentView*) { closeRequested = true; });

    const QPoint tabPoint = pointInsideTab(tabBar, 0);
    QVERIFY(!tabPoint.isNull());
    QTest::mouseClick(tabBar, Qt::MiddleButton, Qt::NoModifier, tabPoint);
    QVERIFY(closeRequested);
}

void DocumentTabBarTests::draggingRespectsPinnedBoundary() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* pinned = window.addUntitledDocument();
    notex::ui::DocumentView* firstNormal = window.addUntitledDocument();
    notex::ui::DocumentView* secondNormal = window.addUntitledDocument();
    window.setDocumentPinned(pinned, true);
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    dragTab(tabBar, 2, 1);
    QCOMPARE(window.documentAt(0), pinned);
    QCOMPARE(window.documentAt(1), secondNormal);
    QCOMPARE(window.documentAt(2), firstNormal);

    dragTab(tabBar, 2, 0);
    QCOMPARE(window.documentAt(0), pinned);
    QVERIFY(window.documentAt(0)->isPinned());
    QCOMPARE(window.documentAt(1), firstNormal);
    QCOMPARE(window.documentAt(2), secondNormal);
}

QTEST_MAIN(DocumentTabBarTests)

#include "document_tab_bar_tests.moc"
