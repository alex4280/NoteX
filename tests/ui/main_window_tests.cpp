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
#include "ui/document_printing.h"
#include "ui/document_settings.h"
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
#include "ui/menu_visibility_settings.h"
#include "ui/notification_appearance_page.h"
#include "ui/notification_appearance_settings.h"
#include "ui/rounded_scroll_bar.h"
#include "ui/settings_appearance.h"
#include "ui/settings_changes.h"
#include "ui/settings_page.h"
#include "ui/status_bar_settings.h"
#include "ui/text_editor.h"
#include "ui/title_bar.h"
#include "ui/transient_notification.h"
#include "ui/window_frame_controller.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractNativeEventFilter>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDesktopServices>
#include <QDir>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QEnterEvent>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFont>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QFormLayout>
#include <QGroupBox>
#include <QHelpEvent>
#include <QHoverEvent>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPdfWriter>
#include <QPixmap>
#include <QPointer>
#include <QProcess>
#include <QPropertyAnimation>
#include <QProxyStyle>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QSlider>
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
#include <QTextEdit>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QUuid>
#include <QVariant>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QWindow>
#include <QtPrintSupport/QPrinterInfo>
#include <QtTest>

#include <algorithm>
#include <array>
#include <cmath>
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

namespace {
#ifdef Q_OS_WIN
constexpr int kAppearanceRow = 1;
#else
constexpr int kAppearanceRow = 0;
#endif
} // namespace

using namespace notex::test;

// Проверяет взаимодействие команд, панелей и документов главного окна.
class MainWindowTests final : public QObject {
    Q_OBJECT

  public:
    static void initMain() { notex::ui::configureApplicationTextRasterization(); }

  signals:
    void printerSettingsRequested(const QUrl& url);

  private slots:
    void initTestCase();
    void applicationUsesFusionBaseStyle();
    void applicationThemeSwitchesExistingWindows();
    void themeSwitchesInterfaceIcons();
    void applicationThemeFollowsWindowsAppMode();
    void applicationPaletteIgnoresSystemTheme();
    void appearanceColorsUseReferenceDefaults();
    void messageScrollBarsMatchEditor();
    void interfaceTextRendersBlackWithoutColoredFringes();
    void grayTextBlendUsesActualColors();
    void grayTextCoveragePreservesAntialiasing();
    void textRasterizationSwitchKeepsMetricsAndTransparentMasks();
    void statusBarShowsActiveDocumentPath();
    void statusBarEmptySpaceIsNeutral();
    void statusBarFilePathActions();
    void reloadFileFromStatusBar();
    void externalFileChanges();
    void detectsFileChangesWhileInstallingLoadedText();
    void fileChangeIconGeometry();
    void unsavedFilePathShowsDismissibleNotification();
    void unsavedChangesUseInAppCard();
    void inAppDialogChoicesAndKeyboard_data();
    void inAppDialogChoicesAndKeyboard();
    void inAppDialogAdaptsAndCanBeReused();
    void inAppMessageClearsStatusHoverAndPreservesWindowButtons_data();
    void inAppMessageClearsStatusHoverAndPreservesWindowButtons();
    void inAppMessageAllowsWindowControlActions();
    void inAppChoicePreservesDocumentCloseBehavior_data();
    void inAppChoicePreservesDocumentCloseBehavior();
    void inAppSaveFailureKeepsUnsavedDocument_data();
    void inAppSaveFailureKeepsUnsavedDocument();
    void goToLineUsesPanel();
    void documentPanelsBelongToTheirTabs();
    void documentModifiedStateTracksSavedContent();
    void controllerClosingLastTab_data();
    void controllerClosingLastTab();
    void renameSelectsBaseName_data();
    void renameSelectsBaseName();
    void actionPanelsFollowAppearanceAndWindow();
    void documentPanelsFitAllPositions();
    void renameUsesPanel_data();
    void renameUsesPanel();
    void renameValidatesNameWhileTyping_data();
    void renameValidatesNameWhileTyping();
    void renameTracksDirectoryChangesAndChecksAgain();
    void renameFailureUsesErrorCard();
    void repeatedOpenShowsBottomNotification();
    void saveConflictUsesSaveError();
    void fileErrorsUseInAppCards_data();
    void fileErrorsUseInAppCards();
    void fileErrorDescriptionsAreRussian_data();
    void fileErrorDescriptionsAreRussian();
    void replaceAllUsesSearchNotification_data();
    void replaceAllUsesSearchNotification();
    void folderOpenErrorUsesMessageCard();
    void notificationAppearanceUpdatesAllKinds();
    void notificationAppearanceControlsAndPreview();
    void notificationTextHasExactPaddingAndCenter_data();
    void notificationTextHasExactPaddingAndCenter();
    void fileIoFailuresKeepDocument_data();
    void fileIoFailuresKeepDocument();
    void standaloneErrorUsesMessageCard();
    void statusBarShowsCursorSelectionAndInputMode();
    void statusBarTextUsesRequestedColorAndIsCentered();
    void statusBarHighlightsShareVerticalCenter();
    void statusBarFontCanBeSelectedSeparately();
    void notificationAndToolTipFontsCanBeSelectedSeparately();
    void statusBarControlsZoom();
    void zoomMenuSupportsExactValues();
    void zoomMenuScaleGeometry();
    void statusBarSelectsEncodingAndLineEnding();
    void extendedEncodingMenuOpensOnHover_data();
    void extendedEncodingMenuOpensOnHover();
    void recentDocumentsMenu_data();
    void recentDocumentsMenu();
    void recentDocumentsKeepUnsavedChanges();
    void commandBarReplacesMenusWithSvgButtons();
    void commandBarOverflowChevronAndGroupSeparators();
    void menuVisibilitySettingsAreIndependentAndKeepShortcuts();
    void textDirectionMenuAndShortcutsFollowActiveTab();
    void emptyMenuGroupsHaveNoSeparators();
    void hiddenCommandBarExpandsEditorAndMovesPanels();
    void hiddenCommandBarCornersFollowTitleBarColor();
    void editorShadowLeavesActiveTabClear();
    void editorShadowStaysVisibleDuringTabTransition_data();
    void editorShadowStaysVisibleDuringTabTransition();
    void commandBarSettingAndTitleMenu();
    void menuOrderCanBeChangedAndRejectsEdgeSeparators();
    void inactiveContextMenuFontRendersForAllMenuRoles();
    void commandOverflowAppearanceAndMenuMatchEditor();
    void commandOverflowShowsCompleteLabels();
    void findAndReplaceShareAnchoredPanel();
    void cyclicSearchControlsBoundaryNotifications();
    void findAllHighlightsFollowFiltersWithoutChangingDocument();
    void highlightedWordsMatchFindAndReplace();
    void findPanelAppearanceChangesApplyImmediately();
    void findPanelAppearanceDialogOffersControls();
    void highlightedAreasDefinePointerInteraction();
    void toolTipsUseRoundedShadowDesign();
    void toolTipAppearanceControlsAndPreview();
    void toolTipAppearanceUpdatesVisibleHoverAndLargeText();
    void contextMenusUseRoundedInsetDesign();
    void contextMenuAppearanceCanBeConfiguredIndependently();
    void contextMenuAppearanceDialogOffersControlsForEveryMenu();
    void contextMenusUseRequestedDefaultFontAndIconSize();
    void contextMenusUseRequestedSpacingRhythm();
    void contextMenusUseCompactHorizontalSpacing();
    void settingsWindowContainsFormerFormatAndViewFunctions();
    void settingsCategoriesSwitchPagesAndKeepControlsAccessible();
    void cornerRadiusSettingsUpdateSurfacesIndependently();
    void appearanceColorsUpdatePanelsAndEditor();
    void titleBarUsesReferenceDefaultColors();
    void titleBarColorsCanBeConfiguredIndependently();
    void systemPointFontIsConvertedAtApplicationBoundary();
    void managedFontConversionPreservesVisualMetrics();
    void fontDialogSelectsLogicalPixelsDirectly();
    void fontDialogSeparatesSegoeVariableOpticalFamilies();
    void fontColorPickerPreviewsAndCancels();
    void fontColorsCanBeSelectedIndependently();
    void lineNumberFontCanBeSelectedIndependently();
    void unhintedInterfaceFontPreservesGlyphProportions();
    void interfaceFontDoesNotChangeEditorFont();
    void interfaceFontSelectionNormalizesWidth();
    void managedFontsRemainLogicalAtEffectiveDpr();
    void managedTextFitsInterfaceSurfaces();
    void statusBarUsesRequestedGeometry();
    void statusBarShrinksOnlyPath();
    void statusBarLayoutSettings();
    void commandBarUsesConfiguredHeight();
    void commandBarContentUsesRequestedHorizontalPosition();
    void statusBarOccupiesOnlyBottomArea();
    void interfaceSurfacesUseRequestedColors();
    void unsavedDocumentsUseSameName();
    void documentsKeepIndependentEditorState();
    void hoverDelayRejectsBriefTargets();
    void hoverDelayClearsEdgeControlsWhenPointerLeavesWindow();
    void hoverDelayCoversWindowSurfaces();
    void disabledControlsDoNotHighlight();
    void hoverDelayTracksSpinBoxArrows();
    void menuHoverDelayKeepsClicksAndKeyboardImmediate();
    void repeatedLaunchUsesLastActiveWindow();
    void detachTab_data();
    void detachTab();
    void mergeWindowTabs();
    void mergeWindowRejectsDuplicateFile();
    void droppingFileOnEditorOpensDocument_data();
    void droppingFileOnEditorOpensDocument();
    void controllerAvoidsDuplicateFilesAndClosesGroups();
    void groupCloseStopsWatchingOnlyClosedFiles();
    void controllerSavesOnlyActiveDocument();
    void printerChoiceRequiresConfirmation();
    void printOpenDocuments();
    void printTextPagination();
    void printPreviewFollowsSettings();
    void printPanelFitsMinimumWindow();
    void printWithoutPrinters();
    void savePreservesRawTextAndHistory();
    void savePreservesRawTextAndHistory_data();
    void savingRearmsFileWatcherOnSuccessAndError();
    void saveAllWritesOnlyModifiedDocuments();
    void saveAllStopsOnError();
    void controllerRenamesActiveFile();
    void contextMenuFontCanBeSelectedSeparately();
};

void MainWindowTests::initTestCase() {
    QVERIFY(notex::test::verifyExpectedDevicePixelRatio());
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    notex::ui::registerApplicationFonts();
    notex::ui::applyLogicalPixelApplicationFont(*qApp);
    notex::ui::setApplicationThemeMode(*qApp, notex::ui::ApplicationThemeMode::Light);
}

void MainWindowTests::applicationThemeSwitchesExistingWindows() {
    using namespace notex::ui;
    const auto menuSettings = qApp->property(kMenuVisibilityProperty);
    const auto restore = qScopeGuard([&] {
        setApplicationThemeMode(*qApp, ApplicationThemeMode::Light);
        qApp->setProperty(kMenuVisibilityProperty, menuSettings);
    });
    resetMenuVisibility(*qApp);
    QCOMPARE(applicationTheme(), ApplicationTheme::Light);

    MainWindow first;
    first.resize(840, 500);
    first.addUntitledDocument();
    auto* document = first.addUntitledDocument();
    auto* editor = document->editor();
    editor->setPlainText(QStringLiteral("Текст с совпадением и выделением\n").repeated(150));
    auto cursor = QTextCursor(editor->document()->findBlockByNumber(60));
    cursor.insertText(QStringLiteral("Правка "));
    cursor.movePosition(QTextCursor::NextWord, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    QVERIFY(editor->document()->isModified());
    QVERIFY(editor->document()->isUndoAvailable());

    first.show();
    QVERIFY(QTest::qWaitForWindowExposed(&first));
    editor->verticalScrollBar()->setValue(50);
    const int scroll = editor->verticalScrollBar()->value();
    QVERIFY(scroll > 0);
    const int undoSteps = editor->document()->availableUndoSteps();
    const int revision = editor->document()->revision();
    const auto editorGeometry = editor->geometry();
    const QDir output(testArtifactDirectory());
    const auto capture = [&](QWidget& widget, const QString& filename) {
        QCoreApplication::processEvents();
        return widget.grab().save(output.filePath(filename + QStringLiteral(".png")));
    };
    QVERIFY(capture(first, QStringLiteral("theme-light-editor")));

    first.showSettingsPage();
    auto* firstTheme = first.findChild<QComboBox*>(QStringLiteral("settingsAppTheme"));
    auto* firstSearch = first.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    QVERIFY(firstTheme && firstSearch);
    firstSearch->setText(QStringLiteral("Тема приложения"));

    MainWindow second;
    second.resize(840, 500);
    auto* secondEditor = second.addUntitledDocument()->editor();
    second.showSettingsPage();
    second.show();
    second.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&second));
    auto* secondTheme = second.findChild<QComboBox*>(QStringLiteral("settingsAppTheme"));
    auto* search = second.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = second.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    QVERIFY(secondTheme && search && results);
    search->setText(QStringLiteral("Тема приложения"));
    QVERIFY(results->count() > 0);
    QCOMPARE(results->item(0)->text(), QStringLiteral("Тема приложения\nВнешний вид"));
    emit results->itemActivated(results->item(0));
    QTRY_VERIFY(secondTheme->hasFocus());
    QVERIFY(capture(second, QStringLiteral("theme-light-settings")));
    QTest::keyClick(secondTheme, Qt::Key_Down);
    QTRY_COMPARE(applicationTheme(), ApplicationTheme::Dark);
    QVERIFY(secondTheme->hasFocus());
    QCOMPARE(firstSearch->text(), QStringLiteral("Тема приложения"));
    QCOMPARE(editor->palette().color(QPalette::Base), QColor("#262626"));
    QCOMPARE(secondEditor->palette().color(QPalette::Text), QColor("#ececec"));
    QCOMPARE(editor->textCursor(), cursor);
    QCOMPARE(editor->verticalScrollBar()->value(), scroll);
    QCOMPARE(editor->document()->availableUndoSteps(), undoSteps);
    QCOMPARE(editor->document()->revision(), revision);
    QVERIFY(editor->document()->isModified());
    QVERIFY(capture(second, QStringLiteral("theme-dark-settings")));

    MainWindow future;
    auto* newEditor = future.addUntitledDocument()->editor();
    QCOMPARE(newEditor->palette().color(QPalette::Base), QColor("#262626"));
    auto* title = first.findChild<TitleBar*>();
    auto* status = first.findChild<QStatusBar*>();
    QVERIFY(title && status);
    QCOMPARE(title->colorScheme().panelBackground, QColor("#222222"));
    auto* settingsTitle = second.findChild<TitleBar*>();
    QVERIFY(settingsTitle);
    QCOMPARE(settingsTitle->palette().color(QPalette::Window), QColor("#222222"));

    const auto luminance = [](const QColor& color) {
        const auto channel = [](qreal value) {
            return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF()) +
               0.0722 * channel(color.blueF());
    };
    const auto contrast = [&](const QColor& foreground, const QColor& background) {
        return (luminance(foreground) + 0.05) / (luminance(background) + 0.05);
    };
    QVERIFY(contrast(editor->palette().text().color(), editor->palette().base().color()) >= 4.5);
    QVERIFY(contrast(status->palette().windowText().color(), status->palette().window().color()) >=
            4.5);
    const auto findColors = findPanelAppearance(*qApp);
    QVERIFY(contrast(findColors.fieldFocusBorder, findColors.fieldBackground) >= 3.0);
    QVERIFY(contrast(settingsAppearanceColor(QStringLiteral("Результаты поиска.selectedPathText")),
                     settingsAppearanceColor(QStringLiteral("Результаты поиска.selected"))) >= 4.5);
    QVERIFY(capture(first, QStringLiteral("theme-dark-results")));

    first.returnToEditor();
    first.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&first));
    QCOMPARE(editor->geometry(), editorGeometry);
    auto* commandBar = first.findChild<CommandBar*>();
    QVERIFY(commandBar && commandBar->isVisible());
    const auto commandBarImage = commandBar->grab().toImage();
    QCOMPARE(
        commandBarImage.pixelColor(commandBarImage.width() * 9 / 10, commandBarImage.height() / 2),
        QColor("#303030"));
    QVERIFY(capture(first, QStringLiteral("theme-dark-editor")));

    auto* find = first.findChild<FindReplaceDialog*>();
    auto* findAction = first.findChild<QAction*>(QStringLiteral("findAction"));
    QVERIFY(find && findAction);
    findAction->trigger();
    QTRY_VERIFY(find->isVisible());
    find->findChild<QLineEdit*>(QStringLiteral("findTextEdit"))
        ->setText(QStringLiteral("совпадением"));
    editor->setSearchHighlights(QStringLiteral("совпадением"), false, false);
    QVERIFY(capture(first, QStringLiteral("theme-dark-find")));
    setCommandBarHidden(*qApp, true);
    QCOMPARE(title->displayedColorScheme().activeTabBackground, QColor("#262626"));
    QCOMPARE(title->displayedColorScheme().panelBackground, QColor("#222222"));
    QCOMPARE(status->palette().window().color(), title->displayedColorScheme().panelBackground);
    QVERIFY(capture(first, QStringLiteral("theme-dark-hidden-command-bar")));

    auto& menu = title->commandMenu();
    menu.popup(first.mapToGlobal(QPoint(20, 50)));
    QTRY_VERIFY(menu.isVisible());
    QTest::keyClick(&menu, Qt::Key_Down);
    QVERIFY(menu.activeAction());
    QCOMPARE(menu.palette().window().color(), QColor("#303030"));
    QVERIFY(capture(menu, QStringLiteral("theme-dark-menu")));
    menu.hide();
    find->hide();

    second.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&second));
    QTest::keyClick(secondTheme, Qt::Key_Up);
    QTRY_COMPARE(applicationTheme(), ApplicationTheme::Light);
    QCOMPARE(editor->palette().color(QPalette::Base), QColor("#fafafa"));
    QCOMPARE(secondEditor->palette().color(QPalette::Text), QColor("#0b0b0b"));
    QCOMPARE(newEditor->palette().color(QPalette::Base), QColor("#fafafa"));
}

void MainWindowTests::themeSwitchesInterfaceIcons() {
    using namespace notex::ui;
    const auto restore =
        qScopeGuard([] { setApplicationThemeMode(*qApp, ApplicationThemeMode::Light); });

    MainWindow window;
    auto* document = window.addUntitledDocument();
    window.setDocumentPinned(document, true);
    auto* tabs = window.findChild<DocumentTabBar*>();
    auto* bar = window.findChild<CommandBar*>();
    auto* newButton = window.findChild<QToolButton*>(QStringLiteral("newCommandButton"));
    auto* saveAs = window.findChild<QAction*>(QStringLiteral("saveAsAction"));
    QVERIFY(tabs && bar && newButton && saveAs);
    bar->setCommandVisible(saveAs, false);
    QVERIFY(!bar->actions().contains(saveAs));

    window.showSettingsPage();
    auto* categories = window.findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    QVERIFY(categories);
    const QStringList categoryIcons{
#ifdef Q_OS_WIN
        QStringLiteral("general"),
#endif
        QStringLiteral("appearance"), QStringLiteral("editor"),    QStringLiteral("format"),
        QStringLiteral("windows"),    QStringLiteral("interface"), QStringLiteral("developer")};
    QCOMPARE(categories->count(), categoryIcons.size());

    const auto verifyIcon = [&window](const QIcon& icon, const QString& fileName, bool dark) {
        const QSize size(20, 20);
        const qreal dpr = window.devicePixelRatioF();
        const auto raster = [&](const QIcon& source) { return source.pixmap(size, dpr).toImage(); };
        const auto light = raster(QIcon(QStringLiteral(":/icons/light/") + fileName));
        const auto darkImage = raster(QIcon(QStringLiteral(":/icons/dark/") + fileName));
        QVERIFY2(!light.isNull() && !darkImage.isNull(), qPrintable(fileName));
        QVERIFY2(light != darkImage, qPrintable(fileName));
        QCOMPARE(raster(icon), dark ? darkImage : light);
    };

    qint64 lightCommandKey = 0;
    qint64 lightCategoryKey = 0;
    for (const auto mode :
         {ApplicationThemeMode::Light, ApplicationThemeMode::Dark, ApplicationThemeMode::Light}) {
        setApplicationThemeMode(*qApp, mode);
        const bool dark = mode == ApplicationThemeMode::Dark;
        if (!dark) {
            if (lightCommandKey) {
                QCOMPARE(newButton->icon().cacheKey(), lightCommandKey);
                QCOMPARE(categories->item(0)->icon().cacheKey(), lightCategoryKey);
            }
            lightCommandKey = newButton->icon().cacheKey();
            lightCategoryKey = categories->item(0)->icon().cacheKey();
        }
        verifyIcon(newButton->icon(), QStringLiteral("new-document.svg"), dark);
        verifyIcon(saveAs->icon(), QStringLiteral("save-as.svg"), dark);
        verifyIcon(window.findChild<QAction*>(QStringLiteral("saveAllAction"))->icon(),
                   QStringLiteral("save-all.svg"), dark);
        verifyIcon(tabs->tabIcon(0), QStringLiteral("pinned-document.svg"), dark);
        for (int row = 0; row < categories->count(); ++row) {
            verifyIcon(categories->item(row)->icon(),
                       QStringLiteral("settings-category-%1.svg").arg(categoryIcons.at(row)), dark);
        }
        if (dark) {
            MainWindow newlyOpened;
            auto* command = newlyOpened.findChild<QAction*>(QStringLiteral("newAction"));
            QVERIFY(command);
            verifyIcon(command->icon(), QStringLiteral("new-document.svg"), true);
        }
    }
}

void MainWindowTests::applicationThemeFollowsWindowsAppMode() {
#if defined(Q_OS_WIN)
    using namespace notex::ui;
    const auto restore =
        qScopeGuard([] { setApplicationThemeMode(*qApp, ApplicationThemeMode::Light); });
    auto* hints = qApp->styleHints();
    hints->unsetColorScheme();
    const auto expected = hints->colorScheme() == Qt::ColorScheme::Dark ? ApplicationTheme::Dark
                                                                        : ApplicationTheme::Light;
    setApplicationThemeMode(*qApp, ApplicationThemeMode::System);
    QCOMPARE(applicationTheme(), expected);

    MainWindow first;
    first.resize(840, 500);
    auto* firstEditor = first.addUntitledDocument()->editor();
    first.showSettingsPage();
    first.show();
    MainWindow second;
    auto* secondEditor = second.addUntitledDocument()->editor();
    second.showSettingsPage();
    second.show();
    first.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&first));

    for (auto* window : {&first, &second})
        window->findChild<QListWidget*>("settingsCategoryList")->setCurrentRow(kAppearanceRow);
    const auto name = QStringLiteral("settingsAppTheme");
    auto* firstTheme = first.findChild<QComboBox*>(name);
    auto* secondTheme = second.findChild<QComboBox*>(name);
    QVERIFY(firstTheme && secondTheme);
    QCOMPARE(firstTheme->currentText(), QStringLiteral("Как в системе"));
    QCOMPARE(secondTheme->currentText(), firstTheme->currentText());

    const QDir output(testArtifactDirectory());
    const auto captureTheme = [&](const QString& fileBase) {
        QCoreApplication::processEvents();
        if (!first.grab().save(output.filePath(fileBase + QStringLiteral(".png"))))
            return false;
        firstTheme->showPopup();
        auto* popup = firstTheme->view()->window();
        const bool captured =
            QTest::qWaitFor([popup] { return popup->isVisible(); }, 1000) &&
            popup->grab().save(output.filePath(fileBase + QStringLiteral("-list.png")));
        firstTheme->hidePopup();
        return captured;
    };

    hints->setColorScheme(Qt::ColorScheme::Light);
    QTRY_COMPARE(firstEditor->palette().color(QPalette::Base), QColor("#fafafa"));
    QCOMPARE(secondEditor->palette().color(QPalette::Base), QColor("#fafafa"));
    QVERIFY(captureTheme(QStringLiteral("theme-system-light")));

    hints->setColorScheme(Qt::ColorScheme::Dark);
    QTRY_COMPARE(firstEditor->palette().color(QPalette::Base), QColor("#262626"));
    QCOMPARE(secondEditor->palette().color(QPalette::Base), QColor("#262626"));
    QCOMPARE(firstTheme->currentText(), QStringLiteral("Как в системе"));
    QCOMPARE(secondTheme->currentText(), firstTheme->currentText());
    QVERIFY(captureTheme(QStringLiteral("theme-system-dark")));

    QTest::keyClick(firstTheme, Qt::Key_End);
    QTRY_COMPARE(applicationThemeMode(), ApplicationThemeMode::Dark);
    QCOMPARE(applicationTheme(), ApplicationTheme::Dark);
    QTRY_COMPARE(secondTheme->currentText(), QStringLiteral("Тёмная"));

    hints->setColorScheme(Qt::ColorScheme::Light);
    QCoreApplication::processEvents();
    QCOMPARE(applicationTheme(), ApplicationTheme::Dark);
    QCOMPARE(firstEditor->palette().color(QPalette::Base), QColor("#262626"));

    QTest::keyClick(firstTheme, Qt::Key_Home);
    QTRY_COMPARE(applicationThemeMode(), ApplicationThemeMode::System);
    QCOMPARE(applicationTheme(), expected);
    QTRY_COMPARE(secondTheme->currentText(), QStringLiteral("Как в системе"));
#else
    QSKIP("Windows only");
#endif
}

void MainWindowTests::applicationUsesFusionBaseStyle() {
    QCOMPARE(qApp->style()->objectName(), QStringLiteral("fusion"));

    notex::ui::MainWindow window;
    const auto* contextMenuStyle = qobject_cast<const QProxyStyle*>(qApp->style());
    QVERIFY(contextMenuStyle != nullptr);
    QCOMPARE(contextMenuStyle->baseStyle()->objectName(), QStringLiteral("fusion"));

    const auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    const auto* tabBarStyle =
        tabBar->findChild<const QProxyStyle*>(QString(), Qt::FindDirectChildrenOnly);
    QVERIFY(tabBarStyle != nullptr);
    QCOMPARE(tabBarStyle->baseStyle()->objectName(), QStringLiteral("fusion"));
}

void MainWindowTests::applicationPaletteIgnoresSystemTheme() {
    QPalette simulatedDarkPalette = qApp->palette();
    simulatedDarkPalette.setColor(QPalette::WindowText, Qt::white);
    simulatedDarkPalette.setColor(QPalette::Text, Qt::white);
    simulatedDarkPalette.setColor(QPalette::ButtonText, Qt::white);
    simulatedDarkPalette.setColor(QPalette::Highlight, QColor(QStringLiteral("#333333")));
    simulatedDarkPalette.setColor(QPalette::HighlightedText, Qt::white);
    qApp->styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    qApp->setPalette(simulatedDarkPalette);

    notex::ui::applyApplicationPalette(*qApp);

    QCOMPARE(qApp->styleHints()->colorScheme(), Qt::ColorScheme::Light);
    QCOMPARE(qApp->palette().color(QPalette::WindowText), QColor(QStringLiteral("#000000")));
    QCOMPARE(qApp->palette().color(QPalette::Text), QColor(QStringLiteral("#000000")));
    QCOMPARE(qApp->palette().color(QPalette::ButtonText), QColor(QStringLiteral("#000000")));
    QCOMPARE(qApp->palette().color(QPalette::Disabled, QPalette::ButtonText),
             QColor(QStringLiteral("#707070")));
    QCOMPARE(qApp->palette().color(QPalette::Highlight), QColor(QStringLiteral("#0078d4")));
    QCOMPARE(qApp->palette().color(QPalette::HighlightedText), Qt::white);

    notex::ui::MainWindow window;
    notex::ui::DocumentView* document = window.addUntitledDocument();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(document != nullptr);
    QVERIFY(tabBar != nullptr);
    QCOMPARE(document->editor()->palette().color(QPalette::Text),
             QColor(QStringLiteral("#0b0b0b")));
    QCOMPARE(document->editor()->palette().color(QPalette::Highlight),
             QColor(QStringLiteral("#9c82ec")));
    QCOMPARE(tabBar->palette().color(QPalette::ButtonText), QColor(QStringLiteral("#282828")));
    QVERIFY(usesGrayscaleTextAntialiasing(document->editor()->font()));
    QVERIFY(usesGrayscaleTextAntialiasing(tabBar->activeTabLabelFont()));
    QVERIFY(usesGrayscaleTextAntialiasing(tabBar->inactiveTabLabelFont()));
}

void MainWindowTests::appearanceColorsUseReferenceDefaults() {
    using namespace notex::ui;

    const std::array<std::pair<AppearanceColorRole, QColor>, 15> expectedColors{{
        {AppearanceColorRole::CommandBarBackground, QColor(QStringLiteral("#f4f4f5"))},
        {AppearanceColorRole::CommandBarHighlight, QColor(QStringLiteral("#dcdcdc"))},
        {AppearanceColorRole::CommandBarSeparator, QColor(QStringLiteral("#b4b4b4"))},
        {AppearanceColorRole::StatusBarBackground, QColor(QStringLiteral("#f4f4f5"))},
        {AppearanceColorRole::StatusBarHighlight, QColor(QStringLiteral("#dcdcdc"))},
        {AppearanceColorRole::EditorBackground, QColor(QStringLiteral("#fafafa"))},
        {AppearanceColorRole::EditorCurrentLine, QColor(QStringLiteral("#e6e6f4"))},
        {AppearanceColorRole::EditorSelection, QColor(QStringLiteral("#9c82ec"))},
        {AppearanceColorRole::EditorCaret, QColor(25, 25, 18)},
        {AppearanceColorRole::EditorScrollBarHandle, QColor(QStringLiteral("#dcdcdc"))},
        {AppearanceColorRole::EditorScrollBarHandleHover, QColor(QStringLiteral("#d2d2d2"))},
        {AppearanceColorRole::EditorScrollBarArrow, QColor(QStringLiteral("#828282"))},
        {AppearanceColorRole::EditorScrollBarTrack, QColor(QStringLiteral("#fafafa"))},
        {AppearanceColorRole::CommandOverflowHighlight, QColor(QStringLiteral("#dcdcdc"))},
        {AppearanceColorRole::CommandOverflowArrow, QColor(QStringLiteral("#1e1e1e"))},
    }};
    for (const auto& [role, color] : expectedColors) {
        QCOMPARE(appearanceColor(*qApp, role), color);
    }

    const EditorShadowSettings shadow = editorShadowSettings(*qApp);
    QVERIFY(shadow.enabled);
    QCOMPARE(shadow.width, 6);
    QCOMPARE(shadow.color, QColor(Qt::black));
    QCOMPARE(shadow.intensity, 4);

    const std::array menuRoles{
        CornerRadiusRole::TabListMenu,       CornerRadiusRole::TabContextMenu,
        CornerRadiusRole::EditorContextMenu, CornerRadiusRole::CommandOverflowMenu,
        CornerRadiusRole::FilePathMenu,      CornerRadiusRole::EncodingMenu,
        CornerRadiusRole::LineEndingMenu,    CornerRadiusRole::ZoomMenu};
    const std::array itemRoles{
        CornerRadiusRole::TabListMenuItem,       CornerRadiusRole::TabContextMenuItem,
        CornerRadiusRole::EditorContextMenuItem, CornerRadiusRole::CommandOverflowMenuItem,
        CornerRadiusRole::FilePathMenuItem,      CornerRadiusRole::EncodingMenuItem,
        CornerRadiusRole::LineEndingMenuItem,    CornerRadiusRole::ZoomMenuItem};
    for (const CornerRadiusRole role : menuRoles) {
        QCOMPARE(defaultCornerRadius(role), 12.0);
        const ContextMenuAppearance menu = contextMenuAppearance(*qApp, role);
        QCOMPARE(menu.background, QColor(QStringLiteral("#f5f5f5")));
        QCOMPARE(menu.selection, QColor(QStringLiteral("#e4e4e4")));
        QCOMPARE(menu.separator, QColor(QStringLiteral("#cdcdcd")));
        QVERIFY(menu.shadowEnabled);
        QCOMPARE(menu.shadowWidth, 8);
        QCOMPARE(menu.shadowColor, QColor(Qt::black));
        QCOMPARE(menu.shadowIntensity, 10);
    }
    for (const CornerRadiusRole role : itemRoles) {
        QCOMPARE(defaultCornerRadius(role), 8.0);
    }
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::CommandBar), 7.0);
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::Editor), 9.0);
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::SaveRequiredNotification), 12.0);

    MainWindow window;
    TextEditor* editor = window.addUntitledDocument()->editor();
    auto* lineNumbers = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QVERIFY(lineNumbers != nullptr);
    QCOMPARE(lineNumbers->palette().color(QPalette::PlaceholderText), QColor(120, 120, 120));
}

void MainWindowTests::messageScrollBarsMatchEditor() {
    using namespace notex::ui;
    MainWindow window;
    TextEditor* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("Line\n").repeated(150));
    window.resize(600, 420);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    bool checked = false;
    QTimer::singleShot(0, &dialog, [&] {
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        auto* animation =
            dialog.findChild<QVariantAnimation*>(QStringLiteral("inAppMessageAppearanceAnimation"));
        QVERIFY(animation);
        animation->setCurrentTime(animation->duration());
        QCoreApplication::processEvents();
        auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("inAppMessageScrollArea"));
        QVERIFY(area);
        QScrollBar* bar = area->verticalScrollBar();
        QVERIFY(bar->maximum() > 0);
        QCOMPARE(bar->width(), editor->verticalScrollBar()->width());
        QCOMPARE(bar->property("notexIdleHandleThickness").toInt(), 4);
        QCOMPARE(bar->property("notexHandleThickness").toInt(), 8);
        QCOMPARE(bar->styleSheet(), editor->verticalScrollBar()->styleSheet());
        const int start = bar->value();
        QTest::keyClick(bar, Qt::Key_Down);
        QVERIFY(bar->value() > start);
        QVERIFY(window.grab().save(
            QDir(notex::test::testArtifactDirectory()).filePath("message-scrollbars.png")));
        checked = true;
        QTest::keyClick(&dialog, Qt::Key_Escape);
    });
    // В случае провала проверки таймер всё равно завершит локальный цикл.
    QTimer::singleShot(2000, &dialog, [&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
    (void)dialog.exec(QString::fromUtf8("Длинное сообщение"),
                      QString::fromUtf8("Проверка прокрутки текста сообщения.\n").repeated(100),
                      {{QString::fromUtf8("Закрыть"), 0}}, 0, 0);
    QVERIFY(checked);
}

void MainWindowTests::interfaceTextRendersBlackWithoutColoredFringes() {
    const QColor background(QStringLiteral("#f0f0f0"));
    QLabel label(QString::fromUtf8("Вставить"));
    label.setAlignment(Qt::AlignCenter);
    label.setAutoFillBackground(true);
    QPalette palette = label.palette();
    palette.setColor(QPalette::Window, background);
    palette.setColor(QPalette::WindowText, QColor(QStringLiteral("#000000")));
    label.setPalette(palette);

    QFont font = notex::ui::toLogicalPixelFont(label.font());
    font.setPixelSize(32);
    label.setFont(font);
    label.resize(label.fontMetrics().horizontalAdvance(label.text()) + 24,
                 label.fontMetrics().height() + 24);
    label.show();
    QVERIFY(QTest::qWaitForWindowExposed(&label));

    const QImage image = label.grab().toImage();
    int inkPixelCount = 0;
    int darkestChannel = 255;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor color = image.pixelColor(x, y);
            if (color == background) {
                continue;
            }
            ++inkPixelCount;
            darkestChannel = std::min(darkestChannel, color.red());
            QVERIFY2(color.red() == color.green() && color.green() == color.blue(),
                     qPrintable(QStringLiteral("Цветной ореол в точке %1,%2: %3")
                                    .arg(x)
                                    .arg(y)
                                    .arg(color.name(QColor::HexRgb))));
        }
    }
    QVERIFY(inkPixelCount > 100);
    QCOMPARE(darkestChannel, 0);
}

void MainWindowTests::grayTextBlendUsesActualColors() {
#ifdef Q_OS_WIN
    if (qEnvironmentVariableIntValue("NOTEX_QT_TEXT_CONTRAST") != 2)
        QSKIP("This check requires the linear sRGB blend (mode 2)");

    const auto previousMode = notex::ui::textRasterization(*qApp);
    const auto restoreMode =
        qScopeGuard([previousMode] { notex::ui::setTextRasterization(*qApp, previousMode); });
    notex::ui::setTextRasterization(*qApp, notex::ui::TextRasterization::FreeTypeGray);
    notex::ui::MainWindow window;
    const auto* document = window.addUntitledDocument();
    const qreal scale = window.devicePixelRatioF();
    const std::array<QFont, 2> fonts{document->editor()->font(), window.statusBar()->font()};
    const auto render = [&](const QRgb text, const QRgb background) {
        QImage image(QSize(210, 56) * scale, QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(scale);
        image.fill(QColor::fromRgba(background));
        QPainter painter(&image);
        painter.setPen(QColor::fromRgb(text));
        const QString sample = QStringLiteral("Нйдо");
        for (int row = 0; row < static_cast<int>(fonts.size()); ++row) {
            painter.setFont(fonts[row]);
            // Раздельные буквы дают исходное покрытие без наложения соседних масок.
            for (int i = 0; i < sample.size(); ++i)
                painter.drawText(QPointF(8 + 44 * i, 21 + 25 * row), sample.mid(i, 1));
        }
        painter.end();
        return image;
    };

    const auto linear = [](const int channel) {
        const double v = channel / 255.0;
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    const auto encoded = [](const double v) {
        return qRound(255 * (v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055));
    };
    const auto luminance = [](const std::array<double, 3>& c) {
        return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
    };
    const auto channelDistance = [](const QRgb a, const QRgb b) {
        return std::max(
            {qAbs(qRed(a) - qRed(b)), qAbs(qGreen(a) - qGreen(b)), qAbs(qBlue(a) - qBlue(b))});
    };

    const QImage mask = render(qRgb(0, 0, 0), 0);
    const std::array<std::pair<QRgb, QRgb>, 4> palettes{{
        {qRgb(30, 30, 30), qRgb(235, 235, 235)},
        {qRgb(30, 30, 30), qRgb(145, 145, 145)},
        {qRgb(232, 232, 232), qRgb(35, 35, 35)},
        {qRgb(35, 68, 109), qRgb(238, 231, 218)},
    }};
    int maximumError = 0;
    int maximumDifferenceFromEncodedBlend = 0;
    for (const auto& [foreground, background] : palettes) {
        const std::array<int, 3> text{qRed(foreground), qGreen(foreground), qBlue(foreground)};
        const std::array<int, 3> surface{qRed(background), qGreen(background), qBlue(background)};
        const std::array<double, 3> f{linear(text[0]), linear(text[1]), linear(text[2])};
        const std::array<double, 3> b{linear(surface[0]), linear(surface[1]), linear(surface[2])};
        const double luminanceDifference = luminance(b) - luminance(f);
        std::array<QRgb, 256> expected{};
        std::array<QRgb, 256> withoutCorrection{};
        for (int i = 0; i <= 255; ++i) {
            const double coverage = i / 255.0;
            const double stroke = qBound(0.0, (i - 64) / 64.0, 1.0);
            const double correction = qMin(1.0, luminanceDifference * 0.75 +
                                                    qMax(0.0, luminanceDifference) * stroke * 0.5);
            const double corrected = coverage + correction * coverage * (1.0 - coverage);
            expected[i] = qRgb(encoded(b[0] + corrected * (f[0] - b[0])),
                               encoded(b[1] + corrected * (f[1] - b[1])),
                               encoded(b[2] + corrected * (f[2] - b[2])));
            withoutCorrection[i] = qRgb(qRound(surface[0] + coverage * (text[0] - surface[0])),
                                        qRound(surface[1] + coverage * (text[1] - surface[1])),
                                        qRound(surface[2] + coverage * (text[2] - surface[2])));
        }
        const QImage painted = render(foreground, background);
        for (int y = 0; y < mask.height(); ++y) {
            const auto* coverage = reinterpret_cast<const QRgb*>(mask.constScanLine(y));
            const auto* result = reinterpret_cast<const QRgb*>(painted.constScanLine(y));
            for (int x = 0; x < mask.width(); ++x) {
                const int a = qAlpha(coverage[x]);
                if (a == 0 || a == 255)
                    QCOMPARE(result[x], a == 0 ? background : foreground);
                maximumError = qMax(maximumError, channelDistance(result[x], expected[a]));
                maximumDifferenceFromEncodedBlend =
                    qMax(maximumDifferenceFromEncodedBlend,
                         channelDistance(result[x], withoutCorrection[a]));
            }
        }
    }
    if (maximumDifferenceFromEncodedBlend <= 1 &&
        qEnvironmentVariableIntValue("NOTEX_EXPECT_QT_TEXT_CONTRAST") != 1)
        QSKIP("The Qt SDK does not apply the NoteX gray text blend");

    QVERIFY(maximumDifferenceFromEncodedBlend > 1);
    QVERIFY2(maximumError <= 1,
             qPrintable(QStringLiteral("Ошибка смешивания %1").arg(maximumError)));
#else
    QSKIP("The NoteX gray text blend is only enabled on Windows");
#endif
}

void MainWindowTests::grayTextCoveragePreservesAntialiasing() {
#ifdef Q_OS_WIN
    // Два процесса используют независимые кэши и разные режимы сглаживания.
    const auto capture = [](const QString& outputPath, const bool correctCoverage) {
        QProcess process;
        auto environment = QProcessEnvironment::systemEnvironment();
        if (correctCoverage)
            environment.remove(QStringLiteral("NOTEX_QT_TEXT_CONTRAST"));
        else
            environment.insert(QStringLiteral("NOTEX_QT_TEXT_CONTRAST"), QStringLiteral("0"));
        process.setProcessEnvironment(environment);
        process.start(QCoreApplication::applicationFilePath(),
                      {QStringLiteral("--gray-text-sample"), outputPath});
        return process.waitForStarted() && process.waitForFinished(10000) &&
               process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    };

    QTemporaryDir output;
    QVERIFY(output.isValid());
    const QString baselinePath = output.filePath(QStringLiteral("baseline.png"));
    const QString correctedPath = output.filePath(QStringLiteral("corrected.png"));
    QVERIFY(capture(baselinePath, false));
    QVERIFY(capture(correctedPath, true));
    const QImage baseline(baselinePath);
    const QImage corrected(correctedPath);
    QVERIFY(!baseline.isNull());
    QCOMPARE(corrected.size(), baseline.size());
    if (corrected == baseline && qEnvironmentVariableIntValue("NOTEX_EXPECT_QT_TEXT_CONTRAST") != 1)
        QSKIP("The Qt SDK does not apply the NoteX glyph coverage correction");

    const int rowHeight = baseline.height() / 2;
    for (int row = 0; row < 2; ++row) {
        int partiallyCovered = 0;
        int strengthened = 0;
        int largestIncrease = 0;
        for (int y = row * rowHeight; y < (row + 1) * rowHeight; ++y) {
            for (int x = 0; x < baseline.width(); ++x) {
                const int before = qAlpha(baseline.pixel(x, y));
                const int after = qAlpha(corrected.pixel(x, y));
                if (before == 0 || before == 255) {
                    QCOMPARE(after, before);
                } else {
                    QVERIFY(after >= before && after < 255);
                    ++partiallyCovered;
                    strengthened += after > before;
                    largestIncrease = qMax(largestIncrease, after - before);
                }
            }
        }
        QVERIFY(partiallyCovered > 0);
        QVERIFY(strengthened * 2 > partiallyCovered);
        QVERIFY(largestIncrease <= 7);
    }
#else
    QSKIP("The NoteX glyph coverage correction is only enabled on Windows");
#endif
}

void MainWindowTests::textRasterizationSwitchKeepsMetricsAndTransparentMasks() {
    using namespace notex::ui;
    if (!supportsTextRasterization())
        QSKIP("Requires the NoteX Qt SDK with selectable text rasterization");

    const auto original = textRasterization(*qApp);
    QCOMPARE(original, TextRasterization::FreeTypeGray);
    const auto restore = qScopeGuard([original] { setTextRasterization(*qApp, original); });
    MainWindow window;
    const auto* document = window.addUntitledDocument();
    const auto* editor = document->editor();
    const QFont editorFont = editor->font();
    window.showSettingsPage();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* fontSection =
        window.findChild<SettingsSection*>(QStringLiteral("settingsFontsButtonSection"));
    QVERIFY(fontSection);
    window.settingsPage()->openSection(fontSection);
    auto* mode = window.findChild<QComboBox*>(QStringLiteral("settingsTextRasterization"));
    QVERIFY(mode && mode->isVisible());
    QCOMPARE(mode->currentData().toInt(), static_cast<int>(original));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    QVERIFY(search && results);
    search->setText(QStringLiteral("Сглаживание текста"));
    QVERIFY(results->count() > 0);
    QCOMPARE(results->item(0)->text(),
             QStringLiteral("Сглаживание текста\nДля разработчиков → Шрифты"));
    emit results->itemActivated(results->item(0));
    QTRY_VERIFY(mode->hasFocus());
    auto* heading = qobject_cast<QPushButton*>(mode->parentWidget());
    QVERIFY(heading);
    QCOMPARE(heading->text(), QStringLiteral("Сглаживание текста"));
    QTest::mouseClick(heading, Qt::LeftButton, Qt::NoModifier, QPoint(20, heading->height() / 2));
    QTRY_VERIFY(mode->view()->isVisible());
    QTest::keyClick(mode->view(), Qt::Key_Escape);
    QTRY_VERIFY(!mode->view()->isVisible());
    QTest::keyClick(mode, Qt::Key_F4);
    QTRY_VERIFY(mode->view()->isVisible());
    QTest::keyClick(mode->view(), Qt::Key_Escape);
    QTRY_VERIFY(!mode->view()->isVisible());
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-developer-fonts.png"))));

    const auto select = [&](TextRasterization value) {
        const int index = mode->findData(static_cast<int>(value));
        mode->setCurrentIndex(index);
        mode->activated(index);
        QCOMPARE(textRasterization(*qApp), value);
        QCOMPARE(editor->font(), editorFont);
    };
    const QString sample = QStringLiteral("Форматирование · Список изменений");
    const QFont font = defaultSegoeFont(14);
    const qreal dpr = window.devicePixelRatioF();
    const auto render = [&](const QFont& selectedFont) {
        QImage image(QSize(390, 32) * dpr, QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(dpr);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setFont(selectedFont);
        painter.setPen(Qt::black);
        painter.drawText(QPointF(5, 22), sample);
        painter.end();
        return image;
    };
    for (const auto hinting : {QFont::PreferDefaultHinting, QFont::PreferNoHinting,
                               QFont::PreferVerticalHinting, QFont::PreferFullHinting}) {
        QFont hinted = font;
        hinted.setHintingPreference(hinting);
        select(TextRasterization::FreeTypeGray);
        const auto gray = render(hinted);
        const QFontMetricsF metrics(hinted);
        select(TextRasterization::FreeTypeLcd);
        QCOMPARE(render(hinted), gray);
        select(TextRasterization::DirectWriteGray);
        const auto directWrite = render(hinted);
        QVERIFY2(directWrite != gray, "DirectWrite must rasterize this hinting mode");
        bool hasMidtones = false;
        for (int y = 0; y < directWrite.height(); ++y) {
            for (int x = 0; x < directWrite.width(); ++x) {
                const auto pixel = directWrite.pixel(x, y);
                QCOMPARE(pixel & 0x00ffffff, 0u);
                hasMidtones |= qAlpha(pixel) > 0 && qAlpha(pixel) < 255;
            }
        }
        QVERIFY(hasMidtones);
        QCOMPARE(QFontMetricsF(hinted).horizontalAdvance(sample),
                 metrics.horizontalAdvance(sample));
        QCOMPARE(QFontMetricsF(hinted).height(), metrics.height());
    }
}

void MainWindowTests::statusBarShowsActiveDocumentPath() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* filePathLabel = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    auto* emptyStatusSpace = window.findChild<QWidget*>(QStringLiteral("statusBarEmptySpace"));
    QVERIFY(filePathLabel != nullptr);
    QVERIFY(emptyStatusSpace != nullptr);
    QCOMPARE(filePathLabel->text(), QString::fromUtf8("Не сохранен"));

    window.setFilePath(QStringLiteral("folder/document.txt"));

    const QString expectedPath = QDir::toNativeSeparators(
        QFileInfo(QStringLiteral("folder/document.txt")).absoluteFilePath());
    QCOMPARE(filePathLabel->text(), expectedPath);
}

void MainWindowTests::statusBarEmptySpaceIsNeutral() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* filePathLabel = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    auto* emptyStatusSpace = window.findChild<QWidget*>(QStringLiteral("statusBarEmptySpace"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("statusFilePathMenu"));
    QVERIFY(filePathLabel != nullptr);
    QVERIFY(emptyStatusSpace != nullptr);
    QVERIFY(menu != nullptr);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(emptyStatusSpace->width() > 0);
    const auto verifyNeutralClick = [&] {
        filePathLabel->setFocus();
        QVERIFY(filePathLabel->hasFocus());
        QVERIFY(!filePathLabel->property("notexHighlighted").toBool());
        QTest::mouseClick(emptyStatusSpace, Qt::LeftButton, Qt::NoModifier,
                          emptyStatusSpace->rect().center());
        QCoreApplication::processEvents();
        QVERIFY(!filePathLabel->hasFocus());
        QVERIFY(!filePathLabel->property("notexHighlighted").toBool());
        QVERIFY(!menu->isVisible());
        QVERIFY(window.findChild<QWidget*>(QStringLiteral("saveRequiredNotification")) == nullptr);
    };

    verifyNeutralClick();
    window.setFilePath(QStringLiteral("C:/NoteX/neutral-space.txt"));
    QCoreApplication::processEvents();
    verifyNeutralClick();
}

void MainWindowTests::statusBarFilePathActions() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("document.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("text"), 4);
    file.close();

    notex::ui::MainWindow window;
    window.addDocument(QStringLiteral("text"), QStringLiteral("document.txt"), path,
                       notex::core::TextEncoding::Utf8, notex::core::LineEnding::Crlf);
    auto* filePathLabel = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    auto* emptyStatusSpace = window.findChild<QWidget*>(QStringLiteral("statusBarEmptySpace"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("statusFilePathMenu"));
    auto* copyPathAction = window.findChild<QAction*>(QStringLiteral("copyFilePathAction"));
    auto* copyNameAction = window.findChild<QAction*>(QStringLiteral("copyFileNameAction"));
    auto* renameAction = window.findChild<QAction*>(QStringLiteral("renameFileAction"));
    auto* reloadAction = window.findChild<QAction*>(QStringLiteral("reloadFileAction"));
    auto* reloadEncodingMenu = window.findChild<QMenu*>(QStringLiteral("reloadEncodingMenu"));
    auto* openFolderAction = window.findChild<QAction*>(QStringLiteral("openFileFolderAction"));
    QVERIFY(filePathLabel != nullptr);
    QVERIFY(emptyStatusSpace != nullptr);
    QVERIFY(menu != nullptr);
    QVERIFY(copyPathAction != nullptr);
    QVERIFY(copyNameAction != nullptr);
    QVERIFY(renameAction != nullptr);
    QVERIFY(reloadAction != nullptr);
    QVERIFY(reloadEncodingMenu != nullptr);
    QVERIFY(openFolderAction != nullptr);
    QVERIFY(filePathLabel->property("notexInteractiveStatusMetric").toBool());
    QVERIFY(filePathLabel->property("notexHighlightTextOnly").toBool());
    QVERIFY(filePathLabel->property("notexTextOnlyActivation").toBool());
    QCOMPARE(filePathLabel->palette().color(QPalette::Midlight), QColor(QStringLiteral("#dcdcdc")));
    QCOMPARE(copyPathAction->text(), QString::fromUtf8("Копировать путь"));
    QCOMPARE(copyNameAction->text(), QString::fromUtf8("Копировать название"));
    QCOMPARE(renameAction->text(), QString::fromUtf8("Переименовать файл"));
    QCOMPARE(reloadAction->text(), QString::fromUtf8("Перезагрузить с диска"));
    QCOMPARE(openFolderAction->text(), QString::fromUtf8("Открыть папку с файлом"));

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(emptyStatusSpace->width() > 0);
    const QPoint emptyStatusPosition = emptyStatusSpace->rect().center();
    QTest::mouseMove(emptyStatusSpace, emptyStatusPosition);
    QCoreApplication::processEvents();
    QVERIFY(!filePathLabel->property("notexHighlighted").toBool());
    QTest::mouseClick(emptyStatusSpace, Qt::LeftButton, Qt::NoModifier, emptyStatusPosition);
    QCoreApplication::processEvents();
    QVERIFY(!filePathLabel->property("notexHighlighted").toBool());
    QVERIFY(!filePathLabel->hasFocus());
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("saveRequiredNotification")) == nullptr);
    QVERIFY(!menu->isVisible());
    QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, filePathLabel->height() / 2));
    QTRY_VERIFY(menu->isVisible());
    QVERIFY(renameAction->isEnabled());
    QVERIFY(reloadAction->isEnabled());
    QVERIFY(reloadEncodingMenu->isEnabled());
    QVERIFY(openFolderAction->isEnabled());
    QVERIFY(menu->property("notexSymmetricTextMargins").toBool());
    QCOMPARE(menu->property("notexMenuSymmetricContentMargin").toInt(), 15);
    const QRect longestActionGeometry = menu->actionGeometry(openFolderAction);
    const int textInset = menu->property("notexMenuItemHorizontalInset").toInt() +
                          menu->property("notexMenuContentPadding").toInt();
    const QFont visualMenuFont = menu->property("notexMenuVisualFont").value<QFont>();
    const int longestTextWidth =
        qCeil(QFontMetricsF(visualMenuFont).horizontalAdvance(openFolderAction->text()));
    const int rightTextInset = longestActionGeometry.width() - textInset - longestTextWidth;
    QVERIFY2(rightTextInset >= textInset - 1,
             qPrintable(QStringLiteral("Отступы названия: слева %1 px, справа %2 px")
                            .arg(textInset)
                            .arg(rightTextInset)));

    copyPathAction->trigger();
    QCOMPARE(QApplication::clipboard()->text(),
             QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath()));
    copyNameAction->trigger();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("document.txt"));

    QVERIFY(QFile::remove(path));
    QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, filePathLabel->height() / 2));
    QTRY_VERIFY(menu->isVisible());
    QVERIFY(!renameAction->isEnabled());
    QVERIFY(!reloadAction->isEnabled());
    QVERIFY(!reloadEncodingMenu->isEnabled());
    QVERIFY(openFolderAction->isEnabled());
    menu->hide();
}

void MainWindowTests::detectsFileChangesWhileInstallingLoadedText() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("during-load.txt"));
    const auto write = [&path](const QByteArray& bytes) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    };
    QVERIFY(write("one"));
    MainWindow window;
    notex::application::ApplicationController controller(window);
    auto* indicator = window.findChild<QLabel*>(QStringLiteral("fileChangeLabel"));
    QVERIFY(indicator);
    // Воспроизводим внешнюю запись между чтением и подключением наблюдателя
    // без фонового потока и зависимости от времени загрузки.
    bool changed = false;
    const auto connection =
        connect(&window, &QWidget::windowTitleChanged, &window, [&](const QString& title) {
            if (!changed && title.contains(QStringLiteral("during-load")))
                changed = write("second");
        });
    controller.initialize({path});
    disconnect(connection);
    QVERIFY(changed);
    QCOMPARE(window.documentText(), QStringLiteral("one"));
    QVERIFY(!indicator->isHidden());
    auto* editor = window.activeDocument()->editor();
    connect(
        editor, &QTextEdit::textChanged, &window, [&] { QVERIFY(write("third version")); },
        Qt::SingleShotConnection);
    emit window.fileReloadRequested();
    QCOMPARE(window.documentText(), QStringLiteral("second"));
    QVERIFY(!indicator->isHidden());
    emit window.fileReloadRequested();
    QCOMPARE(window.documentText(), QStringLiteral("third version"));
    QVERIFY(indicator->isHidden());
}

void MainWindowTests::externalFileChanges() {
    using namespace notex::core;
    using namespace notex::ui;
    const auto original = qApp->property(kStatusBarSettingsProperty);
    const auto restore =
        qScopeGuard([&] { qApp->setProperty(kStatusBarSettingsProperty, original); });
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("document.txt"));
    DocumentFile file;
    const auto write = [&](const QString& text) {
        return file.save(path, text, TextEncoding::Utf8, LineEnding::Lf).success;
    };
    QVERIFY(write(QStringLiteral("first")));
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({path});
    auto* document = window.activeDocument();
    auto* indicator = window.findChild<QLabel*>(QStringLiteral("fileChangeLabel"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("fileChangeMenu"));
    QVERIFY(document && indicator && menu);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(indicator->isHidden());
    QVERIFY(write(QStringLiteral("second")));
    QTRY_VERIFY(indicator->isVisible());
    auto* notice = window.findChild<QWidget*>(QStringLiteral("fileAlreadyOpenNotification"));
    QVERIFY(notice);
    QTRY_VERIFY(notice->isVisible());
    QCOMPARE(notice->accessibleName(), QStringLiteral("Файл изменён на диске"));
    QCOMPARE(window.documentText(), QStringLiteral("first"));
    QVERIFY(indicator->toolTip().contains(QStringLiteral("меню")));
    QTest::mouseClick(indicator, Qt::LeftButton);
    QVERIFY(QTest::qWaitForWindowExposed(menu));
    QCOMPARE(menu->actions().size(), 1);
    QCOMPARE(menu->actions().first()->text(), QStringLiteral("Перезагрузить с диска"));
    menu->setActiveAction(menu->actions().first());
    QTest::keyClick(menu, Qt::Key_Return);
    QCOMPARE(window.documentText(), QStringLiteral("second"));
    QVERIFY(indicator->isHidden());
    QVERIFY(!notice->isVisible());

    window.addUntitledDocument();
    QFile external(path);
    QVERIFY(external.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(external.write("third"), 5);
    external.close();
    QTest::qWait(150);
    QVERIFY(indicator->isHidden());
    QVERIFY(!notice->isVisible());
    window.activateDocument(document);
    QTRY_VERIFY(indicator->isVisible());
    QTRY_VERIFY(notice->isVisible());
    auto settings = statusBarSettings(*qApp);
    settings.reloadOnClick = true;
    settings.showPath = false;
    setStatusBarSettings(*qApp, settings);
    QVERIFY(indicator->isVisible());
    QVERIFY(indicator->toolTip().contains(QStringLiteral("перезагрузить")));
    QTest::keyClick(indicator, Qt::Key_Space);
    QVERIFY(!menu->isVisible());
    QCOMPARE(window.documentText(), QStringLiteral("third"));
    QVERIFY(indicator->isHidden());

    QVERIFY(QFile::remove(path));
    QTest::qWait(150);
    QVERIFY(write(QStringLiteral("replacement")));
    QTRY_VERIFY(indicator->isVisible());
    QTest::mouseClick(indicator, Qt::LeftButton);
    QCOMPARE(window.documentText(), QStringLiteral("replacement"));
    QVERIFY(indicator->isHidden());
    document->editor()->insertPlainText(QStringLiteral("local"));
    emit window.saveRequested();
    QTest::qWait(200);
    QVERIFY(!document->isModified());
    QVERIFY(indicator->isHidden());
    QVERIFY(write(QStringLiteral("external")));
    QTRY_VERIFY(indicator->isVisible());
    document->editor()->insertPlainText(QStringLiteral("!"));
    const auto edited = window.documentText();
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        QVERIFY(dialog && dialog->isVisible());
        QTest::keyClick(dialog, Qt::Key_Escape);
    });
    QTest::mouseClick(indicator, Qt::LeftButton);
    QCOMPARE(window.documentText(), edited);
    QVERIFY(document->isModified());
    QVERIFY(indicator->isVisible());
    emit window.saveRequested();
    QTest::qWait(150);
    QVERIFY(indicator->isHidden());

    window.fileRenameRequested(QStringLiteral("renamed.txt"));
    QVERIFY(write(QStringLiteral("old path")));
    QTest::qWait(150);
    QVERIFY(indicator->isHidden());
    const auto renamed = directory.filePath(QStringLiteral("renamed.txt"));
    QVERIFY(
        file.save(renamed, QStringLiteral("new path"), TextEncoding::Utf8, LineEnding::Lf).success);
    QTRY_VERIFY(indicator->isVisible());
    QTest::mouseClick(indicator, Qt::LeftButton);
    QCOMPARE(window.documentText(), QStringLiteral("new path"));
    QVERIFY(indicator->isHidden());
}

void MainWindowTests::fileChangeIconGeometry() {
    using namespace notex::ui;
    const auto original = qApp->property(kStatusBarSettingsProperty);
    const auto restore = qScopeGuard([&] {
        qApp->setProperty(kStatusBarSettingsProperty, original);
        setApplicationThemeMode(*qApp, ApplicationThemeMode::Light);
    });
    MainWindow window;
    auto* document = window.addUntitledDocument();
    window.setFilePath(QStringLiteral("пример.txt"));
    auto* bar = window.statusBar();
    auto* icon = bar->findChild<QLabel*>(QStringLiteral("fileChangeLabel"));
    auto* path = bar->findChild<QLabel*>(QStringLiteral("filePathLabel"));
    QVERIFY(icon && path);
    window.resize(900, 440);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.setFileChangedOnDisk(document, true);
    const QDir output(notex::test::testArtifactDirectory());
    for (bool right : {false, true}) {
        if (right) {
            setApplicationThemeMode(*qApp, ApplicationThemeMode::Dark);
            StatusBarSettings settings;
            settings.pathOnRight = true;
            setStatusBarSettings(*qApp, settings);
            QFont font = bar->font();
            font.setPixelSize(16);
            window.restoreSettings(
                {{QStringLiteral("statusBar"), QVariantMap{{QStringLiteral("font"), font}}}});
            window.setFilePath(QStringLiteral("Документы/").repeated(15) +
                               QStringLiteral("пример.txt"));
            window.resize(680, window.height());
            QCoreApplication::processEvents();
            QTest::mouseMove(icon);
        }
        QTest::qWait(250);
        QVERIFY(icon->isVisible());
        QVERIFY(icon->geometry().right() < path->x());
        const auto image = bar->grab().toImage();
        QVERIFY(image.save(output.filePath(right ? QStringLiteral("change-right.png")
                                                 : QStringLiteral("change-left.png"))));
        const qreal scale = image.devicePixelRatio();
        const int left = qRound(icon->x() * scale);
        const int end = qRound((icon->x() + icon->width()) * scale);
        QRect blue;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = left; x < end; ++x) {
                const QColor c = image.pixelColor(x, y);
                if (c.blue() - c.red() > 90)
                    blue |= QRect(x, y, 1, 1);
            }
        }
        QVERIFY(!blue.isEmpty());
        const int dx = (blue.left() - left) - (end - blue.right() - 1);
        const int dy = blue.top() - (image.height() - blue.bottom() - 1);
        qInfo() << scale << blue << dx << dy;
        QVERIFY(qAbs(dx) <= 1);
        QVERIFY(qAbs(dy) <= 1);
    }
}

void MainWindowTests::reloadFileFromStatusBar() {
    using namespace notex::core;
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("document.txt"));
    DocumentFile file;
    QVERIFY(file.save(path, QStringLiteral("original\ntext"), TextEncoding::Utf8, LineEnding::Crlf)
                .success);

    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({path});
    auto* document = window.activeDocument();
    QVERIFY(document);
    window.setDocumentPinned(document, true);
    auto* editor = document->editor();
    editor->moveCursor(QTextCursor::End);
    const int cursorPosition = editor->textCursor().position();
    auto* filePathLabel = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("statusFilePathMenu"));
    auto* reloadAction = window.findChild<QAction*>(QStringLiteral("reloadFileAction"));
    QVERIFY(filePathLabel && menu && reloadAction);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto prepareReload = [&] {
        QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                          QPoint(20, filePathLabel->height() / 2));
        if (!QTest::qWaitForWindowExposed(menu) || !reloadAction->isEnabled()) {
            return false;
        }
        menu->setActiveAction(reloadAction);
        return true;
    };

    const QString diskText = QStringLiteral("updated content\nfrom disk");
    QVERIFY(file.save(path, diskText, TextEncoding::Utf8Bom, LineEnding::Lf).success);
    QVERIFY(prepareReload());
    QTest::keyClick(menu, Qt::Key_Return);
    QCOMPARE(window.documentCount(), 1);
    QCOMPARE(window.activeDocument(), document);
    QVERIFY(document->isPinned());
    QCOMPARE(document->state().filePath(), path);
    QCOMPARE(document->state().encoding(), TextEncoding::Utf8Bom);
    QCOMPARE(document->state().lineEnding(), LineEnding::Lf);
    QCOMPARE(editor->toPlainText(), diskText);
    QCOMPARE(editor->textCursor().position(), cursorPosition);
    QVERIFY(!document->isModified());

    const auto expectReloadError = [&](const QString& detail) {
        bool sawError = false;
        QTimer inspectMessage;
        inspectMessage.setSingleShot(true);
        connect(&inspectMessage, &QTimer::timeout, &window, [&] {
            auto* dialog = window.findChild<InAppMessageDialog*>();
            QVERIFY(dialog && dialog->isVisible());
            const auto close = qScopeGuard([&] { QTest::keyClick(dialog, Qt::Key_Escape); });
            auto* title = dialog->findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
            auto* message = dialog->findChild<QLabel*>(QStringLiteral("inAppMessageText"));
            QVERIFY(title && message);
            QCOMPARE(title->text(), QString::fromUtf8("Не удалось перезагрузить файл"));
            QVERIFY(message->text().contains(detail));
            sawError = true;
        });
        QVERIFY(prepareReload());
        inspectMessage.start(0);
        QTest::keyClick(menu, Qt::Key_Return);
        QVERIFY(sawError);
    };

    editor->insertPlainText(QStringLiteral(" local edit "));
    const QString editedText = editor->toPlainText();
    expectReloadError(QString::fromUtf8("Сначала сохраните изменения"));
    QCOMPARE(editor->toPlainText(), editedText);
    QVERIFY(document->isModified());
    editor->undo();
    QVERIFY(!document->isModified());

    QFile invalidFile(path);
    QVERIFY(invalidFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(invalidFile.write(QByteArray::fromHex("fffe00")), 3);
    invalidFile.close();
    expectReloadError(QString::fromUtf8("некорректный текст"));
    QCOMPARE(editor->toPlainText(), diskText);
    QCOMPARE(document->state().encoding(), TextEncoding::Utf8Bom);
    QCOMPARE(document->state().lineEnding(), LineEnding::Lf);
    QVERIFY(!document->isModified());

    QFile legacyFile(path);
    QVERIFY(legacyFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(legacyFile.write(QByteArray::fromHex("63802063e0")), 5);
    legacyFile.close();
    QVERIFY(prepareReload());
    auto* reloadEncodingMenu = menu->findChild<QMenu*>(QStringLiteral("reloadEncodingMenu"));
    QVERIFY(reloadEncodingMenu && reloadEncodingMenu->isEnabled());
    menu->setActiveAction(reloadEncodingMenu->menuAction());
    QTest::keyClick(menu, Qt::Key_Right);
    QTRY_VERIFY(reloadEncodingMenu->isVisible());
    reloadEncodingMenu->setActiveAction(reloadEncodingMenu->actions().at(5));
    QTest::keyClick(reloadEncodingMenu, Qt::Key_Return);
    QCOMPARE(editor->toPlainText(), QStringLiteral("c€ cà"));
    QCOMPARE(document->state().encoding(), TextEncoding::Windows1252);
    QVERIFY(!document->isModified());
    QVERIFY(legacyFile.open(QIODevice::ReadOnly));
    QCOMPARE(legacyFile.readAll(), QByteArray::fromHex("63802063e0"));
}

void MainWindowTests::unsavedChangesUseInAppCard() {
    using namespace notex::ui;
    MainWindow window;
    DocumentView* document = window.addUntitledDocument();
    document->setDisplayName(QString::fromUtf8("Заметки & планы.txt"));
    document->editor()->setPlainText(
        QString::fromUtf8("План на сегодня\n\nЗаписать идеи и задачи."));
    document->setModified(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    document->editor()->setFocus();
    const QString textBefore = window.documentText();
    const QImage before = window.grab().toImage();
    const QPalette editorPalette = document->editor()->palette();
    QSignalSpy newSpy(&window, &MainWindow::newRequested);
    QLineEdit independentEditor;
    independentEditor.show();
    window.activateWindow();

    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        const auto cancel = qScopeGuard([&] {
            if (dialog) {
                QTest::keyClick(dialog, Qt::Key_Escape);
            }
        });
        QVERIFY(dialog != nullptr);
        QVERIFY(dialog->isVisible());
        QVERIFY(!dialog->isWindow());
        QCOMPARE(dialog->parentWidget(), &window);
        QCOMPARE(dialog->geometry(), window.rect());
        QVERIFY(window.isEnabled());
        QVERIFY(document->editor()->isEnabled());
        QCOMPARE(document->editor()->palette(), editorPalette);
        QVERIFY(document->editor()->graphicsEffect() == nullptr);
        QTest::keyClicks(&independentEditor, "another window");
        QCOMPARE(independentEditor.text(), QStringLiteral("another window"));
        const auto* label = dialog->findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QVERIFY(label != nullptr);
        QCOMPARE(label->textFormat(), Qt::PlainText);
        QVERIFY(label->text().contains(document->displayName()));
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            QVERIFY(qobject_cast<QMessageBox*>(widget) == nullptr);
        }

        QWidget* card = dialog->findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        QVERIFY(card != nullptr);
        QVERIFY((card->geometry().center() - dialog->rect().center()).manhattanLength() <= 2);
        auto* animation = dialog->findChild<QVariantAnimation*>(
            QStringLiteral("inAppMessageAppearanceAnimation"));
        QVERIFY(animation);
        animation->setCurrentTime(animation->duration());
        const QImage after = window.grab().toImage();
        const int dpr = qRound(window.devicePixelRatioF());
        const QRect backgroundArea(15 * dpr, 170 * dpr, 100 * dpr, 80 * dpr);
        QImage expectedBackground = before.copy(backgroundArea);
        QPainter painter(&expectedBackground);
        QColor whiteOverlay(Qt::white);
        whiteOverlay.setAlphaF(0.5);
        painter.fillRect(expectedBackground.rect(), whiteOverlay);
        painter.end();
        QCOMPARE(after.copy(backgroundArea), expectedBackground);
        QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                       .filePath(QStringLiteral("in-app-message-preview.png"))));

        QTest::mouseClick(document->editor()->viewport(), Qt::LeftButton, Qt::NoModifier,
                          QPoint(15, 30));
        QTest::keyClicks(document->editor(), "background edit");
        QTest::keyClick(document->editor(), Qt::Key_T, Qt::ControlModifier);
        QTest::keyClick(document->editor(), Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(window.documentText(), textBefore);
        QCOMPARE(newSpy.count(), 0);
        QVERIFY(dialog->isVisible());
        window.resize(760, 540);
        QCoreApplication::processEvents();
        QCOMPARE(dialog->geometry(), window.rect());
        QVERIFY((card->geometry().center() - dialog->rect().center()).manhattanLength() <= 2);
        QVERIFY(dialog->rect().contains(card->geometry()));
        for (const QAbstractButton* button : dialog->findChildren<QAbstractButton*>()) {
            QVERIFY(button->height() >= button->minimumSizeHint().height());
        }
    });
    QCOMPARE(window.askAboutUnsavedChanges(), UnsavedChoice::Cancel);
    QCOMPARE(window.documentText(), textBefore);
    QVERIFY(document->isModified());
    QCOMPARE(QApplication::focusWidget(), document->editor());
}

void MainWindowTests::inAppMessageClearsStatusHoverAndPreservesWindowButtons_data() {
    QTest::addColumn<bool>("dim");
    QTest::addColumn<bool>("blur");
    QTest::newRow("without-effects") << false << false;
    QTest::newRow("dim") << true << false;
    QTest::newRow("blur") << false << true;
    QTest::newRow("dim-and-blur") << true << true;
}

void MainWindowTests::inAppMessageClearsStatusHoverAndPreservesWindowButtons() {
    QFETCH(bool, dim);
    QFETCH(bool, blur);
    using namespace notex::ui;
    auto appearance = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    appearance.backdrop.dimEnabled = dim;
    appearance.backdrop.dimColor = Qt::black;
    appearance.backdrop.dimIntensity = 70;
    appearance.backdrop.blurEnabled = blur;
    appearance.backdrop.blurRadius = 15;
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, appearance);
    const auto reset = qScopeGuard([&] {
        setMessageAppearance(*qApp, MessageKind::UnsavedChanges, defaultMessageAppearance(*qApp));
    });
    MainWindow window;
    window.addUntitledDocument();
    window.resize(600, 360);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* titleBar = window.findChild<TitleBar*>();
    QVERIFY(titleBar);
    QList<QWidget*> metrics;
    for (const QString& name : {QStringLiteral("filePathLabel"), QStringLiteral("encodingLabel"),
                                QStringLiteral("lineEndingLabel"), QStringLiteral("zoomLabel")}) {
        auto* metric = window.findChild<QWidget*>(name);
        QVERIFY(metric);
        metrics.append(metric);
    }
    const auto hover = [](QWidget* widget) {
        for (QObject* object : widget->findChildren<QObject*>()) {
            if (auto* delay = dynamic_cast<HoverDelay*>(object)) {
                return delay;
            }
        }
        return static_cast<HoverDelay*>(nullptr);
    };
    QVERIFY(hover(metrics[0]) && hover(metrics[1]));
    hover(metrics[0])->setHovered(true);
    QTRY_VERIFY(metrics[0]->property("notexHighlighted").toBool());
    hover(metrics[1])->setHovered(true); // Ожидающее наведение тоже должно отмениться.
    const QList<QString> names{QStringLiteral("minimizeButton"), QStringLiteral("maximizeButton"),
                               QStringLiteral("closeButton")};
    const QList<WindowFrameArea> areas{WindowFrameArea::MinimizeButton,
                                       WindowFrameArea::MaximizeButton,
                                       WindowFrameArea::CloseButton};
    QList<QImage> expected;
    for (int index = 0; index < names.size(); ++index) {
        auto* button = window.findChild<QPushButton*>(names[index]);
        QVERIFY(button);
        expected.append(button->grab().toImage().convertToFormat(QImage::Format_ARGB32));
    }
    bool checked = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        const auto cancel = qScopeGuard([&] {
            if (dialog) {
                QTest::keyClick(dialog, Qt::Key_Escape);
                auto* animation = dialog->findChild<QVariantAnimation*>(
                    QStringLiteral("inAppMessageAppearanceAnimation"));
                if (animation && animation->state() == QAbstractAnimation::Paused) {
                    animation->resume();
                }
            }
        });
        QVERIFY(dialog);
        auto* animation = dialog->findChild<QVariantAnimation*>(
            QStringLiteral("inAppMessageAppearanceAnimation"));
        QVERIFY(animation);
        animation->setCurrentTime(animation->duration());
        QTest::qWait(30);
        const auto checkStatus = [&] {
            for (QWidget* metric : metrics) {
                const QPoint position = metric->mapTo(&window, QPoint(12, metric->height() / 2));
                // Мышь попадает в покрывающую статус-бар карточку, а не в саму метрику.
                QTest::mouseMove(window.windowHandle(), position);
                const QPoint global = window.mapToGlobal(position);
                QMouseEvent move(QEvent::MouseMove, dialog->mapFromGlobal(global), global,
                                 Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(dialog, &move);
                QTest::qWait(30);
                for (QWidget* candidate : metrics) {
                    QVERIFY(!candidate->property("notexHighlighted").toBool());
                    QVERIFY(!hover(candidate)->active());
                }
            }
        };
        checkStatus();
        // Пересоздание снимка размытия тоже не должно временно возвращать наведение.
        window.resize(640, 400);
        QTest::qWait(50);
        checkStatus();
        auto* backdrop = window.findChild<QWidget*>(QStringLiteral("inAppMessageBackdrop"));
        QVERIFY(backdrop && backdrop->isVisible());
        QCOMPARE(backdrop->geometry(), window.rect());
        QVERIFY(backdrop->testAttribute(Qt::WA_TransparentForMouseEvents));
        for (int index = 0; index < names.size(); ++index) {
            auto* button = window.findChild<QPushButton*>(names[index]);
            QVERIFY(button->isEnabled());
            const QPoint topLeft = button->mapTo(&window, QPoint());
            const qreal dpr = window.devicePixelRatioF();
            const QRect pixels(qRound(topLeft.x() * dpr), qRound(topLeft.y() * dpr),
                               qRound(button->width() * dpr), qRound(button->height() * dpr));
            const QImage rendered =
                window.grab().toImage().copy(pixels).convertToFormat(QImage::Format_ARGB32);
            if (dim || blur) {
                QVERIFY(rendered != expected[index]);
            } else {
                QCOMPARE(rendered, expected[index]);
            }
            const QPoint global = button->mapToGlobal(button->rect().center());
            // Проверяем получателя в своём окне: системный widgetAt зависит от других
            // окон рабочего стола, тогда как QTest адресует события выбранному QWindow.
            QCOMPARE(window.childAt(button->mapTo(&window, button->rect().center())), button);
            QVERIFY(!dialog->mask().contains(dialog->mapFromGlobal(global)));
            // Системный hit-test при перерисовке размытия перепроверяет положение
            // указателя. Он должен быть над кнопкой, а не над строкой состояния.
            QCursor::setPos(global);
            titleBar->setNativeHoveredArea(areas[index]);
            QTRY_VERIFY(button->property("notexDelayedHover").toBool());
            QTRY_VERIFY(window.grab().toImage().copy(pixels).convertToFormat(
                            QImage::Format_ARGB32) != rendered);
        }
        QVERIFY(window.grab().save(
            QDir(notex::test::testArtifactDirectory())
                .filePath(QStringLiteral("message-window-controls-%1.png")
                              .arg(QString::fromLatin1(QTest::currentDataTag())))));
        QTest::keyClick(dialog, Qt::Key_Escape);
        QVERIFY(dialog->isActive());
        animation->pause();
        animation->setCurrentTime(50);
        checkStatus(); // Блокировка сохраняется и в течение 100 мс исчезновения.
        animation->resume();
        checked = true;
    });
    QCOMPARE(window.askAboutUnsavedChanges(), UnsavedChoice::Cancel);
    QVERIFY(checked);
    auto* dialog = window.findChild<InAppMessageDialog*>();
    QVERIFY(dialog && !dialog->isActive());
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("inAppMessageBackdrop"))->isHidden());
    auto* zoom = metrics.constLast();
    QTest::mouseMove(window.windowHandle(), zoom->mapTo(&window, zoom->rect().center()));
    QTRY_VERIFY(zoom->property("notexHighlighted").toBool());
}

void MainWindowTests::inAppMessageAllowsWindowControlActions() {
    using namespace notex::ui;
    MainWindow window;
    auto* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("unsaved text"));
    document->setModified(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* maximize = window.findChild<QPushButton*>(QStringLiteral("maximizeButton"));
    auto* minimize = window.findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    auto* closeButton = window.findChild<QPushButton*>(QStringLiteral("closeButton"));
    QVERIFY(maximize && minimize && closeButton);
    QSignalSpy closeClicked(closeButton, &QPushButton::clicked);
    bool checked = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        const auto cancel = qScopeGuard([&] {
            if (dialog)
                QTest::keyClick(dialog, Qt::Key_Escape);
        });
        QVERIFY(dialog);
        QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier,
                          maximize->mapTo(&window, maximize->rect().center()));
        QTRY_VERIFY(window.isMaximized());
        QVERIFY(dialog->isVisible());
        QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier,
                          maximize->mapTo(&window, maximize->rect().center()));
        QTRY_VERIFY(!window.isMaximized());
        QVERIFY(dialog->isVisible());
        QTRY_COMPARE(window.childAt(minimize->mapTo(&window, minimize->rect().center())), minimize);
        QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier,
                          minimize->mapTo(&window, minimize->rect().center()));
        QTRY_VERIFY(window.isMinimized());
        QVERIFY(!dialog->isHidden());
        window.showNormal();
        window.activateWindow();
        QTRY_VERIFY(dialog->isVisible());
        QTRY_COMPARE(window.childAt(closeButton->mapTo(&window, closeButton->rect().center())),
                     closeButton);
        QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier,
                          closeButton->mapTo(&window, closeButton->rect().center()));
        QCOMPARE(closeClicked.count(), 1);
        QTRY_VERIFY(!dialog->isVisible());
        QVERIFY(window.isVisible());
        checked = true;
    });
    QCOMPARE(window.askAboutUnsavedChanges(), UnsavedChoice::Cancel);
    QVERIFY(checked);
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("unsaved text"));
    QVERIFY(document->isModified());
}

void MainWindowTests::inAppDialogChoicesAndKeyboard_data() {
    QTest::addColumn<int>("action");
    QTest::addColumn<int>("choice");
    using notex::ui::UnsavedChoice;
    QTest::newRow("save") << 0 << static_cast<int>(UnsavedChoice::Save);
    QTest::newRow("discard") << 1 << static_cast<int>(UnsavedChoice::Discard);
    QTest::newRow("cancel") << 2 << static_cast<int>(UnsavedChoice::Cancel);
    QTest::newRow("enter") << 3 << static_cast<int>(UnsavedChoice::Save);
    QTest::newRow("escape") << 4 << static_cast<int>(UnsavedChoice::Cancel);
    QTest::newRow("tab-enter") << 5 << static_cast<int>(UnsavedChoice::Discard);
    QTest::newRow("backtab-enter") << 6 << static_cast<int>(UnsavedChoice::Cancel);
    QTest::newRow("close-again") << 7 << static_cast<int>(UnsavedChoice::Cancel);
}

void MainWindowTests::inAppDialogChoicesAndKeyboard() {
    QFETCH(int, action);
    QFETCH(int, choice);
    using namespace notex::ui;
    MainWindow window;
    DocumentView* document = window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    document->editor()->setFocus();
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        const auto cancel = qScopeGuard([&] {
            if (dialog) {
                QTest::keyClick(dialog, Qt::Key_Escape);
            }
        });
        QVERIFY(dialog != nullptr);
        if (action <= 2) {
            auto* button = dialog->findChild<QAbstractButton*>(
                QStringLiteral("inAppMessageButton%1").arg(action));
            QVERIFY(button != nullptr);
            QTest::mouseClick(button, Qt::LeftButton);
        } else if (action == 3) {
            QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
        } else if (action == 4) {
            QTest::keyClick(dialog, Qt::Key_Escape);
        } else if (action == 7) {
            QVERIFY(!window.close());
        } else {
            QTest::keyClick(QApplication::focusWidget(),
                            action == 5 ? Qt::Key_Tab : Qt::Key_Backtab);
            QVERIFY(dialog->isAncestorOf(QApplication::focusWidget()));
            QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
        }
    });
    QCOMPARE(static_cast<int>(window.askAboutUnsavedChanges()), choice);
    QVERIFY(window.isVisible());
    QVERIFY(window.findChild<InAppMessageDialog*>()->isHidden());
    QCOMPARE(QApplication::focusWidget(), document->editor());
}

void MainWindowTests::inAppDialogAdaptsAndCanBeReused() {
    using notex::ui::InAppMessageDialog;
    QWidget host;
    host.resize(380, 300);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    InAppMessageDialog dialog(&host);
    const QString longMessage =
        QString::fromUtf8("<b>Длинное имя & текст сообщения</b> ").repeated(40);
    QTimer::singleShot(0, &host, [&] {
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        QWidget* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        QVERIFY(card != nullptr);
        QVERIFY(host.rect().contains(card->geometry()));
        auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("inAppMessageScrollArea"));
        QVERIFY(area != nullptr);
        QTRY_VERIFY(area->verticalScrollBar()->isVisible());
        QVERIFY(area->verticalScrollBar()->maximum() > 0);
        const auto* text = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QCOMPARE(text->text(), longMessage);
        QCOMPARE(text->textFormat(), Qt::PlainText);
        auto* first = dialog.findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton1"));
        auto* second = dialog.findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton2"));
        QVERIFY(first != nullptr);
        QVERIFY(second != nullptr);
        QVERIFY(first->geometry().bottom() < second->geometry().top());
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Длинное сообщение"), longMessage,
                         {{QString::fromUtf8("Подтвердить изменения"), 1},
                          {QString::fromUtf8("Отменить действие"), 2}},
                         1, 2),
             2);

    host.resize(700, 450);
    QTimer::singleShot(0, &host, [&] {
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        QCOMPARE(dialog.findChildren<QAbstractButton*>().size(), 1);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Информация"), QString::fromUtf8("Короткий текст"),
                         {{QString::fromUtf8("Понятно"), 10}}, 10, 20),
             10);
}

void MainWindowTests::inAppChoicePreservesDocumentCloseBehavior_data() {
    QTest::addColumn<int>("choice");
    QTest::newRow("save") << static_cast<int>(notex::ui::UnsavedChoice::Save);
    QTest::newRow("discard") << static_cast<int>(notex::ui::UnsavedChoice::Discard);
    QTest::newRow("cancel") << static_cast<int>(notex::ui::UnsavedChoice::Cancel);
}

void MainWindowTests::inAppChoicePreservesDocumentCloseBehavior() {
    QFETCH(int, choice);
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("document.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("original"), 8);
    file.close();
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({path});
    DocumentView* document = window.activeDocument();
    document->editor()->setPlainText(QStringLiteral("edited"));
    document->setModified(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        const auto cancel = qScopeGuard([&] {
            if (dialog) {
                QTest::keyClick(dialog, Qt::Key_Escape);
            }
        });
        QVERIFY(dialog != nullptr);
        auto* button =
            dialog->findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton%1").arg(choice));
        QVERIFY(button != nullptr);
        QTest::mouseClick(button, Qt::LeftButton);
    });
    window.documentCloseRequested(document);
    QCOMPARE(window.documentCount(), 1);
    if (choice == static_cast<int>(UnsavedChoice::Cancel)) {
        QCOMPARE(window.activeDocument(), document);
        QVERIFY(document->isModified());
        QCOMPARE(window.documentText(), QStringLiteral("edited"));
    } else {
        QVERIFY(!window.isVisible());
        QCOMPARE(window.activeDocument(), document);
        QCOMPARE(document->state().filePath(), path);
    }
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), choice == static_cast<int>(UnsavedChoice::Save)
                                 ? QByteArray("edited")
                                 : QByteArray("original"));
}

void MainWindowTests::inAppSaveFailureKeepsUnsavedDocument_data() {
    using Encoding = notex::core::TextEncoding;
    QTest::addColumn<Encoding>("encoding");
    QTest::addColumn<QString>("codecName");
    QTest::newRow("windows-1251") << Encoding::Windows1251 << QStringLiteral("Windows-1251");
    QTest::newRow("windows-1252") << Encoding::Windows1252 << QStringLiteral("Windows-1252");
}

void MainWindowTests::inAppSaveFailureKeepsUnsavedDocument() {
    using namespace notex::ui;
    QFETCH(notex::core::TextEncoding, encoding);
    QFETCH(QString, codecName);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("document.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("original"), 8);
    file.close();
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({path});
    DocumentView* document = window.activeDocument();
    const QString text = QString::fromUtf8("Несохранённый текст 😀");
    document->editor()->setPlainText(text);
    document->setModified(true);
    window.encodingChangeRequested(encoding);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    bool sawError = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        const auto cancel = qScopeGuard([&] {
            if (dialog) {
                QTest::keyClick(dialog, Qt::Key_Escape);
            }
        });
        QVERIFY(dialog != nullptr);
        auto* save = dialog->findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton0"));
        QVERIFY(save != nullptr);
        const auto inspectSaveError = [&] {
            auto* message = window.findChild<InAppMessageDialog*>();
            const auto cancel = qScopeGuard([&] {
                if (message) {
                    QTest::keyClick(message, Qt::Key_Escape);
                }
            });
            QVERIFY(message != nullptr);
            const auto* label = message->findChild<QLabel*>(QStringLiteral("inAppMessageText"));
            QVERIFY(label != nullptr);
            sawError = label->text().contains(codecName);
            auto* ok = message->findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton0"));
            QVERIFY(ok != nullptr);
            QTest::mouseClick(ok, Qt::LeftButton);
        };
        QTest::mouseClick(save, Qt::LeftButton);
        auto* animation = dialog->findChild<QVariantAnimation*>(
            QStringLiteral("inAppMessageAppearanceAnimation"));
        QVERIFY(animation);
        // Следующее сообщение появляется после завершения исчезновения подтверждения.
        connect(
            animation, &QVariantAnimation::finished, &window,
            [&window, inspectSaveError] { QTimer::singleShot(0, &window, inspectSaveError); },
            Qt::SingleShotConnection);
    });
    window.documentCloseRequested(document);
    QVERIFY(sawError);
    QCOMPARE(window.documentCount(), 1);
    QCOMPARE(window.activeDocument(), document);
    QCOMPARE(window.documentText(), text);
    QVERIFY(document->isModified());
    QCOMPARE(document->state().filePath(), path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("original"));
}

void MainWindowTests::goToLineUsesPanel() {
    using namespace notex::ui;
    MainWindow window;
    DocumentView* document = window.addUntitledDocument();
    document->editor()->setPlainText(QString::fromUtf8("Первая строка\nВторая\nТретья\nЧетвёртая"));
    document->editor()->setTextCursor(
        QTextCursor(document->editor()->document()->findBlockByNumber(1)));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* action = window.findChild<QAction*>(QStringLiteral("goToAction"));
    auto* command = window.findChild<QToolButton*>(QStringLiteral("goToLineCommandButton"));
    QVERIFY(action && command);
    QVERIFY(!command->icon().isNull());
    action->trigger();
    auto* panel = window.findChild<DocumentActionPanel*>(QStringLiteral("goToLinePanel"));
    QVERIFY(panel && panel->isVisible());
    QVERIFY(!panel->isWindow());
    QVERIFY(QApplication::activeModalWidget() == nullptr);
    QVERIFY(window.findChild<InAppMessageDialog*>() == nullptr);
    auto* input = panel->findChild<QLineEdit*>(QStringLiteral("goToLineEdit"));
    auto* accept = panel->findChild<QAbstractButton*>(QStringLiteral("goToLineSubmitButton"));
    QVERIFY(input && accept);
    QCOMPARE(input->selectedText(), QStringLiteral("2"));
    QTest::qWait(260);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("go-to-line-panel-preview.png"))));
    const QString original = window.documentText();
    input->clear();
    QVERIFY(!accept->isEnabled());
    QTest::keyClick(input, Qt::Key_Return);
    QVERIFY(panel->isVisible());
    input->setText(QStringLiteral("5"));
    QVERIFY(!accept->isEnabled());
    document->editor()->append(QStringLiteral("Пятая"));
    QVERIFY(accept->isEnabled());
    input->setText(QStringLiteral("3"));
    QTest::keyClick(input, Qt::Key_Return);
    QVERIFY(!panel->isVisible());
    QCOMPARE(document->editor()->textCursor().blockNumber(), 2);
    QCOMPARE(window.documentText(), original + QString::fromUtf8("\nПятая"));
    QVERIFY(document->editor()->hasFocus());
    action->trigger();
    input->setText(QStringLiteral("1"));
    QTest::keyClick(input, Qt::Key_Escape);
    QTRY_VERIFY(!panel->isVisible());
    QCOMPARE(document->editor()->textCursor().blockNumber(), 2);
    action->trigger();
    window.findChild<QAction*>(QStringLiteral("findAction"))->trigger();
    QVERIFY(!panel->isVisible());
    auto* find = window.findChild<FindReplaceDialog*>();
    QVERIFY(find->isVisible());
    action->trigger();
    QVERIFY(!find->isVisible());
    QVERIFY(panel->isVisible());
    window.addUntitledDocument();
    QVERIFY(!panel->isVisible());
}

void MainWindowTests::renameSelectsBaseName_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("selected");
    QTest::newRow("extension") << QString::fromUtf8("Моя заметка.txt")
                               << QString::fromUtf8("Моя заметка");
    QTest::newRow("multiple-dots")
        << QStringLiteral("archive.tar.gz") << QStringLiteral("archive.tar");
    QTest::newRow("no-extension") << QStringLiteral("LICENSE") << QStringLiteral("LICENSE");
    QTest::newRow("dot-file") << QStringLiteral(".gitignore") << QStringLiteral(".gitignore");
}

void MainWindowTests::documentPanelsBelongToTheirTabs() {
    using namespace notex::ui;
    MainWindow window;
    DocumentView* first =
        window.addDocument(QStringLiteral("alpha\nbeta\ngamma"), QStringLiteral("Первый"), {},
                           notex::core::TextEncoding::Utf8, notex::core::LineEnding::Crlf);
    DocumentView* second = window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* find = window.findChild<FindReplaceDialog*>();
    auto* line = window.findChild<DocumentActionPanel*>(QStringLiteral("goToLinePanel"));
    auto* query = window.findChild<QLineEdit*>(QStringLiteral("findTextEdit"));
    auto* replacement = window.findChild<QLineEdit*>(QStringLiteral("replaceTextEdit"));
    auto* lineInput = line->findChild<QLineEdit*>(QStringLiteral("goToLineEdit"));
    auto* replaceAction = window.findChild<QAction*>(QStringLiteral("replaceAction"));
    auto* goAction = window.findChild<QAction*>(QStringLiteral("goToAction"));
    auto* closeOnSwitch =
        window.findChild<QAction*>(QStringLiteral("closeDocumentPanelsOnSwitchAction"));
    QVERIFY(find && line && query && replacement && replaceAction && goAction && closeOnSwitch);
    QVERIFY(!closeOnSwitch->isChecked());
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    auto* check = settings->findChild<QCheckBox*>(
        QStringLiteral("settingsCloseDocumentPanelsOnSwitchCheckBox"));
    QVERIFY(check);

    window.activateDocument(first);
    replaceAction->trigger();
    QCoreApplication::processEvents();
    query->setText(QStringLiteral("alpha"));
    replacement->setText(QStringLiteral("first replacement"));
    first->editor()->setSearchHighlights(QStringLiteral("alpha"), false, false);
    window.activateDocument(second);
    QVERIFY(!find->isVisible());
    QVERIFY(!line->isVisible());
    QVERIFY(query->text().isEmpty());
    replaceAction->trigger();
    QCoreApplication::processEvents();
    query->setText(QStringLiteral("second query"));
    replacement->setText(QStringLiteral("second replacement"));
    window.activateDocument(first);
    QVERIFY(find->isVisible());
    QCOMPARE(query->text(), QStringLiteral("alpha"));
    QCOMPARE(replacement->text(), QStringLiteral("first replacement"));
    QVERIFY(find->documentState().expanded);
    QVERIFY(!first->editor()->document()->firstBlock().layout()->formats().isEmpty());
    window.activateDocument(first);
    QVERIFY(find->isVisible());
    goAction->trigger();
    QCoreApplication::processEvents();
    lineInput->setText(QStringLiteral("3"));
    window.activateDocument(second);
    QVERIFY(find->isVisible());
    QVERIFY(!line->isVisible());
    QCOMPARE(query->text(), QStringLiteral("second query"));
    window.activateDocument(first);
    QVERIFY(!find->isVisible());
    QVERIFY(line->isVisible());
    QCOMPARE(lineInput->text(), QStringLiteral("3"));
    QTest::qWait(220);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("document-panels-first.png"))));
    window.activateDocument(second);
    QTest::qWait(220);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("document-panels-second.png"))));

    check->setChecked(true);
    QVERIFY(closeOnSwitch->isChecked());
    window.activateDocument(first);
    QVERIFY(!line->isVisible());
    goAction->trigger();
    QCoreApplication::processEvents();
    lineInput->setText(QStringLiteral("2"));
    window.activateDocument(second);
    window.activateDocument(first);
    QVERIFY(!line->isVisible());
    replaceAction->trigger();
    QCoreApplication::processEvents();
    window.activateDocument(second);
    window.activateDocument(first);
    QVERIFY(!find->isVisible());
    QCOMPARE(query->text(), QStringLiteral("alpha"));
    check->setChecked(false);
    replaceAction->trigger();
    QCoreApplication::processEvents();
    window.activateDocument(second);
    window.activateDocument(first);
    QVERIFY(find->isVisible());
    QTest::keyClick(find, Qt::Key_Escape);
    window.activateDocument(second);
    window.activateDocument(first);
    QTest::qWait(250);
    QVERIFY(!find->isVisible());
    goAction->trigger();
    QCoreApplication::processEvents();
    window.removeDocument(first);
    QVERIFY(!find->isVisible());
    QVERIFY(!line->isVisible());
    QVERIFY(!query->text().contains(QStringLiteral("alpha")));
}

void MainWindowTests::documentModifiedStateTracksSavedContent() {
    using namespace notex::ui;
    MainWindow window;
    DocumentView* document =
        window.addDocument(QString::fromUtf8("alpha\nbeta\nгамма"), QStringLiteral("test.txt"), {},
                           notex::core::TextEncoding::Utf8, notex::core::LineEnding::Crlf);
    auto* editor = document->editor();
    const QString saved = editor->toPlainText();
    auto* tabs = window.findChild<DocumentTabBar*>();
    QVERIFY(!document->isModified());
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("!"));
    QVERIFY(document->isModified());
    QVERIFY(tabs->tabText(0).startsWith(QLatin1Char('*')));
    editor->undo();
    QVERIFY(!document->isModified());
    QVERIFY(!tabs->tabText(0).startsWith(QLatin1Char('*')));
    editor->redo();
    QVERIFY(document->isModified());
    QTextCursor cursor = editor->textCursor();
    cursor.deletePreviousChar();
    QCOMPARE(editor->toPlainText(), saved);
    QVERIFY(!document->isModified());
    QVERIFY(!tabs->tabText(0).startsWith(QLatin1Char('*')));
    editor->undo();
    QVERIFY(document->isModified());
    editor->redo();
    QVERIFY(!document->isModified());

    editor->setPlainText(QStringLiteral("alpha\nbEta\nгамма"));
    QVERIFY(document->isModified());
    editor->setPlainText(saved);
    QVERIFY(!document->isModified());
    cursor = QTextCursor(editor->document());
    cursor.setPosition(5);
    cursor.insertText(QStringLiteral("\nextra\n"));
    QVERIFY(document->isModified());
    cursor.setPosition(5);
    cursor.setPosition(12, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    QCOMPARE(editor->toPlainText(), saved);
    QVERIFY(!document->isModified());
    editor->setPlainText(QStringLiteral("beta\nalpha\nгамма"));
    QVERIFY(document->isModified());
    editor->setPlainText(saved);
    QVERIFY(!document->isModified());

    cursor = QTextCursor(editor->document());
    cursor.setPosition(0);
    cursor.setPosition(1, QTextCursor::KeepAnchor);
    cursor.insertText(QStringLiteral("A"));
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("!"));
    cursor.setPosition(0);
    cursor.setPosition(1, QTextCursor::KeepAnchor);
    cursor.insertText(QStringLiteral("a"));
    QVERIFY(document->isModified());
    cursor.movePosition(QTextCursor::End);
    cursor.deletePreviousChar();
    QVERIFY(!document->isModified());

    notex::application::ApplicationController controller(window);
    window.encodingChangeRequested(notex::core::TextEncoding::Utf8Bom);
    QVERIFY(document->isModified());
    editor->insertPlainText(QStringLiteral("x"));
    editor->undo();
    QVERIFY(document->isModified());
    window.encodingChangeRequested(notex::core::TextEncoding::Utf8);
    QVERIFY(!document->isModified());
    window.lineEndingChangeRequested(notex::core::LineEnding::Lf);
    QVERIFY(document->isModified());
    window.lineEndingChangeRequested(notex::core::LineEnding::Crlf);
    QVERIFY(!document->isModified());

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    document->state().setFilePath(directory.filePath(QStringLiteral("saved.txt")));
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral(" saved"));
    window.saveRequested();
    QVERIFY(!document->isModified());
    editor->undo();
    QVERIFY(document->isModified());
    editor->redo();
    QVERIFY(!document->isModified());
    editor->setPlainText(saved + QStringLiteral(" saved"));
    QVERIFY(!document->isModified());
    DocumentView* empty = window.addUntitledDocument();
    empty->editor()->insertPlainText(QStringLiteral("new"));
    QVERIFY(empty->isModified());
    empty->editor()->clear();
    QVERIFY(!empty->isModified());
}

void MainWindowTests::controllerClosingLastTab_data() {
    QTest::addColumn<int>("choice");
    QTest::newRow("clean") << -1;
    QTest::newRow("save") << 0;
    QTest::newRow("discard") << 1;
    QTest::newRow("cancel") << 2;
}

void MainWindowTests::controllerClosingLastTab() {
    QFETCH(int, choice);
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("last.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("saved"), 5);
    file.close();
    MainWindow window;
    MainWindow otherWindow;
    notex::application::ApplicationController controller(window);
    controller.initialize({path});
    otherWindow.addUntitledDocument();
    otherWindow.show();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    DocumentView* original = window.activeDocument();
    if (choice >= 0) {
        original->editor()->insertPlainText(QStringLiteral("changed "));
        QTimer::singleShot(0, &window, [&] {
            auto* message = window.findChild<InAppMessageDialog*>();
            QVERIFY(message);
            const auto cancel = qScopeGuard([&] { QTest::keyClick(message, Qt::Key_Escape); });
            auto* button = message->findChild<QAbstractButton*>(
                QStringLiteral("inAppMessageButton%1").arg(choice));
            QVERIFY(button);
            QTest::mouseClick(button, Qt::LeftButton);
        });
    }
    window.documentCloseRequested(original);
    QCOMPARE(window.isVisible(), choice == 2);
    QCOMPARE(window.documentCount(), 1);
    QCOMPARE(window.activeDocument(), original);
    QVERIFY(otherWindow.isVisible());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), choice == 0 ? QByteArray("changed saved") : QByteArray("saved"));
}

void MainWindowTests::renameSelectsBaseName() {
    QFETCH(QString, name);
    QFETCH(QString, selected);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(name));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    notex::ui::MainWindow window;
    window.addDocument({}, name, directory.filePath(name), notex::core::TextEncoding::Utf8,
                       notex::core::LineEnding::Lf);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>(QStringLiteral("renameFileAction"))->trigger();
    auto* input = window.findChild<QLineEdit*>(QStringLiteral("renameFileEdit"));
    QVERIFY(input);
    QCOMPARE(input->text(), name);
    QCOMPARE(input->selectedText(), selected);
    QTest::keyClick(input, Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(input->selectedText(), name);
    window.addUntitledDocument();
    QVERIFY(!input->isVisible());
}

void MainWindowTests::documentPanelsFitAllPositions() {
    using namespace notex::ui;
    const auto original = documentSettings(*qApp);
    const auto appearance = findPanelAppearance(*qApp);
    const auto restore = qScopeGuard([&] {
        setDocumentSettings(*qApp, original);
        setFindPanelFieldFont(*qApp, appearance.fieldFont);
        setFindPanelShadowWidth(*qApp, appearance.shadowWidth);
    });
    MainWindow window;
    auto* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("alpha\nalpha\nbeta"));
    window.resize(810, 460);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* area = window.findChild<QWidget*>(QStringLiteral("documentArea"));
    auto* find = window.findChild<FindReplaceDialog*>();
    auto* line = window.findChild<DocumentActionPanel*>(QStringLiteral("goToLinePanel"));
    auto* replaceAction = window.findChild<QAction*>(QStringLiteral("replaceAction"));
    auto* goToAction = window.findChild<QAction*>(QStringLiteral("goToAction"));
    auto* expansion =
        find->findChild<QVariantAnimation*>(QStringLiteral("findPanelExpansionAnimation"));
    auto* fade = find->findChild<QPropertyAnimation*>(QStringLiteral("findPanelFadeAnimation"));
    auto* findEdit = find->findChild<QLineEdit*>(QStringLiteral("findTextEdit"));
    auto* replaceEdit = find->findChild<QLineEdit*>(QStringLiteral("replaceTextEdit"));
    auto* replaceAll = find->findChild<QAbstractButton*>(QStringLiteral("replaceAllButton"));
    auto* lineInput = line->findChild<QLineEdit*>(QStringLiteral("goToLineEdit"));
    const QDir output(notex::test::testArtifactDirectory());
    const auto areaInWindow = [&] { return QRect(area->mapTo(&window, QPoint()), area->size()); };
    const auto surface = [](const auto* panel) {
        return panel->panelRect().translated(panel->pos());
    };
    const auto checkChildren = [&](const QWidget& panel) {
        const QRect bounds = areaInWindow();
        QVERIFY(bounds.contains(panel.geometry()));
        for (auto* control : panel.findChildren<QWidget*>()) {
            if ((!qobject_cast<QAbstractButton*>(control) && !qobject_cast<QLineEdit*>(control)) ||
                !control->isVisible()) {
                continue;
            }
            QVERIFY2(bounds.contains(QRect(control->mapTo(&window, QPoint()), control->size())),
                     qPrintable(control->objectName()));
            QVERIFY2(control->visibleRegion().contains(control->rect()),
                     qPrintable(control->objectName()));
        }
    };
    const auto checkAxis = [](PanelAlignment alignment, int startGap, int endGap) {
        switch (alignment) {
        case PanelAlignment::Start:
            QCOMPARE(startGap, 24);
            break;
        case PanelAlignment::Center:
            QVERIFY(qAbs(startGap - endGap) <= 1);
            break;
        case PanelAlignment::End:
            QCOMPARE(endGap, 24);
            break;
        }
    };

    auto settings = original;
    const auto checkWidePositions = [&](auto* panel,
                                        DocumentPanelPosition DocumentSettings::* member) {
        const QRect bounds = areaInWindow();
        QCOMPARE(surface(panel).top() - bounds.top(), 24);
        QCOMPARE(bounds.right() - surface(panel).right(), 24);
        for (const auto vertical :
             {PanelAlignment::Start, PanelAlignment::Center, PanelAlignment::End}) {
            for (const auto horizontal :
                 {PanelAlignment::Start, PanelAlignment::Center, PanelAlignment::End}) {
                settings.*member = {vertical, horizontal};
                setDocumentSettings(*qApp, settings);
                const QRect panelSurface = surface(panel);
                checkAxis(vertical, panelSurface.top() - bounds.top(),
                          bounds.bottom() - panelSurface.bottom());
                checkAxis(horizontal, panelSurface.left() - bounds.left(),
                          bounds.right() - panelSurface.right());
                checkChildren(*panel);
            }
        }
    };

    goToAction->trigger();
    QVERIFY(line->isVisible());
    checkWidePositions(line, &DocumentSettings::goToLinePanelPosition);
    replaceAction->trigger();
    QTRY_COMPARE(expansion->state(), QAbstractAnimation::Stopped);
    QVERIFY(replaceEdit->isVisible());
    checkWidePositions(find, &DocumentSettings::findPanelPosition);
    const auto bottomRight = settings.findPanelPosition;
    settings.findPanelPosition = {PanelAlignment::Center, PanelAlignment::Center};
    setDocumentSettings(*qApp, settings);
    QTRY_COMPARE(fade->state(), QAbstractAnimation::Stopped);
    QVERIFY(window.grab().save(output.filePath(QStringLiteral("position-replace-centered.png"))));
    settings.findPanelPosition = bottomRight;
    setDocumentSettings(*qApp, settings);

    QFont largeFont = appearance.fieldFont;
    largeFont.setPixelSize(28);
    setFindPanelFieldFont(*qApp, largeFont);
    setFindPanelShadowWidth(*qApp, 20);
    window.findChild<QAction*>(QStringLiteral("statusBarAction"))->setChecked(false);
    const auto findSize = find->panelRect().size();
    const auto lineSize = line->panelRect().size();
    find->hide();
    window.resize(337, 150);
    QTRY_VERIFY(area->width() >= findSize.width() + 48);
    QTRY_VERIFY(area->height() >= findSize.height() + 48);
    const QSize minimum = window.size();
    replaceAction->trigger();
    QTRY_COMPARE(expansion->state(), QAbstractAnimation::Stopped);
    QCOMPARE(window.size(), minimum);
    QTRY_COMPARE(fade->state(), QAbstractAnimation::Stopped);
    QTRY_VERIFY(areaInWindow().contains(find->geometry()));
    QVERIFY(replaceEdit->isVisible());
    QCOMPARE(find->panelRect().size(), findSize);
    QCOMPARE(findEdit->width(), 206);
    QCOMPARE(findEdit->width(), replaceEdit->width());
    checkChildren(*find);

    findEdit->setText(QStringLiteral("alpha"));
    replaceEdit->setText(QStringLiteral("omega"));
    QVERIFY(replaceAll->isEnabled());
    QTest::mouseClick(replaceAll, Qt::LeftButton);
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("omega\nomega\nbeta"));
    auto* notification = window.findChild<QWidget*>(QStringLiteral("searchNotification"));
    QVERIFY(notification);
    QVERIFY(notification->geometry().bottom() < find->mapToGlobal(find->panelRect().topLeft()).y());
    QVERIFY(window.grab().save(output.filePath(QStringLiteral("position-replace-narrow.png"))));

    goToAction->trigger();
    QTRY_VERIFY(areaInWindow().contains(line->geometry()));
    QCOMPARE(line->panelRect().size(), lineSize);
    QCOMPARE(lineInput->width(), 206);
    checkChildren(*line);
    lineInput->setText(QStringLiteral("3"));
    QTest::keyClick(lineInput, Qt::Key_Return);
    QCOMPARE(document->editor()->textCursor().blockNumber(), 2);
}

void MainWindowTests::actionPanelsFollowAppearanceAndWindow() {
    using namespace notex::ui;
    QTemporaryDir directory;
    MainWindow window;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(QStringLiteral("file.txt")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    window.addDocument({}, QStringLiteral("file.txt"), file.fileName(),
                       notex::core::TextEncoding::Utf8, notex::core::LineEnding::Lf);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* find = window.findChild<FindReplaceDialog*>();
    auto* line = window.findChild<DocumentActionPanel*>(QStringLiteral("goToLinePanel"));
    auto* rename = window.findChild<DocumentActionPanel*>(QStringLiteral("renameFilePanel"));
    window.findChild<QAction*>(QStringLiteral("findAction"))->trigger();
    const QPoint searchCorner = find->panelRect().translated(find->pos()).topRight();
    window.findChild<QAction*>(QStringLiteral("goToAction"))->trigger();
    QCOMPARE(line->panelRect().translated(line->pos()).topRight(), searchCorner);
    window.findChild<QAction*>(QStringLiteral("renameFileAction"))->trigger();
    QVERIFY(line->isVisible() && rename->isVisible());
    const auto checkBottom = [&] {
        const QRect surface = rename->panelRect().translated(rename->pos());
        QCOMPARE(surface.left(), 24);
        QCOMPARE(window.statusBar()->mapTo(&window, QPoint()).y() - surface.bottom() - 1, 24);
        QCOMPARE(window.width() - line->panelRect().translated(line->pos()).right() - 1, 24);
    };
    checkBottom();
    window.resize(1100, 750);
    QTest::qWait(30);
    checkBottom();
    const auto originalAppearance = findPanelAppearance(*qApp);
    const qreal originalRadius = cornerRadius(*qApp, CornerRadiusRole::FindPanel);
    const auto restore = qScopeGuard([&] {
        setFindPanelColor(*qApp, FindPanelColorPart::Background, originalAppearance.background);
        setFindPanelShadowWidth(*qApp, originalAppearance.shadowWidth);
        setFindPanelFieldFont(*qApp, originalAppearance.fieldFont);
        setCornerRadius(*qApp, CornerRadiusRole::FindPanel, originalRadius);
    });
    setFindPanelColor(*qApp, FindPanelColorPart::Background, QColor(Qt::cyan));
    setFindPanelShadowWidth(*qApp, 10);
    setCornerRadius(*qApp, CornerRadiusRole::FindPanel, 15);
    for (QWidget* panel : {static_cast<QWidget*>(find), static_cast<QWidget*>(line),
                           static_cast<QWidget*>(rename)}) {
        QCOMPARE(panel->property("notexFindPanelBackgroundColor").value<QColor>(),
                 QColor(Qt::cyan));
        QCOMPARE(panel->property("notexFindPanelCornerRadius").toReal(), 15);
        QCOMPARE(panel->property("notexFindPanelShadowExtent").toInt(), 10);
    }
    checkBottom();
    auto* input = rename->findChild<QLineEdit*>(QStringLiteral("renameFileEdit"));
    auto* error = rename->findChild<QLabel*>(QStringLiteral("renameFileValidationError"));
    QVERIFY(input && error);
    input->setText(QStringLiteral("folder/file.txt"));
    QTest::qWait(260);
    const auto checkErrorFits = [&] {
        QVERIFY(error->isVisible());
        QCOMPARE(error->y() - input->y() - input->height(), 6);
        QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                       .filePath(QStringLiteral("rename-error-layout-%1-%2.png")
                                                     .arg(error->font().pixelSize())
                                                     .arg(window.width()))));
        QVERIFY2(error->geometry().bottom() <= rename->panelRect().bottom() - 6,
                 qPrintable(QStringLiteral("error %1,%2 input %3,%4 panel %5x%6 surfaceBottom %7")
                                .arg(error->y())
                                .arg(error->height())
                                .arg(input->y())
                                .arg(input->height())
                                .arg(rename->width())
                                .arg(rename->height())
                                .arg(rename->panelRect().bottom())));
    };
    checkErrorFits();
    QFont largerFont = originalAppearance.fieldFont;
    largerFont.setPointSize(18);
    setFindPanelFieldFont(*qApp, largerFont);
    checkErrorFits();
    checkBottom();
    window.resize(400, 750);
    QTest::qWait(30);
    checkErrorFits();
    checkBottom();
    window.findChild<QAction*>(QStringLiteral("statusBarAction"))->setChecked(false);
    QTest::qWait(30);
    QCOMPARE(window.height() - rename->panelRect().translated(rename->pos()).bottom() - 1, 24);
}

void MainWindowTests::renameUsesPanel_data() {
    QTest::addColumn<int>("scenario");
    QTest::addColumn<QString>("newName");
    QTest::addColumn<QString>("errorMessage");
    QTest::newRow("rename") << 0 << QString::fromUtf8("Новое & имя.txt") << QString();
    QTest::newRow("cancel") << 1 << QStringLiteral("cancelled.txt") << QString();
    QTest::newRow("path") << 2 << QStringLiteral("folder/file.txt")
                          << QString::fromUtf8(
                                 "Введите только название файла без пути к другой папке.");
    QTest::newRow("open-file")
        << 3 << QStringLiteral("second.txt")
        << QString::fromUtf8(
               "В этой папке уже есть файл с таким названием. Введите другое название.");
    QTest::newRow("existing-file")
        << 4 << QStringLiteral("occupied.txt")
        << QString::fromUtf8(
               "В этой папке уже есть файл с таким названием. Введите другое название.");
    QTest::newRow("empty") << 5 << QString() << QString::fromUtf8("Введите название файла.");
    QTest::newRow("existing-folder")
        << 6 << QStringLiteral("occupied-folder")
        << QString::fromUtf8(
               "В этой папке уже есть папка с таким названием. Введите другое название.");
}

void MainWindowTests::renameUsesPanel() {
    QFETCH(int, scenario);
    QFETCH(QString, newName);
    QFETCH(QString, errorMessage);
    using namespace notex::ui;
    QTemporaryDir directory(QDir(notex::test::testArtifactDirectory())
                                .filePath(QStringLiteral("message-rename-tests-XXXXXX")));
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkdir(QStringLiteral("occupied-folder")));
    const QString firstPath = directory.filePath(QStringLiteral("first.txt"));
    const QString secondPath = directory.filePath(QStringLiteral("second.txt"));
    const QString occupiedPath = directory.filePath(QStringLiteral("occupied.txt"));
    for (const QString& path : {firstPath, secondPath, occupiedPath}) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("original"), 8);
    }
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({firstPath});
    DocumentView* document = window.activeDocument();
    if (scenario == 3) {
        window.fileDropped(secondPath);
        window.activateDocument(document);
    }
    document->editor()->setPlainText(QStringLiteral("unsaved edits"));
    document->setModified(true);
    QSignalSpy renamedSpy(&window, &MainWindow::fileRenameRequested);
    auto* action = window.findChild<QAction*>(QStringLiteral("renameFileAction"));
    QVERIFY(action != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    action->trigger();
    auto* panel = window.findChild<DocumentActionPanel*>(QStringLiteral("renameFilePanel"));
    QVERIFY(panel && panel->isVisible());
    QVERIFY(!panel->isWindow());
    QVERIFY(QApplication::activeModalWidget() == nullptr);
    auto* input = panel->findChild<QLineEdit*>(QStringLiteral("renameFileEdit"));
    QVERIFY(input);
    QCOMPARE(input->text(), QStringLiteral("first.txt"));
    QCOMPARE(input->selectedText(), QStringLiteral("first"));
    if (scenario == 0) {
        QTest::qWait(260);
        QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                       .filePath(QStringLiteral("rename-file-panel-preview.png"))));
    }
    input->setText(newName);
    auto* error = panel->findChild<QLabel*>(QStringLiteral("renameFileValidationError"));
    auto* accept = panel->findChild<QAbstractButton*>(QStringLiteral("renameFileSubmitButton"));
    QVERIFY(error && accept);
    const bool invalid = scenario >= 2;
    QCOMPARE(error->isVisible(), invalid);
    QCOMPARE(error->text(), errorMessage);
    QCOMPARE(accept->isEnabled(), !invalid);
    if (invalid) {
        QVERIFY(!error->text().isEmpty());
        QTest::qWait(260);
        QVERIFY(window.grab().save(
            QDir(notex::test::testArtifactDirectory())
                .filePath(QStringLiteral("rename-inline-error-%1.png").arg(scenario))));
        QVERIFY2(error->mapTo(panel, QPoint()).y() >
                     input->mapTo(panel, QPoint(0, input->height())).y(),
                 qPrintable(QStringLiteral("error %1,%2 input %3,%4 panel %5x%6")
                                .arg(error->y())
                                .arg(error->height())
                                .arg(input->y())
                                .arg(input->height())
                                .arg(panel->width())
                                .arg(panel->height())));
    }
    QVERIFY(window.findChild<InAppMessageDialog*>() == nullptr);
    QTest::keyClick(input, scenario == 1 ? Qt::Key_Escape : Qt::Key_Return);
    if (scenario == 1) {
        QTRY_VERIFY(!panel->isVisible());
    } else {
        QCOMPARE(panel->isVisible(), scenario != 0);
    }
    QCOMPARE(renamedSpy.count(), scenario == 0 ? 1 : 0);
    QVERIFY(document->isModified());
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("unsaved edits"));
    const QString expectedPath = scenario == 0 ? directory.filePath(newName) : firstPath;
    QCOMPARE(document->state().filePath(), expectedPath);
    QVERIFY(QFile::exists(expectedPath));
    if (scenario == 0) {
        QVERIFY(!QFile::exists(firstPath));
    }
    for (const QString& path : {expectedPath, secondPath, occupiedPath}) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("original"));
    }
}

void MainWindowTests::renameValidatesNameWhileTyping_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("valid");
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("spaces") << QStringLiteral("   ") << false;
    QTest::newRow("dot") << QStringLiteral(".") << false;
    QTest::newRow("parent") << QStringLiteral("..") << false;
    QTest::newRow("path") << QStringLiteral("folder/file.txt") << false;
    QTest::newRow("windows-path") << QStringLiteral("folder\\file.txt") << false;
    QTest::newRow("null") << QStringLiteral("bad") + QChar::Null + QStringLiteral(".txt") << false;
    QTest::newRow("ordinary") << QString::fromUtf8("Новая заметка & текст.txt") << true;
    QTest::newRow("no-extension") << QStringLiteral("LICENSE") << true;
    QTest::newRow("dot-file") << QStringLiteral(".gitignore") << true;
    QTest::newRow("unchanged") << QStringLiteral("first.txt") << true;
#ifdef Q_OS_WIN
    for (const QChar character : QStringLiteral("<>:\"|?*")) {
        QTest::newRow(qPrintable(QStringLiteral("character-%1").arg(character.unicode())))
            << QStringLiteral("bad") + character + QStringLiteral(".txt") << false;
    }
    QTest::newRow("control") << QStringLiteral("bad") + QChar(1) + QStringLiteral(".txt") << false;
    QTest::newRow("trailing-dot") << QStringLiteral("file.") << false;
    QTest::newRow("trailing-space") << QStringLiteral("file.txt ") << false;
    QTest::newRow("device") << QStringLiteral("NUL.txt") << false;
    QTest::newRow("device-com") << QStringLiteral("com1.log") << false;
    QTest::newRow("device-lpt") << QStringLiteral("LPT9") << false;
    QTest::newRow("device-superscript") << QString::fromUtf8("COM¹.txt") << false;
    QTest::newRow("non-device") << QStringLiteral("COM10.txt") << true;
    QTest::newRow("case-only") << QStringLiteral("FIRST.TXT") << true;
#endif
}

void MainWindowTests::renameValidatesNameWhileTyping() {
    QFETCH(QString, name);
    QFETCH(bool, valid);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(QStringLiteral("first.txt")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    notex::ui::MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({file.fileName()});
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>(QStringLiteral("renameFileAction"))->trigger();
    auto* panel =
        window.findChild<notex::ui::DocumentActionPanel*>(QStringLiteral("renameFilePanel"));
    auto* input = panel->findChild<QLineEdit*>(QStringLiteral("renameFileEdit"));
    auto* accept = panel->findChild<QAbstractButton*>(QStringLiteral("renameFileSubmitButton"));
    auto* error = panel->findChild<QLabel*>(QStringLiteral("renameFileValidationError"));
    QVERIFY(input && accept && error);
    input->setText(name);
    QCOMPARE(accept->isEnabled(), valid);
    QCOMPARE(error->isVisible(), !valid);
    QCOMPARE(error->text().isEmpty(), valid);
    if (!valid) {
        QSignalSpy renameSpy(&window, &notex::ui::MainWindow::fileRenameRequested);
        QTest::keyClick(input, Qt::Key_Return);
        QTest::mouseClick(accept, Qt::LeftButton);
        QCOMPARE(renameSpy.count(), 0);
        QVERIFY(panel->isVisible());
        input->setText(QStringLiteral("correct.txt"));
        QVERIFY(accept->isEnabled());
        QVERIFY(!error->isVisible());
        QVERIFY(error->text().isEmpty());
    }
    QVERIFY(window.findChild<notex::ui::InAppMessageDialog*>() == nullptr);
    QVERIFY(QFile::exists(file.fileName()));
}

void MainWindowTests::renameTracksDirectoryChangesAndChecksAgain() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile source(directory.filePath(QStringLiteral("first.txt")));
    QVERIFY(source.open(QIODevice::WriteOnly));
    QCOMPARE(source.write("original"), 8);
    source.close();
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({source.fileName()});
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>(QStringLiteral("renameFileAction"))->trigger();
    auto* input = window.findChild<QLineEdit*>(QStringLiteral("renameFileEdit"));
    auto* accept = window.findChild<QAbstractButton*>(QStringLiteral("renameFileSubmitButton"));
    auto* watcher = window.findChild<QFileSystemWatcher*>();
    QVERIFY(input && accept && watcher);
    QCOMPARE(watcher->directories(), QStringList{directory.path()});
    input->setText(QStringLiteral("candidate.txt"));
    QVERIFY(accept->isEnabled());
    QFile target(directory.filePath(QStringLiteral("candidate.txt")));
    QVERIFY(target.open(QIODevice::WriteOnly));
    QCOMPARE(target.write("occupied"), 8);
    target.close();
    QTRY_VERIFY(!accept->isEnabled());
    QVERIFY(target.remove());
    QTRY_VERIFY(accept->isEnabled());
    {
        // Файл появляется до подтверждения, а событие наблюдателя ещё не доставлено.
        const QSignalBlocker block(watcher);
        QVERIFY(target.open(QIODevice::WriteOnly));
        QCOMPARE(target.write("occupied"), 8);
        target.close();
        QSignalSpy renameSpy(&window, &MainWindow::fileRenameRequested);
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(renameSpy.count(), 1);
        QVERIFY(!accept->isEnabled());
        QVERIFY(window.findChild<InAppMessageDialog*>() == nullptr);
        QCOMPARE(window.activeDocument()->state().filePath(), source.fileName());
    }
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), QByteArray("original"));
    QVERIFY(target.open(QIODevice::ReadOnly));
    QCOMPARE(target.readAll(), QByteArray("occupied"));
    QTest::keyClick(input, Qt::Key_Escape);
    QTRY_VERIFY(watcher->directories().isEmpty());
}

void MainWindowTests::renameFailureUsesErrorCard() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sourcePath = directory.filePath(QStringLiteral("first.txt"));
    const QString targetPath = directory.filePath(QStringLiteral("renamed.txt"));
    QFile source(sourcePath);
    QVERIFY(source.open(QIODevice::WriteOnly));
    QCOMPARE(source.write("original"), 8);
    source.close();
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({sourcePath});
    DocumentView* document = window.activeDocument();
    document->editor()->setPlainText(QStringLiteral("unsaved edits"));
    document->setModified(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>(QStringLiteral("renameFileAction"))->trigger();
    auto* input = window.findChild<QLineEdit*>(QStringLiteral("renameFileEdit"));
    auto* accept = window.findChild<QAbstractButton*>(QStringLiteral("renameFileSubmitButton"));
    QVERIFY(input && accept);
    input->setText(QStringLiteral("renamed.txt"));
    QVERIFY(accept->isEnabled());
    // Имя допустимо, но файл исчезает до выполнения самой операции переименования.
    QVERIFY(source.remove());
    bool sawError = false;
    QTimer::singleShot(0, &window, [&] {
        auto* message = window.findChild<InAppMessageDialog*>();
        QVERIFY(message);
        const auto close = qScopeGuard([&] { QTest::keyClick(message, Qt::Key_Escape); });
        auto* title = message->findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
        QVERIFY(title);
        QCOMPARE(title->text(), QString::fromUtf8("Не удалось переименовать файл"));
        sawError = true;
    });
    QTest::keyClick(input, Qt::Key_Return);
    QVERIFY(sawError);
    QVERIFY(document->isModified());
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("unsaved edits"));
    QCOMPARE(document->state().filePath(), sourcePath);
    QCOMPARE(document->displayName(), QStringLiteral("first.txt"));
    QVERIFY(!QFile::exists(targetPath));
}

void MainWindowTests::repeatedOpenShowsBottomNotification() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(QStringLiteral("first.txt")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("original"), 8);
    file.close();
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({file.fileName()});
    DocumentView* first = window.activeDocument();
    first->editor()->setPlainText(QStringLiteral("unsaved edits"));
    first->setModified(true);
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.fileDropped(directory.path() + QStringLiteral("/./first.txt"));
    QCOMPARE(window.activeDocument(), first);
    QCOMPARE(window.documentCount(), 2);
    QCOMPARE(first->editor()->toPlainText(), QStringLiteral("unsaved edits"));
    QVERIFY(first->isModified());
    auto* notification = window.findChild<QWidget*>(QStringLiteral("fileAlreadyOpenNotification"));
    QVERIFY(notification);
    QTRY_VERIFY(notification->isVisible());
    QTRY_VERIFY(notification->windowOpacity() > 0.99);
    auto* text = notification->findChild<QLabel*>(QStringLiteral("transientNotificationText"));
    QVERIFY(text);
    QCOMPARE(text->text(), QString::fromUtf8("Файл уже открыт в другой вкладке!"));
    QVERIFY(QApplication::activeModalWidget() == nullptr);
    QVERIFY(window.findChild<InAppMessageDialog*>() == nullptr);
    QVERIFY(first->editor()->hasFocus());
    const auto checkPosition = [&] {
        const QPoint position = window.mapFromGlobal(notification->pos());
        QVERIFY(qAbs(2 * position.x() + notification->width() - window.width()) <= 1);
        const int bottom = window.statusBar()->isVisible() ? window.statusBar()->geometry().top()
                                                           : window.height();
        QCOMPARE(position.y() + notification->height() + 12, bottom);
    };
    checkPosition();
    QVERIFY(notification->grab().save(
        QDir(notex::test::testArtifactDirectory())
            .filePath(QStringLiteral("file-already-open-notification.png"))));
    window.resize(1100, 750);
    window.move(window.pos() + QPoint(20, 10));
    QTest::qWait(30);
    checkPosition();
    window.findChild<QAction*>(QStringLiteral("statusBarAction"))->setChecked(false);
    QTest::qWait(30);
    checkPosition();
    auto* close = notification->findChild<QAbstractButton*>(
        QStringLiteral("transientNotificationCloseButton"));
    QVERIFY(close == nullptr);
    static_cast<TransientNotification*>(notification)->dismissAnimated();
    QTRY_VERIFY(!notification->isVisible());
    controller.handleExternalLaunch({file.fileName()});
    QTRY_VERIFY(notification->isVisible());
    QCOMPARE(window.findChildren<QWidget*>(QStringLiteral("fileAlreadyOpenNotification")).size(),
             1);
    window.addUntitledDocument();
    QVERIFY(!notification->isVisible());
}

void MainWindowTests::saveConflictUsesSaveError() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(QStringLiteral("first.txt")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("original"), 8);
    file.close();
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({file.fileName()});
    DocumentView* duplicate =
        window.addDocument(QStringLiteral("unsaved"), QStringLiteral("first.txt"), file.fileName(),
                           notex::core::TextEncoding::Utf8, notex::core::LineEnding::Lf);
    duplicate->setModified(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateDocument(duplicate);
    QCOMPARE(window.activeDocument(), duplicate);
    bool sawError = false;
    QTimer::singleShot(0, &window, [&] {
        auto* message = window.findChild<InAppMessageDialog*>();
        QVERIFY(message);
        const auto close = qScopeGuard([&] { QTest::keyClick(message, Qt::Key_Escape); });
        auto* title = message->findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
        QVERIFY(title);
        QCOMPARE(title->text(), QString::fromUtf8("Не удалось сохранить файл"));
        sawError = true;
    });
    window.saveRequested();
    QVERIFY(sawError);
    QVERIFY(duplicate->isModified());
    QCOMPARE(duplicate->editor()->toPlainText(), QStringLiteral("unsaved"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("original"));
}

void MainWindowTests::fileErrorsUseInAppCards_data() {
    QTest::addColumn<int>("operation");
    QTest::addColumn<int>("kind");
    using notex::core::FileErrorKind;
    using notex::ui::FileOperation;
    QTest::newRow("open") << static_cast<int>(FileOperation::Open)
                          << static_cast<int>(FileErrorKind::Open);
    QTest::newRow("read") << static_cast<int>(FileOperation::Open)
                          << static_cast<int>(FileErrorKind::Read);
    QTest::newRow("write") << static_cast<int>(FileOperation::Save)
                           << static_cast<int>(FileErrorKind::Write);
    QTest::newRow("commit") << static_cast<int>(FileOperation::Save)
                            << static_cast<int>(FileErrorKind::Commit);
    QTest::newRow("encoding") << static_cast<int>(FileOperation::Save)
                              << static_cast<int>(FileErrorKind::Encode);
    QTest::newRow("rename") << static_cast<int>(FileOperation::Rename)
                            << static_cast<int>(FileErrorKind::Rename);
    QTest::newRow("new-window") << 3 << 0;
}

void MainWindowTests::fileErrorsUseInAppCards() {
    QFETCH(int, operation);
    QFETCH(int, kind);
    using namespace notex::ui;
    MainWindow window;
    DocumentView* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("live document"));
    document->setModified(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QString path = QDir(notex::test::testArtifactDirectory())
                             .filePath(QString::fromUtf8("Файл & заметки.txt"));
    const bool encode = kind == static_cast<int>(notex::core::FileErrorKind::Encode);
    const QString detail = QString::fromUtf8("Проверочная причина ошибки & <текст>.");
    if (operation == 0 && kind == static_cast<int>(notex::core::FileErrorKind::Open)) {
        window.showMinimized();
        QVERIFY(window.isMinimized());
    }
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        const auto cancel = qScopeGuard([&] {
            if (dialog) {
                QTest::keyClick(dialog, Qt::Key_Escape);
            }
        });
        QVERIFY(dialog != nullptr);
        QVERIFY(!dialog->isWindow());
        QVERIFY(!window.isMinimized());
        const auto* title = dialog->findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
        const auto* message = dialog->findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QVERIFY(title != nullptr);
        QVERIFY(message != nullptr);
        QCOMPARE(message->textFormat(), Qt::PlainText);
        if (operation == 3) {
            QVERIFY(message->text().contains(QString::fromUtf8("Не удалось открыть новое окно")));
        } else {
            QVERIFY(message->text().contains(QDir::toNativeSeparators(path)));
            QVERIFY(message->text().contains(encode ? QStringLiteral("Windows-1251") : detail));
            const QString action = operation == 0   ? QString::fromUtf8("открыть")
                                   : operation == 1 ? QString::fromUtf8("сохранить")
                                                    : QString::fromUtf8("переименовать");
            QCOMPARE(title->text(), QString::fromUtf8("Не удалось %1 файл").arg(action));
        }
        QVERIFY(dialog->findChild<QWidget*>(QStringLiteral("inAppMessageTextInput")) == nullptr);
        QVERIFY(dialog->findChild<QWidget*>(QStringLiteral("inAppMessageIntegerInput")) == nullptr);
        QCOMPARE(dialog->findChildren<QAbstractButton*>().size(), 1);
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            QVERIFY(qobject_cast<QMessageBox*>(widget) == nullptr);
        }
        if (operation == 1 && encode) {
            auto* animation = dialog->findChild<QVariantAnimation*>(
                QStringLiteral("inAppMessageAppearanceAnimation"));
            QVERIFY(animation);
            animation->setCurrentTime(animation->duration());
            QVERIFY(
                window.grab().save(QDir(notex::test::testArtifactDirectory())
                                       .filePath(QStringLiteral("in-app-file-error-preview.png"))));
        }
        QTest::keyClick(dialog, Qt::Key_Return);
    });
    if (operation == 3) {
        window.showNewWindowError();
    } else {
        const notex::core::FileError error{static_cast<notex::core::FileErrorKind>(kind), path,
                                           detail, encode ? 4 : -1};
        window.showFileError(static_cast<FileOperation>(operation), error);
    }
    QCOMPARE(window.documentText(), QStringLiteral("live document"));
    QVERIFY(document->isModified());
}

void MainWindowTests::fileErrorDescriptionsAreRussian_data() {
    QTest::addColumn<int>("operation");
    QTest::addColumn<int>("kind");
    QTest::addColumn<QString>("detail");
    QTest::addColumn<QString>("expected");
    QTest::addColumn<int>("pathCase");
    using notex::core::FileErrorKind;
    using notex::ui::FileOperation;
    const auto row = [](const char* name, FileOperation operation, FileErrorKind kind,
                        const char* detail, const char* expected, int pathCase = 0) {
        QTest::newRow(name) << static_cast<int>(operation) << static_cast<int>(kind)
                            << QString::fromUtf8(detail) << QString::fromUtf8(expected) << pathCase;
    };
    row("permission", FileOperation::Save, FileErrorKind::Open, "Permission denied",
        "Недостаточно прав");
    row("windows-permission", FileOperation::Rename, FileErrorKind::Rename, "Access is denied.",
        "Недостаточно прав");
    row("busy", FileOperation::Rename, FileErrorKind::Rename,
        "The process cannot access the file because it is being used by another process.",
        "Файл занят другой программой");
    row("space", FileOperation::Save, FileErrorKind::Write, "No space left on device",
        "недостаточно свободного места");
    row("read-only", FileOperation::Save, FileErrorKind::Open, "Read-only file system",
        "только для чтения");
    row("exists", FileOperation::Rename, FileErrorKind::Rename, "Destination file exists",
        "уже существует");
    row("open-files", FileOperation::Open, FileErrorKind::Open, "Too many open files",
        "Слишком много файлов");
    row("unknown-read", FileOperation::Open, FileErrorKind::Read, "Unknown error",
        "Не удалось прочитать содержимое");
    row("unknown-write", FileOperation::Save, FileErrorKind::Write, "Unexpected write error",
        "Не удалось записать изменения");
    row("unknown-commit", FileOperation::Save, FileErrorKind::Commit, "Unknown error",
        "Не удалось завершить сохранение");
    row("unknown-rename", FileOperation::Rename, FileErrorKind::Rename, "Unable to rename file",
        "Не удалось изменить имя файла");
    row("mixed-language", FileOperation::Open, FileErrorKind::Read, "Read failed for Файл.txt",
        "Не удалось прочитать содержимое");
    row("russian", FileOperation::Open, FileErrorKind::Read, "Ошибка доступа к носителю.",
        "Ошибка доступа к носителю.");
    row("missing", FileOperation::Rename, FileErrorKind::Rename, "No such file or directory",
        "Файл не найден", 1);
    row("missing-folder", FileOperation::Save, FileErrorKind::Open, "No such file or directory",
        "Папка не найдена", 2);
    row("folder-instead-of-file", FileOperation::Open, FileErrorKind::Read, "Is a directory",
        "Указана папка, а не файл", 3);
    row("empty", FileOperation::Save, FileErrorKind::Write, "", "Не удалось записать изменения");
}

void MainWindowTests::fileErrorDescriptionsAreRussian() {
    QFETCH(int, operation);
    QFETCH(int, kind);
    QFETCH(QString, detail);
    QFETCH(QString, expected);
    QFETCH(int, pathCase);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(pathCase == 2   ? QStringLiteral("missing/name.txt")
                                            : pathCase == 3 ? QStringLiteral("folder")
                                                            : QStringLiteral("English name.txt"));
    if (pathCase == 3) {
        QVERIFY(QDir().mkpath(path));
    } else if (pathCase == 0) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    notex::ui::MainWindow window;
    auto* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("unsaved edits"));
    document->setModified(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    bool checked = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<notex::ui::InAppMessageDialog*>();
        QVERIFY(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(dialog, Qt::Key_Escape); });
        auto* message = dialog->findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QVERIFY(message);
        const QString nativePath = QDir::toNativeSeparators(path);
        QVERIFY(message->text().startsWith(nativePath + QStringLiteral("\n\n")));
        const QString reason = message->text().mid(nativePath.size() + 2);
        QVERIFY2(reason.contains(expected), qPrintable(reason));
        QVERIFY(!reason.contains(QRegularExpression(QStringLiteral("[A-Za-z]"))));
        checked = true;
    });
    window.showFileError(static_cast<notex::ui::FileOperation>(operation),
                         {static_cast<notex::core::FileErrorKind>(kind), path, detail});
    QVERIFY(checked);
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("unsaved edits"));
    QVERIFY(document->isModified());
}

void MainWindowTests::replaceAllUsesSearchNotification_data() {
    QTest::addColumn<QString>("query");
    QTest::addColumn<QString>("expected");
    QTest::newRow("replacements") << QStringLiteral("alpha")
                                  << QString::fromUtf8("Выполнено замен: 2");
    QTest::newRow("no-matches") << QStringLiteral("missing")
                                << QString::fromUtf8("Совпадений для замены не найдено");
}

void MainWindowTests::replaceAllUsesSearchNotification() {
    QFETCH(QString, query);
    QFETCH(QString, expected);
    using namespace notex::ui;
    MainWindow window;
    auto* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("alpha alpha"));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>(QStringLiteral("replaceAction"))->trigger();
    auto* panel = window.findChild<FindReplaceDialog*>();
    QVERIFY(panel && panel->isVisible());
    panel->replaceAllRequested(query, QStringLiteral("omega"), false, false);
    auto* notification = window.findChild<QWidget*>(QStringLiteral("searchNotification"));
    QVERIFY(notification);
    QTRY_VERIFY(notification->windowOpacity() > 0.99);
    QCOMPARE(notification->findChild<QLabel*>(QStringLiteral("transientNotificationText"))->text(),
             expected);
    QVERIFY(window.findChild<QMessageBox*>() == nullptr);
    QVERIFY(window.findChild<InAppMessageDialog*>() == nullptr);
    QVERIFY(QApplication::activeModalWidget() == nullptr);
    const auto checkPosition = [&] {
        const QRect surface = panel->panelRect().translated(panel->pos());
        const QPoint position = window.mapFromGlobal(notification->pos());
        QCOMPARE(position.y(), surface.bottom() + 1 + 8);
        QVERIFY(qAbs(2 * position.x() + notification->width() - 2 * surface.center().x() - 1) <= 2);
    };
    checkPosition();
    window.resize(850, 540);
    QTest::qWait(50);
    checkPosition();
    window.activateWindow();
    window.raise();
    QTRY_VERIFY(window.isActiveWindow());
    QTest::qWait(50);
    const QPoint screenPosition = window.mapToGlobal(QPoint());
    QVERIFY(
        window.screen()
            ->grabWindow(0, screenPosition.x(), screenPosition.y(), window.width(), window.height())
            .save(QDir(notex::test::testArtifactDirectory())
                      .filePath(QStringLiteral("replace-all-screen-%1.png")
                                    .arg(QString::fromLatin1(QTest::currentDataTag())))));
    QVERIFY(
        window.grab().save(QDir(notex::test::testArtifactDirectory())
                               .filePath(QStringLiteral("replace-all-notification-%1.png")
                                             .arg(QString::fromLatin1(QTest::currentDataTag())))));
    QVERIFY(notification->grab().save(
        QDir(notex::test::testArtifactDirectory())
            .filePath(QStringLiteral("replace-all-notification-only-%1.png")
                          .arg(QString::fromLatin1(QTest::currentDataTag())))));
    QCOMPARE(document->editor()->toPlainText(), query == QStringLiteral("alpha")
                                                    ? QStringLiteral("omega omega")
                                                    : QStringLiteral("alpha alpha"));
    document->editor()->setFocus();
    QTest::keyClicks(document->editor(), "!");
    QVERIFY(document->editor()->toPlainText().contains(QLatin1Char('!')));
    auto* close = notification->findChild<QAbstractButton*>(
        QStringLiteral("transientNotificationCloseButton"));
    QVERIFY(close == nullptr);
    static_cast<TransientNotification*>(notification)->dismissAnimated();
    QTRY_VERIFY(!notification->isVisible());
    panel->replaceAllRequested(query, QStringLiteral("omega"), false, false);
    QTRY_VERIFY(notification->isVisible());
    window.addUntitledDocument();
    QVERIFY(!notification->isVisible());
}

void MainWindowTests::folderOpenErrorUsesMessageCard() {
    using namespace notex::ui;
    MainWindow window;
    auto* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("preserved text"));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto appearance = messageAppearance(*qApp, MessageKind::OpenFolderError);
    appearance.title.color = QColor(20, 70, 140);
    setMessageAppearance(*qApp, MessageKind::OpenFolderError, appearance);
    const auto reset = qScopeGuard([&] {
        setMessageAppearance(*qApp, MessageKind::OpenFolderError, defaultMessageAppearance(*qApp));
    });
    bool checked = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        const auto close = qScopeGuard([&] {
            if (dialog)
                QTest::keyClick(dialog, Qt::Key_Escape);
        });
        QVERIFY(dialog && dialog->isVisible());
        QCOMPARE(dialog->findChild<QLabel*>(QStringLiteral("inAppMessageTitle"))->text(),
                 QString::fromUtf8("Не удалось открыть папку"));
        QCOMPARE(dialog->findChild<QLabel*>(QStringLiteral("inAppMessageTitle"))
                     ->palette()
                     .color(QPalette::WindowText),
                 appearance.title.color);
        const QString body = dialog->findChild<QLabel*>(QStringLiteral("inAppMessageText"))->text();
        QVERIFY(body.contains(QDir::toNativeSeparators(QStringLiteral("missing/folder"))));
        QVERIFY(body.contains(QString::fromUtf8("Проверьте, что папка существует и доступна")));
        QVERIFY(window.findChild<QMessageBox*>() == nullptr);
        auto* animation = dialog->findChild<QVariantAnimation*>(
            QStringLiteral("inAppMessageAppearanceAnimation"));
        animation->setCurrentTime(animation->duration());
        QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                       .filePath(QStringLiteral("open-folder-error-card.png"))));
        checked = true;
    });
    window.showFolderOpenError(QStringLiteral("missing/folder"));
    QVERIFY(checked);
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("preserved text"));
}

void MainWindowTests::notificationAppearanceUpdatesAllKinds() {
    using namespace notex::ui;
    MainWindow first;
    first.addUntitledDocument();
    MainWindow second;
    second.addUntitledDocument();
    first.show();
    second.show();
    QVERIFY(QTest::qWaitForWindowExposed(&first));
    QVERIFY(QTest::qWaitForWindowExposed(&second));
    const auto original = notificationAppearance(*qApp);
    const auto reset = qScopeGuard([&] { setNotificationAppearance(*qApp, original); });
    first.findChild<QAction*>(QStringLiteral("findAction"))->trigger();
    auto* panel = first.findChild<FindReplaceDialog*>();
    panel->findRequested(QStringLiteral("missing"), SearchDirection::Forward, false, false);
    first.showFileAlreadyOpenNotification();
    QTest::mouseClick(first.findChild<QLabel*>(QStringLiteral("filePathLabel")), Qt::LeftButton,
                      Qt::NoModifier, QPoint(20, 12));
    QTest::mouseClick(second.findChild<QLabel*>(QStringLiteral("filePathLabel")), Qt::LeftButton,
                      Qt::NoModifier, QPoint(20, 12));
    QList<TransientNotification*> notifications;
    for (const QString& name :
         {QStringLiteral("searchNotification"), QStringLiteral("fileAlreadyOpenNotification"),
          QStringLiteral("saveRequiredNotification")}) {
        auto* notification = first.findChild<QWidget*>(name);
        QVERIFY(notification);
        notifications.append(static_cast<TransientNotification*>(notification));
    }
    auto* other = second.findChild<QWidget*>(QStringLiteral("saveRequiredNotification"));
    QVERIFY(other);
    notifications.append(static_cast<TransientNotification*>(other));
    auto style = original;
    style.panel.background = QColor("#e0f0ff");
    style.panel.borderColor = QColor("#a03545");
    style.panel.borderWidth = 3;
    style.panel.radius = 18.5;
    style.panel.shadowWidth = 11;
    style.panel.shadowColor = QColor("#205080");
    style.panel.shadowIntensity = 65;
    setNotificationAppearance(*qApp, style);
    for (auto* notification : notifications) {
        QCOMPARE(notification->property("notexNotificationBackgroundColor").value<QColor>(),
                 style.panel.background);
        QCOMPARE(notification->property("notexNotificationCornerRadius").toReal(), 18.5);
        QCOMPARE(notification->property("notexNotificationShadowExtent").toInt(), 11);
        const QImage image = notification->grab().toImage();
        const qreal dpr = image.devicePixelRatio();
        QCOMPARE(image.pixelColor(qRound(16 * dpr), image.height() / 2), style.panel.background);
        QVERIFY(notification->findChild<QAbstractButton*>(
                    QStringLiteral("transientNotificationCloseButton")) == nullptr);
        QCOMPARE(notification->height() - 2 * 11, 38);
    }
    auto* save = first.findChild<QWidget*>(QStringLiteral("saveRequiredNotification"));
    const auto* bar = first.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    QCOMPARE(first.mapFromGlobal(save->pos()).y() + save->height() + 12, bar->geometry().top());
    const auto report = settingsChanges(*qApp).value(QStringLiteral("application")).toObject();
    QVERIFY(report.contains(QStringLiteral("notificationAppearance.panel.background")));
    QVERIFY(!report.contains(QStringLiteral("notificationAppearance.closeButton.borderEnabled")));
    QVERIFY(report.contains(QStringLiteral("cornerRadii.") +
                            cornerRadiusSettingId(CornerRadiusRole::SaveRequiredNotification)));
    auto noEffects = style;
    noEffects.panel.shadowEnabled = false;
    noEffects.panel.borderEnabled = false;
    setNotificationAppearance(*qApp, noEffects);
    for (auto* notification : notifications) {
        QCOMPARE(notification->property("notexNotificationShadowExtent").toInt(), 0);
    }
}

void MainWindowTests::notificationTextHasExactPaddingAndCenter_data() {
    QTest::addColumn<QString>("message");
    QTest::addColumn<QString>("family");
    QTest::addColumn<int>("pixels");
    QTest::addColumn<bool>("italic");
    QTest::newRow("default-capitals") << QStringLiteral("H") << QString{} << 14 << false;
    QTest::newRow("short") << QString::fromUtf8("Сначала сохраните файл!") << QString{} << 14
                           << false;
    QTest::newRow("long") << QString::fromUtf8("Совпадений для замены не найдено")
                          << QStringLiteral("Consolas") << 19 << false;
    QTest::newRow("italic-descenders") << QString::fromUtf8("Достигнут конец документа")
                                       << QStringLiteral("Segoe UI") << 24 << true;
}

void MainWindowTests::notificationTextHasExactPaddingAndCenter() {
    QFETCH(QString, message);
    QFETCH(QString, family);
    QFETCH(int, pixels);
    QFETCH(bool, italic);
    using namespace notex::ui;
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.showFileAlreadyOpenNotification();
    auto* notification = static_cast<TransientNotification*>(
        window.findChild<QWidget*>(QStringLiteral("fileAlreadyOpenNotification")));
    QVERIFY(notification);
    const auto defaults = window.settingsValues().value(QStringLiteral("notifications")).toMap();
    QFont font = defaults.value(QStringLiteral("font")).value<QFont>();
    if (family.isEmpty()) {
        QCOMPARE(font, defaultSegoeFont(14));
        QCOMPARE(font.stretch(), 100);
        QCOMPARE(font.letterSpacing(), 100.0);
        QCOMPARE(defaults.value(QStringLiteral("textColor")).value<QColor>(), QColor("#0a0a0a"));
        QVERIFY(!notificationAppearance(*qApp).panel.borderEnabled);
        QCOMPARE(notificationAppearance(*qApp).panel.shadowIntensity, 15);
    } else {
        font = QFont(family);
        font.setPixelSize(pixels);
        font.setItalic(italic);
    }
    notification->setTextAppearance(font, Qt::red);
    notification->setMessage(message);
    notification->showAnimated();
    QTRY_VERIFY(notification->windowOpacity() > 0.99);
    const int extent = notification->property("notexNotificationShadowExtent").toInt();
    QCOMPARE(notification->height() - 2 * extent, 38);
    const QImage image = notification->grab().toImage();
    const qreal dpr = image.devicePixelRatio();
    QRect ink;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor color = image.pixelColor(x, y);
            if (color.red() > color.green() + 20 && color.red() > color.blue() + 20) {
                ink |= QRect(x, y, 1, 1);
            }
        }
    }
    QVERIFY(!ink.isEmpty());
    // Границы видимых букв, а не QLabel: одинаковые отступы с обеих сторон.
    QVERIFY(qAbs(ink.left() / dpr - extent - 14) <= 1);
    QVERIFY(qAbs((image.width() - ink.right() - 1) / dpr - extent - 14) <= 1);
    if (message == QStringLiteral("H")) {
        QCOMPARE(ink.top() / dpr - extent, 14.0);
        QCOMPARE((image.height() - ink.bottom() - 1) / dpr - extent, 14.0);
    }
    QVERIFY(image.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("notification-spacing-%1.png")
                                         .arg(QString::fromLatin1(QTest::currentDataTag())))));
    notification->setMessage(QStringLiteral("H"));
    const QImage capital = notification->grab().toImage();
    QRect capitalInk;
    for (int y = 0; y < capital.height(); ++y) {
        for (int x = 0; x < capital.width(); ++x) {
            const QColor color = capital.pixelColor(x, y);
            if (color.red() > color.green() + 20 && color.red() > color.blue() + 20) {
                capitalInk |= QRect(x, y, 1, 1);
            }
        }
    }
    QVERIFY(!capitalInk.isEmpty());
    QVERIFY(qAbs(capitalInk.top() - (capital.height() - capitalInk.bottom() - 1)) <= 1);
}

void MainWindowTests::notificationAppearanceControlsAndPreview() {
    using namespace notex::ui;
    MainWindow window;
    window.addUntitledDocument();
    const auto original = notificationAppearance(*qApp);
    const auto reset = qScopeGuard([&] { setNotificationAppearance(*qApp, original); });
    auto* action = window.findChild<QAction*>(QStringLiteral("notificationFontAction"));
    NotificationAppearancePage dialog(action, &window);
    window.show();
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* width =
        dialog.findChild<QSpinBox*>(QStringLiteral("notificationPanelShadowWidthSpinBox"));
    auto* radius =
        dialog.findChild<QDoubleSpinBox*>(QStringLiteral("notificationPanelRadiusSpinBox"));
    QVERIFY(width && radius);
    QVERIFY(dialog.findChild<QTabWidget*>() == nullptr);
    QVERIFY(dialog.findChild<QDoubleSpinBox*>(QStringLiteral("notificationCloseRadiusSpinBox")) ==
            nullptr);
    width->setValue(12);
    radius->setValue(4.5);
    QCOMPARE(notificationAppearance(*qApp).panel.shadowWidth, 12);
    QCOMPARE(notificationAppearance(*qApp).panel.radius, 4.5);
    auto* color =
        dialog.findChild<QPushButton*>(QStringLiteral("notificationPanelBackgroundColorButton"));
    QVERIFY(color);
    QTimer::singleShot(0, &dialog, [&] {
        auto* picker = notex::test::activeSettingsEditor<notex::ui::SettingsColorEditor>();
        QVERIFY(picker);

        QVERIFY(!picker->isWindow());

        QVERIFY(!picker->isWindow());
        picker->adjustSize();
        QCoreApplication::processEvents();
        QVERIFY(
            picker->grab().save(QDir(notex::test::testArtifactDirectory())
                                    .filePath(QStringLiteral("notification-color-picker.png"))));
        picker->setCurrentColor(QColor("#e0f0ff"));
        notex::test::applySettingsEditor(picker, true);
    });
    QVERIFY(notex::test::openAdvancedSettingsColor(color));
    QCoreApplication::processEvents();
    QCOMPARE(notificationAppearance(*qApp).panel.background, QColor("#e0f0ff"));
    QTimer::singleShot(0, &dialog, [&] {
        auto* picker = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
        QVERIFY(picker);
        auto font = picker->currentFont();
        font.setPixelSize(19);
        picker->setCurrentFont(font);
        picker->setCurrentColor(QColor("#2468ab"));
        notex::test::applySettingsEditor(picker, true);
    });
    dialog.findChild<QPushButton*>(QStringLiteral("notificationAppearanceFontButton"))->click();
    QCoreApplication::processEvents();
    dialog.findChild<QPushButton*>(QStringLiteral("notificationPreviewButton"))->click();
    QCoreApplication::processEvents();
    auto* preview = dialog.findChild<QWidget*>(QStringLiteral("notificationAppearancePreview"));
    QVERIFY(preview);
    QTRY_VERIFY(preview->isVisible());
    QTRY_VERIFY(preview->windowOpacity() > 0.99);
    QCOMPARE(preview->font().pixelSize(), 19);
    QCOMPARE(qobject_cast<SettingsSurfaceSample*>(preview)->textColor(), QColor("#2468ab"));
    QVERIFY(dialog.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("notification-settings.png"))));
    QVERIFY(preview->grab().save(QDir(notex::test::testArtifactDirectory())
                                     .filePath(QStringLiteral("notification-style-preview.png"))));
    QTimer::singleShot(0, &dialog, [&] {
        auto* report = dialog.window()->findChild<QWidget*>(QStringLiteral("settingsChangesPage"));
        QVERIFY(report);
        auto* json = report->findChild<QTextEdit*>(QStringLiteral("settingsChangesText"));
        QVERIFY(json && json->toPlainText().contains(
                            QStringLiteral("notificationAppearance.panel.background")));
        notex::test::applySettingsEditor(report, true);
    });
    dialog.findChild<QPushButton*>(QStringLiteral("notificationChangesButton"))->click();
    QCoreApplication::processEvents();
    dialog.hide();
}

void MainWindowTests::fileIoFailuresKeepDocument_data() {
    QTest::addColumn<bool>("save");
    QTest::newRow("opening-missing-file") << false;
    QTest::newRow("saving-in-missing-folder") << true;
}

void MainWindowTests::fileIoFailuresKeepDocument() {
    QFETCH(bool, save);
    using namespace notex::ui;
    QTemporaryDir directory(QDir(notex::test::testArtifactDirectory())
                                .filePath(QStringLiteral("message-io-tests-XXXXXX")));
    QVERIFY(directory.isValid());
    QDir root(directory.path());
    QVERIFY(root.mkdir(QStringLiteral("folder")));
    const QString originalPath = directory.filePath(QStringLiteral("folder/document.txt"));
    QFile original(originalPath);
    QVERIFY(original.open(QIODevice::WriteOnly));
    QCOMPARE(original.write("original"), 8);
    original.close();
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({originalPath});
    DocumentView* document = window.activeDocument();
    document->editor()->setPlainText(QStringLiteral("unsaved current text"));
    document->setModified(true);
    if (save) {
        QVERIFY(QFile::remove(originalPath));
        QVERIFY(root.rmdir(QStringLiteral("folder")));
    }
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    bool sawError = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        const auto cancel = qScopeGuard([&] {
            if (dialog) {
                QTest::keyClick(dialog, Qt::Key_Escape);
            }
        });
        QVERIFY(dialog != nullptr);
        const auto* title = dialog->findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
        QVERIFY(title != nullptr);
        QCOMPARE(title->text(), save ? QString::fromUtf8("Не удалось сохранить файл")
                                     : QString::fromUtf8("Не удалось открыть файл"));
        sawError = true;
    });
    if (save) {
        window.saveRequested();
    } else {
        window.fileDropped(directory.filePath(QStringLiteral("missing.txt")));
    }
    QVERIFY(sawError);
    QCOMPARE(window.documentCount(), 1);
    QCOMPARE(window.activeDocument(), document);
    QCOMPARE(document->state().filePath(), originalPath);
    QCOMPARE(window.documentText(), QStringLiteral("unsaved current text"));
    QVERIFY(document->isModified());
}

void MainWindowTests::standaloneErrorUsesMessageCard() {
    using notex::ui::InAppMessageDialog;
    InAppMessageDialog dialog;
    QTimer::singleShot(0, &dialog, [&] {
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        QVERIFY(dialog.isWindow());
        QVERIFY(dialog.windowFlags().testFlag(Qt::FramelessWindowHint));
        QCOMPARE(dialog.windowTitle(), QStringLiteral("NoteX"));
        QWidget* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        QVERIFY(card != nullptr);
        QVERIFY(dialog.rect().contains(card->geometry()));
        const auto* label = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QVERIFY(label != nullptr);
        QCOMPARE(
            label->text(),
            QString::fromUtf8("Не удалось запустить NoteX или передать команду уже открытому "
                              "приложению. Повторите запуск. Если ошибка повторяется, закройте "
                              "открытые окна NoteX обычным способом и запустите его снова."));
        const QImage image = dialog.grab().toImage();
        QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
        QVERIFY(image.save(QDir(notex::test::testArtifactDirectory())
                               .filePath(QStringLiteral("in-app-startup-error-preview.png"))));
        QTest::keyClick(&dialog, Qt::Key_Return);
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Ошибка запуска NoteX"),
                         QString::fromUtf8(
                             "Не удалось запустить NoteX или передать команду уже открытому "
                             "приложению. Повторите запуск. Если ошибка повторяется, закройте "
                             "открытые окна NoteX обычным способом и запустите его снова."),
                         {{QString::fromUtf8("Закрыть"), 0}}, 0, 0),
             0);
    QVERIFY(dialog.isHidden());
}

void MainWindowTests::unsavedFilePathShowsDismissibleNotification() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* filePathLabel = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    auto* emptyStatusSpace = window.findChild<QWidget*>(QStringLiteral("statusBarEmptySpace"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("statusFilePathMenu"));
    auto* commandBar = window.findChild<notex::ui::CommandBar*>();
    auto* commandButton = window.findChild<QToolButton*>(QStringLiteral("newCommandButton"));
    auto* titleDragArea = window.findChild<QWidget*>(QStringLiteral("titleDragArea"));
    QVERIFY(filePathLabel != nullptr);
    QVERIFY(emptyStatusSpace != nullptr);
    QVERIFY(menu != nullptr);
    QVERIFY(commandBar != nullptr);
    QVERIFY(commandButton != nullptr);
    QVERIFY(titleDragArea != nullptr);
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("saveRequiredNotification")) == nullptr);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseClick(emptyStatusSpace, Qt::LeftButton, Qt::NoModifier,
                      emptyStatusSpace->rect().center());
    QCoreApplication::processEvents();
    QVERIFY(!filePathLabel->property("notexHighlighted").toBool());
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("saveRequiredNotification")) == nullptr);
    QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, filePathLabel->height() / 2));

    auto* notification = window.findChild<QWidget*>(QStringLiteral("saveRequiredNotification"));
    QVERIFY(notification != nullptr);
    QTRY_VERIFY(notification->isVisible());
    QVERIFY(!filePathLabel->hasFocus());
    QVERIFY(!menu->isVisible());
    QVERIFY(notification->property("notexTransientNotificationStyled").toBool());
    QVERIFY(notification->property("notexNotificationAnimated").toBool());
    QVERIFY(notification->property("notexNotificationUsesNativeOpacity").toBool());
    QVERIFY(notification->property("notexAnchoredAtBottomLeft").toBool());
    QCOMPARE(notification->property("notexNotificationBackgroundColor").value<QColor>(),
             QColor(QStringLiteral("#f5f5f5")));
    QCOMPARE(notification->property("notexNotificationAutoHideInterval").toInt(), 5000);
    QVERIFY(notification->isWindow());
    QVERIFY(notification->graphicsEffect() == nullptr);
    QVERIFY(notification->testAttribute(Qt::WA_NoSystemBackground));

    auto* textLabel = notification->findChild<QLabel*>(QStringLiteral("transientNotificationText"));
    auto* closeButton = notification->findChild<QAbstractButton*>(
        QStringLiteral("transientNotificationCloseButton"));
    auto* timer = notification->findChild<QTimer*>(QStringLiteral("transientNotificationTimer"));
    auto* fadeAnimation = notification->findChild<QPropertyAnimation*>(
        QStringLiteral("transientNotificationFadeAnimation"));
    QVERIFY(textLabel != nullptr);
    QVERIFY(closeButton == nullptr);
    QVERIFY(timer != nullptr);
    QVERIFY(fadeAnimation != nullptr);
    QCOMPARE(textLabel->text(), QString::fromUtf8("Сначала сохраните файл!"));
    QCOMPARE(textLabel->palette().color(QPalette::WindowText), QColor(QStringLiteral("#0a0a0a")));
    QCOMPARE(notification->property("notexNotificationCornerRadius").toReal(), 12.0);
    QCOMPARE(timer->interval(), 5000);
    QCOMPARE(notification->property("notexNotificationFadeOutDuration").toInt(), 180);
    QVERIFY(notification->property("notexNotificationFadeOutStartsImmediately").toBool());
    QVERIFY(timer->isSingleShot());
    QVERIFY(timer->isActive());
    QTRY_VERIFY(notification->windowOpacity() > 0.99);

    const QStatusBar* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    QVERIFY(statusBar != nullptr);
    const QPoint notificationPosition = window.mapFromGlobal(notification->pos());
    QCOMPARE(notificationPosition.x(), 12);
    QCOMPARE(notificationPosition.y() + notification->height() + 12, statusBar->geometry().top());

    QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, filePathLabel->height() / 2));
    QVERIFY(notification->isVisible());
    QCOMPARE(fadeAnimation->state(), QAbstractAnimation::Running);
    QCOMPARE(fadeAnimation->easingCurve().type(), QEasingCurve::OutCubic);
    QTRY_VERIFY_WITH_TIMEOUT(notification->windowOpacity() < 0.95, 60);
    QTRY_VERIFY(notification->isHidden());

    QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, filePathLabel->height() / 2));
    QTRY_VERIFY(notification->windowOpacity() > 0.99);

    notex::ui::TextEditor* editor = window.activeDocument()->editor();
    QVERIFY(editor != nullptr);

    const auto showNotification = [&] {
        QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                          QPoint(20, filePathLabel->height() / 2));
        QTRY_VERIFY(notification->isVisible());
        QTRY_VERIFY(notification->windowOpacity() > 0.99);
    };
    const auto verifyClickDismisses = [&](QWidget* target, const QPoint& position) {
        QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, position);
        QCOMPARE(fadeAnimation->state(), QAbstractAnimation::Running);
        QCOMPARE(fadeAnimation->easingCurve().type(), QEasingCurve::OutCubic);
        QTRY_VERIFY(notification->isHidden());
    };

    verifyClickDismisses(notification, notification->rect().center());
    showNotification();
    verifyClickDismisses(emptyStatusSpace, emptyStatusSpace->rect().center());
    showNotification();
    verifyClickDismisses(editor->viewport(), editor->viewport()->rect().center());
    showNotification();
    verifyClickDismisses(commandBar, QPoint(commandBar->width() - 12, commandBar->height() / 2));
    showNotification();
    verifyClickDismisses(commandButton, commandButton->rect().center());
    showNotification();
    verifyClickDismisses(titleDragArea, titleDragArea->rect().center());

    showNotification();
    const QImage notificationImage = notification->grab().toImage();
    QCOMPARE(notificationImage.pixelColor(8, notificationImage.height() / 2),
             QColor(QStringLiteral("#f5f5f5")));

    timer->setInterval(20);
    timer->start();
    QTRY_COMPARE(fadeAnimation->state(), QAbstractAnimation::Running);
    QVERIFY(notification->isVisible());
    QTRY_VERIFY(notification->isHidden());

    timer->setInterval(5000);
    QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, filePathLabel->height() / 2));
    QTRY_VERIFY(notification->isVisible());
    QTest::mouseClick(notification, Qt::LeftButton);
    QCOMPARE(fadeAnimation->state(), QAbstractAnimation::Running);
    QCOMPARE(fadeAnimation->easingCurve().type(), QEasingCurve::OutCubic);
    QTRY_VERIFY_WITH_TIMEOUT(notification->windowOpacity() < 0.95, 60);
    QTRY_VERIFY(notification->isHidden());

    QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, filePathLabel->height() / 2));
    QTRY_VERIFY(notification->isVisible());
    QVERIFY(timer->isActive());
    window.addUntitledDocument();
    QVERIFY(notification->isHidden());
    QCOMPARE(fadeAnimation->state(), QAbstractAnimation::Stopped);
    QVERIFY(!timer->isActive());
    QCOMPARE(notification->windowOpacity(), 0.0);
}

void MainWindowTests::statusBarShowsCursorSelectionAndInputMode() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* positionLabel = window.findChild<QLabel*>(QStringLiteral("positionLabel"));
    auto* characterCountLabel = window.findChild<QLabel*>(QStringLiteral("characterCountLabel"));
    auto* wordCountLabel = window.findChild<QLabel*>(QStringLiteral("wordCountLabel"));
    auto* lineCountLabel = window.findChild<QLabel*>(QStringLiteral("lineCountLabel"));
    auto* inputModeLabel = window.findChild<QLabel*>(QStringLiteral("inputModeLabel"));
    auto* filePathLabel = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    auto* encodingLabel = window.findChild<QLabel*>(QStringLiteral("encodingLabel"));
    auto* lineEndingLabel = window.findChild<QLabel*>(QStringLiteral("lineEndingLabel"));
    auto* zoomLabel = window.findChild<QLabel*>(QStringLiteral("zoomLabel"));
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    QVERIFY(positionLabel != nullptr);
    QVERIFY(characterCountLabel != nullptr);
    QVERIFY(wordCountLabel != nullptr);
    QVERIFY(lineCountLabel != nullptr);
    QVERIFY(inputModeLabel != nullptr);
    QVERIFY(filePathLabel != nullptr);
    QVERIFY(encodingLabel != nullptr);
    QVERIFY(lineEndingLabel != nullptr);
    QVERIFY(zoomLabel != nullptr);
    QVERIFY(statusBar != nullptr);
    QVERIFY(window.findChild<QLabel*>(QStringLiteral("selectionLabel")) == nullptr);
    QCOMPARE(characterCountLabel->text(), QString::fromUtf8("Симв: 0"));
    QCOMPARE(wordCountLabel->text(), QString::fromUtf8("Слов: 0"));
    QCOMPARE(lineCountLabel->text(), QString::fromUtf8("Строк: 1"));
    QVERIFY(inputModeLabel->isHidden());
    QVERIFY(inputModeLabel->text().isEmpty());
    QCOMPARE(lineEndingLabel->text(), QStringLiteral("CRLF"));

    QVERIFY(statusBar->styleSheet().contains(QStringLiteral("border: none")));
    QCOMPARE(statusBar->property("notexEdgePadding").toInt(), 12);
    QCOMPARE(filePathLabel->contentsMargins().left(), 12);
    QCOMPARE(filePathLabel->contentsMargins().right(), 6);
    QCOMPARE(positionLabel->contentsMargins().left(), 3);
    QCOMPARE(positionLabel->contentsMargins().right(), 3);
    QCOMPARE(inputModeLabel->contentsMargins().left(), 3);
    QCOMPARE(inputModeLabel->contentsMargins().right(), 3);
    QCOMPARE(encodingLabel->contentsMargins().left(), 6);
    QCOMPARE(encodingLabel->contentsMargins().right(), 6);
    QCOMPARE(lineEndingLabel->contentsMargins().left(), 6);
    QCOMPARE(lineEndingLabel->contentsMargins().right(), 6);
    QCOMPARE(zoomLabel->contentsMargins().left(), 6);
    QCOMPARE(zoomLabel->contentsMargins().right(), 12);

    editor->setPlainText(QStringLiteral("12345\n678"));
    QCOMPARE(characterCountLabel->text(), QString::fromUtf8("Симв: 8"));
    QTRY_COMPARE(wordCountLabel->text(), QString::fromUtf8("Слов: 2"));
    QCOMPARE(lineCountLabel->text(), QString::fromUtf8("Строк: 2"));

    QTextCursor cursor = editor->textCursor();
    cursor.setPosition(0);
    cursor.setPosition(editor->document()->characterCount() - 1, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);

    QCOMPARE(positionLabel->text(), QString::fromUtf8("Стр: 2, стлб: 4"));
    QCOMPARE(characterCountLabel->text(), QString::fromUtf8("*Симв: 8"));
    QCOMPARE(wordCountLabel->text(), QString::fromUtf8("*Слов: 2"));
    QCOMPARE(lineCountLabel->text(), QString::fromUtf8("*Строк: 2"));
    QVERIFY(inputModeLabel->isHidden());
    QVERIFY(!editor->overwriteMode());

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    editor->setFocus();
    QTest::keyClick(editor, Qt::Key_Insert);
    QVERIFY(editor->overwriteMode());
    QCOMPARE(inputModeLabel->text(), QStringLiteral("OVR"));
    QVERIFY(!inputModeLabel->isHidden());
    QVERIFY(inputModeLabel->geometry().right() < positionLabel->geometry().left());
    QVERIFY(encodingLabel->geometry().right() < lineEndingLabel->geometry().left());
    QVERIFY(lineEndingLabel->geometry().right() < zoomLabel->geometry().left());

    QTest::keyClick(editor, Qt::Key_Insert);
    QVERIFY(!editor->overwriteMode());
    QVERIFY(inputModeLabel->isHidden());
    QVERIFY(inputModeLabel->text().isEmpty());

    cursor.clearSelection();
    editor->setTextCursor(cursor);
    QCOMPARE(characterCountLabel->text(), QString::fromUtf8("Симв: 8"));
    QCOMPARE(wordCountLabel->text(), QString::fromUtf8("Слов: 2"));
    QCOMPARE(lineCountLabel->text(), QString::fromUtf8("Строк: 2"));

    editor->setPlainText(QString::fromUtf8("один два\nтри 4"));
    QCOMPARE(characterCountLabel->text(), QString::fromUtf8("Симв: 13"));
    QTRY_COMPARE(wordCountLabel->text(), QString::fromUtf8("Слов: 4"));
    QCOMPARE(lineCountLabel->text(), QString::fromUtf8("Строк: 2"));

    window.setLineEnding(notex::core::LineEnding::Lf);
    QCOMPARE(lineEndingLabel->text(), QStringLiteral("LF"));
}

void MainWindowTests::statusBarTextUsesRequestedColorAndIsCentered() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    auto* filePathLabel = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    QVERIFY(statusBar != nullptr);
    QVERIFY(filePathLabel != nullptr);
    QVERIFY(statusBar->property("notexBarRelativeContents").toBool());

    const QColor expectedTextColor(QStringLiteral("#414141"));
    QCOMPARE(statusBar->palette().color(QPalette::WindowText), expectedTextColor);
    const QFont statusFont = statusBar->property("notexStatusBarVisualFont").value<QFont>();
    QCOMPARE(statusFont, notex::ui::defaultSegoeFont(12));
#ifdef Q_OS_WIN
    QCOMPARE(QFontInfo(statusFont).family(), statusFont.family());
#endif
    QCOMPARE(statusFont.pixelSize(), 12);
    QCOMPARE(statusFont.pointSizeF(), -1.0);
    QCOMPARE(statusFont.weight(), QFont::Normal);
    QCOMPARE(statusFont.hintingPreference(), QFont::PreferVerticalHinting);
    QVERIFY(!statusFont.italic());
    QVERIFY(usesGrayscaleTextAntialiasing(statusFont));

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto visibleInkBounds = [](const QImage& image, const QColor& background) {
        QRect bounds;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor color = image.pixelColor(x, y);
                const int distance = qAbs(color.red() - background.red()) +
                                     qAbs(color.green() - background.green()) +
                                     qAbs(color.blue() - background.blue());
                if (color.alpha() >= 250 && distance >= 100) {
                    bounds |= QRect(x, y, 1, 1);
                }
            }
        }
        return bounds;
    };
    QList<QLabel*> visibleLabels;
    for (QLabel* label : statusBar->findChildren<QLabel*>()) {
        if (!label->isVisible()) {
            continue;
        }
        visibleLabels.append(label);
        label->setText(QStringLiteral("H"));
    }
    QVERIFY(!visibleLabels.isEmpty());
    QCoreApplication::processEvents();

    const QImage statusImage = statusBar->grab().toImage();
    struct UppercaseProbe {
        QLabel* label = nullptr;
        QRect localInk;
        qreal top = 0.0;
        qreal bottom = 0.0;
        qreal pixelRatio = 1.0;
    };
    QList<UppercaseProbe> uppercaseProbes;
    qreal commonUppercaseTop = 0.0;
    qreal commonUppercaseBottom = 0.0;
    for (QLabel* label : visibleLabels) {
        QCOMPARE(label->palette().color(QPalette::WindowText), expectedTextColor);
        QCOMPARE(label->font(), statusFont);
        QCOMPARE(label->alignment() & Qt::AlignVertical_Mask, Qt::AlignVCenter);
        QVERIFY(label->property("notexVisualTextCentered").toBool());
        QCOMPARE(label->property("notexVisualTextVerticalOffset").toInt(), 0);
        QVERIFY(label->property("notexUsesStatusBarTextBand").toBool());

        const QImage probeImage = label->grab().toImage();
        const qreal pixelRatio = probeImage.devicePixelRatio();
        const QRect glyphInk = visibleInkBounds(probeImage, QColor(238, 238, 238));
        QVERIFY2(glyphInk.isValid(), qPrintable(label->objectName()));
        const qreal glyphTop = label->mapTo(statusBar, QPoint()).y() + glyphInk.top() / pixelRatio;
        const qreal glyphBottom =
            label->mapTo(statusBar, QPoint()).y() + (glyphInk.bottom() + 1) / pixelRatio;
        const qreal tolerance = qFuzzyCompare(pixelRatio, 1.0) ? 0.01 : 1.0 / pixelRatio;
        const int left = qRound(label->mapTo(statusBar, QPoint()).x() * pixelRatio);
        const int right =
            qRound((label->mapTo(statusBar, QPoint()).x() + label->width()) * pixelRatio);
        const QRect inkInBar = visibleInkBounds(
            statusImage.copy(left, 0, right - left, statusImage.height()), QColor(238, 238, 238));
        QVERIFY2(inkInBar.isValid(), qPrintable(label->objectName()));
        const int topInset = inkInBar.top();
        const int bottomInset = statusImage.height() - inkInBar.bottom() - 1;
        QVERIFY2(qAbs(topInset - bottomInset) <= 1,
                 qPrintable(QStringLiteral("%1: поля H сверху %2 px, снизу %3 px")
                                .arg(label->objectName())
                                .arg(topInset)
                                .arg(bottomInset)));
        QVERIFY(glyphInk.top() > 0);
        QVERIFY(glyphInk.bottom() + 1 < probeImage.height());
        if (uppercaseProbes.isEmpty()) {
            commonUppercaseTop = glyphTop;
            commonUppercaseBottom = glyphBottom;
        }
        QVERIFY2(qAbs(glyphTop - commonUppercaseTop) <= tolerance &&
                     qAbs(glyphBottom - commonUppercaseBottom) <= tolerance,
                 qPrintable(QStringLiteral("%1: H находится не на общей базовой линии")
                                .arg(label->objectName())));
        uppercaseProbes.append({label, glyphInk, glyphTop, glyphBottom, pixelRatio});
    }

    for (QLabel* label : visibleLabels) {
        label->setText(QStringLiteral("Hg"));
    }
    QCoreApplication::processEvents();
    for (const UppercaseProbe& uppercaseProbe : uppercaseProbes) {
        const QImage probeImage = uppercaseProbe.label->grab().toImage();
        QCOMPARE(probeImage.devicePixelRatio(), uppercaseProbe.pixelRatio);
        const QRect uppercaseArea(uppercaseProbe.localInk.left(), 0,
                                  uppercaseProbe.localInk.width(), probeImage.height());
        const QRect uppercaseInk =
            visibleInkBounds(probeImage.copy(uppercaseArea), QColor(238, 238, 238));
        QVERIFY2(uppercaseInk.isValid(), qPrintable(uppercaseProbe.label->objectName()));
        const qreal labelTop = uppercaseProbe.label->mapTo(statusBar, QPoint()).y();
        const qreal uppercaseTop = labelTop + uppercaseInk.top() / uppercaseProbe.pixelRatio;
        const qreal uppercaseBottom =
            labelTop + (uppercaseInk.bottom() + 1) / uppercaseProbe.pixelRatio;
        const qreal tolerance =
            qFuzzyCompare(uppercaseProbe.pixelRatio, 1.0) ? 0.01 : 1.0 / uppercaseProbe.pixelRatio;
        QVERIFY2(qAbs(uppercaseTop - uppercaseProbe.top) <= tolerance &&
                     qAbs(uppercaseBottom - uppercaseProbe.bottom) <= tolerance,
                 qPrintable(QStringLiteral("%1: добавление g сдвинуло H")
                                .arg(uppercaseProbe.label->objectName())));

        const QRect glyphInk = visibleInkBounds(probeImage, QColor(238, 238, 238));
        QVERIFY2(glyphInk.isValid(), qPrintable(uppercaseProbe.label->objectName()));
        const qreal glyphBottom = labelTop + (glyphInk.bottom() + 1) / uppercaseProbe.pixelRatio;
        QVERIFY2(glyphBottom >= uppercaseProbe.bottom + 1.0 / uppercaseProbe.pixelRatio,
                 qPrintable(QStringLiteral("%1: нижняя часть g обрезана")
                                .arg(uppercaseProbe.label->objectName())));
        QVERIFY2(glyphInk.bottom() < probeImage.height() - 1,
                 qPrintable(uppercaseProbe.label->objectName()));
    }
}

void MainWindowTests::statusBarHighlightsShareVerticalCenter() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    QVERIFY(statusBar != nullptr);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    int highlightedLabelCount = 0;
    for (QLabel* label : statusBar->findChildren<QLabel*>()) {
        if (!label->isVisible() || !label->property("notexInteractiveStatusMetric").toBool()) {
            continue;
        }

        const QPointF localPosition(label->contentsRect().center());
        const QPointF globalPosition = label->mapToGlobal(localPosition.toPoint());
        QEnterEvent enterEvent(localPosition, localPosition, globalPosition);
        QApplication::sendEvent(label, &enterEvent);
        QTRY_VERIFY(label->property("notexHighlighted").toBool());

        const QImage image = label->grab().toImage();
        QRect highlightBounds;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor color = image.pixelColor(x, y);
                const int distance =
                    qAbs(color.red() - 220) + qAbs(color.green() - 220) + qAbs(color.blue() - 220);
                if (color.alpha() >= 250 && distance <= 3) {
                    highlightBounds |= QRect(x, y, 1, 1);
                }
            }
        }
        QVERIFY2(highlightBounds.isValid(), qPrintable(label->objectName()));
        const qreal pixelRatio = image.devicePixelRatio();
        const qreal labelTop = label->mapTo(statusBar, QPoint()).y();
        const qreal highlightTop = labelTop + highlightBounds.top() / pixelRatio;
        const qreal highlightBottom = labelTop + (highlightBounds.bottom() + 1) / pixelRatio;
        const qreal edgeTolerance = qFuzzyCompare(pixelRatio, 1.0) ? 0.01 : 1.0 / pixelRatio;
        QVERIFY2(qAbs(highlightTop - 5.0) <= edgeTolerance, qPrintable(label->objectName()));
        QVERIFY2(qAbs(highlightBottom - 26.0) <= edgeTolerance, qPrintable(label->objectName()));
        QVERIFY(labelTop <= 5.0);
        QVERIFY(labelTop + label->height() >= 26.0);
        ++highlightedLabelCount;

        QEvent leaveEvent(QEvent::Leave);
        QApplication::sendEvent(label, &leaveEvent);
    }
    QCOMPARE(highlightedLabelCount, 4);
}

void MainWindowTests::statusBarFontCanBeSelectedSeparately() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    auto* statusBarFontAction = window.findChild<QAction*>(QStringLiteral("statusBarFontAction"));
    QVERIFY(statusBar != nullptr);
    QVERIFY(statusBarFontAction != nullptr);
    const QFont initialStatusFont = statusBar->font();
    QCOMPARE(initialStatusFont.hintingPreference(), QFont::PreferVerticalHinting);
    const QFont interfaceFont = window.font();

    QFont dialogFont(QStringLiteral("Consolas"));
    dialogFont.setStyleName(QStringLiteral("Regular"));
    dialogFont.setPixelSize(14);
    dialogFont.setHintingPreference(QFont::PreferFullHinting);
    dialogFont.setStretch(QFont::Expanded);
    dialogFont.setLetterSpacing(QFont::PercentageSpacing, 125.0);
    bool dialogAccepted = false;
    QTimer::singleShot(0, &window, [&] {
        for (QWidget* widget : QApplication::allWidgets()) {
            auto* dialog = qobject_cast<notex::ui::LogicalPixelFontEditor*>(widget);
            if (dialog == nullptr) {
                continue;
            }
            dialog->setCurrentFont(dialogFont);
            dialogAccepted = true;
            notex::test::applySettingsEditor(dialog);
            return;
        }
    });
    statusBarFontAction->trigger();
    QCoreApplication::processEvents();

    QVERIFY(dialogAccepted);
    const QFont selectedStatusFont = statusBar->font();
    QCOMPARE(selectedStatusFont.family(), dialogFont.family());
    QCOMPARE(selectedStatusFont.styleName(), dialogFont.styleName());
    QCOMPARE(selectedStatusFont.pixelSize(), dialogFont.pixelSize());
    QCOMPARE(selectedStatusFont.stretch(), static_cast<int>(QFont::Unstretched));
    QCOMPARE(selectedStatusFont.letterSpacing(), 100.0);
    QCOMPARE(selectedStatusFont.wordSpacing(), 0.0);
    QCOMPARE(selectedStatusFont.hintingPreference(), QFont::PreferFullHinting);
    QCOMPARE(statusBar->property("notexStatusBarVisualFont").value<QFont>(), selectedStatusFont);
    QCOMPARE(window.font(), interfaceFont);
    for (QLabel* label : statusBar->findChildren<QLabel*>()) {
        QCOMPARE(label->font(), selectedStatusFont);
    }
}

void MainWindowTests::notificationAndToolTipFontsCanBeSelectedSeparately() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* notificationFontAction =
        window.findChild<QAction*>(QStringLiteral("notificationFontAction"));
    auto* toolTipFontAction = window.findChild<QAction*>(QStringLiteral("toolTipFontAction"));
    auto* filePathLabel = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    QVERIFY(notificationFontAction != nullptr);
    QVERIFY(toolTipFontAction != nullptr);
    QVERIFY(filePathLabel != nullptr);

    const QFont initialToolTipFont = notex::ui::toolTipFont(*qApp);
    const QColor initialToolTipColor = notex::ui::toolTipTextColor(*qApp);
    const auto restoreToolTip = qScopeGuard([&] {
        QToolTip::hideText();
        notex::ui::setToolTipFont(*qApp, initialToolTipFont);
        notex::ui::setToolTipTextColor(*qApp, initialToolTipColor);
    });

    const auto selectFont = [&](QAction* action, const QFont& font, const QColor& color) {
        bool dialogAccepted = false;
        QTimer::singleShot(0, &window, [&] {
            auto* dialog = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
            if (!dialog) {
                return;
            }
            dialog->setCurrentFont(font);
            dialog->setCurrentColor(color);
            dialogAccepted = true;
            notex::test::applySettingsEditor(dialog);
        });
        action->trigger();
        QCoreApplication::processEvents();
        QVERIFY(dialogAccepted);
    };

    QFont notificationFont(QStringLiteral("Consolas"));
    notificationFont.setStyleName(QStringLiteral("Regular"));
    notificationFont.setPixelSize(15);
    notificationFont.setHintingPreference(QFont::PreferFullHinting);
    const QColor notificationColor(QStringLiteral("#285f82"));
    selectFont(notificationFontAction, notificationFont, notificationColor);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, filePathLabel->height() / 2));
    auto* notification = window.findChild<QWidget*>(QStringLiteral("saveRequiredNotification"));
    QVERIFY(notification != nullptr);
    auto* notificationText =
        notification->findChild<QLabel*>(QStringLiteral("transientNotificationText"));
    QVERIFY(notificationText != nullptr);
    QCOMPARE(notificationText->font().family(), notificationFont.family());
    QCOMPARE(notificationText->font().pixelSize(), notificationFont.pixelSize());
    QCOMPARE(notificationText->font().hintingPreference(), QFont::PreferFullHinting);
    QCOMPARE(notificationText->palette().color(QPalette::WindowText), notificationColor);

    QFont selectedToolTipFont(QStringLiteral("Consolas"));
    selectedToolTipFont.setStyleName(QStringLiteral("Regular"));
    selectedToolTipFont.setPixelSize(18);
    selectedToolTipFont.setHintingPreference(QFont::PreferNoHinting);
    const QColor selectedToolTipColor(QStringLiteral("#653c18"));
    selectFont(toolTipFontAction, selectedToolTipFont, selectedToolTipColor);

    QCOMPARE(notificationText->font().pixelSize(), notificationFont.pixelSize());
    QCOMPARE(notificationText->palette().color(QPalette::WindowText), notificationColor);
    QCOMPARE(notex::ui::toolTipFont(*qApp).pixelSize(), selectedToolTipFont.pixelSize());
    QCOMPARE(notex::ui::toolTipFont(*qApp).hintingPreference(), QFont::PreferNoHinting);
    QCOMPARE(notex::ui::toolTipTextColor(*qApp), selectedToolTipColor);

    QToolTip::showText(window.mapToGlobal(QPoint(120, 80)), QStringLiteral("Подсказка"), &window,
                       {}, 5000);
    QTRY_VERIFY(QToolTip::isVisible());
    QWidget* visibleToolTip = nullptr;
    for (QWidget* widget : QApplication::allWidgets()) {
        if (widget->windowType() == Qt::ToolTip && widget->isVisible()) {
            visibleToolTip = widget;
            break;
        }
    }
    QVERIFY(visibleToolTip != nullptr);
    QCOMPARE(visibleToolTip->font().family(), selectedToolTipFont.family());
    QCOMPARE(visibleToolTip->font().pixelSize(), selectedToolTipFont.pixelSize());
    QCOMPARE(visibleToolTip->font().hintingPreference(), QFont::PreferNoHinting);
    QCOMPARE(visibleToolTip->palette().color(QPalette::ToolTipText), selectedToolTipColor);
}

void MainWindowTests::statusBarControlsZoom() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* zoomLabel = window.findChild<QLabel*>(QStringLiteral("zoomLabel"));
    auto* zoomMenu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    QVERIFY(zoomLabel != nullptr);
    QVERIFY(zoomMenu != nullptr);
    QVERIFY(zoomLabel->property("notexInteractiveStatusMetric").toBool());
    QCOMPARE(zoomLabel->contentsMargins().left(), 6);
    QCOMPARE(zoomLabel->contentsMargins().right(), 12);
    QCOMPARE(zoomLabel->focusPolicy(), Qt::TabFocus);
    QCOMPARE(zoomMenu->actions().size(), 6);
    QVERIFY(zoomMenu->actions().at(2)->isSeparator());
    const auto commands = zoomMenu->actions().mid(3);
    QCOMPARE(commands.at(0)->text(), QString::fromUtf8("Увеличить масштаб"));
    QCOMPARE(commands.at(1)->text(), QString::fromUtf8("Уменьшить масштаб"));
    QCOMPARE(commands.at(2)->text(), QString::fromUtf8("Сбросить масштаб"));

    commands.at(0)->trigger();
    QCOMPARE(zoomLabel->text(), QStringLiteral("110%"));
    commands.at(2)->trigger();
    QCOMPARE(zoomLabel->text(), QStringLiteral("100%"));

    auto* commandBar = window.findChild<notex::ui::CommandBar*>();
    QVERIFY(commandBar != nullptr);
    bool viewMenuExists = false;
    for (QAction* action : commandBar->actions()) {
        if (action->text() == QString::fromUtf8("Вид")) {
            viewMenuExists = true;
            break;
        }
    }
    QVERIFY(!viewMenuExists);
    for (QAction* command : commands) {
        QVERIFY(window.actions().contains(command));
    }

    // Уводим нижний правый угол из области плавающих панелей рабочего стола.
    window.move(window.screen()->availableGeometry().topLeft() + QPoint(40, 40));
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTest::mouseMove(window.activeDocument()->editor()->viewport());
    const QPoint zoomActivePosition = zoomLabel->rect().center();
    QTest::mouseMove(zoomLabel, zoomActivePosition);
    QTRY_VERIFY(zoomLabel->property("notexHighlighted").toBool());
    QTest::mouseClick(zoomLabel, Qt::LeftButton, Qt::NoModifier, zoomActivePosition);
    QTRY_VERIFY(zoomMenu->isVisible());
    QVERIFY(zoomLabel->property("notexHighlighted").toBool());
    QVERIFY(zoomMenu->property("notexSymmetricTextMargins").toBool());
    QCOMPARE(zoomMenu->property("notexMenuSymmetricContentMargin").toInt(), 15);
    const QFont zoomMenuFont = zoomMenu->property("notexMenuVisualFont").value<QFont>();
    const QFontMetricsF zoomMetrics(zoomMenuFont);
    int widestZoomCommand = 0;
    int widestZoomShortcut = 0;
    for (const QAction* action : commands) {
        widestZoomCommand =
            std::max(widestZoomCommand, qCeil(zoomMetrics.horizontalAdvance(action->text())));
        widestZoomShortcut = std::max(widestZoomShortcut,
                                      qCeil(zoomMetrics.horizontalAdvance(
                                          action->shortcut().toString(QKeySequence::NativeText))));
    }
    const int expectedZoomWidth =
        widestZoomCommand + (widestZoomShortcut > 0 ? 30 + widestZoomShortcut : 0) + 30;
    QVERIFY(zoomMenu->actionGeometry(commands.constFirst()).width() >= expectedZoomWidth);
    QTest::mouseMove(zoomMenu, zoomMenu->actionGeometry(commands.constFirst()).center());
    QTRY_VERIFY(!zoomLabel->property("notexHighlighted").toBool());
    zoomMenu->hide();
}

static QString visibleZoomTipText() {
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (widget->objectName() == QStringLiteral("zoomValueTip") && widget->isVisible()) {
            return qobject_cast<QLabel*>(widget)->text();
        }
    }
    return {};
}

void MainWindowTests::zoomMenuSupportsExactValues() {
    notex::ui::MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    auto* status = window.findChild<QLabel*>(QStringLiteral("zoomLabel"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    QVERIFY(status && menu);
    auto* slider = menu->findChild<QSlider*>(QStringLiteral("zoomSlider"));
    auto* input = menu->findChild<QSpinBox*>(QStringLiteral("zoomPercentInput"));
    QVERIFY(slider && input);
    auto* number = input->findChild<QLineEdit*>();
    QVERIFY(number);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseClick(status, Qt::LeftButton);
    QTRY_VERIFY(menu->isVisible());

    QTest::keyClick(menu, Qt::Key_Tab);
    QTRY_VERIFY(slider->hasFocus());
    QTest::keyClick(slider, Qt::Key_Tab);
    QTRY_VERIFY(input->hasFocus());
    QTest::keyClick(input, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClicks(input, QStringLiteral("137"));
    QTest::keyClick(input, Qt::Key_Return);
    QVERIFY(menu->isVisible());
    QCOMPARE(slider->value(), 137);
    QCOMPARE(number->text(), QStringLiteral("137"));
    QCOMPARE(status->text(), QStringLiteral("137%"));
    QVERIFY(editor->font().pixelSize() > 16);

    QTest::keyClick(input, Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(number->selectedText(), QStringLiteral("137"));
    QTest::keyClick(input, Qt::Key_End);
    QTest::keyClick(input, Qt::Key_Right);
    QCOMPARE(number->cursorPosition(), 3);
    QTest::keyClick(input, Qt::Key_Home);
    QTest::mouseClick(number, Qt::LeftButton, Qt::NoModifier,
                      QPoint(number->width() - 3, number->height() / 2));
    QCOMPARE(number->cursorPosition(), 3);
    QTest::keyClick(input, Qt::Key_Home, Qt::ShiftModifier);
    QCOMPARE(number->selectedText(), QStringLiteral("137"));

    QTest::keyClick(input, Qt::Key_Backtab);
    QTRY_VERIFY(slider->hasFocus());
    QTest::keyClick(slider, Qt::Key_Right);
    QCOMPARE(input->value(), 138);
    QCOMPARE(status->text(), QStringLiteral("138%"));

    const QPoint left(1, slider->height() / 2);
    const QPoint right(slider->width() - 2, left.y());
    QTest::mouseMove(slider, right);
    QTRY_COMPARE(visibleZoomTipText(), QStringLiteral("500%"));
    QCOMPARE(input->value(), 138);
    QTest::mousePress(slider, Qt::LeftButton, Qt::NoModifier, right);
    QCOMPARE(input->value(), 500);
    QCOMPARE(status->text(), QStringLiteral("500%"));
    QTest::mouseMove(slider, left);
    QTRY_COMPARE(input->value(), 10);
    QCOMPARE(status->text(), QStringLiteral("10%"));
    QTRY_COMPARE(visibleZoomTipText(), QStringLiteral("10%"));
    const QPoint middle(slider->width() / 2, left.y());
    QTest::mouseMove(slider, middle);
    QTRY_VERIFY(qAbs(input->value() - 255) <= 2);
    QCOMPARE(status->text(), input->text() + QLatin1Char('%'));
    QTRY_COMPARE(visibleZoomTipText(), status->text());
    QTest::mouseRelease(slider, Qt::LeftButton, Qt::NoModifier, middle);
    QVERIFY(menu->isVisible());
    QTest::mouseMove(slider, middle + QPoint(1, 0));
    QTRY_COMPARE(visibleZoomTipText(), status->text());

    menu->actions().constLast()->trigger();
    QCOMPARE(slider->value(), 100);
    QCOMPARE(input->value(), 100);
    QCOMPARE(status->text(), QStringLiteral("100%"));
    QTest::keyClick(menu, Qt::Key_Escape);
    QTRY_VERIFY(!menu->isVisible());
    QVERIFY(visibleZoomTipText().isEmpty());
}

void MainWindowTests::zoomMenuScaleGeometry() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* status = window.findChild<QLabel*>(QStringLiteral("zoomLabel"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    QVERIFY(status && menu);
    auto* slider = menu->findChild<QSlider*>(QStringLiteral("zoomSlider"));
    auto* input = menu->findChild<QSpinBox*>(QStringLiteral("zoomPercentInput"));
    QVERIFY(slider && input);
    auto* number = input->findChild<QLineEdit*>();
    auto* find = window.findChild<QLineEdit*>(QStringLiteral("findTextEdit"));
    auto* replace = window.findChild<QLineEdit*>(QStringLiteral("replaceTextEdit"));
    QVERIFY(number && find && replace);
    const auto endpoints = input->parentWidget()->findChildren<QLabel*>();
    QCOMPARE(endpoints.size(), 2);
    QCOMPARE(endpoints.at(0)->text(), QStringLiteral("10%"));
    QCOMPARE(endpoints.at(1)->text(), QStringLiteral("500%"));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseClick(status, Qt::LeftButton);
    QTRY_VERIFY(menu->isVisible());

    QCOMPARE(menu->width(), 294);
    const auto menuFont = notex::ui::contextMenuFont(*qApp);
    QCOMPARE(number->font(), menuFont);
    QCOMPARE(input->height(), find->minimumHeight());
    QCOMPARE(input->height(), replace->minimumHeight());
    const auto appearance = notex::ui::findPanelAppearance(*qApp);
    QCOMPARE(number->palette().color(QPalette::Active, QPalette::Highlight),
             find->palette().color(QPalette::Active, QPalette::Highlight));
    const int fieldY = input->mapTo(menu, QPoint()).y();
    for (auto* endpoint : endpoints) {
        QCOMPARE(endpoint->font(), menuFont);
        QCOMPARE(endpoint->mapTo(menu, QPoint()).y(), fieldY);
        QCOMPARE(endpoint->height(), input->height());
    }

    const qreal dpr = menu->devicePixelRatioF();
    const auto centerX = [menu, dpr](QWidget* widget) {
        return (widget->mapTo(menu, QPoint()).x() + widget->width() / 2.0) * dpr;
    };
    const auto centerDifference = [&] { return qAbs(centerX(slider) - centerX(input)); };
    QVERIFY(centerDifference() <= 0.5);
    if (qFuzzyCompare(dpr, 1.0)) {
        const QPoint inputPosition = input->pos();
        for (const int offset : {-1, 1}) {
            input->move(inputPosition + QPoint(offset, 0));
            QVERIFY(centerDifference() > 0.5);
        }
        input->move(inputPosition);
    }
    QVERIFY(input->mapTo(menu, QPoint()).y() >=
            slider->mapTo(menu, QPoint()).y() + slider->height());
    const auto commandRect = menu->actionGeometry(menu->actions().at(3));
    const int commandInset = menu->property("notexMenuSymmetricContentMargin").toInt();
    QVERIFY(input->mapTo(menu, QPoint(0, input->height())).y() < commandRect.top());
    QCOMPARE(slider->mapTo(menu, QPoint()).x(), commandRect.left() + commandInset);
    QCOMPARE(slider->mapTo(menu, QPoint(slider->width(), 0)).x(),
             commandRect.right() + 1 - commandInset);
    const qreal leftInset =
        endpoints.at(0)->mapTo(menu, endpoints.at(0)->contentsRect().topLeft()).x() -
        slider->mapTo(menu, QPoint()).x();
    const qreal rightInset =
        slider->mapTo(menu, QPoint(slider->width(), 0)).x() -
        endpoints.at(1)->mapTo(menu, endpoints.at(1)->contentsRect().topRight()).x() - 1;
    QCOMPARE(leftInset, 0.0);
    QCOMPARE(rightInset, 0.0);

    QTest::mouseMove(menu, commandRect.center());
    const auto plain = menu->grab().toImage();
    const QPoint sliderOrigin = slider->mapTo(menu, QPoint());
    const QRect sliderRow = menu->actionGeometry(menu->actions().constFirst());
    QCOMPARE(sliderOrigin.y() - sliderRow.top(), 8);
    const int trackX = qRound((sliderOrigin.x() + slider->width() / 2.0) * dpr);
    const int middleY = qRound((sliderOrigin.y() + slider->height() / 2.0) * dpr);
    const int outsideY = middleY - qRound(11 * dpr);
    const QRgb background = plain.pixel(trackX, outsideY);
    const int fieldCenter = qRound(centerX(input));
    int fieldTop = qRound(fieldY * dpr) - 1;
    while (fieldTop < qRound(fieldY * dpr) + 1 &&
           plain.pixel(fieldCenter, fieldTop) == background) {
        ++fieldTop;
    }
    for (auto* endpoint : endpoints) {
        const int left = qRound(endpoint->mapTo(menu, QPoint()).x() * dpr);
        const QRect ink =
            contrastingPixelBounds(plain.copy(left, fieldTop, qRound(endpoint->width() * dpr),
                                              qRound(endpoint->height() * dpr)),
                                   QColor::fromRgba(background));
        QVERIFY(!ink.isEmpty());
        QCOMPARE(ink.top(), 0);
    }

    const auto borderMatches = [fieldCenter, fieldTop, dpr](const QImage& image,
                                                            const QColor& color) {
        for (int offset = 0; offset < qCeil(dpr) + 1; ++offset) {
            const auto actual = image.pixelColor(fieldCenter, fieldTop + offset);
            // На дробном DPR рамка может занимать только часть растровой строки.
            if (std::max({qAbs(actual.red() - color.red()), qAbs(actual.green() - color.green()),
                          qAbs(actual.blue() - color.blue())}) <= 35) {
                return true;
            }
        }
        return false;
    };
    QVERIFY(borderMatches(plain, appearance.fieldBorder));
    int trackBottom = middleY;
    while (trackBottom < fieldTop && plain.pixel(trackX, trackBottom) != background) {
        ++trackBottom;
    }
    const int trackGap = fieldTop - trackBottom;
    QCOMPARE(trackGap, qRound(14 * dpr));

    const QRect separator = menu->actionGeometry(menu->actions().at(2));
    int separatorTop = qRound(separator.top() * dpr);
    const int separatorEnd = qRound((separator.bottom() + 1) * dpr);
    while (separatorTop < separatorEnd && plain.pixel(fieldCenter, separatorTop) == background) {
        ++separatorTop;
    }
    QVERIFY(separatorTop < separatorEnd);
    int fieldBottom = qRound((fieldY + input->height()) * dpr) - qCeil(dpr);
    while (fieldBottom < separatorTop && plain.pixel(fieldCenter, fieldBottom) != background) {
        ++fieldBottom;
    }
    const int separatorGap = separatorTop - fieldBottom;
    if (qFuzzyCompare(dpr, 1.25)) {
        QCOMPARE(separatorGap, 14);
    } else {
        QVERIFY(qAbs(separatorGap - qRound(11 * dpr)) <= 1);
    }

    const int fieldLeft = qRound(input->mapTo(menu, QPoint()).x() * dpr);
    const int fillY = qRound((fieldY + input->height() / 2.0) * dpr);
    QCOMPARE(plain.pixelColor(fieldLeft + qRound(7 * dpr), fillY), appearance.fieldBackground);
    const auto thickness = [middleY, dpr, background, &plain](int x) {
        int pixels = 0;
        for (int y = middleY - qRound(11 * dpr); y <= middleY + qRound(11 * dpr); ++y) {
            pixels += plain.pixel(x, y) != background;
        }
        return pixels;
    };
    QCOMPARE(thickness(trackX), qRound(4 * dpr));
    const qreal travelInset = leftInset + 2;
    const qreal expectedThumbCenter =
        travelInset + (slider->width() - 2 * travelInset) * (90.0 / 490.0);
    const int thumbX = qRound((sliderOrigin.x() + expectedThumbCenter) * dpr);
    const int thumbTop = qRound((sliderOrigin.y() + slider->height() / 2.0 - 9) * dpr);
    QVERIFY(qAbs(thickness(thumbX) - qRound(18 * dpr)) <= 1);
    QVERIFY(plain.pixel(thumbX, thumbTop) != plain.pixel(thumbX - qRound(2 * dpr), thumbTop));

    QTest::mouseMove(slider, QPoint(slider->width() / 2, slider->height() / 2));
    QTRY_VERIFY(!visibleZoomTipText().isEmpty());
    QCOMPARE(menu->activeAction(), menu->actions().constFirst());
    const auto hovered = menu->grab().toImage();
    QVERIFY(plain.pixel(trackX, middleY) != hovered.pixel(trackX, middleY));
    QCOMPARE(hovered.pixel(thumbX + qRound(5 * dpr), middleY - qRound(5 * dpr)), background);
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(plain.save(artifacts.filePath(QStringLiteral("zoom-menu.png"))));
    QVERIFY(hovered.save(artifacts.filePath(QStringLiteral("zoom-menu-hover.png"))));
    input->setFocus(Qt::TabFocusReason);
    QTRY_VERIFY(input->hasFocus());
    const auto focused = menu->grab().toImage();
    QVERIFY(borderMatches(focused, appearance.fieldFocusBorder));
    QVERIFY(focused.save(artifacts.filePath(QStringLiteral("zoom-menu-focus.png"))));

    const auto restoreShadow = qScopeGuard([&] {
        notex::ui::setFindPanelFieldShadowEnabled(*qApp, appearance.fieldShadowEnabled);
        notex::ui::setFindPanelFieldShadowWidth(*qApp, appearance.fieldShadowWidth);
        notex::ui::setFindPanelFieldShadowIntensity(*qApp, appearance.fieldShadowIntensity);
        notex::ui::setFindPanelColor(*qApp, notex::ui::FindPanelColorPart::FieldShadow,
                                     appearance.fieldShadowColor);
    });
    notex::ui::setFindPanelFieldShadowWidth(*qApp, 5);
    notex::ui::setFindPanelFieldShadowIntensity(*qApp, 60);
    notex::ui::setFindPanelColor(*qApp, notex::ui::FindPanelColorPart::FieldShadow, Qt::red);
    notex::ui::setFindPanelFieldShadowEnabled(*qApp, true);
    const auto shadowed = menu->grab().toImage();
    const int shadowY = fieldTop - qRound(2 * dpr);
    const auto shadowPixel = shadowed.pixelColor(fieldCenter, shadowY);
    QVERIFY(shadowPixel.red() > focused.pixelColor(fieldCenter, shadowY).red());
    QVERIFY(shadowPixel.red() > shadowPixel.green());
    qInfo().noquote() << QStringLiteral(
                             "Zoom menu DPR=%1, track=%2 px, thumb=%3 px, center offset=%4 px, "
                             "menu width=%5 px, input height=%6 px, top padding=%7 px, "
                             "track gap=%8 px, separator gap=%9 px")
                             .arg(dpr)
                             .arg(thickness(trackX))
                             .arg(thickness(thumbX))
                             .arg(centerDifference())
                             .arg(plain.width())
                             .arg(input->height())
                             .arg(qRound((sliderOrigin.y() - sliderRow.top()) * dpr))
                             .arg(trackGap)
                             .arg(separatorGap);
    menu->hide();
}

void MainWindowTests::recentDocumentsMenu_data() { extendedEncodingMenuOpensOnHover_data(); }

void MainWindowTests::recentDocumentsMenu() {
    using namespace notex::ui;
    QFETCH(int, pixelSize);
    const QFont original = contextMenuFont(*qApp);
    const auto restore = qScopeGuard([&] { setContextMenuFont(*qApp, original); });
    if (pixelSize) {
        QFont font = original;
        font.setPixelSize(pixelSize);
        setContextMenuFont(*qApp, font);
    }
    MainWindow window;
    window.addUntitledDocument();
    window.move(window.screen()->availableGeometry().topLeft() + QPoint(10, 10));
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* arrow = window.findChild<QToolButton*>("tabMenuButton");
    auto* menu = window.findChild<QMenu*>("titleCommandMenu");
    auto* recent = window.findChild<QMenu*>("recentDocumentsMenu");
    QVERIFY(arrow && menu && recent);
    const QDir output(notex::test::testArtifactDirectory());
    QTest::mouseClick(arrow, Qt::LeftButton);
    QTRY_VERIFY(menu->isVisible());
    QVERIFY(QTest::qWaitForWindowExposed(menu));
    const QPoint position = menu->actionGeometry(recent->menuAction()).center();
    QCursor::setPos(menu->mapToGlobal(position));
    QTest::mouseMove(menu->windowHandle(), position);
    QTRY_VERIFY(recent->isVisible());
    QVERIFY(QTest::qWaitForWindowExposed(recent));
    QCOMPARE(recent->actions().size(), 1);
    QCOMPARE(recent->actions().first()->text(), QStringLiteral("Нет недавних документов"));
    QVERIFY(!recent->actions().first()->isEnabled());
    QVERIFY(recent->geometry().left() > menu->geometry().left());
    QVERIFY(
        menu->grab().save(output.filePath(QStringLiteral("recent-parent-%1.png").arg(pixelSize))));
    QVERIFY(
        recent->grab().save(output.filePath(QStringLiteral("recent-empty-%1.png").arg(pixelSize))));
    QTest::keyClick(recent, Qt::Key_Left);
    QTRY_VERIFY(!recent->isVisible());
    QStringList paths{QDir::rootPath() + QStringLiteral("Папка & файлы/").repeated(60) +
                      QStringLiteral("Отчёт №1.txt")};
    for (int i = 1; i < 20; ++i)
        paths.append(QDir::rootPath() + QStringLiteral("Архив & копии/Пример %1.txt").arg(i));
    window.setRecentDocuments(paths);
    QSignalSpy opened(&window, &MainWindow::recentDocumentRequested);
    QSignalSpy cleared(&window, &MainWindow::clearRecentDocumentsRequested);
    menu->setActiveAction(recent->menuAction());
    QTest::keyClick(menu, Qt::Key_Right);
    QTRY_VERIFY(recent->isVisible());
    QVERIFY(QTest::qWaitForWindowExposed(recent));
    QCOMPARE(recent->actions().size(), 22);
    const auto* first = recent->actions().first();
    QCOMPARE(first->toolTip(), QDir::toNativeSeparators(paths.first()));
    QVERIFY(first->text().contains(QChar(0x2026)));
    QVERIFY(first->text().endsWith(QStringLiteral("№1.txt")));
    QCOMPARE(recent->actions().at(1)->text(),
             QDir::toNativeSeparators(paths.at(1)).replace("&", "&&"));
    QVERIFY(recent->screen()->geometry().contains(recent->geometry()));
    QVERIFY(
        recent->grab().save(output.filePath(QStringLiteral("recent-full-%1.png").arg(pixelSize))));
    QTest::keyClick(recent, Qt::Key_End);
    QCOMPARE(recent->activeAction(), recent->actions().last());
    QCOMPARE(recent->activeAction()->text(),
             QStringLiteral("Очистить список последних документов"));
    QTest::keyClick(recent, Qt::Key_Home);
    QTest::keyClick(recent, Qt::Key_Return);
    QCOMPARE(opened.size(), 1);
    QCOMPARE(opened.first().first().toString(), paths.first());
    QTest::mouseClick(arrow, Qt::LeftButton);
    QTRY_VERIFY(menu->isVisible());
    menu->setActiveAction(recent->menuAction());
    QTest::keyClick(menu, Qt::Key_Right);
    QTRY_VERIFY(recent->isVisible());
    QTest::keyClick(recent, Qt::Key_End);
    QTest::keyClick(recent, Qt::Key_Return);
    QCOMPARE(cleared.size(), 1);
}

void MainWindowTests::recentDocumentsKeepUnsavedChanges() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("Пример & 100% #1.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("original"), 8);
    file.close();
    notex::application::ApplicationCoordinator coordinator;
    coordinator.restoreRecentDocuments({path});
    QSignalSpy changes(&coordinator,
                       &notex::application::ApplicationCoordinator::recentDocumentsChanged);
    auto* window = coordinator.createWindow();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto* draft = window->activeDocument();
    draft->editor()->insertPlainText(QStringLiteral("Черновик"));
    auto* recent = window->findChild<QMenu*>("recentDocumentsMenu");
    QVERIFY(recent);
    recent->popup(window->mapToGlobal(QPoint(50, 50)));
    QTRY_VERIFY(recent->isVisible());
    QTest::mouseClick(recent, Qt::LeftButton, Qt::NoModifier,
                      recent->actionGeometry(recent->actions().first()).center());
    QCOMPARE(window->documentCount(), 2);
    QCOMPARE(window->documentText(), QStringLiteral("original"));
    auto* opened = window->activeDocument();
    opened->editor()->insertPlainText(QStringLiteral("Правки "));
    window->activateDocument(draft);
    window->recentDocumentRequested(path);
    QCOMPARE(window->activeDocument(), opened);
    QCOMPARE(window->documentText(), QStringLiteral("Правки original"));
    QVERIFY(window->isDocumentModified());
    window->activateDocument(draft);
    const auto checkError = [&](const QString& target) {
        bool seen = false;
        QObject guard;
        QTimer::singleShot(0, &guard, [&] {
            auto& dialog = window->messageDialog();
            const auto close = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
            QVERIFY(dialog.isVisible());
            QCOMPARE(dialog.findChild<QLabel*>("inAppMessageTitle")->text(),
                     QStringLiteral("Не удалось открыть файл"));
            QVERIFY(dialog.findChild<QLabel*>("inAppMessageText")
                        ->text()
                        .contains(QDir::toNativeSeparators(target)));
            seen = true;
        });
        window->recentDocumentRequested(target);
        QVERIFY(seen);
        QCOMPARE(window->activeDocument(), draft);
        QCOMPARE(window->documentText(), QStringLiteral("Черновик"));
        QVERIFY(window->isDocumentModified());
        QCOMPARE(window->documentCount(), 2);
        QVERIFY(changes.isEmpty());
    };
#ifdef Q_OS_WIN
    {
        const HANDLE lock = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ, 0,
                                        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        QVERIFY(lock != INVALID_HANDLE_VALUE);
        const auto unlock = qScopeGuard([&] { CloseHandle(lock); });
        checkError(path);
    }
#endif
    QVERIFY(file.remove());
    checkError(path);
    checkError(directory.filePath(QStringLiteral("отсутствует.txt")));
    checkError(directory.path());
    window->clearRecentDocumentsRequested();
    QCOMPARE(changes.size(), 1);
    QVERIFY(changes.first().first().toStringList().isEmpty());
    QCOMPARE(window->documentCount(), 2);
}

void MainWindowTests::extendedEncodingMenuOpensOnHover_data() {
    QTest::addColumn<int>("pixelSize");
    QTest::newRow("default-font") << 0;
    QTest::newRow("large-font") << 26;
}

void MainWindowTests::extendedEncodingMenuOpensOnHover() {
    using namespace notex::ui;
    QFETCH(int, pixelSize);
    const QFont originalFont = contextMenuFont(*qApp);
    const auto restoreFont = qScopeGuard([&] {
        if (pixelSize > 0) {
            setContextMenuFont(*qApp, originalFont);
        }
    });
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({});
    if (pixelSize > 0) {
        QFont font = originalFont;
        font.setPixelSize(pixelSize);
        setContextMenuFont(*qApp, font);
    }

    auto* label = window.findChild<QLabel*>(QStringLiteral("encodingLabel"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("statusEncodingMenu"));
    QVERIFY(label && menu);
    auto* moreAction = menu->actions().constLast();
    auto* more = moreAction->menu();
    QVERIFY(more);
    QCOMPARE(more->actions().size(), 41);
    QCOMPARE(more->actions().constFirst()->text(), QStringLiteral("Windows-1252"));
    QCOMPARE(more->actions().constLast()->text(), QStringLiteral("IBM850"));
    QVERIFY(more->actions().contains(menu->actions().at(5)));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTest::mouseClick(label, Qt::LeftButton);
    QTRY_VERIFY(menu->isVisible());
    QVERIFY(QTest::qWaitForWindowExposed(menu));
    QVERIFY(!more->isVisible());
    const QDir output(notex::test::testArtifactDirectory());
    QVERIFY(
        menu->grab().save(output.filePath(QStringLiteral("encoding-menu-%1.png").arg(pixelSize))));

    const QPoint position = menu->actionGeometry(moreAction).center();
    const QPoint globalPosition = menu->mapToGlobal(position);
    QCursor::setPos(globalPosition);
    QTest::mouseMove(menu->windowHandle(), position);
    QTRY_VERIFY(more->isVisible());
    const QRect screen = more->screen()->geometry();
    const QRect panel = more->geometry();
    QVERIFY2(screen.contains(panel),
             qPrintable(QStringLiteral("Меню (%1,%2 %3x%4), экран (%5,%6 %7x%8)")
                            .arg(panel.x())
                            .arg(panel.y())
                            .arg(panel.width())
                            .arg(panel.height())
                            .arg(screen.x())
                            .arg(screen.y())
                            .arg(screen.width())
                            .arg(screen.height())));
    QCOMPARE(label->text(), QStringLiteral("UTF-8"));
    QVERIFY(more->grab().save(
        output.filePath(QStringLiteral("extended-encoding-menu-%1.png").arg(pixelSize))));
    QTest::keyClick(more, Qt::Key_End);
    QCOMPARE(more->activeAction(), more->actions().constLast());
    QVERIFY(more->rect().contains(more->actionGeometry(more->activeAction())));
    QTest::keyClick(more, Qt::Key_Return);
    QCOMPARE(label->text(), QStringLiteral("IBM850"));
    QVERIFY(more->actions().constLast()->isChecked());
    QVERIFY(!more->isVisible());
}

void MainWindowTests::statusBarSelectsEncodingAndLineEnding() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* encodingLabel = window.findChild<QLabel*>(QStringLiteral("encodingLabel"));
    auto* lineEndingLabel = window.findChild<QLabel*>(QStringLiteral("lineEndingLabel"));
    auto* encodingMenu = window.findChild<QMenu*>(QStringLiteral("statusEncodingMenu"));
    auto* lineEndingMenu = window.findChild<QMenu*>(QStringLiteral("statusLineEndingMenu"));
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    QVERIFY(encodingLabel != nullptr);
    QVERIFY(lineEndingLabel != nullptr);
    QVERIFY(encodingMenu != nullptr);
    QVERIFY(lineEndingMenu != nullptr);
    QVERIFY(statusBar != nullptr);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    for (QLabel* label : {encodingLabel, lineEndingLabel}) {
        QVERIFY(label->property("notexInteractiveStatusMetric").toBool());
        QCOMPARE(label->property("notexHoverHorizontalInset").toInt(), 3);
        QCOMPARE(label->property("notexHighlightHeight").toInt(), 21);
        QCOMPARE(label->property("notexHighlightTopMargin").toInt(), 5);
        QCOMPARE(label->property("notexHighlightBottomMargin").toInt(), 5);
        QCOMPARE(label->property("notexHighlightVerticalOffset").toInt(), 0);
        QCOMPARE(label->property("notexHighlightTextGap").toInt(), 4);
        QCOMPARE(label->property("notexHoverCornerRadius").toReal(), 7.0);
        QVERIFY(!label->property("notexHighlightVerticallyCentered").toBool());
        QVERIFY(label->property("notexPointerHighlightFollowsHover").toBool());
        QCOMPARE(label->focusPolicy(), Qt::TabFocus);

        const QPoint localPosition(label->contentsRect().left() + 8, label->rect().center().y());
        QTest::mouseMove(label, localPosition);
        QTRY_VERIFY(label->property("notexHighlighted").toBool());
        QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
        QTRY_VERIFY(!label->property("notexHighlighted").toBool());
    }

    QCOMPARE(encodingMenu->actions().size(), 7);
    QCOMPARE(encodingMenu->actions().at(0)->text(), QStringLiteral("UTF-8"));
    QCOMPARE(encodingMenu->actions().at(1)->text(), QString::fromUtf8("UTF-8 с BOM"));
    QCOMPARE(encodingMenu->actions().at(2)->text(), QStringLiteral("Windows-1251"));
    QCOMPARE(encodingMenu->actions().at(3)->text(), QStringLiteral("UTF-16 LE BOM"));
    QCOMPARE(encodingMenu->actions().at(4)->text(), QStringLiteral("UTF-16 BE BOM"));
    QCOMPARE(encodingMenu->actions().at(5)->text(), QStringLiteral("Windows-1252"));
    QCOMPARE(encodingMenu->actions().at(6)->text(), QStringLiteral("Больше кодировок"));
    QVERIFY(encodingMenu->actions().at(6)->menu() != nullptr);
    QCOMPARE(lineEndingMenu->actions().size(), 3);
    QCOMPARE(lineEndingMenu->actions().at(0)->text(), QStringLiteral("Windows (CRLF)"));
    QCOMPARE(lineEndingMenu->actions().at(1)->text(), QStringLiteral("Unix (LF)"));
    QCOMPARE(lineEndingMenu->actions().at(2)->text(), QStringLiteral("Macintosh (CR)"));
    QVERIFY(encodingMenu->actions().at(0)->isChecked());
    QVERIFY(lineEndingMenu->actions().at(0)->isChecked());

    notex::core::TextEncoding requestedEncoding = notex::core::TextEncoding::Utf8;
    notex::core::LineEnding requestedLineEnding = notex::core::LineEnding::Crlf;
    connect(&window, &notex::ui::MainWindow::encodingChangeRequested, &window,
            [&requestedEncoding](const notex::core::TextEncoding encoding) {
                requestedEncoding = encoding;
            });
    connect(&window, &notex::ui::MainWindow::lineEndingChangeRequested, &window,
            [&requestedLineEnding](const notex::core::LineEnding lineEnding) {
                requestedLineEnding = lineEnding;
            });
    encodingMenu->actions().at(1)->trigger();
    lineEndingMenu->actions().at(1)->trigger();
    QCOMPARE(requestedEncoding, notex::core::TextEncoding::Utf8Bom);
    QCOMPARE(requestedLineEnding, notex::core::LineEnding::Lf);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    int highlightedLabelCount = 0;
    for (QLabel* label : statusBar->findChildren<QLabel*>()) {
        if (!label->isVisible() || !label->property("notexInteractiveStatusMetric").toBool()) {
            continue;
        }

        ++highlightedLabelCount;
        QVERIFY(!label->property("notexHighlightVerticallyCentered").toBool());
        const QPointF localPosition(label->contentsRect().left() + 8, label->rect().center().y());
        const QPointF globalPosition = label->mapToGlobal(localPosition.toPoint());
        QEnterEvent enterEvent(localPosition, localPosition, globalPosition);
        QApplication::sendEvent(label, &enterEvent);
        QTRY_VERIFY(label->property("notexHighlighted").toBool());
        const QImage highlightedImage = label->grab().toImage();
        QRect highlightBounds;
        QRect textBounds;
        for (int y = 0; y < highlightedImage.height(); ++y) {
            for (int x = 0; x < highlightedImage.width(); ++x) {
                const QColor color = highlightedImage.pixelColor(x, y);
                const int distance =
                    qAbs(color.red() - 220) + qAbs(color.green() - 220) + qAbs(color.blue() - 220);
                if (color.alpha() >= 250 && distance <= 3) {
                    highlightBounds |= QRect(x, y, 1, 1);
                }
                if (color.red() <= 180 && color.green() <= 180 && color.blue() <= 180) {
                    textBounds |= QRect(x, y, 1, 1);
                }
            }
        }
        QVERIFY2(highlightBounds.isValid(), qPrintable(label->objectName()));
        QVERIFY2(textBounds.isValid(), qPrintable(label->objectName()));
        const int leftTextGap = textBounds.left() - highlightBounds.left();
        const int rightTextGap = highlightBounds.right() - textBounds.right();
        QVERIFY2(qAbs(leftTextGap - 4) <= 1, qPrintable(QStringLiteral("%1: слева от текста %2 px")
                                                            .arg(label->objectName())
                                                            .arg(leftTextGap)));
        QVERIFY2(qAbs(rightTextGap - 4) <= 1,
                 qPrintable(QStringLiteral("%1: справа от текста %2 px")
                                .arg(label->objectName())
                                .arg(rightTextGap)));
        const qreal pixelRatio = highlightedImage.devicePixelRatio();
        const qreal labelTop = label->mapTo(statusBar, QPoint()).y();
        const qreal topGap = labelTop + highlightBounds.top() / pixelRatio;
        const qreal bottomGap =
            statusBar->height() - labelTop - (highlightBounds.bottom() + 1) / pixelRatio;
        const qreal highlightHeight = highlightBounds.height() / pixelRatio;
        const qreal rasterTolerance = 2.0 / pixelRatio;
        QVERIFY2(qAbs(highlightHeight - 21.0) <= rasterTolerance,
                 qPrintable(QStringLiteral("%1: высота подсветки %2 px")
                                .arg(label->objectName())
                                .arg(highlightHeight)));
        QVERIFY2(qAbs(topGap - 5.0) <= rasterTolerance && qAbs(bottomGap - 5.0) <= rasterTolerance,
                 qPrintable(QStringLiteral("%1: подсветка сверху %2 px, снизу %3 px")
                                .arg(label->objectName())
                                .arg(topGap)
                                .arg(bottomGap)));
        QEvent leaveEvent(QEvent::Leave);
        QApplication::sendEvent(label, &leaveEvent);
    }
    QCOMPARE(highlightedLabelCount, 4);

    QTest::mouseClick(encodingLabel, Qt::LeftButton);
    QTRY_VERIFY(encodingMenu->isVisible());
    QVERIFY(encodingMenu->property("notexSymmetricTextMargins").toBool());
    QCOMPARE(encodingMenu->property("notexMenuSymmetricContentMargin").toInt(), 15);
    QCOMPARE(encodingMenu->property("notexMenuCheckIndicatorSymbol").toString(),
             QString(QChar(0x2022)));
    QCOMPARE(encodingMenu->property("notexMenuCheckIndicatorOuterMargin").toInt(), 15);
    QCOMPARE(encodingMenu->property("notexMenuCheckIndicatorDiameter").toInt(), 6);
    QCOMPARE(encodingMenu->property("notexMenuCheckIndicatorTextSpacing").toInt(), 8);
    QCOMPARE(encodingMenu->property("notexMenuCheckIndicatorTextLeadingMargin").toInt(), 29);
    QCOMPARE(encodingMenu->property("notexMenuCheckIndicatorCenterMargin").toInt(), 18);
    encodingMenu->setActiveAction(nullptr);
    QCoreApplication::processEvents();

    QAction* checkedEncodingAction = nullptr;
    for (QAction* action : encodingMenu->actions()) {
        if (action->isChecked()) {
            checkedEncodingAction = action;
            break;
        }
    }
    QVERIFY(checkedEncodingAction != nullptr);
    const QRect checkedEncodingRect = encodingMenu->actionGeometry(checkedEncodingAction);
    const QImage encodingMenuImage = encodingMenu->grab().toImage();
    const int bulletOuterMargin =
        encodingMenu->property("notexMenuCheckIndicatorOuterMargin").toInt();
    const int bulletDiameter = encodingMenu->property("notexMenuCheckIndicatorDiameter").toInt();
    const QRect bulletSearchRect(checkedEncodingRect.left() + bulletOuterMargin - 2,
                                 checkedEncodingRect.top(), bulletDiameter + 4,
                                 checkedEncodingRect.height());
    const QRect bulletBounds =
        contrastingPixelBounds(encodingMenuImage.copy(bulletSearchRect), QColor(245, 245, 245));
    QVERIFY(bulletBounds.isValid());
    const int bulletCenter =
        bulletSearchRect.left() + (bulletBounds.left() + bulletBounds.right()) / 2;
    const int expectedBulletCenter =
        checkedEncodingRect.left() + bulletOuterMargin + bulletDiameter / 2;
    QVERIFY2(qAbs(bulletCenter - expectedBulletCenter) <= 1,
             qPrintable(QStringLiteral("Центр точки: %1, ожидается %2")
                            .arg(bulletCenter)
                            .arg(expectedBulletCenter)));
    const int bulletLeft = bulletSearchRect.left() + bulletBounds.left();
    QVERIFY2(qAbs(bulletLeft - (checkedEncodingRect.left() + bulletOuterMargin)) <= 1,
             qPrintable(QStringLiteral("Левый отступ точки: %1 px, ожидается %2 px")
                            .arg(bulletLeft - checkedEncodingRect.left())
                            .arg(bulletOuterMargin)));
    QVERIFY(bulletBounds.width() >= bulletDiameter);
    QVERIFY(bulletBounds.width() <= bulletDiameter + 2);

    const QFont statusMenuFont = encodingMenu->property("notexMenuVisualFont").value<QFont>();
    const QFontMetricsF statusMenuMetrics(statusMenuFont);
    int widestEncodingCommand = 0;
    for (const QAction* action : encodingMenu->actions()) {
        const int textWidth = qCeil(statusMenuMetrics.horizontalAdvance(action->text()));
        if (!action->menu()) {
            widestEncodingCommand = std::max(widestEncodingCommand, textWidth);
        }
    }
    const int encodingActionWidth =
        encodingMenu->actionGeometry(encodingMenu->actions().constFirst()).width();
    const int bulletTextLeadingMargin =
        encodingMenu->property("notexMenuCheckIndicatorTextLeadingMargin").toInt();
    const int rightTextMargin =
        encodingActionWidth - bulletTextLeadingMargin - widestEncodingCommand;
    QVERIFY(rightTextMargin >= bulletOuterMargin);
    const int bulletTextSpacing = bulletTextLeadingMargin - bulletOuterMargin - bulletDiameter;
    QVERIFY(qAbs(2 * bulletTextSpacing - bulletOuterMargin) <= 1);
    const int moreCommandWidth =
        qCeil(statusMenuMetrics.horizontalAdvance(encodingMenu->actions().constLast()->text()));
    const int arrowWidth =
        encodingMenu->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, encodingMenu);
    const int arrowSpacing = encodingMenu->property("notexMenuIconTextSpacing").toInt();
    const int expectedWidth =
        std::max(widestEncodingCommand, moreCommandWidth + arrowWidth + arrowSpacing) + 44;
    QVERIFY(qAbs(encodingActionWidth - expectedWidth) <= 2);
    encodingMenu->hide();
    QTest::mouseClick(lineEndingLabel, Qt::LeftButton);
    QTRY_VERIFY(lineEndingMenu->isVisible());
    QVERIFY(lineEndingMenu->property("notexSymmetricTextMargins").toBool());
    QCOMPARE(lineEndingMenu->property("notexMenuSymmetricContentMargin").toInt(), 15);
    int widestLineEndingCommand = 0;
    for (const QAction* action : lineEndingMenu->actions()) {
        widestLineEndingCommand = std::max(
            widestLineEndingCommand, qCeil(statusMenuMetrics.horizontalAdvance(action->text())));
    }
    QCOMPARE(lineEndingMenu->actionGeometry(lineEndingMenu->actions().constFirst()).width(),
             widestLineEndingCommand + 44);
    lineEndingMenu->hide();

    auto* commandBar = window.findChild<notex::ui::CommandBar*>();
    QVERIFY(commandBar != nullptr);
    for (const QAction* action : commandBar->actions()) {
        QVERIFY(action->text() != QString::fromUtf8("Файл"));
        QVERIFY(action->text() != QString::fromUtf8("Правка"));
        QVERIFY(action->text() != QString::fromUtf8("Формат"));
        QVERIFY(action->text() != QString::fromUtf8("Кодировка"));
        QVERIFY(action->text() != QString::fromUtf8("Найти далее"));
        QVERIFY(action->text() != QString::fromUtf8("Время и дата"));
    }

    auto* findNextAction = window.findChild<QAction*>(QStringLiteral("findNextAction"));
    auto* findPreviousAction = window.findChild<QAction*>(QStringLiteral("findPreviousAction"));
    auto* goToAction = window.findChild<QAction*>(QStringLiteral("goToAction"));
    QVERIFY(findNextAction != nullptr);
    QVERIFY(findPreviousAction != nullptr);
    QVERIFY(goToAction != nullptr);
    QCOMPARE(findNextAction->shortcut(), QKeySequence(Qt::Key_F3));
    QCOMPARE(findPreviousAction->shortcut(), QKeySequence(Qt::SHIFT | Qt::Key_F3));
    QCOMPARE(goToAction->shortcut(), QKeySequence(QStringLiteral("Ctrl+G")));
    QVERIFY(window.findChild<QAction*>(QStringLiteral("dateTimeAction")) == nullptr);
    for (QAction* action : window.findChildren<QAction*>()) {
        QVERIFY(action->text() != QString::fromUtf8("Время и дата"));
    }
}

void MainWindowTests::findAndReplaceShareAnchoredPanel() {
    using namespace notex::ui;
    const FindPanelAppearance originalAppearance = findPanelAppearance(*qApp);
    const auto restoreAppearance = qScopeGuard([&] {
        setFindPanelColor(*qApp, FindPanelColorPart::Background, originalAppearance.background);
        setFindPanelColor(*qApp, FindPanelColorPart::Border, originalAppearance.border);
        setFindPanelColor(*qApp, FindPanelColorPart::FieldBackground,
                          originalAppearance.fieldBackground);
        setFindPanelColor(*qApp, FindPanelColorPart::ButtonBackground,
                          originalAppearance.buttonBackground);
        setFindPanelColor(*qApp, FindPanelColorPart::Text, originalAppearance.text);
        setFindPanelColor(*qApp, FindPanelColorPart::Shadow, originalAppearance.shadowColor);
        setFindPanelShadowEnabled(*qApp, originalAppearance.shadowEnabled);
        setFindPanelShadowWidth(*qApp, originalAppearance.shadowWidth);
        setFindPanelShadowIntensity(*qApp, originalAppearance.shadowIntensity);
    });
    notex::ui::MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("alpha alphabet alpha"));
    window.resize(1100, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto* commandBar = window.findChild<notex::ui::CommandBar*>();
    auto* panel = window.findChild<notex::ui::FindReplaceDialog*>();
    auto* findAction = window.findChild<QAction*>(QStringLiteral("findAction"));
    auto* replaceAction = window.findChild<QAction*>(QStringLiteral("replaceAction"));
    auto* findEdit = window.findChild<QLineEdit*>(QStringLiteral("findTextEdit"));
    auto* replaceEdit = window.findChild<QLineEdit*>(QStringLiteral("replaceTextEdit"));
    auto* nextArrow = window.findChild<QAbstractButton*>(QStringLiteral("findNextArrowButton"));
    auto* previousArrow =
        window.findChild<QAbstractButton*>(QStringLiteral("findPreviousArrowButton"));
    auto* findAllButton = window.findChild<QAbstractButton*>(QStringLiteral("findAllButton"));
    auto* closeButton = window.findChild<QAbstractButton*>(QStringLiteral("findPanelCloseButton"));
    auto* filterButton = window.findChild<QAbstractButton*>(QStringLiteral("findFilterButton"));
    auto* replaceButton = window.findChild<QAbstractButton*>(QStringLiteral("replaceButton"));
    auto* replaceAllButton = window.findChild<QAbstractButton*>(QStringLiteral("replaceAllButton"));
    auto* filterMenu = window.findChild<QMenu*>(QStringLiteral("findFilterMenu"));
    auto* caseAction = window.findChild<QAction*>(QStringLiteral("findCaseAction"));
    auto* wholeWord = window.findChild<QAction*>(QStringLiteral("findWholeWordAction"));
    auto* regex = window.findChild<QAction*>(QStringLiteral("findRegexAction"));
    QVERIFY(commandBar != nullptr);
    QVERIFY(panel != nullptr);
    QVERIFY(findAction != nullptr);
    QVERIFY(replaceAction != nullptr);
    QVERIFY(findEdit != nullptr);
    QVERIFY(replaceEdit != nullptr);
    QVERIFY(nextArrow != nullptr);
    QVERIFY(previousArrow != nullptr);
    QVERIFY(findAllButton != nullptr);
    QVERIFY(closeButton != nullptr);
    QVERIFY(filterButton != nullptr);
    QVERIFY(replaceButton != nullptr);
    QVERIFY(replaceAllButton != nullptr);
    QVERIFY(filterMenu != nullptr);
    QVERIFY(caseAction != nullptr);
    QVERIFY(wholeWord != nullptr);
    QVERIFY(regex != nullptr);
    QVERIFY(!panel->isWindow());
    QCOMPARE(panel->window(), &window);
    QVERIFY(!panel->isVisible());
    QCOMPARE(replaceAction->shortcut(), QKeySequence(QKeySequence::Replace));
    QVERIFY(window.actions().contains(replaceAction));
    QVERIFY(window.findChild<QToolButton*>(QStringLiteral("replaceCommandButton")) != nullptr);

    findAction->trigger();
    QTRY_VERIFY(panel->isVisible());
    QCOMPARE(QApplication::focusWidget(), findEdit);
    auto* fade = panel->findChild<QPropertyAnimation*>(QStringLiteral("findPanelFadeAnimation"));
    QVERIFY(fade != nullptr);
    QCOMPARE(fade->duration(), 240);
    QTRY_COMPARE(fade->state(), QAbstractAnimation::Stopped);
    QVERIFY(!replaceEdit->isVisible());
    auto* findHint = findEdit->findChild<QLabel*>();
    QVERIFY(findHint != nullptr);
    QCOMPARE(findHint->geometry().top(), -1);
    QCOMPARE(findHint->geometry().left(), 10);
    closeButton->setFocus();
    const QRect unfocusedHintGeometry = findHint->geometry();
    QTest::mouseClick(findEdit, Qt::LeftButton);
    QCOMPARE(QApplication::focusWidget(), findEdit);
    QCOMPARE(findHint->geometry(), unfocusedHintGeometry);
    const QRect caretRect = findEdit->inputMethodQuery(Qt::ImCursorRectangle).toRect();
    QVERIFY(caretRect.left() < findHint->geometry().left());
    QCOMPARE(findEdit->textMargins().left(), -3);
    findEdit->setText(QStringLiteral("x"));
    QCOMPARE(findEdit->textMargins().left(), 0);
    findEdit->clear();
    QCOMPARE(findEdit->textMargins().left(), -3);
    QCOMPARE(findHint->geometry(), unfocusedHintGeometry);
    auto* disclosure =
        window.findChild<QAbstractButton*>(QStringLiteral("findPanelDisclosureButton"));
    QVERIFY(disclosure != nullptr);
    QVERIFY(!disclosure->isChecked());
    auto* expansion =
        panel->findChild<QVariantAnimation*>(QStringLiteral("findPanelExpansionAnimation"));
    QVERIFY(expansion != nullptr);
    QCOMPARE(expansion->duration(), 220);
    disclosure->click();
    QVERIFY(disclosure->isChecked());
    QCOMPARE(expansion->state(), QAbstractAnimation::Running);
    QTRY_COMPARE(expansion->state(), QAbstractAnimation::Stopped);
    QVERIFY(replaceEdit->isVisible());
    disclosure->click();
    QTRY_VERIFY(!replaceEdit->isVisible());
    disclosure->click();
    QTRY_COMPARE(expansion->state(), QAbstractAnimation::Stopped);
    QVERIFY(panel->findChild<QLabel*>(QStringLiteral("findPanelTitle")) == nullptr);
    QCOMPARE(findEdit->findChild<QLabel*>()->text(), QString::fromUtf8("Найти"));
    QCOMPARE(replaceEdit->findChild<QLabel*>()->text(), QString::fromUtf8("Заменить"));
    QCOMPARE(findEdit->mapTo(panel, QPoint(0, 0)).x(), replaceEdit->mapTo(panel, QPoint(0, 0)).x());
    QCOMPARE(findEdit->mapTo(panel, QPoint(findEdit->width(), 0)).x(),
             replaceEdit->mapTo(panel, QPoint(replaceEdit->width(), 0)).x());
    QCOMPARE(findEdit->width(), replaceEdit->width());
    QCOMPARE(findEdit->width(), 206);
    QCOMPARE(replaceEdit->findChild<QLabel*>()->geometry().left(), 10);
    QCOMPARE(findEdit->height(), 32);
    QCOMPARE(replaceEdit->height(), 32);
    QCOMPARE(findEdit->alignment(), Qt::AlignLeft | Qt::AlignVCenter);
    QCOMPARE(replaceEdit->alignment(), Qt::AlignLeft | Qt::AlignVCenter);
    const auto inPanel = [panel](const QWidget* widget) {
        return QRect(widget->mapTo(panel, QPoint(0, 0)), widget->size());
    };
    const QRect surface = panel->panelRect();
    const QRect findField = inPanel(findEdit);
    const QRect replaceField = inPanel(replaceEdit);
    QCOMPARE(findField.top() - surface.top(), 6);
    QCOMPARE(replaceField.top() - findField.bottom() - 1, 6);
    QCOMPARE(surface.bottom() - replaceField.bottom(), 6);
    QCOMPARE(inPanel(disclosure).left() - surface.left(), 6);
    QCOMPARE(surface.right() - inPanel(closeButton).right(), 6);
    for (QAbstractButton* button : {disclosure, findAllButton, nextArrow, previousArrow,
                                    closeButton, replaceButton, replaceAllButton, filterButton}) {
        QCOMPARE(button->size(), QSize(32, 32));
    }
    QCOMPARE(findField.left() - inPanel(disclosure).right() - 1, 6);
    QCOMPARE(inPanel(findAllButton).left() - findField.right() - 1, 6);
    QCOMPARE(inPanel(nextArrow).left() - inPanel(findAllButton).right() - 1, 6);
    QCOMPARE(inPanel(previousArrow).left() - inPanel(nextArrow).right() - 1, 6);
    QCOMPARE(inPanel(closeButton).left() - inPanel(previousArrow).right() - 1, 6);
    QCOMPARE(inPanel(replaceButton).left() - replaceField.right() - 1, 6);
    QCOMPARE(inPanel(replaceAllButton).left() - inPanel(replaceButton).right() - 1, 6);
    QCOMPARE(inPanel(filterButton).left() - inPanel(replaceAllButton).right() - 1, 6);
    QVERIFY(disclosure->geometry().right() < findEdit->geometry().left());
    QVERIFY(qAbs(findEdit->geometry().center().y() - closeButton->geometry().center().y()) <= 2);
    QVERIFY(findEdit->geometry().right() < findAllButton->geometry().left());
    QVERIFY(findAllButton->geometry().right() < nextArrow->geometry().left());
    QVERIFY(nextArrow->geometry().right() < previousArrow->geometry().left());
    QVERIFY(previousArrow->geometry().right() < closeButton->geometry().left());
    QVERIFY(!regex->isEnabled());
    QVERIFY(!regex->isChecked());
    QVERIFY(regex->isCheckable());
    auto* cyclicAction = window.findChild<QAction*>(QStringLiteral("findCyclicAction"));
    QVERIFY(cyclicAction != nullptr);
    QCOMPARE(filterMenu->actions().first(), cyclicAction);
    QVERIFY(cyclicAction->isCheckable());
    QVERIFY(!cyclicAction->isChecked());
    QCOMPARE(cyclicAction->text(), QString::fromUtf8("Циклический переход"));
    QVERIFY(caseAction->isCheckable());
    QVERIFY(wholeWord->isCheckable());
    QCOMPARE(caseAction->text(), QString::fromUtf8("Учитывать регистр"));
    QCOMPARE(wholeWord->text(), QString::fromUtf8("Только целые слова"));
    QCOMPARE(regex->text(), QString::fromUtf8("Регулярные выражения"));
    QVERIFY(filterMenu->property("notexSymmetricTextMargins").toBool());
    QVERIFY(filterMenu->property("notexMenuUseCheckmarkIndicator").toBool());
    QCOMPARE(filterMenu->property("notexMenuCornerRadiusRole").toInt(),
             static_cast<int>(CornerRadiusRole::FindFilterMenu));
    QVERIFY(panel->findChildren<QCheckBox*>().isEmpty());
    const int commandBottom = commandBar->mapTo(&window, QPoint(0, commandBar->height())).y();
    const QRect panelSurface = panel->panelRect().translated(panel->pos());
    QCOMPARE(panelSurface.top(), commandBottom + 24);
    QCOMPARE(window.width() - panelSurface.right() - 1, 24);
    QCOMPARE(panel->property("notexFindPanelBackgroundColor").value<QColor>(),
             QColor(QStringLiteral("#f3f3f4")));
    QCOMPARE(panel->property("notexFindPanelBorderColor").value<QColor>(),
             QColor(QStringLiteral("#b8b8b8")));
    QCOMPARE(originalAppearance.fieldFont, defaultSegoeFont(14));
    QCOMPARE(originalAppearance.placeholderFont, defaultSegoeFont(14));
    QCOMPARE(originalAppearance.buttonBackground, QColor(QStringLiteral("#dcdcdc")));
    QCOMPARE(originalAppearance.glyph, QColor(QStringLiteral("#2f2f2f")));
    QCOMPARE(originalAppearance.disabledGlyph, QColor(QStringLiteral("#858585")));
    QCOMPARE(originalAppearance.fieldSelection, QColor(QStringLiteral("#0078d4")));
    QVERIFY(!originalAppearance.borderEnabled);
    QVERIFY(originalAppearance.fieldBorderEnabled);
    QVERIFY(!originalAppearance.fieldShadowEnabled);
    QCOMPARE(originalAppearance.shadowIntensity, 35);
    QCOMPARE(originalAppearance.fieldShadowWidth, 1);
    QCOMPARE(originalAppearance.fieldShadowIntensity, 20);
    QCOMPARE(panel->property("notexFindPanelCornerRadius").toReal(), 12.0);
    QCOMPARE(cornerRadius(*qApp, CornerRadiusRole::FindField), 9.0);
    QCOMPARE(cornerRadius(*qApp, CornerRadiusRole::ReplaceField), 9.0);
    QCOMPARE(cornerRadius(*qApp, CornerRadiusRole::FindDisclosureHighlight), 9.0);
    QCOMPARE(cornerRadius(*qApp, CornerRadiusRole::FindFiltersHighlight), 9.0);
    QCOMPARE(panel->property("notexFindPanelShadowExtent").toInt(), 6);
    QCOMPARE(panel->grab().toImage().pixelColor(0, 0).alpha(), 0);

    const QColor customBackground(QStringLiteral("#dceaf7"));
    const QColor customShadow(QStringLiteral("#3b5281"));
    setFindPanelColor(*qApp, FindPanelColorPart::Background, customBackground);
    setFindPanelColor(*qApp, FindPanelColorPart::Shadow, customShadow);
    setFindPanelShadowWidth(*qApp, 12);
    setFindPanelShadowIntensity(*qApp, 35);
    QTRY_COMPARE(panel->property("notexFindPanelBackgroundColor").value<QColor>(),
                 customBackground);
    QCOMPARE(panel->property("notexFindPanelShadowColor").value<QColor>(), customShadow);
    QCOMPARE(panel->property("notexFindPanelShadowExtent").toInt(), 12);
    QCOMPARE(panel->property("notexFindPanelShadowIntensity").toInt(), 35);
    QTRY_COMPARE(window.width() - panel->panelRect().translated(panel->pos()).right() - 1, 24);
    setFindPanelShadowEnabled(*qApp, false);
    QCOMPARE(panel->property("notexFindPanelShadowExtent").toInt(), 0);
    setFindPanelShadowEnabled(*qApp, true);

    filterButton->click();
    QTRY_VERIFY(filterMenu->isVisible());
    const int compactMenuWidth = filterMenu->width();
    QVERIFY(!filterMenu->property("notexMenuShowCheckColumn").toBool());
    filterMenu->hide();
    cyclicAction->setChecked(true);
    filterButton->click();
    QTRY_VERIFY(filterMenu->isVisible());
    QVERIFY(filterMenu->property("notexMenuShowCheckColumn").toBool());
    QVERIFY(filterMenu->width() > compactMenuWidth);
    cyclicAction->setChecked(false);
    QVERIFY(filterMenu->actions().contains(caseAction));
    QVERIFY(filterMenu->actions().contains(wholeWord));
    QVERIFY(filterMenu->actions().contains(regex));
    filterMenu->hide();
    wholeWord->setChecked(true);
    findEdit->setText(QStringLiteral("alpha"));
    findEdit->setFocus();
    QTest::keyClick(findEdit, Qt::Key_Tab);
    QCOMPARE(QApplication::focusWidget(), findAllButton);
    findAllButton->click();
    const QList<QTextLayout::FormatRange> searchFormats =
        editor->document()->firstBlock().layout()->formats();
    QCOMPARE(searchFormats.size(), 2);
    QCOMPARE(searchFormats.at(0).start, 0);
    QCOMPARE(searchFormats.at(1).start, 15);
    QCOMPARE(searchFormats.at(0).format.background().color(), QColor(QStringLiteral("#ffeb3b")));
    nextArrow->click();
    QCOMPARE(editor->textCursor().selectedText(), QStringLiteral("alpha"));
    QCOMPARE(editor->textCursor().selectionStart(), 0);
    nextArrow->click();
    QCOMPARE(editor->textCursor().selectionStart(), 15);
    previousArrow->click();
    QCOMPARE(editor->textCursor().selectionStart(), 0);

    replaceAction->trigger();
    QVERIFY(disclosure->isChecked());
    QTRY_COMPARE(expansion->state(), QAbstractAnimation::Stopped);
    QVERIFY(replaceEdit->isVisible());
    QCOMPARE(QApplication::focusWidget(), replaceEdit);
    replaceEdit->setText(QStringLiteral("omega"));
    QVERIFY(replaceButton->isVisible());
    QVERIFY(replaceEdit->geometry().right() < replaceButton->geometry().left());
    replaceButton->click();
    QCOMPARE(editor->toPlainText(), QStringLiteral("omega alphabet alpha"));

    QTextCursor partialWord(editor->document());
    partialWord.setPosition(6);
    partialWord.setPosition(11, QTextCursor::KeepAnchor);
    editor->setTextCursor(partialWord);
    replaceButton->click();
    QCOMPARE(editor->toPlainText(), QStringLiteral("omega alphabet alpha"));

    QVERIFY(replaceButton->geometry().right() < replaceAllButton->geometry().left());
    QVERIFY(replaceAllButton->geometry().right() < filterButton->geometry().left());
    replaceAllButton->click();
    QCOMPARE(editor->toPlainText(), QStringLiteral("omega alphabet omega"));
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("searchNotification"))->isVisible());
    QVERIFY(window.findChild<QMessageBox*>() == nullptr);

    window.resize(1200, 700);
    QTRY_COMPARE(window.width() - panel->panelRect().translated(panel->pos()).right() - 1, 24);
    findAction->trigger();
    QVERIFY(!disclosure->isChecked());
    QTRY_VERIFY(!replaceEdit->isVisible());
    QCOMPARE(QApplication::focusWidget(), findEdit);
    replaceAction->trigger();
    QVERIFY(disclosure->isChecked());
    QTRY_COMPARE(expansion->state(), QAbstractAnimation::Stopped);
    QVERIFY(replaceEdit->isVisible());
    QCOMPARE(QApplication::focusWidget(), replaceEdit);
    QTest::keyClick(replaceEdit, Qt::Key_Escape);
    QCOMPARE(fade->duration(), 180);
    QCOMPARE(fade->state(), QAbstractAnimation::Running);
    // Проверяем прерывание на заданном кадре, независимо от задержки системного таймера.
    fade->setCurrentTime(40);
    findAction->trigger();
    QCOMPARE(fade->state(), QAbstractAnimation::Running);
    QCOMPARE(fade->endValue().toReal(), 1.0);
    QVERIFY(panel->isVisible());
    QTRY_COMPARE(fade->state(), QAbstractAnimation::Stopped);
    QTest::keyClick(findEdit, Qt::Key_Escape);
    QTRY_VERIFY(!panel->isVisible());
}

void MainWindowTests::cyclicSearchControlsBoundaryNotifications() {
    using namespace notex::ui;
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("alpha beta alpha"));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto* findAction = window.findChild<QAction*>(QStringLiteral("findAction"));
    auto* panel = window.findChild<FindReplaceDialog*>();
    auto* findEdit = window.findChild<QLineEdit*>(QStringLiteral("findTextEdit"));
    auto* next = window.findChild<QAbstractButton*>(QStringLiteral("findNextArrowButton"));
    auto* previous = window.findChild<QAbstractButton*>(QStringLiteral("findPreviousArrowButton"));
    auto* cyclic = window.findChild<QAction*>(QStringLiteral("findCyclicAction"));
    QVERIFY(findAction != nullptr);
    QVERIFY(panel != nullptr);
    QVERIFY(findEdit != nullptr);
    QVERIFY(next != nullptr);
    QVERIFY(previous != nullptr);
    QVERIFY(cyclic != nullptr);
    findAction->trigger();
    findEdit->setText(QStringLiteral("alpha"));
    next->click();
    QCOMPARE(editor->textCursor().selectionStart(), 0);
    next->click();
    QCOMPARE(editor->textCursor().selectionStart(), 11);
    next->click();
    QCOMPARE(editor->textCursor().selectionStart(), 11);

    auto* notification = static_cast<TransientNotification*>(
        window.findChild<QWidget*>(QStringLiteral("searchNotification")));
    QVERIFY(notification != nullptr);
    QTRY_VERIFY(notification->isVisible());
    QCOMPARE(notification->findChild<QLabel*>(QStringLiteral("transientNotificationText"))->text(),
             QString::fromUtf8("Достигнут конец документа"));
    const QRect panelSurface = panel->panelRect().translated(panel->pos());
    const QRect warning = notification->geometry();
    const QPoint panelCenter = window.mapToGlobal(panelSurface.center());
    QVERIFY(qAbs(warning.center().x() - panelCenter.x()) <= 1);
    QCOMPARE(warning.top() - window.mapToGlobal(QPoint(0, panelSurface.bottom() + 1)).y(), 8);

    cyclic->setChecked(true);
    next->click();
    QCOMPARE(editor->textCursor().selectionStart(), 0);
    QVERIFY(!notification->isVisible());
    previous->click();
    QCOMPARE(editor->textCursor().selectionStart(), 11);

    cyclic->setChecked(false);
    previous->click();
    QCOMPARE(editor->textCursor().selectionStart(), 0);
    previous->click();
    QCOMPARE(editor->textCursor().selectionStart(), 0);
    QCOMPARE(notification->findChild<QLabel*>(QStringLiteral("transientNotificationText"))->text(),
             QString::fromUtf8("Достигнуто начало документа"));

    findEdit->setText(QStringLiteral("absent"));
    next->click();
    QCOMPARE(notification->findChild<QLabel*>(QStringLiteral("transientNotificationText"))->text(),
             QString::fromUtf8("Совпадений не найдено"));
}

void MainWindowTests::findAllHighlightsFollowFiltersWithoutChangingDocument() {
    notex::ui::TextEditor editor;
    editor.setPlainText(QStringLiteral("Alpha alpha alphabet\nalpha"));
    editor.document()->setModified(false);

    editor.setSearchHighlights(QStringLiteral("alpha"), false, true);
    const auto firstBlock = editor.document()->firstBlock();
    const auto firstFormats = firstBlock.layout()->formats();
    QCOMPARE(firstFormats.size(), 2);
    QCOMPARE(firstFormats.at(0).start, 0);
    QCOMPARE(firstFormats.at(1).start, 6);
    QCOMPARE(firstFormats.at(0).format.background().color(), QColor(QStringLiteral("#ffeb3b")));
    QCOMPARE(editor.document()->lastBlock().layout()->formats().size(), 1);

    editor.setSearchHighlights(QStringLiteral("alpha"), true, true);
    const auto caseSensitiveFormats = firstBlock.layout()->formats();
    QCOMPARE(caseSensitiveFormats.size(), 1);
    QCOMPARE(caseSensitiveFormats.at(0).start, 6);
    QVERIFY(!editor.document()->isModified());

    editor.clearSearchHighlights();
    QVERIFY(firstBlock.layout()->formats().isEmpty());
    QVERIFY(editor.document()->lastBlock().layout()->formats().isEmpty());
    QVERIFY(!editor.document()->isModified());
}

void MainWindowTests::highlightedWordsMatchFindAndReplace() {
    using namespace notex::ui;
    MainWindow window;
    auto* document = window.addUntitledDocument();
    auto* editor = document->editor();
    const auto original = QStringLiteral("x_alpha beta alpha\u00a0beta alphabet");
    const auto query = QStringLiteral("alpha beta");
    document->loadText(original);
    auto* panel = window.findChild<FindReplaceDialog*>();
    QVERIFY(panel);
    panel->findAllRequested(query, true, true);
    const auto formats = editor->document()->firstBlock().layout()->formats();
    QCOMPARE(formats.size(), 2);
    QCOMPARE(formats.at(0).start, 2);
    QCOMPARE(formats.at(1).start, 13);
    QVERIFY(!document->isModified());
    panel->findRequested(query, SearchDirection::Forward, true, true);
    panel->findRequested(query, SearchDirection::Forward, true, true);
    QCOMPARE(editor->textCursor().selectionStart(), 13);
    panel->replaceRequested(query, QStringLiteral("ok"), true, true);
    QCOMPARE(editor->document()->toRawText(), QStringLiteral("x_alpha beta ok alphabet"));
    editor->undo();
    QCOMPARE(editor->document()->toRawText(), original);
    QVERIFY(!document->isModified());
    panel->replaceAllRequested(query, QStringLiteral("ok"), true, true);
    QCOMPARE(editor->document()->toRawText(), QStringLiteral("x_ok ok alphabet"));
}

void MainWindowTests::findPanelAppearanceChangesApplyImmediately() {
    using namespace notex::ui;
    const QList<QByteArray> properties{"notexFindPanelFieldFont",
                                       "notexFindPanelPlaceholderFont",
                                       "notexFindPanelTextColor",
                                       "notexFindPanelPlaceholderColor",
                                       "notexFindPanelGlyphColor",
                                       "notexFindPanelDisabledGlyphColor",
                                       "notexFindPanelFieldSelectionColor",
                                       "notexFindPanelBorderEnabled",
                                       "notexFindPanelBorderWidth",
                                       "notexFindPanelFieldBorderEnabled",
                                       "notexFindPanelFieldBorderWidth",
                                       "notexFindPanelFieldBorderColor",
                                       "notexFindPanelFieldFocusBorderColor",
                                       "notexFindPanelFieldShadowEnabled",
                                       "notexFindPanelFieldShadowWidth",
                                       "notexFindPanelFieldShadowColor",
                                       "notexFindPanelFieldShadowIntensity",
                                       "notexFindPanelCornerRadius",
                                       "notexFindFieldCornerRadius",
                                       "notexReplaceFieldCornerRadius"};
    QList<QVariant> originals;
    originals.reserve(properties.size());
    for (const QByteArray& name : properties) {
        originals.append(qApp->property(name.constData()));
    }
    const auto restore = qScopeGuard([&] {
        for (qsizetype index = 0; index < properties.size(); ++index) {
            qApp->setProperty(properties.at(index).constData(), originals.at(index));
        }
    });

    MainWindow window;
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* replaceAction = window.findChild<QAction*>(QStringLiteral("replaceAction"));
    auto* panel = window.findChild<FindReplaceDialog*>();
    auto* findEdit = window.findChild<QLineEdit*>(QStringLiteral("findTextEdit"));
    auto* replaceEdit = window.findChild<QLineEdit*>(QStringLiteral("replaceTextEdit"));
    auto* findAllButton = window.findChild<QAbstractButton*>(QStringLiteral("findAllButton"));
    QVERIFY(replaceAction != nullptr);
    QVERIFY(panel != nullptr);
    QVERIFY(findEdit != nullptr);
    QVERIFY(replaceEdit != nullptr);
    QVERIFY(findAllButton != nullptr);
    replaceAction->trigger();
    auto* fade = panel->findChild<QPropertyAnimation*>(QStringLiteral("findPanelFadeAnimation"));
    QVERIFY(fade != nullptr);
    QTRY_COMPARE(fade->state(), QAbstractAnimation::Stopped);
    auto* findHint = findEdit->findChild<QLabel*>();
    auto* replaceHint = replaceEdit->findChild<QLabel*>();
    QVERIFY(findHint != nullptr);
    QVERIFY(replaceHint != nullptr);
    QCOMPARE(findHint->text(), QString::fromUtf8("Найти"));
    QCOMPARE(replaceHint->text(), QString::fromUtf8("Заменить"));
    QVERIFY(findHint->isVisible());

    QFont inputFont = findEdit->font();
    inputFont.setPixelSize(17);
    QFont hintFont = findHint->font();
    hintFont.setPixelSize(19);
    setFindPanelFieldFont(*qApp, inputFont);
    setFindPanelPlaceholderFont(*qApp, hintFont);
    QCOMPARE(findEdit->font().pixelSize(), 17);
    QCOMPARE(replaceEdit->font().pixelSize(), 17);
    QCOMPARE(findHint->font().pixelSize(), 19);
    QCOMPARE(replaceHint->font().pixelSize(), 19);
    findEdit->setText(QStringLiteral("x"));
    QVERIFY(!findHint->isVisible());
    findEdit->clear();
    QVERIFY(findHint->isVisible());

    const QColor hintColor(QStringLiteral("#395e91"));
    const QColor glyphColor(QStringLiteral("#724fa1"));
    setFindPanelColor(*qApp, FindPanelColorPart::Placeholder, hintColor);
    setFindPanelColor(*qApp, FindPanelColorPart::Glyph, glyphColor);
    QCOMPARE(findHint->palette().color(QPalette::WindowText), hintColor);
    QCOMPARE(findPanelAppearance(*qApp).glyph, glyphColor);

    const QColor disabledGlyphColor(QStringLiteral("#be4738"));
    setFindPanelColor(*qApp, FindPanelColorPart::DisabledGlyph, disabledGlyphColor);
    QCOMPARE(findPanelAppearance(*qApp).disabledGlyph, disabledGlyphColor);
    QVERIFY(!findAllButton->isEnabled());
    const QImage disabledButton = findAllButton->grab().toImage();
    bool disabledGlyphPainted = false;
    for (int y = 0; y < disabledButton.height(); ++y) {
        for (int x = 0; x < disabledButton.width(); ++x) {
            const QColor pixel = disabledButton.pixelColor(x, y);
            disabledGlyphPainted |= qAbs(pixel.red() - disabledGlyphColor.red()) < 12 &&
                                    qAbs(pixel.green() - disabledGlyphColor.green()) < 12 &&
                                    qAbs(pixel.blue() - disabledGlyphColor.blue()) < 12;
        }
    }
    QVERIFY(disabledGlyphPainted);

    const QColor selectionColor(QStringLiteral("#b572d2"));
    setFindPanelColor(*qApp, FindPanelColorPart::FieldSelection, selectionColor);
    QCOMPARE(findPanelAppearance(*qApp).fieldSelection, selectionColor);
    for (QLineEdit* field : {findEdit, replaceEdit}) {
        QCOMPARE(field->palette().color(QPalette::Active, QPalette::Highlight), selectionColor);
        QCOMPARE(field->palette().color(QPalette::Inactive, QPalette::Highlight), selectionColor);
    }
    findEdit->setText(QStringLiteral("alpha"));
    findEdit->setFocus();
    findEdit->selectAll();
    const QImage selectedField = findEdit->grab().toImage();
    bool selectionPainted = false;
    for (int y = 0; y < selectedField.height(); ++y) {
        for (int x = 0; x < selectedField.width(); ++x) {
            selectionPainted |= selectedField.pixelColor(x, y) == selectionColor;
        }
    }
    QVERIFY(selectionPainted);
    findEdit->clear();

    setFindPanelBorderEnabled(*qApp, false);
    setFindPanelFieldBorderEnabled(*qApp, false);
    QCOMPARE(panel->property("notexFindPanelBorderEnabled").toBool(), false);
    QCOMPARE(panel->property("notexFindPanelFieldBorderEnabled").toBool(), false);
    QVERIFY(panel->styleSheet().contains(QStringLiteral("border: none")));
    setFindPanelBorderWidth(*qApp, 3);
    setFindPanelFieldBorderWidth(*qApp, 3);
    const QColor activeBorder(QStringLiteral("#7654bc"));
    setFindPanelColor(*qApp, FindPanelColorPart::FieldFocusBorder, activeBorder);
    setFindPanelBorderEnabled(*qApp, true);
    setFindPanelFieldBorderEnabled(*qApp, true);
    QCOMPARE(panel->property("notexFindPanelBorderWidth").toInt(), 3);
    QVERIFY(panel->styleSheet().contains(QStringLiteral("border: 3px solid")));
    QVERIFY(panel->styleSheet().contains(activeBorder.name()));

    setFindPanelFieldShadowEnabled(*qApp, false);
    QCOMPARE(panel->property("notexFindPanelFieldShadowEnabled").toBool(), false);
    setFindPanelFieldShadowWidth(*qApp, 7);
    setFindPanelFieldShadowIntensity(*qApp, 60);
    setFindPanelColor(*qApp, FindPanelColorPart::FieldShadow, QColor(QStringLiteral("#803020")));
    setFindPanelFieldShadowEnabled(*qApp, true);
    QCOMPARE(panel->property("notexFindPanelFieldShadowWidth").toInt(), 7);
    QCOMPARE(panel->property("notexFindPanelFieldShadowIntensity").toInt(), 60);
    QCOMPARE(panel->property("notexFindPanelFieldShadowColor").value<QColor>(),
             QColor(QStringLiteral("#803020")));
    const QPoint findFieldTopLeft = findEdit->mapTo(panel, QPoint());
    const QColor fieldShadowPixel = panel->grab().toImage().pixelColor(
        findFieldTopLeft.x() - 3, findFieldTopLeft.y() + findEdit->height() / 2);
    QVERIFY(fieldShadowPixel.red() > fieldShadowPixel.green());

    setCornerRadius(*qApp, CornerRadiusRole::FindPanel, 14.5);
    setCornerRadius(*qApp, CornerRadiusRole::FindField, 11.0);
    setCornerRadius(*qApp, CornerRadiusRole::ReplaceField, 4.0);
    QCOMPARE(panel->property("notexFindPanelCornerRadius").toReal(), 14.5);
    QVERIFY(panel->styleSheet().contains(QStringLiteral("border-radius: 11px")));
    QVERIFY(panel->styleSheet().contains(QStringLiteral("border-radius: 4px")));
}

void MainWindowTests::findPanelAppearanceDialogOffersControls() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(settings != nullptr);
    auto* button =
        settings->findChild<QPushButton*>(QStringLiteral("settingsFindPanelAppearanceButton"));
    QVERIFY(button != nullptr);
    QCOMPARE(button->text(), QString::fromUtf8("Внешний вид встроенных панелей…"));

    bool controlsValid = false;
    QTimer::singleShot(0, settings, [&] {
        auto* dialog = settings->findChild<QWidget*>(QStringLiteral("findPanelAppearanceDialog"));
        if (!dialog) {
            return;
        }
        controlsValid =
            dialog->objectName() == QStringLiteral("findPanelAppearanceDialog") &&
            dialog->findChildren<QPushButton*>(
                      QRegularExpression(QStringLiteral("^findPanel.*ColorButton$")))
                    .size() == 11 &&
            dialog->findChild<QPushButton*>(QStringLiteral("findPanelDisabledGlyphColorButton")) !=
                nullptr &&
            dialog->findChild<QPushButton*>(QStringLiteral("findPanelFieldSelectionColorButton")) !=
                nullptr &&
            dialog->findChild<QPushButton*>(QStringLiteral("findPanelFieldFontButton")) !=
                nullptr &&
            dialog->findChild<QPushButton*>(QStringLiteral("findPanelPlaceholderFontButton")) !=
                nullptr &&
            dialog->findChild<QCheckBox*>(QStringLiteral("findPanelBorderEnabledCheckBox")) !=
                nullptr &&
            dialog->findChild<QSpinBox*>(QStringLiteral("findPanelBorderWidthSpinBox")) !=
                nullptr &&
            dialog->findChild<QCheckBox*>(QStringLiteral("findPanelShadowEnabledCheckBox")) !=
                nullptr &&
            dialog->findChild<QSpinBox*>(QStringLiteral("findPanelShadowWidthSpinBox")) !=
                nullptr &&
            dialog->findChild<QSpinBox*>(QStringLiteral("findPanelShadowIntensitySpinBox")) !=
                nullptr &&
            dialog->findChild<QCheckBox*>(QStringLiteral("findPanelFieldBorderEnabledCheckBox")) !=
                nullptr &&
            dialog->findChild<QSpinBox*>(QStringLiteral("findPanelFieldBorderWidthSpinBox")) !=
                nullptr &&
            dialog->findChild<QCheckBox*>(QStringLiteral("findPanelFieldShadowEnabledCheckBox")) !=
                nullptr &&
            dialog->findChild<QSpinBox*>(QStringLiteral("findPanelFieldShadowWidthSpinBox")) !=
                nullptr &&
            dialog->findChild<QSpinBox*>(QStringLiteral("findPanelFieldShadowIntensitySpinBox")) !=
                nullptr;
        notex::test::applySettingsEditor(dialog, true);
    });
    button->click();
    QCoreApplication::processEvents();
    QVERIFY(controlsValid);
}

void MainWindowTests::commandBarReplacesMenusWithSvgButtons() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* commandBar = window.findChild<notex::ui::CommandBar*>();
    QVERIFY(commandBar != nullptr);
    QVERIFY(window.findChildren<QMenuBar*>().isEmpty());
    QCOMPARE(commandBar->toolButtonStyle(), Qt::ToolButtonIconOnly);
    QVERIFY(!commandBar->isMovable());
    QVERIFY(!commandBar->isFloatable());
    QVERIFY(commandBar->property("notexDualThemeIcons").toBool());
    QCOMPARE(commandBar->property("notexHighlightColor").value<QColor>(),
             QColor(QStringLiteral("#dcdcdc")));
    QCOMPARE(commandBar->palette().color(QPalette::Midlight), QColor(QStringLiteral("#dcdcdc")));
    QVERIFY(commandBar->styleSheet().contains(QStringLiteral("QToolButton[notexDelayedHover")));
    QVERIFY(!commandBar->styleSheet().contains(QStringLiteral("QToolButton:pressed")));
    QVERIFY(!commandBar->styleSheet().contains(QStringLiteral("QToolButton:focus")));

    struct ExpectedCommand {
        const char* buttonName;
        const char* actionName;
        const char* iconName;
    };
    const QList<ExpectedCommand> expectedCommands{
        {"newCommandButton", "newAction", "new-document.svg"},
        {"newWindowCommandButton", "newWindowAction", "new-window.svg"},
        {"openCommandButton", "openAction", "open.svg"},
        {"saveCommandButton", "saveAction", "save.svg"},
        {"saveAllCommandButton", "saveAllAction", "save-all.svg"},
        {"saveAsCommandButton", "saveAsAction", "save-as.svg"},
        {"printCommandButton", "printAction", "print.svg"},
        {"printAllCommandButton", "printAllAction", "print-all.svg"},
        {"undoCommandButton", "undoAction", "undo.svg"},
        {"cutCommandButton", "cutAction", "cut.svg"},
        {"copyCommandButton", "copyAction", "copy.svg"},
        {"pasteCommandButton", "pasteAction", "paste.svg"},
        {"deleteCommandButton", "deleteAction", "delete.svg"},
        {"findCommandButton", "findAction", "find.svg"},
        {"replaceCommandButton", "replaceAction", "replace.svg"},
        {"goToLineCommandButton", "goToAction", "go-to-line.svg"},
        {"selectAllCommandButton", "selectAllAction", "select-all.svg"},
        {"fullScreenCommandButton", "fullScreenAction", "full-screen.svg"},
        {"alwaysOnTopCommandButton", "alwaysOnTopAction", "always-on-top.svg"},
        {"settingsCommandButton", "settingsAction", "settings.svg"},
    };

    int commandCount = 0;
    for (const QToolButton* button : commandBar->findChildren<QToolButton*>()) {
        commandCount += button->property("notexCommandButton").toBool() ? 1 : 0;
    }
    QCOMPARE(commandCount, expectedCommands.size());

    QList<QWidget*> groupSeparators;
    for (QWidget* child : commandBar->findChildren<QWidget*>()) {
        if (child->property("notexCommandGroupSeparatorLine").toBool()) {
            groupSeparators.append(child);
        }
    }
    QCOMPARE(groupSeparators.size(), 2);
    for (const QWidget* separator : groupSeparators) {
        QCOMPARE(separator->size(), QSize(2, 12));
        QCOMPARE(separator->property("notexDividerColor").value<QColor>(),
                 QColor(QStringLiteral("#b4b4b4")));
        QCOMPARE(separator->property("notexDividerCornerRadius").toInt(), 1);
    }

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto* highlightedCommandButton =
        window.findChild<QToolButton*>(QStringLiteral("findCommandButton"));
    QVERIFY(highlightedCommandButton != nullptr);
    const QImage idleCommandButton = highlightedCommandButton->grab().toImage();
    const QPointF commandButtonCenter = highlightedCommandButton->rect().center();
    QEnterEvent commandButtonEnter(
        commandButtonCenter, commandButtonCenter,
        highlightedCommandButton->mapToGlobal(commandButtonCenter.toPoint()));
    QApplication::sendEvent(highlightedCommandButton, &commandButtonEnter);
    QTRY_VERIFY(highlightedCommandButton->property("notexDelayedHover").toBool());
    const QImage highlightedCommandButtonImage = highlightedCommandButton->grab().toImage();
    const auto exactColorPixelCount = [](const QImage& image, const QColor& expected) {
        int count = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                count += image.pixelColor(x, y) == expected ? 1 : 0;
            }
        }
        return count;
    };
    const QColor commandHighlightColor(QStringLiteral("#dcdcdc"));
    const int addedHighlightPixels =
        exactColorPixelCount(highlightedCommandButtonImage, commandHighlightColor) -
        exactColorPixelCount(idleCommandButton, commandHighlightColor);
    const qreal commandButtonScale = highlightedCommandButtonImage.devicePixelRatio();
    QVERIFY(addedHighlightPixels >= qFloor(100.0 * commandButtonScale * commandButtonScale));
    QEvent commandButtonLeave(QEvent::Leave);
    QApplication::sendEvent(highlightedCommandButton, &commandButtonLeave);
    QTRY_VERIFY(!highlightedCommandButton->property("notexDelayedHover").toBool());

    for (const ExpectedCommand& expected : expectedCommands) {
        auto* button = window.findChild<QToolButton*>(QLatin1String(expected.buttonName));
        auto* action = window.findChild<QAction*>(QLatin1String(expected.actionName));
        QVERIFY(button != nullptr);
        QVERIFY(action != nullptr);
        QCOMPARE(button->defaultAction(), action);
        QVERIFY(button->property("notexCommandButton").toBool());
        QVERIFY(button->property("notexSvgResource")
                    .toString()
                    .endsWith(QLatin1String(expected.iconName)));
        QCOMPARE(button->focusPolicy(), Qt::TabFocus);
        QVERIFY(button->property("notexPointerHighlightFollowsHover").toBool());
        QCOMPARE(button->accessibleName(), action->text());
        QVERIFY(button->toolTip().startsWith(action->text()));
        QVERIFY(!button->icon().isNull());
        const QPixmap iconPixmap = button->icon().pixmap(button->iconSize());
        QVERIFY(!iconPixmap.isNull());
        const QImage iconImage = iconPixmap.toImage();
        QVERIFY(!iconImage.isNull());
        const QRect iconBounds = contrastingPixelBounds(iconImage, Qt::transparent);
        QVERIFY(!iconBounds.isEmpty());
        const int iconTopMargin = iconBounds.top();
        const int iconBottomMargin = iconImage.height() - iconBounds.bottom() - 1;
        const int iconRasterTolerance = qCeil(iconImage.devicePixelRatio());
        QVERIFY2(qAbs(iconTopMargin - iconBottomMargin) <= iconRasterTolerance,
                 qPrintable(QStringLiteral("Иконка %1: верхний отступ %2 px, нижний %3 px")
                                .arg(QLatin1String(expected.iconName))
                                .arg(iconTopMargin)
                                .arg(iconBottomMargin)));
        QVERIFY(contrastingPixelCount(iconImage, QColor(245, 245, 245)) >= 12);
        QVERIFY(contrastingPixelCount(iconImage, QColor(32, 32, 32)) >= 12);

        button->setAttribute(Qt::WA_UnderMouse, false);
        button->clearFocus();
        const QImage buttonGrab = button->grab().toImage();
        QImage buttonImage(buttonGrab.size(), QImage::Format_ARGB32_Premultiplied);
        buttonImage.setDevicePixelRatio(buttonGrab.devicePixelRatio());
        buttonImage.fill(QColor(238, 238, 238));
        {
            QPainter painter(&buttonImage);
            painter.drawImage(QPointF(), buttonGrab);
        }
        const QRect renderedIconBounds =
            contrastingPixelBounds(buttonImage, QColor(238, 238, 238), 15);
        QVERIFY2(renderedIconBounds.isValid(), qPrintable(button->objectName()));
        QVERIFY2(renderedIconBounds.top() > 0 && renderedIconBounds.left() > 0 &&
                     renderedIconBounds.bottom() < buttonImage.height() - 1 &&
                     renderedIconBounds.right() < buttonImage.width() - 1,
                 qPrintable(button->objectName()));
        QVERIFY2(renderedIconBounds.height() <= qCeil(20 * buttonImage.devicePixelRatio()) + 1,
                 qPrintable(button->objectName()));
        QVERIFY2(renderedIconBounds.width() <= qCeil(20 * buttonImage.devicePixelRatio()) + 1,
                 qPrintable(button->objectName()));
    }

    auto* pointerFocusButton = window.findChild<QToolButton*>(QStringLiteral("newCommandButton"));
    QVERIFY(pointerFocusButton != nullptr);
    pointerFocusButton->setFocus();
    QVERIFY(pointerFocusButton->hasFocus());
    QTest::mouseClick(pointerFocusButton, Qt::LeftButton);
    QVERIFY(!pointerFocusButton->hasFocus());

    window.resize(320, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* extensionButton =
        commandBar->findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"));
    QVERIFY(extensionButton != nullptr);
    QTRY_VERIFY(extensionButton->isVisible());
    QTRY_COMPARE(extensionButton->height(), 32);
    QTRY_COMPARE(extensionButton->geometry().top(), 4);
    QCOMPARE(commandBar->height() - extensionButton->geometry().bottom() - 1, 4);

    extensionButton->setAttribute(Qt::WA_UnderMouse, false);
    extensionButton->update();
    QCoreApplication::processEvents();
    const QImage extensionImage = extensionButton->grab().toImage();
    const qreal extensionPixelRatio = extensionImage.devicePixelRatio();
    QImage extensionComposite(extensionImage.size(), QImage::Format_ARGB32_Premultiplied);
    extensionComposite.setDevicePixelRatio(extensionPixelRatio);
    extensionComposite.fill(QColor(238, 238, 238));
    {
        QPainter painter(&extensionComposite);
        painter.drawImage(QPointF(), extensionImage);
    }
    QVERIFY(extensionComposite.save(
        QDir(notex::test::testArtifactDirectory()).filePath("command-overflow-arrow.png")));
    const QRect extensionIconBounds =
        contrastingPixelBounds(extensionComposite, extensionComposite.pixelColor(0, 0), 15);
    QVERIFY(extensionIconBounds.isValid());
    QVERIFY(extensionIconBounds.top() > 0);
    QVERIFY(extensionIconBounds.bottom() < extensionComposite.height() - 1);
    const int extensionIconTopMargin = extensionIconBounds.top();
    const int extensionIconBottomMargin =
        extensionComposite.height() - extensionIconBounds.bottom() - 1;
    QVERIFY(qAbs(extensionIconTopMargin - extensionIconBottomMargin) <= qCeil(extensionPixelRatio));
}

void MainWindowTests::commandBarOverflowChevronAndGroupSeparators() {
    using namespace notex::ui;
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1000, 500);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* bar = window.findChild<CommandBar*>();
    QVERIFY(bar);
    auto* extension = bar->findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"));
    auto* undo = bar->findChild<QToolButton*>(QStringLiteral("undoCommandButton"));
    auto* settings = bar->findChild<QToolButton*>(QStringLiteral("settingsCommandButton"));
    auto* tabMenu = window.findChild<QToolButton*>(QStringLiteral("tabMenuButton"));
    QVERIFY(extension && undo && settings && tabMenu);
    QList<QWidget*> lines;
    for (QAction* action : bar->actions()) {
        if (action->isSeparator()) {
            for (QWidget* child : bar->widgetForAction(action)->findChildren<QWidget*>()) {
                if (child->property("notexCommandGroupSeparatorLine").toBool()) {
                    lines.append(child);
                }
            }
        }
    }
    QCOMPARE(lines.size(), 2);
    bool sawEmptyEditingGroup = false;
    bool sawEmptySettingsGroup = false;
    for (const int width : {1000, 530, 500, 400, 320, 260, 230, 1000}) {
        bar->setFixedWidth(width);
        QCoreApplication::processEvents();
        QTRY_COMPARE(lines.at(0)->isVisible(), undo->isVisible());
        QTRY_COMPARE(lines.at(1)->isVisible(), settings->isVisible());
        sawEmptyEditingGroup |= !undo->isVisible();
        sawEmptySettingsGroup |= !settings->isVisible();
        const QImage image = bar->grab().toImage();
        QVERIFY(image.save(QDir(notex::test::testArtifactDirectory())
                               .filePath(QStringLiteral("command-groups-%1.png").arg(width))));
        for (QWidget* line : lines) {
            const QPoint point = line->mapTo(bar, line->rect().center());
            if (!bar->rect().contains(point)) {
                QVERIFY(!line->isVisible());
                continue;
            }
            const QColor actual = image.pixelColor(qRound(point.x() * image.devicePixelRatio()),
                                                   qRound(point.y() * image.devicePixelRatio()));
            QCOMPARE(actual,
                     appearanceColor(*qApp, line->isVisible()
                                                ? AppearanceColorRole::CommandBarSeparator
                                                : AppearanceColorRole::CommandBarBackground));
        }
    }
    QVERIFY(sawEmptyEditingGroup && sawEmptySettingsGroup);
    bar->setFixedWidth(320);
    QTRY_VERIFY(extension->isVisible());
    QCOMPARE(extension->size(), QSize(32, 32));
    QVERIFY(extension->geometry().right() < bar->width());
    extension->setAttribute(Qt::WA_UnderMouse, false);
    tabMenu->setAttribute(Qt::WA_UnderMouse, false);
    // Сравниваем видимую форму с существующей стрелкой вкладок, независимо от SVG ресурса.
    const auto glyphMask = [](const QImage& image) {
        QImage flattened(image.size(), QImage::Format_RGB32);
        flattened.setDevicePixelRatio(image.devicePixelRatio());
        flattened.fill(Qt::white);
        {
            QPainter painter(&flattened);
            painter.drawImage(QPointF(), image);
        }
        QImage mask(image.size(), QImage::Format_RGB32);
        mask.fill(Qt::white);
        const int background = flattened.pixelColor(0, 0).red();
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor pixel = flattened.pixelColor(x, y);
                // Разные фоны панелей не должны менять границы сглаженной стрелки.
                const qreal coverage =
                    static_cast<qreal>(background - pixel.red()) / (background - 30);
                if (pixel.alpha() > 200 && coverage > 0.4) {
                    mask.setPixelColor(x, y, Qt::black);
                }
            }
        }
        const QRect bounds = contrastingPixelBounds(mask, Qt::white);
        return mask.copy(bounds);
    };
    const QImage arrow = extension->grab().toImage();
    const QImage tabArrow = tabMenu->grab().toImage();
    QVERIFY(arrow.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("command-overflow-chevron.png"))));
    QVERIFY(tabArrow.save(QDir(notex::test::testArtifactDirectory())
                              .filePath(QStringLiteral("command-overflow-reference.png"))));
    const QImage mask = glyphMask(arrow);
    QCOMPARE(mask, glyphMask(tabArrow));
    if (qFuzzyCompare(arrow.devicePixelRatio(), 1.0)) {
        QCOMPARE(mask.size(), QSize(10, 6));
    }
}

void MainWindowTests::menuVisibilitySettingsAreIndependentAndKeepShortcuts() {
    using namespace notex::ui;
    const auto original = qApp->property(kMenuVisibilityProperty);
    const auto restore = qScopeGuard([&] { qApp->setProperty(kMenuVisibilityProperty, original); });
    resetMenuVisibility(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1000, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    MainWindow second;
    second.addUntitledDocument();
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    auto* button =
        settings->findChild<QPushButton*>(QStringLiteral("settingsMenuVisibilityButton"));
    QVERIFY(button);
    button->click();
    QCoreApplication::processEvents();
    auto* dialog = settings->findChild<QWidget*>(QStringLiteral("menuVisibilityDialog"));
    QVERIFY(dialog);
    QVERIFY(QTest::qWaitForWindowExposed(dialog));
    auto* toolbarList = dialog->findChild<QListWidget*>(QStringLiteral("commandBarOrderList"));
    auto* editorList =
        dialog->findChild<QListWidget*>(QStringLiteral("editorContextMenuOrderList"));
    QVERIFY(toolbarList && editorList);
    QCOMPARE(toolbarList->count(), 22);
    QCOMPARE(editorList->count(), 9);
    for (auto* list : {toolbarList, editorList}) {
        for (int row = 0; row < list->count(); ++row) {
            auto* item = list->item(row);
            if (item->data(Qt::UserRole).toString() != kMenuSeparatorId) {
                QCOMPARE(item->checkState(), Qt::Checked);
            }
        }
    }
    const auto copyItem = [](QListWidget* list) {
        for (int row = 0; row < list->count(); ++row) {
            if (list->item(row)->data(Qt::UserRole).toString() == QStringLiteral("copyAction")) {
                return list->item(row);
            }
        }
        return static_cast<QListWidgetItem*>(nullptr);
    };
    auto* toolbarCopy = copyItem(toolbarList);
    auto* menuCopy = copyItem(editorList);
    QVERIFY(toolbarCopy && menuCopy);
    toolbarCopy->setCheckState(Qt::Unchecked);
    QCOMPARE(menuCopy->checkState(), Qt::Checked);
    auto* copy = window.findChild<QAction*>(QStringLiteral("copyAction"));
    QVERIFY(!window.findChild<CommandBar*>()->actions().contains(copy));
    QVERIFY(!second.findChild<CommandBar*>()->actions().contains(
        second.findChild<QAction*>(QStringLiteral("copyAction"))));
    MainWindow future;
    QVERIFY(!future.findChild<CommandBar*>()->actions().contains(
        future.findChild<QAction*>(QStringLiteral("copyAction"))));
    toolbarCopy->setCheckState(Qt::Checked);
    menuCopy->setCheckState(Qt::Unchecked);
    QVERIFY(window.findChild<CommandBar*>()->actions().contains(copy));
    QCOMPARE(toolbarCopy->checkState(), Qt::Checked);
    auto* tabs = dialog->findChild<QTabWidget*>();
    QVERIFY(tabs);
    QVERIFY(
        dialog->grab().save(QDir(notex::test::testArtifactDirectory())
                                .filePath(QStringLiteral("menu-visibility-settings-panel.png"))));
    tabs->setCurrentIndex(1);
    QCoreApplication::processEvents();
    QVERIFY(
        dialog->grab().save(QDir(notex::test::testArtifactDirectory())
                                .filePath(QStringLiteral("menu-visibility-settings-editor.png"))));
    for (const auto& group : menuFunctionGroups(MenuSurface::CommandBar)) {
        for (const auto& name : group) {
            setMenuFunctionVisible(*qApp, MenuSurface::CommandBar, name, false);
        }
    }
    dialog->hide();
    settings->hide();
    window.hide();
    future.addUntitledDocument();
    future.show();
    future.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&future));
    auto* editor = future.activeDocument()->editor();
    editor->setFocus();
    QTRY_VERIFY(editor->hasFocus());
    auto* newWindowAction = future.findChild<QAction*>(QStringLiteral("newWindowAction"));
    QVERIFY(future.actions().contains(newWindowAction));
    QVERIFY(newWindowAction->isEnabled());
    QVERIFY(newWindowAction->isVisible());
    QSignalSpy newWindow(&future, &MainWindow::newWindowRequested);
    QTest::keyClick(future.windowHandle(), Qt::Key_N, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(newWindow.count(), 1);
    auto* futureSettings = notex::test::prepareSettingsControls(future.settingsPage());
    QTest::keyClick(future.windowHandle(), Qt::Key_Comma, Qt::ControlModifier);
    QTRY_VERIFY(futureSettings->isVisible());
    futureSettings->hide();
    resetMenuVisibility(*qApp);
    for (auto* list : {toolbarList, editorList}) {
        for (int row = 0; row < list->count(); ++row) {
            if (list->item(row)->data(Qt::UserRole).toString() != kMenuSeparatorId) {
                QCOMPARE(list->item(row)->checkState(), Qt::Checked);
            }
        }
    }
    QStringList restoredOrder;
    for (auto* action : window.findChild<CommandBar*>()->actions()) {
        if (!action->property("notexCommandButtonName").toString().isEmpty()) {
            restoredOrder.append(action->objectName());
        }
    }
    QStringList expectedOrder;
    for (const auto& group : menuFunctionGroups(MenuSurface::CommandBar)) {
        expectedOrder.append(group);
    }
    QCOMPARE(restoredOrder, expectedOrder);
}

void MainWindowTests::textDirectionMenuAndShortcutsFollowActiveTab() {
    using namespace notex::ui;
    const auto original = qApp->property(kMenuVisibilityProperty);
    const auto restore = qScopeGuard([&] { qApp->setProperty(kMenuVisibilityProperty, original); });
    resetMenuVisibility(*qApp);
    MainWindow window;
    auto* first = window.addUntitledDocument();
    auto* editor = first->editor();
    window.show();
    window.activateWindow();
    editor->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    QTest::keyClick(editor, Qt::Key_R, Qt::ControlModifier);
    QCOMPARE(editor->textDirection(), Qt::RightToLeft);
    QVERIFY(editor->cursorRect().center().x() > editor->viewport()->width() / 2);
    const QString text = QStringLiteral("abc אבג.\nمرحبا 123");
    editor->setPlainText(text);
    first->setModified(false);
    QVERIFY(!editor->document()->isUndoAvailable());

    const auto inspectMenu = [&](TextEditor* activeEditor, bool checked, bool toggle) {
        bool inspected = false;
        QTimer inspection;
        inspection.setSingleShot(true);
        connect(&inspection, &QTimer::timeout, &window, [&] {
            auto* menu = window.findChild<QMenu*>(QStringLiteral("editorContextMenu"));
            const auto close = qScopeGuard([&] {
                if (menu)
                    menu->close();
            });
            QVERIFY(menu && menu->isVisible());
            auto* action = window.findChild<QAction*>(QStringLiteral("rightToLeftAction"));
            QVERIFY(action && menu->actions().contains(action));
            QCOMPARE(action->isChecked(), checked);
            if (checked) {
                const QImage image = menu->grab().toImage();
                QVERIFY(image.save(QDir(testArtifactDirectory())
                                       .filePath(QStringLiteral("reading-rtl-menu.png"))));
                const QRect row = menu->actionGeometry(action);
                const qreal dpr = image.devicePixelRatio();
                // Отделяем подпись от галочки по утверждённому отступу текста в меню.
                const int textInset = 46;
                const QRect textArea(
                    qRound((row.left() + textInset) * dpr), qRound(row.top() * dpr),
                    qRound((row.width() - textInset - 15) * dpr), qRound(row.height() * dpr));
                QVERIFY(image.rect().contains(textArea));
                const auto background = image.pixelColor(textArea.topLeft());
                const QRect ink = contrastingPixelBounds(image.copy(textArea), background);
                const QFont font = menu->property("notexMenuVisualFont").value<QFont>();
                const qreal expected =
                    QFontMetricsF(font).tightBoundingRect(action->text()).width();
                QVERIFY2(ink.width() >= qRound((expected - 3) * dpr),
                         qPrintable(QStringLiteral("DPR %1, label width %2 px, expected %3 px")
                                        .arg(dpr)
                                        .arg(ink.width())
                                        .arg(qRound(expected * dpr))));
            }
            if (toggle)
                action->trigger();
            inspected = true;
        });
        inspection.start(0);
        QVERIFY(QMetaObject::invokeMethod(activeEditor, "customContextMenuRequested",
                                          Qt::DirectConnection, Q_ARG(QPoint, QPoint(20, 20))));
        QVERIFY(inspected);
    };

    auto* second = window.addUntitledDocument();
    inspectMenu(second->editor(), false, true);
    QCOMPARE(second->editor()->textDirection(), Qt::RightToLeft);
    window.activateDocument(first);
    inspectMenu(editor, true, true);
    QCOMPARE(editor->textDirection(), Qt::LeftToRight);
    QCOMPARE(editor->toPlainText(), text);
    QVERIFY(!first->isModified());
    QVERIFY(!editor->document()->isUndoAvailable());

    setMenuFunctionVisible(*qApp, MenuSurface::EditorContextMenu,
                           QStringLiteral("rightToLeftAction"), false);
    QTest::keyClick(editor, Qt::Key_R, Qt::ControlModifier);
    QCOMPARE(editor->textDirection(), Qt::RightToLeft);
    QTest::keyClick(editor, Qt::Key_L, Qt::ControlModifier);
    QCOMPARE(editor->textDirection(), Qt::LeftToRight);
    QCOMPARE(second->editor()->textDirection(), Qt::RightToLeft);
    QTextCursor cursor = editor->textCursor();
    cursor.movePosition(QTextCursor::End);
    editor->setTextCursor(cursor);
    editor->insertPlainText(QStringLiteral("\nabc אבג"));
    QTest::keyClick(editor, Qt::Key_R, Qt::ControlModifier);
    QCOMPARE(editor->document()->lastBlock().textDirection(), Qt::RightToLeft);
    QVERIFY(editor->document()->isUndoAvailable());
    editor->undo();
    QCOMPARE(editor->toPlainText(), text);
    QVERIFY(!first->isModified());
    QCOMPARE(editor->textDirection(), Qt::RightToLeft);
}

void MainWindowTests::emptyMenuGroupsHaveNoSeparators() {
    using namespace notex::ui;
    const auto original = qApp->property(kMenuVisibilityProperty);
    const auto restore = qScopeGuard([&] { qApp->setProperty(kMenuVisibilityProperty, original); });
    resetMenuVisibility(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1000, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* bar = window.findChild<CommandBar*>();
    auto* editor = window.activeDocument()->editor();
    for (int mask = 0; mask < 8; ++mask) {
        int nonemptyGroups = 0;
        for (int group = 0; group < 3; ++group) {
            nonemptyGroups += (mask >> group) & 1;
        }
        const int expectedSeparators = std::max(0, nonemptyGroups - 1);
        for (const auto surface : {MenuSurface::CommandBar, MenuSurface::EditorContextMenu}) {
            const auto groups = menuFunctionGroups(surface);
            for (int group = 0; group < groups.size(); ++group) {
                for (const auto& name : groups.at(group)) {
                    setMenuFunctionVisible(*qApp, surface, name, (mask & (1 << group)) != 0);
                }
            }
        }
        const auto lineCount = [&] {
            int count = 0;
            for (auto* child : bar->findChildren<QWidget*>()) {
                count += child->property("notexCommandGroupSeparatorLine").toBool() &&
                         child->isVisible();
            }
            return count;
        };
        QTRY_COMPARE(lineCount(), expectedSeparators);
        const QImage image = bar->grab().toImage();
        QVERIFY(
            image.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("menu-visibility-panel-%1.png").arg(mask))));
        for (auto* line : bar->findChildren<QWidget*>()) {
            if (line->property("notexCommandGroupSeparatorLine").toBool() && line->isVisible()) {
                const auto point = line->mapTo(bar, line->rect().center());
                QCOMPARE(image.pixelColor(qRound(point.x() * image.devicePixelRatio()),
                                          qRound(point.y() * image.devicePixelRatio())),
                         appearanceColor(*qApp, AppearanceColorRole::CommandBarSeparator));
            }
        }
        if (mask == 0) {
            QVERIFY(QMetaObject::invokeMethod(editor, "customContextMenuRequested",
                                              Qt::DirectConnection, Q_ARG(QPoint, QPoint(20, 20))));
            QVERIFY(!QApplication::activePopupWidget());
            continue;
        }
        bool inspected = false;
        QTimer::singleShot(50, &window, [&] {
            auto* menu = window.findChild<QMenu*>(QStringLiteral("editorContextMenu"));
            const auto closeMenu = qScopeGuard([&] {
                if (menu)
                    menu->close();
            });
            QVERIFY(menu && menu->isVisible());
            inspected = true;
            int separators = 0;
            bool lastWasSeparator = true;
            for (auto* action : menu->actions()) {
                if (action->isSeparator()) {
                    QVERIFY(!lastWasSeparator);
                    ++separators;
                } else {
                    QVERIFY(menuFunctionVisible(*qApp, MenuSurface::EditorContextMenu,
                                                action->objectName()));
                }
                lastWasSeparator = action->isSeparator();
            }
            QVERIFY(!lastWasSeparator);
            QCOMPARE(separators, expectedSeparators);
            QVERIFY(menu->grab().save(
                QDir(notex::test::testArtifactDirectory())
                    .filePath(QStringLiteral("menu-visibility-editor-%1.png").arg(mask))));
        });
        QVERIFY(QMetaObject::invokeMethod(editor, "customContextMenuRequested",
                                          Qt::DirectConnection, Q_ARG(QPoint, QPoint(20, 20))));
        QVERIFY(inspected);
    }
    // Скрытая команда не возвращается в меню переполнения узкой панели.
    resetMenuVisibility(*qApp);
    setMenuFunctionVisible(*qApp, MenuSurface::CommandBar, QStringLiteral("copyAction"), false);
    bar->setFixedWidth(260);
    auto* extension = bar->findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"));
    QVERIFY(extension && extension->menu());
    QTRY_VERIFY(extension->isVisible());
    extension->menu()->popup(window.mapToGlobal(QPoint(20, 100)));
    QTRY_VERIFY(extension->menu()->isVisible());
    for (auto* action : extension->menu()->actions()) {
        QVERIFY(action->objectName() != QStringLiteral("copyAction"));
    }
    extension->menu()->hide();
}

void MainWindowTests::hiddenCommandBarExpandsEditorAndMovesPanels() {
    using namespace notex::ui;
    const auto original = qApp->property(kMenuVisibilityProperty);
    const auto restore = qScopeGuard([&] { qApp->setProperty(kMenuVisibilityProperty, original); });
    resetMenuVisibility(*qApp);
    QVERIFY(!commandBarHidden(*qApp));
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.resize(1000, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* bar = window.findChild<CommandBar*>();
    auto* status = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    auto* statusAction = window.findChild<QAction*>(QStringLiteral("statusBarAction"));
    QVERIFY(bar && status && statusAction);
    const auto editorRect = [&] { return QRect(editor->mapTo(&window, QPoint()), editor->size()); };
    const QRect baseline = editorRect();
    QCOMPARE(bar->height(), 40);
    window.findChild<QAction*>(QStringLiteral("findAction"))->trigger();
    QCoreApplication::processEvents();
    auto* find = window.findChild<FindReplaceDialog*>();
    QVERIFY(find);
    QTRY_VERIFY(find->isVisible());
    const int originalFindY = find->y();
    setCommandBarHidden(*qApp, true);
    QTRY_COMPARE(editorRect().top(), baseline.top() - 40);
    QCOMPARE(editorRect().height(), baseline.height() + 40);
    QCOMPARE(editorRect().bottom(), baseline.bottom());
    QCOMPARE(editorRect().width(), baseline.width());
    QTRY_COMPARE(find->y(), originalFindY - 40);
    QVERIFY(bar->isHidden());
    find->hide();
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    settings->findChild<QPushButton*>(QStringLiteral("settingsMenuVisibilityButton"))->click();
    QCoreApplication::processEvents();
    auto* visibility = settings->findChild<QWidget*>(QStringLiteral("menuVisibilityDialog"));
    QVERIFY(visibility);
    auto* hide = visibility->findChild<QCheckBox*>(QStringLiteral("hideCommandBarCheckBox"));
    QVERIFY(hide && hide->isChecked());
    hide->setChecked(false);
    QTRY_COMPARE(editorRect(), baseline);
    hide->setChecked(true);
    QTRY_COMPARE(editorRect().height(), baseline.height() + 40);
    visibility->hide();
    MainWindow future;
    QVERIFY(future.findChild<CommandBar*>()->isHidden());
    const int statusHeight = status->height();
    statusAction->setChecked(false);
    QTRY_COMPARE(editorRect().height(), baseline.height() + 40 + statusHeight);
    QTRY_COMPARE(editorRect().bottom(), baseline.bottom() + statusHeight);
    const auto image = window.grab().toImage();
    const qreal dpr = image.devicePixelRatio();
    QCOMPARE(
        image.pixelColor(qRound(window.width() / 2.0 * dpr), qRound((baseline.top() - 20) * dpr)),
        appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
    QVERIFY(
        image.save(QDir(testArtifactDirectory()).filePath(QStringLiteral("both-bars-hidden.png"))));
    window.findChild<QAction*>(QStringLiteral("goToAction"))->trigger();
    QCoreApplication::processEvents();
    auto* line = window.findChild<DocumentActionPanel*>(QStringLiteral("goToLinePanel"));
    QVERIFY(line);
    QTRY_VERIFY(line->isVisible());
    const int hiddenLineY = line->y();
    setCommandBarHidden(*qApp, false);
    QTRY_COMPARE(line->y(), hiddenLineY + 40);
    QTRY_COMPARE(editorRect().height(), baseline.height() + statusHeight);
    statusAction->setChecked(true);
    QTRY_COMPARE(editorRect(), baseline);
}

void MainWindowTests::hiddenCommandBarCornersFollowTitleBarColor() {
    using namespace notex::ui;
    const auto menu = qApp->property(kMenuVisibilityProperty);
    const auto barColor = appearanceColor(*qApp, AppearanceColorRole::CommandBarBackground);
    const auto editorColor = appearanceColor(*qApp, AppearanceColorRole::EditorBackground);
    const auto shadow = editorShadowSettings(*qApp);
    const auto restore = qScopeGuard([&] {
        qApp->setProperty(kMenuVisibilityProperty, menu);
        setAppearanceColor(*qApp, AppearanceColorRole::CommandBarBackground, barColor);
        setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, editorColor);
        setEditorShadowEnabled(*qApp, shadow.enabled);
    });
    resetMenuVisibility(*qApp);
    setEditorShadowEnabled(*qApp, false);
    const QColor commandColor(46, 101, 187);
    const QColor originalEditorColor(250, 250, 250);
    const QColor originalTitleColor(242, 242, 242);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, originalEditorColor);
    setAppearanceColor(*qApp, AppearanceColorRole::CommandBarBackground, commandColor);
    MainWindow window;
    auto* first = window.addUntitledDocument();
    auto* second = window.addUntitledDocument();
    window.resize(700, 450);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* title = window.findChild<TitleBar*>();
    QVERIFY(title);
    const auto cornerPixels = [](MainWindow& target, TextEditor* editor, const QColor& expected) {
        const auto image = target.grab().toImage();
        const qreal dpr = image.devicePixelRatio();
        const auto origin = editor->mapTo(&target, QPoint());
        for (const auto point : {origin, origin + QPoint(editor->width() - 1, 0)}) {
            QCOMPARE(image.pixelColor(qRound(point.x() * dpr), qRound(point.y() * dpr)), expected);
        }
    };
    const auto statusPixels = [](MainWindow& target, TextEditor* editor, const QColor& expected) {
        const auto image = target.grab().toImage();
        const qreal dpr = image.devicePixelRatio();
        const auto sample = [&image, dpr](const QPoint& point) {
            return image.pixelColor(qRound(point.x() * dpr), qRound(point.y() * dpr));
        };
        auto* bar = target.statusBar();
        const auto* emptySpace = bar->findChild<QWidget*>(QStringLiteral("statusBarEmptySpace"));
        QVERIFY(emptySpace && emptySpace->width() > 0);
        QCOMPARE(sample(emptySpace->mapTo(&target, emptySpace->rect().center())), expected);
        QCOMPARE(sample(editor->mapTo(&target, QPoint(0, editor->height() - 1))), expected);
    };
    const auto tabAndEditorPixels = [&window, title](const QColor& expectedTab,
                                                     const QColor& expectedEditor) {
        const auto image = window.grab().toImage();
        const qreal dpr = image.devicePixelRatio();
        const auto pixel = [&image, dpr](const QPoint& point) {
            return image.pixelColor(qRound(point.x() * dpr), qRound(point.y() * dpr));
        };
        auto* tabs = title->tabBar();
        const auto activeRect = tabs->tabDisplayRect(tabs->currentIndex());
        QCOMPARE(pixel(tabs->mapTo(&window, QPoint(activeRect.center().x(), 8))), expectedTab);
        auto* viewport = window.activeDocument()->editor()->viewport();
        QCOMPARE(pixel(viewport->mapTo(&window, QPoint(120, 80))), expectedEditor);
    };

    cornerPixels(window, second->editor(), commandColor);
    tabAndEditorPixels(QColor(244, 244, 245), originalEditorColor);
    setCommandBarHidden(*qApp, true);
    QTRY_COMPARE(second->editor()->topCornerBackgroundColor(), originalTitleColor);
    QCoreApplication::processEvents();
    cornerPixels(window, second->editor(), originalTitleColor);
    statusPixels(window, second->editor(), originalTitleColor);
    tabAndEditorPixels(originalEditorColor, originalEditorColor);
    QVERIFY(
        window.grab().save(QDir(testArtifactDirectory())
                               .filePath(QStringLiteral("hidden-menu-title-corners-default.png"))));

    auto colors = title->colorScheme();
    colors.closeWindowButtonHighlightedGlyph = QColor(249, 242, 255, 170);
    colors.panelBackground = QColor(77, 136, 94);
    title->setColorScheme(colors);
    const auto effective = title->displayedColorScheme();
    for (const auto& field : kTitleBarColorFields) {
        const QColor normal = colors.*field.value;
        const QColor expected =
            field.value == &TitleBarColorScheme::activeTabBackground ? originalEditorColor
            : field.value == &TitleBarColorScheme::panelBackground ||
                    field.value == &TitleBarColorScheme::inactiveTabBackground
                ? originalTitleColor
                : QColor(qMin(255, normal.red() + 10), qMin(255, normal.green() + 10),
                         qMin(255, normal.blue() + 10), normal.alpha());
        QCOMPARE(effective.*field.value, expected);
    }
    cornerPixels(window, second->editor(), originalTitleColor);

    window.showSettingsPage();
    auto* settings = window.settingsPage();
    auto* section = settings->findChild<SettingsSection*>(
        QStringLiteral("settingsCommandBarColorsButtonSection"));
    QVERIFY(section);
    section->heading()->click();
    const auto editColor = [settings](const QString& name, const QString& hex) {
        auto* button = settings->findChild<QPushButton*>(name);
        QVERIFY(button && button->isVisible());
        auto* field = button->findChild<QLineEdit*>(QStringLiteral("settingsInlineColorHex"));
        QVERIFY(field);
        QTest::keyClick(button, Qt::Key_F2);
        QVERIFY(!field->isReadOnly());
        field->setText(hex);
        QTest::keyClick(field, Qt::Key_Return);
        QCOMPARE(button->property("notexSelectedColor").value<QColor>(),
                 QColor(QStringLiteral("#") + hex));
    };
    const QColor customTitle(41, 73, 109);
    const QColor customEditor(231, 220, 210);
    editColor(QStringLiteral("hiddenCommandBarColorButton_panelBackground"),
              QStringLiteral("29496D"));
    editColor(QStringLiteral("hiddenCommandBarColorButton_activeTabBackground"),
              QStringLiteral("E7DCD2"));
    window.returnToEditor();
    QCoreApplication::processEvents();
    cornerPixels(window, second->editor(), customTitle);
    statusPixels(window, second->editor(), customTitle);
    tabAndEditorPixels(customEditor, customEditor);
    QCOMPARE(title->colorScheme().panelBackground, colors.panelBackground);

    const QColor translucentEditor(112, 145, 177, 128);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, translucentEditor);
    QCoreApplication::processEvents();
    const QColor opaqueEditor = QColor::fromRgb(translucentEditor.rgb());
    tabAndEditorPixels(opaqueEditor, opaqueEditor);

    window.activateDocument(first);
    QCoreApplication::processEvents();
    cornerPixels(window, first->editor(), customTitle);
    tabAndEditorPixels(opaqueEditor, opaqueEditor);
    auto* created = window.addUntitledDocument();
    QCoreApplication::processEvents();
    cornerPixels(window, created->editor(), customTitle);

    MainWindow other;
    auto* otherDoc = other.addUntitledDocument();
    other.resize(700, 450);
    other.show();
    QVERIFY(QTest::qWaitForWindowExposed(&other));
    cornerPixels(other, otherDoc->editor(), originalTitleColor);
    const auto otherTitle = other.findChild<TitleBar*>();
    QCOMPARE(otherTitle->displayedColorScheme().activeTabBackground, opaqueEditor);

    const auto settingsValues = window.settingsValues();
    setCommandBarHidden(*qApp, false);
    QCoreApplication::processEvents();
    cornerPixels(window, created->editor(), commandColor);
    statusPixels(window, created->editor(),
                 appearanceColor(*qApp, AppearanceColorRole::StatusBarBackground));
    cornerPixels(other, otherDoc->editor(), commandColor);
    tabAndEditorPixels(colors.activeTabBackground, opaqueEditor);
    const QColor changedCommand(174, 83, 126);
    setAppearanceColor(*qApp, AppearanceColorRole::CommandBarBackground, changedCommand);
    QCoreApplication::processEvents();
    cornerPixels(window, created->editor(), changedCommand);
    setCommandBarHidden(*qApp, true);
    QCoreApplication::processEvents();
    cornerPixels(window, created->editor(), customTitle);
    QVERIFY(
        window.grab().save(QDir(testArtifactDirectory())
                               .filePath(QStringLiteral("hidden-menu-title-corners-custom.png"))));

    other.restoreSettings(settingsValues);
    QCOMPARE(otherTitle->displayedColorScheme().panelBackground, customTitle);
    QCOMPARE(otherTitle->colorScheme().panelBackground, colors.panelBackground);

    window.showSettingsPage();
    settings = window.settingsPage();
    section = settings->findChild<SettingsSection*>(
        QStringLiteral("settingsCommandBarColorsButtonSection"));
    QVERIFY(section);
    section->heading()->click();
    auto* reset =
        settings->findChild<QPushButton*>(QStringLiteral("hiddenCommandBarResetColorsButton"));
    QVERIFY(reset);
    reset->click();
    window.returnToEditor();
    QCoreApplication::processEvents();
    cornerPixels(window, created->editor(), originalTitleColor);
    statusPixels(window, created->editor(), originalTitleColor);
    tabAndEditorPixels(opaqueEditor, opaqueEditor);
}

void MainWindowTests::editorShadowLeavesActiveTabClear() {
    using namespace notex::ui;
    const auto menu = qApp->property(kMenuVisibilityProperty);
    const auto shadow = editorShadowSettings(*qApp);
    const auto restore = qScopeGuard([&] {
        qApp->setProperty(kMenuVisibilityProperty, menu);
        setEditorShadowEnabled(*qApp, shadow.enabled);
        setEditorShadowWidth(*qApp, shadow.width);
        setEditorShadowColor(*qApp, shadow.color);
        setEditorShadowIntensity(*qApp, shadow.intensity);
    });
    setCommandBarHidden(*qApp, true);
    setEditorShadowColor(*qApp, Qt::black);
    MainWindow window;
    auto* first = window.addUntitledDocument();
    auto* second = window.addUntitledDocument();
    window.resize(720, 450);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* tabs = window.findChild<DocumentTabBar*>();
    QVERIFY(tabs);

    const auto compare = [&](const QString& name, const int width, const int intensity) {
        setEditorShadowWidth(*qApp, width);
        setEditorShadowIntensity(*qApp, intensity);
        setEditorShadowEnabled(*qApp, false);
        QCoreApplication::processEvents();
        const QImage withoutShadow = window.grab().toImage();
        setEditorShadowEnabled(*qApp, true);
        QCoreApplication::processEvents();
        const QImage withShadow = window.grab().toImage();
        const qreal dpr = withShadow.devicePixelRatio();
        const QDir artifacts(testArtifactDirectory());
        QVERIFY(withoutShadow.save(artifacts.filePath(name + QStringLiteral("-without.png"))));
        QVERIFY(withShadow.save(artifacts.filePath(name + QStringLiteral("-with.png"))));

        const auto activeRect = tabs->tabDisplayRect(tabs->currentIndex());
        const int activeX = tabs->mapTo(&window, activeRect.center()).x();
        const int editorTop = window.activeDocument()->editor()->mapTo(&window, QPoint()).y();
        // Нижняя прямая подсветки по макету отстоит от редактора на 5 px.
        const int tabY = qCeil((editorTop - 6) * dpr);
        const QRect activePixels(qRound((activeX - 10) * dpr), tabY, qRound(20 * dpr), 1);
        QCOMPARE(withShadow.copy(activePixels), withoutShadow.copy(activePixels));
        const QPoint headerPixel(qRound((window.width() - 205) * dpr),
                                 qRound((editorTop - 3) * dpr));
        const int dimming =
            withoutShadow.pixelColor(headerPixel).red() - withShadow.pixelColor(headerPixel).red();
        QVERIFY(dimming > 0);
        qInfo() << "EDITOR_SHADOW DPR" << dpr << name << "header dimming" << dimming;
    };

    compare(QStringLiteral("editor-shadow-default"), 6, 4);
    window.activateDocument(first);
    compare(QStringLiteral("editor-shadow-wide"), 12, 80);
    window.setDocumentPinned(second, true);
    window.activateDocument(second);
    compare(QStringLiteral("editor-shadow-pinned"), 12, 80);
}

void MainWindowTests::editorShadowStaysVisibleDuringTabTransition_data() {
    QTest::addColumn<bool>("inserting");
    QTest::addColumn<bool>("closingActive");
    QTest::newRow("insertion") << true << false;
    QTest::newRow("removal-inactive") << false << false;
    QTest::newRow("removal-active") << false << true;
}

void MainWindowTests::editorShadowStaysVisibleDuringTabTransition() {
    using namespace notex::ui;
    QFETCH(bool, inserting);
    QFETCH(bool, closingActive);
    const auto menu = qApp->property(kMenuVisibilityProperty);
    const auto shadow = editorShadowSettings(*qApp);
    const auto restore = qScopeGuard([&] {
        qApp->setProperty(kMenuVisibilityProperty, menu);
        setEditorShadowEnabled(*qApp, shadow.enabled);
        setEditorShadowWidth(*qApp, shadow.width);
        setEditorShadowColor(*qApp, shadow.color);
        setEditorShadowIntensity(*qApp, shadow.intensity);
    });
    setCommandBarHidden(*qApp, true);
    setEditorShadowEnabled(*qApp, true);
    setEditorShadowWidth(*qApp, 6);
    setEditorShadowColor(*qApp, Qt::black);
    setEditorShadowIntensity(*qApp, 4);

    MainWindow window;
    auto* first = window.addUntitledDocument();
    if (!inserting)
        window.addUntitledDocument();
    window.resize(720, 450);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* tabs = window.findChild<DocumentTabBar*>();
    QVERIFY(tabs);
    const QRect beforeActive = tabs->tabDisplayRect(tabs->currentIndex());
    const int editorTop = window.activeDocument()->editor()->mapTo(&window, QPoint()).y();
    const qreal dpr = window.devicePixelRatioF();
    const QPoint headerPixel(qRound((window.width() - 205) * dpr), qRound((editorTop - 3) * dpr));
    const QDir artifacts(testArtifactDirectory());
    const QString name = QString::fromLatin1(QTest::currentDataTag());
    const auto record = [&](const QString& stage) {
        const QImage frame = window.grab().toImage();
        if (!frame.save(
                artifacts.filePath(QStringLiteral("editor-shadow-%1-%2.png").arg(name, stage))))
            return QColor();
        return frame.pixelColor(headerPixel);
    };
    setEditorShadowEnabled(*qApp, false);
    const QColor unshaded = record(QStringLiteral("without"));
    setEditorShadowEnabled(*qApp, true);
    const QColor before = record(QStringLiteral("before"));
    QVERIFY(before.isValid());
    QVERIFY(unshaded.red() > before.red());

    if (inserting)
        window.addUntitledDocument();
    else
        window.removeDocument(closingActive ? window.activeDocument() : first);
    auto* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QVERIFY(overlay && overlay->isVisible());
    auto* animation = overlay->findChild<QVariantAnimation*>();
    QVERIFY(animation);
    animation->pause();
    animation->setCurrentTime(animation->duration() / (closingActive ? 4 : 2));
    const QColor during = record(QStringLiteral("during"));
    QVERIFY(during.isValid());
    qInfo() << "EDITOR_SHADOW DPR" << dpr << name << "header dimming before and during"
            << unshaded.red() - before.red() << unshaded.red() - during.red();
    QCOMPARE(during, before);

    // При усиленной тени видно, что вырез переместился вместе с активной вкладкой.
    const qreal progress = overlay->property("transitionProgress").toReal();
    const int afterActiveX = tabs->tabDisplayRect(tabs->currentIndex()).center().x();
    const int beforeActiveX = beforeActive.center().x();
    const int movingActiveX = qRound(beforeActiveX + (afterActiveX - beforeActiveX) * progress);
    const int activeX =
        inserting
            ? (overlay->property("insertedRevealLeft").toInt() +
               overlay->property("insertedRevealRight").toInt()) /
                  2
            : tabs->mapTo(&window, QPoint(closingActive ? afterActiveX : movingActiveX, 0)).x();
    const int activeY = qCeil((editorTop - 6) * dpr);
    const QPoint activePixel(qRound(activeX * dpr), activeY);
    setEditorShadowWidth(*qApp, 12);
    setEditorShadowIntensity(*qApp, 80);
    const QImage withShadow = window.grab().toImage();
    setEditorShadowEnabled(*qApp, false);
    const QImage withoutShadow = window.grab().toImage();
    QCOMPARE(withShadow.pixelColor(activePixel), withoutShadow.pixelColor(activePixel));
    if (closingActive) {
        const int fadeX = tabs->mapTo(&window, beforeActive.topLeft()).x() +
                          qRound(beforeActive.width() * (1.0 - progress) / 2.0);
        const QPoint fadedPixel(qRound(fadeX * dpr), activeY);
        QCOMPARE(withShadow.pixelColor(fadedPixel), withoutShadow.pixelColor(fadedPixel));
    }

    setEditorShadowWidth(*qApp, 6);
    setEditorShadowIntensity(*qApp, 4);
    setEditorShadowEnabled(*qApp, true);
    animation->resume();
    animation->setCurrentTime(animation->duration());
    QTRY_VERIFY(!window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay")));
    QCOMPARE(record(QStringLiteral("after")), before);
}

void MainWindowTests::commandBarSettingAndTitleMenu() {
    using namespace notex::ui;
    const auto original = qApp->property(kMenuVisibilityProperty);
    const auto restore = qScopeGuard([&] { qApp->setProperty(kMenuVisibilityProperty, original); });
    resetMenuVisibility(*qApp);

    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.resize(900, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* bar = window.findChild<CommandBar*>();
    auto* arrow = window.findChild<QToolButton*>(QStringLiteral("tabMenuButton"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("titleCommandMenu"));
    QVERIFY(bar && arrow && menu);
    QVERIFY(bar->isVisible());

    MainWindow other;
    auto* otherBar = other.findChild<CommandBar*>();
    QVERIFY(otherBar && !otherBar->isHidden());
    window.showSettingsPage();
    auto* settings = window.settingsPage();
    auto* categories = settings->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    auto* toggle = settings->findChild<QCheckBox*>(QStringLiteral("settingsCommandBar"));
    QVERIFY(categories && toggle);
    categories->setCurrentRow(kAppearanceRow + 4);
    QTRY_VERIFY(toggle->isVisible());
    QVERIFY(toggle->isEnabled());
    QVERIFY(toggle->isChecked());
    QVERIFY(!toggle->accessibleDescription().isEmpty());

    toggle->click();
    QVERIFY(commandBarHidden(*qApp));
    QVERIFY(otherBar->isHidden());
    window.returnToEditor();
    QVERIFY(bar->isHidden());
    QVERIFY(arrow->isVisible());

    auto order = defaultMenuFunctionOrder(MenuSurface::CommandBar);
    order.swapItemsAt(0, 1);
    QVERIFY(setMenuFunctionOrder(*qApp, MenuSurface::CommandBar, order));
    setMenuFunctionVisible(*qApp, MenuSurface::CommandBar, QStringLiteral("findAction"), false);
    QTest::mouseClick(arrow, Qt::LeftButton);
    QTRY_VERIFY(menu->isVisible());
    QStringList menuOrder;
    for (auto* action : menu->actions()) {
        menuOrder.append(action->isSeparator() ? QString::fromLatin1(kMenuSeparatorId)
                                               : action->objectName());
    }
    order.insert(order.indexOf(QStringLiteral("openAction")) + 1,
                 QStringLiteral("recentDocumentsAction"));
    QCOMPARE(menuOrder, order);
    auto* copy = window.findChild<QAction*>(QStringLiteral("copyAction"));
    auto* find = window.findChild<QAction*>(QStringLiteral("findAction"));
    QVERIFY(copy && find);
    QVERIFY(!copy->isEnabled());
    QCOMPARE(menu->actions().at(order.indexOf(find->objectName())), find);
    QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(find).center());
    QTRY_VERIFY(window.findChild<FindReplaceDialog*>()->isVisible());
    QVERIFY(!menu->isVisible());

    editor->setFocus();
    arrow->setFocus(Qt::TabFocusReason);
    QTest::keyClick(arrow, Qt::Key_Space);
    QTRY_VERIFY(menu->isVisible());
    auto* first = menu->actions().constFirst();
    auto* last = menu->actions().constLast();
    QCOMPARE(menu->actionGeometry(first).left(), menu->actionGeometry(last).left());
    QTest::keyClick(menu, Qt::Key_End);
    QCOMPARE(menu->activeAction(), last);
    QVERIFY(menu->rect().contains(menu->actionGeometry(last)));
    QTest::keyClick(menu, Qt::Key_Escape);
    QVERIFY(!menu->isVisible());

    window.showSettingsPage();
    toggle = window.settingsPage()->findChild<QCheckBox*>(QStringLiteral("settingsCommandBar"));
    QVERIFY(toggle && !toggle->isChecked());
    auto* visibility = window.settingsPage()->findChild<QPushButton*>(
        QStringLiteral("settingsMenuVisibilityButton"));
    QVERIFY(visibility);
    visibility->click();
    auto* hide =
        window.settingsPage()->findChild<QCheckBox*>(QStringLiteral("hideCommandBarCheckBox"));
    QVERIFY(hide && hide->isChecked());
    hide->click();
    window.settingsPage()->returnToCategory();
    QTRY_VERIFY(toggle->isChecked());
    QVERIFY(!otherBar->isHidden());
    window.returnToEditor();
    QTRY_VERIFY(bar->isVisible());
    QVERIFY(!bar->actions().contains(find));
}

void MainWindowTests::menuOrderCanBeChangedAndRejectsEdgeSeparators() {
    using namespace notex::ui;
    const auto original = qApp->property(kMenuVisibilityProperty);
    const auto restore = qScopeGuard([&] { qApp->setProperty(kMenuVisibilityProperty, original); });
    resetMenuVisibility(*qApp);
    QCOMPARE(defaultMenuFunctionOrder(MenuSurface::EditorContextMenu),
             QStringList({"undoAction", "separator", "cutAction", "copyAction", "pasteAction",
                          "deleteAction", "separator", "selectAllAction", "rightToLeftAction"}));
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.resize(1000, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    settings->findChild<QPushButton*>(QStringLiteral("settingsMenuVisibilityButton"))->click();
    QCoreApplication::processEvents();
    auto* dialog = settings->findChild<QWidget*>(QStringLiteral("menuVisibilityDialog"));
    QVERIFY(dialog);
    const auto actualOrder = [](CommandBar* bar) {
        QStringList order;
        for (auto* action : bar->actions()) {
            if (action->isSeparator()) {
                order.append(QString::fromLatin1(kMenuSeparatorId));
            } else if (!action->property("notexCommandButtonName").toString().isEmpty()) {
                order.append(action->objectName());
            }
        }
        return order;
    };
    auto* list = dialog->findChild<QListWidget*>(QStringLiteral("commandBarOrderList"));
    auto* up = dialog->findChild<QPushButton*>(QStringLiteral("commandBarMoveUpButton"));
    auto* down = dialog->findChild<QPushButton*>(QStringLiteral("commandBarMoveDownButton"));
    auto* reset = dialog->findChild<QPushButton*>(QStringLiteral("commandBarResetOrderButton"));
    QVERIFY(list && up && down && reset);
    list->setCurrentRow(3);
    up->click();
    QCoreApplication::processEvents();
    auto expected = defaultMenuFunctionOrder(MenuSurface::CommandBar);
    expected.swapItemsAt(2, 3);
    QCOMPARE(menuFunctionOrder(*qApp, MenuSurface::CommandBar), expected);
    QCOMPARE(actualOrder(window.findChild<CommandBar*>()), expected);
    QCOMPARE(menuFunctionOrder(*qApp, MenuSurface::EditorContextMenu),
             defaultMenuFunctionOrder(MenuSurface::EditorContextMenu));
    list->setCurrentRow(static_cast<int>(expected.indexOf(kMenuSeparatorId)));
    while (list->currentRow() > 1) {
        QVERIFY(up->isEnabled());
        const int previous = list->currentRow();
        up->click();
        QCoreApplication::processEvents();
        QCOMPARE(list->currentRow(), previous - 1);
    }
    QCOMPARE(list->currentRow(), 1);
    QVERIFY(!up->isEnabled());
    auto invalid = menuFunctionOrder(*qApp, MenuSurface::CommandBar);
    invalid.swapItemsAt(0, 1);
    const auto before = qApp->property(kMenuVisibilityProperty);
    QVERIFY(!setMenuFunctionOrder(*qApp, MenuSurface::CommandBar, invalid));
    QCOMPARE(qApp->property(kMenuVisibilityProperty), before);
    list->setCurrentRow(static_cast<int>(expected.lastIndexOf(kMenuSeparatorId)));
    QVERIFY(list->currentItem()->data(Qt::UserRole).toString() == kMenuSeparatorId);
    for (int i = 0; i < 2; ++i) {
        QVERIFY(down->isEnabled());
        down->click();
        QCoreApplication::processEvents();
    }
    QCOMPARE(list->currentRow(), list->count() - 2);
    QVERIFY(!down->isEnabled());
    MainWindow future;
    QCOMPARE(actualOrder(future.findChild<CommandBar*>()),
             menuFunctionOrder(*qApp, MenuSurface::CommandBar));
    reset->click();
    QCoreApplication::processEvents();
    QCOMPARE(actualOrder(window.findChild<CommandBar*>()),
             defaultMenuFunctionOrder(MenuSurface::CommandBar));
    const QStringList oldContextOrder{"selectAllAction", "separator", "copyAction",  "cutAction",
                                      "deleteAction",    "separator", "pasteAction", "undoAction"};
    const auto contextOrder = oldContextOrder + QStringList{QStringLiteral("rightToLeftAction")};
    auto menuValues = menuVisibilityValues(*qApp);
    auto oldOrders = menuValues.value(QStringLiteral("order")).toMap();
    auto oldCommands = defaultMenuFunctionOrder(MenuSurface::CommandBar);
    oldCommands.removeAll(QStringLiteral("saveAllAction"));
    oldCommands.removeAll(QStringLiteral("printAction"));
    oldCommands.removeAll(QStringLiteral("printAllAction"));
    oldCommands.swapItemsAt(2, 3);
    oldOrders.insert(menuSurfaceId(MenuSurface::CommandBar), oldCommands);
    oldOrders.insert(menuSurfaceId(MenuSurface::EditorContextMenu), oldContextOrder);
    menuValues.insert(QStringLiteral("order"), oldOrders);
    QVERIFY(validMenuVisibilityValues(menuValues));
    qApp->setProperty(kMenuVisibilityProperty, menuValues);
    auto upgradedCommands = oldCommands;
    upgradedCommands.insert(3, QStringLiteral("saveAllAction"));
    const auto printIndex = upgradedCommands.indexOf(QStringLiteral("saveAsAction")) + 1;
    upgradedCommands.insert(printIndex, QStringLiteral("printAction"));
    upgradedCommands.insert(printIndex + 1, QStringLiteral("printAllAction"));
    QCOMPARE(menuFunctionOrder(*qApp, MenuSurface::CommandBar), upgradedCommands);
    QCOMPARE(menuFunctionOrder(*qApp, MenuSurface::EditorContextMenu), contextOrder);
    QVERIFY(setMenuFunctionOrder(*qApp, MenuSurface::EditorContextMenu, contextOrder));
    dialog->findChild<QTabWidget*>()->setCurrentIndex(1);
    auto* contextList =
        dialog->findChild<QListWidget*>(QStringLiteral("editorContextMenuOrderList"));
    auto* contextUp =
        dialog->findChild<QPushButton*>(QStringLiteral("editorContextMenuMoveUpButton"));
    auto* contextDown =
        dialog->findChild<QPushButton*>(QStringLiteral("editorContextMenuMoveDownButton"));
    QVERIFY(contextList && contextUp && contextDown);
    contextList->setCurrentRow(1);
    QVERIFY(!contextUp->isEnabled());
    contextList->setCurrentRow(6);
    contextUp->click();
    QCoreApplication::processEvents();
    auto movedContext = contextOrder;
    movedContext.swapItemsAt(5, 6);
    QCOMPARE(menuFunctionOrder(*qApp, MenuSurface::EditorContextMenu), movedContext);
    contextList->setCurrentRow(8);
    QVERIFY(!contextDown->isEnabled());
    QCoreApplication::processEvents();
    QVERIFY(dialog->grab().save(
        QDir(testArtifactDirectory()).filePath(QStringLiteral("menu-order-settings.png"))));
    dialog->hide();
    bool inspected = false;
    QTimer::singleShot(50, &window, [&] {
        auto* menu = window.findChild<QMenu*>(QStringLiteral("editorContextMenu"));
        const auto close = qScopeGuard([&] {
            if (menu)
                menu->close();
        });
        QVERIFY(menu && menu->isVisible());
        inspected = true;
        QStringList order;
        for (auto* action : menu->actions()) {
            order.append(action->isSeparator() ? QStringLiteral("separator")
                                               : action->objectName());
        }
        QCOMPARE(order, movedContext);
        QVERIFY(menu->grab().save(
            QDir(testArtifactDirectory()).filePath(QStringLiteral("editor-menu-reordered.png"))));
    });
    QVERIFY(QMetaObject::invokeMethod(editor, "customContextMenuRequested", Qt::DirectConnection,
                                      Q_ARG(QPoint, QPoint(20, 20))));
    QVERIFY(inspected);
    dialog->findChild<QPushButton*>(QStringLiteral("editorContextMenuResetOrderButton"))->click();
    QCoreApplication::processEvents();
    QCOMPARE(menuFunctionOrder(*qApp, MenuSurface::EditorContextMenu),
             defaultMenuFunctionOrder(MenuSurface::EditorContextMenu));
}

void MainWindowTests::inactiveContextMenuFontRendersForAllMenuRoles() {
    using namespace notex::ui;
    installContextMenuStyle(*qApp);
    const auto originalFont = qApp->property("notexInactiveContextMenuFont");
    const auto originalColor = qApp->property("notexInactiveContextMenuTextColor");
    const auto activeFont = contextMenuFont(*qApp);
    const auto restore = qScopeGuard([&] {
        qApp->setProperty("notexInactiveContextMenuFont", originalFont);
        qApp->setProperty("notexInactiveContextMenuTextColor", originalColor);
        setContextMenuFont(*qApp, activeFont);
    });
    QCOMPARE(inactiveContextMenuFont(*qApp), activeFont);
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    auto* button =
        settings->findChild<QPushButton*>(QStringLiteral("settingsInactiveContextMenuFontButton"));
    QVERIFY(button);
    bool dialogSeen = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
        QVERIFY(dialog);
        dialogSeen = true;
        QFont changed = activeFont;
        changed.setPixelSize(28);
        dialog->setCurrentFont(changed);
        notex::test::closeSettingsEditor(dialog);
    });
    button->click();
    QCoreApplication::processEvents();
    QVERIFY(dialogSeen);
    QCOMPARE(inactiveContextMenuFont(*qApp), activeFont);
    const QColor inactiveColor(QStringLiteral("#6f3bb4"));
    dialogSeen = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
        QVERIFY(dialog);
        dialogSeen = true;
        QFont changed(QStringLiteral("Arial"));
        changed.setPixelSize(28);
        changed.setBold(true);
        changed.setItalic(true);
        dialog->setCurrentFont(changed);
        dialog->setCurrentColor(inactiveColor);
        notex::test::applySettingsEditor(dialog);
    });
    button->click();
    QCoreApplication::processEvents();
    QVERIFY(dialogSeen);
    QCOMPARE(inactiveContextMenuFont(*qApp).pixelSize(), 28);
    QVERIFY(inactiveContextMenuFont(*qApp).bold());
    QVERIFY(inactiveContextMenuFont(*qApp).italic());
    QCOMPARE(inactiveContextMenuTextColor(*qApp), inactiveColor);
    QCOMPARE(contextMenuFont(*qApp), activeFont);
    const QString longText = QStringLiteral("Проверить длинную строку с нижними выносами");
    // Девять меню NoteX и обычное меню Qt используют один путь отрисовки отключённых пунктов.
    for (const int pixels : {16, 28}) {
        QFont disabledFont(QStringLiteral("Arial"));
        disabledFont.setPixelSize(pixels);
        disabledFont.setBold(pixels == 28);
        disabledFont.setItalic(pixels == 28);
        disabledFont.setHintingPreference(QFont::PreferNoHinting);
        disabledFont = toLogicalPixelFont(disabledFont);
        setInactiveContextMenuFont(*qApp, disabledFont);
        for (int roleIndex = 0; roleIndex < 10; ++roleIndex) {
            QMenu menu(&window);
            const auto role = roleIndex < 9
                                  ? static_cast<CornerRadiusRole>(
                                        static_cast<int>(CornerRadiusRole::TabListMenu) + roleIndex)
                                  : CornerRadiusRole::EditorContextMenu;
            if (roleIndex < 9) {
                const auto itemRole = static_cast<CornerRadiusRole>(
                    static_cast<int>(CornerRadiusRole::TabListMenuItem) + roleIndex);
                setContextMenuCornerRadiusRoles(menu, role, itemRole);
                if (role == CornerRadiusRole::TabContextMenu ||
                    role >= CornerRadiusRole::FilePathMenu) {
                    menu.setProperty("notexSymmetricTextMargins", true);
                }
            }
            const bool symmetric = menu.property("notexSymmetricTextMargins").toBool();
            const QIcon icon =
                symmetric ? QIcon() : QIcon(QStringLiteral(":/icons/light/copy.svg"));
            auto* enabled = menu.addAction(icon, QStringLiteral("Активная команда"));
            auto* shortDisabled = menu.addAction(icon, QStringLiteral("ШРИФТ"));
            shortDisabled->setEnabled(false);
            shortDisabled->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+G")));
            auto* longDisabled = menu.addAction(icon, longText);
            longDisabled->setEnabled(false);
            menu.popup(window.mapToGlobal(QPoint(20, 100)));
            QTRY_VERIFY(menu.isVisible());
            QCoreApplication::processEvents();
            QCOMPARE(menu.property("notexMenuVisualFont").value<QFont>(), activeFont);
            QCOMPARE(menu.property("notexMenuInactiveVisualFont").value<QFont>(),
                     inactiveContextMenuFont(*qApp));
            QCOMPARE(menu.palette().color(QPalette::Disabled, QPalette::ButtonText), inactiveColor);
            const auto image = menu.grab().toImage();
            const qreal dpr = image.devicePixelRatio();
            const auto textImage = [&](QAction* action, const QFont& font) {
                const QRect row = menu.actionGeometry(action);
                const int width = qCeil(QFontMetricsF(font).horizontalAdvance(action->text())) + 6;
                const int textInset = symmetric ? 15 : 46;
                return image.copy(QRect(qRound((row.left() + textInset) * dpr),
                                        qRound(row.top() * dpr), qRound(width * dpr),
                                        qRound(row.height() * dpr)));
            };
            const auto background = contextMenuAppearance(*qApp, role).background;
            const auto inactiveText = textImage(longDisabled, disabledFont);
            const auto ink = contrastingPixelBounds(inactiveText, background);
            QVERIFY(ink.isValid());
            QImage reference(QSize(qCeil(1400 * dpr), qCeil(90 * dpr)), QImage::Format_RGB32);
            reference.setDevicePixelRatio(dpr);
            reference.fill(background);
            {
                QPainter painter(&reference);
                painter.setFont(disabledFont);
                painter.setPen(inactiveColor);
                painter.drawText(QPointF(8, 50), longText);
            }
            const auto completeInk = contrastingPixelBounds(reference, background);
            QVERIFY2(qAbs(ink.height() - completeInk.height()) <= 1,
                     qPrintable(QStringLiteral("Текст пункта %1 обрезан по высоте: %2 вместо %3 px")
                                    .arg(roleIndex)
                                    .arg(ink.height())
                                    .arg(completeInk.height())));
            QVERIFY2(qAbs(ink.width() - completeInk.width()) <= 2,
                     qPrintable(QStringLiteral("Пункт меню %1 обрезан: %2 вместо %3 px")
                                    .arg(roleIndex)
                                    .arg(ink.width())
                                    .arg(completeInk.width())));
            const auto activeInk =
                contrastingPixelBounds(textImage(enabled, activeFont), background);
            if (roleIndex == 0) {
                const auto shortText = textImage(shortDisabled, disabledFont);
                const int firstLetterWidth =
                    qCeil(QFontMetricsF(disabledFont).horizontalAdvance(QStringLiteral("Ш")) * dpr);
                const auto caps = contrastingPixelBounds(
                    shortText.copy(0, 0, firstLetterWidth, shortText.height()), background);
                qInfo("Inactive menu capitals at %d px: top %d, bottom %d physical px", pixels,
                      caps.top(), shortText.height() - caps.bottom() - 1);
            }
            QVERIFY(activeInk.height() < ink.height());
            int coloredPixels = 0;
            for (int y = 0; y < inactiveText.height(); ++y) {
                for (int x = 0; x < inactiveText.width(); ++x) {
                    coloredPixels += inactiveText.pixelColor(x, y) == inactiveColor;
                }
            }
            QVERIFY(coloredPixels > 0);
            QVERIFY(image.save(QDir(testArtifactDirectory())
                                   .filePath(QStringLiteral("inactive-menu-font-%1-%2.png")
                                                 .arg(roleIndex)
                                                 .arg(pixels))));
            menu.hide();
        }
    }
    QCOMPARE(contextMenuFont(*qApp), activeFont);
}

void MainWindowTests::commandOverflowAppearanceAndMenuMatchEditor() {
    using namespace notex::ui;
    const QColor oldHighlight =
        appearanceColor(*qApp, AppearanceColorRole::CommandOverflowHighlight);
    const QColor oldArrow = appearanceColor(*qApp, AppearanceColorRole::CommandOverflowArrow);
    const qreal oldRadius = cornerRadius(*qApp, CornerRadiusRole::CommandOverflowButtonHighlight);
    const auto restore = qScopeGuard([=] {
        setAppearanceColor(*qApp, AppearanceColorRole::CommandOverflowHighlight, oldHighlight);
        setAppearanceColor(*qApp, AppearanceColorRole::CommandOverflowArrow, oldArrow);
        setCornerRadius(*qApp, CornerRadiusRole::CommandOverflowButtonHighlight, oldRadius);
    });
    MainWindow window;
    window.addUntitledDocument();
    window.resize(420, 500);
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* bar = window.findChild<CommandBar*>();
    QVERIFY(bar);
    auto* extension = bar->findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"));
    QVERIFY(extension);
    QTRY_VERIFY(extension->isVisible());
    const QPoint oldCursor = QCursor::pos();
    const auto restoreCursor = qScopeGuard([oldCursor] { QCursor::setPos(oldCursor); });
    // QWindow отправляет событие Qt напрямую; QWidget при MouseMove только двигает
    // системный курсор, что не гарантирует доставку наведения при QT_SCALE_FACTOR.
    QTest::mouseMove(window.windowHandle(), extension->mapTo(&window, extension->rect().center()));
    QTRY_VERIFY(extension->property("notexDelayedHover").toBool());
    const QColor highlight(160, 40, 40);
    const QColor arrow(0, 0, 255);
    setAppearanceColor(*qApp, AppearanceColorRole::CommandOverflowHighlight, highlight);
    setAppearanceColor(*qApp, AppearanceColorRole::CommandOverflowArrow, arrow);
    setCornerRadius(*qApp, CornerRadiusRole::CommandOverflowButtonHighlight, 0.0);
    const QImage barImage = bar->grab().toImage();
    const qreal dpr = barImage.devicePixelRatio();
    const int y = qRound(bar->height() / 2.0 * dpr);
    int lastHighlightedPixel = -1;
    for (int x = barImage.width() - 1; x >= 0; --x) {
        if (barImage.pixelColor(x, y) == highlight) {
            lastHighlightedPixel = x;
            break;
        }
    }
    QVERIFY(lastHighlightedPixel >= 0);
    // Независимое ожидание по готовому растру: между выделением и краем ровно 5 logical px.
    QCOMPARE(barImage.width() - lastHighlightedPixel - 1, qCeil(5 * dpr));
    QVERIFY(barImage.save(QDir(notex::test::testArtifactDirectory())
                              .filePath(QStringLiteral("command-overflow-gap-%1.png").arg(dpr))));
    const QImage square = extension->grab().toImage();
    const QPoint corner(qRound(2 * dpr), qRound(2 * dpr));
    QCOMPARE(square.pixelColor(corner), highlight);
    int bluePixels = 0;
    for (int py = 0; py < square.height(); ++py) {
        for (int px = 0; px < square.width(); ++px) {
            const QColor color = square.pixelColor(px, py);
            bluePixels += color.blue() > 230 && color.red() < 30 && color.green() < 30;
        }
    }
    QVERIFY(bluePixels >= 4);
    setCornerRadius(*qApp, CornerRadiusRole::CommandOverflowButtonHighlight, 12.0);
    QCOMPARE(extension->property("notexPointerHighlightRadius").toReal(), 12.0);
    const QImage rounded = extension->grab().toImage();
    QCOMPARE(rounded.pixelColor(corner),
             appearanceColor(*qApp, AppearanceColorRole::CommandBarBackground));
    QVERIFY(extension->styleSheet().isEmpty());
    QCursor::setPos(window.mapToGlobal(QPoint(20, window.height() - 25)));
    QToolTip::hideText();
    QMenu* menu = extension->menu();
    QVERIFY(menu);
    QVERIFY(!menu->actions().isEmpty());
    QMenu reference(&window);
    setContextMenuCornerRadiusRoles(reference, CornerRadiusRole::EditorContextMenu,
                                    CornerRadiusRole::EditorContextMenuItem);
    for (QAction* action : menu->actions()) {
        reference.addAction(action);
    }
    const QPoint popupPoint = window.mapToGlobal(QPoint(20, 130));
    const auto capture = [&](QMenu& target) {
        target.popup(popupPoint);
        QCoreApplication::processEvents();
        target.setActiveAction(nullptr);
        const QImage image = target.grab().toImage();
        target.hide();
        return image;
    };
    const QImage actual = capture(*menu);
    // Сравниваем оформление при одинаковой ширине: меню скрытых команд дополнительно
    // расширяется, чтобы полностью вместить подписи и значки.
    reference.setMinimumWidth(menu->width());
    const QImage expected = capture(reference);
    QCOMPARE(actual, expected);
    for (QAction* action : menu->actions()) {
        QCOMPARE(menu->actionGeometry(action), reference.actionGeometry(action));
    }
    QVERIFY(actual.save(QDir(notex::test::testArtifactDirectory())
                            .filePath(QStringLiteral("command-overflow-menu-%1.png").arg(dpr))));
    QVERIFY(expected.save(
        QDir(notex::test::testArtifactDirectory())
            .filePath(QStringLiteral("command-overflow-editor-reference-%1.png").arg(dpr))));
}

void MainWindowTests::commandOverflowShowsCompleteLabels() {
    using namespace notex::ui;
    MainWindow window;
    const QFont oldFont = contextMenuFont(*qApp);
    const auto restore = qScopeGuard([oldFont] { setContextMenuFont(*qApp, oldFont); });
    window.addUntitledDocument();
    window.resize(420, 500);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* bar = window.findChild<CommandBar*>();
    auto* extension = bar->findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"));
    QVERIFY(extension && extension->menu());
    QTRY_VERIFY(extension->isVisible());
    QMenu* menu = extension->menu();
    const QPoint popupPoint = window.mapToGlobal(QPoint(20, 130));
    for (const int pixelSize : {14, 18}) {
        QFont font = oldFont;
        font.setPixelSize(pixelSize);
        setContextMenuFont(*qApp, font);
        menu->popup(popupPoint);
        QCoreApplication::processEvents();
        menu->setActiveAction(nullptr);
        const QImage actual = menu->grab().toImage();
        menu->hide();
        QMenu reference(&window);
        setContextMenuCornerRadiusRoles(reference, CornerRadiusRole::CommandOverflowMenu,
                                        CornerRadiusRole::CommandOverflowMenuItem);
        for (QAction* action : menu->actions()) {
            reference.addAction(action);
        }
        // Широкий образец гарантирует полный текст независимо от расчёта минимальной ширины.
        reference.setMinimumWidth(800);
        reference.popup(popupPoint);
        QCoreApplication::processEvents();
        reference.setActiveAction(nullptr);
        const QImage expected = reference.grab().toImage();
        reference.hide();
        const qreal dpr = actual.devicePixelRatio();
        const QFontMetricsF metrics(menu->property("notexMenuVisualFont").value<QFont>());
        for (QAction* action : menu->actions()) {
            if (action->isSeparator()) {
                continue;
            }
            const QRect row = menu->actionGeometry(action);
            // Утверждённый макет: 15 px слева, значок 18 px, затем 13 px до текста.
            const int textLeft = row.left() + 15 + 18 + 13;
            const int textWidth = qCeil(metrics.horizontalAdvance(action->text())) + 2;
            const QRect textPixels(qRound(textLeft * dpr), qRound(row.top() * dpr),
                                   qCeil(textWidth * dpr), qRound(row.height() * dpr));
            QCOMPARE(actual.copy(textPixels), expected.copy(textPixels));
        }
        QVERIFY(actual.save(
            QDir(notex::test::testArtifactDirectory())
                .filePath(
                    QStringLiteral("overflow-full-labels-%1-%2.png").arg(pixelSize).arg(dpr))));
    }
}

void MainWindowTests::highlightedAreasDefinePointerInteraction() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    window.addUntitledDocument();
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::qWait(250);

    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* tabMenuButton = window.findChild<QToolButton*>(QStringLiteral("tabMenuButton"));
    auto* tabMenu = window.findChild<QMenu*>(QStringLiteral("titleCommandMenu"));
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    auto* commandButton = window.findChild<QToolButton*>(QStringLiteral("newCommandButton"));
    auto* newAction = window.findChild<QAction*>(QStringLiteral("newAction"));
    auto* minimizeButton = window.findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    auto* zoomLabel = window.findChild<QLabel*>(QStringLiteral("zoomLabel"));
    auto* zoomMenu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    QVERIFY(titleBar != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(tabMenuButton != nullptr);
    QVERIFY(tabMenu != nullptr);
    QVERIFY(newTabButton != nullptr);
    QVERIFY(commandButton != nullptr);
    QVERIFY(newAction != nullptr);
    QVERIFY(minimizeButton != nullptr);
    QVERIFY(zoomLabel != nullptr);
    QVERIFY(zoomMenu != nullptr);

    QSignalSpy commandTriggers(newAction, &QAction::triggered);
    const QPoint roundedCorner(1, 1);
    QEnterEvent commandCornerEnter(roundedCorner, roundedCorner,
                                   commandButton->mapToGlobal(roundedCorner));
    QApplication::sendEvent(commandButton, &commandCornerEnter);
    QTest::qWait(commandButton->property("notexHoverDelayMs").toInt() + 10);
    QVERIFY(!commandButton->property("notexDelayedHover").toBool());
    const QPoint commandCenter = commandButton->rect().center();
    QEnterEvent commandCenterEnter(commandCenter, commandCenter,
                                   commandButton->mapToGlobal(commandCenter));
    QApplication::sendEvent(commandButton, &commandCenterEnter);
    QTRY_VERIFY(commandButton->property("notexDelayedHover").toBool());
    QEvent commandLeave(QEvent::Leave);
    QApplication::sendEvent(commandButton, &commandLeave);
    QTRY_VERIFY(!commandButton->property("notexDelayedHover").toBool());

    QTest::mouseClick(commandButton, Qt::LeftButton, Qt::NoModifier, roundedCorner);
    QCOMPARE(commandTriggers.count(), 0);
    QVERIFY(!commandButton->property("notexDelayedHover").toBool());
    QTest::mouseClick(commandButton, Qt::LeftButton, Qt::NoModifier, commandCenter);
    QCOMPARE(commandTriggers.count(), 1);
    QTest::mousePress(commandButton, Qt::LeftButton, Qt::NoModifier, commandCenter);
    QTest::mouseMove(commandButton, roundedCorner);
    QTest::mouseRelease(commandButton, Qt::LeftButton, Qt::NoModifier, roundedCorner);
    QCOMPARE(commandTriggers.count(), 1);
    QVERIFY(QWidget::mouseGrabber() != commandButton);
    QTest::mouseClick(commandButton, Qt::LeftButton, Qt::NoModifier, commandCenter);
    QCOMPARE(commandTriggers.count(), 2);

    QSignalSpy newTabRequests(titleBar, &notex::ui::TitleBar::newTabRequested);
    QTest::mouseClick(newTabButton, Qt::LeftButton, Qt::NoModifier, roundedCorner);
    QCOMPARE(newTabRequests.count(), 0);
    QTest::mouseClick(newTabButton, Qt::LeftButton, Qt::NoModifier, newTabButton->rect().center());
    QCOMPARE(newTabRequests.count(), 1);

    QTest::mouseClick(tabMenuButton, Qt::LeftButton, Qt::NoModifier, roundedCorner);
    QVERIFY(!tabMenu->isVisible());
    QTest::mouseClick(tabMenuButton, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, tabMenuButton->height() / 2));
    QTRY_VERIFY(tabMenu->isVisible());
    tabMenu->hide();

    tabBar->setCurrentIndex(0);
    const QRect secondTab = tabBar->tabRect(1);
    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier,
                      QPoint(secondTab.center().x(), secondTab.top() + 1));
    QCOMPARE(tabBar->currentIndex(), 0);
    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, secondTab.center());
    QCOMPARE(tabBar->currentIndex(), 1);

    QWidget* closeButton = tabBar->tabButton(1, QTabBar::RightSide);
    QVERIFY(closeButton != nullptr);
    QSignalSpy closeRequests(tabBar, &QTabBar::tabCloseRequested);
    QTest::mouseClick(closeButton, Qt::LeftButton, Qt::NoModifier, roundedCorner);
    QCOMPARE(closeRequests.count(), 0);
    QTest::mouseClick(closeButton, Qt::LeftButton, Qt::NoModifier, closeButton->rect().center());
    QCOMPARE(closeRequests.count(), 1);

    QTest::mouseClick(zoomLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(zoomLabel->rect().center().x(), 0));
    QVERIFY(!zoomMenu->isVisible());
    QTest::mouseClick(zoomLabel, Qt::LeftButton, Qt::NoModifier, zoomLabel->rect().center());
    QTRY_VERIFY(zoomMenu->isVisible());
    zoomMenu->hide();

    QVERIFY(!notex::ui::pointerHighlightContains(minimizeButton,
                                                 QPointF(0, minimizeButton->height() / 2.0)));
    QVERIFY(notex::ui::pointerHighlightContains(minimizeButton,
                                                QPointF(minimizeButton->rect().center())));
#ifdef Q_OS_WIN
    QCOMPARE(
        nativeHitTest(window, minimizeButton->mapToGlobal(QPoint(0, minimizeButton->height() / 2))),
        LRESULT(HTCLIENT));
    QCOMPARE(nativeHitTest(window, minimizeButton->mapToGlobal(minimizeButton->rect().center())),
             LRESULT(HTCLIENT));
#endif
}

void MainWindowTests::toolTipsUseRoundedShadowDesign() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const QString text = QString::fromUtf8("Дополнительные команды появятся позже");
    QToolTip::showText(window.mapToGlobal(QPoint(120, 80)), text, &window, {}, 5000);
    QTRY_VERIFY(QToolTip::isVisible());

    const auto visibleToolTip = []() -> QWidget* {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (widget->windowType() == Qt::ToolTip && widget->isVisible()) {
                return widget;
            }
        }
        return nullptr;
    };
    QTRY_VERIFY(visibleToolTip() != nullptr);
    QWidget* toolTip = visibleToolTip();
    QVERIFY(toolTip != nullptr);
    toolTip->ensurePolished();

    const QFont font = toolTip->font();
    QCOMPARE(font, notex::ui::defaultSegoeFont(14));
    QCOMPARE(toolTip->font().pointSizeF(), -1.0);
    QVERIFY(usesGrayscaleTextAntialiasing(toolTip->font()));
    QCOMPARE(toolTip->palette().color(QPalette::ToolTipText), QColor(QStringLiteral("#0a0a0a")));
    QVERIFY(toolTip->property("notexToolTipStyled").toBool());
    QCOMPARE(toolTip->property("notexToolTipBackgroundColor").value<QColor>(),
             QColor(QStringLiteral("#f5f5f5")));
    QCOMPARE(toolTip->property("notexToolTipBorderColor").value<QColor>(),
             QColor(QStringLiteral("#e4e4e4")));
    QVERIFY(!toolTip->property("notexToolTipBorderEnabled").toBool());
    QCOMPARE(toolTip->property("notexToolTipShadowIntensity").toInt(), 20);
    QCOMPARE(toolTip->property("notexToolTipShadowExtent").toInt(), 5);
    QCOMPARE(toolTip->property("notexToolTipContentPadding").toInt(), 6);
    QCOMPARE(toolTip->property("notexToolTipCornerRadius").toDouble(), 9.0);
    QVERIFY(toolTip->windowFlags().testFlag(Qt::FramelessWindowHint));
    QVERIFY(toolTip->windowFlags().testFlag(Qt::NoDropShadowWindowHint));
    QVERIFY(toolTip->testAttribute(Qt::WA_TranslucentBackground));

    const int shadowExtent = toolTip->property("notexToolTipShadowExtent").toInt();
    const int contentPadding = toolTip->property("notexToolTipContentPadding").toInt();
    const int requiredMargin = shadowExtent + contentPadding;
    QVERIFY(toolTip->width() >=
            toolTip->fontMetrics().horizontalAdvance(text) + requiredMargin * 2);
    QVERIFY(toolTip->height() >= toolTip->fontMetrics().height() + requiredMargin * 2);

    const QImage image = toolTip->grab().toImage();
    QVERIFY(!image.isNull());
    QVERIFY(image.pixelColor(0, 0).alpha() < 32);
    const qreal imageScale = image.devicePixelRatio();
    const int shadowSampleOffset = qRound(shadowExtent * imageScale / 2.0);
    const QList<QPoint> shadowPoints{
        QPoint(image.width() / 2, shadowSampleOffset),
        QPoint(image.width() / 2, image.height() - 1 - shadowSampleOffset),
        QPoint(shadowSampleOffset, image.height() / 2),
        QPoint(image.width() - 1 - shadowSampleOffset, image.height() / 2),
    };
    for (const QPoint& point : shadowPoints) {
        const int alpha = image.pixelColor(point).alpha();
        QVERIFY2(alpha > 0 && alpha < 96,
                 qPrintable(QStringLiteral("Тень в точке %1,%2 имеет alpha=%3")
                                .arg(point.x())
                                .arg(point.y())
                                .arg(alpha)));
    }
    QCOMPARE(image.pixelColor(image.width() / 2, qRound((shadowExtent + 2) * imageScale)),
             QColor(QStringLiteral("#f5f5f5")));
    QVERIFY(image.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("tool-tip-defaults.png"))));

    QToolTip::hideText();
    QTRY_VERIFY(!QToolTip::isVisible());
}

void MainWindowTests::toolTipAppearanceControlsAndPreview() {
    using namespace notex::ui;
    MainWindow window;
    window.addUntitledDocument();
    const auto original = toolTipAppearance(*qApp);
    const auto notifications = notificationAppearanceValues(notificationAppearance(*qApp));
    const QFont font = toolTipFont(*qApp);
    const QColor textColor = toolTipTextColor(*qApp);
    const auto restore = qScopeGuard([&] {
        QToolTip::hideText();
        setToolTipAppearance(*qApp, original);
        setToolTipFont(*qApp, font);
        setToolTipTextColor(*qApp, textColor);
    });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    notex::test::showEmbeddedSettingsPage(settings);
    QVERIFY(QTest::qWaitForWindowExposed(settings));
    auto* open =
        settings->findChild<QPushButton*>(QStringLiteral("settingsToolTipAppearanceButton"));
    QVERIFY(open);
    bool inspected = false;
    QTimer::singleShot(0, settings, [&] {
        auto* dialog = settings->findChild<QWidget*>(QStringLiteral("toolTipAppearanceDialog"));
        const auto close = qScopeGuard([&] {
            if (dialog) {
                notex::test::closeSettingsEditor(dialog);
            }
        });
        QVERIFY(dialog);
        QVERIFY(QTest::qWaitForWindowExposed(dialog));
        QCOMPARE(dialog->windowTitle(), QStringLiteral("Всплывающие подсказки"));
        const auto spin = [&](const char* id, int value) {
            auto* field = dialog->findChild<QSpinBox*>(QString::fromLatin1(id));
            QVERIFY(field);
            field->setValue(value);
        };
        spin("toolTipPanelBorderWidthSpinBox", 3);
        spin("toolTipPanelShadowWidthSpinBox", 12);
        spin("toolTipPanelShadowIntensitySpinBox", 65);
        auto* radius =
            dialog->findChild<QDoubleSpinBox*>(QStringLiteral("toolTipPanelRadiusSpinBox"));
        QVERIFY(radius);
        radius->setValue(4.5);
        for (const char* id :
             {"toolTipPanelBorderEnabledCheckBox", "toolTipPanelShadowEnabledCheckBox"}) {
            auto* field = dialog->findChild<QCheckBox*>(QString::fromLatin1(id));
            QVERIFY(field);
            field->setChecked(false);
            field->setChecked(true);
        }
        for (const auto& selection :
             {std::pair{"Background", QColor("#e0f0ff")}, std::pair{"Border", QColor("#2468ab")},
              std::pair{"Shadow", QColor("#503090")}}) {
            auto* button = dialog->findChild<QPushButton*>(
                QStringLiteral("toolTipPanel%1ColorButton").arg(selection.first));
            QVERIFY(button);
            QTimer::singleShot(0, dialog, [&] {
                auto* picker = notex::test::activeSettingsEditor<notex::ui::SettingsColorEditor>();
                QVERIFY(picker);
                picker->setCurrentColor(selection.second);
                notex::test::applySettingsEditor(picker, true);
            });
            QVERIFY(notex::test::openAdvancedSettingsColor(button));
            QCoreApplication::processEvents();
        }
        QTimer::singleShot(0, dialog, [&] {
            auto* picker = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
            QVERIFY(picker);
            auto selected = picker->currentFont();
            selected.setPixelSize(19);
            picker->setCurrentFont(selected);
            picker->setCurrentColor(QColor("#184830"));
            notex::test::applySettingsEditor(picker, true);
        });
        dialog->findChild<QPushButton*>(QStringLiteral("toolTipAppearanceFontButton"))->click();
        QCoreApplication::processEvents();
        const auto selected = toolTipAppearance(*qApp).panel;
        QCOMPARE(selected.background, QColor("#e0f0ff"));
        QCOMPARE(selected.borderColor, QColor("#2468ab"));
        QCOMPARE(selected.borderWidth, 3);
        QCOMPARE(selected.radius, 4.5);
        QCOMPARE(selected.shadowColor, QColor("#503090"));
        QCOMPARE(selected.shadowWidth, 12);
        QCOMPARE(selected.shadowIntensity, 65);
        QCOMPARE(notificationAppearanceValues(notificationAppearance(*qApp)), notifications);
        window.showSettingsPage();
        settings->openSection(settings->findChild<SettingsSection*>(
            QStringLiteral("settingsToolTipAppearanceButtonSection")));
        dialog->findChild<QPushButton*>(QStringLiteral("toolTipPreviewButton"))->click();
        QCoreApplication::processEvents();
        QVERIFY(
            dialog->findChild<QWidget*>(QStringLiteral("toolTipAppearancePreview"))->isVisible());
        auto* preview =
            dialog->findChild<SettingsSurfaceSample*>(QStringLiteral("toolTipAppearancePreview"));
        QVERIFY(preview && !preview->isWindow());
        QCOMPARE(preview->sampleText(), QStringLiteral("Это образец всплывающей подсказки"));
        QCOMPARE(preview->font().pixelSize(), 19);
        QCOMPARE(preview->textColor(), QColor("#184830"));
        const QImage image = preview->grab().toImage();
        QVERIFY(!image.isNull());
        const auto output = QDir(notex::test::testArtifactDirectory());
        QVERIFY(image.save(output.filePath(QStringLiteral("tool-tip-preview.png"))));
        QVERIFY(dialog->grab().save(output.filePath(QStringLiteral("tool-tip-settings.png"))));
        QToolTip::hideText();
        QTimer::singleShot(0, dialog, [&] {
            auto* report =
                dialog->window()->findChild<QWidget*>(QStringLiteral("settingsChangesPage"));
            QVERIFY(report);
            auto* text = report->findChild<QTextEdit*>(QStringLiteral("settingsChangesText"));
            QVERIFY(text && text->toPlainText().contains(
                                QStringLiteral("toolTipAppearance.panel.background")));
            notex::test::applySettingsEditor(report, true);
        });
        dialog->findChild<QPushButton*>(QStringLiteral("toolTipChangesButton"))->click();
        QCoreApplication::processEvents();
        inspected = true;
    });
    open->click();
    QCoreApplication::processEvents();
    QVERIFY(inspected);
}

void MainWindowTests::toolTipAppearanceUpdatesVisibleHoverAndLargeText() {
    using namespace notex::ui;
    MainWindow window;
    window.addUntitledDocument();
    const auto original = toolTipAppearance(*qApp);
    const auto font = toolTipFont(*qApp);
    const auto restore = qScopeGuard([&] {
        QToolTip::hideText();
        setToolTipAppearance(*qApp, original);
        setToolTipFont(*qApp, font);
    });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* button = window.findChild<QAbstractButton*>(QStringLiteral("newTabButton"));
    QVERIFY(button);
    QHelpEvent hover(QEvent::ToolTip, button->rect().center(),
                     button->mapToGlobal(button->rect().center()));
    QApplication::sendEvent(button, &hover);
    QTRY_VERIFY(QToolTip::isVisible());
    QCOMPARE(QToolTip::text(), button->toolTip());
    const auto visibleTip = []() -> QWidget* {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (widget->windowType() == Qt::ToolTip && widget->isVisible()) {
                return widget;
            }
        }
        return nullptr;
    };
    QWidget* tip = visibleTip();
    QVERIFY(tip);
    const QSize before = tip->size();
    auto changed = original;
    changed.panel.shadowWidth = 18;
    changed.panel.background = QColor("#ffe0d0");
    setToolTipAppearance(*qApp, changed);
    QCOMPARE(tip->property("notexToolTipShadowExtent").toInt(), 18);
    QVERIFY(tip->width() > before.width());
    QVERIFY(tip->height() > before.height());
    changed.panel.shadowEnabled = false;
    changed.panel.borderEnabled = false;
    changed.panel.radius = 0;
    setToolTipAppearance(*qApp, changed);
    QCOMPARE(tip->property("notexToolTipShadowExtent").toInt(), 0);
    const auto image = tip->grab().toImage();
    QCOMPARE(image.pixelColor(image.width() / 2, 0), changed.panel.background);
    QCOMPARE(image.pixelColor(0, image.height() / 2), changed.panel.background);
    QToolTip::hideText();
    QTRY_VERIFY(!QToolTip::isVisible());
    auto largeFont = font;
    largeFont.setPixelSize(28);
    setToolTipFont(*qApp, largeFont);
    const QString text = QStringLiteral("Длинная всплывающая подсказка с крупным шрифтом\n"
                                        "Вторая строка остаётся полностью видимой");
    QToolTip::showText(window.mapToGlobal(QPoint(120, 90)), text, &window, {}, 5000);
    QTRY_VERIFY(QToolTip::isVisible());
    tip = visibleTip();
    QVERIFY(tip);
    QVERIFY(tip->width() >= tip->fontMetrics().horizontalAdvance(text.section('\n', 0, 0)) + 12);
    QVERIFY(tip->height() >= 2 * tip->fontMetrics().height() + 12);
    changed.panel.shadowEnabled = true;
    changed.panel.shadowIntensity = 0;
    setToolTipAppearance(*qApp, changed);
    QCOMPARE(tip->property("notexToolTipShadowExtent").toInt(), 0);
    QVERIFY(tip->grab().save(QDir(notex::test::testArtifactDirectory())
                                 .filePath(QStringLiteral("tool-tip-large-text.png"))));
}

void MainWindowTests::contextMenusUseRoundedInsetDesign() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();

    const QList<QMenu*> applicationMenus = window.findChildren<QMenu*>();
    QVERIFY(applicationMenus.size() >= 5);
    for (QMenu* menu : applicationMenus) {
        menu->ensurePolished();
        QVERIFY(menu->property("notexContextMenuStyled").toBool());
        QCOMPARE(menu->property("notexMenuBackgroundColor").value<QColor>(), QColor(245, 245, 245));
        QCOMPARE(menu->property("notexMenuSelectionColor").value<QColor>(), QColor(228, 228, 228));
        QCOMPARE(menu->property("notexMenuItemHeightScale").toDouble(), 1.5);
        QCOMPARE(menu->property("notexMenuItemWidthScale").toDouble(), 1.0);
        QCOMPARE(menu->property("notexMenuContentPadding").toInt(), 9);
        QCOMPARE(menu->property("notexMenuIconLeadingMargin").toInt(), 15);
        QCOMPARE(menu->property("notexMenuIconTextSpacing").toInt(), 13);
        QCOMPARE(menu->property("notexMenuShortcutSpacing").toInt(), 30);
        QCOMPARE(menu->property("notexMenuSeparatorHorizontalInset").toInt(), 15);
        QCOMPARE(menu->property("notexMenuSeparatorHeight").toInt(), 9);
        QCOMPARE(menu->property("notexMenuVerticalMargin").toInt(), 5);
        QCOMPARE(menu->property("notexMenuWidthExpansion").toInt(), 35);
        QVERIFY(menu->property("notexMenuShortcutsLeftAligned").toBool());
        QVERIFY(menu->property("notexMenuShadowIsUniform").toBool());
        QCOMPARE(menu->property("notexMenuGeometryLockedToLayoutFont").toBool(),
                 !menu->property("notexSymmetricTextMargins").toBool());
        QCOMPARE(menu->font(), menu->property("notexMenuLayoutFont").value<QFont>());
        QVERIFY(menu->windowFlags().testFlag(Qt::FramelessWindowHint));
        QVERIFY(menu->windowFlags().testFlag(Qt::NoDropShadowWindowHint));
        QVERIFY(menu->testAttribute(Qt::WA_TranslucentBackground));
        QVERIFY(menu->graphicsEffect() == nullptr);
    }

    QMenu menu;
    QAction* undo = menu.addAction(QIcon(QStringLiteral(":/icons/light/undo.svg")),
                                   QString::fromUtf8("Отменить"));
    undo->setShortcut(QKeySequence::Undo);
    QAction* separator = menu.addSeparator();
    QAction* cut = menu.addAction(QIcon(QStringLiteral(":/icons/light/cut.svg")),
                                  QString::fromUtf8("Вырезать"));
    cut->setShortcut(QKeySequence::Cut);
    menu.ensurePolished();

    QVERIFY(menu.property("notexContextMenuStyled").toBool());
    QCOMPARE(menu.actions(), QList<QAction*>({undo, separator, cut}));
    QVERIFY(!undo->icon().isNull());
    QCOMPARE(undo->text(), QString::fromUtf8("Отменить"));
    QCOMPARE(undo->shortcut(), QKeySequence::Undo);

    menu.popup(QPoint(200, 200));
    QTRY_VERIFY(menu.isVisible());
    menu.setActiveAction(undo);
    QCoreApplication::processEvents();
    QCOMPARE(menu.activeAction(), undo);

    const QRect undoRect = menu.actionGeometry(undo);
    const QRect separatorRect = menu.actionGeometry(separator);
    QVERIFY(undoRect.height() >= (menu.fontMetrics().height() * 3) / 2);
    QVERIFY(separatorRect.height() < undoRect.height());

    const QImage menuImage = menu.grab().toImage();
    const QColor background(245, 245, 245);
    const QColor selection(228, 228, 228);
    const QColor separatorColor(QStringLiteral("#cdcdcd"));
    const int shadowExtent = menu.property("notexMenuShadowExtent").toInt();
    const QColor cornerPixel = menuImage.pixelColor(0, 0);
    QVERIFY2(
        cornerPixel.alpha() < 32,
        qPrintable(QStringLiteral("Угловой пиксель: %1").arg(cornerPixel.name(QColor::HexArgb))));
    const QColor outerShadow = menuImage.pixelColor(menuImage.width() / 2, 1);
    QVERIFY(outerShadow.alpha() > 0);
    QVERIFY(outerShadow.alpha() < 64);
    QList<int> topShadowProfile;
    QList<int> bottomShadowProfile;
    QList<int> leftShadowProfile;
    QList<int> rightShadowProfile;
    for (int offset = 0; offset < shadowExtent; ++offset) {
        topShadowProfile.append(menuImage.pixelColor(menuImage.width() / 2, offset).alpha());
        bottomShadowProfile.append(
            menuImage.pixelColor(menuImage.width() / 2, menuImage.height() - 1 - offset).alpha());
        leftShadowProfile.append(menuImage.pixelColor(offset, menuImage.height() / 2).alpha());
        rightShadowProfile.append(
            menuImage.pixelColor(menuImage.width() - 1 - offset, menuImage.height() / 2).alpha());
    }
    const auto profileText = [](const QList<int>& profile) {
        QStringList values;
        for (const int alpha : profile) {
            values.append(QString::number(alpha));
        }
        return values.join(QLatin1Char(','));
    };
    QVERIFY2(bottomShadowProfile == topShadowProfile,
             qPrintable(QStringLiteral("Верх: %1; низ: %2")
                            .arg(profileText(topShadowProfile), profileText(bottomShadowProfile))));
    QCOMPARE(leftShadowProfile, topShadowProfile);
    QCOMPARE(rightShadowProfile, topShadowProfile);
    QCOMPARE(menuImage.pixelColor(shadowExtent + 1, undoRect.center().y()), background);

    int selectedLeft = -1;
    int selectedRight = -1;
    for (int x = undoRect.left(); x <= undoRect.right(); ++x) {
        if (menuImage.pixelColor(x, undoRect.center().y()) == selection) {
            selectedLeft = selectedLeft < 0 ? x : selectedLeft;
            selectedRight = x;
        }
    }
    QVERIFY2(selectedLeft > undoRect.left(),
             qPrintable(QStringLiteral("Подсветка: %1..%2, пункт: %3..%4, центр: %5")
                            .arg(selectedLeft)
                            .arg(selectedRight)
                            .arg(undoRect.left())
                            .arg(undoRect.right())
                            .arg(menuImage.pixelColor(undoRect.center()).name())));
    QVERIFY(selectedRight < undoRect.right());
    QCOMPARE(selectedLeft - undoRect.left(), undoRect.right() - selectedRight);

    int separatorLeft = -1;
    int separatorRight = -1;
    for (int x = separatorRect.left(); x <= separatorRect.right(); ++x) {
        if (menuImage.pixelColor(x, separatorRect.center().y()) == separatorColor) {
            separatorLeft = separatorLeft < 0 ? x : separatorLeft;
            separatorRight = x;
        }
    }
    QVERIFY(separatorLeft > separatorRect.left());
    QVERIFY(separatorRight < separatorRect.right());
    QCOMPARE(separatorLeft - separatorRect.left(), separatorRect.right() - separatorRight);
    menu.hide();
}

void MainWindowTests::contextMenuAppearanceCanBeConfiguredIndependently() {
    using notex::ui::contextMenuAppearance;
    using notex::ui::ContextMenuColorPart;
    using notex::ui::CornerRadiusRole;
    using notex::ui::setContextMenuColor;
    using notex::ui::setContextMenuShadowEnabled;
    using notex::ui::setContextMenuShadowIntensity;
    using notex::ui::setContextMenuShadowWidth;

    constexpr auto zoomRole = CornerRadiusRole::ZoomMenu;
    constexpr auto fileRole = CornerRadiusRole::FilePathMenu;
    constexpr auto findRole = CornerRadiusRole::FindFilterMenu;
    const auto originalZoom = contextMenuAppearance(*qApp, zoomRole);
    const auto originalFile = contextMenuAppearance(*qApp, fileRole);
    const auto originalFind = contextMenuAppearance(*qApp, findRole);
    const auto restore = qScopeGuard([&] {
        const auto restoreRole = [&](const CornerRadiusRole role,
                                     const notex::ui::ContextMenuAppearance& appearance) {
            setContextMenuColor(*qApp, role, ContextMenuColorPart::Background,
                                appearance.background);
            setContextMenuColor(*qApp, role, ContextMenuColorPart::Selection, appearance.selection);
            setContextMenuColor(*qApp, role, ContextMenuColorPart::Separator, appearance.separator);
            setContextMenuColor(*qApp, role, ContextMenuColorPart::Shadow, appearance.shadowColor);
            setContextMenuShadowEnabled(*qApp, role, appearance.shadowEnabled);
            setContextMenuShadowWidth(*qApp, role, appearance.shadowWidth);
            setContextMenuShadowIntensity(*qApp, role, appearance.shadowIntensity);
        };
        restoreRole(zoomRole, originalZoom);
        restoreRole(fileRole, originalFile);
        restoreRole(findRole, originalFind);
    });

    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* zoom = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    auto* file = window.findChild<QMenu*>(QStringLiteral("statusFilePathMenu"));
    auto* find = window.findChild<QMenu*>(QStringLiteral("findFilterMenu"));
    QVERIFY(zoom != nullptr);
    QVERIFY(file != nullptr);
    QVERIFY(find != nullptr);
    zoom->ensurePolished();
    file->ensurePolished();
    find->ensurePolished();

    const QColor background(238, 228, 210);
    const QColor selection(174, 203, 227);
    const QColor separator(129, 74, 188);
    const QColor shadow(18, 63, 148);
    setContextMenuColor(*qApp, zoomRole, ContextMenuColorPart::Background, background);
    setContextMenuColor(*qApp, zoomRole, ContextMenuColorPart::Selection, selection);
    setContextMenuColor(*qApp, zoomRole, ContextMenuColorPart::Separator, separator);
    setContextMenuColor(*qApp, zoomRole, ContextMenuColorPart::Shadow, shadow);
    setContextMenuShadowWidth(*qApp, zoomRole, 4);
    setContextMenuShadowIntensity(*qApp, zoomRole, 60);

    QCOMPARE(zoom->property("notexMenuBackgroundColor").value<QColor>(), background);
    QCOMPARE(zoom->property("notexMenuSelectionColor").value<QColor>(), selection);
    QCOMPARE(zoom->property("notexMenuSeparatorColor").value<QColor>(), separator);
    QCOMPARE(zoom->property("notexMenuShadowExtent").toInt(), 4);
    QCOMPARE(zoom->property("notexMenuShadowColor").value<QColor>(), shadow);
    QCOMPARE(zoom->property("notexMenuShadowIntensity").toInt(), 60);
    QCOMPARE(file->property("notexMenuBackgroundColor").value<QColor>(), originalFile.background);
    QCOMPARE(file->property("notexMenuShadowExtent").toInt(), originalFile.shadowWidth);
    QCOMPARE(find->property("notexMenuBackgroundColor").value<QColor>(), originalFind.background);
    const QColor findBackground(QStringLiteral("#d5eadc"));
    setContextMenuColor(*qApp, findRole, ContextMenuColorPart::Background, findBackground);
    setContextMenuShadowWidth(*qApp, findRole, 11);
    QCOMPARE(find->property("notexMenuBackgroundColor").value<QColor>(), findBackground);
    QCOMPARE(find->property("notexMenuShadowExtent").toInt(), 11);
    QCOMPARE(zoom->property("notexMenuBackgroundColor").value<QColor>(), background);

    QMenu newZoom(&window);
    notex::ui::setContextMenuCornerRadiusRoles(newZoom, zoomRole, CornerRadiusRole::ZoomMenuItem);
    QAction* first = newZoom.addAction(QString::fromUtf8("Первый"));
    QAction* divider = newZoom.addSeparator();
    newZoom.addAction(QString::fromUtf8("Второй"));
    newZoom.popup(QPoint(200, 200));
    QTRY_VERIFY(newZoom.isVisible());
    newZoom.setActiveAction(first);
    QCoreApplication::processEvents();
    const QImage image = newZoom.grab().toImage();
    const int extent = newZoom.property("notexMenuShadowExtent").toInt();
    QCOMPARE(image.pixelColor(extent + 1, newZoom.actionGeometry(first).center().y()), background);
    QCOMPARE(image.pixelColor(newZoom.actionGeometry(first).center()), selection);
    // Разделитель меню масштаба смещён на один физический пиксель вниз.
    const auto dividerCenter = newZoom.actionGeometry(divider).center();
    const int dividerY = qFloor((dividerCenter.y() + 0.5) * image.devicePixelRatio()) + 1;
    QCOMPARE(image.pixelColor(image.width() / 2, dividerY), separator);
    const QColor shadowPixel = image.pixelColor(image.width() / 2, extent - 1);
    QVERIFY(shadowPixel.alpha() > 0);
    QVERIFY(shadowPixel.blue() > shadowPixel.red());

    setContextMenuShadowEnabled(*qApp, zoomRole, false);
    QCOMPARE(newZoom.property("notexMenuShadowExtent").toInt(), 0);
    QCOMPARE(file->property("notexMenuShadowExtent").toInt(), originalFile.shadowWidth);
    newZoom.hide();
}

void MainWindowTests::contextMenuAppearanceDialogOffersControlsForEveryMenu() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(settings != nullptr);
    auto* button =
        settings->findChild<QPushButton*>(QStringLiteral("settingsContextMenuAppearanceButton"));
    QVERIFY(button != nullptr);
    QCOMPARE(button->text(), QString::fromUtf8("Цвета и тени контекстных меню…"));

    bool controlsValid = false;
    QTimer::singleShot(0, settings, [&] {
        auto* dialog = settings->findChild<QWidget*>(QStringLiteral("contextMenuAppearanceDialog"));
        if (!dialog) {
            return;
        }
        const auto frames = dialog->findChildren<QFrame*>();
        const auto cards = std::count_if(frames.cbegin(), frames.cend(), [](const auto* frame) {
            return frame->property("settingsCardSurface").toBool();
        });
        controlsValid =
            dialog->objectName() == QStringLiteral("contextMenuAppearanceDialog") && cards == 18 &&
            dialog->findChildren<QCheckBox*>().size() == 9 &&
            dialog->findChildren<QSpinBox*>().size() == 18 &&
            dialog->findChildren<QPushButton*>(
                      QRegularExpression(QStringLiteral("^contextMenuColor_")))
                    .size() == 36 &&
            dialog->findChild<QSpinBox*>(QStringLiteral("contextMenuShadowWidth_zoom")) !=
                nullptr &&
            dialog->findChild<QSpinBox*>(QStringLiteral("contextMenuShadowWidth_findFilter")) !=
                nullptr &&
            dialog->findChild<QSpinBox*>(QStringLiteral("contextMenuShadowIntensity_filePath")) !=
                nullptr;
        notex::test::applySettingsEditor(dialog, true);
    });
    button->click();
    QCoreApplication::processEvents();
    QVERIFY(controlsValid);
}

void MainWindowTests::contextMenusUseRequestedDefaultFontAndIconSize() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();

    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    for (const QFont& tabFont : {tabBar->activeTabLabelFont(), tabBar->inactiveTabLabelFont()}) {
        QCOMPARE(tabFont, notex::ui::defaultSegoeFont(12, QFont::DemiBold));
    }
    QCOMPARE(tabBar->activeTabLabelColor(), QColor(QStringLiteral("#232323")));
    QCOMPARE(tabBar->inactiveTabLabelColor(), QColor(40, 40, 40));
    QCOMPARE(tabBar->palette().color(QPalette::WindowText), QColor(QStringLiteral("#232323")));

    const QList<QMenu*> menus = window.findChildren<QMenu*>();
    QVERIFY(!menus.isEmpty());
    for (QMenu* menu : menus) {
        menu->ensurePolished();
        QCOMPARE(menu->property("notexMenuIconExtent").toInt(), 18);
        QCOMPARE(menu->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, menu), 18);

        const QFont visualFont = menu->property("notexMenuVisualFont").value<QFont>();
        QCOMPARE(visualFont, notex::ui::defaultSegoeFont(14));
#ifdef Q_OS_WIN
        QCOMPARE(QFontInfo(visualFont).family(), visualFont.family());
#endif
        QCOMPARE(visualFont.pixelSize(), 14);
        QCOMPARE(visualFont.pointSizeF(), -1.0);
        QCOMPARE(visualFont.style(), QFont::StyleNormal);
        QCOMPARE(visualFont.weight(), QFont::Normal);
        QVERIFY(!visualFont.italic());
        QVERIFY(!visualFont.overline());
        QCOMPARE(visualFont.capitalization(), QFont::MixedCase);
        QCOMPARE(visualFont.stretch(), static_cast<int>(QFont::Unstretched));
        QCOMPARE(visualFont.letterSpacing(), 100.0);
        QCOMPARE(visualFont.wordSpacing(), 0.0);
        QCOMPARE(visualFont.hintingPreference(), QFont::PreferVerticalHinting);
        QVERIFY(usesGrayscaleTextAntialiasing(visualFont));
        QCOMPARE(menu->palette().color(QPalette::ButtonText), QColor(QStringLiteral("#000000")));
    }
}

void MainWindowTests::contextMenusUseRequestedSpacingRhythm() {
    QMenu menu;
    QAction* firstAction = menu.addAction(QIcon(QStringLiteral(":/icons/light/undo.svg")),
                                          QString::fromUtf8("Отменить"));
    firstAction->setShortcut(QKeySequence::Undo);
    QAction* firstSeparator = menu.addSeparator();
    QAction* cutAction = menu.addAction(QIcon(QStringLiteral(":/icons/light/cut.svg")),
                                        QString::fromUtf8("Вырезать"));
    cutAction->setShortcut(QKeySequence::Cut);
    QAction* deleteAction = menu.addAction(QIcon(QStringLiteral(":/icons/light/delete.svg")),
                                           QString::fromUtf8("Удалить"));
    deleteAction->setShortcut(QKeySequence::Delete);
    QAction* secondSeparator = menu.addSeparator();
    QAction* lastAction = menu.addAction(QIcon(QStringLiteral(":/icons/light/select-all.svg")),
                                         QString::fromUtf8("Выделить всё"));
    lastAction->setShortcut(QKeySequence::SelectAll);
    menu.ensurePolished();

    QCOMPARE(menu.property("notexMenuIconLeadingMargin").toInt(), 15);
    QCOMPARE(menu.property("notexMenuIconTextSpacing").toInt(), 13);
    QCOMPARE(menu.property("notexMenuShortcutSpacing").toInt(), 30);
    QCOMPARE(menu.property("notexMenuSeparatorHorizontalInset").toInt(), 15);
    QCOMPARE(menu.property("notexMenuSeparatorHeight").toInt(), 9);
    QCOMPARE(menu.property("notexMenuVerticalMargin").toInt(), 5);

    menu.popup(QPoint(200, 200));
    QTRY_VERIFY(menu.isVisible());
    const QRect firstRect = menu.actionGeometry(firstAction);
    const QRect firstSeparatorRect = menu.actionGeometry(firstSeparator);
    const QRect cutRect = menu.actionGeometry(cutAction);
    const QRect deleteRect = menu.actionGeometry(deleteAction);
    const QRect secondSeparatorRect = menu.actionGeometry(secondSeparator);
    const QRect lastRect = menu.actionGeometry(lastAction);
    const int shadowExtent = menu.property("notexMenuShadowExtent").toInt();
    const int horizontalInset = menu.property("notexMenuItemHorizontalInset").toInt();
    const int verticalInset = menu.property("notexMenuItemVerticalInset").toInt();
    const int contentPadding = menu.property("notexMenuContentPadding").toInt();
    const int separatorInset = menu.property("notexMenuSeparatorHorizontalInset").toInt();
    const int iconLeft = firstRect.left() + horizontalInset + contentPadding;
    const int shortcutRight = firstRect.right() - horizontalInset - contentPadding;
    QCOMPARE(iconLeft - shadowExtent, 15);
    QCOMPARE(firstSeparatorRect.left() + separatorInset, iconLeft);
    QCOMPARE(firstSeparatorRect.right() - separatorInset, shortcutRight);
    QCOMPARE(secondSeparatorRect.left() + separatorInset, iconLeft);
    QCOMPARE(secondSeparatorRect.right() - separatorInset, shortcutRight);

    const QRect topHighlightRect =
        firstRect.adjusted(horizontalInset, verticalInset, -horizontalInset, -verticalInset);
    const QRect cutHighlightRect =
        cutRect.adjusted(horizontalInset, verticalInset, -horizontalInset, -verticalInset);
    const QRect deleteHighlightRect =
        deleteRect.adjusted(horizontalInset, verticalInset, -horizontalInset, -verticalInset);
    const QRect bottomHighlightRect =
        lastRect.adjusted(horizontalInset, verticalInset, -horizontalInset, -verticalInset);
    const int firstDividerCenter = firstSeparatorRect.center().y();
    const int secondDividerCenter = secondSeparatorRect.center().y();
    const int topGap = topHighlightRect.top() - shadowExtent;
    const int aboveFirstDividerGap = firstDividerCenter - (topHighlightRect.bottom() + 1);
    const int belowFirstDividerGap = cutHighlightRect.top() - (firstDividerCenter + 1);
    const int aboveSecondDividerGap = secondDividerCenter - (deleteHighlightRect.bottom() + 1);
    const int belowSecondDividerGap = bottomHighlightRect.top() - (secondDividerCenter + 1);
    const int bottomGap = menu.height() - shadowExtent - (bottomHighlightRect.bottom() + 1);
    QCOMPARE(cutHighlightRect.top() - (topHighlightRect.bottom() + 1), 13);
    QCOMPARE(bottomHighlightRect.top() - (deleteHighlightRect.bottom() + 1), 13);
    QCOMPARE(topGap, 7);
    QCOMPARE(topGap - 1, 6);
    QCOMPARE(aboveFirstDividerGap, 6);
    QCOMPARE(aboveFirstDividerGap, belowFirstDividerGap);
    QCOMPARE(belowFirstDividerGap, aboveSecondDividerGap);
    QCOMPARE(aboveSecondDividerGap, belowSecondDividerGap);
    QCOMPARE(bottomGap, topGap);

    const QImage menuImage = menu.grab().toImage();
    const QColor separatorColor(QStringLiteral("#cdcdcd"));
    const auto separatorBounds = [&](const QRect& separatorRect) {
        int left = -1;
        int right = -1;
        for (int x = separatorRect.left(); x <= separatorRect.right(); ++x) {
            if (menuImage.pixelColor(x, separatorRect.center().y()) == separatorColor) {
                left = left < 0 ? x : left;
                right = x;
            }
        }
        return QPair<int, int>(left, right);
    };
    const QPair<int, int> expectedSeparatorBounds(iconLeft, shortcutRight);
    QCOMPARE(separatorBounds(firstSeparatorRect), expectedSeparatorBounds);
    QCOMPARE(separatorBounds(secondSeparatorRect), expectedSeparatorBounds);
    menu.hide();

    QMenu shortcutMenu;
    QAction* shortShortcutAction = shortcutMenu.addAction(QStringLiteral("A"));
    shortShortcutAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+I")));
    QAction* longShortcutAction = shortcutMenu.addAction(QStringLiteral("B"));
    longShortcutAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Alt+M")));
    shortcutMenu.ensurePolished();
    QVERIFY(shortcutMenu.property("notexMenuShortcutsLeftAligned").toBool());
    shortcutMenu.popup(QPoint(500, 200));
    QTRY_VERIFY(shortcutMenu.isVisible());

    const QRect shortActionRect = shortcutMenu.actionGeometry(shortShortcutAction);
    const QRect longActionRect = shortcutMenu.actionGeometry(longShortcutAction);
    const QImage shortcutImage = shortcutMenu.grab().toImage();
    const QFont shortcutFont = shortcutMenu.property("notexMenuVisualFont").value<QFont>();
    const int shortcutCommandLeft = shortActionRect.left() +
                                    shortcutMenu.property("notexMenuItemHorizontalInset").toInt() +
                                    shortcutMenu.property("notexMenuContentPadding").toInt();
    const int shortcutSearchLeft =
        shortcutCommandLeft +
        qCeil(QFontMetricsF(shortcutFont).horizontalAdvance(QStringLiteral("A"))) + 2;
    const int shortcutSearchRight =
        shortActionRect.right() - shortcutMenu.property("notexMenuIconLeadingMargin").toInt();
    const auto shortcutInkLeft = [&](const QRect& actionRect) {
        const QRect searchRect(shortcutSearchLeft, actionRect.top(),
                               shortcutSearchRight - shortcutSearchLeft + 1, actionRect.height());
        const QRect bounds =
            contrastingPixelBounds(shortcutImage.copy(searchRect), QColor(245, 245, 245));
        return bounds.isValid() ? searchRect.left() + bounds.left() : -1;
    };
    const int shortShortcutLeft = shortcutInkLeft(shortActionRect);
    const int longShortcutLeft = shortcutInkLeft(longActionRect);
    QVERIFY(shortShortcutLeft >= 0);
    QVERIFY(longShortcutLeft >= 0);
    QVERIFY2(qAbs(shortShortcutLeft - longShortcutLeft) <= 1,
             qPrintable(QStringLiteral("Левые края хоткеев: %1 и %2")
                            .arg(shortShortcutLeft)
                            .arg(longShortcutLeft)));
    shortcutMenu.hide();
}

void MainWindowTests::contextMenusUseCompactHorizontalSpacing() {
    QMenu compactMenu;
    QAction* compactAction = compactMenu.addAction(
        QIcon(QStringLiteral(":/icons/light/select-all.svg")), QString::fromUtf8("Выделить всё"));
    compactAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+A")));
    compactMenu.ensurePolished();

    QMenu widerMenu;
    QAction* widerAction = widerMenu.addAction(QStringLiteral("AAAAAAAAAAAAAAAAAAAAAAAA"));
    widerAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+A")));
    widerMenu.ensurePolished();

    compactMenu.popup(QPoint(200, 200));
    widerMenu.popup(QPoint(500, 200));
    QTRY_VERIFY(compactMenu.isVisible());
    QTRY_VERIFY(widerMenu.isVisible());

    const int textWidthDifference =
        widerMenu.fontMetrics().horizontalAdvance(widerAction->text()) -
        compactMenu.fontMetrics().horizontalAdvance(compactAction->text());
    const int menuWidthDifference = widerMenu.actionGeometry(widerAction).width() -
                                    compactMenu.actionGeometry(compactAction).width();
    QVERIFY2(qAbs(menuWidthDifference - textWidthDifference) <= 2,
             qPrintable(QStringLiteral("Разница ширины меню %1 px, текста %2 px")
                            .arg(menuWidthDifference)
                            .arg(textWidthDifference)));
    QCOMPARE(compactMenu.property("notexMenuIconLeadingMargin").toInt(), 15);
    QCOMPARE(compactMenu.property("notexMenuIconTextSpacing").toInt(), 13);
    QCOMPARE(compactMenu.property("notexMenuShortcutSpacing").toInt(), 30);
    QCOMPARE(compactMenu.property("notexMenuWidthExpansion").toInt(), 35);
    const int compactTextWidth = compactMenu.fontMetrics().horizontalAdvance(compactAction->text());
    const int compactShortcutWidth =
        compactMenu.fontMetrics().horizontalAdvance(QStringLiteral("Ctrl+A"));
    QVERIFY(compactMenu.actionGeometry(compactAction).width() <=
            compactTextWidth + compactShortcutWidth + 97);
}

void MainWindowTests::settingsWindowContainsFormerFormatAndViewFunctions() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* settingsAction = window.findChild<QAction*>(QStringLiteral("settingsAction"));
    auto* settingsButton = window.findChild<QToolButton*>(QStringLiteral("settingsCommandButton"));
    QVERIFY(settingsAction != nullptr);
    QVERIFY(settingsButton != nullptr);
    QVERIFY(settingsAction->menu() == nullptr);
    QCOMPARE(settingsButton->defaultAction(), settingsAction);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    settingsButton->click();
    QCoreApplication::processEvents();
    auto* dialog = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(dialog != nullptr);
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(!dialog->isWindow());
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("settingsHeading"))->text(),
             QString::fromUtf8("Настройки"));

    auto* wordWrap = dialog->findChild<QCheckBox*>(QStringLiteral("settingsWordWrapCheckBox"));
    auto* lineNumbers =
        dialog->findChild<QCheckBox*>(QStringLiteral("settingsLineNumbersCheckBox"));
    auto* currentLineHighlight =
        dialog->findChild<QCheckBox*>(QStringLiteral("settingsCurrentLineHighlightCheckBox"));
    auto* statusBar = dialog->findChild<QCheckBox*>(QStringLiteral("settingsStatusBarCheckBox"));
    auto* fontButton = dialog->findChild<QPushButton*>(QStringLiteral("settingsFontButton"));
    auto* lineNumberFontButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsLineNumberFontButton"));
    auto* interfaceFontButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsInterfaceFontButton"));
    auto* statusBarFontButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsStatusBarFontButton"));
    auto* activeTabFontButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsActiveTabFontButton"));
    auto* inactiveTabFontButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsInactiveTabFontButton"));
    auto* contextMenuFontButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsContextMenuFontButton"));
    auto* notificationFontButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsNotificationFontButton"));
    auto* toolTipAppearanceButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsToolTipAppearanceButton"));
    auto* titleBarColorsButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsTitleBarColorsButton"));
    auto* appearanceColorsButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsAppearanceColorsButton"));
    auto* cornerRadiusButton =
        dialog->findChild<QPushButton*>(QStringLiteral("settingsCornerRadiusButton"));
    auto* activeTabFontAction = window.findChild<QAction*>(QStringLiteral("activeTabFontAction"));
    auto* inactiveTabFontAction =
        window.findChild<QAction*>(QStringLiteral("inactiveTabFontAction"));
    QVERIFY(wordWrap != nullptr);
    QVERIFY(lineNumbers != nullptr);
    QVERIFY(currentLineHighlight != nullptr);
    QVERIFY(statusBar != nullptr);
    QVERIFY(fontButton != nullptr);
    QVERIFY(lineNumberFontButton != nullptr);
    QVERIFY(interfaceFontButton != nullptr);
    QVERIFY(statusBarFontButton != nullptr);
    QVERIFY(activeTabFontButton != nullptr);
    QVERIFY(inactiveTabFontButton != nullptr);
    QVERIFY(contextMenuFontButton != nullptr);
    QVERIFY(notificationFontButton == nullptr);
    QVERIFY(toolTipAppearanceButton != nullptr);
    QVERIFY(titleBarColorsButton != nullptr);
    QVERIFY(appearanceColorsButton != nullptr);
    QVERIFY(cornerRadiusButton != nullptr);
    QVERIFY(activeTabFontAction != nullptr);
    QVERIFY(inactiveTabFontAction != nullptr);
    QVERIFY(!wordWrap->isChecked());
    QCOMPARE(editor->lineWrapMode(), QTextEdit::NoWrap);
    QVERIFY(lineNumbers->isChecked());
    QVERIFY(!currentLineHighlight->isChecked());
    QVERIFY(statusBar->isChecked());
    const auto verifyFontRow = [](QPushButton* button, const char* name) {
        auto* form = button->parentWidget()->findChild<QFormLayout*>();
        QVERIFY(form);
        auto* label = qobject_cast<QLabel*>(form->labelForField(button));
        QVERIFY(label);
        QCOMPARE(label->text(), QString::fromUtf8(name));
        QCOMPARE(button->accessibleName(), label->text());
    };
    verifyFontRow(fontButton, "Шрифт редактора…");
    verifyFontRow(lineNumberFontButton, "Шрифт нумерации строк…");
    verifyFontRow(interfaceFontButton, "Шрифт интерфейса…");
    verifyFontRow(statusBarFontButton, "Шрифт строки состояния…");
    verifyFontRow(activeTabFontButton, "Шрифт активной вкладки…");
    verifyFontRow(inactiveTabFontButton, "Шрифт неактивных вкладок…");
    verifyFontRow(contextMenuFontButton, "Шрифт контекстных меню…");
    QCOMPARE(toolTipAppearanceButton->text(), QString::fromUtf8("Всплывающие подсказки…"));
    QCOMPARE(titleBarColorsButton->text(), QString::fromUtf8("Цвета панели заголовка…"));
    QCOMPARE(appearanceColorsButton->text(), QString::fromUtf8("Цвета панелей и редактора…"));
    QCOMPARE(cornerRadiusButton->text(), QString::fromUtf8("Скругления…"));

    cornerRadiusButton->click();

    QCoreApplication::processEvents();
    auto* cornerRadiusDialog = dialog->findChild<QWidget*>(QStringLiteral("cornerRadiusDialog"));
    QVERIFY(cornerRadiusDialog != nullptr);
    QTRY_VERIFY(cornerRadiusDialog->isVisible());
    const QList<QDoubleSpinBox*> cornerRadiusControls =
        cornerRadiusDialog->findChildren<QDoubleSpinBox*>();
    QCOMPARE(cornerRadiusControls.size(), static_cast<int>(notex::ui::CornerRadiusRole::Count));
    QList<int> configuredRoles;
    for (const QDoubleSpinBox* cornerRadiusControl : cornerRadiusControls) {
        QCOMPARE(cornerRadiusControl->minimum(), notex::ui::kMinimumCornerRadius);
        QCOMPARE(cornerRadiusControl->maximum(), notex::ui::kMaximumCornerRadius);
        QCOMPARE(cornerRadiusControl->singleStep(), notex::ui::kCornerRadiusStep);
        QCOMPARE(cornerRadiusControl->decimals(), notex::ui::kCornerRadiusDecimals);
        QCOMPARE(cornerRadiusControl->suffix(), QStringLiteral(" px"));
        QVERIFY(!cornerRadiusControl->keyboardTracking());
        const int roleValue = cornerRadiusControl->property("notexCornerRadiusRole").toInt();
        QVERIFY(notex::ui::isValidCornerRadiusRole(roleValue));
        QVERIFY(!configuredRoles.contains(roleValue));
        configuredRoles.append(roleValue);
        const auto role = static_cast<notex::ui::CornerRadiusRole>(roleValue);
        QCOMPARE(cornerRadiusControl->value(), notex::ui::cornerRadius(*qApp, role));
    }

    wordWrap->click();

    QCoreApplication::processEvents();
    QVERIFY(wordWrap->isChecked());
    QCOMPARE(editor->lineWrapMode(), QTextEdit::WidgetWidth);
    lineNumbers->click();
    QCoreApplication::processEvents();
    QVERIFY(!lineNumbers->isChecked());
    QVERIFY(!editor->lineNumbersVisible());
    currentLineHighlight->click();
    QCoreApplication::processEvents();
    QVERIFY(currentLineHighlight->isChecked());
    QVERIFY(editor->currentLineHighlightEnabled());
    statusBar->click();
    QCoreApplication::processEvents();
    QVERIFY(!statusBar->isChecked());
    QVERIFY(window.statusBar()->isHidden());

    auto* lineNumbersAction = window.findChild<QAction*>(QStringLiteral("lineNumbersAction"));
    QVERIFY(lineNumbersAction != nullptr);
    lineNumbersAction->trigger();
    QCoreApplication::processEvents();
    QVERIFY(lineNumbers->isChecked());
}

void MainWindowTests::settingsCategoriesSwitchPagesAndKeepControlsAccessible() {
    using namespace notex::ui;
    const auto original = documentSettings(*qApp);
    const auto restore = qScopeGuard([original] { setDocumentSettings(*qApp, original); });
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>(QStringLiteral("settingsAction"))->trigger();
    QCoreApplication::processEvents();
    auto* dialog = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(dialog);
    QVERIFY(QTest::qWaitForWindowExposed(dialog));
    auto* categories = dialog->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    auto* pages = dialog->findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    QVERIFY(categories && pages);
    const QStringList titles{
#ifdef Q_OS_WIN
        QStringLiteral("Общие"),
#endif
        QStringLiteral("Внешний вид"),    QStringLiteral("Редактор"),
        QStringLiteral("Форматирование"), QStringLiteral("Вкладки и окна"),
        QStringLiteral("Интерфейс"),      QStringLiteral("Для разработчиков")};
    const int developerIndex = categories->count() - 1;
    QCOMPARE(categories->count(), titles.size());
    QCOMPARE(pages->count(), titles.size());
    QCOMPARE(categories->currentRow(), 0);
    QCOMPARE(pages->currentIndex(), 0);

    const std::array<std::pair<const char*, int>, 12> controls{{
        {"settingsFontButton", kAppearanceRow + 0},
        {"settingsAnimationsButton", developerIndex},
        {"settingsMessageAppearanceButton", developerIndex},
        {"smartCopyCheckBox", kAppearanceRow + 1},
        {"settingsWordWrapCheckBox", kAppearanceRow + 1},
        {"newDocumentEncoding0RadioButton", kAppearanceRow + 2},
        {"tabSpaces8RadioButton", kAppearanceRow + 2},
        {"allowClosingLastTabCheckBox", kAppearanceRow + 3},
        {"externalFilesInNewWindowCheckBox", kAppearanceRow + 3},
        {"settingsCloseDocumentPanelsOnSwitchCheckBox", kAppearanceRow + 3},
        {"settingsMenuVisibilityButton", kAppearanceRow + 4},
        {"settingsCommandBar", kAppearanceRow + 4},
    }};
    for (const auto& [name, index] : controls) {
        auto* control = dialog->findChild<QWidget*>(QString::fromLatin1(name));
        QVERIFY2(control, name);
        QCOMPARE(dialog->findChildren<QWidget*>(QString::fromLatin1(name)).size(), 1);
        QVERIFY2(pages->widget(index)->isAncestorOf(control), name);
    }
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("settingsAppTheme"));
    QVERIFY(theme && theme->isEnabled() && pages->widget(kAppearanceRow)->isAncestorOf(theme));
    QCOMPARE(theme->count(), 3);
    const std::array<std::pair<const char*, int>, 3> unavailable{{
        {"settingsInterfaceAnimations", kAppearanceRow + 0},
        {"settingsSpellCheck", kAppearanceRow + 1},
        {"settingsInterfaceSize", kAppearanceRow + 4},
    }};
    for (const auto& [name, index] : unavailable) {
        auto* control = pages->widget(index)->findChild<QWidget*>(QString::fromLatin1(name));
        QVERIFY2(control && !control->isEnabled(), name);
        QCOMPARE(control->accessibleDescription(), QStringLiteral("Пока недоступно"));
    }
    const auto verifyNavigation = [&](bool compact) {
        const int categoriesRight = categories->mapTo(dialog, categories->rect().topRight()).x();
        const int pagesLeft = pages->mapTo(dialog, QPoint()).x();
        QVERIFY(categoriesRight < pagesLeft);
        for (int row = 0; row < titles.size(); ++row) {
            QCOMPARE(categories->item(row)->text(), titles[row]);
            categories->scrollToItem(categories->item(row));
            const auto* item = categories->item(row);
            QTRY_VERIFY(
                categories->viewport()->rect().contains(categories->visualItemRect(item).center()));
            QVERIFY(!item->icon().pixmap(QSize(24, 24)).isNull());
            if (!compact) {
                const QRect rect = categories->visualItemRect(item);
                QVERIFY(categories->viewport()->rect().contains(rect));
                QVERIFY2(rect.width() >=
                             categories->fontMetrics().horizontalAdvance(titles[row]) + 8,
                         qPrintable(titles[row]));
            }
        }
    };
    verifyNavigation(false);
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (int row = 0; row < titles.size(); ++row) {
        QTest::mouseClick(categories->viewport(), Qt::LeftButton, Qt::NoModifier,
                          categories->visualItemRect(categories->item(row)).center());
        QCOMPARE(categories->currentRow(), row);
        QCOMPARE(pages->currentIndex(), row);
        auto* scroll = qobject_cast<QScrollArea*>(pages->currentWidget());
        QVERIFY(scroll);
        scroll->verticalScrollBar()->setValue(0);
        for (const auto& [name, category] : unavailable) {
            if (category != row)
                continue;
            auto* control = scroll->findChild<QWidget*>(QString::fromLatin1(name));
            QTRY_VERIFY(control->isVisible());
            scroll->ensureWidgetVisible(control);
            QVERIFY(scroll->viewport()->rect().contains(
                control->mapTo(scroll->viewport(), control->rect().center())));
        }
        scroll->verticalScrollBar()->setValue(0);
        if (row == developerIndex) {
            auto* report = pages->currentWidget()->findChild<QTextEdit*>(
                QStringLiteral("settingsChangesText"));
            auto* empty =
                pages->currentWidget()->findChild<QLabel*>(QStringLiteral("settingsChangesEmpty"));
            QVERIFY(report && report->isReadOnly() && empty);
            QVERIFY(report->isVisible() != empty->isVisible());
        }
        QCoreApplication::processEvents();
        QVERIFY(dialog->grab().save(
            artifacts.filePath(QStringLiteral("settings-category-%1.png").arg(row))));
        if (row == developerIndex) {
            const auto* report = scroll->findChild<QWidget*>(QStringLiteral("settingsChangesPage"));
            const auto* lastSection = scroll->findChild<SettingsSection*>(
                QStringLiteral("settingsAnimationsButtonSection"));
            QVERIFY(report && lastSection);
            QVERIFY(report->mapTo(scroll->widget(), QPoint()).y() >
                    lastSection->mapTo(scroll->widget(), lastSection->rect().bottomLeft()).y());
            dialog->showChanges();
            auto* copy =
                scroll->findChild<QPushButton*>(QStringLiteral("settingsChangesCopyButton"));
            QVERIFY(copy);
            QTRY_VERIFY(scroll->viewport()->rect().contains(
                copy->mapTo(scroll->viewport(), copy->rect().center())));
            QVERIFY(dialog->grab().save(artifacts.filePath("settings-developer-bottom.png")));
        }
    }
    categories->setFocus();
    QTest::keyClick(categories, Qt::Key_Home);
    QCOMPARE(pages->currentIndex(), 0);
    categories->setCurrentRow(kAppearanceRow);
    auto* fontButton = dialog->findChild<QPushButton*>(QStringLiteral("settingsFontButton"));
    QVERIFY(fontButton && fontButton->isVisible());
    QTRY_VERIFY(fontButton->text().contains(QStringLiteral(" · ")));
    QTest::mouseClick(fontButton, Qt::LeftButton);
    auto* fontEditor = dialog->findChild<LogicalPixelFontEditor*>();
    QVERIFY(fontEditor && fontEditor->isVisible());
    auto* size = fontEditor->findChild<QSpinBox*>(QStringLiteral("fontPixelSizeSpinBox"));
    QVERIFY(size);
    const int newSize = size->value() + 2;
    size->setValue(newSize);
    QTRY_COMPARE(toLogicalPixelFont(editor->font()).pixelSize(), newSize);
    QTest::qWait(100);
    QVERIFY(window.grab().save(artifacts.filePath("settings-appearance-editor-font.png")));
    dialog->returnToCategory();
    QTRY_VERIFY(fontButton->text().endsWith(QStringLiteral(" · %1 px").arg(newSize)));
    categories->setFocus();
    QTest::keyClick(categories, Qt::Key_Down);
    QCOMPARE(pages->currentIndex(), kAppearanceRow + 1);
    auto* wordWrap = dialog->findChild<QCheckBox*>(QStringLiteral("settingsWordWrapCheckBox"));
    QTest::mouseClick(wordWrap, Qt::LeftButton);
    QCOMPARE(editor->lineWrapMode(),
             wordWrap->isChecked() ? QTextEdit::WidgetWidth : QTextEdit::NoWrap);

    MainWindow mirror;
    mirror.addUntitledDocument();
    auto* mirrorSettings = notex::test::prepareSettingsControls(mirror.settingsPage());
    auto* tabSpaces = dialog->findChild<QRadioButton*>(QStringLiteral("tabSpaces8RadioButton"));
    tabSpaces->setChecked(true);
    QVERIFY(mirrorSettings->findChild<QRadioButton*>(QStringLiteral("tabSpaces8RadioButton"))
                ->isChecked());
    auto* lastTab = dialog->findChild<QCheckBox*>(QStringLiteral("allowClosingLastTabCheckBox"));
    lastTab->setChecked(!original.allowClosingLastTab);
    QCOMPARE(mirrorSettings->findChild<QCheckBox*>(QStringLiteral("allowClosingLastTabCheckBox"))
                 ->isChecked(),
             !original.allowClosingLastTab);
    categories->setCurrentRow(kAppearanceRow + 2);
    QCOMPARE(documentSettings(*qApp).tabSpaces, 8);
    QCOMPARE(documentSettings(*qApp).allowClosingLastTab, !original.allowClosingLastTab);

    window.resize(450, 700);
    QTRY_VERIFY(categories->width() < categories->fontMetrics().horizontalAdvance(titles.last()));
    verifyNavigation(true);
    QVERIFY(dialog->grab().save(artifacts.filePath("settings-categories-compact.png")));
    window.resize(1000, 700);
    const auto categoryFontKey = QStringLiteral("Категории.font");
    const auto previousFont = settingsAppearanceValue(*qApp, categoryFontKey);
    const auto restoreFont =
        qScopeGuard([&] { setSettingsAppearanceValue(*qApp, categoryFontKey, previousFont); });
    QFont large = previousFont.value<QFont>();
    large.setPixelSize(24);
    setSettingsAppearanceValue(*qApp, categoryFontKey, large);
    QTRY_COMPARE(categories->font().pixelSize(), 24);
    verifyNavigation(false);
    QVERIFY(dialog->grab().save(artifacts.filePath("settings-categories-large-font.png")));
    qInfo() << "SETTINGS_GEOMETRY DPR" << dialog->devicePixelRatioF() << "sidebar"
            << categories->width() << "page" << pages->width();

    const auto headingFontKey = QStringLiteral("Заголовки карточек.font");
    const auto previousHeading = settingsAppearanceValue(*qApp, headingFontKey);
    const auto restoreHeading =
        qScopeGuard([&] { setSettingsAppearanceValue(*qApp, headingFontKey, previousHeading); });
    auto largeHeading = previousHeading.value<QFont>();
    largeHeading.setPixelSize(24);
    setSettingsAppearanceValue(*qApp, headingFontKey, largeHeading);
    window.resize(680, 760);
    for (const int index : {0, 1, 4}) {
        categories->setCurrentRow(kAppearanceRow + index);
        auto* scroll = qobject_cast<QScrollArea*>(pages->currentWidget());
        QVERIFY(scroll);
        if (index == 0)
            QTRY_VERIFY(fontButton->width() >= fontButton->sizeHint().width());
        for (const auto& [name, category] : unavailable) {
            if (category != kAppearanceRow + index)
                continue;
            auto* control = scroll->findChild<QWidget*>(QString::fromLatin1(name));
            const auto* heading = control->parentWidget();
            QTRY_COMPARE(heading->font().pixelSize(), 24);
            QTRY_VERIFY(heading->rect().contains(control->geometry()));
            scroll->ensureWidgetVisible(control);
            QVERIFY(scroll->viewport()->rect().contains(
                control->mapTo(scroll->viewport(), control->rect().center())));
        }
        QTest::qWait(50);
        QVERIFY(dialog->grab().save(
            artifacts.filePath(QStringLiteral("settings-unavailable-large-%1.png").arg(index))));
    }
}

void MainWindowTests::cornerRadiusSettingsUpdateSurfacesIndependently() {
    using namespace notex::ui;

    initializeCornerRadiusSettings(*qApp);
    const auto resetCornerRadii = [] {
        for (int roleValue = 0; roleValue < static_cast<int>(CornerRadiusRole::Count);
             ++roleValue) {
            const auto role = static_cast<CornerRadiusRole>(roleValue);
            setCornerRadius(*qApp, role, defaultCornerRadius(role));
        }
        QCoreApplication::processEvents();
    };
    resetCornerRadii();
    const auto restoreCornerRadii = qScopeGuard(resetCornerRadii);

    for (int roleValue = static_cast<int>(CornerRadiusRole::TabListMenu);
         roleValue <= static_cast<int>(CornerRadiusRole::ZoomMenu); ++roleValue) {
        QCOMPARE(defaultCornerRadius(static_cast<CornerRadiusRole>(roleValue)), 12.0);
    }
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::SaveRequiredNotification), 12.0);
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::CommandBar), 7.0);
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::Editor), 9.0);
    for (int roleValue = static_cast<int>(CornerRadiusRole::TabListMenuItem);
         roleValue <= static_cast<int>(CornerRadiusRole::ZoomMenuItem); ++roleValue) {
        QCOMPARE(defaultCornerRadius(static_cast<CornerRadiusRole>(roleValue)), 8.0);
    }
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::ActiveTabHighlight), 12.0);
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::InactiveTabHighlight), 12.0);
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::ActiveTabCloseHighlight), 6.5);
    QCOMPARE(defaultCornerRadius(CornerRadiusRole::InactiveTabCloseHighlight), 6.5);
    for (int roleValue = static_cast<int>(CornerRadiusRole::TabScrollLeftHighlight);
         roleValue <= static_cast<int>(CornerRadiusRole::NewTabButtonHighlight); ++roleValue) {
        QCOMPARE(defaultCornerRadius(static_cast<CornerRadiusRole>(roleValue)), 10.0);
    }
    for (int roleValue = static_cast<int>(CornerRadiusRole::NewCommandHighlight);
         roleValue <= static_cast<int>(CornerRadiusRole::CloseButtonHighlight); ++roleValue) {
        QCOMPARE(defaultCornerRadius(static_cast<CornerRadiusRole>(roleValue)), 10.0);
    }
    for (int roleValue = static_cast<int>(CornerRadiusRole::FilePathStatusHighlight);
         roleValue <= static_cast<int>(CornerRadiusRole::LineEndingStatusHighlight); ++roleValue) {
        QCOMPARE(defaultCornerRadius(static_cast<CornerRadiusRole>(roleValue)), 7.0);
    }

    MainWindow window;
    window.addUntitledDocument();
    window.addUntitledDocument();
    auto* settingsDialog = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(settingsDialog != nullptr);
    auto* zoomMenuRadius =
        settingsDialog->findChild<QDoubleSpinBox*>(QStringLiteral("cornerRadiusZoomMenuSpinBox"));
    auto* zoomMenuItemRadius = settingsDialog->findChild<QDoubleSpinBox*>(
        QStringLiteral("cornerRadiusZoomMenuItemSpinBox"));
    auto* commandBarRadius =
        settingsDialog->findChild<QDoubleSpinBox*>(QStringLiteral("cornerRadiusCommandBarSpinBox"));
    auto* editorRadius =
        settingsDialog->findChild<QDoubleSpinBox*>(QStringLiteral("cornerRadiusEditorSpinBox"));
    QVERIFY(zoomMenuRadius != nullptr);
    QVERIFY(zoomMenuItemRadius != nullptr);
    QVERIFY(commandBarRadius != nullptr);
    QVERIFY(editorRadius != nullptr);

    QMenu excludedDialogMenu(settingsDialog);
    excludedDialogMenu.addAction(QString::fromUtf8("Не менять"));
    excludedDialogMenu.ensurePolished();
    QVERIFY(!excludedDialogMenu.property("notexCornerRadiusSettingApplies").toBool());
    QCOMPARE(excludedDialogMenu.property("notexMenuCornerRadius").toReal(), 9.0);
    QCOMPARE(excludedDialogMenu.property("notexMenuItemCornerRadius").toReal(), 6.0);

    zoomMenuRadius->setValue(14.5);
    zoomMenuItemRadius->setValue(2.5);
    commandBarRadius->setValue(13.5);
    editorRadius->setValue(17.5);
    setCornerRadius(*qApp, CornerRadiusRole::TabListMenu, 11.5);
    setCornerRadius(*qApp, CornerRadiusRole::TabListMenuItem, 3.0);
    setCornerRadius(*qApp, CornerRadiusRole::TabContextMenu, 13.5);
    setCornerRadius(*qApp, CornerRadiusRole::TabContextMenuItem, 4.0);
    setCornerRadius(*qApp, CornerRadiusRole::ActiveTabHighlight, 10.5);
    setCornerRadius(*qApp, CornerRadiusRole::InactiveTabHighlight, 3.5);
    setCornerRadius(*qApp, CornerRadiusRole::ActiveTabCloseHighlight, 4.5);
    setCornerRadius(*qApp, CornerRadiusRole::InactiveTabCloseHighlight, 1.5);
    setCornerRadius(*qApp, CornerRadiusRole::TabScrollLeftHighlight, 2.0);
    setCornerRadius(*qApp, CornerRadiusRole::TabScrollRightHighlight, 5.0);
    setCornerRadius(*qApp, CornerRadiusRole::TabMenuButtonHighlight, 1.0);
    setCornerRadius(*qApp, CornerRadiusRole::NewTabButtonHighlight, 4.0);
    setCornerRadius(*qApp, CornerRadiusRole::NewCommandHighlight, 2.5);
    setCornerRadius(*qApp, CornerRadiusRole::OpenCommandHighlight, 7.5);
    setCornerRadius(*qApp, CornerRadiusRole::CommandOverflowMenu, 12.5);
    setCornerRadius(*qApp, CornerRadiusRole::CommandOverflowMenuItem, 1.0);
    setCornerRadius(*qApp, CornerRadiusRole::CommandOverflowButtonHighlight, 6.0);
    setCornerRadius(*qApp, CornerRadiusRole::MinimizeButtonHighlight, 3.0);
    setCornerRadius(*qApp, CornerRadiusRole::MaximizeButtonHighlight, 5.0);
    setCornerRadius(*qApp, CornerRadiusRole::CloseButtonHighlight, 7.0);
    setCornerRadius(*qApp, CornerRadiusRole::FilePathStatusHighlight, 1.5);
    setCornerRadius(*qApp, CornerRadiusRole::ZoomStatusHighlight, 4.5);
    setCornerRadius(*qApp, CornerRadiusRole::EncodingStatusHighlight, 6.5);
    setCornerRadius(*qApp, CornerRadiusRole::LineEndingStatusHighlight, 8.5);
    setCornerRadius(*qApp, CornerRadiusRole::SaveRequiredNotification, 4.5);
    QCoreApplication::processEvents();

    QCOMPARE(cornerRadius(*qApp, CornerRadiusRole::ZoomMenu), 14.5);
    QCOMPARE(cornerRadius(*qApp, CornerRadiusRole::ZoomMenuItem), 2.5);
    QCOMPARE(cornerRadius(*qApp, CornerRadiusRole::FilePathMenu), 12.0);
    QCOMPARE(cornerRadius(*qApp, CornerRadiusRole::FilePathMenuItem), 8.0);

    auto* zoomMenu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    auto* filePathMenu = window.findChild<QMenu*>(QStringLiteral("statusFilePathMenu"));
    auto* titleCommandMenu = window.findChild<QMenu*>(QStringLiteral("titleCommandMenu"));
    QVERIFY(zoomMenu != nullptr);
    QVERIFY(filePathMenu != nullptr);
    QVERIFY(titleCommandMenu != nullptr);
    QCOMPARE(zoomMenu->property("notexMenuCornerRadius").toReal(), 14.5);
    QCOMPARE(zoomMenu->property("notexMenuItemCornerRadius").toReal(), 2.5);
    QCOMPARE(zoomMenu->property("notexMenuCornerRadiusRole").toInt(),
             static_cast<int>(CornerRadiusRole::ZoomMenu));
    QCOMPARE(zoomMenu->property("notexMenuItemCornerRadiusRole").toInt(),
             static_cast<int>(CornerRadiusRole::ZoomMenuItem));
    QCOMPARE(filePathMenu->property("notexMenuCornerRadius").toReal(), 12.0);
    QCOMPARE(filePathMenu->property("notexMenuItemCornerRadius").toReal(), 8.0);
    QCOMPARE(titleCommandMenu->property("notexMenuCornerRadius").toReal(), 11.5);
    QCOMPARE(titleCommandMenu->property("notexMenuItemCornerRadius").toReal(), 3.0);

    QMenu mappedTabMenu(&window);
    setContextMenuCornerRadiusRoles(mappedTabMenu, CornerRadiusRole::TabContextMenu,
                                    CornerRadiusRole::TabContextMenuItem);
    mappedTabMenu.addAction(QString::fromUtf8("Закрыть"));
    mappedTabMenu.ensurePolished();
    QCOMPARE(mappedTabMenu.property("notexMenuCornerRadius").toReal(), 13.5);
    QCOMPARE(mappedTabMenu.property("notexMenuItemCornerRadius").toReal(), 4.0);
    QCOMPARE(excludedDialogMenu.property("notexMenuCornerRadius").toReal(), 9.0);
    QCOMPARE(excludedDialogMenu.property("notexMenuItemCornerRadius").toReal(), 6.0);

    struct ExpectedCommandRadius final {
        const char* objectName;
        CornerRadiusRole role;
    };
    const ExpectedCommandRadius expectedCommandRadii[] = {
        {"newCommandButton", CornerRadiusRole::NewCommandHighlight},
        {"newWindowCommandButton", CornerRadiusRole::NewWindowCommandHighlight},
        {"openCommandButton", CornerRadiusRole::OpenCommandHighlight},
        {"saveCommandButton", CornerRadiusRole::SaveCommandHighlight},
        {"saveAllCommandButton", CornerRadiusRole::SaveAllCommandHighlight},
        {"saveAsCommandButton", CornerRadiusRole::SaveAsCommandHighlight},
        {"printCommandButton", CornerRadiusRole::PrintCommandHighlight},
        {"printAllCommandButton", CornerRadiusRole::PrintAllCommandHighlight},
        {"undoCommandButton", CornerRadiusRole::UndoCommandHighlight},
        {"cutCommandButton", CornerRadiusRole::CutCommandHighlight},
        {"copyCommandButton", CornerRadiusRole::CopyCommandHighlight},
        {"pasteCommandButton", CornerRadiusRole::PasteCommandHighlight},
        {"deleteCommandButton", CornerRadiusRole::DeleteCommandHighlight},
        {"findCommandButton", CornerRadiusRole::FindCommandHighlight},
        {"replaceCommandButton", CornerRadiusRole::ReplaceCommandHighlight},
        {"goToLineCommandButton", CornerRadiusRole::GoToLineCommandHighlight},
        {"selectAllCommandButton", CornerRadiusRole::SelectAllCommandHighlight},
        {"fullScreenCommandButton", CornerRadiusRole::FullScreenCommandHighlight},
        {"alwaysOnTopCommandButton", CornerRadiusRole::AlwaysOnTopCommandHighlight},
        {"settingsCommandButton", CornerRadiusRole::SettingsCommandHighlight},
    };
    for (const ExpectedCommandRadius& expected : expectedCommandRadii) {
        auto* button = window.findChild<QToolButton*>(QLatin1String(expected.objectName));
        QVERIFY2(button != nullptr, expected.objectName);
        QCOMPARE(button->property("notexCornerRadiusRole").toInt(),
                 static_cast<int>(expected.role));
        QCOMPARE(button->property("notexPointerHighlightRadius").toReal(),
                 cornerRadius(*qApp, expected.role));
    }
    auto* tabBar = window.findChild<DocumentTabBar*>();
    QVERIFY(tabBar != nullptr);
    auto* tabCloseButton = tabBar->findChild<QAbstractButton*>(QStringLiteral("tabCloseButton"));
    auto* tabMenuButton = window.findChild<QToolButton*>(QStringLiteral("tabMenuButton"));
    auto* newTabButton = window.findChild<QPushButton*>(QStringLiteral("newTabButton"));
    auto* minimizeButton = window.findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    auto* maximizeButton = window.findChild<QPushButton*>(QStringLiteral("maximizeButton"));
    auto* closeButton = window.findChild<QPushButton*>(QStringLiteral("closeButton"));
    auto* filePathLabel = window.findChild<QLabel*>(QStringLiteral("filePathLabel"));
    auto* zoomLabel = window.findChild<QLabel*>(QStringLiteral("zoomLabel"));
    auto* encodingLabel = window.findChild<QLabel*>(QStringLiteral("encodingLabel"));
    auto* lineEndingLabel = window.findChild<QLabel*>(QStringLiteral("lineEndingLabel"));
    QVERIFY(tabCloseButton != nullptr);
    QVERIFY(tabMenuButton != nullptr);
    QVERIFY(newTabButton != nullptr);
    QVERIFY(minimizeButton != nullptr);
    QVERIFY(maximizeButton != nullptr);
    QVERIFY(closeButton != nullptr);
    QVERIFY(filePathLabel != nullptr);
    QVERIFY(zoomLabel != nullptr);
    QVERIFY(encodingLabel != nullptr);
    QVERIFY(lineEndingLabel != nullptr);
    QCOMPARE(tabBar->property("notexActiveTabHighlightRadius").toReal(), 10.5);
    QCOMPARE(tabBar->property("notexInactiveTabHighlightRadius").toReal(), 3.5);
    QCOMPARE(tabBar->property("notexActiveTabCloseHighlightRadius").toReal(), 4.5);
    QCOMPARE(tabBar->property("notexInactiveTabCloseHighlightRadius").toReal(), 1.5);
    QCOMPARE(tabCloseButton->property("notexActiveHoverRadius").toReal(), 4.5);
    QCOMPARE(tabCloseButton->property("notexInactiveHoverRadius").toReal(), 1.5);
    QCOMPARE(tabMenuButton->property("notexHoverRadius").toReal(), 1.0);
    QCOMPARE(newTabButton->property("notexHoverRadius").toReal(), 4.0);
    QCOMPARE(minimizeButton->property("notexHoverRadius").toReal(), 3.0);
    QCOMPARE(maximizeButton->property("notexHoverRadius").toReal(), 5.0);
    QCOMPARE(filePathLabel->property("notexHoverCornerRadius").toReal(), 1.5);
    QCOMPARE(zoomLabel->property("notexHoverCornerRadius").toReal(), 4.5);
    QCOMPARE(encodingLabel->property("notexHoverCornerRadius").toReal(), 6.5);
    QCOMPARE(lineEndingLabel->property("notexHoverCornerRadius").toReal(), 8.5);

    int tabScrollButtonCount = 0;
    for (const QToolButton* button :
         tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly)) {
        if (!button->objectName().startsWith(QStringLiteral("Scroll"))) {
            continue;
        }
        ++tabScrollButtonCount;
        const qreal expectedRadius =
            button->objectName().contains(QStringLiteral("Left")) ? 2.0 : 5.0;
        QCOMPARE(button->property("notexHoverRadius").toReal(), expectedRadius);
        QCOMPARE(button->property("notexPointerHighlightRadius").toReal(), expectedRadius);
    }
    QCOMPARE(tabScrollButtonCount, 2);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseClick(filePathLabel, Qt::LeftButton, Qt::NoModifier,
                      QPoint(20, filePathLabel->height() / 2));
    auto* notification = window.findChild<QWidget*>(QStringLiteral("saveRequiredNotification"));
    QVERIFY(notification != nullptr);
    auto* notificationCloseButton = notification->findChild<QAbstractButton*>(
        QStringLiteral("transientNotificationCloseButton"));
    QVERIFY(notificationCloseButton == nullptr);
    QCOMPARE(notification->property("notexNotificationCornerRadius").toReal(), 4.5);

    auto* commandBar = window.findChild<CommandBar*>();
    QVERIFY(commandBar != nullptr);
    QCOMPARE(commandBar->property("notexTopCornerRadius").toReal(), 13.5);
    // Переполнение проверяется по ширине самой панели, независимо от минимума окна.
    commandBar->setFixedWidth(320);
    QCoreApplication::processEvents();
    auto* extensionButton =
        commandBar->findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"));
    QVERIFY(extensionButton != nullptr);
    QTRY_VERIFY(extensionButton->isVisible());
    QCOMPARE(extensionButton->property("notexCornerRadiusRole").toInt(),
             static_cast<int>(CornerRadiusRole::CommandOverflowButtonHighlight));
    QCOMPARE(extensionButton->property("notexPointerHighlightRadius").toReal(), 6.0);
    QMenu* overflowMenu = extensionButton->menu();
    QVERIFY(overflowMenu != nullptr);
    overflowMenu->ensurePolished();
    QCOMPARE(overflowMenu->property("notexMenuCornerRadius").toReal(), 12.5);
    QCOMPARE(overflowMenu->property("notexMenuItemCornerRadius").toReal(), 1.0);

    TextEditor* editor = window.findChild<TextEditor*>();
    QVERIFY(editor != nullptr);
    QCOMPARE(editor->property("notexCornerRadius").toReal(), 17.5);
}

void MainWindowTests::appearanceColorsUpdatePanelsAndEditor() {
    using namespace notex::ui;

    const QList<AppearanceColorRole> roles = {
        AppearanceColorRole::CommandBarBackground,       AppearanceColorRole::CommandBarHighlight,
        AppearanceColorRole::StatusBarBackground,        AppearanceColorRole::StatusBarHighlight,
        AppearanceColorRole::EditorCurrentLine,          AppearanceColorRole::EditorSelection,
        AppearanceColorRole::EditorBackground,           AppearanceColorRole::EditorScrollBarHandle,
        AppearanceColorRole::EditorScrollBarHandleHover, AppearanceColorRole::EditorScrollBarArrow,
        AppearanceColorRole::EditorScrollBarTrack,       AppearanceColorRole::CommandBarSeparator,
        AppearanceColorRole::CommandOverflowHighlight,   AppearanceColorRole::CommandOverflowArrow,
    };
    QList<QColor> originalColors;
    for (const AppearanceColorRole role : roles) {
        originalColors.append(appearanceColor(*qApp, role));
    }
    const auto restoreColors = qScopeGuard([&] {
        for (int index = 0; index < roles.size(); ++index) {
            setAppearanceColor(*qApp, roles.at(index), originalColors.at(index));
        }
    });

    MainWindow firstWindow;
    MainWindow secondWindow;
    for (MainWindow* window : {&firstWindow, &secondWindow}) {
        auto* highlight = window->findChild<QAction*>(QStringLiteral("currentLineHighlightAction"));
        QVERIFY(highlight);
        highlight->setChecked(true);
    }
    TextEditor* firstEditor = firstWindow.addUntitledDocument()->editor();
    TextEditor* secondEditor = secondWindow.addUntitledDocument()->editor();
    auto* settings = notex::test::prepareSettingsControls(firstWindow.settingsPage());
    auto* colorsButton =
        settings->findChild<QPushButton*>(QStringLiteral("settingsAppearanceColorsButton"));
    QVERIFY(colorsButton != nullptr);
    bool allControlsPresent = false;
    QTimer::singleShot(0, settings, [&] {
        auto* colorsDialog = settings->findChild<QWidget*>(QStringLiteral("appearanceColorDialog"));
        if (!colorsDialog) {
            return;
        }
        allControlsPresent = true;
        for (const AppearanceColorRole role : roles) {
            bool foundRole = false;
            for (const QPushButton* button : colorsDialog->findChildren<QPushButton*>()) {
                foundRole |=
                    button->property("notexAppearanceColorRole").isValid() &&
                    button->property("notexAppearanceColorRole").toInt() == static_cast<int>(role);
            }
            allControlsPresent &= foundRole;
        }
        notex::test::applySettingsEditor(colorsDialog, true);
    });
    colorsButton->click();
    QCoreApplication::processEvents();
    QVERIFY(allControlsPresent);

    const QList<QColor> selectedColors = {
        QColor(QStringLiteral("#123456")), QColor(QStringLiteral("#456789")),
        QColor(QStringLiteral("#234567")), QColor(QStringLiteral("#6789ab")),
        QColor(QStringLiteral("#345678")), QColor(QStringLiteral("#789abc")),
        QColor(QStringLiteral("#d4c3b2")), QColor(QStringLiteral("#bd4625")),
        QColor(QStringLiteral("#b04070")), QColor(QStringLiteral("#275ba4")),
        QColor(QStringLiteral("#a2b3c4")), QColor(QStringLiteral("#ce840b")),
        QColor(QStringLiteral("#5040a0")), QColor(QStringLiteral("#147250")),
    };
    QCOMPARE(selectedColors.size(), roles.size());
    for (int index = 0; index < roles.size(); ++index) {
        setAppearanceColor(*qApp, roles.at(index), selectedColors.at(index));
    }

    for (MainWindow* window : {&firstWindow, &secondWindow}) {
        auto* commandBar = window->findChild<CommandBar*>();
        auto* statusBar = window->findChild<QStatusBar*>();
        auto* zoomLabel = window->findChild<QLabel*>(QStringLiteral("zoomLabel"));
        QVERIFY(commandBar != nullptr);
        QVERIFY(statusBar != nullptr);
        QVERIFY(zoomLabel != nullptr);
        QVERIFY(commandBar->styleSheet().contains(selectedColors.at(0).name()));
        QCOMPARE(commandBar->property("notexHighlightColor").value<QColor>(), selectedColors.at(1));
        for (QWidget* separator : commandBar->findChildren<QWidget*>()) {
            if (!separator->property("notexCommandGroupSeparatorLine").toBool()) {
                continue;
            }
            QCOMPARE(separator->property("notexDividerColor").value<QColor>(),
                     selectedColors.at(11));
            QCOMPARE(separator->grab().toImage().pixelColor(separator->rect().center()),
                     selectedColors.at(11));
        }
        QCOMPARE(statusBar->palette().color(QPalette::Window), selectedColors.at(2));
        QCOMPARE(zoomLabel->palette().color(QPalette::Midlight), selectedColors.at(3));
    }
    for (TextEditor* editor : {firstEditor, secondEditor}) {
        QCOMPARE(editor->extraSelections().size(), 1);
        QCOMPARE(editor->extraSelections().constFirst().format.background().color(),
                 selectedColors.at(4));
        QCOMPARE(editor->palette().color(QPalette::Highlight), selectedColors.at(5));
        QCOMPARE(editor->palette().color(QPalette::Base), selectedColors.at(6));
        QCOMPARE(editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"))
                     ->palette()
                     .color(QPalette::Base),
                 selectedColors.at(6));
        for (auto* bar : {editor->verticalScrollBar(), editor->horizontalScrollBar()}) {
            QVERIFY(bar->styleSheet().contains(selectedColors.at(10).name()));
            const auto rendered = bar->grab().toImage();
            QVERIFY(!rendered.isNull());
            QCOMPARE(rendered.pixelColor(0, rendered.height() / 2), selectedColors.at(10));
        }
        QCOMPARE(editor->cornerWidget()->palette().color(QPalette::Base), selectedColors.at(10));
    }
}

void MainWindowTests::titleBarUsesReferenceDefaultColors() {
    const notex::ui::TitleBarColorScheme colors = notex::ui::defaultTitleBarColorScheme();

    QCOMPARE(colors.panelBackground, QColor(QStringLiteral("#e4e4e4")));
    QCOMPARE(colors.activeTabBackground, QColor(QStringLiteral("#f4f4f5")));
    QCOMPARE(colors.inactiveTabBackground, QColor(QStringLiteral("#e4e4e4")));
    QCOMPARE(colors.inactiveTabHighlight, QColor(QStringLiteral("#d2d2d2")));
    QCOMPARE(colors.tabSeparator, QColor(QStringLiteral("#bebebe")));
    QCOMPARE(colors.activeTabText, QColor(QStringLiteral("#232323")));
    QCOMPARE(colors.inactiveTabText, QColor(QStringLiteral("#282828")));
    QCOMPARE(colors.activeTabCloseGlyph, QColor(QStringLiteral("#1e1e1e")));
    QCOMPARE(colors.inactiveTabCloseGlyph, QColor(QStringLiteral("#1e1e1e")));
    QCOMPARE(colors.activeTabCloseHighlight, QColor(QStringLiteral("#d2d2d2")));
    QCOMPARE(colors.inactiveTabCloseHighlight, QColor(QStringLiteral("#b9b9b9")));
    QCOMPARE(colors.tabMenuArrow, QColor(QStringLiteral("#1e1e1e")));
    QCOMPARE(colors.tabMenuHighlight, QColor(QStringLiteral("#d2d2d2")));
    QCOMPARE(colors.scrollArrow, QColor(QStringLiteral("#282828")));
    QCOMPARE(colors.scrollArrowHighlight, QColor(QStringLiteral("#d2d2d2")));
    QCOMPARE(colors.newTabGlyph, QColor(QStringLiteral("#1e1e1e")));
    QCOMPARE(colors.newTabHighlight, QColor(QStringLiteral("#d2d2d2")));
    QCOMPARE(colors.windowButtonGlyph, QColor(QStringLiteral("#1e1e1e")));
    QCOMPARE(colors.windowButtonHighlight, QColor(QStringLiteral("#d4d4d4")));
    QCOMPARE(colors.closeWindowButtonHighlight, QColor(QStringLiteral("#e81123")));
    QCOMPARE(colors.closeWindowButtonHighlightedGlyph, QColor(QStringLiteral("#ffffff")));
}

void MainWindowTests::titleBarColorsCanBeConfiguredIndependently() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.addUntitledDocument();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>(QStringLiteral("titleBar"));
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* settingsAction = window.findChild<QAction*>(QStringLiteral("settingsAction"));
    auto* windowChrome = window.findChild<QWidget*>(QStringLiteral("windowChrome"));
    QVERIFY(titleBar != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(settingsAction != nullptr);
    QVERIFY(windowChrome != nullptr);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    settingsAction->trigger();
    QCoreApplication::processEvents();
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(settings != nullptr);
    QTRY_VERIFY(settings->isVisible());
    auto* openColors =
        settings->findChild<QPushButton*>(QStringLiteral("settingsTitleBarColorsButton"));
    QVERIFY(openColors != nullptr);

    const QColor dialogSelectedColor(41, 73, 109);
    bool colorDialogInspected = false;
    bool pickerAccepted = false;
    QTimer::singleShot(0, settings, [&] {
        auto* colorsDialog = settings->findChild<QWidget*>(QStringLiteral("titleBarColorDialog"));
        QVERIFY(colorsDialog != nullptr);
        QCOMPARE(colorsDialog->windowTitle(), QString::fromUtf8("Цвета панели заголовка"));
        QStringList roles;
        for (QPushButton* button : colorsDialog->findChildren<QPushButton*>()) {
            const QString role = button->property("notexTitleBarColorRole").toString();
            if (!role.isEmpty()) {
                roles.append(role);
            }
        }
        QCOMPARE(roles.size(), 19);
        roles.removeDuplicates();
        QCOMPARE(roles.size(), 19);
        QVERIFY(!roles.contains(QStringLiteral("navigationSeparator")));
        auto* windowGlyphColorButton = colorsDialog->findChild<QPushButton*>(
            QStringLiteral("titleBarColorButton_windowButtonGlyph"));
        QVERIFY(windowGlyphColorButton != nullptr);
        QCOMPARE(windowGlyphColorButton->accessibleName(),
                 QString::fromUtf8("Выбрать цвет: Цвет значков кнопок окна"));

        auto* panelColorButton = colorsDialog->findChild<QPushButton*>(
            QStringLiteral("titleBarColorButton_panelBackground"));
        QVERIFY(panelColorButton != nullptr);
        QTimer::singleShot(0, colorsDialog, [&] {
            auto* picker = notex::test::activeSettingsEditor<notex::ui::SettingsColorEditor>();
            QVERIFY(picker != nullptr);
            QVERIFY(!picker->isWindow());
            picker->setCurrentColor(dialogSelectedColor);
            notex::test::applySettingsEditor(picker, true);
            pickerAccepted = true;
        });
        QVERIFY(notex::test::openAdvancedSettingsColor(panelColorButton));
        QCoreApplication::processEvents();
        QCOMPARE(titleBar->colorScheme().panelBackground, dialogSelectedColor);
        QVERIFY(panelColorButton->text().contains(dialogSelectedColor.name().toUpper()));
        notex::test::applySettingsEditor(colorsDialog, true);
        colorDialogInspected = true;
    });
    openColors->click();
    QCoreApplication::processEvents();
    QVERIFY(colorDialogInspected);
    QVERIFY(pickerAccepted);
    window.returnToEditor();
    QCOMPARE(windowChrome->palette().color(QPalette::Window), dialogSelectedColor);

    notex::ui::TitleBarColorScheme colors = titleBar->colorScheme();
    colors.panelBackground = QColor(101, 102, 103);
    colors.activeTabBackground = QColor(104, 105, 106);
    colors.inactiveTabBackground = QColor(107, 108, 109);
    colors.inactiveTabHighlight = QColor(110, 111, 112);
    colors.tabSeparator = QColor(113, 114, 115);
    colors.activeTabText = QColor(119, 120, 121);
    colors.inactiveTabText = QColor(122, 123, 124);
    colors.activeTabCloseGlyph = QColor(125, 126, 127);
    colors.inactiveTabCloseGlyph = QColor(128, 129, 130);
    colors.activeTabCloseHighlight = QColor(131, 132, 133);
    colors.inactiveTabCloseHighlight = QColor(134, 135, 136);
    colors.tabMenuArrow = QColor(137, 138, 139);
    colors.tabMenuHighlight = QColor(140, 141, 142);
    colors.scrollArrow = QColor(143, 144, 145);
    colors.scrollArrowHighlight = QColor(146, 147, 148);
    colors.newTabGlyph = QColor(149, 150, 151);
    colors.newTabHighlight = QColor(152, 153, 154);
    colors.windowButtonGlyph = QColor(155, 156, 157);
    colors.windowButtonHighlight = QColor(158, 159, 160);
    colors.closeWindowButtonHighlight = QColor(161, 162, 163);
    colors.closeWindowButtonHighlightedGlyph = QColor(164, 165, 166);
    titleBar->setColorScheme(colors);

    QCOMPARE(titleBar->colorScheme().panelBackground, colors.panelBackground);
    QCOMPARE(titleBar->palette().color(QPalette::Window), colors.panelBackground);
    QCOMPARE(windowChrome->palette().color(QPalette::Window), colors.panelBackground);
    QCOMPARE(tabBar->palette().color(QPalette::Window), colors.inactiveTabBackground);
    QCOMPARE(tabBar->palette().color(QPalette::Base), colors.activeTabBackground);
    QCOMPARE(tabBar->palette().color(QPalette::Midlight), colors.inactiveTabHighlight);
    QCOMPARE(tabBar->palette().color(QPalette::Active, QPalette::ButtonText), colors.scrollArrow);
    QCOMPARE(tabBar->activeTabLabelColor(), colors.activeTabText);
    QCOMPARE(tabBar->inactiveTabLabelColor(), colors.inactiveTabText);
    QCOMPARE(tabBar->property("notexTabSeparatorColor").value<QColor>(), colors.tabSeparator);
    QCOMPARE(tabBar->property("notexInactiveTabSeparatorColor").value<QColor>(),
             colors.tabSeparator);
    QVERIFY(!tabBar->property("notexNavigationSeparatorColor").isValid());

    auto* tabMenuButton = titleBar->findChild<QToolButton*>(QStringLiteral("tabMenuButton"));
    auto* newTabButton = titleBar->findChild<QPushButton*>(QStringLiteral("newTabButton"));
    auto* minimizeButton = titleBar->findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    auto* closeWindowButton = titleBar->findChild<QPushButton*>(QStringLiteral("closeButton"));
    QVERIFY(tabMenuButton != nullptr);
    QVERIFY(newTabButton != nullptr);
    QVERIFY(minimizeButton != nullptr);
    QVERIFY(closeWindowButton != nullptr);
    QCOMPARE(tabMenuButton->property("notexGlyphColor").value<QColor>(), colors.tabMenuArrow);
    QCOMPARE(tabMenuButton->property("notexHoverColor").value<QColor>(), colors.tabMenuHighlight);
    QCOMPARE(newTabButton->property("notexGlyphColor").value<QColor>(), colors.newTabGlyph);
    QCOMPARE(newTabButton->property("notexHoverColor").value<QColor>(), colors.newTabHighlight);
    QCOMPARE(minimizeButton->property("notexGlyphColor").value<QColor>(), colors.windowButtonGlyph);
    QCOMPARE(minimizeButton->property("notexHoverColor").value<QColor>(),
             colors.windowButtonHighlight);
    QCOMPARE(closeWindowButton->property("notexCloseHoverColor").value<QColor>(),
             colors.closeWindowButtonHighlight);
    QCOMPARE(closeWindowButton->property("notexCloseHoverGlyphColor").value<QColor>(),
             colors.closeWindowButtonHighlightedGlyph);

    QWidget* activeCloseButton = tabBar->tabButton(tabBar->currentIndex(), QTabBar::RightSide);
    QWidget* inactiveCloseButton = tabBar->tabButton(0, QTabBar::RightSide);
    QVERIFY(activeCloseButton != nullptr);
    QVERIFY(inactiveCloseButton != nullptr);
    QCOMPARE(activeCloseButton->property("notexGlyphColor").value<QColor>(),
             colors.activeTabCloseGlyph);
    QCOMPARE(activeCloseButton->property("notexHoverColor").value<QColor>(),
             colors.activeTabCloseHighlight);
    QCOMPARE(inactiveCloseButton->property("notexGlyphColor").value<QColor>(),
             colors.inactiveTabCloseGlyph);
    QCOMPARE(inactiveCloseButton->property("notexHoverColor").value<QColor>(),
             colors.inactiveTabCloseHighlight);
    QCOMPARE(tabBar->property("notexScrollArrowHighlightColor").value<QColor>(),
             colors.scrollArrowHighlight);
}

void MainWindowTests::systemPointFontIsConvertedAtApplicationBoundary() {
    [[maybe_unused]] const ApplicationFontRestorer fontRestorer;

    QCOMPARE(notex::ui::logicalPixelSizeFromPoints(9.0), 12);
    QCOMPARE(notex::ui::logicalPixelSizeFromPoints(11.0), 15);
    QCOMPARE(notex::ui::logicalPixelSizeFromPoints(12.0), 16);

    QFont systemFont = QApplication::font();
    systemFont.setPointSizeF(9.0);
    const QString sample = QStringLiteral("NoteX Интерфейс 0123456789");
    const QFontMetricsF pointMetrics(systemFont);
    QApplication::setFont(systemFont);
    QCOMPARE(QApplication::font().pixelSize(), -1);
    QCOMPARE(QApplication::font().pointSizeF(), 9.0);

    notex::ui::applyLogicalPixelApplicationFont(*qApp);

    const QFont applicationFont = QApplication::font();
    QCOMPARE(applicationFont.family(), systemFont.family());
    QCOMPARE(applicationFont.styleName(), systemFont.styleName());
    QCOMPARE(applicationFont.weight(), systemFont.weight());
    QCOMPARE(applicationFont.italic(), systemFont.italic());
    QCOMPARE(applicationFont.stretch(), systemFont.stretch());
    QCOMPARE(applicationFont.letterSpacing(), systemFont.letterSpacing());
    QCOMPARE(applicationFont.wordSpacing(), systemFont.wordSpacing());
    QCOMPARE(applicationFont.pixelSize(), 12);
    QCOMPARE(applicationFont.pointSizeF(), -1.0);
    QVERIFY(usesGrayscaleTextAntialiasing(applicationFont));
    const QFontMetricsF pixelMetrics(applicationFont);
    QVERIFY(qAbs(pixelMetrics.height() - pointMetrics.height()) <= 1.0);
    const qreal pointAdvance = pointMetrics.horizontalAdvance(sample);
    QVERIFY(qAbs(pixelMetrics.horizontalAdvance(sample) - pointAdvance) / pointAdvance <= 0.03);
}

void MainWindowTests::managedFontConversionPreservesVisualMetrics() {
    QFont previousEditorFont(QStringLiteral("Consolas"));
    previousEditorFont.setPointSizeF(12.0);
    previousEditorFont.setWeight(QFont::Normal);
    previousEditorFont.setStyleName(QStringLiteral("Regular"));

    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    const QFontMetricsF previousMetrics(previousEditorFont, editor);
    const QFontMetricsF pixelMetrics(editor->font(), editor);

    QCOMPARE(editor->font().family(), previousEditorFont.family());
    QCOMPARE(editor->font().pixelSize(), 16);
    QCOMPARE(editor->font().pointSizeF(), -1.0);
    QVERIFY(usesGrayscaleTextAntialiasing(editor->font()));
    QVERIFY(qAbs(pixelMetrics.height() - previousMetrics.height()) <= 1.0);
    const QString sample = QStringLiteral("NoteX Пример 0123456789");
    const qreal previousAdvance = previousMetrics.horizontalAdvance(sample);
    const qreal pixelAdvance = pixelMetrics.horizontalAdvance(sample);
    QVERIFY(qAbs(pixelAdvance - previousAdvance) / previousAdvance <= 0.03);
}

void MainWindowTests::fontDialogSelectsLogicalPixelsDirectly() {
    QFont initialFont = QApplication::font();
    initialFont.setPixelSize(15);
    initialFont.setHintingPreference(QFont::PreferVerticalHinting);

    notex::ui::LogicalPixelFontEditor dialog(initialFont);
    dialog.setWindowTitle(QString::fromUtf8("Шрифт интерфейса"));
    auto* sizeSpinBox = dialog.findChild<QSpinBox*>(QStringLiteral("fontPixelSizeSpinBox"));
    auto* hintingComboBox = dialog.findChild<QComboBox*>(QStringLiteral("fontHintingComboBox"));
    auto* previewLabel = dialog.findChild<QLabel*>(QStringLiteral("fontPreviewLabel"));
    QVERIFY(sizeSpinBox != nullptr);
    QVERIFY(hintingComboBox != nullptr);
    QVERIFY(previewLabel != nullptr);
    QCOMPARE(sizeSpinBox->suffix(), QStringLiteral(" px"));
    QCOMPARE(sizeSpinBox->value(), 15);
    QCOMPARE(dialog.currentFont().pixelSize(), 15);
    QCOMPARE(dialog.currentFont().pointSizeF(), -1.0);
    QVERIFY(usesGrayscaleTextAntialiasing(dialog.currentFont()));
    QCOMPARE(hintingComboBox->count(), 4);
    QCOMPARE(hintingComboBox->currentData().toInt(),
             static_cast<int>(QFont::PreferVerticalHinting));
    const QList<QFont::HintingPreference> hintingPreferences{
        QFont::PreferDefaultHinting, QFont::PreferNoHinting, QFont::PreferVerticalHinting,
        QFont::PreferFullHinting};
    for (const QFont::HintingPreference preference : hintingPreferences) {
        const int index = hintingComboBox->findData(static_cast<int>(preference));
        QVERIFY(index >= 0);
        QVERIFY(!hintingComboBox->itemData(index, Qt::ToolTipRole).toString().isEmpty());
        hintingComboBox->setCurrentIndex(index);
        QCOMPARE(dialog.currentFont().hintingPreference(), preference);
        QCOMPARE(previewLabel->font().hintingPreference(), preference);
        QVERIFY(usesGrayscaleTextAntialiasing(dialog.currentFont()));
        QVERIFY(usesGrayscaleTextAntialiasing(previewLabel->font()));
    }

    sizeSpinBox->setValue(19);
    QCOMPARE(dialog.currentFont().pixelSize(), 19);
    QCOMPARE(dialog.currentFont().pointSizeF(), -1.0);
    QCOMPARE(previewLabel->font().pixelSize(), 19);
    QCOMPARE(previewLabel->font().pointSizeF(), -1.0);

    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    bool expectedDprIsValid = false;
    const qreal expectedDpr =
        qEnvironmentVariable("NOTEX_EXPECTED_DPR").toDouble(&expectedDprIsValid);
    if (expectedDprIsValid) {
        QVERIFY(qAbs(dialog.devicePixelRatioF() - expectedDpr) <= 0.01);
    }
    QVERIFY(dialog.size().expandedTo(dialog.minimumSizeHint()) == dialog.size());
    for (QLabel* label : dialog.findChildren<QLabel*>()) {
        if (!label->isVisible() || label->text().isEmpty()) {
            continue;
        }
        const QFontMetricsF metrics(label->font(), label);
        QString renderedText = label->text();
        renderedText.remove(QLatin1Char('&'));
        QVERIFY(metrics.height() <= label->contentsRect().height() + 1.0);
        QVERIFY2(metrics.horizontalAdvance(renderedText) <= label->contentsRect().width() + 1.0,
                 qPrintable(QStringLiteral("%1: text=%2, available=%3")
                                .arg(renderedText)
                                .arg(metrics.horizontalAdvance(renderedText))
                                .arg(label->contentsRect().width())));
    }
}

void MainWindowTests::fontDialogSeparatesSegoeVariableOpticalFamilies() {
    const QString baseFamily = QStringLiteral("Segoe UI Variable");
    QFont initialFont(baseFamily);
    initialFont.setStyleName(QStringLiteral("Regular Display"));
    initialFont.setVariableAxis(QFont::Tag("opsz"), 36.0F);
    initialFont.setVariableAxis(QFont::Tag("wght"), 400.0F);
    initialFont.setPixelSize(12);

    notex::ui::LogicalPixelFontEditor dialog(initialFont);
    auto* familyComboBox = dialog.findChild<QComboBox*>(QStringLiteral("fontFamilyComboBox"));
    auto* styleComboBox = dialog.findChild<QComboBox*>(QStringLiteral("fontStyleComboBox"));
    auto* previewLabel = dialog.findChild<QLabel*>(QStringLiteral("fontPreviewLabel"));
    QVERIFY(familyComboBox != nullptr);
    QVERIFY(styleComboBox != nullptr);
    QVERIFY(previewLabel != nullptr);

    const QString displayFamily = QStringLiteral("Segoe UI Variable Display");
    const QString smallFamily = QStringLiteral("Segoe UI Variable Small");
    const QString textFamily = QStringLiteral("Segoe UI Variable Text");
    QSet<QString> shownFamilies;
    QStringList segoeVariants;
    for (int index = 0; index < familyComboBox->count(); ++index) {
        const QString caption = familyComboBox->itemText(index);
        QVERIFY2(!shownFamilies.contains(caption.toCaseFolded()), qPrintable(caption));
        shownFamilies.insert(caption.toCaseFolded());
        if (caption.startsWith(baseFamily, Qt::CaseInsensitive))
            segoeVariants.append(caption);
    }
    if (!QFontDatabase::hasFamily(baseFamily)) {
        QVERIFY(segoeVariants.isEmpty());
        return;
    }
    QCOMPARE(segoeVariants, QStringList({displayFamily, smallFamily, textFamily}));
    QCOMPARE(familyComboBox->currentText(), displayFamily);

    const QStringList expectedStyles{QStringLiteral("Light"), QStringLiteral("Semilight"),
                                     QStringLiteral("Regular"), QStringLiteral("Semibold"),
                                     QStringLiteral("Bold")};
    QStringList actualStyles;
    for (int index = 0; index < styleComboBox->count(); ++index) {
        actualStyles.append(styleComboBox->itemText(index));
    }
    QCOMPARE(actualStyles, expectedStyles);
    QCOMPARE(styleComboBox->currentText(), QStringLiteral("Regular"));
    QCOMPARE(dialog.currentFont().family(), baseFamily);
    QCOMPARE(dialog.currentFont().variableAxisValue(QFont::Tag("opsz")), 36.0F);
    QCOMPARE(dialog.currentFont().variableAxisValue(QFont::Tag("wght")), 400.0F);

    familyComboBox->setCurrentIndex(familyComboBox->findText(smallFamily, Qt::MatchFixedString));
    QCOMPARE(styleComboBox->currentText(), QStringLiteral("Regular"));
    QCOMPARE(dialog.currentFont().styleName(), QStringLiteral("Regular Small"));
    QCOMPARE(dialog.currentFont().variableAxisValue(QFont::Tag("opsz")), 8.0F);

    styleComboBox->setCurrentIndex(
        styleComboBox->findText(QStringLiteral("Semilight"), Qt::MatchFixedString));
    QCOMPARE(dialog.currentFont().weight(), static_cast<QFont::Weight>(350));
    QCOMPARE(dialog.currentFont().variableAxisValue(QFont::Tag("wght")), 350.0F);

    familyComboBox->setCurrentIndex(familyComboBox->findText(textFamily, Qt::MatchFixedString));
    QCOMPARE(styleComboBox->currentText(), QStringLiteral("Semilight"));
    QCOMPARE(dialog.currentFont().styleName(), QStringLiteral("Semilight Text"));
    QCOMPARE(dialog.currentFont().variableAxisValue(QFont::Tag("opsz")), 10.5F);
    QCOMPARE(previewLabel->font(), dialog.currentFont());

    notex::ui::LogicalPixelFontEditor reopenedDialog(dialog.currentFont());
    auto* reopenedFamilyComboBox =
        reopenedDialog.findChild<QComboBox*>(QStringLiteral("fontFamilyComboBox"));
    auto* reopenedStyleComboBox =
        reopenedDialog.findChild<QComboBox*>(QStringLiteral("fontStyleComboBox"));
    QVERIFY(reopenedFamilyComboBox != nullptr);
    QVERIFY(reopenedStyleComboBox != nullptr);
    QCOMPARE(reopenedFamilyComboBox->currentText(), textFamily);
    QCOMPARE(reopenedStyleComboBox->currentText(), QStringLiteral("Semilight"));
}

void MainWindowTests::fontColorPickerPreviewsAndCancels() {
    notex::ui::LogicalPixelFontEditor dialog(QApplication::font());
    const QColor initialColor(QStringLiteral("#183b65"));
    const QColor selectedColor(QStringLiteral("#96213b"));
    dialog.setCurrentColor(initialColor);
    auto* button = dialog.findChild<QPushButton*>(QStringLiteral("fontColorButton"));
    auto* preview = dialog.findChild<QLabel*>(QStringLiteral("fontPreviewLabel"));
    QVERIFY(button != nullptr);
    QVERIFY(preview != nullptr);
    QCOMPARE(preview->palette().color(QPalette::WindowText), initialColor);

    bool pickerOpened = false;
    QTimer::singleShot(0, &dialog, [&] {
        auto* picker = notex::test::activeSettingsEditor<notex::ui::SettingsColorEditor>();
        if (!picker) {
            return;
        }
        pickerOpened = true;
        QCOMPARE(picker->currentColor(), initialColor);
        picker->setCurrentColor(selectedColor);
        notex::test::applySettingsEditor(picker);
    });
    QVERIFY(notex::test::openAdvancedSettingsColor(button));
    QCoreApplication::processEvents();
    QVERIFY(pickerOpened);
    QCOMPARE(dialog.currentColor(), selectedColor);
    QCOMPARE(preview->palette().color(QPalette::WindowText), selectedColor);
    QVERIFY(button->text().contains(selectedColor.name().toUpper()));

    QTimer::singleShot(0, &dialog, [&] {
        if (auto* picker = notex::test::activeSettingsEditor<notex::ui::SettingsColorEditor>()) {
            picker->setCurrentColor(Qt::green);
            notex::test::closeSettingsEditor(picker);
        }
    });
    QVERIFY(notex::test::openAdvancedSettingsColor(button));
    QCoreApplication::processEvents();
    QCOMPARE(dialog.currentColor(), selectedColor);
    QCOMPARE(preview->palette().color(QPalette::WindowText), selectedColor);
}

void MainWindowTests::fontColorsCanBeSelectedIndependently() {
    notex::ui::MainWindow window;
    auto* firstEditor = window.addUntitledDocument()->editor();
    firstEditor->setPlainText(QStringLiteral("NoteX — цвет текста"));
    auto* secondEditor = window.addUntitledDocument()->editor();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    auto* menu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    QVERIFY(tabBar != nullptr);
    QVERIFY(statusBar != nullptr);
    QVERIFY(settings != nullptr);
    QVERIFY(menu != nullptr);
    menu->ensurePolished();

    const QPalette initialApplicationPalette = QApplication::palette();
    const QFont initialApplicationFont = QApplication::font();
    const QColor initialMenuColor = notex::ui::contextMenuTextColor(*qApp);
    const QFont initialMenuFont = notex::ui::contextMenuFont(*qApp);
    const auto restoreApplication = qScopeGuard([&] {
        QApplication::setPalette(initialApplicationPalette);
        QApplication::setFont(initialApplicationFont);
        notex::ui::setContextMenuTextColor(*qApp, initialMenuColor);
        notex::ui::setContextMenuFont(*qApp, initialMenuFont);
    });

    const QStringList actions{QStringLiteral("fontAction"),
                              QStringLiteral("activeTabFontAction"),
                              QStringLiteral("inactiveTabFontAction"),
                              QStringLiteral("statusBarFontAction"),
                              QStringLiteral("contextMenuFontAction"),
                              QStringLiteral("interfaceFontAction")};
    const QList<QColor> colors{
        QColor(QStringLiteral("#96213b")), QColor(QStringLiteral("#155ca8")),
        QColor(QStringLiteral("#8a4f17")), QColor(QStringLiteral("#267137")),
        QColor(QStringLiteral("#734395")), QColor(QStringLiteral("#984815"))};
    const auto currentColors = [&] {
        return QList<QColor>{firstEditor->palette().color(QPalette::Text),
                             tabBar->activeTabLabelColor(),
                             tabBar->inactiveTabLabelColor(),
                             statusBar->palette().color(QPalette::WindowText),
                             menu->palette().color(QPalette::ButtonText),
                             QApplication::palette().color(QPalette::WindowText)};
    };
    QList<QColor> expectedColors = currentColors();
    for (qsizetype index = 0; index < actions.size(); ++index) {
        auto* action = window.findChild<QAction*>(actions.at(index));
        QVERIFY(action != nullptr);
        bool dialogOpened = false;
        QTimer::singleShot(0, &window, [&] {
            auto* dialog = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
            if (!dialog) {
                return;
            }
            dialogOpened = true;
            QCOMPARE(dialog->currentColor(), expectedColors.at(index));
            dialog->setCurrentColor(colors.at(index));
            QCOMPARE(currentColors(), expectedColors);
            notex::test::applySettingsEditor(dialog);
        });
        action->trigger();
        QCoreApplication::processEvents();
        QVERIFY(dialogOpened);
        expectedColors[index] = colors.at(index);
        QCoreApplication::processEvents();
        QCOMPARE(currentColors(), expectedColors);

        dialogOpened = false;
        QTimer::singleShot(0, &window, [&] {
            auto* dialog = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
            if (!dialog) {
                return;
            }
            dialogOpened = true;
            QCOMPARE(dialog->currentColor(), colors.at(index));
            dialog->setCurrentColor(Qt::cyan);
            QFont font = dialog->currentFont();
            font.setPixelSize(font.pixelSize() + 1);
            dialog->setCurrentFont(font);
            notex::test::closeSettingsEditor(dialog);
        });
        action->trigger();
        QCoreApplication::processEvents();
        QVERIFY(dialogOpened);
        QCOMPARE(currentColors(), expectedColors);
    }

    QCOMPARE(secondEditor->palette().color(QPalette::Text), colors.at(0));
    settings = window.settingsPage();
    QCOMPARE(settings->palette().color(QPalette::WindowText), QColor(30, 30, 30));
    auto* newEditor = window.addUntitledDocument()->editor();
    QCOMPARE(newEditor->palette().color(QPalette::Text), colors.at(0));
    QCOMPARE(tabBar->activeTabLabelColor(), colors.at(1));
    QCOMPARE(tabBar->inactiveTabLabelColor(), colors.at(2));
    for (QLabel* label : statusBar->findChildren<QLabel*>()) {
        QCOMPARE(label->palette().color(QPalette::WindowText), colors.at(3));
    }
    QMenu newMenu(&window);
    newMenu.addAction(QStringLiteral("Новый пункт"));
    newMenu.ensurePolished();
    QCOMPARE(newMenu.palette().color(QPalette::ButtonText), colors.at(4));
    QCOMPARE(newMenu.palette().color(QPalette::Disabled, QPalette::ButtonText),
             initialApplicationPalette.color(QPalette::Disabled, QPalette::ButtonText));
    QCOMPARE(firstEditor->toPlainText(), QStringLiteral("NoteX — цвет текста"));
    QCOMPARE(firstEditor->palette().color(QPalette::HighlightedText),
             initialApplicationPalette.color(QPalette::HighlightedText));

    notex::ui::MainWindow newWindow;
    auto* newWindowEditor = newWindow.addUntitledDocument()->editor();
    QCOMPARE(newWindowEditor->palette().color(QPalette::Text), QColor(QStringLiteral("#0b0b0b")));
    const auto* newWindowTabBar = newWindow.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(newWindowTabBar != nullptr);
    QCOMPARE(newWindowTabBar->activeTabLabelColor(), QColor(QStringLiteral("#232323")));
    QCOMPARE(newWindowTabBar->inactiveTabLabelColor(), QColor(40, 40, 40));
    QCOMPARE(newWindow.palette().color(QPalette::WindowText), colors.at(5));

    newEditor->setPlainText(QStringLiteral("Образец цвета NoteX"));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto* overlay = window.findChild<QWidget*>(QStringLiteral("tabTransitionOverlay"));
    QTRY_VERIFY(!overlay || !overlay->isVisible());
    const auto containsTextColor = [](QWidget* widget, const QColor& color) {
        const QImage frame = widget->grab().toImage();
        int matchingPixels = 0;
        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) {
                const QColor pixel = frame.pixelColor(x, y);
                if (qAbs(pixel.red() - color.red()) <= 12 &&
                    qAbs(pixel.green() - color.green()) <= 12 &&
                    qAbs(pixel.blue() - color.blue()) <= 12 && ++matchingPixels >= 10) {
                    return true;
                }
            }
        }
        return false;
    };
    QVERIFY(containsTextColor(newEditor->viewport(), colors.at(0)));
    QVERIFY(containsTextColor(tabBar, colors.at(1)));
    QVERIFY(containsTextColor(tabBar, colors.at(2)));
    QVERIFY(containsTextColor(statusBar, colors.at(3)));
    newMenu.popup(window.mapToGlobal(QPoint(200, 100)));
    QTRY_VERIFY(newMenu.isVisible());
    QVERIFY(containsTextColor(&newMenu, colors.at(4)));
    newMenu.hide();
    settings = window.settingsPage();
    notex::test::showEmbeddedSettingsPage(settings);
    QVERIFY(QTest::qWaitForWindowExposed(settings));
    QVERIFY(containsTextColor(settings, QColor(30, 30, 30)));

    const QString frameDirectory = qEnvironmentVariable("NOTEX_FONT_FRAME_DIR");
    if (!frameDirectory.isEmpty()) {
        QDir directory(frameDirectory);
        QVERIFY(directory.mkpath(QStringLiteral(".")));
        QVERIFY(window.grab().save(directory.filePath(QStringLiteral("font-colors.png"))));
        notex::ui::LogicalPixelFontEditor preview(tabBar->activeTabLabelFont());
        preview.setWindowTitle(QStringLiteral("Шрифт активной вкладки"));
        preview.setCurrentColor(colors.at(1));
        preview.show();
        QVERIFY(QTest::qWaitForWindowExposed(&preview));
        QVERIFY(preview.grab().save(directory.filePath(QStringLiteral("font-dialog.png"))));
    }
}

void MainWindowTests::lineNumberFontCanBeSelectedIndependently() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* firstEditor = window.addUntitledDocument()->editor();
    notex::ui::TextEditor* secondEditor = window.addUntitledDocument()->editor();
    auto* action = window.findChild<QAction*>(QStringLiteral("lineNumberFontAction"));
    QVERIFY(action != nullptr);
    const QColor selectedColor(QStringLiteral("#7842a1"));

    auto* defaultNumberArea = firstEditor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QVERIFY(defaultNumberArea != nullptr);
    QCOMPARE(defaultNumberArea->font().family(), QStringLiteral("Consolas"));
    QCOMPARE(defaultNumberArea->font().styleName(), QStringLiteral("Regular"));
    QCOMPARE(defaultNumberArea->font().pixelSize(), 16);
    QCOMPARE(defaultNumberArea->font().hintingPreference(), QFont::PreferVerticalHinting);
    QCOMPARE(defaultNumberArea->palette().color(QPalette::PlaceholderText),
             QColor(QStringLiteral("#787878")));

    bool accepted = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
        if (!dialog) {
            return;
        }
        QFont selected = dialog->currentFont();
        selected.setPixelSize(22);
        dialog->setCurrentFont(selected);
        dialog->setCurrentColor(selectedColor);
        accepted = true;
        notex::test::applySettingsEditor(dialog);
    });
    action->trigger();
    QCoreApplication::processEvents();
    QVERIFY(accepted);

    for (notex::ui::TextEditor* editor : {firstEditor, secondEditor}) {
        auto* numberArea = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
        QVERIFY(numberArea != nullptr);
        QCOMPARE(editor->font().pixelSize(), 16);
        QCOMPARE(numberArea->font().pixelSize(), 22);
        QCOMPARE(numberArea->palette().color(QPalette::PlaceholderText), selectedColor);
    }

    auto* newEditor = window.addUntitledDocument()->editor();
    auto* newNumberArea = newEditor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QVERIFY(newNumberArea != nullptr);
    QCOMPARE(newNumberArea->font().pixelSize(), 22);
    QCOMPARE(newNumberArea->palette().color(QPalette::PlaceholderText), selectedColor);

    auto* editorFontAction = window.findChild<QAction*>(QStringLiteral("fontAction"));
    QVERIFY(editorFontAction != nullptr);
    bool editorFontAccepted = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
        if (!dialog) {
            return;
        }
        QFont selected = dialog->currentFont();
        selected.setPixelSize(18);
        dialog->setCurrentFont(selected);
        editorFontAccepted = true;
        notex::test::applySettingsEditor(dialog);
    });
    editorFontAction->trigger();
    QCoreApplication::processEvents();
    QVERIFY(editorFontAccepted);
    QCOMPARE(firstEditor->font().pixelSize(), 18);
    QCOMPARE(newNumberArea->font().pixelSize(), 22);
    QCOMPARE(newNumberArea->palette().color(QPalette::PlaceholderText), selectedColor);

    QAction* zoomIn = window.property("zoomInAction").value<QAction*>();
    QVERIFY(zoomIn != nullptr);
    zoomIn->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(firstEditor->font().pixelSize(), 20);
    QCOMPARE(newNumberArea->font().pixelSize(), 24);
    QCOMPARE(newNumberArea->palette().color(QPalette::PlaceholderText), selectedColor);
}

void MainWindowTests::unhintedInterfaceFontPreservesGlyphProportions() {
    QFont font = QApplication::font();
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setPixelSize(11);

    const QString sample = QStringLiteral("NoteX Интерфейс 0123456789");
    const QFontMetricsF baseMetrics(font);
    const qreal baseAspect = baseMetrics.horizontalAdvance(sample) / baseMetrics.height();
    const qreal baseAdvancePerPixel = baseMetrics.horizontalAdvance(sample) / font.pixelSize();
    const qreal baseHeightPerPixel = baseMetrics.height() / font.pixelSize();
    for (int pixelSize = 11; pixelSize <= 40; ++pixelSize) {
        font.setPixelSize(pixelSize);
        const QFontMetricsF metrics(font);
        QCOMPARE(font.hintingPreference(), QFont::PreferNoHinting);
        const qreal aspectDelta =
            qAbs(metrics.horizontalAdvance(sample) / metrics.height() - baseAspect);
        QVERIFY2(aspectDelta <= 0.03,
                 qPrintable(QStringLiteral("Размер %1 px, отклонение пропорций %2")
                                .arg(pixelSize)
                                .arg(aspectDelta, 0, 'f', 4)));
        QVERIFY(qAbs(metrics.horizontalAdvance(sample) / pixelSize - baseAdvancePerPixel) <= 0.03);
        QVERIFY(qAbs(metrics.height() / pixelSize - baseHeightPerPixel) <= 0.01);
    }
}

void MainWindowTests::interfaceFontDoesNotChangeEditorFont() {
    [[maybe_unused]] const ApplicationFontRestorer fontRestorer;
    const QFont originalApplicationFont = QApplication::font();

    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    const QFont editorFont = editor->font();
    QVERIFY(tabBar != nullptr);
    const QFont tabLayoutFont = tabBar->font();
    const QFont activeTabVisualFont = tabBar->activeTabLabelFont();
    const QFont inactiveTabVisualFont = tabBar->inactiveTabLabelFont();

    QFont interfaceFont = originalApplicationFont;
    QVERIFY(originalApplicationFont.pixelSize() > 0);
    QCOMPARE(originalApplicationFont.pointSizeF(), -1.0);
    interfaceFont.setPixelSize(originalApplicationFont.pixelSize() + 2);
    QApplication::setFont(interfaceFont);
    QCoreApplication::processEvents();

    QCOMPARE(window.font().pixelSize(), interfaceFont.pixelSize());
    QCOMPARE(editor->font(), editorFont);
    QCOMPARE(tabBar->font(), tabLayoutFont);
    QCOMPARE(tabBar->activeTabLabelFont(), activeTabVisualFont);
    QCOMPARE(tabBar->inactiveTabLabelFont(), inactiveTabVisualFont);
}

void MainWindowTests::interfaceFontSelectionNormalizesWidth() {
    [[maybe_unused]] const ApplicationFontRestorer fontRestorer;

    QFont stretchedFont = QApplication::font();
    stretchedFont.setPixelSize(15);
    stretchedFont.setStretch(QFont::Expanded);
    stretchedFont.setLetterSpacing(QFont::PercentageSpacing, 130.0);
    stretchedFont.setWordSpacing(4.0);
    stretchedFont.setVariableAxis(QFont::Tag("wdth"), 125.0F);
    stretchedFont.setHintingPreference(QFont::PreferVerticalHinting);

    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* interfaceFontAction = window.findChild<QAction*>(QStringLiteral("interfaceFontAction"));
    auto* menu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    QVERIFY(interfaceFontAction != nullptr);
    QVERIFY(menu != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(statusBar != nullptr);
    menu->ensurePolished();
    const QFont menuVisualFont = menu->property("notexMenuVisualFont").value<QFont>();
    const QFont tabLayoutFont = tabBar->font();
    const QFont activeTabVisualFont = tabBar->activeTabLabelFont();
    const QFont inactiveTabVisualFont = tabBar->inactiveTabLabelFont();
    const QFont statusFont = statusBar->font();

    bool dialogAccepted = false;
    QTimer::singleShot(0, &window, [&] {
        for (QWidget* widget : QApplication::allWidgets()) {
            auto* dialog = qobject_cast<notex::ui::LogicalPixelFontEditor*>(widget);
            if (!dialog || !dialog->isVisibleTo(dialog->window())) {
                continue;
            }

            dialog->setCurrentFont(stretchedFont);
            dialogAccepted = true;
            notex::test::applySettingsEditor(dialog);
            return;
        }
    });
    interfaceFontAction->trigger();
    QCoreApplication::processEvents();

    QVERIFY(dialogAccepted);
    const QFont appliedFont = QApplication::font();
    QCOMPARE(appliedFont.pixelSize(), 15);
    QCOMPARE(appliedFont.pointSizeF(), -1.0);
    QCOMPARE(appliedFont.hintingPreference(), QFont::PreferVerticalHinting);
    QCOMPARE(appliedFont.family(), stretchedFont.family());
    QCOMPARE(appliedFont.weight(), stretchedFont.weight());
    QCOMPARE(appliedFont.italic(), stretchedFont.italic());
    QVERIFY(qAbs(QFontMetricsF(appliedFont, &window).height() -
                 QFontMetricsF(stretchedFont, &window).height()) <= 1.0);
    QCOMPARE(appliedFont.stretch(), static_cast<int>(QFont::Unstretched));
    QCOMPARE(appliedFont.letterSpacing(), 100.0);
    QCOMPARE(appliedFont.wordSpacing(), 0.0);
    QVERIFY(!appliedFont.isVariableAxisSet(QFont::Tag("wdth")));
    QCOMPARE(editor->font().pixelSize(), 16);
    QCOMPARE(menu->property("notexMenuVisualFont").value<QFont>(), menuVisualFont);
    QCOMPARE(tabBar->font(), tabLayoutFont);
    QCOMPARE(tabBar->activeTabLabelFont(), activeTabVisualFont);
    QCOMPARE(tabBar->inactiveTabLabelFont(), inactiveTabVisualFont);
    QCOMPARE(statusBar->font(), statusFont);
    QCOMPARE(statusBar->property("notexStatusBarVisualFont").value<QFont>(), statusFont);
    for (QLabel* label : statusBar->findChildren<QLabel*>()) {
        QCOMPARE(label->font(), statusFont);
    }
    const QList<QWidget*> interfaceWidgets{
        &window,
        window.findChild<notex::ui::TitleBar*>(),
        window.findChild<notex::ui::CommandBar*>(),
        window.findChild<notex::ui::FindReplaceDialog*>(),
    };
    for (QWidget* widget : interfaceWidgets) {
        QVERIFY(widget != nullptr);
        QTRY_VERIFY2(widget->font().pixelSize() == appliedFont.pixelSize(),
                     qPrintable(QStringLiteral("%1 (%2) сохранил размер %3 вместо %4 px")
                                    .arg(QString::fromLatin1(widget->metaObject()->className()),
                                         widget->objectName())
                                    .arg(widget->font().pixelSize())
                                    .arg(appliedFont.pixelSize())));
    }
    QCOMPARE(notex::test::prepareSettingsControls(window.settingsPage())->font(),
             notex::ui::defaultSegoeFont(14));

    auto* settingsDialog = notex::test::prepareSettingsControls(window.settingsPage());
    auto* findDialog = window.findChild<notex::ui::FindReplaceDialog*>();
    QVERIFY(settingsDialog != nullptr);
    QVERIFY(findDialog != nullptr);
    for (QLineEdit* lineEdit : findDialog->findChildren<QLineEdit*>()) {
        lineEdit->setText(QStringLiteral("NoteX 012345"));
    }
    window.show();
    notex::test::showEmbeddedSettingsPage(settingsDialog);
    findDialog->show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(QTest::qWaitForWindowExposed(settingsDialog));
    QTRY_VERIFY(findDialog->isVisible());

    const auto verifySelectedInterfaceFontFits = [](QWidget* root) {
        for (QLabel* label : root->findChildren<QLabel*>()) {
            if (!label->isVisible() || label->text().isEmpty()) {
                continue;
            }
            const QFontMetricsF metrics(label->font(), label);
            QVERIFY(metrics.height() <= label->contentsRect().height() + 1.0);
            if (!label->wordWrap()) {
                QVERIFY2(metrics.horizontalAdvance(label->text()) <=
                             label->contentsRect().width() + 1.0,
                         qPrintable(label->objectName() + ": " + label->text()));
            }
        }
        for (QAbstractButton* button : root->findChildren<QAbstractButton*>()) {
            if (!button->isVisible() || button->text().isEmpty() ||
                qobject_cast<QToolButton*>(button)) {
                continue;
            }
            const QFontMetricsF metrics(button->font(), button);
            QVERIFY(metrics.height() <= button->contentsRect().height() + 1.0);
            QVERIFY2(metrics.horizontalAdvance(button->text()) <=
                         button->contentsRect().width() + 1.0,
                     qPrintable(QStringLiteral("%1 (%2): text=%3, available=%4")
                                    .arg(QString::fromLatin1(button->metaObject()->className()),
                                         button->text())
                                    .arg(metrics.horizontalAdvance(button->text()))
                                    .arg(button->contentsRect().width())));
        }
        for (QLineEdit* lineEdit : root->findChildren<QLineEdit*>()) {
            if (!lineEdit->isVisible()) {
                continue;
            }
            const QFontMetricsF metrics(lineEdit->font(), lineEdit);
            QVERIFY(metrics.height() <= lineEdit->contentsRect().height() + 1.0);
            QVERIFY(metrics.horizontalAdvance(lineEdit->text()) <=
                    lineEdit->contentsRect().width() + 1.0);
        }
    };
    verifySelectedInterfaceFontFits(&window);
    verifySelectedInterfaceFontFits(settingsDialog);
    verifySelectedInterfaceFontFits(findDialog);
}

void MainWindowTests::managedFontsRemainLogicalAtEffectiveDpr() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    QWidget* lineNumberArea = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* commandBar = window.findChild<notex::ui::CommandBar*>();
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    auto* settingsDialog = notex::test::prepareSettingsControls(window.settingsPage());
    auto* findDialog = window.findChild<notex::ui::FindReplaceDialog*>();
    auto* menu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    QVERIFY(lineNumberArea != nullptr);
    QVERIFY(titleBar != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(commandBar != nullptr);
    QVERIFY(statusBar != nullptr);
    QVERIFY(settingsDialog != nullptr);
    QVERIFY(findDialog != nullptr);
    QVERIFY(menu != nullptr);

    const QFont applicationFont = QApplication::font();
    QVERIFY(applicationFont.pixelSize() > 0);
    QCOMPARE(applicationFont.pointSizeF(), -1.0);
    const QList<QWidget*> interfaceWidgets{
        &window, titleBar, tabBar, commandBar, statusBar, settingsDialog, findDialog,
    };
    for (QWidget* widget : interfaceWidgets) {
        const QFont interfaceFont = widget->font();
        QVERIFY2(interfaceFont.pixelSize() > 0,
                 qPrintable(QStringLiteral("%1 (%2) использует point-based шрифт")
                                .arg(QString::fromLatin1(widget->metaObject()->className()),
                                     widget->objectName())));
        QCOMPARE(interfaceFont.pointSizeF(), -1.0);
    }

    QCOMPARE(editor->font().pixelSize(), 16);
    QCOMPARE(editor->font().pointSizeF(), -1.0);
    QCOMPARE(lineNumberArea->font(), editor->font());

    const QFont statusFont = statusBar->property("notexStatusBarVisualFont").value<QFont>();
    QCOMPARE(statusFont.pixelSize(), 12);
    QCOMPARE(statusFont.pointSizeF(), -1.0);
    QCOMPARE(statusBar->font(), statusFont);

    menu->ensurePolished();
    const QFont menuLayoutFont = menu->property("notexMenuLayoutFont").value<QFont>();
    const QFont menuVisualFont = menu->property("notexMenuVisualFont").value<QFont>();
    QCOMPARE(menu->font(), menuLayoutFont);
    QVERIFY(menuLayoutFont.pixelSize() > 0);
    QCOMPARE(menuLayoutFont.pointSizeF(), -1.0);
    QCOMPARE(menuVisualFont.pixelSize(), 14);
    QCOMPARE(menuVisualFont.pointSizeF(), -1.0);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const qreal effectiveDpr = window.devicePixelRatioF();
    QVERIFY(effectiveDpr >= 1.0);
    bool expectedDprIsValid = false;
    const qreal expectedDpr =
        qEnvironmentVariable("NOTEX_EXPECTED_DPR").toDouble(&expectedDprIsValid);
    if (expectedDprIsValid) {
        QVERIFY(qAbs(effectiveDpr - expectedDpr) <= 0.01);
    }
    QCOMPARE(titleBar->height(), 40);
    QCOMPARE(commandBar->height(), 40);
    QVERIFY(editor->fontMetrics().height() < editor->viewport()->height());
    QVERIFY(titleBar->fontMetrics().height() <= titleBar->height());
    QVERIFY(tabBar->fontMetrics().height() <= tabBar->tabRect(0).height());
    QVERIFY(statusBar->fontMetrics().height() <= statusBar->height());

    const QPixmap editorImage = editor->grab();
    QVERIFY(qAbs(editorImage.devicePixelRatio() - effectiveDpr) <= 0.01);
    QVERIFY(qAbs(editorImage.deviceIndependentSize().width() - editor->width()) <= 0.5);
    QVERIFY(qAbs(editorImage.deviceIndependentSize().height() - editor->height()) <= 0.5);
    QVERIFY(qAbs(editorImage.width() - qRound(editor->width() * effectiveDpr)) <= 1);
    QVERIFY(qAbs(editorImage.height() - qRound(editor->height() * effectiveDpr)) <= 1);

    qInfo().noquote() << QStringLiteral(
                             "DPI_DIAGNOSTIC forcedScale=%1 effectiveDpr=%2 logicalDpi=%3 "
                             "editorPixelSize=%4 editorTextHeight=%5")
                             .arg(qEnvironmentVariable("QT_SCALE_FACTOR", QStringLiteral("system")))
                             .arg(effectiveDpr)
                             .arg(window.screen()->logicalDotsPerInchY())
                             .arg(editor->font().pixelSize())
                             .arg(editor->fontMetrics().height());
}

void MainWindowTests::managedTextFitsInterfaceSurfaces() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    auto* settingsDialog = notex::test::prepareSettingsControls(window.settingsPage());
    auto* findDialog = window.findChild<notex::ui::FindReplaceDialog*>();
    auto* menu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    QVERIFY(statusBar != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(settingsDialog != nullptr);
    QVERIFY(findDialog != nullptr);
    QVERIFY(menu != nullptr);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    notex::test::showEmbeddedSettingsPage(settingsDialog);
    findDialog->show();
    QVERIFY(QTest::qWaitForWindowExposed(settingsDialog));
    QTRY_VERIFY(findDialog->isVisible());

    const auto verifyTextControlsFit = [](QWidget* root) {
        for (QLabel* label : root->findChildren<QLabel*>()) {
            if (label->isVisible() && !label->text().isEmpty()) {
                QVERIFY(label->contentsRect().height() >= label->fontMetrics().height());
            }
        }
        for (QAbstractButton* button : root->findChildren<QAbstractButton*>()) {
            if (button->isVisible() && !button->text().isEmpty()) {
                QVERIFY(button->contentsRect().height() >= button->fontMetrics().height());
            }
        }
        for (QLineEdit* lineEdit : root->findChildren<QLineEdit*>()) {
            if (lineEdit->isVisible()) {
                QVERIFY(lineEdit->contentsRect().height() >= lineEdit->fontMetrics().height());
            }
        }
    };
    verifyTextControlsFit(&window);
    verifyTextControlsFit(settingsDialog);
    verifyTextControlsFit(findDialog);

    QVERIFY(editor->cursorRect().height() >= editor->fontMetrics().height());
    QVERIFY(tabBar->tabRect(0).height() >= tabBar->fontMetrics().height());
    menu->ensurePolished();
    menu->popup(QPoint(200, 200));
    QTRY_VERIFY(menu->isVisible());
    const QFont visualMenuFont = menu->property("notexMenuVisualFont").value<QFont>();
    QVERIFY(menu->actionGeometry(menu->actions().constFirst()).height() >=
            QFontMetrics(visualMenuFont).height());
    menu->hide();
    findDialog->hide();
    settingsDialog->hide();
}

void MainWindowTests::statusBarUsesRequestedGeometry() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* bar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    QVERIFY(bar != nullptr);

    QCOMPARE(bar->property("notexStatusBarHeight").toInt(), 31);
    QCOMPARE(bar->property("notexHighlightHeight").toInt(), 21);
    QCOMPARE(bar->property("notexHighlightTopMargin").toInt(), 5);
    QCOMPARE(bar->property("notexHighlightBottomMargin").toInt(), 5);
    QCOMPARE(bar->property("notexTextTopMargin").toInt(), 11);
    QCOMPARE(bar->property("notexTextBottomMargin").toInt(), 11);
    QCOMPARE(bar->property("notexTextBaseline").toInt(), 20);
    QCOMPARE(bar->property("notexContentVerticalOffset").toInt(), 0);
    QCOMPARE(bar->minimumHeight(), 31);
    QCOMPARE(bar->maximumHeight(), 31);
    QVERIFY(!bar->isSizeGripEnabled());

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE(bar->height(), 31);
}

void MainWindowTests::statusBarShrinksOnlyPath() {
    using namespace notex::ui;
    const auto original = qApp->property(kStatusBarSettingsProperty);
    const auto restore =
        qScopeGuard([&] { qApp->setProperty(kStatusBarSettingsProperty, original); });
    notex::ui::MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.setFilePath(QStringLiteral("Документы/").repeated(18) + QStringLiteral("пример.txt"));
    editor->setPlainText(QStringLiteral("abc def\n").repeated(1200));
    editor->moveCursor(QTextCursor::End);
    auto* bar = window.statusBar();
    auto* path = bar->findChild<QLabel*>(QStringLiteral("filePathLabel"));
    QVERIFY(path);
    window.resize(1150, 510);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::keyClick(editor, Qt::Key_Insert);
    QTRY_COMPARE(bar->findChild<QLabel*>(QStringLiteral("wordCountLabel"))->text(),
                 QStringLiteral("Слов: 2400"));
    QTest::qWait(100);
    const int widePath = path->width();
    QHash<QLabel*, int> widths;
    for (auto* label : bar->findChildren<QLabel*>()) {
        if (label != path && label->isVisible())
            widths.insert(label, label->width());
    }
    QCOMPARE(widths.size(), 8);
    window.resize(1, window.height());
    QTest::qWait(100);
    QVERIFY(bar->grab().save(
        QDir(notex::test::testArtifactDirectory()).filePath(QStringLiteral("status-narrow.png"))));
    QVERIFY(path->width() < widePath);
    QVERIFY(path->contentsRect().width() >=
            path->fontMetrics().horizontalAdvance(QStringLiteral("…file.txt")));
    for (auto it = widths.cbegin(); it != widths.cend(); ++it) {
        QCOMPARE(it.key()->width(), it.value());
        QVERIFY(it.key()->contentsRect().width() >=
                it.key()->fontMetrics().horizontalAdvance(it.key()->text()));
    }
    StatusBarSettings settings;
    settings.pathOnRight = true;
    setStatusBarSettings(*qApp, settings);
    QFont font = bar->font();
    font.setPixelSize(16);
    window.restoreSettings(
        {{QStringLiteral("statusBar"), QVariantMap{{QStringLiteral("font"), font}}}});
    QTRY_COMPARE(path->font().pixelSize(), 16);
    window.resize(1, window.height());
    QTest::qWait(100);
    QVERIFY(bar->grab().save(
        QDir(notex::test::testArtifactDirectory()).filePath(QStringLiteral("status-right.png"))));
    QVERIFY(path->contentsRect().width() >=
            path->fontMetrics().horizontalAdvance(QStringLiteral("…file.txt")));
    for (auto* label : widths.keys()) {
        QVERIFY(label->geometry().right() < path->x());
        QVERIFY(label->contentsRect().width() >=
                label->fontMetrics().horizontalAdvance(label->text()));
    }
}

void MainWindowTests::statusBarLayoutSettings() {
    using namespace notex::ui;
    const auto original = qApp->property(kStatusBarSettingsProperty);
    const auto restore =
        qScopeGuard([&] { qApp->setProperty(kStatusBarSettingsProperty, original); });
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1000, 750);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.showSettingsPage();
    auto* page = window.settingsPage();
    page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"))
        ->setCurrentRow(kAppearanceRow + 4);
    auto* path = page->findChild<QCheckBox*>(QStringLiteral("settingsStatusPath"));
    auto* reload = page->findChild<QCheckBox*>(QStringLiteral("settingsStatusReloadOnClick"));
    QVERIFY(reload && !reload->isChecked());
    reload->click();
    QVERIFY(statusBarSettings(*qApp).reloadOnClick);
    auto* statistics = page->findChild<QCheckBox*>(QStringLiteral("settingsStatusStatistics"));
    auto* format = page->findChild<QCheckBox*>(QStringLiteral("settingsStatusFormat"));
    auto* side = page->findChild<QComboBox*>(QStringLiteral("settingsStatusPathSide"));
    auto* order = page->findChild<QPushButton*>(QStringLiteral("settingsStatusOrderButton"));
    QVERIFY(path && statistics && format && side && order);
    QVERIFY(path->isChecked() && statistics->isChecked() && format->isChecked());
    QCOMPARE(side->currentIndex(), 0);
    auto* pages = page->findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    auto* scroll = qobject_cast<QScrollArea*>(pages->currentWidget());
    QVERIFY(scroll);
    scroll->ensureWidgetVisible(order);
    QTest::qWait(300);
    const QDir output(notex::test::testArtifactDirectory());
    QVERIFY(window.grab().save(output.filePath(QStringLiteral("status-settings.png"))));
    side->activated(1);
    path->click();
    statistics->click();
    format->click();
    MainWindow second;
    auto* editor = second.addUntitledDocument()->editor();
    auto* bar = second.statusBar();
    for (auto* label : bar->findChildren<QLabel*>())
        QVERIFY(label->isHidden());
    path->click();
    statistics->click();
    format->click();
    order->click();
    auto* statsList = page->findChild<QListWidget*>(QStringLiteral("statusStatisticsOrderList"));
    auto* formatList = page->findChild<QListWidget*>(QStringLiteral("statusFormatOrderList"));
    auto* down = page->findChild<QPushButton*>(QStringLiteral("statusFormatMoveDownButton"));
    auto* up = page->findChild<QPushButton*>(QStringLiteral("statusStatisticsMoveUpButton"));
    QVERIFY(statsList && formatList && down && up);
    QCOMPARE(statsList->count(), 5);
    QCOMPARE(formatList->count(), 3);
    QTRY_VERIFY(formatList->isVisible());
    statsList->item(0)->setCheckState(Qt::Unchecked);
    statsList->setCurrentRow(3);
    up->click();
    formatList->item(2)->setCheckState(Qt::Unchecked);
    formatList->setCurrentRow(0);
    down->click();
    QCOMPARE(formatList->currentRow(), 1);
    QTest::qWait(300);
    QVERIFY(window.grab().save(output.filePath(QStringLiteral("status-order.png"))));
    format->click();
    format->click();
    second.show();
    QVERIFY(QTest::qWaitForWindowExposed(&second));
    QTest::keyClick(editor, Qt::Key_Insert);
    QVERIFY(editor->overwriteMode());
    const auto label = [bar](const char* id) {
        return bar->findChild<QLabel*>(QString::fromLatin1(id));
    };
    QVERIFY(label("inputModeLabel")->isHidden());
    QVERIFY(label("zoomLabel")->isHidden());
    QTRY_VERIFY(label("lineEndingLabel")->x() < label("encodingLabel")->x());
    QVERIFY(label("encodingLabel")->x() < label("filePathLabel")->x());
    QVERIFY(label("wordCountLabel")->x() < label("characterCountLabel")->x());
    statistics->click();
    QVERIFY(label("wordCountLabel")->isHidden());
    QVERIFY(label("encodingLabel")->isVisible());
    statistics->click();
    QVERIFY(label("inputModeLabel")->isHidden());
    QVERIFY(label("wordCountLabel")->isVisible());
    path->click();
    QVERIFY(label("filePathLabel")->isHidden());
    QVERIFY(label("positionLabel")->isVisible());
    path->click();
    window.returnToEditor();
    QVERIFY(window.statusBar()->findChild<QLabel*>(QStringLiteral("zoomLabel"))->isHidden());
}

void MainWindowTests::commandBarUsesConfiguredHeight() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* bar = window.findChild<notex::ui::CommandBar*>();
    QVERIFY(bar != nullptr);
    const int expectedHeight = 40;
    QCOMPARE(bar->property("notexCommandBarHeight").toInt(), expectedHeight);
    QCOMPARE(bar->property("notexTopPadding").toInt(), 4);
    QCOMPARE(bar->property("notexBottomPadding").toInt(), 4);
    QCOMPARE(bar->minimumHeight(), expectedHeight);
    QCOMPARE(bar->maximumHeight(), expectedHeight);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE(bar->height(), expectedHeight);
    const QImage barImage = bar->grab().toImage();
    QCOMPARE(barImage.height(), qRound(expectedHeight * barImage.devicePixelRatio()));
    int commandButtonCount = 0;
    const QList<QToolButton*> buttons = bar->findChildren<QToolButton*>();
    for (const QToolButton* button : buttons) {
        if (!button->property("notexCommandButton").toBool()) {
            continue;
        }
        ++commandButtonCount;
        QCOMPARE(button->size(), QSize(32, 32));
        QCOMPARE(button->geometry().top(), 4);
        QCOMPARE(bar->height() - button->geometry().bottom() - 1, 4);
        QCOMPARE(button->iconSize(), QSize(20, 20));
        QCOMPARE((button->height() - button->iconSize().height()) / 2, 6);
        QCOMPARE(button->geometry().center().y(), bar->rect().center().y());
    }
    QCOMPARE(commandButtonCount, 20);

    QVERIFY(bar->styleSheet().contains(QStringLiteral("QToolButton[notexDelayedHover=\"true\"]")));

    const QList<QWidget*> separatorLines = bar->findChildren<QWidget*>();
    int separatorLineCount = 0;
    for (QWidget* separatorLine : separatorLines) {
        if (!separatorLine->property("notexCommandGroupSeparatorLine").toBool()) {
            continue;
        }
        ++separatorLineCount;
        QVERIFY(separatorLine->isVisible());
        const int top = separatorLine->mapTo(bar, QPoint()).y();
        const int bottom = bar->height() - top - separatorLine->height();
        QCOMPARE(top, 14);
        QCOMPARE(bottom, 14);
        const QImage separatorImage = separatorLine->grab().toImage();
        QVERIFY(!separatorImage.isNull());
        QCOMPARE(separatorImage.pixelColor(separatorImage.rect().center()),
                 QColor(QStringLiteral("#b4b4b4")));
        QVERIFY(separatorImage.pixelColor(separatorImage.rect().topLeft()) !=
                QColor(QStringLiteral("#b4b4b4")));
    }
    QCOMPARE(separatorLineCount, 2);
}

void MainWindowTests::commandBarContentUsesRequestedHorizontalPosition() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    auto* bar = window.findChild<notex::ui::CommandBar*>();
    auto* firstButton = window.findChild<QToolButton*>(QStringLiteral("newCommandButton"));
    auto* leadingSpacing = window.findChild<QWidget*>(QStringLiteral("commandLeadingSpacing"));
    QVERIFY(bar != nullptr);
    QVERIFY(firstButton != nullptr);
    QVERIFY(leadingSpacing != nullptr);
    QVERIFY(leadingSpacing->property("notexCommandLeadingSpacing").toBool());
    QCOMPARE(leadingSpacing->size(), QSize(0, 32));
    QCOMPARE(bar->property("notexContentLeftPadding").toInt(), 4);
    QVERIFY(bar->styleSheet().contains(QStringLiteral("padding: 3px 3px 3px 2px")));
    QVERIFY(bar->styleSheet().contains(QStringLiteral("padding: 3px; margin: 0")));
    QCOMPARE(bar->property("notexCommandHighlightInset").toInt(), 1);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QCOMPARE(firstButton->geometry().left(), 4);
    QCOMPARE(firstButton->geometry().left() +
                 firstButton->property("notexPointerHighlightInset").toInt(),
             5);
    QList<QWidget*> separators;
    for (QWidget* child : bar->findChildren<QWidget*>()) {
        if (child->property("notexCommandGroupSeparatorLine").toBool()) {
            separators.append(child);
        }
    }
    QCOMPARE(separators.size(), 2);
    QCOMPARE(separators.constFirst()->mapTo(bar, QPoint()).x(), 278);

    const QPointF center = QRectF(firstButton->rect()).center();
    QEnterEvent enter(center, center, firstButton->mapToGlobal(center.toPoint()));
    QApplication::sendEvent(firstButton, &enter);
    QTRY_VERIFY(firstButton->property("notexDelayedHover").toBool());
    const QImage highlightedButton = firstButton->grab().toImage();
    QCOMPARE(highlightedButton.pixelColor(0, highlightedButton.height() / 2),
             QColor(QStringLiteral("#f4f4f5")));
    QCOMPARE(highlightedButton.pixelColor(1, highlightedButton.height() / 2),
             QColor(QStringLiteral("#dcdcdc")));
}

void MainWindowTests::statusBarOccupiesOnlyBottomArea() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* document = window.addUntitledDocument();
    notex::ui::TextEditor* editor = document->editor();
    auto* bar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    auto* documentArea = window.findChild<QStackedWidget*>(QStringLiteral("documentArea"));
    QVERIFY(editor != nullptr);
    QVERIFY(bar != nullptr);
    QVERIFY(documentArea != nullptr);
    QVERIFY(documentArea->autoFillBackground());
    QCOMPARE(documentArea->backgroundRole(), QPalette::Window);

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QRect barGeometry(bar->mapTo(&window, QPoint()), bar->size());
    const QRect documentGeometry(documentArea->mapTo(&window, QPoint()), documentArea->size());
    const QRect editorGeometry(editor->mapTo(&window, QPoint()), editor->size());
    QVERIFY(!barGeometry.intersects(documentGeometry));
    QVERIFY(barGeometry.top() > documentGeometry.bottom());
    QCOMPARE(bar->height(), 31);
    QCOMPARE(barGeometry.top(), documentGeometry.bottom() + 1);
    QCOMPARE(editorGeometry.bottom(), documentGeometry.bottom());
    QCOMPARE(barGeometry.bottom() - documentGeometry.bottom(), 31);
    QCOMPARE(barGeometry.bottom(), window.rect().bottom());
}

void MainWindowTests::interfaceSurfacesUseRequestedColors() {
    const QColor applicationSurfaceColor(QStringLiteral("#eeeeee"));
    const QColor panelBackgroundColor(QStringLiteral("#f4f4f5"));
    const QColor activeTabColor(QStringLiteral("#f4f4f5"));
    const QColor editorBackgroundColor(QStringLiteral("#fafafa"));
    const QColor titleBarBackgroundColor(QStringLiteral("#e4e4e4"));

    notex::ui::MainWindow window;
    notex::ui::DocumentView* document = window.addUntitledDocument();
    window.addUntitledDocument();
    auto* windowChrome = window.findChild<QWidget*>(QStringLiteral("windowChrome"));
    auto* documentArea = window.findChild<QStackedWidget*>(QStringLiteral("documentArea"));
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    auto* commandBar = window.findChild<notex::ui::CommandBar*>();
    auto* titleBar = window.findChild<notex::ui::TitleBar*>();
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(document != nullptr);
    QVERIFY(windowChrome != nullptr);
    QVERIFY(documentArea != nullptr);
    QVERIFY(statusBar != nullptr);
    QVERIFY(commandBar != nullptr);
    QVERIFY(titleBar != nullptr);
    QVERIFY(tabBar != nullptr);

    QCOMPARE(window.palette().color(QPalette::Window), applicationSurfaceColor);
    QCOMPARE(windowChrome->palette().color(QPalette::Window), titleBarBackgroundColor);
    QCOMPARE(windowChrome->backgroundRole(), QPalette::Window);
    QVERIFY(windowChrome->autoFillBackground());
    QCOMPARE(documentArea->palette().color(QPalette::Window), applicationSurfaceColor);
    QCOMPARE(statusBar->palette().color(QPalette::Window), panelBackgroundColor);
    QCOMPARE(statusBar->backgroundRole(), QPalette::Window);
    QVERIFY(statusBar->autoFillBackground());
    QCOMPARE(commandBar->palette().color(QPalette::Base), panelBackgroundColor);
    QCOMPARE(tabBar->palette().color(QPalette::Base), activeTabColor);
    QCOMPARE(document->editor()->palette().color(QPalette::Base), editorBackgroundColor);
    QCOMPARE(titleBar->palette().color(QPalette::Window), titleBarBackgroundColor);
    QCOMPARE(tabBar->palette().color(QPalette::Window), titleBarBackgroundColor);
    QVERIFY(commandBar->testAttribute(Qt::WA_OpaquePaintEvent));
    QVERIFY(titleBar->testAttribute(Qt::WA_OpaquePaintEvent));

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::qWait(200);
    const QPoint commandBarBackgroundPoint(commandBar->width() - 2, commandBar->height() / 2);
    QCOMPARE(commandBar->grab().toImage().pixelColor(commandBarBackgroundPoint),
             panelBackgroundColor);
    const QImage documentAreaImage = documentArea->grab().toImage();
    QCOMPARE(documentAreaImage.pixelColor(2, documentAreaImage.height() / 2),
             editorBackgroundColor);
    const QColor rightEdgeColor =
        documentAreaImage.pixelColor(documentAreaImage.width() - 1, documentAreaImage.height() / 2);
    QCOMPARE(rightEdgeColor, editorBackgroundColor);
    const QImage statusBarImage = statusBar->grab().toImage();
    QCOMPARE(statusBarImage.pixelColor(0, statusBarImage.height() / 2), panelBackgroundColor);
    QCOMPARE(statusBarImage.pixelColor(statusBarImage.width() - 1, statusBarImage.height() / 2),
             panelBackgroundColor);
    const QImage titleBarImage = titleBar->grab().toImage();
    QCOMPARE(titleBarImage.pixelColor(titleBarImage.width() / 2, titleBarImage.height() / 2),
             titleBarBackgroundColor);
    const int activeTabIndex = tabBar->currentIndex();
    const int inactiveTabIndex = activeTabIndex == 0 ? 1 : 0;
    const QRect activeTabRect = tabBar->tabRect(activeTabIndex);
    const QRect inactiveTabRect = tabBar->tabRect(inactiveTabIndex);
    const QImage tabBarImage = tabBar->grab().toImage();
    const int horizontalHighlightInset =
        tabBar->property("notexTabHighlightHorizontalInset").toInt();
    const int verticalHighlightInset = tabBar->property("notexTabHighlightVerticalInset").toInt();
    const int edgeGuard = tabBar->property("notexTabEdgeContentGuard").toInt();
    QCOMPARE(horizontalHighlightInset, 3);
    QCOMPARE(verticalHighlightInset, 5);
    QRect activeVisualRect = activeTabRect;
    if (activeTabIndex == 0) {
        activeVisualRect.adjust(edgeGuard, 0, 0, 0);
    }
    if (activeTabIndex == tabBar->count() - 1) {
        activeVisualRect.adjust(0, 0, -edgeGuard, 0);
    }
    const QPoint activeHighlightSample(activeVisualRect.center().x(),
                                       activeVisualRect.top() + verticalHighlightInset + 2);
    QCOMPARE(tabBarImage.pixelColor(activeHighlightSample), activeTabColor);
    QCOMPARE(tabBarImage.pixelColor(activeVisualRect.left() + horizontalHighlightInset - 1,
                                    activeVisualRect.center().y()),
             titleBarBackgroundColor);
    QCOMPARE(tabBarImage.pixelColor(activeVisualRect.center().x(),
                                    activeVisualRect.top() + verticalHighlightInset - 1),
             titleBarBackgroundColor);
    QCOMPARE(tabBarImage.pixelColor(activeVisualRect.right() - horizontalHighlightInset + 1,
                                    activeVisualRect.center().y()),
             titleBarBackgroundColor);
    QCOMPARE(tabBarImage.pixelColor(activeVisualRect.center().x(),
                                    activeVisualRect.bottom() - verticalHighlightInset + 1),
             titleBarBackgroundColor);
    QCOMPARE(tabBarImage.pixelColor(activeVisualRect.left() + horizontalHighlightInset,
                                    activeVisualRect.top() + verticalHighlightInset),
             titleBarBackgroundColor);
    QCOMPARE(tabBarImage.pixelColor(inactiveTabRect.left() + 3, inactiveTabRect.top() + 3),
             titleBarBackgroundColor);
}

void MainWindowTests::unsavedDocumentsUseSameName() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* first = window.addUntitledDocument();
    notex::ui::DocumentView* second = window.addUntitledDocument();
    notex::ui::DocumentView* third = window.addUntitledDocument();

    const QString expectedName = QString::fromUtf8("Безымянный");
    QCOMPARE(first->displayName(), expectedName);
    QCOMPARE(second->displayName(), expectedName);
    QCOMPARE(third->displayName(), expectedName);
}

void MainWindowTests::documentsKeepIndependentEditorState() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* first = window.addUntitledDocument();
    notex::ui::DocumentView* second = window.addUntitledDocument();
    QString firstText = QStringLiteral("Первый документ");
    QString secondText = QStringLiteral("Второй документ");
    for (int line = 0; line < 100; ++line) {
        firstText += QStringLiteral("\nСтрока %1").arg(line);
        secondText += QStringLiteral("\nLine %1").arg(line);
    }
    first->editor()->setPlainText(firstText);
    second->editor()->setPlainText(secondText);

    QTextCursor firstCursor = first->editor()->textCursor();
    firstCursor.setPosition(0);
    firstCursor.setPosition(6, QTextCursor::KeepAnchor);
    first->editor()->setTextCursor(firstCursor);

    window.activateDocument(second);
    second->editor()->moveCursor(QTextCursor::End);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateDocument(first);
    first->editor()->verticalScrollBar()->setValue(first->editor()->verticalScrollBar()->maximum());
    const int firstScroll = first->editor()->verticalScrollBar()->value();
    QVERIFY(firstScroll > 0);
    window.activateDocument(second);
    second->editor()->verticalScrollBar()->setValue(0);
    window.activateDocument(first);

    QCOMPARE(first->editor()->toPlainText(), firstText);
    QCOMPARE(second->editor()->toPlainText(), secondText);
    QCOMPARE(first->editor()->textCursor().selectedText(), QStringLiteral("Первый"));
    QCOMPARE(second->editor()->textCursor().position(), second->editor()->toPlainText().size());
    QCOMPARE(first->editor()->verticalScrollBar()->value(), firstScroll);
    QCOMPARE(second->editor()->verticalScrollBar()->value(), 0);
}

void MainWindowTests::hoverDelayRejectsBriefTargets() {
    QWidget window;
    QWidget widget(&window);
    widget.setGeometry(20, 20, 100, 60);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    quintptr highlighted = 0;
    qint64 activatedAfter = -1;
    QElapsedTimer clock;
    notex::ui::HoverDelay delay(&widget, [&](const quintptr target) {
        highlighted = target;
        if (target != 0) {
            activatedAfter = clock.elapsed();
        }
    });
    clock.start();
    delay.setTarget(1);
    QCOMPARE(highlighted, quintptr(0));
    delay.setTarget(0);
    QTest::qWait(35);
    QCOMPARE(highlighted, quintptr(0));
    clock.restart();
    delay.setTarget(2);
    QTRY_COMPARE_WITH_TIMEOUT(highlighted, quintptr(2), 500);
    QVERIFY(activatedAfter >= 20);

    // Alt+Tab деактивирует только верхнее окно, а дочернему элементу Leave не гарантирован.
    QEvent deactivate(QEvent::WindowDeactivate);
    QApplication::sendEvent(&window, &deactivate);
    QCOMPARE(highlighted, quintptr(0));

    delay.setTarget(3);
    QTRY_COMPARE_WITH_TIMEOUT(highlighted, quintptr(3), 500);
    window.resize(window.width() + 20, window.height() + 20);
    QCOMPARE(highlighted, quintptr(0));
    widget.hide();
    QTest::qWait(35);
    QCOMPARE(highlighted, quintptr(0));
    auto* timer = delay.findChild<QTimer*>();
    QVERIFY(timer);
    QVERIFY(!timer->isActive());
}

void MainWindowTests::hoverDelayClearsEdgeControlsWhenPointerLeavesWindow() {
    notex::ui::MainWindow window;
    window.resize(800, 500);
    window.move(100, 100);
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const QPoint originalCursorPosition = QCursor::pos();
    const auto restoreCursor =
        qScopeGuard([originalCursorPosition] { QCursor::setPos(originalCursorPosition); });
    QWidget* leftControl = window.findChild<QWidget*>(QStringLiteral("tabMenuButton"));
    QWidget* rightControl = window.findChild<QWidget*>(QStringLiteral("closeButton"));
    QVERIFY(leftControl);
    QVERIFY(rightControl);

    const auto leaveWindow = [&window](const QPoint& localPosition) {
        QCursor::setPos(window.mapToGlobal(localPosition));
        QCoreApplication::processEvents();
        QVERIFY(!window.rect().contains(window.mapFromGlobal(QCursor::pos())));
        QEvent windowLeave(QEvent::Leave);
        QApplication::sendEvent(&window, &windowLeave);
    };

    // При выходе через край окна дочерние элементы могут не получить Leave.
    QTest::mouseMove(leftControl, leftControl->rect().center());
    QTRY_VERIFY_WITH_TIMEOUT(leftControl->property("notexDelayedHover").toBool(), 500);
    QEvent windowLeave(QEvent::Leave);
    QApplication::sendEvent(&window, &windowLeave);
    QVERIFY(leftControl->property("notexDelayedHover").toBool());
    leaveWindow(QPoint(-20, window.height() / 2));
    QVERIFY(!leftControl->property("notexDelayedHover").toBool());

    QTest::mouseMove(rightControl, rightControl->rect().center());
    QTRY_VERIFY_WITH_TIMEOUT(rightControl->property("notexDelayedHover").toBool(), 500);
    leaveWindow(QPoint(window.width() + 20, window.height() / 2));
    QVERIFY(!rightControl->property("notexDelayedHover").toBool());
    QVERIFY(!leftControl->property("notexDelayedHover").toBool());

    QTest::mouseMove(leftControl, leftControl->rect().center());
    leaveWindow(QPoint(-20, window.height() / 2));
    QTest::qWait(35);
    QVERIFY(!leftControl->property("notexDelayedHover").toBool());
}

void MainWindowTests::hoverDelayCoversWindowSurfaces() {
    notex::ui::MainWindow window;
    window.resize(1000, 700);
    for (int index = 0; index < 3; ++index) {
        window.addUntitledDocument();
    }
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(tabBar);
    QList<QWidget*> targets{window.findChild<QWidget*>(QStringLiteral("newTabButton")),
                            window.findChild<QWidget*>(QStringLiteral("tabMenuButton")),
                            window.findChild<QWidget*>(QStringLiteral("newCommandButton")),
                            window.findChild<QWidget*>(QStringLiteral("zoomLabel")),
                            tabBar,
                            tabBar->tabButton(0, QTabBar::RightSide)};
    for (QWidget* target : targets) {
        QVERIFY(target);
        QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(target, &leave);
        QTest::qWait(30);
        const QImage idle = target->grab().toImage();
        const QPoint local =
            target == tabBar ? tabBar->tabRect(0).center() : target->rect().center();
        const QPoint global = target->mapToGlobal(local);
        QEnterEvent enter(local, local, global);
        QApplication::sendEvent(target, &enter);
        if (target == tabBar) {
            QHoverEvent hover(QEvent::HoverMove, local, global, QPoint(-1, -1));
            QApplication::sendEvent(target, &hover);
        }
        QVERIFY2(!target->property("notexDelayedHover").toBool(), qPrintable(target->objectName()));
        QCOMPARE(target->grab().toImage(), idle);
        QTRY_VERIFY_WITH_TIMEOUT(target->property("notexDelayedHover").toBool(), 500);
        QTRY_VERIFY_WITH_TIMEOUT(target->grab().toImage() != idle, 500);
        QApplication::sendEvent(target, &leave);
    }
}

void MainWindowTests::disabledControlsDoNotHighlight() {
    notex::ui::MainWindow window;
    window.resize(720, 500);
    for (int index = 0; index < 18; ++index) {
        window.addUntitledDocument();
    }
    auto* disabledCommand = window.findChild<QToolButton*>(QStringLiteral("cutCommandButton"));
    auto* tabBar = window.findChild<notex::ui::DocumentTabBar*>();
    QVERIFY(disabledCommand != nullptr);
    QVERIFY(tabBar != nullptr);
    QVERIFY(!disabledCommand->isEnabled());

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QImage idleCommand = disabledCommand->grab().toImage();
    const QPointF commandCenter = disabledCommand->rect().center();
    QEnterEvent commandEnter(commandCenter, commandCenter,
                             disabledCommand->mapToGlobal(commandCenter.toPoint()));
    QApplication::sendEvent(disabledCommand, &commandEnter);
    QTest::qWait(40);
    QVERIFY(!disabledCommand->property("notexDelayedHover").toBool());
    QCOMPARE(disabledCommand->grab().toImage(), idleCommand);

    QToolButton* disabledScrollButton = nullptr;
    for (QToolButton* button :
         tabBar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly)) {
        if (button->isVisible() && button->arrowType() != Qt::NoArrow && !button->isEnabled()) {
            disabledScrollButton = button;
            break;
        }
    }
    QVERIFY(disabledScrollButton != nullptr);
    const QImage idleScrollButton = disabledScrollButton->grab().toImage();
    const QPointF scrollCenter = disabledScrollButton->rect().center();
    QEnterEvent scrollEnter(scrollCenter, scrollCenter,
                            disabledScrollButton->mapToGlobal(scrollCenter.toPoint()));
    QApplication::sendEvent(disabledScrollButton, &scrollEnter);
    QTest::qWait(40);
    QVERIFY(!disabledScrollButton->property("notexDelayedHover").toBool());
    QCOMPARE(disabledScrollButton->grab().toImage(), idleScrollButton);
}

void MainWindowTests::hoverDelayTracksSpinBoxArrows() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    QSpinBox spinBox(&window);
    spinBox.setGeometry(120, 160, 120, 32);
    spinBox.setValue(10);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.centralWidget(), window.centralWidget()->rect().center());
    QStyleOptionSpinBox option;
    option.initFrom(&spinBox);
    option.frame = spinBox.hasFrame();
    option.buttonSymbols = spinBox.buttonSymbols();
    const QPoint up =
        spinBox.style()
            ->subControlRect(QStyle::CC_SpinBox, &option, QStyle::SC_SpinBoxUp, &spinBox)
            .center();
    const QPoint down =
        spinBox.style()
            ->subControlRect(QStyle::CC_SpinBox, &option, QStyle::SC_SpinBoxDown, &spinBox)
            .center();
    QEnterEvent enter(up, up, spinBox.mapToGlobal(up));
    QApplication::sendEvent(&spinBox, &enter);
    QVERIFY(!spinBox.property("notexDelayedHover").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(spinBox.property("notexDelayedHover").toBool(), 500);
    QMouseEvent move(QEvent::MouseMove, down, spinBox.mapToGlobal(down), Qt::NoButton, Qt::NoButton,
                     Qt::NoModifier);
    QApplication::sendEvent(&spinBox, &move);
    QVERIFY(!spinBox.property("notexDelayedHover").toBool());
    QMouseEvent press(QEvent::MouseButtonPress, down, spinBox.mapToGlobal(down), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&spinBox, &press);
    QCOMPARE(spinBox.value(), 9);
    QMouseEvent release(QEvent::MouseButtonRelease, down, spinBox.mapToGlobal(down), Qt::LeftButton,
                        Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&spinBox, &release);
    QCOMPARE(spinBox.value(), 9);
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(&spinBox, &leave);
    QTest::qWait(35);
    QVERIFY(!spinBox.property("notexDelayedHover").toBool());
}

void MainWindowTests::menuHoverDelayKeepsClicksAndKeyboardImmediate() {
    notex::ui::MainWindow window;
    window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QMenu menu(&window);
    QAction* first = menu.addAction(QStringLiteral("Первая команда"));
    QAction* second = menu.addAction(QStringLiteral("Вторая команда"));
    menu.popup(window.mapToGlobal(QPoint(120, 140)));
    QVERIFY(QTest::qWaitForWindowExposed(&menu));
    const QPoint local = menu.actionGeometry(first).center();
    QMouseEvent move(QEvent::MouseMove, local, menu.mapToGlobal(local), Qt::NoButton, Qt::NoButton,
                     Qt::NoModifier);
    QApplication::sendEvent(&menu, &move);
    QCOMPARE(menu.activeAction(), first);
    QVERIFY(!menu.property("notexDelayedHover").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(menu.property("notexDelayedHover").toBool(), 500);
    QTest::keyClick(&menu, Qt::Key_Down);
    QCOMPARE(menu.activeAction(), second);
    QVERIFY(notex::ui::menuPointerHighlightReady(&menu));
    QApplication::sendEvent(&menu, &move);
    QVERIFY(!menu.property("notexDelayedHover").toBool());
    QSignalSpy triggered(first, &QAction::triggered);
    QTest::mouseClick(&menu, Qt::LeftButton, Qt::NoModifier, local);
    QCOMPARE(triggered.count(), 1);
}

void MainWindowTests::repeatedLaunchUsesLastActiveWindow() {
    notex::application::ApplicationCoordinator coordinator;
    notex::ui::MainWindow* firstWindow = coordinator.createWindow();
    QAction* newWindowAction = firstWindow->property("newWindowAction").value<QAction*>();
    QVERIFY(newWindowAction != nullptr);
    newWindowAction->trigger();
    notex::ui::MainWindow* secondWindow = coordinator.lastActiveWindow();
    QVERIFY(secondWindow != nullptr);
    QVERIFY(secondWindow != firstWindow);
    QCOMPARE(coordinator.windowCount(), 2);
    QCOMPARE(firstWindow->documentCount(), 1);
    QCOMPARE(secondWindow->documentCount(), 1);
    QCOMPARE(coordinator.lastActiveWindow(), secondWindow);

    QEvent firstWindowActivated(QEvent::WindowActivate);
    QApplication::sendEvent(firstWindow, &firstWindowActivated);
    QCOMPARE(coordinator.lastActiveWindow(), firstWindow);
    coordinator.handleExternalLaunch({});
    QCOMPARE(firstWindow->documentCount(), 2);
    QCOMPARE(secondWindow->documentCount(), 1);

    QEvent secondWindowActivated(QEvent::WindowActivate);
    QApplication::sendEvent(secondWindow, &secondWindowActivated);
    coordinator.handleExternalLaunch({});
    QCOMPARE(firstWindow->documentCount(), 2);
    QCOMPARE(secondWindow->documentCount(), 2);
}

void MainWindowTests::detachTab_data() {
    QTest::addColumn<bool>("pinned");
    QTest::addColumn<bool>("up");
    QTest::newRow("up-after-reorder") << false << true;
    QTest::newRow("down-pinned") << true << false;
}

void MainWindowTests::detachTab() {
    using namespace notex::ui;
    QFETCH(bool, pinned);
    QFETCH(bool, up);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("текст.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("original"), 8);
    file.close();

    notex::application::ApplicationCoordinator coordinator;
    auto* source = coordinator.createWindow({path});
    auto* document = source->activeDocument();
    auto* editor = document->editor();
    editor->insertPlainText(QStringLiteral("draft "));
    editor->moveCursor(QTextCursor::Start, QTextCursor::KeepAnchor);
    source->setDocumentPinned(document, pinned);
    auto* other = source->addUntitledDocument();
    auto* tabs = source->findChild<DocumentTabBar*>();
    QVERIFY(tabs);
    QVERIFY(QTest::qWaitForWindowExposed(source));

    // События без системного захвата мыши, чтобы проверить перенос внутри Qt.
    const auto sendMouse = [](DocumentTabBar* bar, QEvent::Type type, QPoint position) {
        QMouseEvent event(type, position, bar->mapToGlobal(position),
                          type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, Qt::LeftButton,
                          Qt::NoModifier);
        QApplication::sendEvent(bar, &event);
    };
    QPoint point = tabs->tabDisplayRect(0).center();
    sendMouse(tabs, QEvent::MouseButtonPress, point);
    QCOMPARE(source->activeDocument(), document);
    if (!pinned) {
        point = tabs->tabDisplayRect(1).center();
        sendMouse(tabs, QEvent::MouseMove, point);
        QCOMPARE(source->documentAt(1), document);
    }
    point.setY(up ? -1 : tabs->height());
    sendMouse(tabs, QEvent::MouseMove, point);
    QCOMPARE(coordinator.windowCount(), 1);
    point.ry() += (up ? -1 : 1) * (QApplication::startDragDistance() + 5);
    sendMouse(tabs, QEvent::MouseMove, point);
    QCOMPARE(coordinator.windowCount(), 2);
    auto* target = coordinator.lastActiveWindow();
    QVERIFY(target && target != source);
    QCOMPARE(source->documentCount(), 1);
    QCOMPARE(source->activeDocument(), other);
    QVERIFY(!tabs->property("notexTabDragActive").toBool());
    QCOMPARE(target->documentCount(), 1);
    QCOMPARE(target->activeDocument(), document);
    QCOMPARE(document->window(), target);
    auto* movedTabs = target->findChild<DocumentTabBar*>();
    QVERIFY(movedTabs);
    QCOMPARE(movedTabs->isTabPinned(0), pinned);
    QCOMPARE(target->documentText(), QStringLiteral("draft original"));
    QCOMPARE(editor->textCursor().selectedText(), QStringLiteral("draft "));
    QVERIFY(target->isDocumentModified());
    QVERIFY(source->close());
    QTRY_COMPARE(coordinator.windowCount(), 1);
    editor->undo();
    QCOMPARE(target->documentText(), QStringLiteral("original"));
    QVERIFY(!target->isDocumentModified());
    QVERIFY(file.open(QIODevice::Append));
    QCOMPARE(file.write(" changed"), 8);
    file.close();
    auto* indicator = target->findChild<QLabel*>(QStringLiteral("fileChangeLabel"));
    QVERIFY(indicator);
    QTRY_VERIFY(indicator->isVisible());

    point = movedTabs->tabDisplayRect(0).center();
    sendMouse(movedTabs, QEvent::MouseButtonPress, point);
    sendMouse(movedTabs, QEvent::MouseMove, point + QPoint(0, 100));
    QCOMPARE(coordinator.windowCount(), 1);
    QCOMPARE(target->activeDocument(), document);
}

void MainWindowTests::mergeWindowTabs() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("перенос.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("file"), 4);
    file.close();

    notex::application::ApplicationCoordinator coordinator;
    auto* target = coordinator.createWindow();
    auto* fixed = target->activeDocument();
    target->setDocumentPinned(fixed, true);
    auto* first = target->addUntitledDocument();
    auto* last = target->addUntitledDocument();
    auto* tabs = target->findChild<DocumentTabBar*>();
    auto* close = target->findChild<QWidget*>(QStringLiteral("closeButton"));
    QVERIFY(tabs && close);
    QVERIFY(QTest::qWaitForWindowExposed(target));

    auto* source = coordinator.createWindow({path});
    auto* moved = source->activeDocument();
    moved->editor()->insertPlainText(QStringLiteral("draft "));
    auto* pin = source->addUntitledDocument();
    source->setDocumentPinned(pin, true);
    auto* other = source->addUntitledDocument();
    other->editor()->insertPlainText(QStringLiteral("другой черновик"));
    source->activateDocument(moved);
    QVERIFY(QTest::qWaitForWindowExposed(source));
    auto* frame = source->findChild<WindowFrameController*>();
    QVERIFY(frame);
    frame->windowDragMoved(target->mapToGlobal(target->rect().center()));
    frame->windowDragMoved(close->mapToGlobal(close->rect().center()));
    QCOMPARE(source->documentCount(), 3);
    QCOMPARE(target->documentCount(), 3);

    const QPoint drop = tabs->mapToGlobal(tabs->tabDisplayRect(2).center() - QPoint(15, 0));
    frame->windowDragMoved(drop);
    QCOMPARE(target->documentCount(), 6);
    QTRY_COMPARE(coordinator.windowCount(), 1);
    QCOMPARE(coordinator.lastActiveWindow(), target);
    QCOMPARE(target->documentAt(0), fixed);
    QCOMPARE(target->documentAt(1), pin);
    QCOMPARE(target->documentAt(2), first);
    QCOMPARE(target->documentAt(3), moved);
    QCOMPARE(target->documentAt(4), other);
    QCOMPARE(target->documentAt(5), last);
    QCOMPARE(tabs->pinnedTabCount(), 2);
    QCOMPARE(target->activeDocument(), moved);
    QCOMPARE(target->documentText(), QStringLiteral("draft file"));
    moved->editor()->undo();
    QCOMPARE(target->documentText(), QStringLiteral("file"));
    QVERIFY(!target->isDocumentModified());
    QCOMPARE(other->editor()->toPlainText(), QStringLiteral("другой черновик"));
    QVERIFY(other->isModified());
    QVERIFY(file.open(QIODevice::Append));
    QCOMPARE(file.write(" edited"), 7);
    file.close();
    auto* indicator = target->findChild<QLabel*>(QStringLiteral("fileChangeLabel"));
    QVERIFY(indicator);
    QTRY_VERIFY(indicator->isVisible());
}

void MainWindowTests::mergeWindowRejectsDuplicateFile() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("shared.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    notex::application::ApplicationCoordinator coordinator;
    auto* target = coordinator.createWindow({path});
    auto* source = coordinator.createWindow({path});
    target->activeDocument()->editor()->insertPlainText(QStringLiteral("первый"));
    source->activeDocument()->editor()->insertPlainText(QStringLiteral("второй"));
    auto* blank = source->addUntitledDocument();
    source->setDocumentPinned(blank, true);
    QVERIFY(QTest::qWaitForWindowExposed(source));
    auto* area = target->findChild<QWidget*>(QStringLiteral("titleDragArea"));
    QVERIFY(area);
    const QPoint drop = area->mapToGlobal(area->rect().center());
    source->windowDragMoved(drop);
    QCOMPARE(coordinator.windowCount(), 2);
    QCOMPARE(source->documentCount(), 2);
    QCOMPARE(target->documentCount(), 1);
    QCOMPARE(target->documentText(), QStringLiteral("первый"));
    QCOMPARE(source->documentAt(1)->editor()->toPlainText(), QStringLiteral("второй"));
    QVERIFY(source->findChild<QWidget*>(QStringLiteral("fileAlreadyOpenNotification")));
    source->windowDragMoved(target->mapToGlobal(target->rect().center()));
    source->removeDocument(source->documentAt(1));
    source->windowDragMoved(drop);
    QTRY_COMPARE(coordinator.windowCount(), 1);
    QCOMPARE(target->activeDocument(), blank);
    QCOMPARE(target->documentAt(0), blank);
}

void MainWindowTests::droppingFileOnEditorOpensDocument_data() {
    QTest::addColumn<QString>("name");
    QTest::newRow("no-extension") << QStringLiteral("README");
    QTest::newRow("custom-extension") << QStringLiteral("Мой файл.xyz");
}

void MainWindowTests::droppingFileOnEditorOpensDocument() {
    QFETCH(QString, name);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(name);
    const QString text = QStringLiteral("<b>Пример</b>\nвторая строка");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(text.toUtf8()), text.toUtf8().size());
    file.close();

    notex::ui::MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({});
    auto* editor = window.activeDocument()->editor();
    editor->setPlainText(QStringLiteral("Черновик"));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(path)});
    auto* viewport = editor->viewport();
    const QPoint point = viewport->rect().center();
    QDragEnterEvent enter(point, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(point, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &drop);
    QVERIFY(drop.isAccepted());
    QCOMPARE(editor->toPlainText(), QStringLiteral("Черновик"));
    QCOMPARE(window.documentCount(), 2);
    QCOMPARE(window.activeDocument()->state().filePath(), path);
    QCOMPARE(window.activeDocument()->editor()->toPlainText(), text);
}

void MainWindowTests::controllerAvoidsDuplicateFilesAndClosesGroups() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("document.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("text"), 4);
    file.close();

    notex::ui::MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({path});
    QCOMPARE(window.documentCount(), 1);

    window.fileDropped(directory.path() + QStringLiteral("/./document.txt"));
    QCOMPARE(window.documentCount(), 1);

    window.newRequested();
    window.newRequested();
    QCOMPARE(window.documentCount(), 3);
    notex::ui::DocumentView* fileDocument = window.documentAt(0);
    window.documentPinToggleRequested(fileDocument);
    QVERIFY(fileDocument->isPinned());

    window.closeDocumentsToRightRequested(fileDocument);
    QCOMPARE(window.documentCount(), 1);
    window.documentCloseRequested(fileDocument);
    QCOMPARE(window.documentCount(), 1);
    QCOMPARE(window.activeDocument(), fileDocument);
    QVERIFY(!window.isVisible());
}

void MainWindowTests::groupCloseStopsWatchingOnlyClosedFiles() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto kept = directory.filePath(QStringLiteral("kept.txt"));
    const auto changed = directory.filePath(QStringLiteral("changed.txt"));
    const auto other = directory.filePath(QStringLiteral("other.txt"));
    for (const auto& path : {kept, changed, other}) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }

    notex::ui::MainWindow window;
    notex::application::ApplicationController controller(window);
    auto* watcher = controller.findChild<QFileSystemWatcher*>();
    QVERIFY(watcher);
    controller.initialize({kept});
    auto* first = window.activeDocument();
    controller.handleExternalLaunch({changed});
    auto* second = window.activeDocument();
    second->editor()->insertPlainText(QStringLiteral("Черновик"));
    controller.handleExternalLaunch({other});
    QCOMPARE(watcher->files().size(), 3);

    // В скрытом окне запрос о несохранённых изменениях возвращает отмену.
    window.closeDocumentsToRightRequested(first);
    QCOMPARE(window.documentCount(), 2);
    QVERIFY(!watcher->files().contains(other));
    QVERIFY(watcher->files().contains(changed));
    QVERIFY(watcher->files().contains(kept));

    controller.handleExternalLaunch({other});
    QCOMPARE(watcher->files().size(), 3);
    QVERIFY(QFile::remove(other));
    QTRY_VERIFY(watcher->directories().contains(directory.path()));
    window.closeOtherDocumentsRequested(second);
    QCOMPARE(window.documentCount(), 1);
    QCOMPARE(window.activeDocument(), second);
    QCOMPARE(watcher->files(), QStringList{changed});
    QVERIFY(watcher->directories().isEmpty());
}

void MainWindowTests::controllerSavesOnlyActiveDocument() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString firstPath = directory.filePath(QStringLiteral("first.txt"));
    const QString secondPath = directory.filePath(QStringLiteral("second.txt"));
    for (const QString& path : {firstPath, secondPath}) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("original"), 8);
    }

    notex::ui::MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({firstPath});
    window.fileDropped(secondPath);
    QCOMPARE(window.documentCount(), 2);
    notex::ui::DocumentView* first = window.documentAt(0);
    notex::ui::DocumentView* second = window.documentAt(1);
    first->editor()->setPlainText(QStringLiteral("first changed"));
    second->editor()->setPlainText(QStringLiteral("second changed"));
    first->setModified(true);
    second->setModified(true);

    window.activateDocument(first);
    window.saveRequested();

    QFile firstFile(firstPath);
    QFile secondFile(secondPath);
    QVERIFY(firstFile.open(QIODevice::ReadOnly));
    QVERIFY(secondFile.open(QIODevice::ReadOnly));
    QCOMPARE(firstFile.readAll(), QByteArray("first changed"));
    QCOMPARE(secondFile.readAll(), QByteArray("original"));
    QVERIFY(!first->isModified());
    QVERIFY(second->isModified());

    window.activateDocument(second);
    window.lineEndingChangeRequested(notex::core::LineEnding::Lf);
    QCOMPARE(second->state().lineEnding(), notex::core::LineEnding::Lf);
    QCOMPARE(first->state().lineEnding(), notex::core::LineEnding::Crlf);
}

void MainWindowTests::printerChoiceRequiresConfirmation() {
    using namespace notex::ui;
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    auto* choice = new QComboBox;
    choice->setObjectName(QStringLiteral("inAppMessageChoice"));
    choice->addItems({QStringLiteral("PDF"), QStringLiteral("XPS")});
    QTimer::singleShot(300, &dialog, [&] {
        dialog.setFormAcceptEnabled(true);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        auto* combo = dialog.findChild<QComboBox*>(QStringLiteral("inAppMessageChoice"));
        QVERIFY(combo);
        combo->showPopup();
        QTRY_VERIFY(combo->view()->isVisible());
        QTest::keyClick(combo->view(), Qt::Key_Down);
        QTest::keyClick(combo->view(), Qt::Key_Return);
        QTRY_VERIFY(!combo->view()->isVisible());
        QCOMPARE(combo->currentIndex(), 1);
    });
    const auto result = dialog.execForm(QStringLiteral("Печать"), QStringLiteral("Документ"),
                                        *choice, QStringLiteral("Печатать"));
    delete choice;
    QVERIFY(!result);
}

void MainWindowTests::printOpenDocuments() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    MainWindow window;
    notex::application::ApplicationController controller(window);
    for (const auto& name : {"first.txt", "edited.txt", "gone.txt", "last.txt"}) {
        QFile file(directory.filePath(QString::fromLatin1(name)));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(name), qstrlen(name));
        file.close();
        window.fileDropped(file.fileName());
    }
    auto* edited = window.documentAt(1);
    edited->editor()->insertPlainText(QStringLiteral("edit"));
    QVERIFY(QFile::remove(directory.filePath(QStringLiteral("gone.txt"))));
    auto* empty = window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* current = window.findChild<QAction*>(QStringLiteral("printAction"));
    auto* all = window.findChild<QAction*>(QStringLiteral("printAllAction"));
    QVERIFY(current && all);
    QCOMPARE(current->shortcut(), QKeySequence(QKeySequence::Print));
    QCOMPARE(all->shortcut(), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_P));
    const auto cancel = [&window](QAction* action) {
        QString description;
        QObject context;
        QTimer::singleShot(0, &context, [&window, &description] {
            auto* dialog = window.findChild<InAppMessageDialog*>();
            if (dialog && dialog->isActive()) {
                description = dialog->accessibleDescription();
                QTest::keyClick(dialog, Qt::Key_Escape);
            }
        });
        action->trigger();
        return description;
    };
    empty->editor()->insertPlainText(QStringLiteral("Новая заметка"));
    const auto unsaved = cancel(current);
    const auto summary = cancel(all);
    QCOMPARE(window.activeDocument(), empty);
    QVERIFY(edited->isModified());
    QCOMPARE(summary, QStringLiteral("Файлов: 5"));
    QVERIFY(unsaved.contains(empty->displayName()));
    QVERIFY(empty->isModified());
    QVERIFY(!empty->state().hasFilePath());
    QCOMPARE(empty->editor()->toPlainText(), QStringLiteral("Новая заметка"));
    window.activateDocument(0);
    const auto single = cancel(current);
    QVERIFY(single.contains(QStringLiteral("first.txt")));
    QVERIFY(!single.contains(QStringLiteral("last.txt")));
}

void MainWindowTests::printWithoutPrinters() {
    using namespace notex::ui;
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    bool checked = false;
    QTimer::singleShot(300, &dialog, [&] {
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        auto* printer = dialog.findChild<QComboBox*>(QStringLiteral("printPrinter"));
        auto* print = dialog.findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton1"));
        QVERIFY(printer && print);
        QTRY_VERIFY(!printer->isEnabled() && !print->isEnabled());
#ifdef Q_OS_WIN
        auto* add = dialog.findChild<QPushButton*>(QStringLiteral("printAddPrinter"));
        QVERIFY(add && add->isVisible() && add->isEnabled());
        QSignalSpy opened(this, &MainWindowTests::printerSettingsRequested);
        const QString scheme = QStringLiteral("ms-settings");
        QDesktopServices::setUrlHandler(scheme, this, "printerSettingsRequested");
        const auto reset = qScopeGuard([&] { QDesktopServices::unsetUrlHandler(scheme); });
        add->click();
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.first().first().toUrl(), QUrl(QStringLiteral("ms-settings:printers")));
        Q_EMIT qApp->applicationStateChanged(Qt::ApplicationActive);
        const auto count = QPrinterInfo::availablePrinterNames().size();
        QTRY_COMPARE(printer->count(), count);
#endif
        checked = true;
    });
    PrintJob job;
    job.texts << QStringLiteral("Текст");
    job.names << QStringLiteral("Документ");
    QVERIFY(
        !configurePrint(dialog, QStringLiteral("Печать"), job.names.first(), QStringList{}, job));
    QVERIFY(checked);
}

void MainWindowTests::printPanelFitsMinimumWindow() {
    using namespace notex::ui;
    MainWindow window;
    notex::application::ApplicationController controller(window);
    window.addUntitledDocument()->editor()->setPlainText(QStringLiteral("Текст для печати"));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto minimum = window.minimumSize();
    window.resize(minimum);
    bool checked = false;
    QTimer::singleShot(350, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        QVERIFY(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(dialog, Qt::Key_Escape); });
        auto* area = dialog->findChild<QScrollArea*>(QStringLiteral("inAppMessageCardScrollArea"));
        auto* panel = dialog->findChild<QWidget*>(QStringLiteral("printPanel"));
        auto* fit = dialog->findChild<QPushButton*>(QStringLiteral("printFit"));
        auto* sheet = dialog->findChild<QWidget*>(QStringLiteral("printSheet"));
        auto* title = window.findChild<QWidget*>(QStringLiteral("titleBar"));
        auto* accept = dialog->findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton1"));
        QVERIFY(area && panel && fit && sheet && title && accept);
        for (const auto size : {minimum, QSize(900, 600), minimum}) {
            window.resize(size);
            QTest::qWait(200);
            QCOMPARE(area->horizontalScrollBar()->maximum(), 0);
            QVERIFY(panel->rect().contains(fit->geometry()));
            if (size == minimum) {
                QVERIFY(area->parentWidget()->mapTo(&window, QPoint()).y() >= title->height());
                QVERIFY(sheet->parentWidget()->height() <= area->viewport()->height());
                area->verticalScrollBar()->setValue(area->verticalScrollBar()->maximum());
                QVERIFY(area->viewport()->rect().contains(
                    QRect(accept->mapTo(area->viewport(), QPoint()), accept->size())));
                area->verticalScrollBar()->setValue(0);
            } else {
                QVERIFY(panel->height() < 600);
            }
        }
        const auto image = fit->grab().toImage();
        QRect ink;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) {
                const auto color = image.pixelColor(x, y);
                if (color.blue() - color.red() > 60)
                    ink |= QRect(x, y, 1, 1);
            }
        QVERIFY(!ink.isEmpty());
        QVERIFY(qAbs(ink.left() - (image.width() - 1 - ink.right())) <= 1);
        QVERIFY(qAbs(ink.top() - (image.height() - 1 - ink.bottom())) <= 1);
        const auto directory = testArtifactDirectory();
        QVERIFY(area->widget()->grab().save(directory + QStringLiteral("/print-minimum.png")));
        QVERIFY(window.grab().save(directory + QStringLiteral("/print-window.png")));
        const auto kind = MessageKind::UnsavedChanges;
        const auto original = messageAppearance(*qApp, kind);
        const auto restore = qScopeGuard([&] { setMessageAppearance(*qApp, kind, original); });
        auto larger = original;
        larger.message.font.setPixelSize(19);
        setMessageAppearance(*qApp, kind, larger);
        QTest::qWait(250);
        QVERIFY(area->widget()->grab().save(directory + QStringLiteral("/print-large.png")));
        QCOMPARE(area->horizontalScrollBar()->maximum(), 0);
        QVERIFY(panel->rect().contains(fit->geometry()));
        checked = true;
    });
    window.findChild<QAction*>(QStringLiteral("printAction"))->trigger();
    QVERIFY(checked);
}

void MainWindowTests::printPreviewFollowsSettings() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    MainWindow window;
    notex::application::ApplicationController controller(window);
    QFile file(directory.filePath(QStringLiteral("preview.txt")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write(QByteArray("sample text\n").repeated(200)) > 0);
    file.close();
    window.fileDropped(file.fileName());
    window.resize(1060, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    bool unavailable = false;
    bool checked = false;
    QTimer::singleShot(300, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        QVERIFY(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(dialog, Qt::Key_Escape); });
        auto* printer = dialog->findChild<QComboBox*>(QStringLiteral("printPrinter"));
        QVERIFY(printer);
        QTRY_VERIFY(printer->count() || !printer->isEnabled());
        unavailable = !printer->count();
        if (unavailable)
            return;
        auto* paper = dialog->findChild<QComboBox*>(QStringLiteral("printPaper"));
        auto* orientation = dialog->findChild<QComboBox*>(QStringLiteral("printOrientation"));
        auto* header = dialog->findChild<QLineEdit*>(QStringLiteral("printHeader"));
        auto* footer = dialog->findChild<QLineEdit*>(QStringLiteral("printFooter"));
        auto* sheet = dialog->findChild<QWidget*>(QStringLiteral("printSheet"));
        auto* zoom = dialog->findChild<QPushButton*>(QStringLiteral("printZoomIn"));
        auto* fit = dialog->findChild<QPushButton*>(QStringLiteral("printFit"));
        auto* next = dialog->findChild<QPushButton*>(QStringLiteral("printNext"));
        auto* previous = dialog->findChild<QPushButton*>(QStringLiteral("printPrevious"));
        QVERIFY(paper && orientation && header && footer && sheet && zoom && fit && next &&
                previous);
        QTRY_VERIFY(paper->count() > 0);
        const int a4 = paper->findText(QStringLiteral("210 × 297"), Qt::MatchContains);
        if (a4 >= 0)
            QCOMPARE(paper->currentIndex(), a4);
        QCOMPARE(orientation->currentIndex(), 0);
        QVERIFY(header->text().isEmpty() && footer->text().isEmpty());
        QTRY_VERIFY(sheet->isVisible());
        QVERIFY(sheet->height() > sheet->width());
        auto* allow = dialog->findChild<QCheckBox*>(QStringLiteral("printAllowChanges"));
        auto* units = dialog->findChild<QComboBox*>(QStringLiteral("printMarginUnits"));
        auto* left = dialog->findChild<QLineEdit*>(QStringLiteral("printMargin0"));
        auto* mode = dialog->findChild<QComboBox*>(QStringLiteral("printPageMode"));
        auto* range = dialog->findChild<QLineEdit*>(QStringLiteral("printRange"));
        auto* print = dialog->findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton1"));
        QVERIFY(allow && units && left && mode && range && print);
        if (printer->count() > 1) {
            const int selected = printer->currentIndex();
            const QString format = paper->currentText();
            printer->setCurrentIndex((selected + 1) % printer->count());
            QVERIFY(!print->isEnabled() && !sheet->isVisible());
            printer->setCurrentIndex(selected);
            QVERIFY(!print->isEnabled() && !paper->isEnabled());
            QTRY_VERIFY(sheet->isVisible() && print->isEnabled());
            QCOMPARE(paper->currentText(), format);
            QVERIFY(paper->isEnabled());
        }
        QVERIFY(allow->isChecked());
        QCOMPARE(units->currentIndex(), 0);
        QCOMPARE(left->text(), QStringLiteral("1"));
        QCOMPARE(mode->currentIndex(), 0);
        QVERIFY(print->isEnabled());
        mode->setCurrentIndex(1);
        QVERIFY(range->isVisible());
        QVERIFY(!print->isEnabled());
        range->setText(QStringLiteral("1, 2–3"));
        QVERIFY(print->isEnabled());
        range->setText(QStringLiteral("3-2"));
        QVERIFY(!print->isEnabled());
        range->setText(QStringLiteral("9999"));
        QVERIFY(!print->isEnabled());
        mode->setCurrentIndex(2);
        QVERIFY(print->isEnabled());
        left->setText(QStringLiteral("2,54"));
        units->setCurrentIndex(1);
        QCOMPARE(left->text(), QStringLiteral("1"));
        units->setCurrentIndex(2);
        left->setText(QStringLiteral("100"));
        QTest::qWait(250);
        QVERIFY(!print->isEnabled());
        allow->setChecked(false);
        QTRY_VERIFY(print->isEnabled());
        QVERIFY(!paper->isVisible());
        allow->setChecked(true);
        QVERIFY(paper->isVisible());
        QCOMPARE(left->text(), QStringLiteral("100"));
        left->setText(QStringLiteral("5"));
        QTRY_VERIFY(sheet->isVisible());
        const auto portrait = sheet->size();
        auto* percent = dialog->findChild<QLabel*>(QStringLiteral("printZoomPercent"));
        QVERIFY(percent);
        QVERIFY(fit->text().isEmpty() && !fit->icon().isNull());
        QCOMPARE(fit->toolTip(), QStringLiteral("Сбросить масштаб предварительного просмотра"));
        const auto scale = [&] { return percent->text().chopped(1).toInt(); };
        const auto wheel = [&](int delta, Qt::KeyboardModifiers modifiers = Qt::ControlModifier) {
            auto* viewport = sheet->parentWidget();
            const auto center = viewport->rect().center();
            QWheelEvent event(center, viewport->mapToGlobal(center), {}, QPoint(0, delta),
                              Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
            QApplication::sendEvent(viewport, &event);
        };
        const int initial = scale();
        QCOMPARE(initial % 10, 0);
        wheel(60);
        QCOMPARE(scale(), initial);
        wheel(60);
        QCOMPARE(scale(), initial + 10);
        QVERIFY(sheet->height() > portrait.height());
        wheel(120, Qt::NoModifier);
        QCOMPARE(scale(), initial + 10);
        wheel(-120);
        QCOMPARE(scale(), initial);
        wheel(120 * 40);
        QCOMPARE(percent->text(), QStringLiteral("300%"));
        wheel(-120 * 40);
        QCOMPARE(percent->text(), QStringLiteral("10%"));
        fit->click();
        QCOMPARE(sheet->size(), portrait);
        zoom->click();
        QCOMPARE(scale(), initial + 10);
        QVERIFY(sheet->height() > portrait.height());
        fit->click();
        QCOMPARE(sheet->size(), portrait);
        const auto original = sheet->grab().toImage();
        header->setText(QStringLiteral("Заголовок &f"));
        footer->setText(QStringLiteral("Страница &p"));
        QTRY_VERIFY(sheet->isVisible());
        QVERIFY(original != sheet->grab().toImage());
        QVERIFY(next->isEnabled());
        next->click();
        QVERIFY(previous->isEnabled());
        orientation->setCurrentIndex(1);
        QTRY_VERIFY(sheet->isVisible());
        QVERIFY(sheet->width() > sheet->height());
        const int a3 = paper->findText(QStringLiteral("297 × 420"), Qt::MatchContains);
        if (a3 >= 0) {
            paper->setCurrentIndex(a3);
            QTRY_VERIFY(sheet->isVisible());
            QVERIFY(sheet->width() > sheet->height());
        }
        checked = true;
    });
    auto* action = window.findChild<QAction*>(QStringLiteral("printAction"));
    QVERIFY(action);
    action->trigger();
    if (unavailable)
        QSKIP("Нет доступного принтера");
    QVERIFY(checked);
    QVERIFY(!window.isDocumentModified());
}

void MainWindowTests::printTextPagination() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath(QStringLiteral("pages.pdf"));
    class PageCounter final : public QPdfWriter {
      public:
        using QPdfWriter::QPdfWriter;
        int pages = 1;
        bool newPage() override {
            ++pages;
            return QPdfWriter::newPage();
        }
    };
    PageCounter writer(path);
    writer.setResolution(96);
    writer.setPageSize(QPageSize(QPageSize::A4));
    notex::ui::PrintJob job;
    job.font = QFont(QStringLiteral("Consolas"), 11);
    job.layout = writer.pageLayout();
    QVERIFY(!job.print(writer));
    job.texts = {QStringLiteral("Первая\nстрока"), QStringLiteral("Второй файл\t123"),
                 QString(10000, QLatin1Char('X'))};
    QVERIFY(!job.applyMargins(QMarginsF(150, 10, 150, 10)));
    QVERIFY(job.applyMargins(QMarginsF(10, 10, 10, 10)));
    const std::atomic_bool cancelled{true};
    job.paginate(&cancelled);
    QVERIFY(job.pages.isEmpty());
    job.paginate();
    QVERIFY(job.pages.size() >= 4);
    QVERIFY(job.validSelection());
    job.selection = QPageRanges::fromString(QStringLiteral("5-2"));
    QVERIFY(!job.print(writer));
    job.selection = QPageRanges::fromString(QStringLiteral("2,4"));
    QVERIFY(job.print(writer));
    QCOMPARE(writer.pages, 2);
    QVERIFY(QFileInfo(path).size() > 0);

    // Повтор той же строки по обе стороны длинного абзаца и границ листов.
    const auto row = QStringLiteral("АБ\t 123");
    const auto repeated = (row + QLatin1Char('\n')).repeated(200);
    job.texts = {repeated + QString(400, QLatin1Char('X')) + QLatin1Char('\n') + repeated,
                 QStringLiteral("\n") + row};
    job.paginate();
    int rows = 0;
    for (const auto& page : std::as_const(job.pages)) {
        const auto& text = job.texts.at(page.document);
        for (const auto& line : page.lines) {
            const auto part = QStringView(text).mid(line.start, line.length);
            if (part == row) {
                ++rows;
                QVERIFY(line.start == 0 || text.at(line.start - 1) == QLatin1Char('\n'));
            } else {
                QVERIFY(part.isEmpty() || part == QString(line.length, QLatin1Char('X')));
            }
        }
    }
    QCOMPARE(rows, 401);
}

void MainWindowTests::savingRearmsFileWatcherOnSuccessAndError() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("watched.txt");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({path});
    auto* watcher = controller.findChild<QFileSystemWatcher*>();
    auto* document = window.activeDocument();
    auto* indicator = window.findChild<QLabel*>(QStringLiteral("fileChangeLabel"));
    QVERIFY(watcher && document && indicator);
    for (int i = 0; i < 32; ++i) {
        document->editor()->insertPlainText(QStringLiteral("a"));
        window.saveRequested();
        QVERIFY(!document->isModified());
        QVERIFY(watcher->files().contains(path));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray(i + 1, 'a'));
        file.close();
    }

    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(indicator->isHidden());
    window.encodingChangeRequested(notex::core::TextEncoding::Windows1251);
    document->editor()->insertPlainText(QStringLiteral("😀"));
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        QVERIFY(dialog);
        QTest::keyClick(dialog, Qt::Key_Escape);
    });
    window.saveRequested();
    QVERIFY(document->isModified());
    QVERIFY(document->editor()->document()->isUndoAvailable());
    QCOMPARE(document->state().filePath(), path);
    QVERIFY(watcher->files().contains(path));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray(32, 'a'));
    file.close();
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("external"), 8);
    file.close();
    QTRY_VERIFY(indicator->isVisible());
    QVERIFY(document->isModified());
}

void MainWindowTests::savePreservesRawTextAndHistory_data() {
    QTest::addColumn<QString>("text");
    const auto sample = QStringLiteral("A\u00a0B\u2028C😀\n\n");
    QTest::newRow("short-lines") << sample.repeated(35000);
    QTest::newRow("batches") << (QString(512, u'x') + sample).repeated(1250);
    QTest::newRow("long-line") << (QString(300000, u'a') + sample);
}

void MainWindowTests::savePreservesRawTextAndHistory() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("raw.txt");
    QFETCH(QString, text);
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(text.toUtf8()), text.toUtf8().size());
    file.close();
    MainWindow window;
    notex::application::ApplicationController controller(window);
    window.fileDropped(path);
    auto* document = window.activeDocument();
    QVERIFY(document);
    auto* editor = document->editor();
    editor->insertPlainText(QStringLiteral("Z"));
    QVERIFY(document->isModified());
    window.saveRequested();
    QVERIFY(!document->isModified());
    window.saveRequested();
    QVERIFY(!document->isModified());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), "Z" + text.toUtf8());
    file.close();
    editor->undo();
    QVERIFY(document->isModified());
    editor->redo();
    QVERIFY(!document->isModified());
    window.lineEndingChangeRequested(notex::core::LineEnding::Crlf);
    QVERIFY(document->isModified());
    window.saveRequested();
    QVERIFY(!document->isModified());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), "Z" + QString(text).replace(u'\n', QStringLiteral("\r\n")).toUtf8());
    editor->undo();
    QVERIFY(document->isModified());
    editor->redo();
    QVERIFY(!document->isModified());
}

void MainWindowTests::saveAllWritesOnlyModifiedDocuments() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    MainWindow window;
    notex::application::ApplicationController controller(window);
    for (const auto& name : {"text.txt", "untouched.txt", "format.txt"}) {
        QFile file(directory.filePath(QString::fromLatin1(name)));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("one\r\ntwo"), 8);
        file.close();
        window.fileDropped(file.fileName());
    }
    auto* text = window.documentAt(0);
    auto* untouched = window.documentAt(1);
    auto* format = window.documentAt(2);
    text->editor()->setPlainText(QStringLiteral("changed"));
    window.lineEndingChangeRequested(notex::core::LineEnding::Lf);
    auto* empty = window.addUntitledDocument();
    window.activateDocument(untouched);
    QFile external(untouched->state().filePath());
    QVERIFY(external.open(QIODevice::WriteOnly));
    QCOMPARE(external.write("external"), 8);
    external.close();

    auto* button = window.findChild<QToolButton*>(QStringLiteral("saveAllCommandButton"));
    QVERIFY(button);
    button->click();
    QCOMPARE(window.activeDocument(), untouched);
    QVERIFY(!text->isModified());
    QVERIFY(!format->isModified());
    QVERIFY(!empty->state().hasFilePath());
    QFile first(text->state().filePath());
    QFile last(format->state().filePath());
    QVERIFY(first.open(QIODevice::ReadOnly));
    QVERIFY(external.open(QIODevice::ReadOnly));
    QVERIFY(last.open(QIODevice::ReadOnly));
    QCOMPARE(first.readAll(), QByteArray("changed"));
    QCOMPARE(external.readAll(), QByteArray("external"));
    QCOMPARE(last.readAll(), QByteArray("one\ntwo"));
}

void MainWindowTests::saveAllStopsOnError() {
    using namespace notex::ui;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    MainWindow window;
    notex::application::ApplicationController controller(window);
    for (const auto& name : {"first.txt", "missing/error.txt", "last.txt"}) {
        auto* document = window.addUntitledDocument();
        document->state().setFilePath(directory.filePath(QString::fromLatin1(name)));
        document->editor()->insertPlainText(QStringLiteral("edit"));
    }
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = window.findChild<InAppMessageDialog*>();
        QVERIFY(dialog);
        QTest::keyClick(dialog, Qt::Key_Escape);
    });
    window.saveAllRequested();
    QCOMPARE(window.activeDocument(), window.documentAt(1));
    QVERIFY(!window.documentAt(0)->isModified());
    QVERIFY(window.documentAt(1)->isModified());
    QVERIFY(window.documentAt(2)->isModified());
    QVERIFY(!QFileInfo::exists(window.documentAt(2)->state().filePath()));
}

void MainWindowTests::controllerRenamesActiveFile() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString originalPath = directory.filePath(QStringLiteral("original.txt"));
    const QString renamedPath = directory.filePath(QStringLiteral("renamed.txt"));
    QFile file(originalPath);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("original"), 8);
    file.close();

    notex::ui::MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({originalPath});
    notex::ui::DocumentView* document = window.activeDocument();
    QVERIFY(document != nullptr);
    document->editor()->setPlainText(QStringLiteral("unsaved text"));
    document->setModified(true);

    window.fileRenameRequested(QStringLiteral("renamed.txt"));

    QVERIFY(!QFile::exists(originalPath));
    QVERIFY(QFile::exists(renamedPath));
    QCOMPARE(document->state().filePath(), renamedPath);
    QCOMPARE(document->displayName(), QStringLiteral("renamed.txt"));
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("unsaved text"));
    QVERIFY(document->isModified());
    QFile renamedFile(renamedPath);
    QVERIFY(renamedFile.open(QIODevice::ReadOnly));
    QCOMPARE(renamedFile.readAll(), QByteArray("original"));
}

void MainWindowTests::contextMenuFontCanBeSelectedSeparately() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* menu = window.findChild<QMenu*>(QStringLiteral("zoomMenu"));
    auto* contextMenuFontAction =
        window.findChild<QAction*>(QStringLiteral("contextMenuFontAction"));
    QVERIFY(menu != nullptr);
    QVERIFY(contextMenuFontAction != nullptr);

    menu->ensurePolished();
    const QFont menuLayoutFont = menu->font();
    QVERIFY(menuLayoutFont.pixelSize() > 0);
    QCOMPARE(menuLayoutFont.pointSizeF(), -1.0);
    const QSize menuSizeBeforeFontChange = menu->sizeHint();
    menu->popup(QPoint(200, 200));
    QTRY_VERIFY(menu->isVisible());
    const QSize popupSizeBeforeFontChange = menu->size();
    const QRect firstActionGeometryBeforeFontChange = menu->actionGeometry(menu->actions().at(3));
    menu->hide();
    QMenu referenceMenu(&window);
    QAction* referenceAction = referenceMenu.addAction(QString::fromUtf8("Выделить всё"));
    referenceAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+A")));
    referenceMenu.ensurePolished();
    const QSize referenceSize = referenceMenu.sizeHint();

    const QFont interfaceFont = window.font();
    const QFont editorFont = editor->font();
    QFont selectedFont = menu->property("notexMenuVisualFont").value<QFont>();
    QVERIFY(selectedFont.pixelSize() > 0);
    QCOMPARE(selectedFont.pointSizeF(), -1.0);
    const QFont::HintingPreference initialMenuHinting = selectedFont.hintingPreference();
    QCOMPARE(initialMenuHinting, QFont::PreferVerticalHinting);
    selectedFont.setPixelSize(15);
    selectedFont.setHintingPreference(QFont::PreferNoHinting);
    selectedFont.setStretch(QFont::Expanded);
    selectedFont.setLetterSpacing(QFont::PercentageSpacing, 130.0);

    bool dialogAccepted = false;
    QTimer::singleShot(0, &window, [&] {
        for (QWidget* widget : QApplication::allWidgets()) {
            auto* dialog = qobject_cast<notex::ui::LogicalPixelFontEditor*>(widget);
            if (!dialog || !dialog->isVisibleTo(dialog->window())) {
                continue;
            }

            dialog->setCurrentFont(selectedFont);
            dialogAccepted = true;
            notex::test::applySettingsEditor(dialog);
            return;
        }
    });
    contextMenuFontAction->trigger();
    QCoreApplication::processEvents();

    QVERIFY(dialogAccepted);
    QCOMPARE(window.font(), interfaceFont);
    QCOMPARE(editor->font(), editorFont);
    QFont expectedVisualFont = selectedFont;
    expectedVisualFont.unsetVariableAxis(QFont::Tag("wdth"));
    expectedVisualFont.setStretch(QFont::Unstretched);
    expectedVisualFont.setLetterSpacing(QFont::PercentageSpacing, 100.0);
    expectedVisualFont.setWordSpacing(0.0);
    expectedVisualFont.setPixelSize(selectedFont.pixelSize());
    QCOMPARE(menu->font().family(), menuLayoutFont.family());
    QCOMPARE(menu->font().pixelSize(), menuLayoutFont.pixelSize());
    QCOMPARE(menu->font().pointSizeF(), -1.0);
    const QFont actualVisualFont = menu->property("notexMenuVisualFont").value<QFont>();
    QCOMPARE(actualVisualFont.family(), expectedVisualFont.family());
    QCOMPARE(actualVisualFont.weight(), expectedVisualFont.weight());
    QCOMPARE(actualVisualFont.italic(), expectedVisualFont.italic());
    QCOMPARE(actualVisualFont.pixelSize(), expectedVisualFont.pixelSize());
    QCOMPARE(actualVisualFont.pointSizeF(), -1.0);
    QCOMPARE(actualVisualFont.hintingPreference(), QFont::PreferNoHinting);
    QVERIFY(usesGrayscaleTextAntialiasing(actualVisualFont));
    QCOMPARE(actualVisualFont.stretch(), static_cast<int>(QFont::Unstretched));
    QCOMPARE(actualVisualFont.letterSpacing(), 100.0);
    QCOMPARE(actualVisualFont.wordSpacing(), 0.0);
    auto* zoomInput = menu->findChild<QSpinBox*>(QStringLiteral("zoomPercentInput"));
    QVERIFY(zoomInput);
    QCOMPARE(zoomInput->font(), actualVisualFont);
    auto* zoomEdit = zoomInput->findChild<QLineEdit*>();
    QVERIFY(zoomEdit);
    QCOMPARE(zoomEdit->font(), actualVisualFont);
    for (const auto* endpoint : zoomInput->parentWidget()->findChildren<QLabel*>()) {
        QCOMPARE(endpoint->font(), actualVisualFont);
    }
    QVERIFY(!menu->property("notexMenuGeometryLockedToLayoutFont").toBool());
    QCOMPARE(menu->sizeHint().height(), menuSizeBeforeFontChange.height());
    menu->popup(QPoint(200, 200));
    QTRY_VERIFY(menu->isVisible());
    QCOMPARE(menu->height(), popupSizeBeforeFontChange.height());
    QAction* firstAction = menu->actions().at(3);
    const QRect firstActionGeometry = menu->actionGeometry(firstAction);
    QCOMPARE(firstActionGeometry.height(), firstActionGeometryBeforeFontChange.height());
    const QFontMetricsF visualMetrics(actualVisualFont, menu);
    int widestCommand = 0;
    int widestShortcut = 0;
    for (const QAction* action : menu->actions().mid(3)) {
        widestCommand =
            std::max(widestCommand, qCeil(visualMetrics.horizontalAdvance(action->text())));
        widestShortcut =
            std::max(widestShortcut, qCeil(visualMetrics.horizontalAdvance(
                                         action->shortcut().toString(QKeySequence::NativeText))));
    }
    const int expectedStatusMenuWidth =
        widestCommand + (widestShortcut > 0 ? 30 + widestShortcut : 0) + 30;
    QVERIFY2(firstActionGeometry.width() >= expectedStatusMenuWidth,
             qPrintable(QStringLiteral("Ширина пункта %1 px, ожидается %2 px")
                            .arg(firstActionGeometry.width())
                            .arg(expectedStatusMenuWidth)));
    QVERIFY(visualMetrics.height() <= firstActionGeometry.height() + 1.0);
    const QString shortcutText = firstAction->shortcut().toString(QKeySequence::NativeText);
    const qreal textWidth = visualMetrics.horizontalAdvance(firstAction->text()) +
                            visualMetrics.horizontalAdvance(shortcutText);
    QVERIFY(textWidth <= firstActionGeometry.width() + 1.0);
    const QPixmap menuPixmap = menu->grab();
    const qreal menuDpr = menuPixmap.devicePixelRatio();
    const int trailingInset = menu->property("notexMenuItemHorizontalInset").toInt() +
                              menu->property("notexMenuContentPadding").toInt();
    const int expectedShortcutInkWidth =
        qCeil(visualMetrics.tightBoundingRect(shortcutText).width() * menuDpr);
    const int shortcutRight = qRound((firstActionGeometry.right() - trailingInset) * menuDpr);
    const int commandLeft = firstActionGeometry.left() + trailingInset;
    const int commandRight =
        qRound((commandLeft + visualMetrics.horizontalAdvance(firstAction->text())) * menuDpr);
    const QRect shortcutSearchRect(commandRight + 1, qRound(firstActionGeometry.top() * menuDpr),
                                   shortcutRight - commandRight,
                                   qRound(firstActionGeometry.height() * menuDpr));
    const QRect shortcutInkBounds = contrastingPixelBounds(
        menuPixmap.toImage().copy(shortcutSearchRect), QColor(245, 245, 245));
    QVERIFY2(shortcutInkBounds.width() >= expectedShortcutInkWidth - 3,
             qPrintable(QStringLiteral("Сочетание клавиш обрезано: видимая ширина %1 вместо %2")
                            .arg(shortcutInkBounds.width())
                            .arg(expectedShortcutInkWidth)));
    menu->hide();
    QCOMPARE(referenceMenu.sizeHint(), referenceSize);

    QMenu newMenu(&window);
    QAction* newAction = newMenu.addAction(QString::fromUtf8("Выделить всё"));
    newAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+A")));
    newMenu.ensurePolished();
    QCOMPARE(newMenu.font().family(), menuLayoutFont.family());
    QCOMPARE(newMenu.font().pixelSize(), menuLayoutFont.pixelSize());
    QCOMPARE(newMenu.font().pointSizeF(), -1.0);
    const QFont newMenuVisualFont = newMenu.property("notexMenuVisualFont").value<QFont>();
    QCOMPARE(newMenuVisualFont.family(), expectedVisualFont.family());
    QCOMPARE(newMenuVisualFont.pixelSize(), expectedVisualFont.pixelSize());
    QCOMPARE(newMenuVisualFont.pointSizeF(), -1.0);
    QCOMPARE(newMenu.sizeHint(), referenceSize);
}

int main(int argc, char* argv[]) {
    MainWindowTests::initMain();
    QApplication application(argc, argv);
    application.setAttribute(Qt::AA_Use96Dpi, true);
    if (application.arguments().size() == 3 &&
        application.arguments().at(1) == QStringLiteral("--gray-text-sample")) {
        notex::ui::registerApplicationFonts();
        notex::ui::MainWindow window;
        const auto* document = window.addUntitledDocument();
        const std::array<QFont, 2> fonts{document->editor()->font(), window.statusBar()->font()};
        // Масштаб изображения 1 изолирует поправку покрытия от масштабного хинтинга.
        QImage image(780, 88, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setPen(Qt::black);
        for (int row = 0; row < static_cast<int>(fonts.size()); ++row) {
            painter.setFont(fonts[row]);
            const QString sample = QStringLiteral("Тонкие штрихи: Нйдо Aa 0123");
            for (int i = 0; i < sample.size(); ++i)
                painter.drawText(QPointF(8 + 30 * i, row * 44 + 28), sample.mid(i, 1));
        }
        painter.end();
        return image.save(application.arguments().at(2)) ? 0 : 1;
    }
    MainWindowTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "main_window_tests.moc"
