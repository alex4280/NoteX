#include "support/settings_test_support.h"
#include "support/test_artifacts.h"
#include "support/ui_test_support.h"
#include "ui/animation_settings.h"
#include "ui/appearance_color_settings.h"
#include "ui/application_palette.h"
#include "ui/command_bar.h"
#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/document_settings.h"
#include "ui/document_tab_bar.h"
#include "ui/document_view.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/logical_pixel_font.h"
#include "ui/logical_pixel_font_editor.h"
#include "ui/main_window.h"
#include "ui/rounded_scroll_bar.h"
#include "ui/settings_appearance.h"
#include "ui/settings_changes.h"
#include "ui/settings_controls.h"
#include "ui/settings_page.h"
#include "ui/settings_search_catalog.h"
#include "ui/text_editor.h"
#include "ui/title_bar.h"
#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QFormLayout>
#include <QGraphicsDropShadowEffect>
#include <QGroupBox>
#include <QHelpEvent>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QRawFont>
#include <QScopeGuard>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalSpy>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QStatusBar>
#include <QStyleFactory>
#include <QStyleOptionSlider>
#include <QTabWidget>
#include <QTest>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QtTest/qtestwheel.h>
#include <cmath>
#include <cstdio>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <qt_windows.h>

#include <psapi.h>
#undef small
#endif
namespace {
#ifdef Q_OS_WIN
constexpr int kAppearanceRow = 1;
#else
constexpr int kAppearanceRow = 0;
#endif
} // namespace

using namespace notex::ui;
static SettingsPage* settingsSectionHost(SettingsSection* section) {
    for (auto* parent = section->parentWidget(); parent; parent = parent->parentWidget())
        if (auto* page = qobject_cast<SettingsPage*>(parent))
            return page;
    return nullptr;
}
static void openSettingsSection(SettingsSection* section) {
    auto* page = settingsSectionHost(section);
    QVERIFY(page);
    page->openSection(section);
}
static void closeSettingsSection(SettingsSection* section) {
    auto* page = settingsSectionHost(section);
    QVERIFY(page);
    if (page->currentSection() != section)
        return;
    const int depth =
        page->navigationState().value(QStringLiteral("sectionPath")).toStringList().size();
    auto* parent =
        page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_%1").arg(depth - 1));
    QVERIFY(parent);
    parent->click();
}
static bool settingsSectionIsOpen(SettingsSection* section) {
    auto* page = settingsSectionHost(section);
    return page && page->currentSection() == section;
}

// Проверяем общие стили на тестовых виджетах внутри реальной страницы настроек.
static void addAppearanceFixtures(SettingsPage* page) {
    auto* section =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    section->ensureContent();
    auto* fixture = new QGroupBox(QStringLiteral("Тестовые элементы"), section->content());
    fixture->setProperty("settingsPreviewContainer", true);
    auto* layout = new QVBoxLayout(fixture);
    const auto add = [layout](QWidget* widget, const char* type) {
        widget->setObjectName(QStringLiteral("settingsThemeSample") + QLatin1String(type));
        layout->addWidget(widget);
    };
    auto* field = new SettingsLineEdit(fixture);
    field->setPlaceholderText(QStringLiteral("Подсказка поля"));
    add(field, "Field");
    auto* check = new SettingsCheckBox(QStringLiteral("Флажок"), fixture);
    check->setChecked(true);
    add(check, "Check");
    auto* toggle = new SettingsSwitch(QStringLiteral("Свитч"), fixture);
    toggle->setChecked(true);
    add(toggle, "Switch");
    auto* disabled = new SettingsSwitch(QStringLiteral("Недоступный свитч"), fixture);
    disabled->setEnabled(false);
    add(disabled, "DisabledSwitch");
    auto* radio = new SettingsRadioButton(QStringLiteral("Выбранный вариант"), fixture);
    radio->setChecked(true);
    add(radio, "Radio");
    auto* combo = new SettingsComboBox(fixture);
    combo->addItems({QStringLiteral("Первый вариант"), QStringLiteral("Второй вариант")});
    add(combo, "Combo");
    add(new SettingsPushButton(QStringLiteral("Кнопка"), fixture), "Button");
    static_cast<QVBoxLayout*>(section->content()->layout())->insertWidget(0, fixture);
    applySettingsAppearance(page);
}

template <class T> static T* themeParameter(SettingsPage* page, const QString& key) {
    const auto name = QStringLiteral("settingsThemeParameter_") + key;
    if (auto* control = page->findChild<T*>(name))
        return control;
    page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"))
        ->ensureContent();
    if (auto* control = page->findChild<T*>(name))
        return control;
    for (const auto& parameter : settingsAppearanceParameters())
        if (parameter.key == key && !parameter.group.isEmpty()) {
            auto* group = page->findChild<SettingsSection*>(
                QStringLiteral("settingsTheme_") + parameter.group + QStringLiteral("Section"));
            if (group)
                group->ensureContent();
            break;
        }
    return page->findChild<T*>(name);
}
class SettingsPageTests final : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() { QVERIFY(notex::test::verifyExpectedDevicePixelRatio()); }
    void documentsAndPanelsSurviveNavigation();
    void shortcutsDoNotChangeHiddenDocument();
    void searchAndInventory();
    void searchNavigationAndScrollTargets();
    void dependencyWarningsFollowSwitches();
    void warningIconsCenterOnSwitchRows();
    void compactCategoriesAndFormatting();
    void radioIndicatorUsesSelectedEffectSettings();
    void categoryHighlightsUseVisibleInsets();
    void searchResultsCancelPointerSelection();
    void searchResultsShareSurfaceAndWrap();
    void searchResultsReserveScrollBarSpace();
    void searchResultsScrollSmoothly();
    void searchResultsWheelStartsGentlyAndKeepsSpeed();
    void searchResultsFollowBrowserWheelTrace();
    void searchResultsSizeCacheTracksChanges();
    void searchResultsCachesPreserveRendering();
    void searchResultsScrollReusesPixels();
    void searchResultsScrollingCanBeInterrupted();
    void searchResultsScrollSettingsApplyImmediately();
    void wheelOverClosedComboScrollsPage();
    void comboPopupMatchesMenus();
    void comboPopupEdgesAndScrollBar();
    void comboPopupTextAndArrowInsets();
    void comboPopupFullTextAndHighlightGap();
    void comboPopupFirstOpeningGeometry();
    void comboSizeTracksItemsAndFont();
    void comboPopupFontNamesStayComplete();
    void fontFamilyNamesUseCompleteMetadata();
    void settingValuesIgnoreWheel();
    void numberFieldsShareAppearance();
    void sectionNavigationDoesNotFocusFirstControl();
    void settingsCardsApplyIndependentGaps();
    void firstCardHeadingInitialGap();
    void cardLabelsUseAvailableWidth();
    void sectionDescriptionsAndColorSwatches();
    void quickColorPickerAndInlineHex();
    void colorButtonGapsAreIndependent();
    void popupHexHasProtectedPrefix();
    void quickColorSurfacesAndDrag();
    void emptySearchResultHasOwnAppearance();
    void searchResultTextUsesVisibleInsets();
    void embeddedEditorsApplyImmediately();
    void groupsAndFocusedControlsHaveNoFrames();
    void sharedSettingsAndDocumentCommands();
    void reportIsEmbedded();
    void realWindowGeometryAndScreenshots();
    void sectionHeadingUsesOpticalCenter();
    void editorScrollSurvivesSettingsAndResize();
    void titleHeaderAndColors();
    void settingsAreaBackgroundsAreIndependent();
    void settingsTitleUsesOpticalCenter();
    void settingsCaptionHasSevenPixelGap();
    void switchesApplyImmediatelyAndRemainAccessible();
    void switchLabelsHaveOpticalCenter();
    void clearButtonAppearanceIsConfigurable();
    void settingsSearchShadowIsSymmetric();
    void searchPlaceholderUsesItsOwnFont();
    void customizationInventoryAndReset();
    void menuAppearanceHasNoDuplicateEditors();
    void appearanceCardsGroupRelatedControls();
    void elementColorsAreIndependent();
    void sectionHeadersHaveSingleFrame();
    void fontFamilyTextIsNotClipped();
    void fontLabelsHaveNoUnderlines();
    void fontPreviewUsesSettingsCard();
    void nestedSectionsHaveSeparateCards();
    void pagesKeepBottomCardSpacing();
    void textSelectionsAndSearchClearHover();
    void sectionCardsHighlightStates();
    void categoryNavigationFadesUniformly();
    void smallerBackArrowKeepsPosition();
    void backButtonHighlightHasFivePixelInsets();
    void frameAndShadowControlsApply();
    void windowButtonHighlightsKeepOriginalHeight();
    void requestedAppearanceDefaults();
    void scrollBarsHaveRequestedWidthsWithoutMovingContent();
    void settingsSearchHoverKeepsNormalBorder();
    void hoverSwitchesApplyToWidgetsAndMenus();
    void customizationAppliesToRealWidgets();
    void customizationControlsAndMenus();
    void customizationAnimationsCanBeInterrupted();
    void customizationDefaultsBelongToProcess();
    void settingsTypographyAndCenteredSearch();
    void customizationIsLazyAndSearchable();
    void hiddenControlsSynchronizeWhenShown();
    void unchangedColorsKeepTheirSwatches();
    void appearanceChangesDoNotRestyleHiddenCategories();
    void unopenedSectionsStayUnallocatedAndCloseReleasesPage();
    void searchFindsUnopenedSections();
    void lazySearchCatalogMatchesControls();
    void navigationSurvivesPageRecreation();
    void cardsOpenPagesAndBreadcrumbsNavigate();
    void breadcrumbTextHasSixteenPixelInsets();
    void breadcrumbStatesAndArrowsAreCentered();
    void breadcrumbLabelsHaveEqualInsets();
    void breadcrumbRowAndScrollBarEdges();
    void roundedFramesHaveUniformThickness();
};
void SettingsPageTests::unopenedSectionsStayUnallocatedAndCloseReleasesPage() {
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    auto* page = window.settingsPage();
    for (const auto* name :
         {"appearanceColorDialog", "animationSettingsPage", "contextMenuAppearanceDialog",
          "messageAppearanceDialog", "menuVisibilityDialog", "settingsAppearanceCustomization"})
        QVERIFY2(!page->findChild<QWidget*>(QString::fromLatin1(name)), name);
    auto* section =
        page->findChild<SettingsSection*>(QStringLiteral("settingsAppearanceColorsButtonSection"));
    const QSignalSpy created(section, &SettingsSection::contentCreated);
    openSettingsSection(section);
    closeSettingsSection(section);
    openSettingsSection(section);
    QCOMPARE(created.size(), 1);
    QPointer<SettingsPage> released = page;
    QPointer<QWidget> releasedContent =
        page->findChild<QWidget*>(QStringLiteral("appearanceColorDialog"));
    QVERIFY(releasedContent);
    window.returnToEditor();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(released.isNull());
    QVERIFY(releasedContent.isNull());
    QVERIFY(!window.findChild<SettingsPage*>());
    window.showSettingsPage();
    page = window.settingsPage();
    QVERIFY(settingsSectionIsOpen(page->findChild<SettingsSection*>(
        QStringLiteral("settingsAppearanceColorsButtonSection"))));
    QVERIFY(page->findChild<QWidget*>(QStringLiteral("appearanceColorDialog")));
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("animationSettingsPage")));
}
void SettingsPageTests::searchFindsUnopenedSections() {
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    auto* page = window.settingsPage();
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = page->findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    const auto initialWidgets = page->findChildren<QWidget*>();
    search->setText(QStringLiteral("Тень текстового поля Ширина"));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const auto foundWidgets = page->findChildren<QWidget*>();
    if (foundWidgets.size() != initialWidgets.size())
        for (const auto* widget : foundWidgets)
            if (!initialWidgets.contains(widget))
                qInfo() << "SEARCH_CREATED_WIDGET" << widget << widget->parentWidget();
    QCOMPARE(foundWidgets.size(), initialWidgets.size());
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("editorShadowDialog")));
    QListWidgetItem* selected = nullptr;
    for (int i = 0; i < results->count(); ++i)
        if (results->item(i)->text().startsWith(QStringLiteral("Ширина:")))
            selected = results->item(i);
    QVERIFY(selected);
    emit results->itemActivated(selected);
    auto* spin = page->findChild<QSpinBox*>(QStringLiteral("editorShadowWidthSpinBox"));
    QVERIFY(spin);
    QTRY_VERIFY(spin->isVisible());
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("animationSettingsPage")));
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("contextMenuAppearanceDialog")));
}
void SettingsPageTests::lazySearchCatalogMatchesControls() {
    MainWindow window;
    auto* page = window.settingsPage();
    QHash<QString, QHash<QString, QString>> catalog;
    for (const auto& group : detail::lazySettingsSearchGroups)
        for (int i = group.first; i < group.first + group.count; ++i) {
            const auto& control = detail::lazySettingsSearchControls[i];
            auto& names = catalog[QString::fromUtf8(group.section)];
            const QString name = QString::fromUtf8(control.name);
            QVERIFY2(!names.contains(name), qPrintable(name));
            names.insert(name, QString::fromUtf8(control.title));
        }
    for (auto it = catalog.cbegin(); it != catalog.cend(); ++it) {
        auto* section = page->findChild<SettingsSection*>(it.key());
        QVERIFY(section);
        section->ensureContent();
        QHash<QString, QString> actual;
        for (auto* control : section->findChildren<QWidget*>()) {
            const auto name = control->objectName();
            if (control == section->heading() || name.isEmpty() ||
                name == QStringLiteral("ScrollLeftButton") ||
                name == QStringLiteral("ScrollRightButton") ||
                (!qobject_cast<QAbstractButton*>(control) &&
                 !qobject_cast<QAbstractSpinBox*>(control) && !qobject_cast<QComboBox*>(control)))
                continue;
            QString title = control->accessibleName();
            if (auto* button = qobject_cast<QAbstractButton*>(control); title.isEmpty() && button)
                title = button->text();
            for (auto* ancestor = control->parentWidget(); title.isEmpty() && ancestor != section;
                 ancestor = ancestor->parentWidget())
                if (auto* form = qobject_cast<QFormLayout*>(ancestor->layout()))
                    if (auto* label = qobject_cast<QLabel*>(form->labelForField(control)))
                        title = label->text();
            title.remove(QLatin1Char('&'));
            if (!title.isEmpty())
                actual.insert(name, title);
        }
        for (auto name = it.value().cbegin(); name != it.value().cend(); ++name) {
            QVERIFY2(actual.contains(name.key()),
                     qPrintable(it.key() + QStringLiteral(" → ") + name.key()));
            // HEX кнопки зависит от текущего значения и не является подписью параметра.
            if (!name.value().startsWith(QLatin1Char('#')))
                QCOMPARE(actual.value(name.key()), name.value());
        }
        QCOMPARE(actual.size(), it.value().size());
    }
}
void SettingsPageTests::navigationSurvivesPageRecreation() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1000, 720);
    window.show();
    window.showSettingsPage();
    auto* page = window.settingsPage();
    auto* section =
        page->findChild<SettingsSection*>(QStringLiteral("settingsAnimationsButtonSection"));
    openSettingsSection(section);
    auto* tabs = page->findChild<QTabWidget*>(QStringLiteral("animationSettingsTabs"));
    tabs->setCurrentIndex(2);
    QTest::qWait(100);
    auto* pages = page->findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    auto* scroll =
        qobject_cast<QScrollArea*>(pages->widget(pages->count() - 1))->verticalScrollBar();
    QVERIFY(scroll->maximum() > 30);
    scroll->setValue(30);
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    categories->setCurrentRow(kAppearanceRow + 2);
    window.returnToEditor();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    window.showSettingsPage();
    page = window.settingsPage();
    categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    QCOMPARE(categories->currentRow(), kAppearanceRow + 2);
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("animationSettingsPage")));
    categories->setCurrentRow(categories->count() - 1);
    section = page->findChild<SettingsSection*>(QStringLiteral("settingsAnimationsButtonSection"));
    QVERIFY(!settingsSectionIsOpen(section));
    openSettingsSection(section);
    tabs = page->findChild<QTabWidget*>(QStringLiteral("animationSettingsTabs"));
    QVERIFY(tabs);
    QCOMPARE(tabs->currentIndex(), 2);
    closeSettingsSection(section);
    pages = page->findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    scroll = qobject_cast<QScrollArea*>(pages->widget(pages->count() - 1))->verticalScrollBar();
    QTRY_COMPARE(scroll->value(), 30);
    auto* outer =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    openSettingsSection(outer);
    auto* inner = page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ПоляSection"));
    openSettingsSection(inner);
    window.returnToEditor();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    window.showSettingsPage();
    inner = window.settingsPage()->findChild<SettingsSection*>(
        QStringLiteral("settingsTheme_ПоляSection"));
    QVERIFY(inner && settingsSectionIsOpen(inner));
}
void SettingsPageTests::cardsOpenPagesAndBreadcrumbsNavigate() {
    MainWindow window;
    auto* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("Текст остаётся в документе"));
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    categories->setCurrentRow(categories->count() - 1);
    auto* outer =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    QVERIFY(!outer->heading()->isCheckable());
    const QSize cardSize = outer->size();
    QTest::mouseClick(outer, Qt::LeftButton, Qt::NoModifier, QPoint(3, outer->height() / 2));
    QCOMPARE(page->currentSection(), outer);
    QCOMPARE(outer->size(), cardSize);
    QVERIFY(!outer->isVisible());
    QVERIFY(outer->content()->isVisible());
    QVERIFY(!outer->isAncestorOf(outer->content()));
    QTest::qWait(80);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-navigation-menu.png"))));
    QCOMPARE(page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_0"))->text(),
             QStringLiteral("Для разработчиков"));
    auto* inner = page->findChild<SettingsSection*>(
        QStringLiteral("settingsTheme_Горизонтальная прокруткаSection"));
    QVERIFY(inner);
    inner->heading()->setFocus();
    QTest::keyClick(inner->heading(), Qt::Key_Space);
    QCOMPARE(page->currentSection(), inner);
    QCOMPARE(page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_2"))->text(),
             QStringLiteral("Горизонтальная прокрутка"));
    QTest::qWait(80);
    QVERIFY(
        window.grab().save(QDir(notex::test::testArtifactDirectory())
                               .filePath(QStringLiteral("settings-navigation-subsection.png"))));
    page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_1"))->click();
    QCOMPARE(page->currentSection(), outer);
    for (const bool top : {true, false}) {
        page->openSection(inner);
        auto* category = page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_0"));
        QTest::mouseClick(category, Qt::LeftButton, Qt::NoModifier,
                          QPoint(category->width() / 2, top ? 1 : category->height() - 2));
        QVERIFY(!page->currentSection());
        QVERIFY(window.isSettingsPageOpen());
    }
    page->openSection(inner);
    window.resize(640, 760);
    QTest::qWait(40);
    QVERIFY(
        page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumbOverflow"))->isVisible());
    QVERIFY(page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_2"))->isVisible());
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-navigation-narrow.png"))));
    window.resize(1040, 760);
    QTest::qWait(40);
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    search->setText(QStringLiteral("Размер стрелки"));
    search->clear();
    QCOMPARE(page->currentSection(), inner);
    window.findChild<QPushButton*>(QStringLiteral("settingsBackButton"))->click();
    QVERIFY(!window.isSettingsPageOpen());
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("Текст остаётся в документе"));
}
void SettingsPageTests::breadcrumbTextHasSixteenPixelInsets() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.height"), 36);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* button = page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_0"));
    const QColor color = settingsAppearanceColor(QStringLiteral("Путь настроек.currentText"));
    // Изолируем растр кнопки внутри настоящего окна: соседняя панель на нижней
    // границе снимка окна иначе попадает в разность кадров как часть «текста».
    const auto capture = [&] { return button->grab().toImage(); };
    for (const int size : {14, 24}) {
        auto font = settingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentFont"))
                        .value<QFont>();
        font.setPixelSize(size);
        for (const char* state : {"current", "previous", "hovered"})
            setSettingsAppearanceValue(*qApp,
                                       QStringLiteral("Путь настроек.") + QLatin1String(state) +
                                           QStringLiteral("Font"),
                                       font);
        QImage reference(QSize(100, 100), QImage::Format_ARGB32_Premultiplied);
        reference.setDevicePixelRatio(window.devicePixelRatioF());
        reference.fill(Qt::transparent);
        QPainter referencePainter(&reference);
        referencePainter.setFont(font);
        referencePainter.drawText(QPointF(2, QFontMetricsF(font).ascent() + 2),
                                  QStringLiteral("H"));
        referencePainter.end();
        QRect referenceInk;
        for (int y = 0; y < reference.height(); ++y)
            for (int x = 0; x < reference.width(); ++x)
                if (qAlpha(reference.pixel(x, y)))
                    referenceInk |= QRect(x, y, 1, 1);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.height"),
                                   qCeil(referenceInk.height() / window.devicePixelRatioF()) + 32);
        for (const auto& label : {QStringLiteral("H"), QStringLiteral("НН"),
                                  QStringLiteral("Путь — длинное название подраздела")}) {
            button->setText(label);
            setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentText"),
                                       QColor(Qt::transparent));
            QTRY_COMPARE(button->font().pixelSize(), size);
            QTRY_COMPARE(button->height(), button->sizeHint().height());
            QTest::qWait(40);
            const auto blank = capture();
            setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentText"), color);
            QTest::qWait(40);
            const auto ink = capture();
            QCOMPARE(ink.size(), blank.size());
            QRect bounds;
            for (int y = 0; y < ink.height(); ++y)
                for (int x = 0; x < ink.width(); ++x)
                    if (ink.pixel(x, y) != blank.pixel(x, y))
                        bounds |= QRect(x, y, 1, 1);
            QVERIFY(!bounds.isEmpty());
            const int expected = qRound(16 * ink.devicePixelRatio());
            const int bottom = ink.height() - bounds.bottom() - 1;
            if (label == QStringLiteral("H")) {
                QCOMPARE(qMin(bounds.top(), bottom), expected);
                QCOMPARE(qAbs(bounds.top() - bottom), (ink.height() - bounds.height()) % 2);
            } else {
                QVERIFY(bounds.top() >= expected);
                QVERIFY(bottom >=
                        expected - qCeil(button->fontMetrics().descent() * ink.devicePixelRatio()));
            }
            qInfo() << "SETTINGS_BREADCRUMB_INSETS" << size << label << bounds.top() << bottom
                    << "physical px; DPR" << ink.devicePixelRatio();
            const QDir artifacts(notex::test::testArtifactDirectory());
            QVERIFY(window.grab().save(
                artifacts.filePath(QStringLiteral("settings-breadcrumb-%1-%2.png")
                                       .arg(size)
                                       .arg(label == QStringLiteral("H")    ? 0
                                            : label == QStringLiteral("НН") ? 1
                                                                            : 2))));
            QVERIFY(
                ink.scaled(ink.size() * 4)
                    .save(artifacts.filePath(QStringLiteral("settings-breadcrumb-detail-%1-%2.png")
                                                 .arg(size)
                                                 .arg(label == QStringLiteral("H")    ? 0
                                                      : label == QStringLiteral("НН") ? 1
                                                                                      : 2))));
        }
    }
}
void SettingsPageTests::breadcrumbStatesAndArrowsAreCentered() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    setAnimationsEnabled(*qApp, false);
    MainWindow window;
    window.setWindowFlag(Qt::WindowStaysOnTopHint);
    window.addUntitledDocument();
    window.resize(1040, 820);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ПоляSection")));
    auto* previous = page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_1"));
    auto* current = page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_2"));
    auto* arrow = page->findChild<QWidget*>(QStringLiteral("settingsBreadcrumbSeparator_1"));
    auto* panel = page->findChild<QWidget*>(QStringLiteral("settingsBreadcrumbs"));
    QVERIFY(previous && current && arrow && panel);
    previous->setText(QStringLiteral("H"));
    current->setText(QStringLiteral("H"));
    const QColor background("#e9edf1"), currentColor("#881122"), previousColor("#227733"),
        hoverColor("#2244aa"), arrowColor("#775500");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.background"), background);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentText"), currentColor);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.previousText"), previousColor);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.hoveredText"), hoverColor);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.arrow"), arrowColor);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.arrowSize"), 10);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.arrowStroke"), 20);
    const auto capture = [&] {
        QCoreApplication::processEvents();
        return window.grab().toImage();
    };
    const auto inkBounds = [&window](const QImage& frame, QWidget* widget, const QColor& color) {
        const qreal dpr = frame.devicePixelRatio();
        const auto point = widget->mapTo(&window, QPoint());
        const QRect pixels(qRound(point.x() * dpr), qRound(point.y() * dpr),
                           qRound(widget->width() * dpr), qRound(widget->height() * dpr));
        QRect bounds;
        for (int y = pixels.top(); y <= pixels.bottom(); ++y)
            for (int x = pixels.left(); x <= pixels.right(); ++x)
                if (frame.pixelColor(x, y) == color)
                    bounds |= QRect(x, y, 1, 1);
        return bounds;
    };
    const auto visibleInkBounds = [&window, &background](const QImage& frame, QWidget* widget) {
        const qreal dpr = frame.devicePixelRatio();
        const auto point = widget->mapTo(&window, QPoint());
        const QRect pixels(qRound(point.x() * dpr), qRound(point.y() * dpr),
                           qRound(widget->width() * dpr), qRound(widget->height() * dpr));
        QRect bounds;
        for (int y = pixels.top(); y <= pixels.bottom(); ++y)
            for (int x = pixels.left(); x <= pixels.right(); ++x)
                if (frame.pixelColor(x, y) != background)
                    bounds |= QRect(x, y, 1, 1);
        return bounds;
    };
    for (const int size : {14, 24}) {
        QFont font = settingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentFont"))
                         .value<QFont>();
        font.setPixelSize(size);
        for (const char* mode : {"current", "previous", "hovered"})
            setSettingsAppearanceValue(*qApp,
                                       QStringLiteral("Путь настроек.") + QLatin1String(mode) +
                                           QStringLiteral("Font"),
                                       font);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.height"),
                                   size == 14 ? 42 : 62);
        QTRY_COMPARE(panel->height(), size == 14 ? 42 : 62);
        previous->clearFocus();
        QTest::mouseMove(window.windowHandle(), QPoint(300, 350));
        QTRY_VERIFY(!previous->underMouse());
        const auto idle = capture();
        const auto currentInk = visibleInkBounds(idle, current);
        const auto previousInk = visibleInkBounds(idle, previous);
        const auto arrowInk = visibleInkBounds(idle, arrow);
        QVERIFY(!currentInk.isEmpty() && !previousInk.isEmpty() && !arrowInk.isEmpty());
        for (const auto& text : {currentInk, previousInk}) {
            const int difference =
                qAbs(text.top() + text.bottom() - arrowInk.top() - arrowInk.bottom());
            QVERIFY2(
                difference <= (text.height() + arrowInk.height()) % 2,
                qPrintable(QStringLiteral("Центры букв и стрелки отличаются на %1 физических px")
                               .arg(difference / 2.0)));
        }
        const auto geometry = previous->geometry();
        QTest::mouseMove(window.windowHandle(),
                         previous->mapTo(&window, previous->rect().center()));
        QTRY_VERIFY(previous->underMouse());
        const auto hovered = capture();
        QVERIFY(!inkBounds(hovered, previous, hoverColor).isEmpty());
        QVERIFY(inkBounds(hovered, previous, previousColor).isEmpty());
        QCOMPARE(previous->geometry(), geometry);
        const auto point = previous->mapTo(&window, QPoint(previous->width() / 2, 1));
        QCOMPARE(hovered.pixelColor(qRound(point.x() * hovered.devicePixelRatio()),
                                    qRound(point.y() * hovered.devicePixelRatio())),
                 background);
        qInfo() << "BREADCRUMB_CENTERS" << size << currentInk << previousInk << arrowInk << "DPR"
                << window.devicePixelRatioF();
        QVERIFY(
            hovered.save(QDir(notex::test::testArtifactDirectory())
                             .filePath(QStringLiteral("settings-path-states-%1.png").arg(size))));
    }
    QFont previousFont = previous->font();
    previousFont.setPixelSize(18);
    QFont currentFont = current->font();
    currentFont.setPixelSize(22);
    QFont hoverFont = previousFont;
    hoverFont.setPixelSize(26);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.previousFont"), previousFont);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentFont"), currentFont);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.hoveredFont"), hoverFont);
    QTRY_COMPARE(previous->font().pixelSize(), 26);
    QCOMPARE(current->font().pixelSize(), 22);
    QTRY_COMPARE(previous->width(), previous->sizeHint().width());
    const auto widthBefore = previous->width();
    QTest::mouseMove(&window, QPoint(300, 350));
    QTest::mouseMove(window.windowHandle(), QPoint(300, 350));
    QTRY_COMPARE(previous->font().pixelSize(), 18);
    QCOMPARE(previous->width(), widthBefore);
    resetSettingsAppearance(*qApp, QStringLiteral("Путь настроек"));
    QTRY_COMPARE(panel->height(), 42);
}

void SettingsPageTests::breadcrumbLabelsHaveEqualInsets() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 820);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_Путь настроекSection")));
    const QList<QPushButton*> buttons{
        page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_0")),
        page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_1")),
        page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_2"))};
    const QStringList labels{QStringLiteral("Внешний вид"), QStringLiteral("Меню настроек"),
                             QStringLiteral("Путь настроек")};
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* content = page->findChild<QWidget*>(QStringLiteral("settingsRightStack"));
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (const int size : {16, 24}) {
        auto font = settingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentFont"))
                        .value<QFont>();
        font.setPixelSize(size);
        for (const char* state : {"current", "previous", "hovered"})
            setSettingsAppearanceValue(*qApp,
                                       QStringLiteral("Путь настроек.") + QLatin1String(state) +
                                           QStringLiteral("Font"),
                                       font);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.height"),
                                   size == 16 ? 42 : 62);
        for (int rotation = 0; rotation < labels.size(); ++rotation) {
            for (int i = 0; i < buttons.size(); ++i)
                buttons[i]->setText(labels[(i + rotation) % labels.size()]);
            for (int hovered = -1; hovered < 2; ++hovered) {
                auto* target = hovered < 0 ? static_cast<QWidget*>(search) : buttons[hovered];
                QTest::mouseMove(target, target->rect().center());
                QTest::mouseMove(window.windowHandle(),
                                 target->mapTo(&window, target->rect().center()));
                for (const char* state : {"current", "previous", "hovered"})
                    setSettingsAppearanceValue(*qApp,
                                               QStringLiteral("Путь настроек.") +
                                                   QLatin1String(state) + QStringLiteral("Text"),
                                               QColor(Qt::transparent));
                QTest::qWait(30);
                const auto blank = window.grab().toImage();
                for (const char* state : {"current", "previous", "hovered"})
                    setSettingsAppearanceValue(*qApp,
                                               QStringLiteral("Путь настроек.") +
                                                   QLatin1String(state) + QStringLiteral("Text"),
                                               QColor("#1e1e1e"));
                QTest::qWait(30);
                const auto frame = window.grab().toImage();
                QVERIFY(
                    frame.save(artifacts.filePath(QStringLiteral("settings-all-labels-%1-%2-%3.png")
                                                      .arg(size)
                                                      .arg(rotation)
                                                      .arg(hovered))));
                const qreal dpr = frame.devicePixelRatio();
                const int rowTop =
                    qRound(search->mapTo(&window, QPoint(0, search->height())).y() * dpr);
                const int rowBottom = qRound(content->mapTo(&window, QPoint()).y() * dpr);
                for (int i = 0; i < buttons.size(); ++i) {
                    auto* button = buttons[i];
                    QVERIFY(button->isVisible());
                    const auto origin = button->mapTo(&window, QPoint());
                    const QRect area(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                                     qRound(button->width() * dpr), qRound(button->height() * dpr));
                    QRect ink;
                    for (int y = area.top(); y <= area.bottom(); ++y)
                        for (int x = area.left(); x <= area.right(); ++x)
                            if (frame.pixel(x, y) != blank.pixel(x, y))
                                ink |= QRect(x, y, 1, 1);
                    QVERIFY(!ink.isEmpty());
                    if (i == 0)
                        QVERIFY(ink.left() - area.left() <= qCeil(2 * dpr));
                    // Первые В/М/П имеют прямой штрих на всю основную высоту букв.
                    // Берём левую половину первой буквы: й, д, р и у далее в подписи
                    // не должны менять ни её положение, ни критерий измерения.
                    const int width =
                        qMax(1, qFloor(QFontMetricsF(button->font())
                                           .horizontalAdvance(button->text().left(1)) *
                                       dpr / 2));
                    QRect capital;
                    for (int y = area.top(); y <= area.bottom(); ++y)
                        for (int x = ink.left(); x < ink.left() + width; ++x)
                            if (frame.pixel(x, y) != blank.pixel(x, y))
                                capital |= QRect(x, y, 1, 1);
                    QVERIFY(!capital.isEmpty());
                    const int top = capital.top() - rowTop,
                              bottom = rowBottom - capital.bottom() - 1;
                    qInfo() << "BREADCRUMB_LABEL_INSETS" << size << rotation << hovered << i
                            << button->text() << top << bottom << "DPR" << dpr;
                    QCOMPARE(qAbs(top - bottom), (rowBottom - rowTop - capital.height()) % 2);
                    if (size == 16 && dpr == 1) {
                        QCOMPARE(top, 22);
                        QCOMPARE(bottom, 22);
                    }
                }
            }
        }
    }
}

void SettingsPageTests::breadcrumbRowAndScrollBarEdges() {
    const auto restore = qScopeGuard([] {
        resetSettingsAppearance(*qApp);
        resetAnimationSettings(*qApp);
    });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 820);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("settingsSessionNotice")));
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_Путь настроекSection")));
    auto* current = page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_2"));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* stack = page->findChild<QStackedWidget*>(QStringLiteral("settingsRightStack"));
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (const int size : {16, 24}) {
        auto font = settingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentFont"))
                        .value<QFont>();
        font.setPixelSize(size);
        for (const char* state : {"current", "previous", "hovered"})
            setSettingsAppearanceValue(*qApp,
                                       QStringLiteral("Путь настроек.") + QLatin1String(state) +
                                           QStringLiteral("Font"),
                                       font);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.height"),
                                   size == 16 ? 42 : 62);
        int labelIndex = 0;
        for (const auto& label : {QStringLiteral("НН"), QStringLiteral("Путь настроек"),
                                  QStringLiteral("Новый длинный путь с буквами р, у, ф")}) {
            current->setText(label);
            setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentText"),
                                       QColor(Qt::transparent));
            QTest::qWait(50);
            const auto blank = window.grab().toImage();
            setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.currentText"),
                                       QColor("#192a3c"));
            QTest::qWait(50);
            const auto frame = window.grab().toImage();
            const qreal dpr = frame.devicePixelRatio();
            const auto origin = current->mapTo(&window, QPoint());
            const QRect area(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                             qRound(current->width() * dpr), qRound(current->height() * dpr));
            QRect ink;
            for (int y = area.top(); y <= area.bottom(); ++y)
                for (int x = area.left(); x <= area.right(); ++x)
                    if (frame.pixel(x, y) != blank.pixel(x, y))
                        ink |= QRect(x, y, 1, 1);
            QVERIFY(!ink.isEmpty());
            const int capitalWidth =
                qMax(1, qFloor(QFontMetricsF(current->font()).horizontalAdvance(label.left(1)) *
                               dpr / 2));
            QRect capital;
            for (int y = area.top(); y <= area.bottom(); ++y)
                for (int x = ink.left(); x < ink.left() + capitalWidth; ++x)
                    if (frame.pixel(x, y) != blank.pixel(x, y))
                        capital |= QRect(x, y, 1, 1);
            QVERIFY(!capital.isEmpty());
            const int rowTop =
                qRound(search->mapTo(&window, QPoint(0, search->height())).y() * dpr);
            const int rowBottom = qRound(stack->mapTo(&window, QPoint()).y() * dpr);
            const int top = capital.top() - rowTop, bottom = rowBottom - capital.bottom() - 1;
            QCOMPARE(qAbs(top - bottom), (rowBottom - rowTop - capital.height()) % 2);
            qInfo() << "SETTINGS_PATH_ROW" << size << label << top << bottom << "physical px; DPR"
                    << dpr;
            QVERIFY(frame.save(artifacts.filePath(
                QStringLiteral("settings-path-row-%1-%2.png").arg(size).arg(labelIndex++))));
        }
    }
    auto* scroll = qobject_cast<QScrollArea*>(stack->currentWidget());
    QVERIFY(scroll);
    scroll->widget()->setMinimumSize(window.width() + 200, window.height() + 300);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    QTest::qWait(50);
    auto* vertical = scroll->verticalScrollBar();
    auto* horizontal = scroll->horizontalScrollBar();
    QCOMPARE(vertical->mapTo(&window, QPoint(vertical->width(), 0)).x(), window.width());
    QCOMPARE(horizontal->mapTo(&window, QPoint(0, horizontal->height())).y(), window.height());
    setAnimationSettings(*qApp, AnimationRole::VerticalScrollBar,
                         {true, 431, QEasingCurve::Linear});
    setAnimationSettings(*qApp, AnimationRole::SettingsVerticalScrollBar,
                         {true, 187, QEasingCurve::OutCubic});
    auto timing = animationTiming(*qApp);
    timing.insert(QStringLiteral("hoverDelayMs"), 0);
    setAnimationTiming(*qApp, timing);
    setAnimationsEnabled(*qApp, true);
    auto* animation =
        vertical->findChild<QVariantAnimation*>(QStringLiteral("scrollBarHoverAnimation"));
    QVERIFY(animation);
    // Указатель мог находиться над полосой ещё до изменения её длительности.
    QTest::mouseMove(search, search->rect().center());
    QTest::mouseMove(window.windowHandle(), search->mapTo(&window, search->rect().center()));
    QTRY_VERIFY(!vertical->underMouse());
    QTRY_COMPARE(animation->currentValue().toReal(), 0.0);
    QTest::mouseMove(vertical, vertical->rect().center());
    QTest::mouseMove(window.windowHandle(), vertical->mapTo(&window, vertical->rect().center()));
    QTRY_COMPARE(animation->duration(), 187);
    QCOMPARE(animation->easingCurve().type(), QEasingCurve::OutCubic);
    QCOMPARE(animationDuration(*qApp, AnimationRole::VerticalScrollBar), 431);
    QVERIFY(
        window.grab().save(artifacts.filePath(QStringLiteral("settings-scroll-window-edges.png"))));
}

void SettingsPageTests::roundedFramesHaveUniformThickness() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    setAnimationsEnabled(*qApp, false);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* host = new QWidget(page);
    host->setGeometry(220, 100, 600, 250);
    host->setStyleSheet(QStringLiteral("background: white;"));
    const QList<QPair<QWidget*, QString>> controls{
        {new SettingsPushButton(host), QStringLiteral("Кнопки")},
        {new SettingsLineEdit(host), QStringLiteral("Поля")},
        {new SettingsSpinBox(host), QStringLiteral("Поля")},
        {new SettingsComboBox(host), QStringLiteral("Выпадающие списки")},
        {new SettingsFrame(host), QStringLiteral("Карточки")},
        {new SettingsTextEdit(host), QStringLiteral("Отчёт")},
        {new SettingsListView(host), QStringLiteral("Раскрытые списки")}};
    for (int index = 0; index < controls.size(); ++index) {
        auto* widget = controls.at(index).first;
        widget->setGeometry((index % 2) * 290, (index / 2) * 58, 270, 46);
        setSettingsTextRole(widget, controls.at(index).second);
        widget->show();
    }
    host->show();
    host->raise();
    applySettingsAppearance(page);
    QTest::mouseMove(&window, QPoint(2, 2));
    QTest::mouseMove(window.windowHandle(), QPoint(2, 2));
    const auto capture = [&window](QWidget* widget) {
        QCoreApplication::processEvents();
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto origin = widget->mapTo(&window, QPoint());
        const QPoint first(qRound(origin.x() * dpr), qRound(origin.y() * dpr));
        const QPoint last(qRound((origin.x() + widget->width()) * dpr),
                          qRound((origin.y() + widget->height()) * dpr));
        return frame.copy(QRect(first, QSize(last.x() - first.x(), last.y() - first.y())));
    };
    for (const int width : {1, 2, 3}) {
        for (const auto& control : controls) {
            const QString group = control.second;
            setSettingsAppearanceValue(*qApp, group + QStringLiteral(".background"),
                                       QColor(Qt::white));
            setSettingsAppearanceValue(*qApp, group + QStringLiteral(".hoverEnabled"), false);
            setSettingsAppearanceValue(*qApp, group + QStringLiteral(".radius"), 16);
            setSettingsAppearanceValue(*qApp, group + QStringLiteral(".borderEnabled"), true);
            setSettingsAppearanceValue(*qApp, group + QStringLiteral(".borderWidth"), width);
            setSettingsAppearanceValue(*qApp, group + QStringLiteral(".border"),
                                       QColor(Qt::transparent));
            const auto blank = capture(control.first);
            setSettingsAppearanceValue(*qApp, group + QStringLiteral(".border"), QColor(Qt::black));
            const auto frame = capture(control.first);
            QCOMPARE(frame.size(), blank.size());
            const auto pixelCoverage = [&](int x, int y) {
                if (x < 0 || y < 0 || x >= frame.width() || y >= frame.height())
                    return 0.0;
                const qreal reference = qGray(blank.pixel(x, y));
                return reference > 0 ? qMax(0.0, (reference - qGray(frame.pixel(x, y))) / reference)
                                     : 0.0;
            };
            const auto sample = [&](const QPointF& point) {
                const qreal x = point.x() - .5, y = point.y() - .5;
                const int left = qFloor(x), top = qFloor(y);
                const qreal dx = x - left, dy = y - top;
                return pixelCoverage(left, top) * (1 - dx) * (1 - dy) +
                       pixelCoverage(left + 1, top) * dx * (1 - dy) +
                       pixelCoverage(left, top + 1) * (1 - dx) * dy +
                       pixelCoverage(left + 1, top + 1) * dx * dy;
            };
            const qreal dpr = window.devicePixelRatioF();
            const qreal expected = qMax(1, qRound(width * dpr));
            const qreal radius = qRound(16 * dpr), diagonal = std::sqrt(.5);
            const qreal w = frame.width(), h = frame.height();
            const QList<QPair<QPointF, QPointF>> normals{
                {{w / 2, 0}, {0, 1}},
                {{w / 2, h}, {0, -1}},
                {{0, h / 2}, {1, 0}},
                {{w, h / 2}, {-1, 0}},
                {{radius - radius * diagonal, radius - radius * diagonal}, {diagonal, diagonal}},
                {{w - radius + radius * diagonal, radius - radius * diagonal},
                 {-diagonal, diagonal}},
                {{radius - radius * diagonal, h - radius + radius * diagonal},
                 {diagonal, -diagonal}},
                {{w - radius + radius * diagonal, h - radius + radius * diagonal},
                 {-diagonal, -diagonal}}};
            for (int index = 0; index < normals.size(); ++index) {
                qreal measured = 0;
                constexpr qreal step = .125;
                for (qreal depth = -2; depth <= expected + 2; depth += step)
                    measured +=
                        sample(normals.at(index).first + normals.at(index).second * depth) * step;
                QVERIFY2(
                    qAbs(measured - expected) <= .45,
                    qPrintable(QStringLiteral(
                                   "%1: ширина %2, участок %3, получено %4 вместо %5 физических px")
                                   .arg(group)
                                   .arg(width)
                                   .arg(index)
                                   .arg(measured)
                                   .arg(expected)));
                qInfo() << "ROUNDED_FRAME" << group << width << index << measured << "expected"
                        << expected << "DPR" << dpr;
            }
        }
        const auto frame = window.grab().toImage();
        QVERIFY(
            frame.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("settings-rounded-frames-%1.png").arg(width))));
    }
    auto* shadow = new SettingsSurfaceSample(host);
    shadow->move(290, 174);
    NotificationSurfaceAppearance surface;
    surface.background = Qt::white;
    surface.borderEnabled = false;
    surface.radius = 16;
    surface.shadowEnabled = true;
    surface.shadowWidth = 6;
    surface.shadowIntensity = 60;
    surface.shadowColor = Qt::black;
    shadow->setAppearance(surface, QApplication::font(), Qt::black, {});
    shadow->setFixedSize(270, 76);
    shadow->show();
    const auto shadowFrame = capture(shadow);
    const qreal dpr = window.devicePixelRatioF();
    const auto position = shadow->mapTo(&window, QPoint());
    const auto snap = [dpr](qreal value, int origin) {
        return qRound((origin + value) * dpr) - qRound(origin * dpr);
    };
    const qreal left = snap(14, position.x()), top = snap(14, position.y());
    const qreal radius = 16 * dpr, diagonal = std::sqrt(.5);
    const qreal w = shadowFrame.width();
    const QList<QPair<QPointF, QPointF>> profiles{
        {{w / 2, top}, {0, -1}},
        {{left + radius - radius * diagonal, top + radius - radius * diagonal},
         {-diagonal, -diagonal}}};
    QList<qreal> density;
    for (const auto& profile : profiles) {
        qreal integral = 0;
        constexpr qreal step = .125;
        for (qreal depth = 1; depth <= qRound(6 * dpr) + 2; depth += step) {
            const auto point = profile.first + profile.second * depth;
            const qreal x = point.x() - .5, y = point.y() - .5;
            const int px = qFloor(x), py = qFloor(y);
            const qreal dx = x - px, dy = y - py;
            const auto coverage = [&](int column, int row) {
                return (255 - qGray(shadowFrame.pixel(column, row))) / 255.0;
            };
            integral +=
                step *
                (coverage(px, py) * (1 - dx) * (1 - dy) + coverage(px + 1, py) * dx * (1 - dy) +
                 coverage(px, py + 1) * (1 - dx) * dy + coverage(px + 1, py + 1) * dx * dy);
        }
        density.append(integral);
    }
    QVERIFY2(qAbs(density.at(0) - density.at(1)) <= .25 * dpr,
             qPrintable(QStringLiteral("Плотность тени: прямая %1, дуга %2")
                            .arg(density.at(0))
                            .arg(density.at(1))));
    qInfo() << "ROUNDED_SHADOW" << density << "DPR" << dpr;
    QVERIFY(shadowFrame.scaled(shadowFrame.size() * 4)
                .save(QDir(notex::test::testArtifactDirectory())
                          .filePath(QStringLiteral("settings-rounded-shadow-detail.png"))));
}

void SettingsPageTests::customizationIsLazyAndSearchable() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    auto* outer =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    QVERIFY(outer);
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("settingsAppearanceCustomization")));
    const QSignalSpy created(outer, &SettingsSection::contentCreated);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.borderWidth"), 3);
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = page->findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    const auto fieldBorder = [&] {
        return results->findItems(QStringLiteral(" → Поля"), Qt::MatchEndsWith);
    };
    search->setText(QStringLiteral("Меню настроек Поля Толщина рамки"));
    QCOMPARE(fieldBorder().size(), 1);
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("settingsAppearanceCustomization")));
    emit results->itemActivated(fieldBorder().front());
    QCoreApplication::processEvents();
    QCOMPARE(created.size(), 1);
    auto* spin =
        page->findChild<QSpinBox*>(QStringLiteral("settingsThemeParameter_Поля.borderWidth"));
    QVERIFY(spin && spin->isVisible());
    QCOMPARE(spin->value(), 3);
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("settingsThemeParameter_Флажки.size")));
    auto* group = page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ПоляSection"));
    closeSettingsSection(group);
    closeSettingsSection(outer);
    search->setText(QStringLiteral("Меню настроек Поля Толщина рамки"));
    QCOMPARE(fieldBorder().size(), 1);
    emit results->itemActivated(fieldBorder().front());
    QCoreApplication::processEvents();
    QCOMPARE(created.size(), 1);
    QCOMPARE(page->findChildren<QSpinBox*>(spin->objectName()).size(), 1);
    QVERIFY(settingsSectionIsOpen(group));
    QVERIFY(spin->isVisible());
}
void SettingsPageTests::hiddenControlsSynchronizeWhenShown() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    MainWindow window, mirror;
    window.addUntitledDocument();
    mirror.addUntitledDocument();
    window.show();
    mirror.show();
    window.showSettingsPage();
    mirror.showSettingsPage();
    auto* page = notex::test::prepareSettingsControls(mirror.settingsPage());
    auto* spin = themeParameter<QSpinBox>(page, QStringLiteral("Поля.borderWidth"));
    QVERIFY(spin);
    mirror.returnToEditor();
    QFont font = settingsAppearanceFont(QStringLiteral("Поля"));
    font.setPixelSize(19);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.font"), font);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.borderWidth"), 2);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.border"), QColor("#123456"));
    QCoreApplication::processEvents();
    mirror.showSettingsPage();
    page = mirror.settingsPage();
    spin = themeParameter<QSpinBox>(page, QStringLiteral("Поля.borderWidth"));
    auto* group = page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ПоляSection"));
    openSettingsSection(group);
    QTRY_COMPARE(spin->value(), 2);
    auto* button =
        page->findChild<QPushButton*>(QStringLiteral("settingsThemeParameter_Поля.border"));
    QCOMPARE(button->property("notexSelectedColor").value<QColor>(), QColor("#123456"));
    addAppearanceFixtures(page);
    auto* sample = page->findChild<QLineEdit*>(QStringLiteral("settingsThemeSampleField"));
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    QTRY_COMPARE(sample->font().pixelSize(), 19);
    resetSettingsAppearance(*qApp, QStringLiteral("Поля"));
    openSettingsSection(group);
    QTRY_COMPARE(spin->value(), 1);
}
void SettingsPageTests::unchangedColorsKeepTheirSwatches() {
    const auto role = AppearanceColorRole::SettingsBackground;
    const QColor original = appearanceColor(*qApp, role);
    const auto restore = qScopeGuard([=] {
        setAppearanceColor(*qApp, role, original);
        resetSettingsAppearance(*qApp);
    });
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    auto* button = themeParameter<QPushButton>(page, QStringLiteral("Общие.pageBackground"));
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ОбщиеSection")));
    const auto icon = button->icon().cacheKey();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.radius"), 9);
    QCoreApplication::processEvents();
    QCOMPARE(button->icon().cacheKey(), icon);
    setAppearanceColor(*qApp, role, QColor("#123456"));
    QCoreApplication::processEvents();
    QVERIFY(button->icon().cacheKey() != icon);
    QCOMPARE(button->property("notexSelectedColor").value<QColor>(), QColor("#123456"));
}
void SettingsPageTests::appearanceChangesDoNotRestyleHiddenCategories() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    QCoreApplication::processEvents();
    auto* hidden =
        notex::test::prepareSettingsControls(window.settingsPage())
            ->findChild<QRadioButton*>(QStringLiteral("newDocumentEncoding0RadioButton"));
    QVERIFY(hidden && !hidden->isVisible());
    class StyleCounter final : public QObject {
      public:
        int changes = 0;

      protected:
        bool eventFilter(QObject*, QEvent* event) override {
            if (event->type() == QEvent::StyleChange)
                ++changes;
            return false;
        }
    } counter;
    hidden->installEventFilter(&counter);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.border"), QColor("#123456"));
    QCoreApplication::processEvents();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.borderWidth"), 2);
    QCoreApplication::processEvents();
    QCOMPARE(counter.changes, 0);
}
void SettingsPageTests::documentsAndPanelsSurviveNavigation() {
    MainWindow window;
    auto* first = window.addUntitledDocument();
    first->editor()->insertPlainText(QStringLiteral("first\nsecond\nthird"));
    QTextCursor cursor = first->editor()->textCursor();
    cursor.setPosition(2);
    cursor.setPosition(7, QTextCursor::KeepAnchor);
    first->editor()->setTextCursor(cursor);
    window.addUntitledDocument();
    window.activateDocument(first);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>(QStringLiteral("findAction"))->trigger();
    auto* find = window.findChild<FindReplaceDialog*>();
    QTRY_VERIFY(find->isVisible());
    const auto state = find->documentState();
    window.showSettingsPage();
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(window.isSettingsPageOpen());
    QVERIFY(!page->isWindow());
    QVERIFY(window.findChild<DocumentTabBar*>()->isHidden());
    QVERIFY(window.findChild<CommandBar*>()->isHidden());
    QVERIFY(window.statusBar()->isHidden());
    QVERIFY(find->isHidden());
    QCOMPARE(window.documentCount(), 2);
    window.findChild<QPushButton*>(QStringLiteral("settingsBackButton"))->click();
    QVERIFY(!window.isSettingsPageOpen());
    QTRY_VERIFY(find->isVisible());
    QCOMPARE(find->documentState().findText, state.findText);
    QCOMPARE(first->editor()->textCursor().selectionStart(), 2);
    QCOMPARE(first->editor()->textCursor().selectionEnd(), 7);
    QVERIFY(first->isModified());
    first->editor()->undo();
    QVERIFY(first->editor()->toPlainText().isEmpty());
}
void SettingsPageTests::shortcutsDoNotChangeHiddenDocument() {
    MainWindow window;
    auto* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("keep this text"));
    document->editor()->selectAll();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateWindow();
    window.showSettingsPage();
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    search->setFocus();
    search->setText(QStringLiteral("шрифт"));
    QTest::keyClick(search, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(search, Qt::Key_X, Qt::ControlModifier);
    QCOMPARE(search->text(), QString());
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("keep this text"));
    QTest::keyClicks(search, "temporary");
    QTest::keyClick(search, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("keep this text"));
    QTest::keyClick(search, Qt::Key_W, Qt::ControlModifier);
    QVERIFY(!window.isSettingsPageOpen());
    QCOMPARE(window.documentCount(), 1);
}
void SettingsPageTests::searchAndInventory() {
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = page->findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    QCOMPARE(categories->count(), kAppearanceRow + 6);
    const auto resultTitles = [&] {
        QStringList titles;
        for (int i = 0; i < results->count(); ++i)
            titles.append(results->item(i)->text());
        return titles;
    };
    const auto query = QStringLiteral("шрифт ре");
    search->setText(query);
    const auto direct = resultTitles();
    QVERIFY(direct.size() > 1);
    search->setText(QStringLiteral("ш"));
    search->setText(QStringLiteral("шрифт"));
    search->setText(query);
    QCOMPARE(resultTitles(), direct);
    search->setText(query + QStringLiteral("яяяяяяяяя"));
    search->setText(query);
    QCOMPARE(resultTitles(), direct);
    search->clear();
    for (const auto& entry :
         QList<QPair<QString, int>>{{QStringLiteral("Разрыв строки"), 3},
                                    {QStringLiteral("Сохранять в кодировке"), 4},
                                    {QStringLiteral("Клавиша Tab"), 4}}) {
        search->setText(QStringLiteral("Форматирование ") + entry.first);
        QCOMPARE(results->count(), entry.second);
        for (int row = 0; row < results->count(); ++row)
            QVERIFY(results->item(row)->text().contains(entry.first));
        search->clear();
    }
    categories->setCurrentRow(kAppearanceRow + 3);
    search->setText(QStringLiteral("Тень текстового поля"));
    QVERIFY(results->count() > 0);
    search->clear();
    QCOMPARE(categories->currentRow(), kAppearanceRow + 3);
    search->setText(QStringLiteral("Тень текстового поля"));
    emit results->itemActivated(results->item(0));
    QCoreApplication::processEvents();
    QCOMPARE(categories->currentRow(), categories->count() - 1);
    QSet<int> roles;
    for (auto* spin : page->findChildren<QDoubleSpinBox*>()) {
        if (!spin->property("notexCornerRadiusRole").isValid())
            continue;
        const int role = spin->property("notexCornerRadiusRole").toInt();
        QVERIFY(!roles.contains(role));
        roles.insert(role);
        QCOMPARE(spin->minimum(), kMinimumCornerRadius);
        QCOMPARE(spin->maximum(), kMaximumCornerRadius);
    }
    QCOMPARE(roles.size(), static_cast<int>(CornerRadiusRole::Count));
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i)
        QVERIFY(page->findChild<QCheckBox*>(QStringLiteral("animationEnabled_") +
                                            animationSettingId(static_cast<AnimationRole>(i))));
    for (auto* section : page->findChildren<SettingsSection*>()) {
        openSettingsSection(section);
        for (auto* widget : section->findChildren<QWidget*>())
            QVERIFY2(!widget->isWindow() || widget->windowType() == Qt::Popup,
                     qPrintable(widget->objectName()));
        closeSettingsSection(section);
    }
}
void SettingsPageTests::searchNavigationAndScrollTargets() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(950, 620);
    window.show();
    window.showSettingsPage();
    auto* page = window.settingsPage();
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = page->findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    auto* clear = search->findChild<QAbstractButton*>();
    QVERIFY(clear);
    search->setText(QStringLiteral("номера строк"));
    QVERIFY(results->count() > 0);
    QTRY_VERIFY(clear->isVisible());
    QVERIFY(results->item(0)->text().startsWith(QStringLiteral("Нумерация строк\n")));
    categories->setCurrentRow(kAppearanceRow + 4);
    QVERIFY(search->text().isEmpty());
    QVERIFY(!results->isVisible());
    QTRY_VERIFY(!clear->isVisible());
    QCOMPARE(categories->currentRow(), kAppearanceRow + 4);

    const auto query = QStringLiteral("шаг горизонтальная прокрутка текст документа");
    search->setText(query);
    QVERIFY(results->count() > 0);
    auto* target = results->item(0);
    QCOMPARE(target->text(), QStringLiteral("Текст документа\nИнтерфейс → Прокрутка"));
    emit results->itemActivated(target);
    auto* step = page->findChild<QSpinBox*>(QStringLiteral("scrollStep_editor_horizontal"));
    QVERIFY(step && step->isVisible());
    QTRY_VERIFY(!clear->isVisible());
    QTRY_VERIFY(step->hasFocus());
    auto* back = page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_0"));
    QCOMPARE(back->text(), QStringLiteral("К результатам поиска"));
    back->click();
    QCOMPARE(search->text(), query);
    QVERIFY(results->isVisible());
    QTRY_VERIFY(clear->isVisible());
    QCOMPARE(results->currentRow(), 0);
    search->clear();
    QCOMPARE(categories->currentRow(), kAppearanceRow + 4);
    QVERIFY(!page->currentSection());
}

static QToolButton* warningFor(const QWidget* toggle) {
    for (auto* button :
         toggle->parentWidget()->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly))
        if (button->property("settingsWarningFor").toString() == toggle->objectName())
            return button;
    return nullptr;
}

void SettingsPageTests::dependencyWarningsFollowSwitches() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([animations] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    setAnimationsEnabled(*qApp, true);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(950, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    const auto locate = [page](const QString& name) {
        return page->findChild<SettingsSection*>(name + QStringLiteral("Section"));
    };
    page->openSection(locate(QStringLiteral("settingsMenuAppearanceButton")));
    page->openSection(locate(QStringLiteral("settingsTheme_Поиск")));
    auto* border = themeParameter<QCheckBox>(page, QStringLiteral("Поиск.borderEnabled"));
    QVERIFY(border);
    auto* warning = warningFor(border);
    QVERIFY(warning);
    QTRY_VERIFY(warning->isVisible());
    QVERIFY(warning->toolTip().contains(QStringLiteral("включённой рамке")));
    const auto scroller =
        page->findChild<QScrollArea*>(QStringLiteral("settingsTheme_ПоискSectionPage"));
    QVERIFY(scroller);
    scroller->ensureWidgetVisible(border);
    QTRY_COMPARE(border->width(), border->sizeHint().width());
    const auto* borderCard = border->parentWidget();
    const auto* form = borderCard->findChild<QFormLayout*>();
    QVERIFY(form);
    auto* label = qobject_cast<QLabel*>(form->labelForField(border));
    QVERIFY(label);
    QTRY_VERIFY(label->width() >= label->fontMetrics().horizontalAdvance(label->text()));
    QTest::qWait(80); // Геометрия значка обновляется после окончательной раскладки карточки.
    const auto frame = window.grab().toImage();
    const qreal dpr = frame.devicePixelRatio();
    const auto origin = warning->mapTo(&window, QPoint());
    const int x = qRound(origin.x() * dpr), y = qRound(origin.y() * dpr);
    const int width = qRound((origin.x() + warning->width()) * dpr) - x;
    const int height = qRound((origin.y() + warning->height()) * dpr) - y;
    const auto differences = [&frame](const QImage& plain, const QRect& area) {
        QRect ink;
        for (int top = area.top(); top <= area.bottom(); ++top)
            for (int left = area.left(); left <= area.right(); ++left)
                if (frame.pixel(left, top) != plain.pixel(left, top))
                    ink |= QRect(left, top, 1, 1);
        return ink;
    };
    warning->hide();
    const auto iconInk = differences(window.grab().toImage(), QRect(x, y, width, height));
    warning->show();
    const auto labelOrigin = label->mapTo(&window, QPoint());
    const auto style = label->styleSheet();
    label->setStyleSheet(QStringLiteral("QLabel[settingsTextRole] { color: transparent; }"));
    const QRect labelArea(qRound(labelOrigin.x() * dpr), qRound(labelOrigin.y() * dpr),
                          qRound(label->width() * dpr), qRound(label->height() * dpr));
    const auto labelInk = differences(window.grab().toImage(), labelArea);
    label->setStyleSheet(style);
    QVERIFY(frame.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("settings-dependency-warning.png"))));
    QVERIFY(!labelInk.isEmpty());
    QVERIFY(!iconInk.isEmpty());
    const int gap = iconInk.left() - labelInk.right() - 1;
    qInfo() << "DEPENDENCY_ICON DPR" << dpr << "gap" << gap << labelInk << iconInk;
    const qreal expectedGap = 6 * dpr;
    QVERIFY(gap >= qFloor(expectedGap) && gap <= qCeil(expectedGap));

    const auto center = warning->rect().center();
    QHelpEvent help(QEvent::ToolTip, center, warning->mapToGlobal(center));
    QApplication::sendEvent(warning, &help);
    QCOMPARE(QToolTip::text(), warning->toolTip());
    QToolTip::hideText();
    const auto before = border->geometry();
    const auto labelBefore = label->geometry();
    border->setChecked(true);
    QTRY_VERIFY(!warning->isVisible());
    QCOMPARE(border->geometry(), before);
    QCOMPARE(label->geometry(), labelBefore);
    border->setChecked(false);
    QTRY_VERIFY(warning->isVisible());
    const int defaultWidth = warning->width();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Значок предупреждения.size"), 22);
    QTRY_VERIFY(warning->width() > defaultWidth);
    QCOMPARE(border->geometry(), before);
    QCOMPARE(label->geometry(), labelBefore);
    const QColor circle("#20753B"), mark("#E5A537");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Значок предупреждения.background"), circle);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Значок предупреждения.mark"), mark);
    const auto containsColor = [warning](const QColor& color) {
        const auto image = warning->grab().toImage();
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixelColor(x, y) == color)
                    return true;
        return false;
    };
    QTRY_VERIFY(containsColor(circle));
    QVERIFY(containsColor(mark));
    resetSettingsAppearance(*qApp, QStringLiteral("Значок предупреждения"));

    page->openSection(locate(QStringLiteral("settingsScrollButton")));
    page->openSection(locate(QStringLiteral("scrollProfile_editor")));
    auto* smooth = page->findChild<QCheckBox*>(QStringLiteral("scrollEnabled_editor_vertical"));
    QVERIFY(smooth);
    auto* animationWarning = warningFor(smooth);
    QVERIFY(animationWarning && !animationWarning->isVisible());
    setAnimationsEnabled(*qApp, false);
    QTRY_VERIFY(animationWarning->isVisible());
    QTest::qWait(80);
    // Общий переключатель меняет и поведение полос прокрутки. Изолируем сам значок.
    const auto smoothBefore = smooth->geometry();
    animationWarning->hide();
    QCoreApplication::processEvents();
    QCOMPARE(smooth->geometry(), smoothBefore);
    animationWarning->show();
    QCoreApplication::processEvents();
    QCOMPARE(smooth->geometry(), smoothBefore);
    const int warningOffset = animationWarning->x() - smooth->x();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.shadowWidth"), 16);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.shadowIntensity"), 65);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.shadowEnabled"), true);
    QTest::qWait(80);
    QVERIFY(animationWarning->isVisible());
    QCOMPARE(animationWarning->x() - smooth->x(), warningOffset);
    resetSettingsAppearance(*qApp, QStringLiteral("Свитчи"));
    QTest::qWait(80);
    animationWarning->click();
    auto* master = page->findChild<QCheckBox*>(QStringLiteral("animationsEnabledCheckBox"));
    QVERIFY(master && master->isVisible());
    auto* masterWarning = warningFor(master);
    QVERIFY(masterWarning);
    QTRY_VERIFY(masterWarning->isVisible());
    QTest::qWait(80);
    const auto masterBefore = master->geometry();
    masterWarning->hide();
    QCoreApplication::processEvents();
    QCOMPARE(master->geometry(), masterBefore);
    masterWarning->show();
    master->setChecked(true);
    QTRY_VERIFY(!masterWarning->isVisible());
}

void SettingsPageTests::warningIconsCenterOnSwitchRows() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(950, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));

    for (const auto& [group, field] :
         {qMakePair(QStringLiteral("Стрелка возврата"), QStringLiteral("borderEnabled")),
          qMakePair(QStringLiteral("Флажки"), QStringLiteral("hoverEnabled")),
          qMakePair(QStringLiteral("Меню полей"), QStringLiteral("shadowEnabled"))}) {
        const auto sectionName =
            QStringLiteral("settingsTheme_") + group + QStringLiteral("Section");
        auto* section = page->findChild<SettingsSection*>(sectionName);
        openSettingsSection(section);
        auto* toggle = themeParameter<QCheckBox>(page, group + QLatin1Char('.') + field);
        QVERIFY(toggle);
        toggle->setChecked(false);
        auto* warning = warningFor(toggle);
        QVERIFY(warning);
        QTRY_VERIFY(warning->isVisible());
        auto* scroll = page->findChild<QScrollArea*>(sectionName + QStringLiteral("Page"));
        QVERIFY(scroll);
        scroll->ensureWidgetVisible(toggle);
        QTest::qWait(80);
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto pixels = [&](const QWidget* widget) {
            const auto origin = widget->mapTo(&window, QPoint());
            const int x = qRound(origin.x() * dpr), y = qRound(origin.y() * dpr);
            return QRect(x, y, qRound((origin.x() + widget->width()) * dpr) - x,
                         qRound((origin.y() + widget->height()) * dpr) - y);
        };
        const auto painted = [&frame](const QRect& area, const QColor& color) {
            QRect ink;
            for (int y = area.top(); y <= area.bottom(); ++y)
                for (int x = area.left(); x <= area.right(); ++x)
                    if (frame.pixelColor(x, y) == color)
                        ink |= QRect(x, y, 1, 1);
            return ink;
        };
        const auto track =
            painted(pixels(toggle), settingsAppearanceColor(QStringLiteral("Свитчи.background")));
        const auto iconArea = pixels(warning);
        warning->hide();
        const auto plain = window.grab().toImage();
        warning->show();
        QRect icon;
        for (int y = iconArea.top(); y <= iconArea.bottom(); ++y)
            for (int x = iconArea.left(); x <= iconArea.right(); ++x)
                if (frame.pixel(x, y) != plain.pixel(x, y))
                    icon |= QRect(x, y, 1, 1);
        QVERIFY(!track.isEmpty() && !icon.isEmpty());
        const int top = icon.top() - track.top(), bottom = track.bottom() - icon.bottom();
        qInfo() << "WARNING_ROW_CENTER" << group << "DPR" << dpr << "track" << track.height()
                << "insets" << top << bottom;
        QVERIFY(
            frame.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("settings-warning-row-%1.png").arg(field))));
        QVERIFY(qAbs(top - bottom) <= qAbs(top + bottom) % 2);
    }
}

void SettingsPageTests::compactCategoriesAndFormatting() {
    const auto original = documentSettings(*qApp);
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([original, animations] {
        resetSettingsAppearance(*qApp);
        setDocumentSettings(*qApp, original);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    setDocumentSettings(*qApp, DocumentSettings{});
    setAnimationsEnabled(*qApp, false);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Заголовки карточек.hoverEnabled"), false);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(950, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* categories = window.findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    categories->setCurrentRow(kAppearanceRow + 2);
    auto* pages = window.findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    auto* scroll = qobject_cast<QScrollArea*>(pages->widget(kAppearanceRow + 2));
    QVERIFY(scroll);
    const auto cards = scroll->findChildren<SettingsCard*>();
    QCOMPARE(cards.size(), 4);
    for (const auto* card : cards) {
        QVERIFY(card->heading()->isChecked());
        QVERIFY(!card->heading()->accessibleDescription().isEmpty());
    }
    auto* card = cards.constFirst();
    auto* heading = card->heading();
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    search->setFocus();
    QTRY_VERIFY(heading->height() >= heading->heightForWidth(heading->width()));
    const int wideWidth = categories->width();
    QVERIFY(wideWidth > 140);
    for (int row = 0; row < categories->count(); ++row) {
        QVERIFY(!categories->item(row)->icon().isNull());
        QCOMPARE(categories->item(row)->toolTip(), categories->item(row)->text());
    }
    const auto save = [&window](const QString& file) {
        return window.grab().save(QDir(notex::test::testArtifactDirectory()).filePath(file));
    };
    QVERIFY(save(QStringLiteral("formatting-wide.png")));
    const auto frame = window.grab().toImage();
    const qreal scale = frame.devicePixelRatio();
    const auto pixelsOf = [&](const QWidget* widget) {
        const auto point = widget->mapTo(&window, QPoint());
        const QPoint topLeft(qRound(point.x() * scale), qRound(point.y() * scale));
        const QSize size(qRound((point.x() + widget->width()) * scale) - topLeft.x(),
                         qRound((point.y() + widget->height()) * scale) - topLeft.y());
        return QRect(topLeft, size);
    };
    QCOMPARE(card->property("settingsCardTitle").toString(), heading->text());
    const auto endings = card->findChildren<QRadioButton*>();
    QCOMPARE(endings.size(), 3);
    QVERIFY(endings.constFirst()->isChecked());
    const auto headingPixels = pixelsOf(heading);
    const auto firstOption = pixelsOf(endings.constFirst());
    const auto lastOption = pixelsOf(endings.constLast());
    const auto dividerColor = settingsAppearanceColor(QStringLiteral("Карточки.separator"));
    const auto cardPixels = pixelsOf(card);
    int lineTop = -1;
    int lineHeight = 0;
    for (int y = headingPixels.top(); y <= lastOption.bottom(); ++y) {
        int matching = 0;
        for (int x = cardPixels.left() + cardPixels.width() / 4;
             x < cardPixels.right() - cardPixels.width() / 4; ++x)
            matching += frame.pixelColor(x, y) == dividerColor;
        if (matching > cardPixels.width() / 3) {
            if (lineTop < 0)
                lineTop = y;
            QCOMPARE(y, lineTop + lineHeight);
            ++lineHeight;
        }
    }
    QCOMPARE(lineHeight, qRound(scale));
    // Высота видимой шапки точна, а виджет Qt может захватить часть пикселя разделителя.
    QVERIFY(qAbs(headingPixels.bottom() + 1 - lineTop) <= qCeil(scale));
    QVERIFY(lineTop + lineHeight <= firstOption.top());
    const auto checked = settingsAppearanceColor(QStringLiteral("Выбор варианта.checked"));
    const auto background = frame.pixelColor(firstOption.topRight());
    QRect indicator;
    QRect letters;
    for (int y = firstOption.top(); y <= firstOption.bottom(); ++y) {
        for (int x = firstOption.left(); x <= firstOption.right(); ++x) {
            const auto pixel = frame.pixelColor(x, y);
            if (pixel == checked)
                indicator |= QRect(x, y, 1, 1);
            if (x >= firstOption.left() + qRound(22 * scale) && pixel != background)
                letters |= QRect(x, y, 1, 1);
        }
    }
    QVERIFY(!indicator.isEmpty() && !letters.isEmpty());
    QVERIFY(indicator.right() < letters.left());
    qInfo() << "Formatting card DPR" << scale << "header height" << headingPixels.height()
            << "divider thickness" << lineHeight << "radio-to-text gap"
            << letters.left() - indicator.right() - 1;

    auto* reference = pages->widget(pages->count() - 1)->findChild<SettingsSection*>();
    QVERIFY(reference);
    reference->alignContentToPixels();
    reference->heading()->setText(heading->text());
    reference->setDescription(heading->accessibleDescription());
    categories->setCurrentRow(categories->count() - 1);
    search->setFocus();
    QTRY_COMPARE(pixelsOf(reference->heading()), headingPixels);
    // Сравниваем область текста без шевронов, скруглений и границы со списком.
    const int verticalTrim = qCeil(8 * scale);
    const auto textArea =
        headingPixels.adjusted(qCeil(16 * scale), verticalTrim, -qCeil(70 * scale), -verticalTrim);
    QVERIFY(save(QStringLiteral("formatting-reference-header.png")));
    QCOMPARE(window.grab().toImage().copy(textArea), frame.copy(textArea));
    categories->setCurrentRow(kAppearanceRow + 2);
    const int expandedHeight = card->height();
    QTest::mouseClick(heading, Qt::LeftButton);
    QTRY_VERIFY(!endings.constFirst()->isVisible());
    QTRY_VERIFY(card->height() < expandedHeight);
    QCOMPARE(card->height(), reference->height());
    QVERIFY(save(QStringLiteral("formatting-collapsed.png")));
    QTest::keyClick(heading, Qt::Key_Space);
    QTRY_VERIFY(endings.constFirst()->isVisible());
    heading->click();
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    search->setText(QStringLiteral("Форматирование Macintosh"));
    QCOMPARE(results->count(), 1);
    emit results->itemActivated(results->item(0));
    QTRY_VERIFY(endings.at(1)->isVisible() && endings.at(1)->hasFocus());
    QVERIFY(heading->isChecked());
    endings.constFirst()->setFocus();
    QTest::keyClick(endings.constFirst(), Qt::Key_Down);
    QVERIFY(endings.at(1)->isChecked());
    QVERIFY(!endings.constFirst()->isChecked());
    setDocumentSettings(*qApp, DocumentSettings{});

    window.resize(450, 700);
    QTRY_VERIFY(categories->width() < 75);
    QVERIFY(search->placeholderText() == QStringLiteral("Поиск настроек") ||
            search->placeholderText() == QStringLiteral("Поиск"));
    const auto radios = window.findChildren<QRadioButton*>();
    auto* automatic =
        window.findChild<QRadioButton*>(QStringLiteral("encodingFallback0RadioButton"));
    QVERIFY(automatic);
    const auto siblings =
        automatic->parentWidget()->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    QTRY_VERIFY(automatic->height() >= automatic->heightForWidth(automatic->width()));
    for (auto* radio : radios) {
        if (radio->parentWidget() != automatic->parentWidget())
            continue;
        for (auto* sibling : siblings)
            if (sibling != radio && sibling->isVisible())
                QVERIFY2(!radio->geometry().intersects(sibling->geometry()),
                         qPrintable(radio->text()));
    }
    // Сохраняем размеры выделения и исключаем из измерения скруглённые углы.
    const auto radiusKey = QStringLiteral("Категории.radius");
    const int radius = settingsAppearanceNumber(radiusKey);
    setSettingsAppearanceValue(*qApp, radiusKey, 0);
    const auto row = categories->visualItemRect(categories->currentItem())
                         .intersected(categories->viewport()->rect());
    const auto origin = categories->viewport()->mapTo(&window, row.topLeft());
    const auto image = window.grab().toImage();
    const qreal dpr = image.devicePixelRatio();
    const QRect pixels(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                       qRound((origin.x() + row.width()) * dpr) - qRound(origin.x() * dpr),
                       qRound((origin.y() + row.height()) * dpr) - qRound(origin.y() * dpr));
    QRect selection;
    const auto selected = settingsAppearanceColor(QStringLiteral("Категории.selected"));
    for (int y = pixels.top(); y <= pixels.bottom(); ++y)
        for (int x = pixels.left(); x <= pixels.right(); ++x)
            if (image.pixelColor(x, y) == selected)
                selection |= QRect(x, y, 1, 1);
    setSettingsAppearanceValue(*qApp, radiusKey, radius);
    QVERIFY(save(QStringLiteral("formatting-compact.png")));
    QVERIFY(!selection.isEmpty());
    const QRect visibleIcon =
        notex::test::contrastingPixelBounds(image.copy(selection), selected, 1);
    QVERIFY(!visibleIcon.isEmpty());
    const QRect ink = visibleIcon.translated(selection.topLeft());
    qInfo() << "Compact category icon, DPR" << dpr << "insets" << ink.left() - selection.left()
            << selection.right() - ink.right() << ink.top() - selection.top()
            << selection.bottom() - ink.bottom();
    QVERIFY(qAbs(ink.left() - selection.left() - (selection.right() - ink.right())) <= 1);
    QVERIFY(qAbs(ink.top() - selection.top() - (selection.bottom() - ink.bottom())) <= 1);
    scroll->ensureWidgetVisible(automatic, 0, 120);
    QVERIFY(save(QStringLiteral("formatting-compact-encoding.png")));
    scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    QVERIFY(save(QStringLiteral("formatting-compact-bottom.png")));

    auto largerFont = settingsAppearanceFont(QStringLiteral("Выбор варианта"));
    largerFont.setPixelSize(22);
    for (const auto& key :
         {QStringLiteral("Заголовки карточек.font"), QStringLiteral("Карточки.descriptionFont"),
          QStringLiteral("Выбор варианта.font")})
        setSettingsAppearanceValue(*qApp, key, largerFont);
    QTRY_COMPARE(automatic->font().pixelSize(), 22);
    QTRY_COMPARE(scroll->horizontalScrollBar()->maximum(), 0);
    for (const auto* formattingCard : cards) {
        const auto* button = formattingCard->heading();
        QTRY_VERIFY(button->height() >= button->heightForWidth(button->width()));
    }
    for (const auto* radio : scroll->findChildren<QRadioButton*>())
        QTRY_VERIFY(radio->height() >= radio->heightForWidth(radio->width()));
    scroll->ensureWidgetVisible(automatic, 0, 120);
    QVERIFY(save(QStringLiteral("formatting-compact-large-text.png")));
    resetSettingsAppearance(*qApp);
    window.resize(950, 700);
    QTRY_COMPARE(categories->width(), wideWidth);
    QCOMPARE(categories->currentRow(), kAppearanceRow + 2);
}

void SettingsPageTests::radioIndicatorUsesSelectedEffectSettings() {
    const auto original = documentSettings(*qApp);
    const auto restore = qScopeGuard([original] {
        resetSettingsAppearance(*qApp);
        setDocumentSettings(*qApp, original);
    });
    resetSettingsAppearance(*qApp);
    setDocumentSettings(*qApp, DocumentSettings{});
    const auto key = [](const char* field) {
        return QStringLiteral("Выбор варианта.") + QLatin1String(field);
    };
    QCOMPARE(settingsAppearanceNumber(key("size")), 22);
    QCOMPARE(settingsAppearanceNumber(key("radius")), 15);
    QCOMPARE(settingsAppearanceNumber(key("borderWidth")), 2);
    const QColor border("#dcdcdc");
    QCOMPARE(settingsAppearanceColor(key("border")), border);
    QCOMPARE(settingsAppearanceColor(key("hover")), border);
    QVERIFY(!settingsAppearanceToggle(key("checkedBorderEnabled")));
    QVERIFY(!settingsAppearanceToggle(key("checkedShadowEnabled")));

    MainWindow window;
    window.addUntitledDocument();
    window.resize(950, 720);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QListWidget*>(QStringLiteral("settingsCategoryList"))
        ->setCurrentRow(kAppearanceRow + 2);
    const auto* selected =
        window.findChild<QRadioButton*>(QStringLiteral("newDocumentLineEnding0RadioButton"));
    const auto* unselected =
        window.findChild<QRadioButton*>(QStringLiteral("newDocumentLineEnding2RadioButton"));
    QVERIFY(selected && unselected);
    QVERIFY(selected->isChecked() && !unselected->isChecked());
    setSettingsAppearanceValue(*qApp, key("hoverEnabled"), false);
    const auto contains = [&](const QWidget* row, const auto& matches) {
        const auto image = window.grab().toImage();
        const qreal dpr = image.devicePixelRatio();
        const QPoint origin = row->mapTo(&window, QPoint());
        for (int y = qRound(origin.y() * dpr); y < qRound((origin.y() + row->height()) * dpr); ++y)
            for (int x = qRound(origin.x() * dpr); x < qRound((origin.x() + 30) * dpr); ++x)
                if (matches(image.pixelColor(x, y)))
                    return true;
        return false;
    };
    const auto isBorder = [border](const QColor& color) { return color == border; };
    // Фиолетовая тень сохраняет этот порядок каналов и после сглаживания.
    const auto isShadow = [](const QColor& color) {
        return color.red() > color.blue() && color.blue() > color.green();
    };
    QTRY_VERIFY(contains(unselected, isBorder));
    QVERIFY(!contains(selected, isBorder));
    const QColor shadow("#a7298f");
    setSettingsAppearanceValue(*qApp, key("shadowColor"), shadow);
    setSettingsAppearanceValue(*qApp, key("shadowIntensity"), 100);
    QVERIFY(!contains(selected, isShadow));
    setSettingsAppearanceValue(*qApp, key("checkedBorderEnabled"), true);
    QTRY_VERIFY(contains(selected, isBorder));
    setSettingsAppearanceValue(*qApp, key("checkedShadowEnabled"), true);
    QTRY_VERIFY(contains(selected, isShadow));
    QVERIFY(!contains(unselected, isShadow));
    const QPoint origin = selected->mapTo(&window, QPoint());
    const auto frame = window.grab().toImage();
    const qreal dpr = frame.devicePixelRatio();
    const int left = qRound((origin.x() + 7) * dpr);
    const int right = qRound((origin.x() + 27) * dpr);
    const int top = qRound((origin.y() + (selected->height() - 20) / 2.0) * dpr);
    const int bottom = qRound((origin.y() + (selected->height() + 20) / 2.0) * dpr);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("formatting-radio-effects.png"))));
    const QList<QColor> sides{frame.pixelColor(left - 1, (top + bottom) / 2),
                              frame.pixelColor(right, (top + bottom) / 2),
                              frame.pixelColor((left + right) / 2, top - 1),
                              frame.pixelColor((left + right) / 2, bottom)};
    qInfo() << "Radio shadow DPR" << dpr << "inner ring on four sides" << sides;
    for (const auto& side : sides) {
        QVERIFY(isShadow(side));
        QVERIFY(qAbs(side.green() - sides.constFirst().green()) <= 2);
    }
    setSettingsAppearanceValue(*qApp, key("checkedBorderEnabled"), false);
    QTRY_VERIFY(!contains(selected, isBorder));
    QVERIFY(contains(selected, isShadow));
    setSettingsAppearanceValue(*qApp, key("checkedShadowEnabled"), false);
    QTRY_VERIFY(!contains(selected, isShadow));
}

void SettingsPageTests::categoryHighlightsUseVisibleInsets() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    setAnimationsEnabled(*qApp, false);
    const auto key = [](const char* field) {
        return QStringLiteral("Категории.") + QLatin1String(field);
    };
    const auto set = [&](const char* field, const QVariant& value) {
        setSettingsAppearanceValue(*qApp, key(field), value);
    };
    const QColor selected("#dae7f4"), normal("#eee3d8"), foreground("#181818");
    set("background", normal);
    set("selected", selected);
    set("radius", 0);
    set("hoverEnabled", false);

    MainWindow window;
    window.addUntitledDocument();
    window.resize(1000, 780);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    QVERIFY(categories);
    // Одинаковая первая буква позволяет сравнить базовые линии прямо на снимке.
    for (int i = 0; i < categories->count(); ++i) {
        auto* item = categories->item(i);
        item->setText(QStringLiteral("Н ") + item->text());
    }
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_КатегорииSection")));
    auto* left = themeParameter<QSpinBox>(page, key("iconInset"));
    auto* middle = themeParameter<QSpinBox>(page, key("iconTextGap"));
    auto* right = themeParameter<QSpinBox>(page, key("textInset"));
    auto* vertical = themeParameter<QSpinBox>(page, key("paddingY"));
    QVERIFY(left && middle && right && vertical);
    QVERIFY(!themeParameter<QSpinBox>(page, key("paddingX")));
    const QDir artifacts(notex::test::testArtifactDirectory());
    const auto capture = [&] {
        QTest::qWait(30);
        return window.grab().toImage();
    };
    struct Sample {
        int size, left, middle, right, vertical;
        bool compact = false;
    };
    struct VisibleRow {
        QRect icon;
        QRect title;
        QRect capital;
        int textShift;
    };
    for (const auto& sample : {Sample{14, 5, 9, 17, 7}, Sample{24, 19, 3, 11, 13},
                               Sample{14, 0, 0, 0, 0}, Sample{14, 9, 9, 17, 7, true}}) {
        if (sample.compact)
            window.resize(450, 780);
        auto font = categories->font();
        font.setPixelSize(sample.size);
        set("font", font);
        left->setValue(sample.left);
        middle->setValue(sample.middle);
        right->setValue(sample.right);
        vertical->setValue(sample.vertical);
        set("text", QColor(Qt::transparent));
        set("selectedText", QColor(Qt::transparent));
        const auto blank = capture();
        set("text", foreground);
        set("selectedText", foreground);
        const auto frame = capture();
        const qreal dpr = frame.devicePixelRatio();
        const auto physical = [dpr](int value) { return qRound(value * dpr); };
        const auto origin = categories->viewport()->mapTo(&window, QPoint());
        const auto pixels = [&](const QRect& area) {
            const QPoint start = origin + area.topLeft();
            const QPoint end = start + QPoint(area.width(), area.height());
            return QRect(QPoint(physical(start.x()), physical(start.y())),
                         QPoint(physical(end.x()) - 1, physical(end.y()) - 1));
        };
        QSize highlightSize;
        int highlightLeft = -1;
        int iconWidth = 0;
        int titleWidth = 0;
        QRect content;
        QList<VisibleRow> rows;
        for (int row = 0; row < categories->count(); ++row) {
            const auto item = categories->item(row);
            const auto rowPixels = pixels(categories->visualItemRect(item));
            const auto fill = item->isSelected() ? selected : normal;
            QRect highlight, icon, title;
            for (int y = rowPixels.top(); y <= rowPixels.bottom(); ++y)
                for (int x = rowPixels.left(); x <= rowPixels.right(); ++x)
                    if (blank.pixelColor(x, y) == fill)
                        highlight |= QRect(x, y, 1, 1);
            QVERIFY(!highlight.isEmpty());
            for (int y = highlight.top(); y <= highlight.bottom(); ++y)
                for (int x = highlight.left(); x <= highlight.right(); ++x) {
                    if (blank.pixelColor(x, y) != fill)
                        icon |= QRect(x, y, 1, 1);
                    if (blank.pixel(x, y) != frame.pixel(x, y))
                        title |= QRect(x, y, 1, 1);
                }
            QVERIFY(!icon.isEmpty());
            QCOMPARE(title.isEmpty(), sample.compact);
            if (row == 0) {
                highlightSize = highlight.size();
                highlightLeft = highlight.left();
            }
            QCOMPARE(highlight.size(), highlightSize);
            QCOMPARE(highlight.left(), highlightLeft);

            QRect capital;
            for (int x = title.left(); x <= title.right(); ++x) {
                QRect column;
                for (int y = title.top(); y <= title.bottom(); ++y)
                    if (blank.pixel(x, y) != frame.pixel(x, y))
                        column |= QRect(x, y, 1, 1);
                if (column.isEmpty())
                    break;
                capital |= column;
            }
            if (!sample.compact) {
                QVERIFY(!capital.isEmpty());
                QVERIFY(capital.width() < title.width());
            }

            const QPoint toHighlight = -highlight.topLeft();
            const auto name = item->toolTip();
            const int textShift = name == QStringLiteral("Форматирование") ? physical(1) : 0;
            rows.append({icon.translated(toHighlight), title.translated(toHighlight),
                         capital.translated(toHighlight), textShift});
            iconWidth = qMax(iconWidth, icon.width());
            titleWidth = qMax(titleWidth, title.width());
            content |= (icon | title).translated(toHighlight);
        }
        QVERIFY(!rows.isEmpty());
        const int iconLeft = physical(sample.left);
        const int titleLeft = iconLeft + iconWidth + physical(sample.middle);
        const QRect capital = rows.first().capital;
        const qreal centerY =
            sample.compact ? highlightSize.height() / 2.0 : capital.top() + capital.height() / 2.0;
        QVERIFY(frame.save(artifacts.filePath(
            QStringLiteral("category-insets-%1-%2.png").arg(sample.size).arg(sample.left))));
        for (const auto& row : rows) {
            QCOMPARE(row.icon.left(), iconLeft + (iconWidth - row.icon.width()) / 2);
            QCOMPARE(row.icon.top(), qFloor(centerY - row.icon.height() / 2.0));
            if (!sample.compact) {
                QCOMPARE(row.title.left(), titleLeft - row.textShift);
                QCOMPARE(row.capital.translated(row.textShift, 0), capital);
            }
        }
        if (sample.compact)
            QCOMPARE(highlightSize.width() - iconWidth, 2 * iconLeft);
        else
            QCOMPARE(highlightSize.width() - titleLeft - titleWidth, physical(sample.right));
        QCOMPARE(content.top(), physical(sample.vertical));
        QCOMPARE(highlightSize.height() - content.bottom() - 1, physical(sample.vertical));
        qInfo() << "CATEGORY_COLUMNS" << dpr << sample.size << "highlight" << highlightSize
                << "icon" << iconLeft << iconWidth << "text" << titleLeft << titleWidth
                << "vertical center" << centerY << "vertical inset" << content.top();
    }
}

void SettingsPageTests::searchResultsCancelPointerSelection() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(900, 600);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    search->setText(QStringLiteral("Форматирование Разрыв строки"));
    QCOMPARE(results->count(), 3);
    const auto first = results->visualItemRect(results->item(0)).center();
    const auto second = results->visualItemRect(results->item(1)).center();
    auto* viewport = results->viewport();
    QVERIFY(viewport->rect().contains(second));

    const auto hasPressedColor = [viewport, first] {
        const auto frame = viewport->grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QColor highlight =
            settingsAppearanceColor(QStringLiteral("Результаты поиска.selected"));
        return frame.pixelColor(qRound(first.x() * dpr), qRound(first.y() * dpr)) == highlight;
    };
    for (const QPoint target : {second, QPoint(first.x(), -5)}) {
        QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, first);
        QVERIFY(hasPressedColor());
        QMouseEvent drag(QEvent::MouseMove, target, viewport->mapToGlobal(target), Qt::NoButton,
                         Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(viewport, &drag);
        QVERIFY(!hasPressedColor());
        QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, target);
        QVERIFY(results->selectedItems().isEmpty());
        QCOMPARE(results->count(), 3);
    }
    results->setFocus();
    results->setCurrentRow(0);
    QTest::keyClick(results, Qt::Key_Down);
    QCOMPARE(results->currentRow(), 1);
    QTest::keyClick(results, Qt::Key_Return);
    QVERIFY(search->text().isEmpty());

    search->setText(QStringLiteral("Форматирование Разрыв строки"));
    QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier,
                      results->visualItemRect(results->item(0)).center());
    QVERIFY(search->text().isEmpty());
}

static void sendResultsWheel(QWidget* target, int angle, int pixels = 0,
                             Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    const QPoint point = target->rect().center();
    QWheelEvent event(point, target->mapToGlobal(point), QPoint(0, pixels), QPoint(0, angle),
                      Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(target, &event);
}

void SettingsPageTests::searchResultsWheelStartsGentlyAndKeepsSpeed() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(900, 600);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"))
        ->setText(QStringLiteral("цвет"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    auto* bar = results->verticalScrollBar();
    QTRY_VERIFY(bar->maximum() > 1000);
    auto* animation =
        results->findChild<QVariantAnimation*>(QStringLiteral("settingsResultsScrollAnimation"));
    QVERIFY(animation);
    sendResultsWheel(results->viewport(), -120);
    animation->setCurrentTime(16);
    QVERIFY2(bar->value() <= 2, "Первый кадр не должен резко сдвигать список");
    animation->setCurrentTime(84);
    const int before = bar->value();
    animation->setCurrentTime(100);
    const int atStep = bar->value();
    const int previousFrame = atStep - before;
    QVERIFY(previousFrame > 4);
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(bar->value(), atStep);
    animation->setCurrentTime(16);
    const int nextFrame = bar->value() - atStep;
    QVERIFY2(nextFrame >= previousFrame * 0.7 && nextFrame <= previousFrame * 1.5,
             "Следующий шаг колеса должен продолжать движение без провала скорости");
    for (int time = 32; time < animation->duration(); time += 16) {
        const int previous = bar->value();
        animation->setCurrentTime(time);
        QVERIFY(bar->value() >= previous && bar->value() <= 200);
    }
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), 200);
}

void SettingsPageTests::searchResultsFollowBrowserWheelTrace() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(900, 600);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"))
        ->setText(QStringLiteral("цвет"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    auto* bar = results->verticalScrollBar();
    QTRY_VERIFY(bar->maximum() > 1500);
    auto* animation =
        results->findChild<QVariantAnimation*>(QStringLiteral("settingsResultsScrollAnimation"));
    QVERIFY(animation);
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(animation->duration(), 200);
    QCOMPARE(animation->endValue().toReal(), 100.0);
    // Независимые опорные точки CSS ease-in-out (0.42, 0, 0.58, 1), ход 100 px.
    for (const auto& sample :
         {qMakePair(50, 13), qMakePair(100, 50), qMakePair(150, 87), qMakePair(180, 98)}) {
        animation->setCurrentTime(sample.first);
        QCOMPARE(bar->value(), sample.second);
    }
    animation->setCurrentTime(40);
    const qreal continuousPosition = animation->currentValue().toReal();
    QVERIFY(qAbs(continuousPosition - bar->value()) > 0.01);
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(animation->startValue().toReal(), continuousPosition);
    QCOMPARE(animation->endValue().toReal(), 200.0);
    QCOMPARE(animation->duration(), 180);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), 200);

    bar->setValue(bar->maximum() - 100);
    sendResultsWheel(results->viewport(), -120);
    animation->setCurrentTime(40);
    const int boundaryDuration = animation->duration();
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(animation->duration(), boundaryDuration);
    QCOMPARE(animation->currentTime(), 40);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), bar->maximum());

    bar->setValue(500);
    sendResultsWheel(results->viewport(), -120);
    animation->setCurrentTime(50);
    sendResultsWheel(results->viewport(), 120);
    QCOMPARE(animation->endValue().toReal(), 500.0);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), 500);
    sendResultsWheel(results->viewport(), -576); // Быстрый ход на 480 px.
    QCOMPARE(animation->duration(), 100);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), 980);

    bar->setValue(bar->maximum() - 200);
    sendResultsWheel(results->viewport(), -240);
    animation->setCurrentTime(130);
    sendResultsWheel(results->viewport(), 120);
    QCOMPARE(animation->endValue().toReal(), qreal(bar->maximum() - 100));
    bool touchedBoundary = false;
    for (int time = 16; time < animation->duration(); time += 16) {
        animation->setCurrentTime(time);
        touchedBoundary |= bar->value() == bar->maximum();
        QCOMPARE(animation->state(), QAbstractAnimation::Running);
    }
    QVERIFY(touchedBoundary);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), bar->maximum() - 100);
}

void SettingsPageTests::searchResultsSizeCacheTracksChanges() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    // Оба размера помещаются на тестовом экране и при DPR 2: Windows не должна
    // ограничивать ширину между измерением строки и возвратом к узкому окну.
    window.resize(640, 480);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    search->setText(QStringLiteral("цвет"));
    QVERIFY(results->count() > 128);
    QTest::qWait(30);
    auto* first = results->item(0);
    const QString original = first->text();
    const int originalHeight = results->visualItemRect(first).height();
    first->setText(QStringLiteral("Очень длинное название параметра ").repeated(12) +
                   QStringLiteral("\nДля разработчиков → Меню настроек → Результаты поиска"));
    results->doItemsLayout();
    const int narrowHeight = results->visualItemRect(first).height();
    QVERIFY(narrowHeight > originalHeight);
    window.resize(880, 480);
    QTest::qWait(30);
    const int wideHeight = results->visualItemRect(first).height();
    QVERIFY(wideHeight < narrowHeight);
    window.resize(640, 480);
    QTest::qWait(30);
    QCOMPARE(results->visualItemRect(first).height(), narrowHeight);
    first->setText(original);
    results->doItemsLayout();
    QCOMPARE(results->visualItemRect(first).height(), originalHeight);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Результаты поиска.paddingY"), 22);
    // Каждый отступ округляется в физических пикселях: при DPR 1.25 прирост
    // не обязан составлять ровно 12 логических пикселей.
    const qreal dpr = results->devicePixelRatioF();
    const qreal paddingGrowth = 2.0 * (qRound(22 * dpr) - qRound(16 * dpr)) / dpr;
    QTRY_VERIFY(results->visualItemRect(first).height() >= originalHeight + qFloor(paddingGrowth) &&
                results->visualItemRect(first).height() <= originalHeight + qCeil(paddingGrowth));
    const int paddedHeight = results->visualItemRect(first).height();
    search->setText(QStringLiteral("несуществующий_параметр"));
    QCOMPARE(results->count(), 1);
    QVERIFY(!results->item(0)->flags().testFlag(Qt::ItemIsEnabled));
    search->setText(QStringLiteral("цвет"));
    QTRY_COMPARE(results->visualItemRect(results->item(0)).height(), paddedHeight);
}

void SettingsPageTests::searchResultsCachesPreserveRendering() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(880, 480);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    const auto prefix = QStringLiteral("Результаты поиска.");
    const auto capture = [&] {
        results->doItemsLayout();
        QEvent leave(QEvent::Leave);
        QCoreApplication::sendEvent(results->viewport(), &leave);
        return results->viewport()->grab().toImage();
    };
    const auto geometry = [&] {
        QList<QRect> rows;
        for (int row = 0; row < results->count(); ++row)
            rows.append(results->visualItemRect(results->item(row)));
        return rows;
    };
    for (const int width : {880, 580}) {
        window.resize(width, 480);
        for (const int gap : {2, 11}) {
            setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("textGap"), gap);
            search->setText(QStringLiteral("цвет"));
            QCoreApplication::processEvents();
            const auto reference = capture();
            const auto rows = geometry();
            QVERIFY(rows.size() > 128);
            // Широкие запросы вытесняют полные раскладки; метрики и повторяющиеся
            // названия/пути должны по-прежнему давать те же строки и пиксели.
            for (const auto& query :
                 {QStringLiteral("п"), QStringLiteral("о"), QStringLiteral("ничего_подобного_нет"),
                  QStringLiteral("цве"), QStringLiteral("цвет")})
                search->setText(query);
            QCoreApplication::processEvents();
            QCOMPARE(capture(), reference);
            QCOMPARE(geometry(), rows);
            // Изменённый шрифт и последующий возврат принудительно пересчитывают
            // текст. Результат должен совпадать с прогретыми кэшами.
            const auto font = settingsAppearanceFont(QStringLiteral("Результаты поиска"));
            auto larger = font;
            larger.setPixelSize(font.pixelSize() + 3);
            setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("font"), larger);
            QCoreApplication::processEvents();
            capture();
            setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("font"), font);
            QCoreApplication::processEvents();
            QCOMPARE(capture(), reference);
            QCOMPARE(geometry(), rows);
        }
    }
}

void SettingsPageTests::searchResultsScrollReusesPixels() {
    const auto initialBackground = appearanceColor(*qApp, AppearanceColorRole::SettingsBackground);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAppearanceColor(*qApp, AppearanceColorRole::SettingsBackground, initialBackground);
    });
    resetSettingsAppearance(*qApp);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Результаты поиска.hoverEnabled"), false);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(640, 480);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    search->setText(QStringLiteral("о"));
    QVERIFY(results->count() > 900);
    auto* bar = results->verticalScrollBar();
    bar->setValue(1000);
    QTest::qWait(50);
    notex::test::PaintRegionRecorder paints;
    results->viewport()->installEventFilter(&paints);
    for (int frame = 1; frame <= 5; ++frame) {
        bar->setValue(1000 + frame * 16);
        QTest::qWait(30);
    }
    const qint64 viewportArea =
        qint64(results->viewport()->width()) * results->viewport()->height();
    QVERIFY(paints.paintCount() > 0);
    qInfo() << "RESULTS_SCROLL_REGION" << paints.paintCount() << paints.paintedArea()
            << paints.paintedRegion()
            << results->viewport()->testAttribute(Qt::WA_OpaquePaintEvent);
    // Первое открытие/активация окна может добавить полный кадр. Серия обязана
    // переносить готовые пиксели, а не перерисовывать весь список на каждый шаг.
    QVERIFY2(
        paints.paintedArea() < viewportArea * 5 * 3 / 4,
        qPrintable(
            QStringLiteral("painted %1, viewport %2").arg(paints.paintedArea()).arg(viewportArea)));

    // Локальный фон должен точно совпадать с прежним смешиванием цветов страницы.
    search->setText(QStringLiteral("нет_такого_параметра"));
    setAppearanceColor(*qApp, AppearanceColorRole::SettingsBackground, Qt::black);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.contentBackground"),
                               QColor(255, 0, 0, 128));
    QTest::qWait(30);
    auto image = results->viewport()->grab().toImage();
    QCOMPARE(image.pixelColor(image.width() - 30, image.height() - 30), QColor("#800000"));
    setAppearanceColor(*qApp, AppearanceColorRole::SettingsBackground, Qt::white);
    QTest::qWait(30);
    image = results->viewport()->grab().toImage();
    QCOMPARE(image.pixelColor(image.width() - 30, image.height() - 30), QColor("#ff7f7f"));
    // Настоящая прозрачность остаётся доступна и возвращает штатный путь Qt.
    setAppearanceColor(*qApp, AppearanceColorRole::SettingsBackground, QColor(0, 0, 0, 128));
    QTest::qWait(30);
    QVERIFY(!results->viewport()->testAttribute(Qt::WA_OpaquePaintEvent));
}

void SettingsPageTests::searchResultsScrollSmoothly() {
    const auto restore = qScopeGuard([] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, true);
    });
    resetSettingsAppearance(*qApp);
    setAnimationsEnabled(*qApp, true);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(900, 600);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    search->setText(QStringLiteral("Цвет"));
    auto* bar = results->verticalScrollBar();
    QTRY_VERIFY(bar->maximum() > 1000);
    auto* animation =
        results->findChild<QVariantAnimation*>(QStringLiteral("settingsResultsScrollAnimation"));
    QVERIFY(animation);
    QSignalSpy frames(bar, &QScrollBar::valueChanged);
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(bar->value(), 0);
    QCOMPARE(animation->state(), QAbstractAnimation::Running);
    QCOMPARE(animation->duration(), 200);
    QTRY_VERIFY(bar->value() > 0 && bar->value() < 100);
    QTRY_COMPARE(bar->value(), 100);
    QVERIFY(frames.size() > 2);
    QTRY_COMPARE(animation->state(), QAbstractAnimation::Stopped);

    sendResultsWheel(results->viewport(), -120);
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(animation->endValue().toReal(), 300.0);
    animation->setCurrentTime(90);
    const int turningPoint = bar->value();
    QVERIFY(turningPoint > 100 && turningPoint < 300);
    sendResultsWheel(results->viewport(), 120);
    QCOMPARE(animation->endValue().toReal(), 200.0);
    sendResultsWheel(results->viewport(), 120);
    QCOMPARE(animation->endValue().toReal(), 100.0);
    animation->setCurrentTime(animation->duration() * 3 / 4);
    QVERIFY(bar->value() < turningPoint);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), 100);

    bar->setValue(bar->maximum() - 10);
    sendResultsWheel(bar, -120);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), bar->maximum());
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    bar->setValue(10);
    sendResultsWheel(results->viewport(), 120);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), 0);
    sendResultsWheel(results->viewport(), -60);
    animation->setCurrentTime(animation->duration());
    QCOMPARE(bar->value(), 50);
}

void SettingsPageTests::searchResultsScrollingCanBeInterrupted() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(900, 600);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    search->setText(QStringLiteral("Цвет"));
    auto* bar = results->verticalScrollBar();
    QTRY_VERIFY(bar->maximum() > 1000);
    auto* animation =
        results->findChild<QVariantAnimation*>(QStringLiteral("settingsResultsScrollAnimation"));
    QVERIFY(animation);
    const auto begin = [&] {
        sendResultsWheel(results->viewport(), -120);
        QCOMPARE(animation->state(), QAbstractAnimation::Running);
    };
    begin();
    bar->setValue(300);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QCOMPARE(bar->value(), 300);
    begin();
    bar->triggerAction(QAbstractSlider::SliderPageStepAdd);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    begin();
    const int beforePixels = bar->value();
    sendResultsWheel(results->viewport(), -120, -37);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QCOMPARE(bar->value(), beforePixels + 37);
    begin();
    results->setFocus();
    QTest::keyClick(results, Qt::Key_Home);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QCOMPARE(results->currentRow(), 0);
    begin();
    // Модификаторы и горизонтальный ввод продолжают обрабатываться стандартным Qt.
    sendResultsWheel(bar, -120, 0, Qt::ControlModifier);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    bar->setValue(0);
    begin();
    search->setText(QStringLiteral("ничего_не_существует"));
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QTRY_COMPARE(bar->maximum(), 0);
    search->setText(QStringLiteral("Цвет"));
    QTRY_VERIFY(bar->maximum() > 1000);
    begin();
    window.returnToEditor();
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
}

void SettingsPageTests::searchResultsScrollSettingsApplyImmediately() {
    const auto restore = qScopeGuard([] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, true);
    });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1000, 720);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    const auto prefix = QStringLiteral("Результаты поиска.");
    search->setText(QStringLiteral("Результаты поиска Плавная прокрутка колесом"));
    QVERIFY(results->count() >= 1);
    QVERIFY(results->item(0)->text().contains(QStringLiteral("Для разработчиков")));
    emit results->itemActivated(results->item(0));
    auto* enabled = themeParameter<QCheckBox>(page, prefix + QStringLiteral("scrollSmooth"));
    auto* duration = themeParameter<QSpinBox>(page, prefix + QStringLiteral("scrollDuration"));
    auto* step = themeParameter<QSpinBox>(page, prefix + QStringLiteral("scrollStep"));
    QVERIFY(enabled && duration && step);
    QVERIFY(enabled->isChecked());
    QCOMPARE(duration->value(), 200);
    QCOMPARE(step->value(), 100);
    QCOMPARE(duration->parentWidget(), enabled->parentWidget());
    QCOMPARE(step->parentWidget(), enabled->parentWidget());
    auto* card = enabled->parentWidget();
    QCOMPARE(card->property("settingsCardTitle").toString(), QStringLiteral("Прокрутка"));
    for (auto* ancestor = card->parentWidget(); ancestor; ancestor = ancestor->parentWidget())
        if (auto* scroll = qobject_cast<QScrollArea*>(ancestor)) {
            scroll->ensureWidgetVisible(card->parentWidget());
            break;
        }
    QTest::qWait(150);
    QVERIFY(enabled->isVisible() && duration->isVisible() && step->isVisible());
    auto* title = card->parentWidget()->findChild<QLabel*>(QStringLiteral("settingsCardGroupTitle"),
                                                           Qt::FindDirectChildrenOnly);
    QVERIFY(title);
    QCOMPARE(title->text(), QStringLiteral("Прокрутка"));
    QCOMPARE(title->geometry().bottom() + 1, card->geometry().top());
    QCOMPARE(title->contentsMargins(), QMargins(0, 20, 0, 16));
    auto* reset = page->findChild<QPushButton*>(QStringLiteral("settingsThemeReset_") +
                                                QStringLiteral("Результаты поиска"));
    QVERIFY(reset && reset->isVisible());
    for (const auto* group :
         reset->parentWidget()->findChildren<QLabel*>(QStringLiteral("settingsCardGroupTitle")))
        QVERIFY(group->mapTo(&window, QPoint()).y() < reset->mapTo(&window, QPoint()).y());
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(window.grab().save(artifacts.filePath(QStringLiteral("results-scroll-settings.png"))));
    const auto cardImage = card->grab().toImage();
    QVERIFY(cardImage.save(artifacts.filePath(QStringLiteral("results-scroll-card.png"))));
    const qreal dpr = card->devicePixelRatioF();
    int separatorPixels = 0;
    const int x = qRound((enabled->x() + enabled->width() / 2.0) * dpr);
    for (int y = qCeil((enabled->y() + enabled->height()) * dpr); y < qFloor(duration->y() * dpr);
         ++y)
        separatorPixels += cardImage.pixelColor(x, y) == QColor("#e8e8e8");
    QCOMPARE(separatorPixels, qRound(dpr));
    const QString cardPrefix = QStringLiteral("Карточки.");
    auto largerTitle = title->font();
    largerTitle.setPixelSize(22);
    setSettingsAppearanceValue(*qApp, cardPrefix + QStringLiteral("groupTitleFont"), largerTitle);
    setSettingsAppearanceValue(*qApp, cardPrefix + QStringLiteral("groupTitleText"),
                               QColor("#354562"));
    setSettingsAppearanceValue(*qApp, cardPrefix + QStringLiteral("groupTitleBottom"), 9);
    QTRY_COMPARE(title->font().pixelSize(), 22);
    QCOMPARE(title->palette().color(QPalette::WindowText), QColor("#354562"));
    QCOMPARE(title->contentsMargins().bottom(), 9);
    QTRY_VERIFY(title->height() >= title->sizeHint().height());
    QCoreApplication::processEvents();
    QVERIFY(window.grab().save(
        artifacts.filePath(QStringLiteral("results-scroll-settings-large.png"))));
    duration->setValue(320);
    step->setValue(210);
    search->setText(QStringLiteral("Цвет"));
    auto* bar = results->verticalScrollBar();
    QTRY_VERIFY(bar->maximum() > 1000);
    auto* animation =
        results->findChild<QVariantAnimation*>(QStringLiteral("settingsResultsScrollAnimation"));
    QVERIFY(animation);
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(animation->duration(), 280);
    QCOMPARE(animation->endValue().toReal(), 210.0);
    enabled->setChecked(false);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QCOMPARE(bar->value(), 210);
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(bar->value(), 420);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    enabled->setChecked(true);
    duration->setValue(0);
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(bar->value(), 630);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    duration->setValue(320);
    setAnimationsEnabled(*qApp, false);
    sendResultsWheel(results->viewport(), -120);
    QCOMPARE(bar->value(), 840);
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    setAnimationsEnabled(*qApp, true);
    reset->click();
    QCOMPARE(settingsAppearanceNumber(prefix + QStringLiteral("scrollDuration")), 200);
    QCOMPARE(settingsAppearanceNumber(prefix + QStringLiteral("scrollStep")), 100);
    search->clear();
    QVERIFY(enabled->isChecked());
    QCOMPARE(duration->value(), 200);
    QCOMPARE(step->value(), 100);
}

void SettingsPageTests::wheelOverClosedComboScrollsPage() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(980, 420);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    openSettingsSection(page->findChild<SettingsSection*>(
        QStringLiteral("settingsContextMenuAppearanceButtonSection")));
    auto* combo = page->findChild<QComboBox*>(QStringLiteral("contextMenuKindComboBox"));
    QVERIFY(combo && combo->isVisible());
    auto* scroll = page->findChild<QScrollArea*>(
        QStringLiteral("settingsContextMenuAppearanceButtonSectionPage"));
    QVERIFY(scroll);
    QTRY_VERIFY(scroll->verticalScrollBar()->maximum() > 0);
    combo->setFocus();
    QCOMPARE(combo->currentIndex(), 0);
    // Тестовый вход Qt принимает координаты платформы и сам делит их на DPR.
    const auto position = combo->mapTo(&window, combo->rect().center());
    const QPointF screenOrigin = window.screen()->geometry().topLeft();
    const qreal dpr = window.devicePixelRatioF();
    qt_handleWheelEvent(window.windowHandle(), QPointF(position) * dpr,
                        screenOrigin + (window.mapToGlobal(position) - screenOrigin) * dpr, {},
                        QPoint(0, -120), Qt::NoModifier, Qt::NoScrollPhase);
    QTRY_VERIFY(scroll->verticalScrollBar()->value() > 0);
    QCOMPARE(combo->currentIndex(), 0);
    QTest::keyClick(combo, Qt::Key_Down);
    QCOMPARE(combo->currentIndex(), 1);
}

void SettingsPageTests::comboPopupMatchesMenus() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 860);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    addAppearanceFixtures(page);
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    auto* combo = page->findChild<QComboBox*>(QStringLiteral("settingsThemeSampleCombo"));
    QVERIFY(combo && combo->isVisible());
    combo->clear();
    combo->addItems({QStringLiteral("ННН"), QStringLiteral("Другой вариант руф"),
                     QStringLiteral("Длинная подпись с буквами руф и полным названием варианта"),
                     QStringLiteral("Недоступный вариант")});
    auto* model = qobject_cast<QStandardItemModel*>(combo->model());
    QVERIFY(model);
    model->item(3)->setEnabled(false);
    combo->setCurrentIndex(0);
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (const int size : {14, 24}) {
        auto font = settingsAppearanceFont(QStringLiteral("Раскрытые списки"));
        font.setPixelSize(size);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Раскрытые списки.font"), font);
        QCoreApplication::processEvents();
        combo->showPopup();
        auto* view = combo->view();
        auto* popup = view->window();
        QTRY_VERIFY(popup->isVisible());
        QVERIFY(popup->property("settingsComboPopup").toBool());
        QVERIFY(popup->testAttribute(Qt::WA_TranslucentBackground));
        QVERIFY(popup->windowFlags().testFlag(Qt::NoDropShadowWindowHint));
        QVERIFY(!view->graphicsEffect());
        QCOMPARE(view->font().pixelSize(), size);
        QTest::keyClick(view, Qt::Key_Home);
        QCoreApplication::processEvents();
        const auto frame = popup->grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QRect row = view->visualRect(view->model()->index(0, 0));
        const auto origin = view->viewport()->mapTo(popup, row.topLeft());
        const int top = qRound(origin.y() * dpr);
        const int bottom = qRound((origin.y() + row.height()) * dpr);
        // Отметка находится левее этого участка; сравнение сохраняет все полутона букв.
        const int left = qRound((origin.x() + 34) * dpr);
        const int right = qRound((origin.x() + row.width() - 10) * dpr);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Раскрытые списки.selectedText"),
                                   QColor(Qt::transparent));
        setSettingsAppearanceValue(*qApp, QStringLiteral("Раскрытые списки.text"),
                                   QColor(Qt::transparent));
        QCoreApplication::processEvents();
        const auto blank = popup->grab().toImage();
        QCOMPARE(blank.size(), frame.size());
        int first = bottom, last = top - 1;
        for (int y = top; y < bottom; ++y)
            for (int x = left; x < right; ++x)
                if (frame.pixel(x, y) != blank.pixel(x, y)) {
                    first = qMin(first, y);
                    last = qMax(last, y);
                }
        QVERIFY(last >= first);
        const int upper = first - top, lower = bottom - 1 - last;
        qInfo() << "COMBO_VISIBLE_INSETS" << dpr << size << upper << lower;
        const int free = row.height() > 0 ? bottom - top - (last - first + 1) : 0;
        QCOMPARE(upper, free / 2);
        QCOMPARE(lower, free - free / 2);
        QVERIFY(frame.save(artifacts.filePath(QStringLiteral("combo-popup-%1.png").arg(size))));
        QVERIFY(
            frame.scaled(frame.size() * 3)
                .save(artifacts.filePath(QStringLiteral("combo-popup-%1-detail.png").arg(size))));
        setSettingsAppearanceValue(*qApp, QStringLiteral("Раскрытые списки.selectedText"),
                                   QColor("#1e1e1e"));
        setSettingsAppearanceValue(*qApp, QStringLiteral("Раскрытые списки.text"),
                                   QColor("#1e1e1e"));
        QTest::keyClick(view, Qt::Key_Down);
        QTest::keyClick(view, Qt::Key_Escape);
        QTRY_VERIFY(!popup->isVisible());
        QCOMPARE(combo->currentIndex(), 0);
        combo->showPopup();
        QTest::keyClick(view, Qt::Key_Down);
        QTest::keyClick(view, Qt::Key_Return);
        QTRY_VERIFY(!popup->isVisible());
        QCOMPARE(combo->currentIndex(), 1);
        combo->setCurrentIndex(0);
        combo->showPopup();
        QTest::qWait(200);
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                          view->visualRect(model->index(3, 0)).center());
        QCOMPARE(combo->currentIndex(), 0);
        combo->hidePopup();
    }
    // Длинный список продолжает прокручиваться и выбирать пункт штатным вводом Qt.
    for (int i = 4; i < 40; ++i)
        combo->addItem(QStringLiteral("Вариант %1").arg(i));
    combo->showPopup();
    auto* view = combo->view();
    QTRY_VERIFY(view->verticalScrollBar()->maximum() > 0);
    QTest::keyClick(view, Qt::Key_End);
    QTest::keyClick(view, Qt::Key_Return);
    QCOMPARE(combo->currentIndex(), 39);
    combo->showPopup();
    QTest::qWait(200);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                      view->visualRect(view->currentIndex()).center());
    QTRY_VERIFY(!view->window()->isVisible());
    QCOMPARE(view->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
    QVERIFY(!view->horizontalScrollBar()->isVisible());
}

void SettingsPageTests::comboPopupEdgesAndScrollBar() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    const QString group = QStringLiteral("Раскрытые списки.");
    setSettingsAppearanceValue(*qApp, group + "radius", 10);
    setSettingsAppearanceValue(*qApp, group + "shadowWidth", 6);
    setSettingsAppearanceValue(*qApp, group + "shadowIntensity", 5);
    setSettingsAppearanceValue(*qApp, group + "background", QColor("#fcfcfc"));
    setSettingsAppearanceValue(*qApp, group + "border", QColor(Qt::black));
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    addAppearanceFixtures(page);
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    auto* combo = page->findChild<QComboBox*>(QStringLiteral("settingsThemeSampleCombo"));
    for (int i = 2; i < 60; ++i)
        combo->addItem(QStringLiteral("Вариант %1").arg(i));
    QTRY_VERIFY(combo->styleSheet().contains(QStringLiteral("combobox-popup: 0")));
    combo->showPopup();
    auto* view = combo->view();
    auto* popup = view->window();
    QTRY_VERIFY(view->verticalScrollBar()->isVisible());
    const auto capture = [&] {
        QCoreApplication::processEvents();
        return popup->grab().toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    };
    const auto withBorder = capture();
    setSettingsAppearanceValue(*qApp, group + "border", QColor(Qt::transparent));
    const auto withoutBorder = capture();
    setSettingsAppearanceValue(*qApp, group + "shadowIntensity", 0);
    const auto withoutShadow = capture();
    QCOMPARE(withBorder.size(), withoutBorder.size());
    QCOMPARE(withoutBorder.size(), withoutShadow.size());
    const qreal dpr = popup->devicePixelRatioF();
    const qreal edge = qRound(6 * dpr), radius = qRound(10 * dpr);
    const qreal diagonal = std::sqrt(.5);
    const qreal right = withBorder.width() - edge, bottom = withBorder.height() - edge;
    const QList<QPair<QPointF, QPointF>> normals{
        {{withBorder.width() / 2.0, edge}, {0, 1}},
        {{withBorder.width() / 2.0, bottom}, {0, -1}},
        {{edge, withBorder.height() / 2.0}, {1, 0}},
        {{right, withBorder.height() / 2.0}, {-1, 0}},
        {{edge + radius - radius * diagonal, edge + radius - radius * diagonal},
         {diagonal, diagonal}},
        {{right - radius + radius * diagonal, edge + radius - radius * diagonal},
         {-diagonal, diagonal}},
        {{edge + radius - radius * diagonal, bottom - radius + radius * diagonal},
         {diagonal, -diagonal}},
        {{right - radius + radius * diagonal, bottom - radius + radius * diagonal},
         {-diagonal, -diagonal}}};
    const auto sample = [](const QImage& image, QPointF point, bool alpha) {
        point -= QPointF(.5, .5);
        const int x = qFloor(point.x()), y = qFloor(point.y());
        const qreal dx = point.x() - x, dy = point.y() - y;
        const auto pixel = [&](int px, int py) {
            if (!image.rect().contains(px, py))
                return 0;
            return alpha ? qAlpha(image.pixel(px, py)) : qRed(image.pixel(px, py));
        };
        return pixel(x, y) * (1 - dx) * (1 - dy) + pixel(x + 1, y) * dx * (1 - dy) +
               pixel(x, y + 1) * (1 - dx) * dy + pixel(x + 1, y + 1) * dx * dy;
    };
    QList<qreal> borders, shadows;
    for (const auto& normal : normals) {
        qreal border = 0, shadow = 0;
        for (qreal distance = -edge - 2; distance <= 4 * dpr; distance += .125) {
            const auto point = normal.first + normal.second * distance;
            border += (sample(withoutBorder, point, false) - sample(withBorder, point, false)) /
                      252.0 * .125;
            shadow += (sample(withoutBorder, point, true) - sample(withoutShadow, point, true)) /
                      255.0 * .125;
        }
        borders.append(border);
        shadows.append(shadow);
    }
    qInfo() << "POPUP_EDGE_PROFILES" << dpr << "border" << borders << "shadow" << shadows;
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(withBorder.save(artifacts.filePath("combo-edges-border.png")));
    QVERIFY(withoutBorder.save(artifacts.filePath("combo-edges-shadow.png")));
    QVERIFY(withoutShadow.save(artifacts.filePath("combo-edges-no-shadow.png")));
    const int barRight =
        view->verticalScrollBar()->mapTo(popup, QPoint(view->verticalScrollBar()->width(), 0)).x();
    const int gap = popup->width() - 6 -
                    settingsAppearanceBorderWidth(QStringLiteral("Раскрытые списки")) - barRight;
    qInfo() << "POPUP_SCROLL_RIGHT_GAP" << gap;
    QCOMPARE(gap, 0);
    for (int i = 4; i < borders.size(); ++i) {
        // Сравниваем долю покрытия, а не фиксированный допуск к толщине 1/2 px.
        QVERIFY2(qAbs(borders[i] / borders[0] - 1) < .05, "Weaker border at a rounded corner");
        QVERIFY2(qAbs(shadows[i] / shadows[0] - 1) < .06, "Weaker shadow at a rounded corner");
    }
    auto* bar = view->verticalScrollBar();
    QCOMPARE(bar->mapTo(popup, QPoint()).y(), 7);
    QCOMPARE(bar->mapTo(popup, QPoint(0, bar->height())).y(), popup->height() - 7);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Вертикальная прокрутка.extent"), 24);
    const QString scrollGroup = QStringLiteral("Прокрутка раскрытых списков.");
    QTRY_COMPARE(bar->width(), 14);
    setSettingsAppearanceValue(*qApp, scrollGroup + "extent", 20);
    setSettingsAppearanceValue(*qApp, scrollGroup + "width", 6);
    setSettingsAppearanceValue(*qApp, scrollGroup + "hoverWidth", 10);
    setSettingsAppearanceValue(*qApp, scrollGroup + "background", QColor("#a6bfcc"));
    QTRY_COMPARE(bar->width(), 20);
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Вертикальная прокрутка.extent")), 24);
    QCOMPARE(bar->property("notexIdleHandleThickness").toInt(), 6);
    QCOMPARE(bar->property("notexHandleThickness").toInt(), 10);
    const auto barImage = bar->grab().toImage();
    QCOMPARE(barImage.pixelColor(1, barImage.height() / 2), QColor("#a6bfcc"));
    QCOMPARE(popup->width() - 7 - bar->mapTo(popup, QPoint(bar->width(), 0)).x(), 0);
    resetSettingsAppearance(*qApp, QStringLiteral("Прокрутка раскрытых списков"));
    QTRY_COMPARE(bar->width(), 14);
    QStyleOptionSlider option;
    option.initFrom(bar);
    option.orientation = Qt::Vertical;
    option.minimum = bar->minimum();
    option.maximum = bar->maximum();
    option.pageStep = bar->pageStep();
    const auto down = bar->style()->subControlRect(QStyle::CC_ScrollBar, &option,
                                                   QStyle::SC_ScrollBarAddLine, bar);
    QVERIFY(!down.isEmpty());
    bar->setValue(0);
    QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, down.center());
    QTRY_VERIFY(bar->value() > 0);
    QVERIFY(popup->isVisible());
    combo->hidePopup();
}

void SettingsPageTests::comboPopupTextAndArrowInsets() {
    const bool enabled = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([&] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, enabled);
    });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    setAnimationsEnabled(*qApp, false);
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    auto* appearance =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    appearance->ensureContent();
    QVERIFY(!page->findChild<SettingsSection*>(
        QStringLiteral("settingsTheme_Прокрутка раскрытых списковSection")));
    auto* popupSection =
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_Раскрытые спискиSection"));
    QVERIFY(popupSection);
    popupSection->ensureContent();
    auto* scrollCard = popupSection->content()->findChild<QWidget*>(
        QStringLiteral("settingsThemeCard_Раскрытые списки_Прокрутка"));
    QVERIFY(scrollCard);
    QVERIFY(scrollCard->findChild<QWidget*>(
        QStringLiteral("settingsThemeParameter_Прокрутка раскрытых списков.extent")));
    addAppearanceFixtures(page);
    openSettingsSection(appearance);
    auto* combo = page->findChild<QComboBox*>(QStringLiteral("settingsThemeSampleCombo"));
    QVERIFY(combo);
    combo->setFixedWidth(500);
    const QString prefix = QStringLiteral("Раскрытые списки.");
    const QString scroll = QStringLiteral("Прокрутка раскрытых списков.");
    setSettingsAppearanceValue(*qApp, scroll + "hoverEnabled", false);
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (int fontSize : {14, 24}) {
        auto font = settingsAppearanceFont(QStringLiteral("Раскрытые списки"));
        font.setPixelSize(fontSize);
        setSettingsAppearanceValue(*qApp, prefix + "font", font);
        int referenceInkWidth = -1;
        for (int comboWidth : {500, 120}) {
            combo->setFixedWidth(comboWidth);
            for (bool longList : {false, true}) {
                combo->clear();
                combo->addItems({QStringLiteral("Кратко"),
                                 QStringLiteral("Широкая подпись руф ННН"), QStringLiteral("ННН")});
                if (longList)
                    for (int i = 0; i < 40; ++i)
                        combo->addItem(QString::number(i));
                QCoreApplication::processEvents();
                combo->showPopup();
                auto* view = combo->view();
                auto* popup = view->window();
                QTRY_VERIFY(popup->isVisible());
                QCOMPARE(view->verticalScrollBar()->isVisible(), longList);
                const auto capture = [&] {
                    QCoreApplication::processEvents();
                    return popup->grab().toImage();
                };
                const auto ink = capture();
                const qreal dpr = ink.devicePixelRatio();
                const auto row = view->visualRect(view->model()->index(1, 0));
                const auto origin = view->viewport()->mapTo(popup, row.topLeft());
                setSettingsAppearanceValue(*qApp, prefix + "text", QColor(Qt::transparent));
                const auto blank = capture();
                QCOMPARE(ink.size(), blank.size());
                QRect bounds;
                for (int y = qRound(origin.y() * dpr);
                     y < qRound((origin.y() + row.height()) * dpr); ++y)
                    for (int x = qRound(origin.x() * dpr);
                         x < qRound((origin.x() + row.width()) * dpr); ++x)
                        if (ink.pixel(x, y) != blank.pixel(x, y))
                            bounds |= QRect(x, y, 1, 1);
                QVERIFY(!bounds.isEmpty());
                if (referenceInkWidth < 0)
                    referenceInkWidth = bounds.width();
                QCOMPARE(bounds.width(), referenceInkWidth);
                const int edge = qRound(settingsAppearanceNumber(prefix + "shadowWidth") * dpr);
                const int left = bounds.left() - edge;
                const int right = ink.width() - edge - 1 - bounds.right();
                qInfo() << "POPUP_TEXT_HORIZONTAL_INSETS" << dpr << fontSize << comboWidth
                        << longList << left << right;
                QCOMPARE(left, (left + right) / 2);
                QCOMPARE(right, left + (left + right) % 2);
                QVERIFY(ink.save(artifacts.filePath(QStringLiteral("combo-centered-%1-%2-%3.png")
                                                        .arg(fontSize)
                                                        .arg(longList)
                                                        .arg(comboWidth))));
                combo->hidePopup();
                setSettingsAppearanceValue(*qApp, prefix + "text", QColor("#1e1e1e"));
            }
        }
    }
    // Отделяем все полупрозрачные пиксели стрелок сравнением с тем же окном без них.
    setSettingsAppearanceValue(*qApp, scroll + "hoverEnabled", true);
    combo->setFixedWidth(500);
    setSettingsAppearanceValue(*qApp, scroll + "arrow", QColor("#d00044"));
    QCoreApplication::processEvents();
    combo->showPopup();
    auto* view = combo->view();
    auto* popup = view->window();
    auto* bar = view->verticalScrollBar();
    QTRY_VERIFY(bar->isVisible());
    QTest::mouseMove(popup->windowHandle(),
                     view->viewport()->mapTo(popup, view->viewport()->rect().center()));
    QTest::mouseMove(popup->windowHandle(), bar->mapTo(popup, bar->rect().center()));
    QTRY_VERIFY(bar->underMouse());
    auto* hoverAnimation =
        bar->findChild<QVariantAnimation*>(QStringLiteral("scrollBarHoverAnimation"));
    QVERIFY(hoverAnimation);
    QTRY_COMPARE(hoverAnimation->currentValue().toReal(), 1.0);
    const auto ink = popup->grab().toImage();
    setSettingsAppearanceValue(*qApp, scroll + "arrow", QColor(Qt::transparent));
    QCoreApplication::processEvents();
    const auto blank = popup->grab().toImage();
    QVERIFY(ink.save(artifacts.filePath("combo-corner-arrows.png")));
    QVERIFY(blank.save(artifacts.filePath("combo-corner-no-arrows.png")));
    const qreal dpr = ink.devicePixelRatio();
    QCOMPARE(ink.size(), blank.size());
    const auto origin = bar->mapTo(popup, QPoint());
    QRect upper, lower;
    for (int y = 0; y < ink.height(); ++y)
        for (int x = qRound(origin.x() * dpr); x < qRound((origin.x() + bar->width()) * dpr); ++x)
            if (ink.pixel(x, y) != blank.pixel(x, y))
                (y < ink.height() / 2 ? upper : lower) |= QRect(x, y, 1, 1);
    QVERIFY(!upper.isEmpty());
    QVERIFY(!lower.isEmpty());
    const int edge = qRound(settingsAppearanceNumber(prefix + "shadowWidth") * dpr);
    const int top = upper.top() - edge;
    const int topRight = ink.width() - edge - 1 - upper.right();
    const int bottom = ink.height() - edge - 1 - lower.bottom();
    const int bottomRight = ink.width() - edge - 1 - lower.right();
    qInfo() << "POPUP_CORNER_ARROW_INSETS" << dpr << top << topRight << bottom << bottomRight;
    QCOMPARE(top - topRight, qRound(10 * dpr));
    QCOMPARE(bottom - bottomRight, qRound(10 * dpr));
    QStyleOptionSlider slider;
    slider.initFrom(bar);
    slider.orientation = Qt::Vertical;
    for (const auto& arrow : {qMakePair(QStyle::SC_ScrollBarSubLine, upper),
                              qMakePair(QStyle::SC_ScrollBarAddLine, lower)}) {
        const auto hit =
            bar->style()->subControlRect(QStyle::CC_ScrollBar, &slider, arrow.first, bar);
        const auto start = bar->mapTo(popup, hit.topLeft());
        const QRect physicalHit(qRound(start.x() * dpr), qRound(start.y() * dpr),
                                qRound(hit.width() * dpr), qRound(hit.height() * dpr));
        QVERIFY(physicalHit.contains(arrow.second));
    }
    QVERIFY(ink.save(artifacts.filePath("combo-corner-arrows.png")));
    combo->hidePopup();
    combo->clear();
    combo->addItems(QFontDatabase::families());
    QElapsedTimer timer;
    timer.start();
    combo->showPopup();
    const auto frame = combo->view()->window()->grab();
    QVERIFY(!frame.isNull());
    qInfo() << "POPUP_FONT_LIST_FIRST_PAINT_MS" << combo->count() << timer.elapsed();
    combo->hidePopup();
}

void SettingsPageTests::comboPopupFullTextAndHighlightGap() {
    const bool enabled = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([&] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, enabled);
    });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    setAnimationsEnabled(*qApp, false);
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    addAppearanceFixtures(page);
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    auto* combo = dynamic_cast<SettingsComboBox*>(
        page->findChild<QComboBox*>(QStringLiteral("settingsThemeSampleCombo")));
    QVERIFY(combo);
    const QString caption = QStringLiteral("Очень длинная полная подпись варианта без сокращения");
    combo->clear();
    combo->addItems({QStringLiteral("Кратко"), caption});
    combo->setCurrentIndex(1);
    QCoreApplication::processEvents();
    QStyleOptionComboBox option;
    option.initFrom(combo);
    option.rect = QRect(QPoint(), combo->minimumSizeHint());
    const auto field = combo->style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                      QStyle::SC_ComboBoxEditField, combo);
    QVERIFY(field.width() >= QFontMetrics(combo->font()).horizontalAdvance(caption));
    QTest::mouseMove(window.windowHandle(), QPoint(2, 2));
    const auto closedInk = [&] {
        QCoreApplication::processEvents();
        const auto ink = combo->grab().toImage();
        setSettingsAppearanceValue(*qApp, QStringLiteral("Выпадающие списки.text"),
                                   QColor(Qt::transparent));
        QCoreApplication::processEvents();
        const auto blank = combo->grab().toImage();
        QRect bounds;
        for (int y = 0; y < ink.height(); ++y)
            for (int x = 0; x < ink.width(); ++x)
                if (ink.pixel(x, y) != blank.pixel(x, y))
                    bounds |= QRect(x, y, 1, 1);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Выпадающие списки.text"),
                                   QColor("#1e1e1e"));
        return bounds;
    };
    const auto wideInk = closedInk();
    QVERIFY(!wideInk.isEmpty());
    combo->setFixedWidth(combo->minimumSizeHint().width());
    const auto tightInk = closedInk();
    QCOMPARE(tightInk.width(), wideInk.width());
    QCOMPARE(tightInk.height(), wideInk.height());
    const QString prefix = QStringLiteral("Раскрытые списки.");
    const QString scroll = QStringLiteral("Прокрутка раскрытых списков.");
    const QColor selection("#44aa88"), handle("#552299");
    setSettingsAppearanceValue(*qApp, prefix + "selected", selection);
    setSettingsAppearanceValue(*qApp, scroll + "handle", handle);
    setSettingsAppearanceValue(*qApp, scroll + "hoverEnabled", false);
    for (int i = 0; i < 50; ++i)
        combo->addItem(QString::number(i));
    QCoreApplication::processEvents();
    combo->showPopup();
    auto* view = combo->view();
    auto* popup = view->window();
    auto* bar = view->verticalScrollBar();
    QTRY_VERIFY(bar->isVisible());
    QVERIFY(!view->horizontalScrollBar()->isVisible());
    bar->setValue(0);
    QTest::keyClick(view, Qt::Key_Home);
    QTest::keyClick(view, Qt::Key_Down);
    QStyleOptionSlider slider;
    slider.initFrom(bar);
    slider.orientation = Qt::Vertical;
    slider.minimum = bar->minimum();
    slider.maximum = bar->maximum();
    slider.pageStep = bar->pageStep();
    slider.sliderPosition = bar->value();
    const auto thumb = bar->style()->subControlRect(QStyle::CC_ScrollBar, &slider,
                                                    QStyle::SC_ScrollBarSlider, bar);
    const auto thumbOrigin = bar->mapTo(popup, thumb.topLeft());
    const auto row = view->visualRect(view->model()->index(1, 0));
    const auto rowOrigin = view->viewport()->mapTo(popup, row.topLeft());
    const int firstY = qMax(thumbOrigin.y() + 3, rowOrigin.y() + 10);
    const int lastY = qMin(thumbOrigin.y() + thumb.height() - 4, rowOrigin.y() + row.height() - 11);
    QVERIFY(firstY <= lastY);
    QCoreApplication::processEvents();
    const auto frame = popup->grab().toImage();
    const qreal dpr = frame.devicePixelRatio();
    const int y = qRound((firstY + lastY) / 2.0 * dpr);
    int lastSelection = -1, firstHandle = frame.width();
    for (int x = 0; x < frame.width(); ++x) {
        if (frame.pixelColor(x, y) == selection)
            lastSelection = x;
        if (frame.pixelColor(x, y) == handle)
            firstHandle = qMin(firstHandle, x);
    }
    QVERIFY(lastSelection >= 0);
    QVERIFY(firstHandle < frame.width());
    const int gap = firstHandle - lastSelection - 1;
    qInfo() << "POPUP_IDLE_HIGHLIGHT_GAP" << dpr << gap;
    QVERIFY(gap >= qFloor(5 * dpr) && gap <= qCeil(5 * dpr));
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(frame.save(artifacts.filePath("combo-highlight-gap.png")));
    combo->hidePopup();
}

void SettingsPageTests::comboSizeTracksItemsAndFont() {
    SettingsComboBox combo;
    // Изолируем замеры подписей NoteX от собственного кеша ширины QComboBox,
    // который по умолчанию сохраняет размер до первого показа.
    combo.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo.addItems({QStringLiteral("А"), QStringLiteral("Б")});
    const int initial = combo.sizeHint().width();
    // Уведомления самого списка отключаются при заполнении вариантов бумаги.
    const QSignalBlocker blocker(&combo);
    combo.setItemText(1, QStringLiteral("Длинное название формата бумаги"));
    const int wide = combo.minimumSizeHint().width();
    QVERIFY(wide > initial);
    auto font = combo.font();
    font.setPixelSize(36);
    combo.setFont(font);
    const int enlarged = combo.sizeHint().width();
    QVERIFY(enlarged > wide);
    combo.removeItem(1);
    QVERIFY(combo.sizeHint().width() < enlarged);
}

void SettingsPageTests::comboPopupFirstOpeningGeometry() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.windowHandle(), QPoint(2, 2));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    addAppearanceFixtures(page);
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    auto* combo = page->findChild<QComboBox*>(QStringLiteral("settingsThemeSampleCombo"));
    combo->setFixedWidth(110);
    combo->clear();
    combo->addItems({"Regular", "Bold", "Bold Italic", "Italic"});
    const QString prefix = QStringLiteral("Раскрытые списки.");
    const QColor selection("#44aa88");
    setSettingsAppearanceValue(*qApp, prefix + "selected", selection);
    QCoreApplication::processEvents();
    QSize firstSize;
    for (int opening = 0; opening < 2; ++opening) {
        combo->showPopup();
        auto* view = combo->view();
        auto* popup = view->window();
        QCoreApplication::processEvents();
        const auto frame = popup->grab().toImage();
        QVERIFY(frame.save(QDir(notex::test::testArtifactDirectory())
                               .filePath(QStringLiteral("combo-opening-%1.png").arg(opening))));
        QVERIFY(!view->verticalScrollBar()->isVisible());
        QVERIFY(!view->horizontalScrollBar()->isVisible());
        const auto first =
            view->viewport()->mapTo(popup, view->visualRect(view->model()->index(0, 0)).topLeft());
        const auto last = view->viewport()->mapTo(
            popup, view->visualRect(view->model()->index(3, 0)).bottomRight() + QPoint(1, 1));
        const int top = first.y(), bottom = popup->height() - last.y();
        qInfo() << "POPUP_FIRST_OPENING_GEOMETRY" << opening << popup->size() << top << bottom;
        QCOMPARE(top, bottom);
        const qreal dpr = frame.devicePixelRatio();
        const int y =
            qRound((first.y() + view->visualRect(view->model()->index(0, 0)).height() / 2.0) * dpr);
        int left = frame.width(), right = -1;
        for (int x = 0; x < frame.width(); ++x)
            if (frame.pixelColor(x, y) == selection) {
                left = qMin(left, x);
                right = x;
            }
        QVERIFY(right >= left);
        qInfo() << "POPUP_NO_SCROLL_HIGHLIGHT_INSETS" << dpr << left << frame.width() - right - 1;
        const int rightInset = frame.width() - right - 1;
        QCOMPARE(qAbs(left - rightInset), (left + rightInset) % 2);
        if (opening == 0)
            firstSize = popup->size();
        else
            QCOMPARE(popup->size(), firstSize);
        combo->hidePopup();
    }
}

void SettingsPageTests::comboPopupFontNamesStayComplete() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::mouseMove(window.windowHandle(), QPoint(2, 2));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    addAppearanceFixtures(page);
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    auto* combo = page->findChild<QComboBox*>(QStringLiteral("settingsThemeSampleCombo"));
    // При DPR 2 семь крупных строк помещаются на экране, если якорь расположен сверху.
    // Прокрутка этого сценария должна зависеть от числа строк, а не от места под полем.
    combo->setParent(page);
    combo->move(300, 80);
    combo->show();
    combo->setFixedWidth(110);
    const QStringList labels{
        "Noto Sans SemiCondensed ExtraBold", "Noto Sans SemiCondensed ExtraLight",
        "Noto Sans SemiCondensed Light",     "Noto Sans SemiCondensed Medium",
        "Noto Sans SemiCondensed SemiBold",  "Noto Sans SemiCondensed Thin"};
    const QString prefix = QStringLiteral("Раскрытые списки.");
    for (int fontSize : {14, 24}) {
        auto font = settingsAppearanceFont(QStringLiteral("Раскрытые списки"));
        font.setPixelSize(fontSize);
        setSettingsAppearanceValue(*qApp, prefix + "font", font);
        for (bool scrolling : {false, true}) {
            combo->clear();
            combo->addItem(QStringLiteral("Кратко"));
            combo->addItems(labels);
            if (scrolling)
                for (int i = 0; i < 40; ++i)
                    combo->addItem(QString::number(i));
            QCoreApplication::processEvents();
            combo->showPopup();
            auto* view = combo->view();
            auto* popup = view->window();
            QCoreApplication::processEvents();
            const auto ink = popup->grab().toImage();
            const qreal dpr = ink.devicePixelRatio();
            QVERIFY(ink.save(QDir(notex::test::testArtifactDirectory())
                                 .filePath(QStringLiteral("combo-font-names-%1-%2.png")
                                               .arg(fontSize)
                                               .arg(scrolling))));
            QTRY_COMPARE(view->verticalScrollBar()->isVisible(), scrolling);
            QVERIFY(!view->horizontalScrollBar()->isVisible());
            setSettingsAppearanceValue(*qApp, prefix + "text", QColor(Qt::transparent));
            QCoreApplication::processEvents();
            const auto blank = popup->grab().toImage();
            QCOMPARE(ink.size(), blank.size());
            int widest = 0;
            QRect widestBounds;
            for (int row = 1; row <= labels.size(); ++row) {
                const auto rect = view->visualRect(view->model()->index(row, 0));
                const auto origin = view->viewport()->mapTo(popup, rect.topLeft());
                QRect actual;
                for (int y = qRound(origin.y() * dpr);
                     y < qRound((origin.y() + rect.height()) * dpr); ++y)
                    for (int x = 0; x < ink.width(); ++x)
                        if (ink.pixel(x, y) != blank.pixel(x, y))
                            actual |= QRect(x, y, 1, 1);
                // Независимый однострочный растр полного имени, без делегата списка.
                const QFontMetricsF metrics(view->font());
                const int margin = qCeil(fontSize * dpr);
                QImage reference(qCeil(metrics.horizontalAdvance(labels[row - 1]) * dpr) +
                                     2 * margin,
                                 qCeil(metrics.height() * dpr) + 2 * margin,
                                 QImage::Format_ARGB32_Premultiplied);
                reference.setDevicePixelRatio(dpr);
                reference.fill(Qt::transparent);
                QPainter painter(&reference);
                painter.setFont(view->font());
                painter.drawText(
                    QPointF(margin / dpr, (margin + qRound(metrics.ascent() * dpr)) / dpr),
                    labels[row - 1]);
                painter.end();
                QRect expected;
                for (int y = 0; y < reference.height(); ++y)
                    for (int x = 0; x < reference.width(); ++x)
                        if (qAlpha(reference.pixel(x, y)))
                            expected |= QRect(x, y, 1, 1);
                qInfo() << "POPUP_COMPLETE_FONT_NAME" << dpr << fontSize << scrolling
                        << labels[row - 1] << actual.size() << expected.size();
                QCOMPARE(actual.size(), expected.size());
                if (actual.width() > widest) {
                    widest = actual.width();
                    widestBounds = actual;
                }
            }
            const int left = widestBounds.left(), right = ink.width() - widestBounds.right() - 1;
            QCOMPARE(left, (left + right) / 2);
            QCOMPARE(right, left + (left + right) % 2);
            combo->hidePopup();
            setSettingsAppearanceValue(*qApp, prefix + "text", QColor("#1e1e1e"));
        }
    }
}

void SettingsPageTests::fontFamilyNamesUseCompleteMetadata() {
    const QString full = QStringLiteral("Noto Sans SemiCondensed ExtraBold");
    const QString shortened = full.left(31);
    const auto tableFor = [](const QString& name) {
        QByteArray table = QByteArray::fromHex("000000010012000300010409000100000000");
        const int length = static_cast<int>(name.size() * 2);
        table[14] = char(length >> 8);
        table[15] = char(length & 255);
        for (const auto character : name) {
            table.append(char(character.unicode() >> 8));
            table.append(char(character.unicode() & 255));
        }
        return table;
    };
    const auto table = tableFor(full);
    QCOMPARE(completeFontFamilyName(shortened, table), full);
    QCOMPARE(completeFontFamilyName(full, table), full);
    QCOMPARE(completeFontFamilyName(shortened, tableFor(QStringLiteral("Other family"))),
             shortened);
    QCOMPARE(completeFontFamilyName(shortened, {}), shortened);
    for (int length = 0; length < table.size(); ++length)
        QCOMPARE(completeFontFamilyName(shortened, table.left(length)), shortened);
    auto invalid = table;
    invalid[13] = 16; // Typographic family не подменяет WWS-идентификатор.
    QCOMPARE(completeFontFamilyName(shortened, invalid), shortened);
    invalid = table;
    invalid[15] = '\xff';
    QCOMPARE(completeFontFamilyName(shortened, invalid), shortened);

    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    page->editFont(QStringLiteral("Шрифт"), defaultSegoeFont(16), Qt::black,
                   [](const QFont&, const QColor&) {});
    auto* editor = page->findChild<LogicalPixelFontEditor*>();
    QVERIFY(editor);
    auto* combo = editor->findChild<QComboBox*>(QStringLiteral("fontFamilyComboBox"));
    QVERIFY(combo);
    const QStringList names{full, QStringLiteral("Noto Sans SemiCondensed ExtraLight"),
                            QStringLiteral("Noto Sans SemiCondensed SemiBold")};
    for (const auto& name : names) {
        const int row = combo->findData(name.left(31));
        if (row < 0)
            continue; // Набор установленных шрифтов не является условием теста.
        QCOMPARE(combo->itemText(row), name);
        combo->setCurrentIndex(row);
        QCOMPARE(editor->currentFont().family(), name.left(31));
    }
    QCoreApplication::processEvents();
    const QPoint arrow(combo->width() - 14, combo->height() / 2);
    auto* hit = combo->childAt(arrow);
    QTest::mouseClick(hit ? hit : combo, Qt::LeftButton, Qt::NoModifier,
                      hit ? hit->mapFrom(combo, arrow) : arrow);
    QTRY_VERIFY(combo->view()->window()->isVisible());
    QVERIFY(combo->view()->window()->grab().save(
        QDir(notex::test::testArtifactDirectory()).filePath("combo-real-font-families.png")));
    combo->hidePopup();
}

void SettingsPageTests::settingValuesIgnoreWheel() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(980, 680);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    const auto open = [page](const char* section) {
        openSettingsSection(page->findChild<SettingsSection*>(QString::fromLatin1(section)));
    };
    const auto verify = [](QWidget* field) {
        QVERIFY(field && field->isVisible());
        field->setFocus();
        const auto value = field->property("value");
        QVERIFY(value.isValid());
        for (int delta : {-120, 120}) {
            const QPoint point = field->rect().center();
            QWheelEvent event(point, field->mapToGlobal(point), {}, QPoint(0, delta), Qt::NoButton,
                              Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(field, &event);
            QVERIFY(!event.isAccepted());
            QCOMPARE(field->property("value"), value);
        }
    };
    open("settingsCornerRadiusButtonSection");
    verify(
        page->findChild<QDoubleSpinBox*>(QStringLiteral("cornerRadiusActiveTabHighlightSpinBox")));
    open("settingsEditorShadowButtonSection");
    verify(page->findChild<QSpinBox*>(QStringLiteral("editorShadowWidthSpinBox")));
    QVERIFY(notex::test::openAdvancedSettingsColor(
        page->findChild<QPushButton*>(QStringLiteral("editorShadowColorButton"))));
    verify(page->findChild<QWidget*>(QStringLiteral("colorHueSlider")));
}

void SettingsPageTests::numberFieldsShareAppearance() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 680);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    openSettingsSection(page->findChild<SettingsSection*>(
        QStringLiteral("settingsNotificationAppearanceButtonSection")));
    auto* width = page->findChild<QSpinBox*>(QStringLiteral("notificationPanelBorderWidthSpinBox"));
    auto* radius =
        page->findChild<QDoubleSpinBox*>(QStringLiteral("notificationPanelRadiusSpinBox"));
    QVERIFY(width && radius);
    QTRY_COMPARE(width->width(), 80);
    QTRY_COMPARE(width->size(), radius->size());
    for (auto* field :
         {static_cast<QAbstractSpinBox*>(width), static_cast<QAbstractSpinBox*>(radius)}) {
        QCOMPARE(field->buttonSymbols(), QAbstractSpinBox::NoButtons);
        QCOMPARE(field->alignment(), Qt::Alignment(Qt::AlignRight));
        const auto* edit = field->findChild<QLineEdit*>();
        QVERIFY(edit);
        QCOMPARE(edit->x(), field->width() - edit->geometry().right() - 1);
    }
    const int oldWidth = width->value();
    QTest::keyClick(width, Qt::Key_Up);
    QCOMPARE(width->value(), oldWidth + 1);
    const qreal oldRadius = radius->value();
    QTest::keyClick(radius, Qt::Key_Up);
    QCOMPARE(radius->value(), oldRadius + radius->singleStep());
    width->setValue(oldWidth);
    radius->setValue(oldRadius);
    auto* scroll = page->findChild<QScrollArea*>(
        QStringLiteral("settingsNotificationAppearanceButtonSectionPage"));
    QVERIFY(scroll);
    scroll->ensureWidgetVisible(radius, 0, 24);
    QCoreApplication::processEvents();
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-number-fields.png"))));
}

void SettingsPageTests::sectionNavigationDoesNotFocusFirstControl() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 680);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* page = window.settingsPage();
    auto* section =
        page->findChild<SettingsSection*>(QStringLiteral("settingsEditorShadowButtonSection"));
    QVERIFY(section);
    section->heading()->setFocus(Qt::TabFocusReason);
    QTest::keyClick(section->heading(), Qt::Key_Space);
    auto* toggle = page->findChild<QCheckBox*>(QStringLiteral("editorShadowEnabledCheckBox"));
    QVERIFY(toggle && toggle->isVisible());
    const auto* width = page->findChild<QSpinBox*>(QStringLiteral("editorShadowWidthSpinBox"));
    QVERIFY(width);
    QTRY_COMPARE(width->width(), 80);
    QVERIFY(!section->content()->isAncestorOf(QApplication::focusWidget()));
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-section-entry.png"))));
    for (int attempt = 0; attempt < 20 && !toggle->hasFocus(); ++attempt)
        QTest::keyClick(window.windowHandle(), Qt::Key_Tab);
    QVERIFY(toggle->hasFocus());
    const bool checked = toggle->isChecked();
    QTest::keyClick(toggle, Qt::Key_Space);
    QCOMPARE(toggle->isChecked(), !checked);
    QTest::keyClick(toggle, Qt::Key_Space);
}

void SettingsPageTests::settingsCardsApplyIndependentGaps() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    setAnimationsEnabled(*qApp, false);
    resetSettingsAppearance(*qApp);
    const auto selected = settingsAppearanceColor(QStringLiteral("Категории.selected"));
    MainWindow window;
    window.addUntitledDocument();
    const QSize screenSize = window.screen()->availableGeometry().size();
    const auto resizeWindow = [&](int width, int height) {
        window.resize(QSize(width, height).boundedTo(screenSize));
    };
    resizeWindow(680, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    auto* section =
        page->findChild<SettingsSection*>(QStringLiteral("settingsEditorShadowButtonSection"));
    QVERIFY(categories && section);
    categories->setCurrentRow(categories->count() - 1);
    auto* pages = page->findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    auto* developerScroll = qobject_cast<QScrollArea*>(pages->currentWidget());
    QVERIFY(developerScroll);
    auto* column = section;
    const QDir artifacts(notex::test::testArtifactDirectory());
    auto* path = page->findChild<QWidget*>(QStringLiteral("settingsBreadcrumbs"));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    QVERIFY(path && search);
    for (int width : {680, 1920, 1000}) {
        resizeWindow(width, 700);
        const bool wide = width == 1920;
        const int categoryGap = width == 680 ? 16 : width == 1000 ? 10 : 0;
        const int scrollBarGap = width == 680 ? 10 : width == 1000 ? 17 : 0;
        if (width != 680) {
            setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.categoryGap"), categoryGap);
            setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.scrollBarGap"), scrollBarGap);
        }
        const auto categoryRight = [&] {
            return categories->mapTo(&window, QPoint(categories->width(), 0)).x();
        };
        // Windows может ограничить фактический размер окна на большом масштабе.
        const auto availableCardWidth = [&] {
            return window.width() - categoryRight() - categoryGap - scrollBarGap - 14;
        };
        const auto fitsColumn = [&](QWidget* card) {
            const int left = card->mapTo(&window, QPoint()).x() - categoryRight();
            const int right = window.width() - card->mapTo(&window, QPoint(card->width(), 0)).x();
            if (availableCardWidth() > 1000)
                return card->width() == 1000 && qAbs(left - right) <= 1;
            return left == categoryGap && right == scrollBarGap + 14;
        };
        QTRY_COMPARE(column->width(), qMin(availableCardWidth(), 1000));
        QTRY_VERIFY(fitsColumn(column));
        auto* firstCard =
            page->findChild<SettingsSection*>(QStringLiteral("settingsFontsButtonSection"));
        QTRY_VERIFY(firstCard && firstCard->mapTo(&window, QPoint()).y() == 96);
        QTRY_COMPARE(path->mapTo(&window, QPoint()).x(), column->mapTo(&window, QPoint()).x());
        QCOMPARE(path->width(), column->width());
        QTest::qWait(40);
        const auto overview = window.grab().toImage();
        if (overview.devicePixelRatio() == 1) {
            const auto nav = categories->viewport()->mapTo(&window, QPoint());
            const auto row = categories->visualItemRect(categories->currentItem());
            int highlightEnd = -1;
            for (int x = nav.x(); x < nav.x() + categories->viewport()->width(); ++x)
                if (overview.pixelColor(x, nav.y() + row.center().y()) == selected)
                    highlightEnd = x + 1;
            QVERIFY(highlightEnd >= 0);
            const auto cardOrigin = firstCard->mapTo(&window, QPoint());
            const int y = cardOrigin.y() + firstCard->height() / 2;
            QVERIFY(overview.pixelColor(cardOrigin.x(), y) != QColor("#fafafa"));
            QVERIFY(overview.pixelColor(cardOrigin.x() + firstCard->width() - 1, y) !=
                    QColor("#fafafa"));
            const int left = cardOrigin.x() - highlightEnd;
            const int right = window.width() - cardOrigin.x() - firstCard->width();
            if (availableCardWidth() > 1000) {
                QVERIFY(qAbs(left - right) <= 1);
                QCOMPARE(firstCard->width(), 1000);
            } else {
                QCOMPARE(left, categoryGap);
                QCOMPARE(right, scrollBarGap + 14);
            }
            qInfo() << "SETTINGS_RENDERED_GAPS" << width << left << right;
        }
        if (width > 680)
            QTRY_VERIFY(search->width() == 460 || search->width() == 459);
        else
            QVERIFY(search->width() < 460);
        QVERIFY(qAbs(2 * search->mapTo(&window, QPoint()).x() + search->width() - window.width()) <=
                1);
        page->openSection(section);
        auto* color = page->findChild<QPushButton*>(QStringLiteral("editorShadowColorButton"));
        QVERIFY(color && color->isVisible());
        QCOMPARE(color->text(), QStringLiteral("#000000"));
        auto* card = color->parentWidget();
        auto* form = card->findChild<QFormLayout*>();
        QVERIFY(form);
        QTRY_VERIFY(fitsColumn(card));
        QTRY_COMPARE(card->mapTo(&window, QPoint()).y(), 105);
        QTRY_COMPARE(card->width() - color->geometry().right() - 1, 16);
        QVERIFY(color->width() < card->width() / 2);
        auto* label = form->labelForField(color);
        QVERIFY(label);
        QCOMPARE(label->x(), 16);
        auto* first = form->itemAt(0, QFormLayout::SpanningRole)->widget();
        QCOMPARE(first->geometry().topLeft(), QPoint(16, 10));
        QCOMPARE(card->width() - first->geometry().right() - 1, 16);
        auto* last = form->itemAt(form->rowCount() - 1, QFormLayout::FieldRole);
        QCOMPARE(card->height() - last->geometry().bottom() - 1, 10);
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto origin = card->mapTo(&window, QPoint());
        const int end = qRound((origin.x() + card->width()) * dpr);
        const int edge = qRound((origin.x() + color->geometry().right() + 1) * dpr);
        const int y = qRound((origin.y() + color->geometry().center().y()) * dpr);
        QVERIFY(frame.rect().contains(edge + 1, y));
        // При дробном DPR край заливки Qt может занимать один смешанный пиксель.
        QCOMPARE(frame.pixelColor(edge - 2, y), QColor("#eeeeee"));
        QCOMPARE(frame.pixelColor(edge + 1, y), QColor("#fafafa"));
        QCOMPARE(end - edge, qRound(16 * dpr));
        qInfo() << "SETTINGS_CARD_INSETS" << width << "right gap" << end - edge << "DPR" << dpr;
        QVERIFY(frame.save(
            artifacts.filePath(QStringLiteral("settings-card-layout-%1.png").arg(width))));
        resizeWindow(width, 300);
        auto* scroll =
            page->findChild<QScrollArea*>(QStringLiteral("settingsEditorShadowButtonSectionPage"));
        QVERIFY(scroll);
        QTRY_VERIFY(scroll->verticalScrollBar()->isVisible());
        QTRY_VERIFY(fitsColumn(card));
        categories->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        QTRY_VERIFY(categories->viewport()->x() > 0);
        QCOMPARE(categories->viewport()->geometry().right() + 1, categories->width());
        QTRY_VERIFY(fitsColumn(card));
        categories->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        page->returnToCategory();
        if (wide) {
            resizeWindow(width, 900);
            auto* menu = page->findChild<SettingsSection*>(
                QStringLiteral("settingsMenuAppearanceButtonSection"));
            QVERIFY(menu);
            page->openSection(menu);
            auto* cards =
                page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_КарточкиSection"));
            QVERIFY(cards);
            page->openSection(cards);
            auto* surface = cards->content()->findChild<QWidget*>(
                QStringLiteral("settingsThemeCard_Карточки_Цвета и состояния"));
            QVERIFY(surface);
            auto* background = surface->findChild<QPushButton*>(
                QStringLiteral("settingsThemeParameter_Карточки.background"));
            auto* cardsPage =
                page->findChild<QScrollArea*>(QStringLiteral("settingsTheme_КарточкиSectionPage"));
            QVERIFY(background && cardsPage);
            QTRY_VERIFY(background->width() < surface->width() / 2);
            QTRY_VERIFY(!cardsPage->horizontalScrollBar()->isVisible());
            QTRY_VERIFY(fitsColumn(surface));
            QTRY_COMPARE(surface->mapTo(&window, QPoint()).x(), path->mapTo(&window, QPoint()).x());
            QTRY_COMPARE(surface->width(), path->width());
            QVERIFY(
                window.grab().save(artifacts.filePath(QStringLiteral("settings-cards-wide.png"))));
            page->returnToCategory();
            resizeWindow(width, 300);
        }
        search->setText(QStringLiteral("Скругление"));
        auto* results = page->findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
        QVERIFY(results && results->count() > 1);
        QTRY_COMPARE(results->viewport()->mapTo(&window, QPoint()).x(),
                     path->mapTo(&window, QPoint()).x());
        QTRY_COMPARE(results->visualItemRect(results->item(0)).width(), path->width());
        QVERIFY(window.grab().save(
            artifacts.filePath(QStringLiteral("settings-search-column-%1.png").arg(width))));
        page->showChanges();
        auto* report = page->findChild<QWidget*>(QStringLiteral("settingsChangesPage"));
        QVERIFY(report && report->isVisible());
        QTRY_COMPARE(report->mapTo(&window, QPoint()).x(), path->mapTo(&window, QPoint()).x());
        QTRY_COMPARE(report->width(), path->width());
        QTRY_COMPARE(developerScroll->verticalScrollBar()->value(),
                     developerScroll->verticalScrollBar()->maximum());
        QVERIFY(window.grab().save(
            artifacts.filePath(QStringLiteral("settings-report-column-%1.png").arg(width))));
        categories->setCurrentRow(kAppearanceRow + 2);
        auto* formatting = page->findChild<QWidget*>(QStringLiteral("settingsFormattingPage"));
        QVERIFY(formatting);
        auto* formattingCard = formatting->findChild<SettingsCard*>();
        QVERIFY(formattingCard);
        QTRY_COMPARE(formattingCard->mapTo(&window, QPoint()).x(),
                     path->mapTo(&window, QPoint()).x());
        categories->setCurrentRow(categories->count() - 1);
        developerScroll->verticalScrollBar()->setValue(0);
    }
}

void SettingsPageTests::firstCardHeadingInitialGap() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    const QColor panelColor("#bc5d5d");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.background"), panelColor);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(900, 680);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_Путь настроекSection")));
    auto* path = page->findChild<QWidget*>(QStringLiteral("settingsBreadcrumbs"));
    auto* scroll =
        page->findChild<QScrollArea*>(QStringLiteral("settingsTheme_Путь настроекSectionPage"));
    QVERIFY(path && scroll);
    const auto headings =
        scroll->widget()->findChildren<QLabel*>(QStringLiteral("settingsCardGroupTitle"));
    QVERIFY(headings.size() > 1);
    auto* first = headings.at(0);
    QCOMPARE(first->text(), QStringLiteral("Цвета и состояния"));
    QTRY_COMPARE(path->height(), 42);
    QTRY_COMPARE(scroll->verticalScrollBar()->value(), 0);
    QTRY_COMPARE(first->contentsMargins().top(), 10);
    QCOMPARE(headings.at(1)->contentsMargins().top(), 20);
    QCOMPARE(scroll->mapTo(&window, QPoint()).y() -
                 path->mapTo(&window, QPoint(0, path->height())).y(),
             6);
    QTest::qWait(80);
    const auto frame = window.grab().toImage();
    const qreal dpr = frame.devicePixelRatio();
    const int panelBottom = qRound(path->mapTo(&window, QPoint(0, path->height())).y() * dpr);
    const int sampleX = qRound(path->mapTo(&window, QPoint(path->width() - 12, 0)).x() * dpr);
    QCOMPARE(frame.pixelColor(sampleX, panelBottom - 1), panelColor);
    const QColor background = frame.pixelColor(sampleX, panelBottom);
    const auto firstInk = [&](const QImage& image) {
        const auto origin = first->mapTo(&window, QPoint());
        const int left = qRound(origin.x() * dpr);
        const int right = qRound((origin.x() + first->width()) * dpr);
        for (int y = qRound(origin.y() * dpr); y < qRound((origin.y() + first->height()) * dpr);
             ++y)
            for (int x = left; x < right; ++x)
                if (image.pixelColor(x, y) != background)
                    return y;
        return -1;
    };
    const int inkTop = firstInk(frame);
    QVERIFY(inkTop >= panelBottom);

    // В d518904 верхнее поле первого заголовка было 4 px.
    const auto margins = first->contentsMargins();
    first->setContentsMargins(margins.left(), 4, margins.right(), margins.bottom());
    QTest::qWait(80);
    const int previousInkTop = firstInk(window.grab().toImage());
    first->setContentsMargins(margins);
    QVERIFY(previousInkTop >= panelBottom);
    QVERIFY(qAbs(inkTop - previousInkTop - 6 * dpr) <= 0.5);
    QCOMPARE(scroll->verticalScrollBar()->value(), 0);
    qInfo() << "SETTINGS_LEADING_HEADING_GAP DPR" << dpr << "before" << previousInkTop - panelBottom
            << "after" << inkTop - panelBottom;
    QVERIFY(frame.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("settings-leading-heading-gap.png"))));
}

void SettingsPageTests::cardLabelsUseAvailableWidth() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    openSettingsSection(page->findChild<SettingsSection*>(
        QStringLiteral("settingsTheme_Результаты поискаSection")));
    auto* field =
        themeParameter<QSpinBox>(page, QStringLiteral("Результаты поиска.separatorWidth"));
    QVERIFY(field);
    auto* form = field->parentWidget()->findChild<QFormLayout*>();
    auto* label = qobject_cast<QLabel*>(form ? form->labelForField(field) : nullptr);
    QVERIFY(label);
    QCOMPARE(label->text(), QStringLiteral("Толщина разделителей, px"));
    const auto naturalWidth = [&] {
        return label->fontMetrics().size(Qt::TextSingleLine, label->text()).width();
    };
    QTRY_VERIFY(label->width() >= naturalWidth());
    QCOMPARE(
        themeParameter<QPushButton>(page, QStringLiteral("Результаты поиска.separator"))->text(),
        QStringLiteral("#E8E8E8"));
    auto* scroll = page->findChild<QScrollArea*>(page->currentSection()->objectName() +
                                                 QStringLiteral("Page"));
    QVERIFY(scroll);
    scroll->ensureWidgetVisible(label->parentWidget());
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(
        window.grab().save(artifacts.filePath(QStringLiteral("settings-single-line-label.png"))));
    // В режиме значков правая панель шире, чем со списком подписей.
    window.resize(400, 660);
    auto font = label->font();
    font.setPixelSize(26);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Названия параметров.font"), font);
    QTRY_VERIFY(label->width() < naturalWidth() && label->height() > label->fontMetrics().height());
    QTRY_VERIFY(label->height() >= label->heightForWidth(label->width()));
    for (int row = 0; row < form->rowCount(); ++row)
        if (auto* item = form->itemAt(row, QFormLayout::LabelRole))
            if (auto* text = qobject_cast<QLabel*>(item->widget()))
                QVERIFY2(text->height() >= text->heightForWidth(text->width()),
                         qPrintable(text->text()));
    scroll->ensureWidgetVisible(label);
    QVERIFY(window.grab().save(artifacts.filePath(QStringLiteral("settings-wrapped-label.png"))));
}

void SettingsPageTests::sectionDescriptionsAndColorSwatches() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 680);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    const auto descriptionName = QStringLiteral("settingsSectionDescription");
    auto* appearance = page->findChild<QWidget*>(QStringLiteral("settingsAppearancePage"));
    QVERIFY(appearance && !appearance->findChild<QLabel*>(descriptionName));
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    categories->setCurrentRow(categories->count() - 1);
    for (auto* section : appearance->findChildren<SettingsSection*>()) {
        QVERIFY(!section->heading()->accessibleDescription().isEmpty());
    }
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(window.grab().save(
        artifacts.filePath(QStringLiteral("settings-section-descriptions.png"))));
    auto* theme =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    QVERIFY(theme);
    theme->ensureContent();
    for (auto* section : theme->content()->findChildren<SettingsSection*>()) {
        QVERIFY2(!section->heading()->accessibleDescription().isEmpty(),
                 qPrintable(section->objectName()));
    }
    auto* section =
        page->findChild<SettingsSection*>(QStringLiteral("settingsEditorShadowButtonSection"));
    QVERIFY(section);
    QTest::mouseClick(section->heading(), Qt::LeftButton, Qt::NoModifier,
                      QPoint(30, 2 * section->heading()->height() / 3));
    QCOMPARE(page->currentSection(), section);
    auto* button = page->findChild<QPushButton*>(QStringLiteral("editorShadowColorButton"));
    QVERIFY(button && button->isVisible());
    const QColor border("#fe159c");
    const auto prefix = QStringLiteral("Кнопки.swatch");
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("Border"), border);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("BorderWidth"), 2);
    const auto captureBorder = [&](bool enabled) {
        setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("BorderEnabled"), enabled);
        return window.grab().toImage();
    };
    const auto boundsFor = [&](const QImage& frame, const QImage& plain) {
        const qreal dpr = frame.devicePixelRatio();
        const auto origin = button->mapTo(&window, QPoint());
        QRect bounds;
        for (int y = qRound(origin.y() * dpr); y < qRound((origin.y() + button->height()) * dpr);
             ++y)
            for (int x = qRound(origin.x() * dpr); x < qRound((origin.x() + button->width()) * dpr);
                 ++x)
                if (frame.pixel(x, y) != plain.pixel(x, y))
                    bounds |= QRect(x, y, 1, 1);
        return bounds;
    };
    const auto plain = captureBorder(false);
    const auto rounded = captureBorder(true);
    const auto circle = boundsFor(rounded, plain);
    QVERIFY(!circle.isEmpty());
    const qreal dpr = rounded.devicePixelRatio();
    const int top = qRound(button->mapTo(&window, QPoint()).y() * dpr);
    const int bottom = qRound(button->mapTo(&window, QPoint(0, button->height())).y() * dpr);
    const int upper = circle.top() - top;
    const int lower = bottom - circle.bottom() - 1;
    QVERIFY(qAbs(upper - lower) <= 1);
    QVERIFY(qAbs(circle.width() - circle.height()) <= 1);
    QCOMPARE(rounded.pixel(circle.topLeft()), plain.pixel(circle.topLeft()));
    button->setDown(true);
    const auto pressedPlain = captureBorder(false);
    QCOMPARE(boundsFor(captureBorder(true), pressedPlain).top(), circle.top());
    button->setDown(false);
    qInfo() << "SETTINGS_SWATCH_INSETS" << upper << lower << "DPR" << dpr;
    const auto detail = rounded.copy(circle.adjusted(-10, -6, 90, 6));
    QVERIFY(detail.scaled(detail.size() * 3)
                .save(artifacts.filePath(QStringLiteral("settings-round-swatch.png"))));
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("Radius"), 0);
    const auto square = captureBorder(true);
    const auto squarePlain = captureBorder(false);
    QVERIFY(square.pixel(circle.topLeft()) != squarePlain.pixel(circle.topLeft()));
    QVERIFY(boundsFor(captureBorder(false), squarePlain).isEmpty());

    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("Radius"), 7);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("Border"), QColor("#c7c7c7"));
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("BorderWidth"), 1);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("BorderEnabled"), true);
    int previous = 0;
    for (const auto* value : {"#303030", "#777777", "#f0f0f0"}) {
        setSettingsColorButton(button, QColor(value));
        const auto swatch = button->icon().pixmap(QSize(14, 14), dpr).toImage();
        const auto upperEdge = swatch.pixelColor(swatch.width() / 2, 0);
        const auto sideEdge = swatch.pixelColor(0, swatch.height() / 2);
        QVERIFY(upperEdge.alpha() > 200);
        QCOMPARE(upperEdge, sideEdge);
        QVERIFY(upperEdge.lightness() > previous);
        previous = upperEdge.lightness();
        const auto frame = window.grab().toImage();
        QVERIFY(frame.copy(circle.adjusted(-10, -6, 90, 6))
                    .save(artifacts.filePath(QStringLiteral("settings-soft-swatch-%1.png")
                                                 .arg(QString::fromLatin1(value).mid(1)))));
    }
    QVERIFY(qAbs(previous - 199) <= 1);
    QCOMPARE(settingsAppearanceColor(QStringLiteral("Свитчи.focus")), QColor("#6a45d0"));
    QVERIFY(!settingsAppearanceToggle(QStringLiteral("Свитчи.borderEnabled")));
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Свитчи.borderWidth")), 1);
}

void SettingsPageTests::quickColorPickerAndInlineHex() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    const auto key = QStringLiteral("Общие.contentBackground");
    setSettingsAppearanceValue(*qApp, key, QColor("#803972A6"));
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 680);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* page = window.settingsPage();
    auto* button = themeParameter<QPushButton>(page, key);
    QVERIFY(button);
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ОбщиеSection")));
    auto* inlineHex = button->findChild<QLineEdit*>(QStringLiteral("settingsInlineColorHex"));
    QVERIFY(inlineHex && inlineHex->isVisible());
    QCOMPARE(inlineHex->text(), QStringLiteral("3972A6"));
    QCOMPARE(button->text(), QStringLiteral("#") + inlineHex->text());
    QVERIFY(inlineHex->isReadOnly());
    QTRY_COMPARE(button->width(), button->sizeHint().width());
    const int initialWidth = button->width();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.swatchGap"), 12);
    QTRY_COMPARE(button->width(), initialWidth + 3);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.swatchRadius"), 11);
    QTRY_COMPARE(button->iconSize(), QSize(20, 20));
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Кнопки.swatchRadius")), 10);
    const QColor hover("#c8ddee");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.hover"), hover);
    QCoreApplication::processEvents();
    QTest::mouseMove(window.windowHandle(), QPoint(10, 200));
    QTest::mouseMove(window.windowHandle(), button->mapTo(&window, button->rect().center()));
    QTRY_VERIFY(button->underMouse());
    const auto side = [&](int x) {
        const auto image = button->grab().toImage();
        return image.pixelColor(qRound(x * image.devicePixelRatio()), image.height() / 2);
    };
    QTRY_COMPARE(side(5), hover);
    QCOMPARE(side(button->width() - 6), hover);
    const auto capture = [&] {
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QPoint origin = button->mapTo(&window, QPoint());
        auto result = frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                                 qRound(button->width() * dpr), qRound(button->height() * dpr));
        result.setDevicePixelRatio(dpr);
        return result;
    };
    const auto image = capture();
    const auto icon = button->icon();
    button->setIcon({});
    const auto plainImage = capture();
    button->setIcon(icon);
    const int centerY = image.height() / 2;
    const int divider = qRound((20 + button->iconSize().width()) * image.devicePixelRatio());
    int first = -1;
    int last = -1;
    for (int x = 0; x < divider - 1; ++x) {
        if (image.pixel(x, centerY) != plainImage.pixel(x, centerY)) {
            if (first < 0)
                first = x;
            last = x;
        }
    }
    QVERIFY(first >= 0 && last > first);
    const int after = divider - last - 1;
    QCOMPARE(first, qRound(12 * image.devicePixelRatio()));
    QVERIFY(qAbs(after - 8 * image.devicePixelRatio()) <= 1);
    qInfo() << "SWATCH_SIDE_GAPS" << first << after << "DPR" << image.devicePixelRatio();

    QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, inlineHex->geometry().center());
    QVERIFY(inlineHex->hasFocus() && !inlineHex->isReadOnly());
    QVERIFY(!inlineHex->hasFrame());
    QVERIFY(!QApplication::activePopupWidget());
    inlineHex->setText(QStringLiteral("AA4411"));
    QTest::keyClick(inlineHex, Qt::Key_Return);
    QTRY_COMPARE(settingsAppearanceColor(key), QColor("#80AA4411"));
    QVERIFY(inlineHex->isReadOnly());
    QTest::keyClick(button, Qt::Key_F2);
    inlineHex->setText(QStringLiteral("FFFFFF"));
    QTest::keyClick(inlineHex, Qt::Key_Escape);
    QCOMPARE(inlineHex->text(), QStringLiteral("AA4411"));
    QCOMPARE(page->currentSection()->objectName(), QStringLiteral("settingsTheme_ОбщиеSection"));
    QTest::keyClick(button, Qt::Key_F2);
    inlineHex->setText(QStringLiteral("88FFFFFF"));
    QTest::keyClick(inlineHex, Qt::Key_Return);
    QCOMPARE(inlineHex->text(), QStringLiteral("AA4411"));
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(window.grab().save(artifacts.filePath(QStringLiteral("settings-split-color.png"))));

    const QPoint swatch(12 + 10, button->height() / 2);
    QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, swatch);
    auto* popup = QApplication::activePopupWidget();
    QVERIFY(popup && popup->objectName() == QStringLiteral("settingsBasicColorPopup"));
    QVERIFY(popup->windowFlags().testFlag(Qt::NoDropShadowWindowHint));
    auto* hex = popup->findChild<QLineEdit*>(QStringLiteral("basicColorHex"));
    auto* red = popup->findChild<QSpinBox*>(QStringLiteral("basicColorChannel0"));
    auto* green = popup->findChild<QSpinBox*>(QStringLiteral("basicColorChannel1"));
    auto* blue = popup->findChild<QSpinBox*>(QStringLiteral("basicColorChannel2"));
    auto* hue = popup->findChild<QSlider*>(QStringLiteral("basicColorHue"));
    auto* spectrum = popup->findChild<QWidget*>(QStringLiteral("basicColorField"));
    auto* surface = popup->findChild<QWidget*>(QStringLiteral("basicColorFieldSurface"));
    auto* track = popup->findChild<QWidget*>(QStringLiteral("basicColorHueSurface"));
    QVERIFY(hex && red && green && blue && hue && spectrum && surface && track);
    QCOMPARE(hex->text(), QStringLiteral("AA4411"));
    QCOMPARE(red->value(), 170);
    QCOMPARE(green->value(), 68);
    QCOMPARE(blue->value(), 17);
    hex->setText(QStringLiteral("1264C8"));
    QTest::keyClick(hex, Qt::Key_Return);
    QCOMPARE(settingsAppearanceColor(key), QColor("#801264C8"));
    blue->setValue(175);
    QCOMPARE(hex->text(), QStringLiteral("1264AF"));
    QCOMPARE(settingsAppearanceColor(key), QColor("#801264AF"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Быстрый выбор цвета.fieldWidth"), 246);
    QTRY_COMPARE(surface->width(), 246);
    QTRY_VERIFY(track->width() > surface->width());
    const auto* form = popup->findChild<QFormLayout*>();
    QVERIFY(form && form->labelForField(hex));
    QTRY_VERIFY(form->labelForField(hex)->geometry().left() > surface->geometry().right());
    const auto original = settingsAppearanceColor(key);
    hue->setValue(1200);
    const auto shifted = settingsAppearanceColor(key);
    QCOMPARE(shifted.hsvHue(), 120);
    QCOMPARE(shifted.value(), original.value());
    QVERIFY(qAbs(shifted.hsvSaturation() - original.hsvSaturation()) <= 1);
    QTest::mouseClick(spectrum, Qt::LeftButton, Qt::NoModifier,
                      QPoint(spectrum->width() / 2, spectrum->height() / 4));
    const auto selected = settingsAppearanceColor(key);
    QCOMPARE(hex->text(), selected.name().mid(1).toUpper());
    QCOMPARE(selected.hsvHue(), 120);
    QVERIFY(qAbs(selected.hsvSaturation() - 128) <= 1);
    QVERIFY(selected.value() > shifted.value());
    QCOMPARE(settingsAppearanceColor(key).alpha(), 128);
    const auto picker = QStringLiteral("Быстрый выбор цвета.");
    setSettingsAppearanceValue(*qApp, picker + "fieldInsetX", 18);
    setSettingsAppearanceValue(*qApp, picker + "fieldBorderEnabled", true);
    const QColor border("#df0aad");
    setSettingsAppearanceValue(*qApp, picker + "fieldBorder", border);
    setSettingsAppearanceValue(*qApp, picker + "fieldBorderWidth", 3);
    const auto fieldPixel = [&](int x) {
        const auto frame = popup->grab().toImage();
        const QPoint local = surface->mapTo(popup, QPoint(x, surface->height() / 2));
        const qreal dpr = frame.devicePixelRatio();
        return frame.pixelColor(qRound(local.x() * dpr), qRound(local.y() * dpr));
    };
    QTRY_COMPARE(fieldPixel(19), border);
    const auto plain = fieldPixel(15);
    setSettingsAppearanceValue(*qApp, picker + "fieldShadowEnabled", true);
    setSettingsAppearanceValue(*qApp, picker + "fieldShadowWidth", 8);
    setSettingsAppearanceValue(*qApp, picker + "fieldShadowIntensity", 80);
    QTRY_VERIFY(fieldPixel(15).lightness() < plain.lightness());
    const auto menuFrame = popup->grab();
    QCOMPARE(menuFrame.toImage().pixelColor(0, 0).alpha(), 0);
    QVERIFY(menuFrame.save(artifacts.filePath(QStringLiteral("settings-quick-color-menu.png"))));
    auto* advanced = popup->findChild<QPushButton*>(QStringLiteral("basicColorAdvancedButton"));
    QVERIFY(advanced);
    advanced->click();
    auto* editor = page->findChild<SettingsColorEditor*>();
    QVERIFY(editor && editor->isVisible());
    QCOMPARE(editor->currentColor().alpha(), 128);
}

void SettingsPageTests::popupHexHasProtectedPrefix() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    const auto key = QStringLiteral("Общие.contentBackground");
    setSettingsAppearanceValue(*qApp, key, QColor("#80A1B2C3"));
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* page = window.settingsPage();
    auto* button = themeParameter<QPushButton>(page, key);
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ОбщиеSection")));
    QTRY_COMPARE(button->width(), button->sizeHint().width());
    QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, QPoint(12, button->height() / 2));
    auto* popup = QApplication::activePopupWidget();
    QVERIFY(popup);
    auto* edit = popup->findChild<QLineEdit*>(QStringLiteral("basicColorHex"));
    auto* hue = popup->findChild<QSlider*>(QStringLiteral("basicColorHue"));
    QVERIFY(edit && hue);
    const auto capture = [&] {
        const auto frame = popup->grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto point = edit->mapTo(popup, QPoint());
        auto image = frame.copy(qRound(point.x() * dpr), qRound(point.y() * dpr),
                                qRound(edit->width() * dpr), qRound(edit->height() * dpr));
        image.setDevicePixelRatio(dpr);
        return image;
    };
    const auto inkBounds = [](const QImage& image, const QImage& plain, int left, int right) {
        QRect bounds;
        for (int y = 0; y < image.height(); ++y)
            for (int x = left; x < right; ++x)
                if (image.pixel(x, y) != plain.pixel(x, y))
                    bounds |= QRect(x, y, 1, 1);
        return bounds;
    };
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (const int size : {14, 24}) {
        auto font = settingsAppearanceFont(QStringLiteral("Поля"));
        font.setPixelSize(size);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.font"), font);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Быстрый выбор цвета.inputWidth"),
                                   size == 14 ? 120 : 180);
        QTRY_COMPARE(edit->font().pixelSize(), size);
        QTRY_COMPARE(popup->size(), popup->sizeHint());
        for (const auto* code : {"A1B2C3", "FFFFFF", "111111"}) {
            edit->setFocus();
            QTest::keyClick(edit, Qt::Key_A, Qt::ControlModifier);
            QTest::keyClicks(edit, code);
            QTest::keyClick(edit, Qt::Key_Return);
            QCOMPARE(edit->text(), QLatin1String(code));
            QCOMPARE(settingsAppearanceColor(key),
                     QColor(QStringLiteral("#80") + QLatin1String(code)));
            hue->setFocus();
            edit->deselect();
            const auto complete = capture();
            auto colors = edit->palette();
            const auto sheet = edit->styleSheet();
            const auto text = colors.color(QPalette::Text);
            colors.setColor(QPalette::Text, Qt::transparent);
            edit->setPalette(colors);
            edit->setStyleSheet(sheet + QStringLiteral("QLineEdit { color: transparent; }"));
            const auto blank = capture();
            edit->setStyleSheet(sheet);
            colors.setColor(QPalette::Text, text);
            edit->setPalette(colors);
            const auto ink = inkBounds(complete, blank, 0, complete.width());
            QVERIFY(!ink.isEmpty());
            const auto columnHasInk = [&](int x) {
                return !inkBounds(complete, blank, x, x + 1).isEmpty();
            };
            int hashRight = ink.left();
            while (hashRight + 1 < ink.right() && columnHasInk(hashRight + 1))
                ++hashRight;
            int codeLeft = hashRight + 1;
            while (codeLeft < ink.right() && !columnHasInk(codeLeft))
                ++codeLeft;
            const qreal dpr = complete.devicePixelRatio();
            const int gap = codeLeft - hashRight - 1;
            qInfo() << "POPUP_HEX_GAP" << size << code << gap << "DPR" << dpr
                    << edit->textMargins();
            if (qAbs(gap - 2 * dpr) > (qFuzzyCompare(dpr, 1.0) ? 0.0 : 1.0)) {
                QVERIFY(
                    complete.scaled(complete.size() * 4)
                        .save(artifacts.filePath(QStringLiteral("popup-hex-gap-diagnostic.png"))));
                QVERIFY(blank.save(artifacts.filePath(QStringLiteral("popup-hex-blank.png"))));
            }
            QVERIFY(qAbs(gap - 2 * dpr) <= (qFuzzyCompare(dpr, 1.0) ? 0.0 : 1.0));
            QLineEdit reference(popup);
            reference.setProperty("notexSettingsPreview", true);
            reference.setProperty("settingsOwnBorder", edit->property("settingsOwnBorder"));
            reference.setStyleSheet(edit->styleSheet());
            reference.setFont(edit->font());
            reference.setPalette(edit->palette());
            reference.setFrame(edit->hasFrame());
            reference.setReadOnly(true);
            reference.setFocusPolicy(Qt::NoFocus);
            reference.setGeometry(edit->geometry());
            reference.setText(QStringLiteral("#"));
            reference.show();
            const auto oldText = capture();
            reference.clear();
            const auto oldPlain = capture();
            reference.hide();
            const auto expectedHash = inkBounds(oldText, oldPlain, 0, oldText.width());
            const auto hash = inkBounds(complete, blank, ink.left(), hashRight + 1);
            QCOMPARE(hash.top(), expectedHash.top());
            QCOMPARE(hash.bottom(), expectedHash.bottom());
            edit->setFocus();
            QTest::keyClick(edit, Qt::Key_A, Qt::ControlModifier);
            QCOMPARE(edit->selectedText(), QLatin1String(code));
            QCOMPARE(capture().copy(hash), complete.copy(hash));
            QTest::keyClick(edit, Qt::Key_Home);
            QTest::keyClick(edit, Qt::Key_Backspace);
            QCOMPARE(edit->text(), QLatin1String(code));
            QTest::keyClick(edit, Qt::Key_A, Qt::ControlModifier);
            QTest::keyClick(edit, Qt::Key_Delete);
            QVERIFY(edit->text().isEmpty());
            QCOMPARE(capture().copy(hash), complete.copy(hash));
            QTest::keyClicks(edit, "  #12abEF  ");
            QCOMPARE(edit->text(), QStringLiteral("12abEF"));
            QTest::keyClick(edit, Qt::Key_Return);
            QCOMPARE(edit->text(), QStringLiteral("12ABEF"));
            QCOMPARE(settingsAppearanceColor(key), QColor("#8012ABEF"));
            hue->setFocus();
            QVERIFY(popup->grab().save(
                artifacts.filePath(QStringLiteral("popup-protected-hex-%1-%2.png")
                                       .arg(size)
                                       .arg(QLatin1String(code)))));
        }
    }
    QTest::keyClick(popup, Qt::Key_Escape);
}

void SettingsPageTests::colorButtonGapsAreIndependent() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    const auto key = QStringLiteral("Общие.contentBackground");
    const QColor background("#ddddcc");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.background"), background);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.hoverEnabled"), false);
    const QStringList gapKeys{
        QStringLiteral("Кнопки.swatchGap"), QStringLiteral("Кнопки.swatchDividerGap"),
        QStringLiteral("Кнопки.swatchTextGap"), QStringLiteral("Кнопки.swatchRightGap")};
    const QList<int> defaults{9, 8, 8, 10};
    for (int index = 0; index < gapKeys.size(); ++index)
        QCOMPARE(settingsAppearanceNumber(gapKeys[index]), defaults[index]);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* page = window.settingsPage();
    auto* button = themeParameter<QPushButton>(page, key);
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ОбщиеSection")));
    auto* edit = button->findChild<QLineEdit*>(QStringLiteral("settingsInlineColorHex"));
    QVERIFY(edit);
    const auto capture = [&] {
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto point = button->mapTo(&window, QPoint());
        auto image = frame.copy(qRound(point.x() * dpr), qRound(point.y() * dpr),
                                qRound(button->width() * dpr), qRound(button->height() * dpr));
        image.setDevicePixelRatio(dpr);
        return image;
    };
    const auto inkBounds = [](const QImage& image, const QImage& plain, int first, int end) {
        QRect bounds;
        for (int y = 0; y < image.height(); ++y)
            for (int x = first; x < end; ++x)
                if (image.pixel(x, y) != plain.pixel(x, y))
                    bounds |= QRect(x, y, 1, 1);
        return bounds;
    };
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (const int size : {14, 24}) {
        auto font = settingsAppearanceFont(QStringLiteral("Кнопки"));
        font.setPixelSize(size);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.font"), font);
        for (const auto* value : {"A1B2C3", "FFFFFF", "111111"}) {
            QList<int> expectedGaps{10, 10, 10, 10};
            if (QLatin1String(value) == QLatin1String("FFFFFF"))
                expectedGaps[size == 14 ? 0 : 2] = size == 14 ? 6 : 8;
            if (QLatin1String(value) == QLatin1String("111111"))
                expectedGaps[size == 14 ? 1 : 3] = size == 14 ? 14 : 16;
            for (int index = 0; index < gapKeys.size(); ++index)
                setSettingsAppearanceValue(*qApp, gapKeys[index], expectedGaps[index]);
            setSettingsAppearanceValue(*qApp, key, QColor(QLatin1Char('#') + QLatin1String(value)));
            QTRY_COMPARE(button->text(), QLatin1Char('#') + QLatin1String(value));
            QTRY_COMPARE(edit->font().pixelSize(), size);
            QTRY_COMPARE(button->width(), button->sizeHint().width());
            const auto complete = capture();
            const qreal dpr = complete.devicePixelRatio();
            edit->hide();
            const auto withoutText = capture();
            edit->show();
            const auto icon = button->icon();
            button->setIcon({});
            edit->hide();
            const auto dividerOnly = capture();
            button->setIcon(icon);
            edit->show();
            const int middle = complete.height() / 2;
            int lineLeft = -1, lineRight = -1;
            const int edge = qCeil(5 * dpr);
            for (int x = edge; x < dividerOnly.width() - edge; ++x) {
                if (dividerOnly.pixelColor(x, middle) != background) {
                    if (lineLeft < 0)
                        lineLeft = x;
                    lineRight = x;
                }
            }
            QVERIFY(lineLeft > 0);
            const auto swatch = inkBounds(withoutText, dividerOnly, 0, lineLeft);
            const auto text = inkBounds(complete, withoutText, lineRight + 1, complete.width());
            QVERIFY(!swatch.isEmpty() && !text.isEmpty());
            int hashRight = text.left();
            const auto columnHasInk = [&](int x) {
                return !inkBounds(complete, withoutText, x, x + 1).isEmpty();
            };
            while (hashRight + 1 < text.right() && columnHasInk(hashRight + 1))
                ++hashRight;
            int codeLeft = hashRight + 1;
            while (codeLeft < text.right() && !columnHasInk(codeLeft))
                ++codeLeft;
            const QList<int> gaps{swatch.left(), lineLeft - swatch.right() - 1,
                                  text.left() - lineRight - 1, complete.width() - text.right() - 1};
            for (int index = 0; index < gaps.size(); ++index)
                QVERIFY2(qAbs(gaps[index] - expectedGaps[index] * dpr) <= 1.0,
                         qPrintable(QStringLiteral("size=%1 code=%2 gaps=%3,%4,%5,%6 dpr=%7")
                                        .arg(size)
                                        .arg(QLatin1String(value))
                                        .arg(gaps[0])
                                        .arg(gaps[1])
                                        .arg(gaps[2])
                                        .arg(gaps[3])
                                        .arg(dpr)));
            const int prefixGap = codeLeft - hashRight - 1;
            qInfo() << "COLOR_BUTTON_GAPS" << size << value << gaps << "EXPECTED" << expectedGaps
                    << "HASH_GAP" << prefixGap << "DPR" << dpr;
            QVERIFY(qAbs(prefixGap - 2 * dpr) <= 1.0);
            QLineEdit reference(button);
            reference.setProperty("notexSettingsPreview", true);
            reference.setFont(edit->font());
            reference.setFrame(false);
            reference.setReadOnly(true);
            reference.setFocusPolicy(Qt::NoFocus);
            reference.setStyleSheet(edit->styleSheet() +
                                    QStringLiteral("QLineEdit { background: #ddddcc; }"));
            reference.setPalette(edit->palette());
            reference.setGeometry(edit->x(), edit->y(),
                                  edit->fontMetrics().horizontalAdvance(button->text()) + 20,
                                  button->height());
            // Обычный QLineEdit задаёт прежний размер и базовую линию префикса.
            // Соседний код исключён: его выносы могут заходить в ячейку решётки.
            reference.setText(QStringLiteral("#"));
            reference.show();
            const auto captureReference = [&] {
                const auto frame = window.grab().toImage();
                const auto point = reference.mapTo(&window, QPoint());
                return frame.copy(qRound(point.x() * dpr), qRound(point.y() * dpr),
                                  qRound(reference.width() * dpr),
                                  qRound(reference.height() * dpr));
            };
            const auto oldText = captureReference();
            reference.clear();
            const auto oldPlain = captureReference();
            const auto oldHash = inkBounds(
                oldText, oldPlain, 0,
                qFloor((edit->fontMetrics().horizontalAdvance(QStringLiteral("#")) + 2) * dpr));
            const auto hash = inkBounds(complete, withoutText, text.left(), hashRight + 1);
            if (hash.top() != oldHash.top() || hash.bottom() != oldHash.bottom()) {
                qInfo() << "HASH_BASELINE_DIAGNOSTIC" << hash << oldHash
                        << edit->fontMetrics().horizontalAdvance(QStringLiteral("#"))
                        << button->text();
                QVERIFY(oldText.save(
                    artifacts.filePath(QStringLiteral("hash-reference-diagnostic.png"))));
                QVERIFY(complete.save(
                    artifacts.filePath(QStringLiteral("hash-button-diagnostic.png"))));
                QVERIFY(
                    oldPlain.save(artifacts.filePath(QStringLiteral("hash-blank-diagnostic.png"))));
            }
            QCOMPARE(hash.top(), oldHash.top());
            QCOMPARE(hash.bottom(), oldHash.bottom());
            reference.hide();
            QTest::keyClick(button, Qt::Key_F2);
            QCOMPARE(edit->selectedText(), QLatin1String(value));
            const auto selected = capture();
            QVERIFY(selected.copy(hash) == complete.copy(hash));
            QTest::keyClick(edit, Qt::Key_Escape);
            QVERIFY(
                window.grab().save(artifacts.filePath(QStringLiteral("color-button-gaps-%1-%2.png")
                                                          .arg(size)
                                                          .arg(QLatin1String(value)))));
        }
    }
    const int before = button->width();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.swatchHexGap"), 5);
    QTRY_COMPARE(button->width(), before + 3);
    QTest::keyClick(button, Qt::Key_F2);
    QTRY_VERIFY(edit->hasFocus());
    QCOMPARE(edit->selectedText(), QStringLiteral("111111"));
    QVERIFY(!edit->selectedText().contains(QLatin1Char('#')));
    QTest::keyClick(edit, Qt::Key_Home);
    QTest::keyClick(edit, Qt::Key_Backspace);
    QCOMPARE(edit->text(), QStringLiteral("111111"));
    QTest::keyClick(edit, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(edit, Qt::Key_Delete);
    QVERIFY(edit->text().isEmpty());
    QTest::keyClicks(edit, "  #AABBCC  ");
    QCOMPARE(edit->text(), QStringLiteral("AABBCC"));
    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(settingsAppearanceColor(key), QColor("#AABBCC"));
    QCOMPARE(button->text(), QStringLiteral("#AABBCC"));
}

void SettingsPageTests::quickColorSurfacesAndDrag() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    const auto picker = QStringLiteral("Быстрый выбор цвета.");
    const QVariantMap expectedDefaults{{QStringLiteral("anchorGap"), 0},
                                       {QStringLiteral("borderEnabled"), false},
                                       {QStringLiteral("fieldBorderEnabled"), true},
                                       {QStringLiteral("fieldRadius"), 10},
                                       {QStringLiteral("markerSize"), 22},
                                       {QStringLiteral("padding"), 16},
                                       {QStringLiteral("shadowEnabled"), true},
                                       {QStringLiteral("shadowIntensity"), 6},
                                       {QStringLiteral("shadowWidth"), 6},
                                       {QStringLiteral("thumbSize"), 22},
                                       {QStringLiteral("trackInsetX"), 2},
                                       {QStringLiteral("trackShadowIntensity"), 7},
                                       {QStringLiteral("trackSpacing"), 16},
                                       {QStringLiteral("inputWidth"), 86},
                                       {QStringLiteral("buttonSpacing"), 16}};
    for (auto it = expectedDefaults.cbegin(); it != expectedDefaults.cend(); ++it)
        QCOMPARE(settingsAppearanceValue(*qApp, picker + it.key()), it.value());
    const auto key = QStringLiteral("Общие.contentBackground");
    const QColor fieldBorder("#dd0055"), inputBorder("#2288aa"), background("#ececec");
    setSettingsAppearanceValue(*qApp, key, QColor("#802255B0"));
    setSettingsAppearanceValue(*qApp, picker + "background", background);
    setSettingsAppearanceValue(*qApp, picker + "fieldBorderEnabled", true);
    setSettingsAppearanceValue(*qApp, picker + "fieldBorder", fieldBorder);
    setSettingsAppearanceValue(*qApp, picker + "fieldRadius", 10);
    setSettingsAppearanceValue(*qApp, picker + "fieldBorderWidth", 3);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.borderEnabled"), true);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.border"), inputBorder);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* page = window.settingsPage();
    auto* button = themeParameter<QPushButton>(page, key);
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ОбщиеSection")));
    QTRY_COMPARE(button->width(), button->sizeHint().width());
    QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, QPoint(15, button->height() / 2));
    auto* popup = QApplication::activePopupWidget();
    QVERIFY(popup);
    auto* surface = popup->findChild<QWidget*>(QStringLiteral("basicColorFieldSurface"));
    auto* track = popup->findChild<QWidget*>(QStringLiteral("basicColorHueSurface"));
    auto* field = popup->findChild<QWidget*>(QStringLiteral("basicColorField"));
    auto* hue = popup->findChild<QSlider*>(QStringLiteral("basicColorHue"));
    auto* hex = popup->findChild<QLineEdit*>(QStringLiteral("basicColorHex"));
    auto* advanced = popup->findChild<QPushButton*>(QStringLiteral("basicColorAdvancedButton"));
    QVERIFY(surface && track && field && hue && hex && advanced);
    QTRY_COMPARE(hex->width(), 86);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(popup->findChild<QSpinBox*>(QStringLiteral("basicColorChannel%1").arg(i))->width(),
                 86);
    const auto* values = popup->findChild<QFormLayout*>();
    QVERIFY(values);
    for (auto* input :
         {static_cast<QWidget*>(hex),
          static_cast<QWidget*>(popup->findChild<QSpinBox*>(QStringLiteral("basicColorChannel0"))),
          static_cast<QWidget*>(popup->findChild<QSpinBox*>(QStringLiteral("basicColorChannel1"))),
          static_cast<QWidget*>(
              popup->findChild<QSpinBox*>(QStringLiteral("basicColorChannel2")))}) {
        auto* label = values->labelForField(input);
        QVERIFY(label && label->geometry().right() < input->geometry().left());
    }
    QVERIFY(settingsAppearanceToggle(picker + "thumbOutlineEnabled"));
    QTRY_COMPARE(surface->y(), hex->y());
    QTRY_COMPARE(surface->x(), popup->width() - hex->geometry().right() - 1);
    QVERIFY(track->width() > surface->width());
    QVERIFY(track->y() > surface->geometry().bottom());
    QVERIFY(advanced->y() > track->geometry().bottom());
    const auto capture = [&] { return popup->grab().toImage(); };
    const auto pixel = [&](const QPoint& point) {
        const auto image = capture();
        const qreal dpr = image.devicePixelRatio();
        return image.pixelColor(qRound(point.x() * dpr), qRound(point.y() * dpr));
    };
    const auto borderGaps = [&] {
        const auto image = capture();
        const qreal dpr = image.devicePixelRatio();
        const int fieldY = qRound(surface->geometry().center().y() * dpr);
        const int inputY = qRound(hex->geometry().center().y() * dpr);
        int left = -1, right = -1, bodyLeft = -1, bodyRight = -1;
        for (int x = 0; x < image.width(); ++x) {
            if (bodyLeft < 0 && image.pixelColor(x, fieldY).alpha() == 255)
                bodyLeft = x;
            if (image.pixelColor(x, inputY).alpha() == 255)
                bodyRight = x;
            if (left < 0 && image.pixelColor(x, fieldY) == fieldBorder)
                left = x;
            if (image.pixelColor(x, inputY) == inputBorder)
                right = x;
        }
        return qMakePair(left - bodyLeft, bodyRight - right);
    };
    QTRY_COMPARE(borderGaps().first, qRound(16 * popup->devicePixelRatioF()));
    QCOMPARE(borderGaps().first, borderGaps().second);
    qInfo() << "COLOR_MENU_VISIBLE_GAPS" << borderGaps() << "DPR" << popup->devicePixelRatioF();
    const auto trackGaps = [&] {
        const auto image = capture();
        const qreal dpr = image.devicePixelRatio();
        const int x = qRound(track->x() * dpr);
        const int y = qRound(track->geometry().center().y() * dpr);
        const int end = qRound((track->geometry().right() + 1) * dpr);
        const auto fill = image.pixelColor(qRound((track->x() - 1) * dpr), y);
        int first = -1, last = -1;
        for (int at = x; at < end; ++at) {
            if (image.pixelColor(at, y) != fill) {
                if (first < 0)
                    first = at;
                last = at;
            }
        }
        return qMakePair(first, image.width() - last - 1);
    };
    QTRY_COMPARE(trackGaps().first, qRound(24 * popup->devicePixelRatioF()));
    const auto hueGaps = trackGaps();
    if ((hueGaps.first + hueGaps.second) % 2 == 0)
        QCOMPARE(hueGaps.first, hueGaps.second);
    else
        QCOMPARE(qAbs(hueGaps.first - hueGaps.second), 1);
    qInfo() << "COLOR_HUE_VISIBLE_GAPS" << trackGaps() << "DPR" << popup->devicePixelRatioF();
    const auto buttonGapPixels = [&] {
        const auto image = capture();
        const qreal dpr = image.devicePixelRatio();
        const int x = qRound(advanced->geometry().center().x() * dpr);
        const int trackTop = qRound(track->y() * dpr);
        const int trackBottom = qRound((track->y() + track->height()) * dpr);
        const int buttonTop = qRound(advanced->y() * dpr);
        const int buttonBottom = qRound((advanced->y() + advanced->height()) * dpr);
        int lastTrack = -1, firstButton = -1;
        for (int y = trackTop; y < trackBottom; ++y)
            if (image.pixelColor(x, y) != background)
                lastTrack = y;
        for (int y = buttonTop; y < buttonBottom; ++y) {
            if (image.pixelColor(x, y) != background) {
                firstButton = y;
                break;
            }
        }
        return firstButton >= 0 && lastTrack >= 0 ? firstButton - lastTrack - 1 : -1;
    };
    QTRY_COMPARE(buttonGapPixels(), qRound(16 * popup->devicePixelRatioF()));
    qInfo() << "COLOR_ADVANCED_BUTTON_GAP" << buttonGapPixels() << "DPR"
            << popup->devicePixelRatioF();
    setSettingsAppearanceValue(*qApp, picker + "buttonSpacing", 24);
    QTRY_COMPARE(buttonGapPixels(), qRound(24 * popup->devicePixelRatioF()));
    setSettingsAppearanceValue(*qApp, picker + "buttonSpacing", 16);
    QTRY_COMPARE(buttonGapPixels(), qRound(16 * popup->devicePixelRatioF()));
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(popup->grab().save(artifacts.filePath(QStringLiteral("quick-color-aligned.png"))));
    hue->setValue(700);
    const auto firstFrame = capture();
    hue->setValue(2700);
    const auto secondFrame = capture();
    const qreal frameDpr = firstFrame.devicePixelRatio();
    const int radius = qRound(10 * frameDpr);
    const QPoint corner(qRound(surface->x() * frameDpr), qRound(surface->y() * frameDpr));
    int edgeSamples = 0;
    for (int y = 0; y < radius; ++y) {
        for (int x = 0; x < radius; ++x) {
            const qreal distance = std::hypot(x + .5 - radius, y + .5 - radius);
            if (distance < radius - 1 || distance > radius + 1)
                continue;
            const QPoint at = corner + QPoint(x, y);
            QCOMPARE(firstFrame.pixel(at), secondFrame.pixel(at));
            ++edgeSamples;
        }
    }
    QVERIFY(edgeSamples > 6);
    qInfo() << "COLOR_FIELD_FRAME_STABLE_SAMPLES" << edgeSamples << "DPR" << frameDpr;
    const auto dragMove = [](QWidget* target, const QPoint& point) {
        QMouseEvent event(QEvent::MouseMove, point, target->mapToGlobal(point), Qt::NoButton,
                          Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(target, &event);
    };
    const auto insideField = [&](qreal x, qreal y) {
        return field->mapFrom(popup, surface->pos() + QPoint(qRound(x * surface->width()),
                                                             qRound(y * surface->height())));
    };
    const auto start = insideField(.3, .4), finish = insideField(.7, .65);
    QTest::mousePress(field, Qt::LeftButton, Qt::NoModifier, start);
    auto opaque = settingsAppearanceColor(key);
    opaque.setAlpha(255);
    QCOMPARE(pixel(field->mapTo(popup, start)).rgba(), opaque.rgba());
    const auto firstColor = opaque;
    dragMove(field, finish);
    opaque = settingsAppearanceColor(key);
    QCOMPARE(opaque.alpha(), 128);
    opaque.setAlpha(255);
    QVERIFY(opaque != firstColor);
    QCOMPARE(pixel(field->mapTo(popup, finish)).rgba(), opaque.rgba());
    QTest::mouseRelease(field, Qt::LeftButton, Qt::NoModifier, finish);
    setSettingsAppearanceValue(*qApp, picker + "markerUsesColor", false);
    const QColor fixedMarker("#102030");
    setSettingsAppearanceValue(*qApp, picker + "markerFill", fixedMarker);
    QTRY_COMPARE(pixel(field->mapTo(popup, finish)), fixedMarker);
    setSettingsAppearanceValue(*qApp, picker + "markerUsesColor", true);
    QTRY_COMPARE(pixel(field->mapTo(popup, finish)).rgba(), opaque.rgba());
    const auto onTrack = [&](qreal x) {
        return hue->mapFrom(popup,
                            track->pos() + QPoint(qRound(x * track->width()), track->height() / 2));
    };
    const auto hueStart = onTrack(.2), hueFinish = onTrack(.6);
    QTest::mousePress(hue, Qt::LeftButton, Qt::NoModifier, hueStart);
    QVERIFY(hue->isSliderDown());
    QCOMPARE(pixel(hue->mapTo(popup, hueStart)).rgba(),
             QColor::fromHsvF(hue->value() / 3600.0, 1, 1).rgba());
    dragMove(hue, hueFinish);
    QCOMPARE(pixel(hue->mapTo(popup, hueFinish)).rgba(),
             QColor::fromHsvF(hue->value() / 3600.0, 1, 1).rgba());
    QTest::mouseRelease(hue, Qt::LeftButton, Qt::NoModifier, hueFinish);
    QVERIFY(!hue->isSliderDown());
    const QColor outline("#f016af");
    setSettingsAppearanceValue(*qApp, picker + "thumbOutline", outline);
    setSettingsAppearanceValue(*qApp, picker + "thumbOutlineWidth", 2);
    const auto hasOutline = [&] {
        const auto frame = capture();
        const qreal dpr = frame.devicePixelRatio();
        const QPoint center = hue->mapTo(popup, hueFinish);
        const QRect region(qRound((center.x() - 11) * dpr), qRound((center.y() - 11) * dpr),
                           qRound(22 * dpr), qRound(22 * dpr));
        for (int y = region.top(); y <= region.bottom(); ++y)
            for (int x = region.left(); x <= region.right(); ++x)
                if (frame.pixelColor(x, y) == outline)
                    return true;
        return false;
    };
    QTRY_VERIFY(hasOutline());
    setSettingsAppearanceValue(*qApp, picker + "thumbOutlineEnabled", false);
    QTRY_VERIFY(!hasOutline());
    setSettingsAppearanceValue(*qApp, picker + "thumbOutlineEnabled", true);
    setSettingsAppearanceValue(*qApp, picker + "thumbUsesColor", false);
    const QColor fixedThumb("#552288");
    setSettingsAppearanceValue(*qApp, picker + "thumb", fixedThumb);
    QTRY_COMPARE(pixel(hue->mapTo(popup, hueFinish)), fixedThumb);
    setSettingsAppearanceValue(*qApp, picker + "thumbUsesColor", true);
    QTRY_VERIFY(pixel(hue->mapTo(popup, hueFinish)) != fixedThumb);
    setSettingsAppearanceValue(*qApp, picker + "labelSpacing", 24);
    setSettingsAppearanceValue(*qApp, picker + "inputWidth", 140);
    auto* form = popup->findChild<QFormLayout*>();
    QVERIFY(form);
    QTRY_COMPARE(form->horizontalSpacing(), 24);
    QTRY_COMPARE(hex->width(), 140);
    setSettingsAppearanceValue(*qApp, picker + "inputHeight", 40);
    QTRY_COMPARE(hex->height(), 40);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(
            popup->findChild<QSpinBox*>(QStringLiteral("basicColorChannel%1").arg(i))->height(),
            40);
    setSettingsAppearanceValue(*qApp, picker + "inputHeight", 0);
    QVERIFY(popup->grab().save(artifacts.filePath(QStringLiteral("quick-color-drag.png"))));
    const int originalWidth = popup->width();
    setSettingsAppearanceValue(*qApp, picker + "markerSize", 26);
    setSettingsAppearanceValue(*qApp, picker + "thumbSize", 28);
    setSettingsAppearanceValue(*qApp, picker + "markerShadowEnabled", true);
    setSettingsAppearanceValue(*qApp, picker + "thumbShadowEnabled", true);
    setSettingsAppearanceValue(*qApp, picker + "trackRadius", 2);
    setSettingsAppearanceValue(*qApp, picker + "trackBorderEnabled", true);
    setSettingsAppearanceValue(*qApp, picker + "trackBorder", QColor("#227799"));
    setSettingsAppearanceValue(*qApp, picker + "trackShadowEnabled", true);
    setSettingsAppearanceValue(*qApp, picker + "fieldShadowEnabled", true);
    setSettingsAppearanceValue(*qApp, picker + "shadowEnabled", true);
    QTRY_VERIFY(popup->width() > originalWidth);
    QTRY_COMPARE(popup->size(), popup->sizeHint());
    QTRY_COMPARE(surface->x(), popup->width() - hex->geometry().right() - 1);
    QCOMPARE(surface->y(), hex->y());
    const auto withShadow = capture();
    QCOMPARE(withShadow.pixelColor(0, 0).alpha(), 0);
    const qreal dpr = withShadow.devicePixelRatio();
    QVERIFY(withShadow.pixelColor(qRound(4 * dpr), withShadow.height() / 2).alpha() > 0);
    const int sampleY = qRound(surface->geometry().center().y() * dpr);
    const int distance = qRound(3 * dpr);
    const int leftX = qRound(surface->x() * dpr) - distance;
    const int rightX = qRound((surface->x() + surface->width()) * dpr) - 1 + distance;
    const auto leftShadow = withShadow.pixelColor(leftX, sampleY);
    const auto rightShadow = withShadow.pixelColor(rightX, sampleY);
    QVERIFY(leftShadow.lightness() < background.lightness());
    QCOMPARE(leftShadow, rightShadow);
    qInfo() << "COLOR_FIELD_SHADOW_SIDES" << leftShadow << rightShadow << "DPR" << dpr;
    QVERIFY(withShadow.save(artifacts.filePath(QStringLiteral("quick-color-shadows.png"))));
    auto largeFont = settingsAppearanceFont(QStringLiteral("Поля"));
    largeFont.setPixelSize(24);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.font"), largeFont);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.font"), largeFont);
    QTRY_COMPARE(hex->font().pixelSize(), 24);
    QTRY_VERIFY(advanced->height() >= advanced->sizeHint().height());
    QTRY_COMPARE(popup->size(), popup->sizeHint());
    QTRY_COMPARE(surface->y(), hex->y());
    QTRY_COMPARE(surface->x(), popup->width() - hex->geometry().right() - 1);
    QVERIFY(advanced->y() > track->geometry().bottom());
    QVERIFY(
        popup->grab().save(artifacts.filePath(QStringLiteral("quick-color-large-controls.png"))));
    QTest::keyClick(popup, Qt::Key_Escape);
    QTRY_VERIFY(!popup->isVisible());
}

void SettingsPageTests::searchResultsShareSurfaceAndWrap() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(880, 680);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    const auto prefix = QStringLiteral("Результаты поиска.");
    search->setText(QStringLiteral("Результаты поиска разделителей"));
    QVERIFY(results->count() >= 3);
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(results->viewport(), &leave);
    for (int i = 0; i < results->count(); ++i) {
        const auto text = results->item(i)->text();
        QVERIFY(!text.contains(QChar(0x2026)) && !text.contains(QStringLiteral("...")));
    }
    const auto capture = [&] { return window.grab().toImage(); };
    const auto frame = capture();
    const qreal dpr = frame.devicePixelRatio();
    const auto origin = results->viewport()->mapTo(&window, QPoint());
    const auto pixel = [dpr, origin](const QImage& image, int x, int y) {
        return image.pixelColor(qRound((origin.x() + x) * dpr), qRound((origin.y() + y) * dpr));
    };
    const auto first = results->visualItemRect(results->item(0));
    const auto second = results->visualItemRect(results->item(1));
    QCOMPARE(first.bottom() + 1, second.top());
    const QColor background("#fcfcfc");
    const QColor border("#e8e8e8");
    const QColor separator("#e8e8e8");
    QCOMPARE(pixel(frame, first.center().x(), first.top()), border);
    QCOMPARE(pixel(frame, first.left(), first.center().y()), border);
    QCOMPARE(pixel(frame, first.center().x(), first.bottom() - 2), background);
    const int ruleY = qRound((origin.y() + second.top()) * dpr) - 1;
    const int left = qRound((origin.x() + first.left()) * dpr);
    const int right = qRound((origin.x() + first.right() + 1) * dpr);
    int ruleLeft = left + qCeil(3 * dpr), ruleRight = right - qCeil(3 * dpr);
    while (ruleLeft < right && frame.pixelColor(ruleLeft, ruleY) != separator)
        ++ruleLeft;
    while (ruleRight > ruleLeft && frame.pixelColor(ruleRight - 1, ruleY) != separator)
        --ruleRight;
    QCOMPARE(ruleLeft, qRound((origin.x() + first.left() + 21) * dpr));
    QCOMPARE(ruleRight, qRound((origin.x() + first.right() + 1 - 21) * dpr));
    QCOMPARE(frame.pixelColor(ruleLeft - 1, ruleY), background);
    QCOMPARE(frame.pixelColor(ruleRight, ruleY), background);
    const int center = (ruleLeft + ruleRight) / 2;
    for (const auto& row : {first, second}) {
        const int y = qRound((origin.y() + row.bottom() + 1) * dpr);
        const int thickness = qRound(dpr);
        for (int offset = 1; offset <= thickness; ++offset)
            QCOMPARE(frame.pixelColor(center, y - offset), separator);
        QCOMPARE(frame.pixelColor(center, y - thickness - 1), background);
    }
    QVERIFY(pixel(frame, first.left(), first.top()) != border);
    const auto artifact = [&](const QString& name) {
        return QDir(notex::test::testArtifactDirectory())
            .filePath(QStringLiteral("search-results-%1-%2.png").arg(qRound(dpr * 100)).arg(name));
    };
    QVERIFY(frame.save(artifact(QStringLiteral("default"))));
    const QRect bounds(QPoint(left, qRound((origin.y() + first.top()) * dpr)),
                       QSize(right - left, qRound((origin.y() + second.bottom() + 1) * dpr) -
                                               qRound((origin.y() + first.top()) * dpr)));
    QVERIFY(frame.copy(bounds).scaled(bounds.size() * 3).save(artifact(QStringLiteral("zoom"))));
    qInfo() << "SEARCH_RESULTS DPR" << dpr << "separator insets in physical px" << ruleLeft - left
            << right - ruleRight;

    const QRect arrowArea(right - qRound(60 * dpr), qRound((origin.y() + first.top() + 12) * dpr),
                          qRound(57 * dpr), qRound((first.height() - 24) * dpr));
    const auto arrowBounds = [&](const QImage& image) {
        QRect ink;
        for (int y = arrowArea.top(); y <= arrowArea.bottom(); ++y)
            for (int x = arrowArea.left(); x <= arrowArea.right(); ++x)
                if (image.pixelColor(x, y) != background)
                    ink |= QRect(x, y, 1, 1);
        return ink;
    };
    const QRect arrow = arrowBounds(frame);
    QVERIFY(!arrow.isEmpty());
    QVERIFY(qAbs(right - arrow.right() - 1 - qRound(21 * dpr)) <= 1);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Заголовки карточек.arrow"), QColor(Qt::red));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Заголовки карточек.arrowSize"), 16);
    QCOMPARE(capture().copy(arrowArea), frame.copy(arrowArea));
    const QColor arrowColor("#0057ae");
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("arrow"), arrowColor);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("arrowInset"), 32);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("arrowOffsetY"), 5);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("arrowSize"), 14);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("arrowStroke"), 30);
    const auto customArrowFrame = capture();
    const QRect customArrow = arrowBounds(customArrowFrame);
    QVERIFY(qAbs(right - customArrow.right() - 1 - qRound(32 * dpr)) <= 1);
    QVERIFY(customArrow.height() > arrow.height());
    QVERIFY(qAbs(customArrow.center().y() - arrow.center().y() - qRound(5 * dpr)) <= 1);
    const auto hasColor = [](const QImage& image, const QRect& area, const QColor& color) {
        for (int y = area.top(); y <= area.bottom(); ++y)
            for (int x = area.left(); x <= area.right(); ++x)
                if (image.pixelColor(x, y) == color)
                    return true;
        return false;
    };
    QVERIFY(hasColor(customArrowFrame, customArrow, arrowColor));

    const int secondRuleY = qRound((origin.y() + second.bottom() + 1) * dpr) - 1;
    const int secondTop = ruleY + 1;
    const int secondBottom = secondRuleY + 1 - qRound(dpr);
    const auto checkHighlight = [&](const QImage& image, const QColor& fill, int x, int y,
                                    bool showRules) {
        QCOMPARE(image.pixelColor(center, ruleY), showRules ? separator : background);
        QCOMPARE(image.pixelColor(center, secondRuleY), showRules ? separator : background);
        const int inset = qRound(y * dpr);
        QCOMPARE(image.pixelColor(center, secondTop + inset - 1), background);
        QCOMPARE(image.pixelColor(center, secondTop + inset), fill);
        QCOMPARE(image.pixelColor(center, secondBottom - inset - 1), fill);
        QCOMPARE(image.pixelColor(center, secondBottom - inset), background);
        // Проверяем прямые стороны вдали от закруглений.
        const int middle = qRound((origin.y() + second.center().y()) * dpr);
        const int fillLeft = qRound((origin.x() + second.left() + x) * dpr);
        const int fillRight = qRound((origin.x() + second.right() + 1 - x) * dpr);
        QCOMPARE(image.pixelColor(fillLeft - 1, middle), background);
        QCOMPARE(image.pixelColor(fillLeft, middle), fill);
        QCOMPARE(image.pixelColor(fillRight - 1, middle), fill);
        QCOMPARE(image.pixelColor(fillRight, middle), background);
    };

    results->setCurrentRow(1);
    const auto selected = capture();
    const auto highlight = settingsAppearanceColor(prefix + QStringLiteral("selected"));
    checkHighlight(selected, highlight, 7, 6, true);
    QVERIFY(selected.save(artifact(QStringLiteral("selected"))));
    results->clearSelection();
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("highlightInsetX"), 11);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("highlightInsetY"), 8);
    const QColor pressedTitle("#ac005a"), pressedPath("#097842"), pressedArrow("#b05400");
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("selectedText"), pressedTitle);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("selectedPathText"), pressedPath);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("selectedArrow"), pressedArrow);
    const auto point = second.center();
    const int middleY = qRound((origin.y() + point.y()) * dpr);
    const int textLeft = left + qRound(15 * dpr);
    const int textWidth = right - textLeft - qRound(65 * dpr);
    const QRect titleArea(textLeft, secondTop, textWidth, middleY - secondTop);
    const QRect pathArea(textLeft, middleY, textWidth, secondBottom - middleY);
    const QRect secondArrowArea(right - qRound(60 * dpr), secondTop, qRound(58 * dpr),
                                secondBottom - secondTop);
    auto* viewport = results->viewport();
    QMouseEvent move(QEvent::MouseMove, point, viewport->mapToGlobal(point), Qt::NoButton,
                     Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(viewport, &move);
    const auto hovered = capture();
    checkHighlight(hovered, settingsAppearanceColor(prefix + QStringLiteral("hover")), 11, 8, true);
    QVERIFY(!hasColor(hovered, titleArea, pressedTitle));
    QVERIFY(!hasColor(hovered, pathArea, pressedPath));
    QVERIFY(hasColor(hovered, secondArrowArea, arrowColor));
    QVERIFY(hovered.save(artifact(QStringLiteral("hovered"))));
    const auto hideRules = prefix + QStringLiteral("separatorHideOnHighlight");
    setSettingsAppearanceValue(*qApp, hideRules, true);
    checkHighlight(capture(), settingsAppearanceColor(prefix + QStringLiteral("hover")), 11, 8,
                   false);
    QCOMPARE(results->visualItemRect(results->item(1)), second);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("hoverEnabled"), false);
    QCOMPARE(capture().pixelColor(center, ruleY), separator);
    QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, point);
    checkHighlight(capture(), highlight, 11, 8, false);
    setSettingsAppearanceValue(*qApp, hideRules, false);
    const auto pressed = capture();
    checkHighlight(pressed, highlight, 11, 8, true);
    QVERIFY(hasColor(pressed, titleArea, pressedTitle));
    QVERIFY(hasColor(pressed, pathArea, pressedPath));
    QVERIFY(hasColor(pressed, secondArrowArea, pressedArrow));
    QVERIFY(pressed.save(artifact(QStringLiteral("pressed"))));
    QCoreApplication::sendEvent(viewport, &leave);
    QCOMPARE(capture().pixelColor(center, ruleY), separator);
    QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(1, -5));

    results->setCurrentRow(1);
    const int cornerX = qRound((origin.x() + second.left() + 11) * dpr);
    const int cornerY = secondTop + qRound(8 * dpr);
    QCOMPARE(capture().pixelColor(cornerX, cornerY), background);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("highlightRadius"), 0);
    const auto squaredHighlight = capture();
    QCOMPARE(squaredHighlight.pixelColor(cornerX, cornerY), highlight);
    QCOMPARE(pixel(squaredHighlight, first.left(), first.top()),
             pixel(frame, first.left(), first.top()));
    results->clearSelection();

    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("separatorEnabled"), false);
    QTRY_COMPARE(pixel(capture(), first.center().x(), first.bottom()), background);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("borderEnabled"), false);
    QTRY_COMPARE(pixel(capture(), first.center().x(), first.top()), background);

    QFont font = settingsAppearanceFont(QStringLiteral("Результаты поиска"));
    font.setPixelSize(28);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("pathFont"), font);
    QTRY_VERIFY(results->visualItemRect(results->item(0)).height() > first.height() + 25);
    QCOMPARE(results->font().pixelSize(), 14);
    const int withLargePath = results->visualItemRect(results->item(0)).height();
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("font"), font);
    QTRY_VERIFY(results->visualItemRect(results->item(0)).height() > withLargePath);
    QVERIFY(capture().save(artifact(QStringLiteral("large-fonts"))));

    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("radius"), 34);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("highlightInsetX"), 0);
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("highlightInsetY"), 0);
    const QColor edgeHighlight("#d0e7ff");
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("selected"), edgeHighlight);
    const auto corner = results->visualItemRect(results->item(0)).topLeft();
    const auto roundedField = capture();
    results->setCurrentRow(0);
    const auto selectedEdge = capture();
    QCOMPARE(pixel(selectedEdge, corner.x() + 4, corner.y() + 4),
             pixel(roundedField, corner.x() + 4, corner.y() + 4));
    QCOMPARE(pixel(selectedEdge, corner.x() + 36, corner.y() + 4), edgeHighlight);
    QVERIFY(selectedEdge.save(artifact(QStringLiteral("independent-corners"))));
}

void SettingsPageTests::searchResultsReserveScrollBarSpace() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(880, 650);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    auto* viewport = results->viewport();
    auto* path = window.findChild<QWidget*>(QStringLiteral("settingsBreadcrumbs"));
    QVERIFY(path);
    const auto gaps = [&] {
        const auto end = viewport->mapTo(&window, QPoint(viewport->width(), viewport->height()));
        return QSize(window.width() - end.x(), window.height() - end.y());
    };
    const auto few = QStringLiteral("Форматирование Разрыв строки");
    constexpr int bottomGap = 14;
    constexpr int scrollBarGap = 10;
    for (const auto expected : {QSize(14, 14), QSize(23, 18)}) {
        setSettingsAppearanceValue(*qApp, QStringLiteral("Вертикальная прокрутка.extent"),
                                   expected.width());
        setSettingsAppearanceValue(*qApp, QStringLiteral("Горизонтальная прокрутка.extent"),
                                   expected.height());
        for (const bool overflowing : {false, true, false}) {
            search->setText(overflowing ? QStringLiteral("Толщина") : few);
            QTRY_COMPARE(results->verticalScrollBar()->isVisible(), overflowing);
            QVERIFY(!results->horizontalScrollBar()->isVisible());
            QTRY_COMPARE(gaps(), QSize(expected.width() + scrollBarGap, 0));
            QTRY_COMPARE(
                gaps(),
                QSize(window.width() - path->mapTo(&window, QPoint(path->width(), 0)).x(), 0));
            const auto row = results->visualItemRect(results->item(0));
            QCOMPARE(row.width(), viewport->width());
            const auto frame = window.grab().toImage();
            const qreal dpr = frame.devicePixelRatio();
            const auto point = viewport->mapTo(&window, QPoint(row.right() + 1, row.center().y()));
            const int x = qRound(point.x() * dpr);
            const int y = qRound(point.y() * dpr);
            const int viewportBottom = viewport->mapTo(&window, QPoint(0, viewport->height())).y();
            const int bottom = qRound(viewportBottom * dpr);
            QCOMPARE(frame.pixelColor(x - 1, y), QColor("#e8e8e8"));
            QVERIFY(frame.pixelColor(x, y) != QColor("#e8e8e8"));
            if (overflowing) {
                const int middle = x - qRound(60 * dpr);
                // В середине длинного списка содержимое доходит до нижнего края окна.
                QCOMPARE(frame.pixelColor(middle, bottom - 1), QColor("#fcfcfc"));
                QVERIFY(frame.save(QDir(notex::test::testArtifactDirectory())
                                       .filePath(QStringLiteral("search-scroll-gutters-%1-%2.png")
                                                     .arg(qRound(dpr * 100))
                                                     .arg(expected.width()))));
                results->scrollToBottom();
                QCoreApplication::processEvents();
                QCOMPARE(results->verticalScrollBar()->value(),
                         results->verticalScrollBar()->maximum());
                const auto endFrame = window.grab().toImage();
                const int fieldBottom = qRound((viewportBottom - bottomGap) * dpr);
                QCOMPARE(endFrame.pixelColor(middle, fieldBottom - 1), QColor("#e8e8e8"));
                const QColor page = appearanceColor(*qApp, AppearanceColorRole::SettingsBackground);
                for (int gapY = fieldBottom; gapY < bottom; ++gapY)
                    QCOMPARE(endFrame.pixelColor(middle, gapY), page);
                const QPoint gapPoint(viewport->width() / 2, viewport->height() - bottomGap / 2);
                QVERIFY(!results->indexAt(gapPoint).isValid());
                QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, gapPoint);
                QCOMPARE(search->text(), QStringLiteral("Толщина"));
                qInfo() << "SEARCH_RESULT_END_GAP DPR" << dpr << "physical px"
                        << bottom - fieldBottom;
                QVERIFY(endFrame.save(QDir(notex::test::testArtifactDirectory())
                                          .filePath(QStringLiteral("search-scroll-end-%1-%2.png")
                                                        .arg(qRound(dpr * 100))
                                                        .arg(expected.width()))));
            }
            qInfo() << "SEARCH_RESULT_GUTTERS DPR" << dpr << "overflow" << overflowing << "px"
                    << frame.width() - x << frame.height() - bottom;
        }
    }
}

void SettingsPageTests::emptySearchResultHasOwnAppearance() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(880, 630);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    const auto prefix = QStringLiteral("Результаты поиска.");
    const auto set = [&](const char* key, const QVariant& value) {
        setSettingsAppearanceValue(*qApp, prefix + QLatin1String(key), value);
    };
    const auto noMatches = QStringLiteral("не-существующий-параметр-987654");
    search->setText(noMatches);
    QCOMPARE(results->count(), 1);
    QCOMPARE(results->item(0)->text(),
             QStringLiteral("Ничего не найдено\nПопробуйте другое название параметра."));
    QVERIFY(!results->item(0)->flags().testFlag(Qt::ItemIsEnabled));
    auto* path = window.findChild<QWidget*>(QStringLiteral("settingsBreadcrumbs"));
    QVERIFY(path);
    QTRY_COMPARE(results->viewport()->width(), path->width());

    const qreal dpr = window.devicePixelRatioF();
    const auto px = [dpr](int value) { return qRound(value * dpr); };
    const auto bounds = [&] {
        const auto row = results->visualItemRect(results->item(0));
        const auto point = results->viewport()->mapTo(&window, row.topLeft());
        return QRect(
            px(point.x()), px(point.y()), px(point.x() + row.width()) - px(point.x()),
            px(point.y() + row.height() - results->horizontalScrollBar()->sizeHint().height()) -
                px(point.y()));
    };
    const auto capture = [&] { return window.grab().toImage(); };
    const QColor transparent(Qt::transparent);
    const auto inkBounds = [](const QImage& image, const QImage& blank, const QRect& area) {
        QRect ink;
        for (int y = area.top(); y <= area.bottom(); ++y)
            for (int x = area.left(); x <= area.right(); ++x)
                if (image.pixel(x, y) != blank.pixel(x, y))
                    ink |= QRect(x, y, 1, 1);
        return ink;
    };
    const auto artifact = [&](const QImage& image, const QRect& area, const QString& state) {
        return image.copy(area)
            .scaled(area.size() * 3)
            .save(QDir(notex::test::testArtifactDirectory())
                      .filePath(QStringLiteral("search-empty-%1-%2.png")
                                    .arg(qRound(dpr * 100))
                                    .arg(state)));
    };
    const auto plain = capture();
    const auto plainBounds = bounds();
    set("emptyText", transparent);
    const auto plainBlank = capture();
    QCOMPARE(bounds(), plainBounds);
    const QColor page = plainBlank.pixelColor(plainBounds.center().x(), plainBounds.bottom() + 1);
    for (int y = plainBounds.top(); y <= plainBounds.bottom(); ++y)
        for (int x = plainBounds.left(); x <= plainBounds.right(); ++x)
            QCOMPARE(plainBlank.pixelColor(x, y), page);
    const auto plainInk = inkBounds(plain, plainBlank, plainBounds);
    QVERIFY(!plainInk.isEmpty());
    QVERIFY(artifact(plain, plainBounds, QStringLiteral("plain")));

    const QColor fill("#e7edf5"), border("#696c7a"), text("#284b7d");
    set("emptyFrameEnabled", true);
    set("emptyBackground", fill);
    set("emptyBorder", border);
    set("emptyBorderWidth", 2);
    set("emptyRadius", 12);
    set("emptyPaddingX", 27);
    set("emptyPaddingY", 12);
    QFont font =
        settingsAppearanceValue(*qApp, prefix + QStringLiteral("emptyFont")).value<QFont>();
    font.setPixelSize(22);
    set("emptyFont", font);
    const auto framedBlank = capture();
    const auto frame = bounds();
    set("emptyText", text);
    const auto framed = capture();
    QCOMPARE(bounds(), frame);
    QCOMPARE(framed.pixelColor(frame.center().x(), frame.top()), border);
    QCOMPARE(framed.pixelColor(frame.left(), frame.center().y()), border);
    QCOMPARE(framed.pixelColor(frame.center()), fill);
    QVERIFY(framed.pixelColor(frame.topLeft()) != border);
    const auto ink = inkBounds(framed, framedBlank, frame);
    QVERIFY(ink.height() > plainInk.height());
    QVERIFY(ink.left() > plainInk.left() + px(5));
    const auto capital =
        inkBounds(framed, framedBlank, QRect(ink.left(), ink.top(), px(8), ink.height()));
    QVERIFY(!capital.isEmpty());
    const int upper = ink.top() - frame.top() - px(2);
    const int lower = frame.bottom() - capital.bottom() - px(2);
    QCOMPARE(qMin(upper, lower), px(12));
    QVERIFY(qAbs(upper - lower) <= (upper + lower) % 2);
    qInfo() << "SEARCH_EMPTY DPR" << dpr << "physical insets" << upper << lower;
    QVERIFY(artifact(framed, frame, QStringLiteral("framed")));

    search->setText(QStringLiteral("Форматирование Разрыв строки"));
    QCOMPARE(results->count(), 3);
    const auto regular = capture();
    const auto regularBounds = bounds();
    QCOMPARE(regular.pixelColor(regularBounds.center().x(), regularBounds.top()),
             QColor("#e8e8e8"));
    QCOMPARE(results->font().pixelSize(), 14);
    search->setText(noMatches);
    QCOMPARE(capture().copy(bounds()), framed.copy(frame));
}

void SettingsPageTests::searchResultTextUsesVisibleInsets() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(880, 630);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    search->setText(QStringLiteral("Форматирование Разрыв строки"));
    QCOMPARE(results->count(), 3);
    const auto prefix = QStringLiteral("Результаты поиска.");
    setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("hoverEnabled"), false);
    auto* item = results->item(1);
    const auto origin = results->viewport()->mapTo(&window, QPoint());
    const qreal dpr = window.devicePixelRatioF();
    const auto px = [dpr](int position) { return qRound(position * dpr); };
    const QColor background("#fcfcfc");
    const QColor separator("#e8e8e8");
    const QStringList samples{
        QStringLiteral("ЦВЕТ РАМКИ\nМЕНЮ НАСТРОЕК"),
        QStringLiteral("Шрифт пути к настройке\nВнешний вид → Меню настроек → Результаты поиска"),
        QStringLiteral("Шрифт заголовка результата\nПуть к настройке")};
    for (qsizetype sample = 0; sample < samples.size(); ++sample) {
        const bool enlarged = sample == 2;
        const int gap = enlarged ? 13 : 6;
        const int padding = enlarged ? 9 : 16;
        item->setText(samples[sample]);
        if (enlarged) {
            setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("textGap"), gap);
            setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("paddingY"), padding);
            QFont title = settingsAppearanceFont(QStringLiteral("Результаты поиска"));
            QFont path =
                settingsAppearanceValue(*qApp, prefix + QStringLiteral("pathFont")).value<QFont>();
            title.setPixelSize(24);
            path.setPixelSize(19);
            setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("font"), title);
            setSettingsAppearanceValue(*qApp, prefix + QStringLiteral("pathFont"), path);
        }
        QCoreApplication::processEvents();
        const auto row = results->visualItemRect(item);
        QVERIFY(results->viewport()->rect().contains(row));
        const auto frame = window.grab().toImage();
        const int top = px(origin.y() + row.top());
        const int bottom = px(origin.y() + row.bottom() + 1) - px(1);
        const int left = px(origin.x() + row.left() + 18);
        const int right = px(origin.x() + row.right() - 65);
        QCOMPARE(frame.pixelColor(left + px(4), top - 1), separator);
        QCOMPARE(frame.pixelColor(left + px(4), bottom), separator);

        // Любой пиксель, отличающийся от фона, учитывается вместе со сглаженным краем.
        QList<int> edges;
        bool previousInk = false;
        for (int y = top; y < bottom; ++y) {
            bool ink = false;
            for (int x = left; x < right; ++x)
                ink = ink || frame.pixelColor(x, y) != background;
            if (ink != previousInk)
                edges.append(y);
            previousInk = ink;
        }
        QCOMPARE(edges.size(), 4);
        const int upper = edges[0] - top;
        // Как на образце: измеряем нижнюю границу по прямому краю первой
        // заглавной буквы пути. Хвосты букв дальше по строке в этот замер не входят.
        int pathBottom = edges[2];
        for (int y = edges[2]; y < edges[3]; ++y)
            for (int x = left; x < left + px(9); ++x)
                if (frame.pixelColor(x, y) != background)
                    pathBottom = y + 1;
        QVERIFY(pathBottom > edges[2]);
        const int lower = bottom - pathBottom;
        qInfo() << "SEARCH_RESULT_TEXT DPR" << dpr << "sample" << sample << "physical insets"
                << upper << lower << "gap" << edges[2] - edges[1];
        QCOMPARE(edges[2] - edges[1], px(gap));
        QVERIFY2(qAbs(upper - lower) <= (upper + lower) % 2,
                 qPrintable(QStringLiteral("%1 / %2").arg(upper).arg(lower)));
        QCOMPARE(qMin(upper, lower), px(padding));

        results->setCurrentRow(1);
        const auto selected = window.grab().toImage();
        const auto fill = settingsAppearanceColor(prefix + QStringLiteral("selected"));
        int fillTop = top, fillBottom = bottom;
        while (fillTop < bottom && selected.pixelColor(right, fillTop) != fill)
            ++fillTop;
        while (fillBottom > fillTop && selected.pixelColor(right, fillBottom - 1) != fill)
            --fillBottom;
        qInfo() << "SEARCH_RESULT_HIGHLIGHT DPR" << dpr << "sample" << sample << "outer insets"
                << fillTop - top << bottom - fillBottom;
        QCOMPARE(fillTop - top, px(6));
        QCOMPARE(bottom - fillBottom, px(6));

        // Те же края букв на выделенном результате. Берём верх всей строки
        // и нижнюю границу первой заглавной буквы пути, как в замере без выделения.
        int selectedTextTop = fillBottom, selectedPathBottom = fillTop;
        for (int y = fillTop; y < fillBottom; ++y) {
            for (int x = left; x < right; ++x)
                if (selected.pixelColor(x, y) != fill)
                    selectedTextTop = qMin(selectedTextTop, y);
            for (int x = left; x < left + px(9); ++x)
                if (selected.pixelColor(x, y) != fill)
                    selectedPathBottom = y + 1;
        }
        QCOMPARE(selectedTextTop, edges[0]);
        QCOMPARE(selectedPathBottom, pathBottom);
        qInfo() << "SEARCH_RESULT_HIGHLIGHT inner insets" << selectedTextTop - fillTop
                << fillBottom - selectedPathBottom;

        const auto detail = selected.copy(left - px(10), top - px(1), right - left + px(20),
                                          bottom - top + 2 * px(1));
        QVERIFY(detail.scaled(detail.size() * 3)
                    .save(QDir(notex::test::testArtifactDirectory())
                              .filePath(QStringLiteral("search-result-highlight-text-%1-%2.png")
                                            .arg(qRound(dpr * 100))
                                            .arg(sample))));
        results->clearSelection();
    }
}

void SettingsPageTests::embeddedEditorsApplyImmediately() {
    MainWindow window;
    auto* document = window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    QColor selected;
    page->editColor(QStringLiteral("Цвет"), Qt::black,
                    [&selected](const QColor& color) { selected = color; });
    auto* color = page->findChild<SettingsColorEditor*>();
    QVERIFY(color && !color->isWindow());
    QVERIFY(!page->findChild<QPushButton*>(QStringLiteral("settingsDetailBackButton")));
    auto* hex = color->findChild<QLineEdit*>(QStringLiteral("colorHexEdit"));
    hex->setText(QStringLiteral("#804488AA"));
    QTest::keyClick(hex, Qt::Key_Return);
    QCOMPARE(selected, QColor(QStringLiteral("#804488AA")));
    page->findChild<QPushButton*>(QStringLiteral("settingsBreadcrumb_0"))->click();
    QVERIFY(!color->isVisible());
    window.findChild<QAction*>(QStringLiteral("fontAction"))->trigger();
    auto* font = page->findChild<LogicalPixelFontEditor*>();
    QVERIFY(font && !font->isWindow());
    QVERIFY(!page->findChild<QPushButton*>(QStringLiteral("settingsDetailBackButton")));
    font->findChild<QSpinBox*>(QStringLiteral("fontPixelSizeSpinBox"))->setValue(21);
    QCOMPARE(document->editor()->font().pixelSize(), 21);
    QVERIFY(document->editor()->toPlainText().isEmpty());
}
void SettingsPageTests::groupsAndFocusedControlsHaveNoFrames() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    setAnimationsEnabled(*qApp, false);
    for (const auto& parameter : settingsAppearanceParameters()) {
        QVERIFY(parameter.key != QStringLiteral("Поиск.focusBorderEnabled"));
        if (parameter.key.endsWith(QStringLiteral(".focus")))
            QVERIFY(parameter.group == QStringLiteral("Заголовки карточек") ||
                    parameter.group == QStringLiteral("Свитчи"));
        if (parameter.group == QStringLiteral("Контейнеры образцов"))
            QVERIFY(parameter.kind == SettingsAppearanceKind::Font ||
                    parameter.key.endsWith(QStringLiteral(".background")) ||
                    parameter.key.endsWith(QStringLiteral(".text")) ||
                    parameter.key.endsWith(QStringLiteral(".paddingX")) ||
                    parameter.key.endsWith(QStringLiteral(".paddingY")) ||
                    parameter.key.endsWith(QStringLiteral(".minimumHeight")));
    }
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1120, 900);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    auto* menu =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    addAppearanceFixtures(page);
    page->openSection(menu);
    QTest::mouseMove(window.windowHandle(), QPoint(2, 2));
    QCoreApplication::processEvents();
    const auto capture = [&window](QWidget* widget) {
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto point = widget->mapTo(&window, QPoint());
        return frame.copy(qRound(point.x() * dpr), qRound(point.y() * dpr),
                          qRound(widget->width() * dpr), qRound(widget->height() * dpr));
    };
    int groupsChecked = 0;
    const auto verifyGroups = [&] {
        QCoreApplication::processEvents();
        for (auto* widget : page->findChildren<QWidget*>()) {
            if ((!qobject_cast<QGroupBox*>(widget) &&
                 !widget->property("settingsPreviewContainer").toBool()) ||
                !widget->isVisibleTo(page))
                continue;
            QVERIFY2(widget->styleSheet().contains(QStringLiteral("border: none")),
                     qPrintable(widget->objectName()));
            QVERIFY(!widget->graphicsEffect());
            const auto frame = capture(widget);
            const QColor removedBorder("#dcd5e7");
            int borderPixels = 0;
            for (int x = frame.width() / 3; x < frame.width() * 2 / 3; ++x)
                borderPixels += frame.pixelColor(x, frame.height() - 1) == removedBorder;
            for (int y = frame.height() / 3; y < frame.height() * 2 / 3; ++y)
                borderPixels += frame.pixelColor(frame.width() - 1, y) == removedBorder;
            QCOMPARE(borderPixels, 0);
            ++groupsChecked;
        }
    };
    verifyGroups();
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-unframed-sample.png"))));
    // Сравниваем края реальных контролов: курсор ввода и выбранные индикаторы
    // могут меняться внутри, но фокус не должен менять рамку.
    const auto edgePixels = [&](QWidget* widget) {
        const auto frame = capture(widget);
        QList<QRgb> pixels;
        for (int x = frame.width() / 3; x < frame.width() * 2 / 3; ++x)
            for (int y : {0, 1, frame.height() - 2, frame.height() - 1})
                pixels.append(frame.pixel(x, y));
        for (int y = frame.height() / 3; y < frame.height() * 2 / 3; ++y)
            for (int x : {0, 1, frame.width() - 2, frame.width() - 1})
                pixels.append(frame.pixel(x, y));
        return pixels;
    };
    for (const auto* name :
         {"settingsThemeSampleButton", "settingsThemeSampleCheck", "settingsThemeSampleRadio",
          "settingsThemeSampleField", "settingsThemeSampleCombo"}) {
        auto* widget = page->findChild<QWidget*>(QString::fromLatin1(name));
        QVERIFY(widget && widget->isVisible());
        widget->clearFocus();
        QCoreApplication::processEvents();
        const auto idle = edgePixels(widget);
        widget->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(widget->hasFocus());
        QCOMPARE(edgePixels(widget), idle);
    }
    auto* fields = page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ПоляSection"));
    page->openSection(fields);
    auto* reset = page->findChild<QPushButton*>(QStringLiteral("settingsThemeReset_Поля"));
    reset->clearFocus();
    QCoreApplication::processEvents();
    const auto idle = edgePixels(reset);
    reset->setFocus(Qt::TabFocusReason);
    QTRY_VERIFY(reset->hasFocus());
    QCOMPARE(edgePixels(reset), idle);
    QSignalSpy clicked(reset, &QPushButton::clicked);
    QTest::keyClick(reset, Qt::Key_Space);
    QCOMPARE(clicked.count(), 1);
    QVERIFY(window.grab().save(
        QDir(notex::test::testArtifactDirectory())
            .filePath(QStringLiteral("settings-reset-without-focus-frame.png"))));
    for (auto* section : page->findChildren<SettingsSection*>()) {
        page->openSection(section);
        verifyGroups();
        for (auto* tabs : section->content()->findChildren<QTabWidget*>())
            for (int index = 0; index < tabs->count(); ++index) {
                tabs->setCurrentIndex(index);
                verifyGroups();
            }
    }
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    for (int row : {2, 3}) {
        categories->setCurrentRow(kAppearanceRow + row);
        verifyGroups();
    }
    page->editColor(QStringLiteral("Цвет"), Qt::black, [](const QColor&) {});
    verifyGroups();
    page->editFont(QStringLiteral("Шрифт"), QApplication::font(), Qt::black,
                   [](const QFont&, const QColor&) {});
    verifyGroups();
    QVERIFY(groupsChecked >= 4);
    qInfo() << "UNFRAMED_GROUPS" << groupsChecked << "DPR" << window.devicePixelRatioF();
}
void SettingsPageTests::sharedSettingsAndDocumentCommands() {
    const auto original = documentSettings(*qApp);
    const auto restore = qScopeGuard([original] { setDocumentSettings(*qApp, original); });
    MainWindow first, second;
    first.addUntitledDocument();
    second.addUntitledDocument();
    first.show();
    first.showSettingsPage();
    first.findChild<QCheckBox*>(QStringLiteral("smartCopyCheckBox"))
        ->setChecked(!original.smartCopy);
    notex::test::prepareSettingsControls(second.settingsPage());
    QCOMPARE(second.findChild<QCheckBox*>(QStringLiteral("smartCopyCheckBox"))->isChecked(),
             !original.smartCopy);
    first.findChild<QAction*>(QStringLiteral("wordWrapAction"))->setChecked(true);
    QVERIFY(!second.findChild<QAction*>(QStringLiteral("wordWrapAction"))->isChecked());
    QSignalSpy save(&first, &MainWindow::saveRequested);
    first.findChild<QAction*>(QStringLiteral("saveAction"))->trigger();
    QCOMPARE(save.size(), 1);
    QVERIFY(!first.isSettingsPageOpen());
    first.showSettingsPage();
    first.findChild<QAction*>(QStringLiteral("findAction"))->trigger();
    QVERIFY(!first.isSettingsPageOpen());
    first.showSettingsPage();
    first.addDocument(QStringLiteral("external"), QStringLiteral("file"), {},
                      notex::core::TextEncoding::Utf8, notex::core::LineEnding::Lf);
    QVERIFY(!first.isSettingsPageOpen());
    QCOMPARE(first.documentText(), QStringLiteral("external"));
}
void SettingsPageTests::reportIsEmbedded() {
    const char* property = "notexSettingsChangesAdditionalInstruction";
    const auto original = qApp->property(property);
    const auto restore = qScopeGuard([=] { qApp->setProperty(property, original); });
    MainWindow window;
    window.addUntitledDocument();
    window.findChild<QAction*>(QStringLiteral("wordWrapAction"))->setChecked(true);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    page->showChanges();
    auto* report = page->findChild<QTextEdit*>(QStringLiteral("settingsChangesText"));
    QVERIFY(report && report->isReadOnly());
    QCOMPARE(page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"))->currentRow(),
             kAppearanceRow + 5);
    QVERIFY(report->isVisible());
    QVERIFY(!page->findChild<QPushButton*>(QStringLiteral("settingsChangesButton")));
    auto* instruction =
        page->findChild<QCheckBox*>(QStringLiteral("settingsChangesAdditionalInstructionCheckBox"));
    QVERIFY(instruction && instruction->isChecked());
    QCOMPARE(instruction->text(), QStringLiteral("Добавить инструкцию для переноса настроек"));
    const auto jsonStart = report->toPlainText().indexOf(QLatin1Char('{'));
    QVERIFY(jsonStart > 0);
    const QString prefix = report->toPlainText().left(jsonStart);
    QVERIFY(prefix.contains(QStringLiteral("сначала уточни нужное значение этого параметра")));
    MainWindow mirror;
    mirror.show();
    mirror.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&mirror));
    mirror.settingsPage()->showChanges();
    auto* other = mirror.findChild<QCheckBox*>(
        QStringLiteral("settingsChangesAdditionalInstructionCheckBox"));
    QVERIFY(other);
    window.activateWindow();
    QTRY_VERIFY(window.isActiveWindow());
    for (const bool enabled : {true, false, true}) {
        instruction->setChecked(enabled);
        QTRY_COMPARE(other->isChecked(), enabled);
        QTRY_COMPARE(report->toPlainText().startsWith(prefix), enabled);
        const QString json =
            enabled ? report->toPlainText().mid(prefix.size()) : report->toPlainText();
        QCOMPARE(QJsonDocument::fromJson(json.toUtf8()).object(), settingsChanges(*qApp));
        // Даём Windows обработать обычный щелчок и обмен данными с буфером.
        QVERIFY(notex::test::waitForClipboardIdle());
        QTest::mouseClick(
            page->findChild<QPushButton*>(QStringLiteral("settingsChangesCopyButton")),
            Qt::LeftButton, Qt::NoModifier, QPoint(), 100);
        QCoreApplication::processEvents();
        QCOMPARE(QApplication::clipboard()->text(), report->toPlainText());
        QVERIFY(page->findChild<QLabel*>(QStringLiteral("settingsChangesCopied"))->isVisible());
    }
    instruction->setChecked(false);
    window.returnToEditor();
    window.showSettingsPage();
    page = window.settingsPage();
    page->showChanges();
    QVERIFY(
        !page->findChild<QCheckBox*>(QStringLiteral("settingsChangesAdditionalInstructionCheckBox"))
             ->isChecked());
}
void SettingsPageTests::realWindowGeometryAndScreenshots() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1000, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    auto* pages = page->findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    const QDir directory(notex::test::testArtifactDirectory());
    for (int row = 0; row < categories->count(); ++row) {
        categories->setCurrentRow(row);
        QCoreApplication::processEvents();
        QVERIFY(categories->mapTo(page, categories->rect().topRight()).x() <
                pages->mapTo(page, QPoint()).x());
        QVERIFY(window.grab().save(
            directory.filePath(QStringLiteral("settings-page-%1.png").arg(row))));
    }
    QFont large = page->font();
    large.setPixelSize(24);
    page->setFont(large);
    window.resize(860, 650);
    QCoreApplication::processEvents();
    for (int row = 0; row < categories->count(); ++row) {
        categories->scrollToItem(categories->item(row));
        QVERIFY(categories->viewport()->rect().contains(
            categories->visualItemRect(categories->item(row))));
    }
    QVERIFY(window.grab().save(directory.filePath(QStringLiteral("settings-page-large.png"))));
    qInfo() << "SETTINGS_PAGE_GEOMETRY DPR" << page->devicePixelRatioF() << "sidebar"
            << categories->width() << "right" << pages->width();
}
void SettingsPageTests::editorScrollSurvivesSettingsAndResize() {
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    QString text;
    for (int i = 0; i < 400; ++i)
        text += QStringLiteral("%1 ").arg(i) + QString(180, QLatin1Char('x')) + QLatin1Char('\n');
    editor->setPlainText(text);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    editor->verticalScrollBar()->setValue(1200);
    editor->horizontalScrollBar()->setValue(150);
    const QPoint scroll(editor->horizontalScrollBar()->value(),
                        editor->verticalScrollBar()->value());
    const auto cursor = editor->textCursor();
    window.showSettingsPage();
    window.resize(920, 660);
    window.returnToEditor();
    QTest::qWait(100);
    QCOMPARE(editor->verticalScrollBar()->value(), scroll.y());
    QCOMPARE(editor->horizontalScrollBar()->value(), scroll.x());
    QCOMPARE(editor->textCursor().position(), cursor.position());
    QCOMPARE(editor->toPlainText(), text);
}
void SettingsPageTests::sectionHeadingUsesOpticalCenter() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    setAnimationsEnabled(*qApp, false);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Заголовки карточек.hoverEnabled"), false);
    for (const auto* state : {"background", "focus", "disabled"})
        setSettingsAppearanceValue(*qApp,
                                   QStringLiteral("Заголовки карточек.") + QLatin1String(state),
                                   QColor(Qt::transparent));
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* categories = window.findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    categories->setCurrentRow(categories->count() - 1);
    auto* button = window.findChild<QPushButton*>(QStringLiteral("settingsFontsButton"));
    auto* section = qobject_cast<SettingsSection*>(button->parentWidget());
    QVERIFY(section);
    button->setFixedHeight(68);
    window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"))->setFocus();
    button->setText(QStringLiteral("H"));
    section->setDescription(QStringLiteral("H"));
    const auto capture = [&window, button] {
        QTest::qWait(40);
        const QImage frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QPoint position = button->mapTo(&window, QPoint());
        const QPoint first(qRound(position.x() * dpr), qRound(position.y() * dpr));
        const QPoint end(qRound((position.x() + button->width()) * dpr),
                         qRound((position.y() + button->height()) * dpr));
        return frame.copy(QRect(first, QSize(end.x() - first.x(), end.y() - first.y())));
    };
    const QString titleColorKey = QStringLiteral("Заголовки карточек.text");
    const QString descriptionColorKey = QStringLiteral("Карточки.descriptionText");
    const QColor titleColor = settingsAppearanceColor(titleColorKey);
    const QColor descriptionColor = settingsAppearanceColor(descriptionColorKey);
    // У границы карточки сравнение может захватить рамку соседней строки.
    const int frameInset = qCeil(8 * button->devicePixelRatioF());
    QImage ink, empty;
    QRect bounds;
    for (int attempt = 0; attempt < 4; ++attempt) {
        ink = capture();
        // Сохраняем раскладку карточки при захвате фона без текста.
        setSettingsAppearanceValue(*qApp, titleColorKey, QColor(Qt::transparent));
        setSettingsAppearanceValue(*qApp, descriptionColorKey, QColor(Qt::transparent));
        empty = capture();
        setSettingsAppearanceValue(*qApp, titleColorKey, titleColor);
        setSettingsAppearanceValue(*qApp, descriptionColorKey, descriptionColor);
        bounds = {};
        QCOMPARE(ink.size(), empty.size());
        for (int y = frameInset; y < ink.height() - frameInset; ++y)
            for (int x = frameInset; x < ink.width() / 2; ++x)
                if (ink.pixel(x, y) != empty.pixel(x, y))
                    bounds |= QRect(x, y, 1, 1);
        QVERIFY(!bounds.isEmpty());
        QVERIFY(bounds.width() < ink.width() / 4);
        QVERIFY(bounds.height() < ink.height() / 2);
        if ((ink.height() - bounds.height()) % 2 == 0)
            break;
        button->setFixedHeight(button->height() + 1);
    }
    const int allowance = (ink.height() - bounds.height()) % 2;
    qInfo() << "SETTINGS_HEADING_INK" << bounds.top() << "bottom"
            << ink.height() - bounds.bottom() - 1 << "physical px DPR"
            << window.devicePixelRatioF();
    QVERIFY(qAbs(bounds.top() - (ink.height() - bounds.bottom() - 1)) <= allowance);
    const auto gapInPrefix = [&](const QImage& sample) {
        const auto hasInk = [&](int y) {
            // Сравниваем две буквы H в тех же столбцах. Буква «р» справа
            // меняет нижнюю границу заголовка, но не зазор между H.
            for (int x = bounds.left(); x <= bounds.center().x(); ++x)
                if (sample.pixel(x, y) != empty.pixel(x, y))
                    return true;
            return false;
        };
        const int end = sample.height() - frameInset;
        int first = frameInset;
        while (first < end && !hasInk(first))
            ++first;
        while (first < end && hasInk(first))
            ++first;
        int second = first;
        while (second < end && !hasInk(second))
            ++second;
        return second < end ? second - first : -1;
    };
    QCOMPARE(gapInPrefix(ink), qRound(11 * ink.devicePixelRatio()));
    button->setText(QStringLiteral("Hр"));
    QCOMPARE(gapInPrefix(capture()), gapInPrefix(ink));
    button->setText(QStringLiteral("H"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Заголовки карточек.arrow"),
                               QColor(Qt::transparent));
    const auto withoutArrow = capture();
    QRect arrow;
    for (int y = frameInset; y < ink.height() - frameInset; ++y)
        for (int x = ink.width() / 2; x < ink.width() - frameInset; ++x)
            if (ink.pixel(x, y) != withoutArrow.pixel(x, y))
                arrow |= QRect(x, y, 1, 1);
    QVERIFY(!arrow.isEmpty());
    QVERIFY(qAbs(arrow.top() - (ink.height() - arrow.bottom() - 1)) <= 1);
    QVERIFY(ink.save(QDir(notex::test::testArtifactDirectory())
                         .filePath(QStringLiteral("settings-heading-ink.png"))));
}
void SettingsPageTests::settingsAreaBackgroundsAreIndependent() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    setAnimationsEnabled(*qApp, false);
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    auto* stack = page->findChild<QStackedWidget*>(QStringLiteral("settingsRightStack"));
    const QColor pageColor("#dbcde1"), navigation("#a3dfdf"), content("#c51212");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.pageBackground"), pageColor);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.navigationBackground"), navigation);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.contentBackground"), content);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.scrollBarGap"), 6);
    const auto verify = [&](const QString& name, const QColor& expectedNavigation,
                            const QColor& expectedContent) {
        QTest::qWait(60);
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto pixel = [&](QWidget* widget, const QPoint& point) {
            const auto position = widget->mapTo(&window, point);
            return frame.pixelColor(qRound(position.x() * dpr), qRound(position.y() * dpr));
        };
        QCOMPARE(pixel(page, QPoint(2, page->height() - 4)), pageColor);
        QCOMPARE(pixel(categories->viewport(), QPoint(4, categories->viewport()->height() - 4)),
                 expectedNavigation);
        // Правая полоса отступа свободна от карточек и находится перед прокруткой.
        const int contentX =
            stack->width() -
            settingsAppearanceNumber(QStringLiteral("Вертикальная прокрутка.extent")) - 3;
        QCOMPARE(pixel(stack, QPoint(contentX, stack->height() - 3)), expectedContent);
        QVERIFY(frame.save(QDir(notex::test::testArtifactDirectory()).filePath(name + ".png")));
        qInfo() << "SETTINGS_AREA_BACKGROUNDS" << name << expectedNavigation << expectedContent
                << "DPR" << dpr;
    };
    verify(QStringLiteral("settings-area-backgrounds-category"), navigation, content);
    auto* menu =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    page->openSection(menu);
    verify(QStringLiteral("settings-area-backgrounds-section"), navigation, content);
    const auto verifyEditor = [&](QWidget* editor, const QString& name) {
        QVERIFY(editor);
        QTest::qWait(40);
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto point = editor->mapTo(&window, QPoint(2, 2));
        QCOMPARE(frame.pixelColor(qRound(point.x() * dpr), qRound(point.y() * dpr)), content);
        QVERIFY(frame.save(QDir(notex::test::testArtifactDirectory()).filePath(name + ".png")));
    };
    page->editColor(QStringLiteral("Фон навигации"), navigation, [](const QColor&) {});
    verifyEditor(page->findChild<SettingsColorEditor*>(),
                 QStringLiteral("settings-area-backgrounds-color-editor"));
    page->editFont(QStringLiteral("Шрифт"), settingsAppearanceFont(QStringLiteral("Заголовок")),
                   Qt::black, [](const QFont&, const QColor&) {});
    verifyEditor(page->findChild<LogicalPixelFontEditor*>(),
                 QStringLiteral("settings-area-backgrounds-font-editor"));
    page->openSection(menu);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.navigationBackground"),
                               QColor("#00a3dfdf"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.contentBackground"),
                               QColor("#00c51212"));
    verify(QStringLiteral("settings-area-backgrounds-transparent"), pageColor, pageColor);
}

void SettingsPageTests::titleHeaderAndColors() {
    const auto pageRole = AppearanceColorRole::SettingsBackground;
    const auto headerRole = AppearanceColorRole::SettingsTitleBarBackground;
    const QColor originalPage = appearanceColor(*qApp, pageRole);
    const QColor originalHeader = appearanceColor(*qApp, headerRole);
    const QFont originalFont = QApplication::font();
    const auto restore = qScopeGuard([=] {
        QApplication::setFont(originalFont);
        setAppearanceColor(*qApp, pageRole, originalPage);
        setAppearanceColor(*qApp, headerRole, originalHeader);
    });
    MainWindow window, mirror;
    window.addUntitledDocument();
    window.resize(1000, 700);
    auto* titleBar = window.findChild<TitleBar*>();
    auto colors = titleBar->colorScheme();
    colors.panelBackground = QColor("#d5ddeb");
    titleBar->setColorScheme(colors);
    const auto editorBackground = appearanceColor(*qApp, AppearanceColorRole::EditorBackground);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    auto* back = window.findChild<QPushButton*>(QStringLiteral("settingsBackButton"));
    auto* title = window.findChild<QLabel*>(QStringLiteral("settingsHeading"));
    auto* search = titleBar->settingsSearchEdit();
    QVERIFY(titleBar->isAncestorOf(back) && titleBar->isAncestorOf(title) &&
            titleBar->isAncestorOf(search));
    QVERIFY(back->text().isEmpty());
    QCOMPARE(back->mapTo(titleBar, QPoint()), QPoint());
    QVERIFY(title->mapTo(titleBar, QPoint()).x() > back->geometry().right());
    QVERIFY(search->mapTo(titleBar, QPoint()).x() >
            title->mapTo(titleBar, title->rect().topRight()).x());
    QCOMPARE(search->height(), 34);
    QCOMPARE(titleBar->height(), 48);
    QCOMPARE(search->mapTo(titleBar, QPoint()).y(), 7);
    QVERIFY(titleBar->rect().contains(QRect(search->mapTo(titleBar, QPoint()), search->size())));
    QCOMPARE(titleBar->frameAreaAt(search->mapTo(&window, search->rect().center())),
             WindowFrameArea::Client);
    QCOMPARE(titleBar->frameAreaAt(back->mapTo(&window, back->rect().center())),
             WindowFrameArea::Client);
    QCOMPARE(titleBar->frameAreaAt(title->mapTo(&window, title->rect().center())),
             WindowFrameArea::Caption);
    const auto pixel = [](MainWindow& owner, QWidget* widget, const QPoint& point) {
        const QImage frame = owner.grab().toImage();
        const auto position = widget->mapTo(&owner, point);
        return frame.pixelColor(qRound(position.x() * frame.devicePixelRatio()),
                                qRound(position.y() * frame.devicePixelRatio()));
    };

    const auto choose = [&](const QString& name, const QColor& color) {
        auto* button = page->findChild<QPushButton*>(name);
        QVERIFY(button);
        for (auto* ancestor = button->parentWidget(); ancestor && ancestor != page;
             ancestor = ancestor->parentWidget())
            if (auto* section = qobject_cast<SettingsSection*>(ancestor))
                openSettingsSection(section);
        QVERIFY(notex::test::openAdvancedSettingsColor(button));
        auto* picker = page->findChild<SettingsColorEditor*>();
        QVERIFY(picker);
        auto* hex = picker->findChild<QLineEdit*>(QStringLiteral("colorHexEdit"));
        hex->setText(color.name());
        QTest::keyClick(hex, Qt::Key_Return);
        page->returnToCategory();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    };
    const QColor pageColor("#f3dfd5"), headerColor("#d7e9db");
    QVERIFY(themeParameter<QPushButton>(page, QStringLiteral("Общие.pageBackground")));
    choose(QStringLiteral("settingsThemeParameter_Общие.pageBackground"), pageColor);
    choose(QStringLiteral("settingsThemeParameter_Общие.headerBackground"), headerColor);
    QCOMPARE(appearanceColor(*qApp, pageRole), pageColor);
    QCOMPARE(appearanceColor(*qApp, headerRole), headerColor);
    QCOMPARE(appearanceColor(*qApp, AppearanceColorRole::EditorBackground), editorBackground);
    QCOMPARE(titleBar->colorScheme().panelBackground, colors.panelBackground);
    mirror.show();
    mirror.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&mirror));
    QCOMPARE(
        pixel(mirror, notex::test::prepareSettingsControls(mirror.settingsPage()), QPoint(3, 3)),
        pageColor);
    auto* mirrorBar = mirror.findChild<TitleBar*>();
    QCOMPARE(pixel(mirror, mirrorBar, QPoint(mirrorBar->width() - 160, 42)), headerColor);
    setAppearanceColor(*qApp, pageRole, QColor("#e7e0f3"));
    QCOMPARE(pixel(window, page, QPoint(3, 3)), QColor("#e7e0f3"));
    QCOMPARE(
        pixel(mirror, notex::test::prepareSettingsControls(mirror.settingsPage()), QPoint(3, 3)),
        QColor("#e7e0f3"));
    setAppearanceColor(*qApp, pageRole, pageColor);
    const auto changes = settingsChanges(*qApp).value(QStringLiteral("application")).toObject();
    QVERIFY(changes.contains(QStringLiteral("colors.notexSettingsBackgroundColor")));
    QVERIFY(changes.contains(QStringLiteral("colors.notexSettingsTitleBarBackgroundColor")));

    auto* drag = window.findChild<QWidget*>(QStringLiteral("titleDragArea"));
    QCOMPARE(pixel(window, titleBar, QPoint(titleBar->width() - 160, 42)), headerColor);
    QCOMPARE(pixel(window, page, QPoint(3, 3)), pageColor);
    page->showChanges();
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    QCOMPARE(categories->currentRow(), kAppearanceRow + 5);
    QVERIFY(page->findChild<QTextEdit*>(QStringLiteral("settingsChangesText"))->isVisible());
    search->setText(QStringLiteral("перенос"));
    QTest::keyClick(search, Qt::Key_Escape);
    QVERIFY(search->text().isEmpty());
    QCOMPARE(categories->currentRow(), kAppearanceRow + 5);
    window.findChild<QAction*>(QStringLiteral("interfaceFontAction"))->trigger();
    auto* fontEditor = page->findChild<LogicalPixelFontEditor*>();
    QVERIFY(fontEditor);
    fontEditor->findChild<QSpinBox*>(QStringLiteral("fontPixelSizeSpinBox"))->setValue(24);
    page->returnToCategory();
    page->showChanges();
    window.resize(640, 500);
    QCoreApplication::processEvents();
    QCOMPARE(title->font().pixelSize(), 16);
    QCOMPARE(search->font().pixelSize(), 14);
    QCOMPARE(search->height(), 34);
    QVERIFY(titleBar->rect().contains(QRect(search->mapTo(titleBar, QPoint()), search->size())));
    QVERIFY(title->width() >= title->fontMetrics().horizontalAdvance(title->text()) + 4);
    qInfo() << "SETTINGS_NAV_GEOMETRY" << categories->viewport()->rect()
            << categories->visualItemRect(categories->currentItem()) << categories->geometry();
    qInfo() << "SETTINGS_CAPTION_GEOMETRY" << title->size() << title->minimumWidth()
            << title->font().toString() << title->fontMetrics().horizontalAdvance(title->text())
            << QFontMetricsF(title->font()).horizontalAdvance(title->text());
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-title-colors-narrow.png"))));
    QTRY_VERIFY(categories->viewport()->rect().contains(
        categories->visualItemRect(categories->currentItem())));
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-title-colors-narrow.png"))));
    back->click();
    QVERIFY(!window.isSettingsPageOpen());
    QVERIFY(back->isHidden() || !back->isVisible());
    QCOMPARE(pixel(window, drag, drag->rect().center()), colors.panelBackground);
    window.showSettingsPage();
    back->setFocus();
    QTest::keyClick(back, Qt::Key_Escape);
    QVERIFY(!window.isSettingsPageOpen());
}
void SettingsPageTests::settingsTitleUsesOpticalCenter() {
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* title = window.findChild<QLabel*>(QStringLiteral("settingsHeading"));
    title->setFixedWidth(180);
    const auto capture = [&](const QString& text) {
        title->setText(text);
        QCoreApplication::processEvents();
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        auto* bar = window.findChild<TitleBar*>();
        const QPoint position(title->mapTo(&window, QPoint()).x(),
                              bar->mapTo(&window, QPoint()).y());
        return frame.copy(qRound(position.x() * dpr), qRound(position.y() * dpr),
                          qRound(title->width() * dpr), qRound(title->height() * dpr));
    };
    // Независимое измерение пикселей H в реальном заголовке окна.
    for (int size : {12, 14, 24}) {
        QFont font = title->font();
        font.setPixelSize(size);
        title->setFont(font);
        const auto blank = capture(QString());
        const auto ink = capture(QStringLiteral("H"));
        QCOMPARE(blank.size(), ink.size());
        QRect bounds;
        for (int y = 0; y < ink.height(); ++y)
            for (int x = 0; x < ink.width(); ++x)
                if (ink.pixel(x, y) != blank.pixel(x, y))
                    bounds |= QRect(x, y, 1, 1);
        QVERIFY(!bounds.isEmpty());
        const int free = ink.height() - bounds.height();
        const int bottom = ink.height() - bounds.bottom() - 1;
        QVERIFY2(qAbs(bounds.top() - bottom) <= free % 2,
                 qPrintable(QStringLiteral("%1/%2").arg(bounds.top()).arg(bottom)));
        qInfo() << "SETTINGS_TITLE_INK" << size << bounds.top() << bottom << "physical px DPR"
                << window.devicePixelRatioF();
        QVERIFY(ink.save(QDir(notex::test::testArtifactDirectory())
                             .filePath(QStringLiteral("settings-title-ink-%1.png").arg(size))));
        title->setText(QStringLiteral("Настройки"));
    }
}
void SettingsPageTests::settingsCaptionHasSevenPixelGap() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* title = window.findChild<QLabel*>(QStringLiteral("settingsHeading"));
    auto* back = window.findChild<QPushButton*>(QStringLiteral("settingsBackButton"));
    const QColor fill("#2caa79");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Стрелка возврата.background"), fill);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Стрелка возврата.hover"), fill);
    for (const int size : {16, 24}) {
        auto font = settingsAppearanceFont(QStringLiteral("Заголовок"));
        font.setPixelSize(size);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Заголовок.font"), font);
        QTest::qWait(70);
        title->setFixedWidth(title->width());
        const auto rendered = window.grab().toImage();
        const qreal dpr = rendered.devicePixelRatio();
        title->setText(QString());
        QTest::qWait(30);
        const auto blank = window.grab().toImage();
        title->setText(QStringLiteral("Настройки"));
        const QPoint origin = title->mapTo(&window, QPoint());
        QRect ink;
        for (int y = qRound(origin.y() * dpr); y < qRound((origin.y() + title->height()) * dpr);
             ++y)
            for (int x = qRound(origin.x() * dpr); x < qRound((origin.x() + title->width()) * dpr);
                 ++x)
                if (rendered.pixel(x, y) != blank.pixel(x, y))
                    ink |= QRect(x, y, 1, 1);
        QVERIFY(!ink.isEmpty());
        const QPoint center = back->mapTo(&window, back->rect().center());
        int edge = -1;
        const QColor background =
            appearanceColor(*qApp, AppearanceColorRole::SettingsTitleBarBackground);
        for (int x = qRound(center.x() * dpr);
             x < qRound((back->mapTo(&window, QPoint()).x() + back->width()) * dpr); ++x)
            if (rendered.pixelColor(x, qRound(center.y() * dpr)) != background)
                edge = x;
        QVERIFY(edge >= 0);
        QCOMPARE(ink.left() - edge - 1, qRound(7 * dpr));
        qInfo() << "SETTINGS_CAPTION_GAP" << size << ink.left() - edge - 1 << "physical px; DPR"
                << dpr;
        const auto crop = rendered.copy(qMax(0, edge - 16), qRound(origin.y() * dpr),
                                        qRound(190 * dpr), qRound(title->height() * dpr));
        QVERIFY(crop.scaled(crop.size() * 4)
                    .save(QDir(notex::test::testArtifactDirectory())
                              .filePath(QStringLiteral("settings-caption-gap-%1.png").arg(size))));
        title->setMinimumWidth(0);
        title->setMaximumWidth(QWIDGETSIZE_MAX);
    }
}

void SettingsPageTests::switchesApplyImmediatelyAndRemainAccessible() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"))
        ->setCurrentRow(kAppearanceRow + 1);
    auto* wrap = dynamic_cast<SettingsSwitch*>(
        page->findChild<QCheckBox*>(QStringLiteral("settingsWordWrapCheckBox")));
    QVERIFY(wrap);
    wrap->setFocus();
    QTest::keyClick(wrap, Qt::Key_Space);
    QVERIFY(wrap->isChecked());
    QVERIFY(window.findChild<QAction*>(QStringLiteral("wordWrapAction"))->isChecked());
    auto* accessible = QAccessible::queryAccessibleInterface(wrap);
    QVERIFY(accessible && accessible->state().checked);
    addAppearanceFixtures(page);
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    auto* sample = dynamic_cast<SettingsSwitch*>(
        page->findChild<QCheckBox*>(QStringLiteral("settingsThemeSampleSwitch")));
    auto* disabled = dynamic_cast<SettingsSwitch*>(
        page->findChild<QCheckBox*>(QStringLiteral("settingsThemeSampleDisabledSwitch")));
    QVERIFY(sample && disabled);
    QVERIFY(dynamic_cast<SettingsCheckBox*>(
        page->findChild<QCheckBox*>(QStringLiteral("settingsThemeSampleCheck"))));
    const auto pixel = [&](QWidget* widget, int x) {
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QPoint point = widget->mapTo(&window, QPoint(x, widget->height() / 2));
        return frame.pixelColor(qRound(point.x() * dpr), qRound(point.y() * dpr));
    };
    QTest::mouseMove(&window, QPoint(10, 400));
    for (const bool enabled : {false, true}) {
        sample->setChecked(enabled);
        QTest::qWait(30);
        QCOMPARE(pixel(sample, enabled ? 29 : 13), QColor(Qt::white));
        QCOMPARE(pixel(sample, enabled ? 13 : 29), QColor(enabled ? "#5b83ff" : "#c8c8c8"));
        QVERIFY(window.grab().save(
            QDir(notex::test::testArtifactDirectory())
                .filePath(QStringLiteral("settings-switch-%1.png").arg(enabled))));
    }
    const bool checked = disabled->isChecked();
    QTest::mouseClick(disabled, Qt::LeftButton);
    QCOMPARE(disabled->isChecked(), checked);
    QCOMPARE(pixel(disabled, 13), QColor("#f5f5f5"));
    auto* width = themeParameter<QSpinBox>(page, QStringLiteral("Свитчи.width"));
    auto* radius = themeParameter<QSpinBox>(page, QStringLiteral("Свитчи.radius"));
    QVERIFY(width && radius);
    width->setValue(52);
    radius->setValue(0);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.checked"), QColor("#2459ad"));
    QTRY_COMPARE(pixel(sample, 13), QColor("#2459ad"));
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Свитчи.width")), 52);
    const int originalHeight = sample->heightForWidth(180);
    sample->setText(QStringLiteral("Независимая настройка с очень длинной подписью и буквами руф"));
    auto font = sample->font();
    font.setPixelSize(24);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.font"), font);
    QTRY_VERIFY(sample->heightForWidth(180) > originalHeight);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-switch-custom.png"))));
    sample->setText(QStringLiteral("H"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.radius"), 10);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.shadowEnabled"), true);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.shadowWidth"), 6);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.shadowIntensity"), 60);
    QTest::qWait(50);
    const auto frame = window.grab().toImage();
    const qreal dpr = frame.devicePixelRatio();
    const QPoint origin = sample->mapTo(&window, QPoint());
    const auto crop = frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                                 qRound(100 * dpr), qRound(sample->height() * dpr));
    for (int row = 0; row < crop.height(); ++row)
        QCOMPARE(crop.pixelColor(0, row), QColor("#fafafa"));
    QVERIFY(crop.scaled(crop.size() * 6)
                .save(QDir(notex::test::testArtifactDirectory())
                          .filePath(QStringLiteral("settings-switch-frame.png"))));
}

void SettingsPageTests::switchLabelsHaveOpticalCenter() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    addAppearanceFixtures(page);
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    auto* sample = page->findChild<QCheckBox*>(QStringLiteral("settingsThemeSampleSwitch"));
    QVERIFY(sample);
    QTest::mouseMove(window.windowHandle(), QPoint(10, 400));
    for (const int size : {14, 24}) {
        sample->setMinimumHeight(0);
        sample->setMaximumHeight(QWIDGETSIZE_MAX);
        auto font = settingsAppearanceFont(QStringLiteral("Свитчи"));
        font.setPixelSize(size);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Свитчи.font"), font);
        sample->setText(QStringLiteral("H"));
        QTest::qWait(60);
        sample->setFixedHeight(sample->height());
        const auto rendered = window.grab().toImage();
        const qreal dpr = rendered.devicePixelRatio();
        const QPoint origin = sample->mapTo(&window, QPoint());
        sample->setText(QString());
        QTest::qWait(30);
        const auto blank = window.grab().toImage();
        QRect ink;
        for (int y = qRound(origin.y() * dpr); y < qRound((origin.y() + sample->height()) * dpr);
             ++y)
            for (int x = qRound((origin.x() + 48) * dpr);
                 x < qRound((origin.x() + sample->width()) * dpr); ++x)
                if (rendered.pixel(x, y) != blank.pixel(x, y))
                    ink |= QRect(x, y, 1, 1);
        QVERIFY(!ink.isEmpty());
        const qreal top = origin.y() + (sample->height() - 20) / 2.0;
        const int upper = ink.top() - qRound(top * dpr);
        const int lower = qRound((top + 20) * dpr) - ink.bottom() - 1;
        const int free = qRound((top + 20) * dpr) - qRound(top * dpr) - ink.height();
        QCOMPARE(qMin(upper, lower), free / 2);
        QCOMPARE(qAbs(upper - lower), free % 2);
        qInfo() << "SETTINGS_SWITCH_LABEL" << size << upper << lower << "physical px; DPR" << dpr;
        const auto crop = rendered.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                                        qRound(100 * dpr), qRound(sample->height() * dpr));
        QVERIFY(crop.scaled(crop.size() * 6)
                    .save(QDir(notex::test::testArtifactDirectory())
                              .filePath(QStringLiteral("settings-switch-label-%1.png").arg(size))));
    }
}

void SettingsPageTests::clearButtonAppearanceIsConfigurable() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    // Реальное наведение не должно перехватываться внешним окном поверх теста.
    window.setWindowFlag(Qt::WindowStaysOnTopHint);
    // Размер квадрата должен быть целым в физических пикселях на всей матрице DPR.
    // Новые исходные нулевые отступы проверяются в requestedAppearanceDefaults.
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearPaddingX"), 1);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearPaddingY"), 1);
    window.addUntitledDocument();
    window.resize(1040, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.raise();
    window.activateWindow();
    QTRY_VERIFY(window.isActiveWindow());
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    search->setText(QStringLiteral("Проверка крестика"));
    auto* clear = search->findChild<QToolButton*>();
    QVERIFY(clear);
    const auto capture = [&] {
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QPoint point = clear->mapTo(&window, QPoint());
        return frame.copy(qRound(point.x() * dpr), qRound(point.y() * dpr),
                          qRound(clear->width() * dpr), qRound(clear->height() * dpr));
    };
    const auto contains = [&](const QColor& color) {
        const auto frame = capture();
        for (int y = 0; y < frame.height(); ++y)
            for (int x = 0; x < frame.width(); ++x)
                if (frame.pixelColor(x, y) == color)
                    return true;
        return false;
    };
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearHover"), QColor("#e4e4e4"));
    // Последовательность событий окна оставляет реальный курсор на месте.
    QTest::qWait(40);
    QTest::mouseMove(window.windowHandle(), QPoint(300, 300));
    QTest::mouseMove(window.windowHandle(),
                     search->mapTo(&window, QPoint(5, search->height() / 2)));
    QTRY_VERIFY(search->underMouse());
    QTest::mouseMove(window.windowHandle(), clear->mapTo(&window, clear->rect().center()));
    QTRY_VERIFY(clear->underMouse());
    QTRY_VERIFY(contains(QColor("#e4e4e4")));
    QTest::qWait(40);
    const auto hover = capture();
    QRect highlight;
    for (int row = 0; row < hover.height(); ++row)
        for (int column = 0; column < hover.width(); ++column)
            if (hover.pixelColor(column, row) == QColor("#e4e4e4"))
                highlight |= QRect(column, row, 1, 1);
    QVERIFY(!highlight.isEmpty());
    QCOMPARE(highlight.width(), highlight.height());
    QVERIFY(qAbs(highlight.left() - (hover.width() - highlight.right() - 1)) <= 1);
    QVERIFY(qAbs(highlight.top() - (hover.height() - highlight.bottom() - 1)) <= 1);
    qInfo() << "SEARCH_CLEAR_SQUARE" << highlight.size() << "DPR" << window.devicePixelRatioF();
    QVERIFY(hover.scaled(hover.size() * 8)
                .save(QDir(notex::test::testArtifactDirectory())
                          .filePath(QStringLiteral("settings-clear-square.png"))));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearBorder"), QColor("#e00066"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearBorderEnabled"), true);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearBorderWidth"), 2);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearShadowEnabled"), true);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearShadowWidth"), 2);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearShadowIntensity"), 60);
    QTRY_VERIFY(contains(QColor("#e00066")));
    for (const int radius : {0, 6}) {
        setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearRadius"), radius);
        QTest::qWait(40);
        const auto frame = capture();
        for (int row = 0; row < frame.height(); ++row)
            QCOMPARE(frame.pixelColor(0, row), QColor("#ffffff"));
        QVERIFY(
            frame.scaled(frame.size() * 8)
                .save(QDir(notex::test::testArtifactDirectory())
                          .filePath(QStringLiteral("settings-clear-frame-%1.png").arg(radius))));
    }
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearHoverEnabled"), false);
    QTRY_VERIFY(!contains(QColor("#e4e4e4")));
    QVERIFY(!contains(QColor("#e00066")));
    QTest::mouseClick(clear, Qt::LeftButton);
    QVERIFY(search->text().isEmpty());
}

void SettingsPageTests::settingsSearchShadowIsSymmetric() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    QTest::mouseMove(&window, QPoint(300, 300));
    QTest::mouseMove(window.windowHandle(), QPoint(300, 300));
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (const int intensity : {5, 60}) {
        const int width = intensity == 5 ? 5 : 6;
        setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.shadowWidth"), width);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.shadowIntensity"), intensity);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.shadowEnabled"), false);
        QTest::qWait(40);
        const auto blank = window.grab().toImage();
        setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.shadowEnabled"), true);
        QTest::qWait(40);
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QPoint origin = search->mapTo(&window, QPoint());
        const int left = qRound(origin.x() * dpr), top = qRound(origin.y() * dpr);
        const int right = qRound((origin.x() + search->width()) * dpr);
        const int bottom = qRound((origin.y() + search->height()) * dpr);
        const int x = (left + right) / 2, y = (top + bottom) / 2;
        QVERIFY(!search->graphicsEffect());
        for (int depth = 1; depth <= qRound(width * dpr); ++depth) {
            const QColor shade = frame.pixelColor(x, top - depth);
            QCOMPARE(shade, frame.pixelColor(x, bottom + depth - 1));
            QCOMPARE(shade, frame.pixelColor(left - depth, y));
            QCOMPARE(shade, frame.pixelColor(right + depth - 1, y));
            QVERIFY(shade != blank.pixelColor(x, top - depth));
        }
        qInfo() << "SEARCH_SHADOW_EQUAL_PROFILES" << qRound(width * dpr) << "physical px; intensity"
                << intensity << "DPR" << dpr;
        const QString name = QStringLiteral("settings-search-shadow-%1.png").arg(intensity);
        QVERIFY(frame.save(artifacts.filePath(name)));
        const int margin = qCeil(7 * dpr);
        QVERIFY(frame
                    .copy(left - margin, top - margin, right - left + 2 * margin,
                          bottom - top + 2 * margin)
                    .scaled(QSize(right - left + 2 * margin, bottom - top + 2 * margin) * 6)
                    .save(artifacts.filePath(QStringLiteral("detail-") + name)));
    }
}

void SettingsPageTests::searchPlaceholderUsesItsOwnFont() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    search->clearFocus();
    for (const int size : {14, 24}) {
        auto font = settingsAppearanceFont(QStringLiteral("Поиск"));
        font.setPixelSize(size);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.font"), font);
        for (const auto& placeholder :
             {QStringLiteral("Поиск руф"),
              QString(10, QLatin1Char('W')) + QStringLiteral(" Длинная подсказка поиска руф")}) {
            search->setPlaceholderText(placeholder);
            const auto capture = [&](const QColor& textColor) {
                setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.text"), textColor);
                QTest::qWait(40);
                const auto frame = window.grab().toImage();
                const qreal dpr = frame.devicePixelRatio();
                const QPoint origin = search->mapTo(&window, QPoint());
                return frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                                  qRound(search->width() * dpr), qRound(search->height() * dpr));
            };
            const auto reference = capture(Qt::transparent);
            const auto frame = capture(Qt::red);
            // При пустом поле цвет и размер вводимого текста не должны проявляться
            // второй надписью поверх подсказки, у которой свои шрифт и цвет.
            QCOMPARE(frame, reference);
            QVERIFY(frame.save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-search-placeholder-%1-%2.png")
                                                 .arg(size)
                                                 .arg(placeholder.size()))));
        }
    }
}

void SettingsPageTests::customizationInventoryAndReset() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    QSet<QString> keys;
    for (const auto& parameter : settingsAppearanceParameters()) {
        QVERIFY2(!keys.contains(parameter.key), qPrintable(parameter.key));
        keys.insert(parameter.key);
        QVERIFY2(!parameter.key.endsWith(QStringLiteral(".pressed")), qPrintable(parameter.key));
        if (settingsAppearanceEditorKey(parameter) != parameter.key) {
            QVERIFY(!themeParameter<QWidget>(page, parameter.key));
            continue;
        }
        auto* control = themeParameter<QWidget>(page, parameter.key);
        QVERIFY2(control, qPrintable(parameter.key));
        QVERIFY(!control->isWindow());
        if (parameter.kind == SettingsAppearanceKind::Number) {
            auto* spin = qobject_cast<QSpinBox*>(control);
            QVERIFY(spin);
            QCOMPARE(spin->minimum(), parameter.minimum);
            QCOMPARE(spin->maximum(), parameter.maximum);
        }
    }
    QVERIFY(keys.size() > 150);
    auto* titleGroup =
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ПоискSection"));
    QVERIFY(titleGroup);
    QCOMPARE(titleGroup->heading()->text(), QStringLiteral("Поиск"));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    search->setText(QStringLiteral("Шрифт подсказки поиска"));
    auto* results = page->findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    QVERIFY(results->count() >= 1);
    for (int i = 0; i < results->count(); ++i)
        QVERIFY(results->item(i)->text().contains(QStringLiteral("Шрифт подсказки поиска")));
    search->clear();
    QVERIFY(!keys.contains(QStringLiteral("Общие.marginY")));
    QVERIFY(!keys.contains(QStringLiteral("Категории.minimumHeight")));
    for (const auto* removed : {"Заголовок", "Подсказка поиска"})
        QVERIFY(!page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_") +
                                                   QString::fromUtf8(removed) +
                                                   QStringLiteral("Section")));
    auto* outer =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    page->openSection(outer);
    QVERIFY(!page->findChild<QWidget*>(QStringLiteral("settingsThemeSample")));
    auto* general = page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ОбщиеSection"));
    QVERIFY(general);
    page->openSection(general);
    auto* titleFont = themeParameter<QPushButton>(page, QStringLiteral("Заголовок.font"));
    QVERIFY(titleFont && titleFont->isVisible());
    page->openSection(titleGroup);
    auto* placeholder = themeParameter<QPushButton>(page, QStringLiteral("Подсказка поиска.font"));
    QVERIFY(placeholder && placeholder->isVisible());
    for (const auto& parameter : settingsAppearanceParameters())
        if (parameter.key.endsWith(QStringLiteral(".hover")))
            QVERIFY2(keys.contains(parameter.group + QStringLiteral(".hoverEnabled")),
                     qPrintable(parameter.group));
    QVERIFY(keys.contains(QStringLiteral("Меню полей.hoverEnabled")));
    QVERIFY(!settingsAppearanceHoverEnabled(QStringLiteral("Поиск")));
    for (const auto& parameter : settingsAppearanceParameters()) {
        if (!parameter.key.endsWith(QStringLiteral(".border")) ||
            parameter.group == QStringLiteral("Быстрый выбор цвета"))
            continue;
        for (const auto* suffix :
             {"borderEnabled", "shadowEnabled", "shadowColor", "shadowWidth", "shadowIntensity"})
            QVERIFY2(keys.contains(parameter.group + QLatin1Char('.') + QLatin1String(suffix)),
                     qPrintable(parameter.group));
        QCOMPARE(settingsAppearanceToggle(parameter.group + QStringLiteral(".borderEnabled")),
                 parameter.group != QStringLiteral("Категории") &&
                     parameter.group != QStringLiteral("Стрелка возврата") &&
                     parameter.group != QStringLiteral("Поиск") &&
                     parameter.group != QStringLiteral("Кнопки") &&
                     parameter.group != QStringLiteral("Свитчи"));
        QCOMPARE(settingsAppearanceToggle(parameter.group + QStringLiteral(".shadowEnabled")),
                 parameter.group == QStringLiteral("Поиск") ||
                     parameter.group == QStringLiteral("Раскрытые списки"));
    }
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.radius"), 999);
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Кнопки.radius")), 40);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.background"), QColor("#112244"));
    resetSettingsAppearance(*qApp, QStringLiteral("Кнопки"));
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Кнопки.radius")), 10);
    QCOMPARE(settingsAppearanceColor(QStringLiteral("Кнопки.background")), QColor("#eeeeee"));
    QVERIFY(!keys.contains(QStringLiteral("Общие.accent")));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.border"), QColor("#009966"));
    QCOMPARE(settingsAppearanceColor(QStringLiteral("Поиск.border")), QColor("#e8e8e8"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.border"), QColor("#993300"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.border"), QColor("#4466ff"));
    QCOMPARE(settingsAppearanceColor(QStringLiteral("Поля.border")), QColor("#993300"));
    window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"))
        ->setText(QStringLiteral("Размер индикатора"));
    QVERIFY(page->findChild<QListWidget*>(QStringLiteral("settingsSearchResults"))->count() >= 2);
    resetSettingsAppearance(*qApp);
    QCOMPARE(settingsAppearanceColor(QStringLiteral("Поля.border")), QColor("#e4e4e4"));
}
void SettingsPageTests::menuAppearanceHasNoDuplicateEditors() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1120, 900);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    for (const auto* name : {"appearanceColorButton_settingsBackground",
                             "appearanceColorButton_settingsTitleBarBackground"})
        QVERIFY(!page->findChild<QPushButton*>(QString::fromLatin1(name)));

    QVariantMap original;
    for (const auto& parameter : settingsAppearanceParameters())
        if (parameter.kind == SettingsAppearanceKind::Color)
            original.insert(parameter.key, settingsAppearanceValue(*qApp, parameter.key));
    for (const auto& parameter : settingsAppearanceParameters()) {
        if (parameter.kind != SettingsAppearanceKind::Font)
            continue;
        auto* button = themeParameter<QPushButton>(page, parameter.key);
        QVERIFY(button);
        auto* group = page->findChild<SettingsSection*>(
            QStringLiteral("settingsTheme_") + parameter.group + QStringLiteral("Section"));
        openSettingsSection(group ? group
                                  : page->findChild<SettingsSection*>(
                                        QStringLiteral("settingsMenuAppearanceButtonSection")));
        button->click();
        auto* editor = page->findChild<LogicalPixelFontEditor*>();
        QVERIFY(editor && editor->isVisible());
        auto* colorButton = editor->findChild<QPushButton*>(QStringLiteral("fontColorButton"));
        QVERIFY(colorButton && colorButton->isVisible());
        const auto colorKey = settingsAppearanceFontColorKey(parameter.key);
        QVERIFY(original.contains(colorKey));
        QVERIFY(
            !page->findChild<QPushButton*>(QStringLiteral("settingsThemeParameter_") + colorKey));
        QCOMPARE(editor->currentColor(), original.value(colorKey).value<QColor>());
        const auto initialFont = editor->currentFont();
        const int size = editor->currentFont().pixelSize() + 3;
        editor->findChild<QSpinBox*>(QStringLiteral("fontPixelSizeSpinBox"))->setValue(size);
        QCOMPARE(settingsAppearanceValue(*qApp, parameter.key).value<QFont>().pixelSize(), size);
        QVERIFY(notex::test::openAdvancedSettingsColor(colorButton));
        auto* colorEditor = page->findChild<SettingsColorEditor*>();
        QVERIFY(colorEditor && colorEditor->isVisible());
        const QColor selected(42, 86, 130);
        auto* hex = colorEditor->findChild<QLineEdit*>(QStringLiteral("colorHexEdit"));
        hex->setText(selected.name());
        QTest::keyClick(hex, Qt::Key_Return);
        QCOMPARE(settingsAppearanceColor(colorKey), selected);
        QCOMPARE(editor->currentColor(), selected);
        for (auto it = original.cbegin(); it != original.cend(); ++it)
            if (it.key() != colorKey)
                QCOMPARE(settingsAppearanceValue(*qApp, it.key()), it.value());
        auto* backToFont = page->findChild<QPushButton*>(
            QStringLiteral("settingsBreadcrumb_%1").arg(group ? 3 : 2));
        QVERIFY(backToFont);
        backToFont->click();
        QVERIFY(editor->isVisible());
        if (parameter.key == QStringLiteral("Поля.font")) {
            QTest::qWait(50);
            QVERIFY(
                window.grab().save(QDir(notex::test::testArtifactDirectory())
                                       .filePath(QStringLiteral("settings-font-and-color.png"))));
        }
        openSettingsSection(group ? group
                                  : page->findChild<SettingsSection*>(
                                        QStringLiteral("settingsMenuAppearanceButtonSection")));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        setSettingsAppearanceValue(*qApp, parameter.key, initialFont);
        setSettingsAppearanceValue(*qApp, colorKey, original.value(colorKey));
    }
    for (const auto& parameter : settingsAppearanceParameters())
        if (parameter.kind == SettingsAppearanceKind::Color)
            QCOMPARE(settingsAppearanceValue(*qApp, parameter.key), original.value(parameter.key));

    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = page->findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    const QList<QPair<QString, QString>> fontColors{
        {QStringLiteral("Меню настроек Цвет подсказок"), QStringLiteral("Подсказки полей.font")},
        {QStringLiteral("Меню настроек Цвет надписи Настройки"), QStringLiteral("Заголовок.font")},
        {QStringLiteral("Результаты поиска Цвет надписи Ничего не найдено"),
         QStringLiteral("Результаты поиска.emptyFont")},
        {QStringLiteral("Меню настроек Текущий раздел цвет"),
         QStringLiteral("Путь настроек.currentFont")}};
    for (const auto& entry : fontColors) {
        search->setText(entry.first);
        QVERIFY2(results->count() == 1, qPrintable(entry.first));
        emit results->itemActivated(results->item(0));
        auto* button = themeParameter<QPushButton>(page, entry.second);
        QVERIFY(button && button->isVisible());
        button->click();
        auto* editor = page->findChild<LogicalPixelFontEditor*>();
        QVERIFY(editor && editor->isVisible());
        QCOMPARE(editor->currentColor(),
                 settingsAppearanceColor(settingsAppearanceFontColorKey(entry.second)));
        openSettingsSection(page->currentSection());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    search->setText(QStringLiteral("Фон страницы"));
    QCOMPARE(results->count(), 1);
    QVERIFY(results->item(0)->text().startsWith(QStringLiteral("Фон страницы\n")));
    QVERIFY(results->item(0)->text().contains(QStringLiteral("Меню настроек")));
    search->setText(QStringLiteral("Фон заголовка"));
    // Точное название идёт перед совпадением по описанию другой настройки.
    QCOMPARE(results->count(), 2);
    QVERIFY(results->item(0)->text().startsWith(QStringLiteral("Фон заголовка\n")));
    QVERIFY(results->item(0)->text().contains(QStringLiteral("Меню настроек")));
    QVERIFY(results->item(1)->text().startsWith(
        QStringLiteral("Выбрать цвет: Фон текстового поля и активной вкладки\n")));
    QVERIFY(results->item(1)->text().contains(QStringLiteral("Панель команд")));
    search->clear();
    auto* background = themeParameter<QPushButton>(page, QStringLiteral("Общие.pageBackground"));
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ОбщиеSection")));
    QVERIFY(background->isVisible());
    QTest::qWait(50);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-common-colors.png"))));
    window.findChild<QAction*>(QStringLiteral("fontAction"))->trigger();
    auto* documentFont = page->findChild<LogicalPixelFontEditor*>();
    QVERIFY(documentFont);
    auto* colorButton = documentFont->findChild<QPushButton*>(QStringLiteral("fontColorButton"));
    QVERIFY(colorButton && colorButton->isVisible());
}
void SettingsPageTests::appearanceCardsGroupRelatedControls() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    setAnimationsEnabled(*qApp, false);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1120, 950);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    const auto cardFor = [](QWidget* control) -> QWidget* {
        for (auto* widget = control; widget; widget = widget->parentWidget())
            if (widget->property("settingsCardSurface").toBool())
                return widget;
        return nullptr;
    };
    QHash<QString, QWidget*> borders, shadows;
    for (const auto& parameter : settingsAppearanceParameters()) {
        if (settingsAppearanceEditorKey(parameter) != parameter.key)
            continue;
        auto* control = themeParameter<QWidget>(page, parameter.key);
        QVERIFY2(control, qPrintable(parameter.key));
        auto* card = cardFor(control);
        QVERIFY2(card, qPrintable(parameter.key));
        if (parameter.kind == SettingsAppearanceKind::Toggle) {
            auto* form = card->findChild<QFormLayout*>();
            QVERIFY(form);
            int row = -1;
            QFormLayout::ItemRole role;
            form->getWidgetPosition(control, &row, &role);
            QVERIFY2(row >= 0, qPrintable(parameter.key));
            for (int before = 0; before < row; ++before) {
                const auto* item = form->itemAt(before, QFormLayout::FieldRole);
                QVERIFY2(item && dynamic_cast<SettingsSwitch*>(item->widget()),
                         qPrintable(parameter.key));
            }
        }
        const auto field = parameter.key.section(QLatin1Char('.'), 1);
        auto* collection = field.startsWith(QStringLiteral("border"))   ? &borders
                           : field.startsWith(QStringLiteral("shadow")) ? &shadows
                                                                        : nullptr;
        if (!collection)
            continue;
        if (collection->contains(parameter.group))
            QCOMPARE(card, collection->value(parameter.group));
        else
            collection->insert(parameter.group, card);
    }
    for (auto it = borders.cbegin(); it != borders.cend(); ++it)
        if (shadows.contains(it.key()))
            QVERIFY(it.value() != shadows.value(it.key()));
    const auto resultsPrefix = QStringLiteral("Результаты поиска.");
    const auto resultCard = [&](const char* field) {
        return cardFor(themeParameter<QWidget>(page, resultsPrefix + QLatin1String(field)));
    };
    auto* highlightCard = resultCard("highlightRadius");
    QVERIFY(highlightCard);
    for (const auto* field :
         {"hoverEnabled", "hover", "selected", "selectedText", "selectedPathText", "selectedArrow",
          "highlightInsetX", "highlightInsetY"})
        QCOMPARE(resultCard(field), highlightCard);
    QCOMPARE(resultCard("radius"), resultCard("borderWidth"));
    QVERIFY(resultCard("radius") != highlightCard);
    QCOMPARE(resultCard("separatorHideOnHighlight"), resultCard("separatorEnabled"));
    auto* emptyCard = resultCard("emptyFont");
    QVERIFY(emptyCard && emptyCard != highlightCard);
    for (const auto* field : {"emptyFrameEnabled", "emptyBackground", "emptyBorder",
                              "emptyBorderWidth", "emptyRadius", "emptyPaddingX", "emptyPaddingY"})
        QCOMPARE(resultCard(field), emptyCard);
    QCOMPARE(settingsAppearanceFontColorKey(resultsPrefix + QStringLiteral("emptyFont")),
             resultsPrefix + QStringLiteral("emptyText"));
    for (const auto* prefix : {"notificationPanel", "toolTipPanel", "messageCard", "messageButton",
                               "findPanel", "findPanelField"}) {
        const QString name = QString::fromLatin1(prefix);
        auto* border = page->findChild<QWidget*>(name + QStringLiteral("BorderEnabledCheckBox"));
        auto* shadow = page->findChild<QWidget*>(name + QStringLiteral("ShadowEnabledCheckBox"));
        QVERIFY2(border && shadow, prefix);
        QVERIFY(cardFor(border) && cardFor(shadow));
        QVERIFY(cardFor(border) != cardFor(shadow));
        for (auto* control : {border, shadow}) {
            auto* form = cardFor(control)->findChild<QFormLayout*>();
            QVERIFY(form);
            int row = -1;
            QFormLayout::ItemRole role;
            form->getWidgetPosition(control, &row, &role);
            QCOMPARE(row, 0);
        }
        for (const auto* suffix :
             {"ShadowColorButton", "ShadowWidthSpinBox", "ShadowIntensitySpinBox"})
            QCOMPARE(cardFor(page->findChild<QWidget*>(name + QString::fromLatin1(suffix))),
                     cardFor(shadow));
    }
    for (const auto* removed :
         {"findPanelTextColorButton", "findPanelPlaceholderColorButton",
          "titleBarColorButton_activeTabText", "titleBarColorButton_inactiveTabText"})
        QVERIFY(!page->findChild<QWidget*>(QString::fromLatin1(removed)));

    for (const auto& removedSection :
         {QStringLiteral("Названия параметров"), QStringLiteral("Пояснения"),
          QStringLiteral("Значок предупреждения"), QStringLiteral("Подсказки полей"),
          QStringLiteral("Неактивные пункты меню")})
        QVERIFY(!page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_") +
                                                   removedSection + QStringLiteral("Section")));
    for (const auto& [group, role] :
         {qMakePair(QStringLiteral("Карточки"), QStringLiteral("Названия параметров")),
          qMakePair(QStringLiteral("Карточки"), QStringLiteral("Пояснения")),
          qMakePair(QStringLiteral("Карточки"), QStringLiteral("Значок предупреждения")),
          qMakePair(QStringLiteral("Поля"), QStringLiteral("Подсказки полей")),
          qMakePair(QStringLiteral("Меню полей"), QStringLiteral("Неактивные пункты меню"))}) {
        const auto sectionName =
            QStringLiteral("settingsTheme_") + group + QStringLiteral("Section");
        auto* section = page->findChild<SettingsSection*>(sectionName);
        QVERIFY(section);
        openSettingsSection(section);
        const auto setting =
            role + (role == QStringLiteral("Значок предупреждения") ? QStringLiteral(".size")
                                                                    : QStringLiteral(".font"));
        auto* control = themeParameter<QWidget>(page, setting);
        QVERIFY(control && control->isVisible());
        auto* card = cardFor(control);
        QVERIFY(card);
        auto* heading = card->parentWidget()->findChild<QLabel*>(
            QStringLiteral("settingsCardGroupTitle"), Qt::FindDirectChildrenOnly);
        auto* form = card->findChild<QFormLayout*>();
        QVERIFY(heading && form);
        auto* label = qobject_cast<QLabel*>(form->labelForField(control));
        QVERIFY(heading->isVisible() && label && label->isVisible());
        auto* scroll = page->findChild<QScrollArea*>(sectionName + QStringLiteral("Page"));
        QVERIFY(scroll);
        QCoreApplication::processEvents();
        scroll->ensureWidgetVisible(heading, 0, 12);
        QTRY_VERIFY(heading->visibleRegion().contains(heading->contentsRect()));
        QCOMPARE(heading->text(), role);
        QVERIFY(window.grab().save(
            QDir(notex::test::testArtifactDirectory()).filePath(role + QStringLiteral(".png"))));
    }

    auto* section = page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ПоляSection"));
    openSettingsSection(section);
    QTest::qWait(50);
    window.activateWindow();
    QTRY_VERIFY(window.isActiveWindow());
    for (const auto* toggle : {"border", "shadow", "hover"}) {
        const QString prefix = QStringLiteral("Поля.") + QString::fromLatin1(toggle);
        auto* first = themeParameter<QCheckBox>(page, prefix + QStringLiteral("Enabled"));
        auto* second = themeParameter<QPushButton>(
            page, prefix == QStringLiteral("Поля.hover")    ? QStringLiteral("Поля.background")
                  : prefix == QStringLiteral("Поля.shadow") ? QStringLiteral("Поля.shadowColor")
                                                            : prefix);
        QVERIFY(first && second);
        first->setFocus();
        QTRY_COMPARE(QApplication::focusWidget(), first);
        QTest::keyClick(first, Qt::Key_Tab);
        auto* warning = warningFor(first);
        if (warning && warning->isVisible()) {
            QTRY_COMPARE(QApplication::focusWidget(), warning);
            QTest::keyClick(warning, Qt::Key_Tab);
        }
        QTRY_COMPARE(QApplication::focusWidget(), second);
    }
    QList<QWidget*> cards;
    for (auto* widget :
         section->content()->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly))
        if (widget->findChild<QLabel*>(QStringLiteral("settingsCardGroupTitle"),
                                       Qt::FindDirectChildrenOnly))
            cards.append(widget);
    QVERIFY(cards.size() >= 5);
    const auto frame = window.grab().toImage();
    const qreal dpr = frame.devicePixelRatio();
    for (int index = 1; index < cards.size(); ++index)
        QCOMPARE(cards[index]->y() - cards[index - 1]->geometry().bottom() - 1, 4);
    const QPoint gap =
        cards[0]->mapTo(&window, QPoint(cards[0]->width() / 2, cards[0]->height() + 2));
    QCOMPARE(frame.pixelColor(qRound(gap.x() * dpr), qRound(gap.y() * dpr)), QColor("#fafafa"));
    qInfo() << "SETTINGS_PARAMETER_CARD_GAP" << 4 * dpr << "physical px; DPR" << dpr;
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(frame.save(artifacts.filePath(QStringLiteral("settings-parameter-cards.png"))));
    auto* font = themeParameter<QPushButton>(page, QStringLiteral("Поля.font"));
    font->click();
    auto* editor = page->findChild<LogicalPixelFontEditor*>();
    QVERIFY(editor);
    QCOMPARE(cardFor(editor->findChild<QWidget*>(QStringLiteral("fontFamilyComboBox"))),
             cardFor(editor->findChild<QWidget*>(QStringLiteral("fontColorButton"))));
}

void SettingsPageTests::elementColorsAreIndependent() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    QVariantMap defaults;
    for (const auto& parameter : settingsAppearanceParameters()) {
        QVERIFY(parameter.key != QStringLiteral("Общие.accent"));
        if (parameter.kind == SettingsAppearanceKind::Color) {
            QCOMPARE(parameter.initial.metaType().id(), QMetaType::QColor);
            defaults.insert(parameter.key, settingsAppearanceColor(parameter.key));
        }
    }
    const QColor changed("#13579b");
    for (auto it = defaults.cbegin(); it != defaults.cend(); ++it) {
        setSettingsAppearanceValue(*qApp, it.key(), changed);
        QCOMPARE(settingsAppearanceColor(it.key()), changed);
        for (auto other = defaults.cbegin(); other != defaults.cend(); ++other)
            if (other.key() != it.key())
                QCOMPARE(settingsAppearanceColor(other.key()), other.value().value<QColor>());
        setSettingsAppearanceValue(*qApp, it.key(), it.value());
    }
    const auto changes = settingsChanges(*qApp).value(QStringLiteral("application")).toObject();
    QVERIFY2(changes.isEmpty(), qPrintable(QString::fromUtf8(QJsonDocument(changes).toJson())));
}
void SettingsPageTests::sectionHeadersHaveSingleFrame() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    categories->setCurrentRow(categories->count() - 1);
    const QColor outer("#fa00f0");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Результаты поиска.border"), outer);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Результаты поиска.borderWidth"), 2);
    for (const auto* name : {"settingsFontsButton", "settingsTheme_Общие"}) {
        if (QString::fromUtf8(name).startsWith(QStringLiteral("settingsTheme_")))
            openSettingsSection(page->findChild<SettingsSection*>(
                QStringLiteral("settingsMenuAppearanceButtonSection")));
        auto* button = page->findChild<QPushButton*>(QString::fromUtf8(name));
        QVERIFY(button);
        auto* card = qobject_cast<SettingsSection*>(button->parentWidget());
        QVERIFY(card);
        QScrollArea* scroll = nullptr;
        for (auto* ancestor = card->parentWidget(); ancestor; ancestor = ancestor->parentWidget())
            if ((scroll = qobject_cast<QScrollArea*>(ancestor)))
                break;
        QVERIFY(scroll);
        button->setFocus();
        QTRY_VERIFY(button->hasFocus());
        const auto reveal = [&] {
            scroll->ensureWidgetVisible(button, 0, 24);
            auto* viewport = scroll->viewport();
            return viewport->rect().contains(button->mapTo(viewport, button->rect().center()));
        };
        // При 200% предпросмотр выше списка может изменить высоту уже после открытия.
        QTest::qWait(40);
        QTRY_VERIFY(reveal());
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto middle = button->mapTo(&window, QPoint(0, button->height() / 2));
        const int y = qRound(middle.y() * dpr);
        const int left = qRound(card->mapTo(&window, QPoint()).x() * dpr);
        QVERIFY(frame.rect().contains(left, y));
        bool outerVisible = false;
        for (int offset = 0; offset < qCeil(3 * dpr); ++offset)
            outerVisible |= frame.pixelColor(left + offset, y) == outer;
        if (!outerVisible) {
            qInfo() << "SETTINGS_FRAME_SAMPLE" << name << left << y << frame.pixelColor(left + 1, y)
                    << card->geometry();
            QVERIFY(
                frame.save(QDir(notex::test::testArtifactDirectory())
                               .filePath(QStringLiteral("settings-single-frame-diagnostic.png"))));
        }
        QVERIFY(outerVisible);
        QCOMPARE(frame.pixelColor(qRound((middle.x() + 3) * dpr), y), QColor("#eeeeee"));
        QCOMPARE(frame.pixelColor(qRound((middle.x() + 3 * button->width() / 4) * dpr), y),
                 QColor("#eeeeee"));
    }
}
void SettingsPageTests::fontFamilyTextIsNotClipped() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    setAnimationsEnabled(*qApp, false);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    QFont initial = settingsAppearanceFont(QStringLiteral("Выпадающие списки"));
    page->editFont(QStringLiteral("Шрифт"), initial, Qt::black, [](const QFont&, const QColor&) {});
    auto* combo = page->findChild<QComboBox*>(QStringLiteral("fontFamilyComboBox"));
    QVERIFY(combo && combo->isEditable());
    auto* field = combo->lineEdit();
    const QSignalBlocker comboSignals(combo), fieldSignals(field);
    window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"))->setFocus();
    // Оформление самостоятельных полей не должно повторно отступать внутри списка.
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.paddingY"), 20);
    for (const int size : {14, 24}) {
        auto font = initial;
        font.setPixelSize(size);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Выпадающие списки.font"), font);
        QTRY_COMPARE(field->font(), combo->font());
        QTRY_VERIFY(field->height() >= field->fontMetrics().height());
        QTest::qWait(40);
        for (const auto& text : {QStringLiteral("H"), QStringLiteral("Segoe UI Variable Text"),
                                 QStringLiteral("Шрифт с буквами руф")}) {
            const auto capture = [&] {
                const auto frame = window.grab().toImage();
                const qreal dpr = frame.devicePixelRatio();
                const auto origin = field->mapTo(&window, QPoint());
                return frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                                  qRound(field->width() * dpr), qRound(field->height() * dpr));
            };
            field->clear();
            QTest::qWait(40);
            const auto blank = capture();
            field->setText(text);
            QTest::qWait(40);
            const auto rendered = capture();
            QCOMPARE(rendered.size(), blank.size());
            QRect ink;
            for (int y = 0; y < rendered.height(); ++y)
                for (int x = 0; x < rendered.width(); ++x)
                    if (rendered.pixel(x, y) != blank.pixel(x, y))
                        ink |= QRect(x, y, 1, 1);
            const qreal dpr = rendered.devicePixelRatio();
            const QFontMetricsF metrics(field->font());
            QImage reference(QSize(qCeil((metrics.horizontalAdvance(text) + 40) * dpr),
                                   qCeil((metrics.height() + 40) * dpr)),
                             QImage::Format_ARGB32_Premultiplied);
            reference.setDevicePixelRatio(dpr);
            reference.fill(Qt::transparent);
            QPainter painter(&reference);
            painter.setFont(field->font());
            painter.setPen(Qt::black);
            painter.drawText(QPointF(10, metrics.ascent() + 10), text);
            painter.end();
            QRect completeInk;
            for (int y = 0; y < reference.height(); ++y)
                for (int x = 0; x < reference.width(); ++x)
                    if (qAlpha(reference.pixel(x, y)) > 0)
                        completeInk |= QRect(x, y, 1, 1);
            QVERIFY(!ink.isEmpty());
            QVERIFY(ink.top() > 0 && ink.bottom() < rendered.height() - 1);
            QVERIFY(ink.height() >= completeInk.height() - 1);
            QVERIFY(ink.width() >= completeInk.width() - 1);
            qInfo() << "SETTINGS_FONT_COMPLETE_INK" << size << text << ink.size() << "reference"
                    << completeInk.size() << "DPR" << dpr;
            const QString file = QStringLiteral("settings-font-complete-%1-%2.png")
                                     .arg(size)
                                     .arg(text == QStringLiteral("H")         ? 0
                                          : text.startsWith(QLatin1Char('S')) ? 1
                                                                              : 2);
            QVERIFY(rendered.scaled(rendered.size() * 4)
                        .save(QDir(notex::test::testArtifactDirectory()).filePath(file)));
        }
    }
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-font-editor-complete.png"))));
}
void SettingsPageTests::fontLabelsHaveNoUnderlines() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] { setAnimationsEnabled(*qApp, animations); });
    setAnimationsEnabled(*qApp, false);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto* page = window.settingsPage();
    page->editFont(QStringLiteral("Шрифт"), defaultSegoeFont(16), Qt::black,
                   [](const QFont&, const QColor&) {});
    auto* editor = page->findChild<LogicalPixelFontEditor*>();
    QVERIFY(editor && editor->isVisible());
    QCoreApplication::processEvents();

    QList<QLabel*> labels;
    for (auto* label : editor->findChildren<QLabel*>())
        if (label->buddy() && label->isVisible())
            labels.append(label);
    QCOMPARE(labels.size(), 5);

    const auto capture = [&] { return window.grab().toImage(); };
    const auto normal = capture();
    QTest::keyPress(editor, Qt::Key_Alt, Qt::AltModifier);
    const auto withAlt = capture();
    QTest::keyRelease(editor, Qt::Key_Alt, Qt::AltModifier);
    QVERIFY(withAlt.save(QDir(notex::test::testArtifactDirectory())
                             .filePath(QStringLiteral("font-labels-with-alt.png"))));

    // Сравниваем отрисованные подписи с теми же подписями без мнемоник.
    for (auto* label : labels)
        label->setText(label->text().remove(QLatin1Char('&')));
    QCoreApplication::processEvents();
    const auto plain = capture();
    const qreal dpr = plain.devicePixelRatio();
    for (const auto* label : labels) {
        const QPoint origin = label->mapTo(&window, QPoint());
        const QRect bounds(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                           qRound(label->width() * dpr), qRound(label->height() * dpr));
        QCOMPARE(normal.copy(bounds), plain.copy(bounds));
        QCOMPARE(withAlt.copy(bounds), plain.copy(bounds));
    }
}
void SettingsPageTests::fontPreviewUsesSettingsCard() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    const QColor cardBackground = settingsAppearanceColor(QStringLiteral("Карточки.background"));
    setAnimationsEnabled(*qApp, false);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>(QStringLiteral("fontAction"))->trigger();
    auto* editor = window.findChild<LogicalPixelFontEditor*>();
    QVERIFY(editor);
    auto* preview = editor->findChild<QLabel*>(QStringLiteral("fontPreviewLabel"));
    auto* card = editor->findChild<QFrame*>(QStringLiteral("fontPreviewCard"));
    auto* heading = editor->findChild<QLabel*>(QStringLiteral("settingsCardGroupTitle"));
    QVERIFY(preview && card && heading);
    QVERIFY(editor->findChildren<QCheckBox*>().isEmpty());
    QCOMPARE(heading->text(), QStringLiteral("Образец"));
    QCOMPARE(preview->frameShape(), QFrame::NoFrame);
    const QString sample = preview->text();
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (int width : {680, 1040}) {
        window.resize(width, 760);
        for (int size : {16, 32}) {
            auto font = editor->currentFont();
            font.setPixelSize(size);
            editor->setCurrentFont(font);
            editor->setCurrentColor(QColor("#183b65"));
            QTRY_COMPARE(card->height(), 96);
            QCOMPARE(preview->y(), 10);
            QCOMPARE(card->height() - preview->geometry().bottom() - 1, 10);
            QCOMPARE(preview->x(), 16);
            QCOMPARE(card->width() - preview->geometry().right() - 1, 16);
            QCOMPARE(heading->font(),
                     settingsAppearanceValue(*qApp, QStringLiteral("Карточки.groupTitleFont"))
                         .value<QFont>());
            QCOMPARE(heading->mapTo(&window, QPoint()).x(), card->mapTo(&window, QPoint()).x());
            const auto frame = window.grab().toImage();
            const qreal dpr = frame.devicePixelRatio();
            const auto origin = card->mapTo(&window, QPoint());
            QCOMPARE(
                frame.pixelColor(qRound((origin.x() + 20) * dpr), qRound((origin.y() + 20) * dpr)),
                cardBackground);
            QCOMPARE(
                frame.pixelColor(qRound((origin.x() + 10) * dpr), qRound((origin.y() + 20) * dpr)),
                cardBackground);
            qInfo() << "FONT_PREVIEW_CARD" << width << size << "height" << 96 * dpr << "padding"
                    << 16 * dpr << 10 * dpr << "physical px; DPR" << dpr;
            QVERIFY(frame.save(artifacts.filePath(
                QStringLiteral("font-preview-card-%1-%2.png").arg(width).arg(size))));
            const auto bounds = QRectF(origin, card->size());
            QVERIFY(frame
                        .copy(qRound(bounds.x() * dpr), qRound(bounds.y() * dpr),
                              qRound(bounds.width() * dpr), qRound(bounds.height() * dpr))
                        .scaled(QSize(qRound(bounds.width() * dpr * 3),
                                      qRound(bounds.height() * dpr * 3)))
                        .save(artifacts.filePath(
                            QStringLiteral("font-preview-detail-%1-%2.png").arg(width).arg(size))));
        }
    }
    setSettingsAppearanceValue(*qApp, QStringLiteral("Карточки.background"), QColor("#e5f2ff"));
    auto titleFont = heading->font();
    titleFont.setPixelSize(24);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Карточки.groupTitleFont"), titleFont);
    QTRY_COMPARE(heading->font().pixelSize(), 24);
    QTRY_COMPARE(card->height(), 96);
    for (const auto& text :
         {QStringLiteral("H"), sample, QStringLiteral("Образец шрифта: руф gy")}) {
        preview->setText(text);
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto origin = preview->mapTo(&window, QPoint());
        QCOMPARE(frame.pixelColor(qRound((origin.x() + 2) * dpr), qRound((origin.y() + 2) * dpr)),
                 QColor("#e5f2ff"));
    }
    QVERIFY(window.grab().save(artifacts.filePath(QStringLiteral("font-preview-custom.png"))));
}

void SettingsPageTests::nestedSectionsHaveSeparateCards() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* outer =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    page->openSection(outer);
    auto* content = outer->content();
    const auto sections =
        content->findChildren<SettingsSection*>(QString(), Qt::FindDirectChildrenOnly);
    QVERIFY(sections.size() > 2);
    auto* first = sections.at(0);
    auto* second = sections.at(1);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.cardSpacing"), 8);
    QTRY_COMPARE(second->y() - first->geometry().bottom() - 1, 8);
    auto* scroll = page->findChild<QScrollArea*>(outer->objectName() + QStringLiteral("Page"));
    QVERIFY(scroll);
    scroll->ensureWidgetVisible(second, 0, 50);
    const auto frame = window.grab().toImage();
    const qreal dpr = frame.devicePixelRatio();
    const auto gap = second->mapTo(&window, QPoint(second->width() / 2, -4));
    QCOMPARE(frame.pixelColor(qRound(gap.x() * dpr), qRound(gap.y() * dpr)),
             appearanceColor(*qApp, AppearanceColorRole::SettingsBackground));
    QVERIFY(frame.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("settings-navigation-separate-cards.png"))));
}
void SettingsPageTests::pagesKeepBottomCardSpacing() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    // У страницы и карточек одинаковый фон по умолчанию.
    const QColor pageBackground("#e0eef4");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.pageBackground"), pageBackground);
    setAnimationsEnabled(*qApp, false);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 500);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* categories = page->findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    auto* outer =
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    const QDir artifacts(notex::test::testArtifactDirectory());
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Карточки.resetSpacing")), 10);
    for (const int spacing : {6, 13}) {
        setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.cardSpacing"), spacing);
        const int resetSpacing = spacing == 6 ? 10 : 23;
        setSettingsAppearanceValue(*qApp, QStringLiteral("Карточки.resetSpacing"), resetSpacing);
        for (int target = 0; target < 3; ++target) {
            QScrollArea* scroll = nullptr;
            QWidget* last = nullptr;
            if (target == 0) {
                page->returnToCategory();
                page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"))
                    ->setCurrentRow(categories->count() - 1);
                scroll = qobject_cast<QScrollArea*>(categories->currentWidget());
                last = page->findChild<QWidget*>(QStringLiteral("settingsChangesPage"));
            } else {
                page->openSection(outer);
                if (target == 1) {
                    last = page->findChild<QPushButton*>(QStringLiteral("settingsThemeResetAll"));
                } else {
                    auto* group = page->findChild<SettingsSection*>(
                        QStringLiteral("settingsTheme_ОбщиеSection"));
                    page->openSection(group);
                }
                scroll = page->findChild<QScrollArea*>(page->currentSection()->objectName() +
                                                       QStringLiteral("Page"));
                if (target == 2) {
                    last =
                        page->findChild<QPushButton*>(QStringLiteral("settingsThemeReset_Общие"));
                }
            }
            QVERIFY(scroll && last);
            if (target > 0) {
                auto* reset = last;
                last = reset->parentWidget();
                QCOMPARE(last->objectName(), QStringLiteral("settingsResetCard"));
                auto* form = last->findChild<QFormLayout*>();
                QVERIFY(form);
                auto* label = form->labelForField(reset);
                QVERIFY(label);
                QTRY_VERIFY(label->geometry().right() < reset->geometry().left());
                auto* resetGroup = last->parentWidget();
                auto* cards = resetGroup->parentWidget()->layout();
                QWidget* previous = nullptr;
                for (int i = 0; i < cards->count(); ++i)
                    if (auto* pair = cards->itemAt(i)->layout();
                        pair && pair->indexOf(resetGroup) >= 0) {
                        previous = pair->itemAt(0)->widget();
                        break;
                    }
                QVERIFY(previous);
                QTRY_COMPARE(last->mapTo(&window, QPoint()).y() -
                                 previous->mapTo(&window, QPoint(0, previous->height())).y(),
                             resetSpacing);
            }
            QTRY_VERIFY(scroll->verticalScrollBar()->maximum() > 0);
            scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
            const auto gap = [&] {
                scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
                return scroll->viewport()->height() -
                       last->mapTo(scroll->viewport(), QPoint(0, last->height())).y();
            };
            QTest::qWait(40);
            QTRY_COMPARE(gap(), 14);
            const QImage frame = window.grab().toImage();
            const qreal dpr = frame.devicePixelRatio();
            const QPoint edge = last->mapTo(&window, QPoint(last->width() / 2, last->height()));
            const QPoint bottom =
                scroll->viewport()->mapTo(&window, QPoint(0, scroll->viewport()->height()));
            const int first = qRound(edge.y() * dpr), end = qRound(bottom.y() * dpr);
            const int x = qRound(edge.x() * dpr);
            for (int y = first; y < end; ++y)
                QCOMPARE(frame.pixelColor(x, y), pageBackground);
            QVERIFY(frame.pixelColor(x, first - qCeil(dpr)) != pageBackground);
            qInfo() << "SETTINGS_BOTTOM_GAP" << target << 14 << "logical px;" << end - first
                    << "physical px; DPR" << dpr;
            const QString name =
                QStringLiteral("settings-bottom-gap-%1-%2.png").arg(target).arg(spacing);
            QVERIFY(frame.save(artifacts.filePath(name)));
            QVERIFY(frame.copy(qMax(0, x - 120), qMax(0, first - 60), 240, end - first + 60)
                        .scaled(960, (end - first + 60) * 4)
                        .save(artifacts.filePath(QStringLiteral("zoom-") + name)));
        }
    }
}

void SettingsPageTests::textSelectionsAndSearchClearHover() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.findChild<QAction*>(QStringLiteral("wordWrapAction"))->setChecked(true);
    window.resize(1040, 700);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    search->setText(QStringLiteral("Дополнительная инструкция"));
    auto* results = page->findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    QCOMPARE(results->count(), 1);
    QVERIFY(
        results->item(0)->text().endsWith(QStringLiteral("Для разработчиков → Список изменений")));
    emit results->itemActivated(results->item(0));
    auto* instruction =
        page->findChild<QCheckBox*>(QStringLiteral("settingsChangesAdditionalInstructionCheckBox"));
    QVERIFY(instruction && instruction->isVisible());
    auto* report = page->findChild<QTextEdit*>(QStringLiteral("settingsChangesText"));
    report->setFocus();
    report->selectAll();
    page->showChanges();
    const auto hasColor = [&window](QWidget* widget, const QColor& color) {
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QPoint origin = widget->mapTo(&window, QPoint());
        const auto image =
            frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                       qRound(widget->width() * dpr), qRound(widget->height() * dpr));
        int count = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                count += image.pixelColor(x, y) == color ? 1 : 0;
        return count > 10;
    };
    QTRY_VERIFY(hasColor(report, QColor("#9c82ec")));
    addAppearanceFixtures(page);
    page->openSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    auto* field = page->findChild<QLineEdit*>(QStringLiteral("settingsThemeSampleField"));
    QVERIFY(field);
    field->setText(QStringLiteral("Текст поля"));
    field->setFocus();
    field->selectAll();
    QTRY_VERIFY(hasColor(field, QColor("#9c82ec")));
    search->setText(QStringLiteral("Текст поиска"));
    search->setFocus();
    search->selectAll();
    QTRY_VERIFY(hasColor(search, QColor("#cfe4ff")));
    auto* clear = search->findChild<QToolButton*>();
    QVERIFY(clear && clear->isVisible());
    window.activateWindow();
    QTRY_VERIFY(window.isActiveWindow());
    QVERIFY(!settingsAppearanceHoverEnabled(QStringLiteral("Поиск")));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.hover"), QColor("#ff00ff"));
    for (const auto& color : {QColor("#e4e4e4"), QColor("#badcfe")}) {
        setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.clearHover"), color);
        // Проверяем получателя в тестируемом окне. Глобальный widgetAt возвращает
        // nullptr, когда поверх экрана есть чужое окно или часть окна вне экрана.
        QTest::mouseMove(window.windowHandle(), QPoint(300, 300));
        QTRY_VERIFY(!clear->underMouse());
        QTRY_COMPARE(window.childAt(clear->mapTo(&window, clear->rect().center())), clear);
        QTest::mouseMove(window.windowHandle(), clear->mapTo(&window, clear->rect().center()));
        QTRY_VERIFY(clear->underMouse());
        QTRY_VERIFY(hasColor(clear, color));
        QVERIFY(window.grab().save(
            QDir(notex::test::testArtifactDirectory())
                .filePath(QStringLiteral("settings-clear-hover-%1.png").arg(color.name().mid(1)))));
        QVERIFY(!hasColor(clear, QColor("#ff00ff")));
    }
    resetSettingsAppearance(*qApp, QStringLiteral("Поиск"));
    QTRY_VERIFY(hasColor(clear, QColor("#e4e4e4")));
    QVERIFY(
        window.grab().save(QDir(notex::test::testArtifactDirectory())
                               .filePath(QStringLiteral("settings-selection-clear-hover.png"))));
    QTest::mouseClick(clear, Qt::LeftButton);
    QVERIFY(search->text().isEmpty());
}

void SettingsPageTests::sectionCardsHighlightStates() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    setAnimationsEnabled(*qApp, false);
    const QColor hover("#2682c6"), focus("#8844aa");
    const auto group = QStringLiteral("Заголовки карточек.");
    setSettingsAppearanceValue(*qApp, group + QStringLiteral("hover"), hover);
    setSettingsAppearanceValue(*qApp, group + QStringLiteral("focus"), focus);
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    auto* pages = page->findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    QVERIFY(categories && pages && search);
    const QDir artifacts(notex::test::testArtifactDirectory());
    auto* ordinaryCard = pages->widget(pages->count() - 1)->findChild<SettingsCard*>();
    QVERIFY(ordinaryCard);
    QHash<int, QString> groupNames{
        {kAppearanceRow + 1, QStringLiteral("settingsEditorOptionsCard")},
        {kAppearanceRow + 3, QStringLiteral("settingsWindowOptionsCard")},
    };
    const qreal dpr = window.devicePixelRatioF();
    const int stroke = qRound(dpr);
    const int lineHeight = qMax(1, qRound(dpr));
    const auto boundsIn = [](const QImage& frame, const QRect& area, auto matches) {
        QRect result;
        for (int y = area.top(); y <= area.bottom(); ++y)
            for (int x = area.left(); x <= area.right(); ++x)
                if (matches(frame.pixelColor(x, y)))
                    result |= QRect(x, y, 1, 1);
        return result;
    };
    const auto viewPixels = [&](const QWidget& widget) {
        const auto first = widget.mapTo(&window, QPoint());
        const auto end = first + QPoint(widget.width(), widget.height());
        return QRect(QPoint(qRound(first.x() * dpr), qRound(first.y() * dpr)),
                     QPoint(qRound(end.x() * dpr) - 1, qRound(end.y() * dpr) - 1));
    };
    const auto textInk = [](const QImage& visible, const QImage& hidden, const QRect& area) {
        QRect result;
        for (int y = area.top(); y <= area.bottom(); ++y)
            for (int x = area.left(); x <= area.right(); ++x)
                if (visible.pixel(x, y) != hidden.pixel(x, y))
                    result |= QRect(x, y, 1, 1);
        return result;
    };
    const auto checkCardGeometry = [&](QWidget& surface, const QList<SettingsCard*>& rows,
                                       bool listOpen, QRect& frame, QList<int>& separators) {
        search->setFocus();
        QTest::mouseMove(window.windowHandle(), search->mapTo(&window, search->rect().center()));
        const auto shot = window.grab().toImage();
        const auto titleKey = group + QStringLiteral("text");
        const auto descriptionKey = QStringLiteral("Карточки.descriptionText");
        const auto titleColor = settingsAppearanceColor(titleKey);
        const auto descriptionColor = settingsAppearanceColor(descriptionKey);
        setSettingsAppearanceValue(*qApp, titleKey, QColor(Qt::transparent));
        const auto withoutTitle = window.grab().toImage();
        setSettingsAppearanceValue(*qApp, descriptionKey, QColor(Qt::transparent));
        const auto withoutText = window.grab().toImage();
        setSettingsAppearanceValue(*qApp, titleKey, titleColor);
        setSettingsAppearanceValue(*qApp, descriptionKey, descriptionColor);
        frame = viewPixels(surface);
        QVERIFY(shot.rect().contains(frame));
        const auto borderColor =
            settingsAppearanceColor(QStringLiteral("Результаты поиска.border"));
        const auto separatorColor = settingsAppearanceColor(QStringLiteral("Карточки.separator"));
        const auto border =
            boundsIn(shot, QRect(frame.center().x(), frame.top(), 1, frame.height()),
                     [&](QColor pixel) { return pixel == borderColor; });
        QVERIFY(!border.isEmpty());
        QCOMPARE(border.top(), frame.top());
        frame.setBottom(border.bottom());
        const auto inside = frame.adjusted(stroke, stroke, -stroke, -stroke);
        constexpr int sidePadding = 24;
        const int left = inside.left() + sidePadding;
        const int right = inside.right() - sidePadding;
        QVERIFY(left < right);
        const int middle = inside.center().x();
        for (int y = inside.top(); y <= inside.bottom(); ++y) {
            if (shot.pixelColor(middle, y) != separatorColor ||
                shot.pixelColor(left, y) != separatorColor ||
                shot.pixelColor(right, y) != separatorColor)
                continue;
            // Рамка может совпадать цветом с линией. Измеряем только внутри неё.
            const auto line = boundsIn(shot, QRect(inside.left(), y, inside.width(), 1),
                                       [&](QColor pixel) { return pixel == separatorColor; });
            QCOMPARE(line.left(), left);
            QCOMPARE(line.right(), right);
            if (separators.isEmpty() || y >= separators.constLast() + lineHeight)
                separators.append(y);
        }
        QCOMPARE(separators.size(), rows.size() - (listOpen ? 0 : 1));
        const auto background =
            settingsAppearanceColor(QStringLiteral("Результаты поиска.background"));
        for (int i = 0; i < rows.size(); ++i) {
            const auto* heading = rows.at(i)->heading();
            const int top = i > 0 ? separators.at(i - 1) + lineHeight : inside.top();
            const int end = i < separators.size() ? separators.at(i) : inside.bottom() + 1;
            const QRect labelArea(inside.left(), top, inside.width(), end - top);
            const auto title = textInk(shot, withoutTitle, labelArea);
            QVERIFY(!title.isEmpty());
            const auto description = textInk(withoutTitle, withoutText, labelArea);
            QCOMPARE(description.isEmpty(), heading->accessibleDescription().isEmpty());
            const auto& ink = description.isEmpty() ? title : description;
            const auto& signedText = description.isEmpty() ? shot : withoutTitle;
            const auto& blank = description.isEmpty() ? withoutTitle : withoutText;
            // Конечные буквы подписей служат опорой для основной нижней кромки.
            auto lastLine = labelArea;
            lastLine.setTop(qMax(ink.top(), ink.bottom() - qRound(8 * dpr)));
            lastLine.setBottom(ink.bottom());
            const auto lastLineInk = textInk(signedText, blank, lastLine);
            QVERIFY(!lastLineInk.isEmpty());
            lastLine.setRight(lastLineInk.right());
            const int tailWidth =
                heading->accessibleDescription().endsWith(QLatin1Char('.')) ? 2 : 7;
            lastLine.setLeft(qMax(lastLineInk.left(), lastLine.right() - qRound(tailWidth * dpr)));
            const auto mainEnd = textInk(signedText, blank, lastLine);
            QVERIFY(!mainEnd.isEmpty());
            qInfo() << "Card text gaps DPR" << dpr << heading->text() << "description"
                    << !description.isEmpty() << "left, top, bottom" << title.left() - inside.left()
                    << title.top() - top << end - mainEnd.bottom() - 1;
            QCOMPARE(title.left(), left);
            if (!description.isEmpty())
                QCOMPARE(description.left(), left);
            const int verticalPadding = description.isEmpty() ? 28 : 22;
            QCOMPARE(title.top() - top, verticalPadding);
            QCOMPARE(end - mainEnd.bottom() - 1, verticalPadding);
            if (qobject_cast<QCheckBox*>(heading->focusProxy())) {
                // Край круглой дорожки может состоять только из сглаженных пикселей.
                const int trackWidth = qRound(36 * dpr);
                const auto track = boundsIn(
                    shot, QRect(right - trackWidth - 3, top + 8, trackWidth + 7, end - top - 16),
                    [&](QColor c) { return c != background; });
                QVERIFY(!track.isEmpty());
                QCOMPARE(track.right(), right);
                QVERIFY(qAbs(track.top() + track.bottom() - top - (end - 1)) <= 1);
            } else if (auto* combo = qobject_cast<QComboBox*>(heading->focusProxy())) {
                const int center = viewPixels(*combo).center().x();
                const auto color =
                    settingsAppearanceColor(QStringLiteral("Выпадающие списки.border"));
                const auto field = boundsIn(shot, QRect(center, top, 1, end - top),
                                            [&](QColor pixel) { return pixel == color; });
                QVERIFY(!field.isEmpty());
                const int above = field.top() - top;
                const int below = end - field.bottom() - 1;
                qInfo() << "Combo vertical gaps DPR" << dpr << above << below;
                QVERIFY(qAbs(above - below) <= (above + below) % 2);
            }
        }
    };
    for (const auto& [category, collapse] :
         {std::pair{pages->count() - 1, false}, std::pair{kAppearanceRow + 1, false},
          std::pair{kAppearanceRow + 2, false}, std::pair{kAppearanceRow + 2, true},
          std::pair{kAppearanceRow + 3, false}, std::pair{kAppearanceRow + 4, false}}) {
        categories->setCurrentRow(category);
        auto* categoryPage = pages->widget(category);
        auto* card = categoryPage->findChild<SettingsCard*>();
        QWidget* groupSurface = nullptr;
        QRect groupSurfacePixels;
        int groupSeparatorPixels = 0;
        QList<SettingsCard*> groupedRows;
        QList<int> groupSeparatorTops;
        if (groupNames.contains(category)) {
            groupSurface = categoryPage->findChild<QWidget*>(groupNames.value(category));
            QVERIFY(groupSurface);
            QTRY_COMPARE(groupSurface->width(), ordinaryCard->width());
            auto rows = groupSurface->findChildren<SettingsCard*>();
            QCOMPARE(rows.size(), category == kAppearanceRow + 4 ? 2 : 3);
            if (category == kAppearanceRow + 1) {
                auto* title = groupSurface->parentWidget()->findChild<QLabel*>(
                    QStringLiteral("settingsCardGroupTitle"));
                QVERIFY(title);
                QCOMPARE(title->text(), QStringLiteral("Отображение текста"));
            }
            const auto rowTop = [groupSurface](const QWidget* row) {
                return row->mapTo(groupSurface, QPoint()).y();
            };
            std::sort(rows.begin(), rows.end(),
                      [&](const auto* a, const auto* b) { return rowTop(a) < rowTop(b); });
            groupedRows = rows;
            QTRY_VERIFY(groupSurface->isVisible());
            checkCardGeometry(*groupSurface, groupedRows, false, groupSurfacePixels,
                              groupSeparatorTops);
            groupSeparatorPixels = lineHeight;
            QVERIFY(groupSeparatorTops.size() == rows.size() - 1);
            if (category == kAppearanceRow + 3)
                QCOMPARE(
                    rows.at(1)->heading()->accessibleDescription(),
                    QStringLiteral("При открытии из проводника NoteX откроет файл в новом окне."));
            qInfo() << groupNames.value(category) << "DPR" << dpr << "card size"
                    << groupSurface->size() << "rows" << rows.size();
            card = rows.constLast();
        }
        QVERIFY(card);
        auto* button = card->heading();
        QTRY_VERIFY(card->isVisible());
        if (collapse) {
            button->setChecked(false);
            QTRY_COMPARE(card->height(), button->height() + 2);
        }
        QTRY_VERIFY(button->height() >= button->heightForWidth(button->width()));
        search->setFocus();
        QTest::mouseMove(window.windowHandle(), search->mapTo(&window, search->rect().center()));
        setSettingsAppearanceValue(*qApp, group + QStringLiteral("hoverEnabled"), true);
        auto cardPixels = viewPixels(*card);
        QList<int> listSeparators;
        if (category == kAppearanceRow + 2 || (category == kAppearanceRow + 4 && !groupSurface)) {
            const bool listOpen = category == kAppearanceRow + 2 && !collapse;
            checkCardGeometry(*card, {card}, listOpen, cardPixels, listSeparators);
            QCOMPARE(listSeparators.size(), listOpen ? 1 : 0);
        }
        const int border = stroke;
        constexpr int visibleGap = 6;
        const int inset = border + (category == kAppearanceRow + 2 ? visibleGap : 0);
        QRect expected = cardPixels.adjusted(inset, inset, -inset, -inset);
        if (!listSeparators.isEmpty())
            expected.setBottom(listSeparators.constFirst() - 1 - visibleGap);
        const auto scan = groupSurface ? groupSurfacePixels : cardPixels;
        if (groupSurface) {
            expected = groupSurfacePixels.adjusted(border + visibleGap, border + visibleGap,
                                                   -border - visibleGap, -border - visibleGap);
            if (!groupSeparatorTops.isEmpty())
                expected.setTop(groupSeparatorTops.constLast() + groupSeparatorPixels + visibleGap);
        }
        const auto bounds = [&](const QColor& color) {
            const auto frame = window.grab().toImage();
            QRect pixels;
            for (int y = scan.top(); y <= scan.bottom(); ++y)
                for (int x = scan.left(); x <= scan.right(); ++x)
                    if (frame.pixelColor(x, y) == color)
                        pixels |= QRect(x, y, 1, 1);
            return pixels;
        };
        QCOMPARE(bounds(hover), QRect());
        QTest::mouseMove(window.windowHandle(), button->mapTo(&window, button->rect().center()));
        QTRY_COMPARE(bounds(hover), expected);
        qInfo() << "Card highlight" << category << "collapsed" << collapse << "DPR" << dpr
                << "physical insets" << expected.left() - cardPixels.left()
                << cardPixels.right() - expected.right() << expected.top() - cardPixels.top()
                << scan.bottom() - expected.bottom();
        QVERIFY(window.grab().save(
            artifacts.filePath(QStringLiteral("settings-card-highlight-%1%2.png")
                                   .arg(category)
                                   .arg(collapse ? QStringLiteral("-collapsed") : QString()))));
        setSettingsAppearanceValue(*qApp, group + QStringLiteral("hoverEnabled"), false);
        QTRY_COMPARE(bounds(hover), QRect());
        button->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(button->hasFocus());
        QTRY_COMPARE(bounds(focus), expected);
        if (groupSurface) {
            for (int i = 0; i < groupedRows.size(); ++i) {
                auto* rowButton = groupedRows.at(i)->heading();
                rowButton->setFocus(Qt::TabFocusReason);
                QTRY_VERIFY(rowButton->hasFocus());
                const QRect highlighted = bounds(focus);
                const int left = highlighted.left() - groupSurfacePixels.left() - border;
                const int right = groupSurfacePixels.right() - highlighted.right() - border;
                const int top = i > 0 ? groupSeparatorTops.at(i - 1) + groupSeparatorPixels
                                      : groupSurfacePixels.top() + border;
                const int rowEnd = i < groupSeparatorTops.size()
                                       ? groupSeparatorTops.at(i)
                                       : groupSurfacePixels.bottom() + 1 - border;
                const int above = highlighted.top() - top;
                const int below = rowEnd - highlighted.bottom() - 1;
                qInfo() << "Visible highlight gaps DPR" << dpr << category << i << left << right
                        << above << below;
                QCOMPARE(left, visibleGap);
                QCOMPARE(right, visibleGap);
                QCOMPARE(above, visibleGap);
                QCOMPARE(below, visibleGap);
            }
            if (category == kAppearanceRow + 3) {
                auto* heading = groupedRows.at(1)->heading();
                auto* toggle = qobject_cast<QCheckBox*>(heading->focusProxy());
                QVERIFY(toggle);
                const bool before = toggle->isChecked();
                const QPoint labelPoint(35, heading->height() / 2);
                QTest::mouseClick(heading, Qt::LeftButton, Qt::NoModifier, labelPoint);
                QCOMPARE(toggle->isChecked(), !before);
                QTest::mouseClick(heading, Qt::LeftButton, Qt::NoModifier, labelPoint);
                QCOMPARE(toggle->isChecked(), before);
            }
        }
    }

    for (const int category : {kAppearanceRow + 1, kAppearanceRow + 4}) {
        categories->setCurrentRow(category);
        auto* currentPage = pages->currentWidget();
        auto* control = currentPage->findChild<QWidget*>(
            category == kAppearanceRow + 1 ? QStringLiteral("smartCopyCheckBox")
                                           : QStringLiteral("settingsMenuVisibilityButton"));
        QVERIFY(control);
        auto* heading = control->parentWidget();
        auto* firstCard = qobject_cast<SettingsCard*>(
            category == kAppearanceRow + 1 ? heading->parentWidget() : heading);
        auto* scrollCard =
            currentPage->findChild<SettingsSection*>(QStringLiteral("settingsScrollButtonSection"));
        QVERIFY(firstCard);
        for (auto* card : {firstCard, static_cast<SettingsCard*>(scrollCard)}) {
            if (!card)
                continue;
            QRect frame;
            QList<int> separators;
            checkCardGeometry(*card, {card}, false, frame, separators);
            card->heading()->setFocus(Qt::TabFocusReason);
            const auto fill =
                boundsIn(window.grab().toImage(), frame, [&](QColor c) { return c == focus; });
            QCOMPARE(fill, frame.adjusted(stroke, stroke, -stroke, -stroke));
        }
    }

    window.resize(680, 760);
    auto headingFont = settingsAppearanceFont(QStringLiteral("Заголовки карточек"));
    headingFont.setPixelSize(24);
    setSettingsAppearanceValue(*qApp, group + QStringLiteral("font"), headingFont);
    for (auto it = groupNames.cbegin(); it != groupNames.cend(); ++it) {
        categories->setCurrentRow(it.key());
        auto* surface = pages->currentWidget()->findChild<QWidget*>(it.value());
        QVERIFY(surface);
        QTRY_VERIFY(surface->isVisible());
        auto rows = surface->findChildren<SettingsCard*>();
        std::sort(rows.begin(), rows.end(), [surface](const auto* a, const auto* b) {
            return a->mapTo(surface, QPoint()).y() < b->mapTo(surface, QPoint()).y();
        });
        for (auto* row : rows) {
            auto* heading = row->heading();
            QTRY_COMPARE(heading->font().pixelSize(), 24);
            QTRY_VERIFY(heading->height() >= heading->heightForWidth(heading->width()));
            QVERIFY(heading->rect().contains(heading->focusProxy()->geometry()));
        }
        QRect frame;
        QList<int> separators;
        checkCardGeometry(*surface, rows, false, frame, separators);
        QVERIFY(window.grab().save(
            artifacts.filePath(QStringLiteral("settings-card-compact-%1.png").arg(it.key()))));
    }
}
void SettingsPageTests::categoryNavigationFadesUniformly() {
    const auto role = AnimationRole::SettingsCardHover;
    const auto previous = animationSettings(*qApp, role);
    const bool enabled = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([&] {
        resetSettingsAppearance(*qApp);
        setAnimationSettings(*qApp, role, previous);
        setAnimationsEnabled(*qApp, enabled);
    });
    resetSettingsAppearance(*qApp);
    setAnimationSettings(*qApp, role, defaultAnimationSettings(*qApp, role));
    setAnimationsEnabled(*qApp, true);
    const QColor normal("#e4e4e4"), hover("#2682c6"), halfway("#85b3d5");
    const auto group = QStringLiteral("Категории");
    setSettingsAppearanceValue(*qApp, group + QStringLiteral(".background"), normal);
    setSettingsAppearanceValue(*qApp, group + QStringLiteral(".hover"), hover);

    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    QVERIFY(search);
    search->setFocus();
    auto moveTo = [&](QWidget* widget, const QPoint& point) {
        QTest::mouseMove(window.windowHandle(), widget->mapTo(&window, point));
    };
    moveTo(search, search->rect().center());

    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    QVERIFY(categories);
    auto* surface = categories->viewport();
    auto* animationParent = categories->itemDelegate();
    const auto bounds = categories->visualItemRect(categories->item(1));
    QVERIFY(!bounds.isEmpty());
    const int sampleX = bounds.left() + 31;
    const int topY = bounds.top() + bounds.height() / 4;
    const int bottomY = bounds.bottom() - bounds.height() / 4;
    const auto pixel = [&](const QImage& frame, int y) {
        const auto p = surface->mapTo(&window, QPoint(sampleX, y));
        const auto dpr = frame.devicePixelRatio();
        return frame.pixelColor(qRound(p.x() * dpr), qRound(p.y() * dpr));
    };
    const auto checkFrame = [&](const char* state, const QColor& expected) {
        const auto frame = window.grab().toImage();
        const auto dpr = frame.devicePixelRatio();
        const auto origin = surface->mapTo(&window, bounds.topLeft());
        const auto fragment =
            frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                       qRound(bounds.width() * dpr), qRound(bounds.height() * dpr));
        QVERIFY(fragment.save(QDir(notex::test::testArtifactDirectory())
                                  .filePath(QStringLiteral("settings-card-hover-%1-%2.png")
                                                .arg(QString::fromLatin1(QTest::currentDataTag()),
                                                     QString::fromLatin1(state)))));
        QCOMPARE(pixel(frame, topY), expected);
        QCOMPARE(pixel(frame, bottomY), expected);
        qInfo() << "SETTINGS_CARD_HOVER" << state << expected.name() << "DPR" << dpr;
    };
    checkFrame("idle", normal);
    moveTo(surface, QPoint(sampleX, topY));
    const auto first = window.grab().toImage();
    QVERIFY(pixel(first, topY) != hover);
    QCOMPARE(pixel(first, topY), pixel(first, bottomY));
    auto* animation = animationParent->findChild<QVariantAnimation*>(
        QStringLiteral("settingsCardHoverAnimation"));
    QVERIFY(animation);
    QCOMPARE(animation->duration(), 50);
    QCOMPARE(animation->state(), QAbstractAnimation::Running);
    animation->pause();
    animation->setCurrentTime(12);
    const auto early = window.grab().toImage();
    QVERIFY(pixel(early, topY).red() > halfway.red());
    QVERIFY(pixel(early, topY).red() < normal.red());
    QCOMPARE(pixel(early, topY), pixel(early, bottomY));
    animation->setCurrentTime(25);
    checkFrame("midpoint", halfway);

    moveTo(search, search->rect().center());
    QCOMPARE(animation->state(), QAbstractAnimation::Running);
    QCOMPARE(animation->duration(), 25);
    animation->setCurrentTime(0);
    checkFrame("reversed", halfway);
    animation->setCurrentTime(animation->duration());
    checkFrame("left", normal);

    moveTo(surface, QPoint(sampleX, bottomY));
    animation->setCurrentTime(animation->duration());
    checkFrame("hovered", hover);
    setAnimationsEnabled(*qApp, false);
    moveTo(search, search->rect().center());
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QCOMPARE(pixel(window.grab().toImage(), topY), normal);
    moveTo(surface, QPoint(sampleX, topY));
    QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    QCOMPARE(pixel(window.grab().toImage(), bottomY), hover);
}
void SettingsPageTests::smallerBackArrowKeepsPosition() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* back = window.findChild<QPushButton*>(QStringLiteral("settingsBackButton"));
    auto* bar = window.findChild<TitleBar*>();
    QCOMPARE(back->mapTo(bar, QPoint()), QPoint());
    QCOMPARE(back->size(), QSize(40, 40));
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Стрелка возврата.size")), 12);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Стрелка возврата.borderEnabled"), false);
    const auto capture = [&] {
        QTest::qWait(50);
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto origin = back->mapTo(&window, QPoint());
        return frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr), qRound(40 * dpr),
                          qRound(40 * dpr));
    };
    setSettingsAppearanceValue(*qApp, QStringLiteral("Стрелка возврата.text"),
                               QColor(Qt::transparent));
    const auto blank = capture();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Стрелка возврата.text"), QColor("#414141"));
    const auto smaller = capture();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Стрелка возврата.size"), 14);
    const auto previous = capture();
    const auto inkBounds = [&](const QImage& image) {
        QRect bounds;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixel(x, y) != blank.pixel(x, y))
                    bounds |= QRect(x, y, 1, 1);
        return bounds;
    };
    const auto small = inkBounds(smaller), old = inkBounds(previous);
    QVERIFY(!small.isEmpty());
    QVERIFY(small.width() < old.width());
    QVERIFY(small.height() < old.height());
    const int bottom = smaller.height() - small.bottom() - 1;
    QCOMPARE(small.top(), bottom);
    qInfo() << "SETTINGS_BACK_ARROW" << small << "previous" << old << "DPR"
            << window.devicePixelRatioF();
    QVERIFY(smaller.save(QDir(notex::test::testArtifactDirectory())
                             .filePath(QStringLiteral("settings-smaller-back-arrow.png"))));
}
void SettingsPageTests::backButtonHighlightHasFivePixelInsets() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* back = window.findChild<QPushButton*>(QStringLiteral("settingsBackButton"));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    search->setFocus();
    QCOMPARE(back->mapTo(&window, QPoint()), QPoint());
    QTest::mouseMove(window.windowHandle(), search->mapTo(&window, search->rect().center()));
    QTest::qWait(30);
    QTest::mouseMove(window.windowHandle(), back->mapTo(&window, back->rect().center()));
    QTRY_VERIFY(back->underMouse());
    setSettingsAppearanceValue(*qApp, QStringLiteral("Стрелка возврата.hoverEnabled"), false);
    QTest::qWait(50);
    const auto blank = window.grab().toImage();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Стрелка возврата.hoverEnabled"), true);
    QTest::qWait(50);
    const auto frame = window.grab().toImage();
    const qreal dpr = frame.devicePixelRatio();
    const QRect button(0, 0, qRound(back->width() * dpr), qRound(back->height() * dpr));
    QRect highlight;
    for (int y = button.top(); y <= button.bottom(); ++y)
        for (int x = button.left(); x <= button.right(); ++x)
            if (frame.pixel(x, y) != blank.pixel(x, y))
                highlight |= QRect(x, y, 1, 1);
    QVERIFY(!highlight.isEmpty());
    // Учитываем сглаженные края: при дробном DPR видимый край начинается
    // в физическом пикселе, содержащем границу на расстоянии 5 логических px.
    const int inset = qFloor(5 * dpr);
    QCOMPARE(highlight.left(), inset);
    QCOMPARE(highlight.top(), inset);
    QCOMPARE(button.width() - highlight.right() - 1, inset);
    QCOMPARE(button.height() - highlight.bottom() - 1, inset);
    qInfo() << "SETTINGS_BACK_HIGHLIGHT_INSETS" << highlight.left() << highlight.top()
            << "physical px; logical px" << 5 << "DPR" << dpr;
    const QDir artifacts(notex::test::testArtifactDirectory());
    QVERIFY(frame.save(artifacts.filePath(QStringLiteral("settings-back-highlight.png"))));
    QVERIFY(frame.copy(button)
                .scaled(button.size() * 8)
                .save(artifacts.filePath(QStringLiteral("settings-back-highlight-detail.png"))));
}
void SettingsPageTests::requestedAppearanceDefaults() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    resetSettingsAppearance(*qApp);
    for (const auto& parameter : settingsAppearanceParameters())
        if (parameter.kind == SettingsAppearanceKind::Color)
            QVERIFY2(parameter.initial.value<QColor>() != QColor(25, 25, 25),
                     qPrintable(parameter.key));
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Путь настроек.arrowStroke")), 14);
    QCOMPARE(settingsAppearanceColor(QStringLiteral("Путь настроек.hoveredText")),
             QColor("#1e1e1e"));
    const auto resultKey = [](const char* field) {
        return QStringLiteral("Результаты поиска.") + QLatin1String(field);
    };
    const QVariantMap expected{
        {QStringLiteral("Общие.pageBackground"), QColor("#fafafa")},
        {QStringLiteral("Быстрый выбор цвета.background"), QColor("#fcfcfc")},
        {QStringLiteral("Раскрытые списки.background"), QColor("#fcfcfc")},
        {QStringLiteral("Раскрытые списки.border"), QColor("#e8e8e8")},
        {QStringLiteral("Раскрытые списки.disabled"), QColor("#fcfcfc")},
        {QStringLiteral("Раскрытые списки.glyph"), QColor("#424242")},
        {QStringLiteral("Раскрытые списки.hover"), QColor("#f0f0f0")},
        {QStringLiteral("Раскрытые списки.selected"), QColor("#f0f0f0")},
        {QStringLiteral("Раскрытые списки.panelPadding"), 4},
        {QStringLiteral("Раскрытые списки.radius"), 10},
        {QStringLiteral("Раскрытые списки.shadowIntensity"), 5},
        {QStringLiteral("Раскрытые списки.shadowWidth"), 6},
        {QStringLiteral("Выпадающие списки.border"), QColor("#e8e8e8")},
        {QStringLiteral("Выпадающие списки.glyph"), QColor("#a0a0a0")},
        {QStringLiteral("Выпадающие списки.hover"), QColor("#f2f2f2")},
        {QStringLiteral("Выпадающие списки.selected"), QColor("#f2f2f2")},
        {QStringLiteral("Выпадающие списки.paddingX"), 10},
        {QStringLiteral("Выпадающие списки.paddingY"), 6},
        {QStringLiteral("Выпадающие списки.radius"), 12},
        {QStringLiteral("Кнопки.swatchGap"), 9},
        {QStringLiteral("Кнопки.swatchDividerGap"), 8},
        {QStringLiteral("Кнопки.swatchTextGap"), 8},
        {QStringLiteral("Общие.headerBackground"), QColor("#fafafa")},
        {QStringLiteral("Общие.navigationBackground"), QColor("#00a3dfdf")},
        {QStringLiteral("Общие.contentBackground"), QColor("#00c51212")},
        {QStringLiteral("Общие.marginX"), 10},
        {QStringLiteral("Общие.categoryGap"), 16},
        {QStringLiteral("Общие.scrollBarGap"), 10},
        {QStringLiteral("Категории.border"), QColor("#c8c8c8")},
        {QStringLiteral("Категории.borderEnabled"), false},
        {QStringLiteral("Категории.hover"), QColor("#ededed")},
        {QStringLiteral("Категории.selected"), QColor("#ededed")},
        {QStringLiteral("Категории.iconInset"), 10},
        {QStringLiteral("Категории.iconTextGap"), 10},
        {QStringLiteral("Категории.textInset"), 20},
        {QStringLiteral("Категории.paddingY"), 9},
        {QStringLiteral("Категории.radius"), 10},
        {QStringLiteral("Категории.spacing"), 1},
        {QStringLiteral("Поиск.background"), QColor("#ffffff")},
        {QStringLiteral("Поиск.border"), QColor("#e8e8e8")},
        {QStringLiteral("Поиск.borderEnabled"), false},
        {QStringLiteral("Поиск.hover"), QColor("#d4e6ff")},
        {QStringLiteral("Поиск.shadowEnabled"), true},
        {QStringLiteral("Поиск.shadowWidth"), 3},
        {QStringLiteral("Поиск.shadowIntensity"), 3},
        {QStringLiteral("Поиск.hoverEnabled"), false},
        {QStringLiteral("Поиск.paddingX"), 10},
        {QStringLiteral("Поиск.placeholder"), QColor("#8c8c8c")},
        {QStringLiteral("Поиск.radius"), 12},
        {QStringLiteral("Поиск.height"), 34},
        {QStringLiteral("Результаты поиска.background"), QColor("#fcfcfc")},
        {QStringLiteral("Результаты поиска.border"), QColor("#e8e8e8")},
        {QStringLiteral("Результаты поиска.radius"), 15},
        {QStringLiteral("Результаты поиска.paddingX"), 20},
        {QStringLiteral("Результаты поиска.paddingY"), 16},
        {QStringLiteral("Результаты поиска.separatorInset"), 21},
        {resultKey("separatorHideOnHighlight"), false},
        {QStringLiteral("Результаты поиска.hover"), QColor("#f2f2f2")},
        {QStringLiteral("Результаты поиска.selected"), QColor("#eeeeee")},
        {resultKey("selectedPathText"), QColor("#828282")},
        {resultKey("selectedArrow"), QColor("#a0a0a0")},
        {resultKey("selectedText"), QColor("#434343")},
        {resultKey("emptyFrameEnabled"), false},
        {QStringLiteral("Результаты поиска.arrow"), QColor("#7d7d7d")},
        {QStringLiteral("Результаты поиска.arrowInset"), 21},
        {QStringLiteral("Результаты поиска.highlightInsetX"), 7},
        {QStringLiteral("Результаты поиска.highlightInsetY"), 6},
        {QStringLiteral("Результаты поиска.highlightRadius"), 10},
        {QStringLiteral("Результаты поиска.textGap"), 6},
        {QStringLiteral("Карточки.descriptionGap"), 11},
        {QStringLiteral("Заголовки карточек.paddingY"), 17},
        {QStringLiteral("Поиск.maximumWidth"), 460},
        {QStringLiteral("Раскрытые списки.paddingX"), 6},
        {QStringLiteral("Вертикальная прокрутка.width"), 4},
        {QStringLiteral("Вертикальная прокрутка.hoverWidth"), 8},
        {QStringLiteral("Горизонтальная прокрутка.width"), 4},
        {QStringLiteral("Горизонтальная прокрутка.hoverWidth"), 8},
        {QStringLiteral("Стрелка возврата.size"), 12},
        {QStringLiteral("Стрелка возврата.borderEnabled"), false},
        {QStringLiteral("Стрелка возврата.hover"), QColor("#e8e8e8")},
        {QStringLiteral("Стрелка возврата.paddingX"), 5},
        {QStringLiteral("Стрелка возврата.paddingY"), 5},
        {QStringLiteral("Стрелка возврата.radius"), 10},
        {QStringLiteral("Стрелка возврата.stroke"), 12},
        {QStringLiteral("Стрелка возврата.border"), QColor("#000000")},
        {QStringLiteral("Стрелка возврата.text"), QColor("#282828")},
        {QStringLiteral("Общие.cardSpacing"), 4},
        {QStringLiteral("Карточки.paddingX"), 16},
        {QStringLiteral("Карточки.paddingY"), 10},
        {QStringLiteral("Карточки.background"), QColor("#fafafa")},
        {QStringLiteral("Карточки.border"), QColor("#e4e4e4")},
        {QStringLiteral("Карточки.radius"), 14},
        {QStringLiteral("Карточки.groupTitleBottom"), 16},
        {QStringLiteral("Карточки.groupTitleInset"), 0},
        {QStringLiteral("Карточки.groupTitleTop"), 20},
        {QStringLiteral("Карточки.rowSpacing"), 20},
        {QStringLiteral("Карточки.separatorInset"), 16},
        {QStringLiteral("Кнопки.background"), QColor("#eeeeee")},
        {QStringLiteral("Кнопки.border"), QColor("#efefef")},
        {QStringLiteral("Кнопки.borderEnabled"), false},
        {QStringLiteral("Кнопки.disabled"), QColor("#f5f5f5")},
        {QStringLiteral("Кнопки.hover"), QColor("#e6e6e6")},
        {QStringLiteral("Кнопки.paddingX"), 10},
        {QStringLiteral("Кнопки.paddingY"), 6},
        {QStringLiteral("Кнопки.radius"), 10},
        {QStringLiteral("Поля.border"), QColor("#e4e4e4")},
        {QStringLiteral("Поля.hover"), QColor("#f2f2f2")},
        {QStringLiteral("Поля.paddingX"), 6},
        {QStringLiteral("Поля.paddingY"), 4},
        {QStringLiteral("Поля.radius"), 10},
        {QStringLiteral("Свитчи.focus"), QColor("#6a45d0")},
        {QStringLiteral("Свитчи.checked"), QColor("#5b83ff")},
        {QStringLiteral("Свитчи.checkedHover"), QColor("#456dff")},
        {QStringLiteral("Свитчи.borderEnabled"), false},
        {QStringLiteral("Заголовки карточек.arrow"), QColor("#7d7d7d")},
        {QStringLiteral("Заголовок.text"), QColor("#282828")},
        {QStringLiteral("Кнопки окна.override"), true},
        {QStringLiteral("Кнопки окна.glyph"), QColor("#282828")},
        {QStringLiteral("Кнопки окна.hover"), QColor("#e8e8e8")},
        {QStringLiteral("Поиск.clearGlyph"), QColor("#505050")},
        {QStringLiteral("Поиск.clearGlyphStroke"), 12},
        {QStringLiteral("Поиск.clearPaddingX"), 0},
        {QStringLiteral("Поиск.clearPaddingY"), 0},
        {QStringLiteral("Поиск.clearHover"), QColor("#e4e4e4")},
        {QStringLiteral("Поиск.selection"), QColor("#cfe4ff")},
        {QStringLiteral("Поиск.selectionText"), QColor("#282828")},
        {QStringLiteral("Поля.selection"), QColor("#9c82ec")},
        {QStringLiteral("Отчёт.selection"), QColor("#9c82ec")}};
    for (auto it = expected.cbegin(); it != expected.cend(); ++it) {
        QCOMPARE(settingsAppearanceValue(*qApp, it.key()), it.value());
        setSettingsAppearanceValue(*qApp, it.key(), it.value());
    }
    QCOMPARE(settingsAppearanceFont(QStringLiteral("Заголовок")).pixelSize(), 16);
    const auto headingFont = settingsAppearanceFont(QStringLiteral("Заголовок"));
    QCOMPARE(headingFont.families(), QStringList{QStringLiteral("Golos Text")});
    QCOMPARE(headingFont.styleName(), QStringLiteral("Medium"));
    QCOMPARE(headingFont.weight(), QFont::Medium);
    QVERIFY(headingFont.variableAxisTags().isEmpty());
    for (const auto* group : {"Вертикальная прокрутка", "Горизонтальная прокрутка"}) {
        const QString key = QString::fromUtf8(group) + QLatin1Char('.');
        QCOMPARE(settingsAppearanceColor(key + QStringLiteral("background")), QColor("#f5f5f5"));
        QCOMPARE(settingsAppearanceColor(key + QStringLiteral("handle")), QColor("#e1e1e1"));
        QCOMPARE(settingsAppearanceColor(key + QStringLiteral("hover")), QColor("#dadada"));
        QCOMPARE(settingsAppearanceColor(key + QStringLiteral("arrow")), QColor("#8c8c8c"));
    }
    QVERIFY(settingsChanges(*qApp).value(QStringLiteral("application")).toObject().isEmpty());
}
void SettingsPageTests::scrollBarsHaveRequestedWidthsWithoutMovingContent() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    setAnimationsEnabled(*qApp, false);
    resetSettingsAppearance(*qApp);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 760);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = window.settingsPage();
    auto* area = new QScrollArea(page);
    area->setGeometry(240, 160, 280, 180);
    auto* content = new QWidget;
    content->resize(600, 600);
    area->setWidget(content);
    area->show();
    applySettingsAppearance(page);
    const QColor track("#f1f2f3"), fill("#335577");
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    const QDir artifacts(notex::test::testArtifactDirectory());
    for (const auto orientation : {Qt::Vertical, Qt::Horizontal}) {
        const bool vertical = orientation == Qt::Vertical;
        const QString group = vertical ? QStringLiteral("Вертикальная прокрутка")
                                       : QStringLiteral("Горизонтальная прокрутка");
        auto* bar = vertical ? area->verticalScrollBar() : area->horizontalScrollBar();
        QVERIFY(bar->isVisible());
        QVERIFY(bar->maximum() > 0);
        QCOMPARE(bar->property("notexExtent").toInt(), 14);
        QCOMPARE(bar->property("notexMinimumHandleLength").toInt(), 36);
        QCOMPARE(settingsAppearanceColor(group + QStringLiteral(".background")), QColor("#f5f5f5"));
        QCOMPARE(settingsAppearanceColor(group + QStringLiteral(".handle")), QColor("#e1e1e1"));
        setSettingsAppearanceValue(*qApp, group + QStringLiteral(".background"), track);
        setSettingsAppearanceValue(*qApp, group + QStringLiteral(".handle"), fill);
        setSettingsAppearanceValue(*qApp, group + QStringLiteral(".hover"), fill);
        QTest::qWait(30);
        const QRect viewportBefore = area->viewport()->geometry();
        const int maximumBefore = bar->maximum();
        const auto handleRect = [&] {
            QStyleOptionSlider option;
            option.initFrom(bar);
            option.orientation = orientation;
            option.state.setFlag(QStyle::State_Horizontal, !vertical);
            option.minimum = bar->minimum();
            option.maximum = bar->maximum();
            option.pageStep = bar->pageStep();
            option.sliderPosition = bar->sliderPosition();
            option.sliderValue = bar->value();
            return bar->style()->subControlRect(QStyle::CC_ScrollBar, &option,
                                                QStyle::SC_ScrollBarSlider, bar);
        };
        const auto measuredWidth = [&] {
            const auto frame = window.grab().toImage();
            const qreal dpr = frame.devicePixelRatio();
            const auto origin = bar->mapTo(&window, QPoint());
            const auto capture =
                frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                           qRound(bar->width() * dpr), qRound(bar->height() * dpr));
            const int along =
                qRound((vertical ? handleRect().center().y() : handleRect().center().x()) * dpr);
            int first = vertical ? capture.width() : capture.height(), last = -1;
            for (int across = 0; across < (vertical ? capture.width() : capture.height()); ++across)
                if (capture.pixelColor(vertical ? across : along, vertical ? along : across) !=
                    track) {
                    first = qMin(first, across);
                    last = qMax(last, across);
                }
            return last < first ? 0 : last - first + 1;
        };
        for (int state = 0; state < 3; ++state) {
            if (state == 2)
                setSettingsAppearanceValue(*qApp, group + QStringLiteral(".width"), 1);
            const int expected = state == 0 ? 4 : state == 1 ? 8 : 1;
            const auto point = state == 1 ? bar->mapTo(&window, handleRect().center())
                                          : search->mapTo(&window, search->rect().center());
            QTest::mouseMove(state == 1 ? static_cast<QWidget*>(bar) : search);
            QTest::mouseMove(window.windowHandle(), point);
            QTRY_COMPARE(bar->underMouse(), state == 1);
            const qreal physical = expected * window.devicePixelRatioF();
            const int tolerance = physical == qFloor(physical) ? 0 : 1;
            QTRY_VERIFY(qAbs(measuredWidth() - qCeil(physical)) <= tolerance);
            QCOMPARE(area->viewport()->geometry(), viewportBefore);
            QCOMPARE(bar->maximum(), maximumBefore);
            qInfo() << "SETTINGS_SCROLL_WIDTH" << orientation << expected << "logical px;"
                    << measuredWidth() << "physical px; DPR" << window.devicePixelRatioF();
            QVERIFY(window.grab().save(artifacts.filePath(
                QStringLiteral("settings-scroll-%1-%2.png")
                    .arg(vertical ? QStringLiteral("vertical") : QStringLiteral("horizontal"))
                    .arg(expected))));
        }
        const int previous = bar->value();
        QTest::keyClick(bar, Qt::Key_End);
        QCOMPARE(bar->value(), bar->maximum());
        QVERIFY(bar->value() > previous);
        QStyleOptionSlider arrowOption;
        arrowOption.initFrom(bar);
        arrowOption.orientation = orientation;
        arrowOption.state.setFlag(QStyle::State_Horizontal, !vertical);
        arrowOption.minimum = bar->minimum();
        arrowOption.maximum = bar->maximum();
        arrowOption.pageStep = bar->pageStep();
        arrowOption.sliderPosition = bar->sliderPosition();
        arrowOption.sliderValue = bar->value();
        const auto firstArrow = bar->style()->subControlRect(QStyle::CC_ScrollBar, &arrowOption,
                                                             QStyle::SC_ScrollBarSubLine, bar);
        const auto lastArrow = bar->style()->subControlRect(QStyle::CC_ScrollBar, &arrowOption,
                                                            QStyle::SC_ScrollBarAddLine, bar);
        QVERIFY(!firstArrow.isEmpty());
        const int valueBeforeArrow = bar->value();
        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, firstArrow.center());
        QVERIFY(bar->value() < valueBeforeArrow);
        const int valueBeforeLast = bar->value();
        auto* corner = area->cornerWidget();
        QVERIFY(corner && corner->isVisible());
        QTest::mouseMove(bar, bar->rect().center());
        QTest::mouseMove(window.windowHandle(), bar->mapTo(&window, bar->rect().center()));
        QTRY_VERIFY(bar->underMouse());
        QTest::mouseMove(corner, corner->rect().center());
        QTest::mouseMove(window.windowHandle(), corner->mapTo(&window, corner->rect().center()));
        QTRY_VERIFY(corner->underMouse());
        QTest::mouseClick(corner, Qt::LeftButton);
        qInfo() << "SCROLL_ARROW_STEPS" << orientation << bar->rect() << firstArrow << lastArrow
                << valueBeforeArrow << valueBeforeLast << bar->value();
        QVERIFY(bar->value() > valueBeforeLast);
        resetSettingsAppearance(*qApp, group);
    }
}
void SettingsPageTests::settingsSearchHoverKeepsNormalBorder() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 740);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateWindow();
    QTRY_VERIFY(window.isActiveWindow());
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    const QColor hover("#44aa77");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.hover"), hover);
    const auto capture = [&] {
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QPoint point = search->mapTo(&window, QPoint());
        return frame.copy(qRound(point.x() * dpr), qRound(point.y() * dpr),
                          qRound(search->width() * dpr), qRound(search->height() * dpr));
    };
    const auto contains = [&](const QColor& color) {
        const auto frame = capture();
        for (int y = 0; y < frame.height(); ++y)
            for (int x = 0; x < frame.width(); ++x)
                if (frame.pixelColor(x, y) == color)
                    return true;
        return false;
    };
    // Сначала уводим реальный курсор: он может уже стоять в этой точке после
    // предыдущего окна. Qt-событие согласует наведение с нативным заголовком.
    QTest::mouseMove(&window, QPoint(300, 300));
    QTest::mouseMove(window.windowHandle(), QPoint(300, 300));
    QTest::mouseMove(search, search->rect().center());
    QTest::mouseMove(window.windowHandle(), search->mapTo(&window, search->rect().center()));
    QTRY_VERIFY(search->underMouse());
    QVERIFY(!settingsAppearanceHoverEnabled(QStringLiteral("Поиск")));
    QVERIFY(!contains(hover));
    auto* enabled =
        themeParameter<QCheckBox>(notex::test::prepareSettingsControls(window.settingsPage()),
                                  QStringLiteral("Поиск.hoverEnabled"));
    enabled->setChecked(true);
    QTest::qWait(30);
    QTest::mouseMove(&window, QPoint(300, 300));
    QTest::mouseMove(window.windowHandle(), QPoint(300, 300));
    QTRY_VERIFY(!search->underMouse());
    QTest::mouseMove(search, search->rect().center());
    QTest::mouseMove(window.windowHandle(), search->mapTo(&window, search->rect().center()));
    QTRY_VERIFY(search->underMouse());
    qInfo() << "SEARCH_HOVER" << search->underMouse() << search->hasFocus()
            << settingsAppearanceHoverEnabled(QStringLiteral("Поиск")) << search->geometry();
    QVERIFY(
        window.grab().save(QDir(notex::test::testArtifactDirectory())
                               .filePath(QStringLiteral("settings-search-hover-diagnostic.png"))));
    QTRY_VERIFY(contains(hover));
    enabled->setChecked(false);
    QTRY_VERIFY(!contains(hover));
    QCOMPARE(settingsAppearanceColor(QStringLiteral("Поиск.hover")), hover);
    search->setFocus();
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.borderEnabled"), true);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.borderWidth"), 3);
    const auto normalBorder = settingsAppearanceColor(QStringLiteral("Поиск.border"));
    QTRY_VERIFY(contains(normalBorder));
    const QRect bounds(search->mapTo(window.findChild<TitleBar*>(), QPoint()), search->size());
    search->clearFocus();
    QTRY_VERIFY(contains(normalBorder));
    QCOMPARE(QRect(search->mapTo(window.findChild<TitleBar*>(), QPoint()), search->size()), bounds);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-search-hover-focus.png"))));
}
void SettingsPageTests::hoverSwitchesApplyToWidgetsAndMenus() {
    const bool animations = animationsEnabled(*qApp);
    const auto restore = qScopeGuard([=] {
        resetSettingsAppearance(*qApp);
        setAnimationsEnabled(*qApp, animations);
    });
    setAnimationsEnabled(*qApp, false);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 860);
    window.show();
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    closeSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsFontsButtonSection")));
    addAppearanceFixtures(page);
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    const QColor hover("#44aa77");
    const auto contains = [](const QImage& image, const QColor& color) {
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixelColor(x, y) == color)
                    return true;
        return false;
    };
    const auto capture = [&](QWidget* widget) {
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto point = widget->mapTo(&window, QPoint());
        return frame.copy(qRound(point.x() * dpr), qRound(point.y() * dpr),
                          qRound(widget->width() * dpr), qRound(widget->height() * dpr));
    };
    for (const auto& entry : {qMakePair("Кнопки", "settingsThemeSampleButton"),
                              qMakePair("Поля", "settingsThemeSampleField"),
                              qMakePair("Выпадающие списки", "settingsThemeSampleCombo"),
                              qMakePair("Флажки", "settingsThemeSampleCheck"),
                              qMakePair("Выбор варианта", "settingsThemeSampleRadio"),
                              qMakePair("Стрелка возврата", "settingsBackButton")}) {
        const QString group = QString::fromUtf8(entry.first);
        qInfo() << "SETTINGS_HOVER_GROUP" << group;
        auto* widget = window.findChild<QWidget*>(QString::fromUtf8(entry.second));
        QVERIFY(widget);
        if (auto* check = qobject_cast<QCheckBox*>(widget))
            check->setChecked(false);
        if (auto* radio = qobject_cast<QRadioButton*>(widget)) {
            radio->setAutoExclusive(false);
            radio->setChecked(false);
        }
        setSettingsAppearanceValue(*qApp, group + QStringLiteral(".hover"), hover);
        search->setFocus();
        QTest::qWait(30);
        for (auto* parent = widget->parentWidget(); parent; parent = parent->parentWidget())
            if (auto* scroll = qobject_cast<QScrollArea*>(parent)) {
                scroll->ensureWidgetVisible(widget, 0, 12);
                break;
            }
        QTest::qWait(30);
        QTest::mouseMove(window.windowHandle(), search->mapTo(&window, search->rect().center()));
        QTest::mouseMove(window.windowHandle(), widget->mapTo(&window, widget->rect().center()));
        QTRY_VERIFY(contains(capture(widget), hover));
        if (auto* button = qobject_cast<QAbstractButton*>(widget)) {
            button->setDown(true);
            QTRY_VERIFY(contains(capture(widget), hover));
            button->setDown(false);
        }
        auto* enabled = themeParameter<QCheckBox>(page, group + QStringLiteral(".hoverEnabled"));
        QVERIFY(enabled);
        enabled->setChecked(false);
        QTRY_VERIFY(!contains(capture(widget), hover));
        if (auto* button = qobject_cast<QAbstractButton*>(widget)) {
            const QColor background("#556688");
            setSettingsAppearanceValue(*qApp, group + QStringLiteral(".background"), background);
            QTRY_VERIFY(contains(capture(widget), background));
            button->setDown(true);
            QTRY_VERIFY(contains(capture(widget), background));
            button->setDown(false);
        }
        enabled->setChecked(true);
        QTest::mouseMove(window.windowHandle(), search->mapTo(&window, search->rect().center()));
        QTest::mouseMove(window.windowHandle(), widget->mapTo(&window, widget->rect().center()));
        QTRY_VERIFY(contains(capture(widget), hover));
        setSettingsAppearanceValue(*qApp, group + QStringLiteral(".hoverEnabled"), false);
    }
    auto* combo = page->findChild<QComboBox*>(QStringLiteral("settingsThemeSampleCombo"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Раскрытые списки.hoverEnabled"), false);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Раскрытые списки.hover"), hover);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Раскрытые списки.selected"), hover);
    combo->showPopup();
    auto* popup = combo->view();
    QTRY_VERIFY(popup->isVisible());
    const auto row = popup->visualRect(popup->model()->index(1, 0));
    QTest::mouseMove(popup->window()->windowHandle(),
                     popup->viewport()->mapTo(popup->window(), row.center()));
    QTest::qWait(30);
    QVERIFY(popup->property("settingsPointerSelection").toBool());
    QVERIFY(!contains(popup->viewport()->grab().toImage(), hover));
    QTest::keyClick(popup, Qt::Key_Up);
    QTRY_VERIFY(!popup->property("settingsPointerSelection").toBool());
    qInfo() << "POPUP_KEYBOARD" << popup->currentIndex()
            << popup->selectionModel()->selectedIndexes();
    QTRY_VERIFY(contains(popup->viewport()->grab().toImage(), hover));
    combo->hidePopup();
    QTRY_VERIFY(!popup->isVisible());
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* categories = page->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Категории.hover"), hover);
    QCoreApplication::processEvents();
    QTest::mouseMove(window.windowHandle(), search->mapTo(&window, search->rect().center()));
    const auto item = categories->visualItemRect(categories->item(1));
    QTest::mouseMove(window.windowHandle(), categories->viewport()->mapTo(&window, item.center()));
    QTRY_VERIFY(contains(capture(categories), hover));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Категории.hoverEnabled"), false);
    QTRY_VERIFY(!contains(capture(categories), hover));
    // Выбранная категория сохраняет собственное выделение при выключенном наведении.
    QVERIFY(contains(capture(categories),
                     settingsAppearanceColor(QStringLiteral("Категории.selected"))));
    auto* right = page->findChild<QStackedWidget*>(QStringLiteral("settingsRightStack"));
    auto* scroll = qobject_cast<QScrollArea*>(right->currentWidget())->verticalScrollBar();
    QVERIFY(scroll->isVisible());
    QVERIFY(scroll->maximum() > 0);
    scroll->setValue(0);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Вертикальная прокрутка.hover"), hover);
    QTest::qWait(30);
    QStyleOptionSlider option;
    option.initFrom(scroll);
    option.orientation = scroll->orientation();
    option.minimum = scroll->minimum();
    option.maximum = scroll->maximum();
    option.pageStep = scroll->pageStep();
    option.sliderPosition = scroll->sliderPosition();
    option.sliderValue = scroll->value();
    const auto handle = scroll->style()->subControlRect(QStyle::CC_ScrollBar, &option,
                                                        QStyle::SC_ScrollBarSlider, scroll);
    QVERIFY(!handle.isEmpty());
    const auto position = scroll->mapTo(&window, handle.center());
    QTest::mouseMove(window.windowHandle(), position);
    QTRY_VERIFY(contains(capture(scroll), hover));
    QTest::mousePress(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, position);
    QVERIFY(scroll->isSliderDown());
    QTRY_VERIFY(contains(capture(scroll), hover));
    QTest::mouseRelease(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, position);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Вертикальная прокрутка.hoverEnabled"), false);
    const auto handleColor =
        settingsAppearanceColor(QStringLiteral("Вертикальная прокрутка.handle"));
    QTRY_VERIFY(contains(capture(scroll), handleColor));
    QTest::mousePress(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, position);
    QVERIFY(scroll->isSliderDown());
    QTRY_VERIFY(contains(capture(scroll), handleColor));
    QTest::mouseRelease(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, position);
    auto* scrollArea = qobject_cast<QScrollArea*>(right->currentWidget());
    auto* corner = scrollArea->cornerWidget();
    QVERIFY(corner && corner->isVisible());
    QTest::mouseMove(corner, corner->rect().center());
    QTest::mouseMove(window.windowHandle(), corner->mapTo(&window, corner->rect().center()));
    QTest::qWait(30);
    const auto cornerFrame = capture(corner);
    const auto track = settingsAppearanceColor(QStringLiteral("Вертикальная прокрутка.background"));
    for (int y = 0; y < cornerFrame.height(); ++y)
        for (int x = 0; x < cornerFrame.width(); ++x)
            QCOMPARE(cornerFrame.pixelColor(x, y), track);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки окна.hoverEnabled"), false);
    auto* minimize = window.findChild<QPushButton*>(QStringLiteral("minimizeButton"));
    minimize->setProperty("nativeHover", true);
    QTest::qWait(40);
    QVERIFY(!contains(capture(minimize), minimize->property("notexHoverColor").value<QColor>()));
    window.returnToEditor();
    minimize->setProperty("nativeHover", false);
    minimize->setProperty("nativeHover", true);
    QTRY_VERIFY(contains(capture(minimize), minimize->property("notexHoverColor").value<QColor>()));
    minimize->setProperty("nativeHover", false);
    window.showSettingsPage();
    page = window.settingsPage();
    addAppearanceFixtures(page);
    auto* field = page->findChild<QLineEdit*>(QStringLiteral("settingsThemeSampleField"));
    QMenu menu(field);
    auto* first = menu.addAction(QStringLiteral("Команда"));
    menu.addAction(QStringLiteral("Другая команда"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Меню полей.selected"), hover);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Меню полей.hoverEnabled"), false);
    menu.popup(window.mapToGlobal(QPoint(400, 200)));
    QVERIFY(QTest::qWaitForWindowExposed(&menu));
    menu.setActiveAction(first);
    menu.setProperty("notexMenuPointerSelection", true);
    menu.setProperty("notexDelayedHover", true);
    menu.update();
    QTest::qWait(30);
    QVERIFY(!contains(menu.grab().toImage(), hover));
    menu.setProperty("notexMenuPointerSelection", false);
    menu.update();
    QTRY_VERIFY(contains(menu.grab().toImage(), hover));
    menu.close();
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-hover-disabled.png"))));
}
void SettingsPageTests::windowButtonHighlightsKeepOriginalHeight() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* bar = window.findChild<TitleBar*>();
    for (bool settings : {false, true}) {
        if (settings)
            window.showSettingsPage();
        for (const auto* name : {"minimizeButton", "maximizeButton", "closeButton"}) {
            auto* button = window.findChild<QPushButton*>(QString::fromLatin1(name));
            QTRY_COMPARE(button->height(), 40);
            QTest::mouseMove(button, button->rect().center());
            button->setProperty("nativeHover", true);
            auto* animation = button->findChild<QVariantAnimation*>(
                QStringLiteral("windowControlHighlightAnimation"));
            QVERIFY(animation);
            QTRY_COMPARE(animation->currentValue().toReal(), 1.0);
            const auto frame = window.grab().toImage();
            const qreal dpr = frame.devicePixelRatio();
            const auto origin = button->mapTo(&window, QPoint());
            const auto capture = frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                                            qRound(button->width() * dpr), qRound(40 * dpr));
            const QColor fill =
                button
                    ->property(name == QStringLiteral("closeButton") ? "notexCloseHoverColor"
                                                                     : "notexHoverColor")
                    .value<QColor>();
            QRect highlight;
            for (int y = 0; y < capture.height(); ++y)
                for (int x = 0; x < capture.width(); ++x)
                    if (capture.pixelColor(x, y) == fill)
                        highlight |= QRect(x, y, 1, 1);
            // Непрозрачный фон начинается после сглаженного края на дробном DPR.
            const int margin = qCeil(3 * dpr);
            QCOMPARE(highlight.top(), margin);
            QCOMPARE(capture.height() - highlight.bottom() - 1, margin);
            QCOMPARE(highlight.height(), qRound(40 * dpr) - 2 * margin);
            qInfo() << "WINDOW_BUTTON_HIGHLIGHT" << name << settings << highlight << "DPR" << dpr;
            QVERIFY(capture.save(QDir(notex::test::testArtifactDirectory())
                                     .filePath(QStringLiteral("window-button-%1-%2.png")
                                                   .arg(QString::fromLatin1(name))
                                                   .arg(settings))));
            button->setProperty("nativeHover", false);
        }
    }
    window.returnToEditor();
    QCOMPARE(bar->height(), 40);
}
void SettingsPageTests::frameAndShadowControlsApply() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 840);
    window.show();
    window.showSettingsPage();
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    closeSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsFontsButtonSection")));
    addAppearanceFixtures(page);
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* field = page->findChild<QLineEdit*>(QStringLiteral("settingsThemeSampleField"));
    const QColor border("#ff00ff");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.border"), border);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.borderWidth"), 3);
    field->setFocus();
    QTest::qWait(100);
    const auto containsColor = [field](const QColor& color) {
        const auto frame = field->grab().toImage();
        for (int y = 0; y < frame.height(); ++y)
            for (int x = 0; x < frame.width(); ++x)
                if (frame.pixelColor(x, y) == color)
                    return true;
        return false;
    };
    QVERIFY(containsColor(border));
    auto* enabled = themeParameter<QCheckBox>(page, QStringLiteral("Поля.borderEnabled"));
    enabled->setChecked(false);
    QTRY_VERIFY(!containsColor(border));
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Поля.borderWidth")), 3);
    enabled->setChecked(true);
    QTRY_VERIFY(containsColor(border));
    for (const auto& entry : {qMakePair("Поля", "settingsThemeSampleField"),
                              qMakePair("Кнопки", "settingsThemeSampleButton"),
                              qMakePair("Выпадающие списки", "settingsThemeSampleCombo")}) {
        auto* widget = page->findChild<QWidget*>(QString::fromLatin1(entry.second));
        const QString group = QString::fromUtf8(entry.first);
        QVERIFY(!widget->graphicsEffect());
        setSettingsAppearanceValue(*qApp, group + QStringLiteral(".shadowColor"),
                                   QColor("#224466"));
        setSettingsAppearanceValue(*qApp, group + QStringLiteral(".shadowWidth"), 8);
        setSettingsAppearanceValue(*qApp, group + QStringLiteral(".shadowIntensity"), 60);
        themeParameter<QCheckBox>(page, group + QStringLiteral(".shadowEnabled"))->setChecked(true);
        QTRY_VERIFY(qobject_cast<QGraphicsDropShadowEffect*>(widget->graphicsEffect()));
        auto* effect = qobject_cast<QGraphicsDropShadowEffect*>(widget->graphicsEffect());
        QCOMPARE(effect->color().rgb(), QColor("#224466").rgb());
        QVERIFY(qAbs(effect->color().alphaF() - .6) < .01);
        QCOMPARE(effect->blurRadius(), 16 * widget->devicePixelRatioF());
        setSettingsAppearanceValue(*qApp, group + QStringLiteral(".shadowEnabled"), false);
        QTRY_VERIFY(!widget->graphicsEffect());
    }
    setSettingsAppearanceValue(*qApp, QStringLiteral("Категории.shadowEnabled"), true);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Категории.shadowIntensity"), 80);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Флажки.shadowEnabled"), true);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Флажки.shadowIntensity"), 80);
    QTest::qWait(100);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("settings-frames-shadows.png"))));
    resetSettingsAppearance(*qApp);
    QTRY_VERIFY(enabled->isChecked());
    QCOMPARE(settingsAppearanceNumber(QStringLiteral("Поля.borderWidth")), 1);
}
void SettingsPageTests::customizationAppliesToRealWidgets() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    MainWindow window, mirror;
    auto* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("unchanged"));
    const auto editorFont = document->editor()->font();
    window.resize(1000, 700);
    window.show();
    window.showSettingsPage();
    mirror.show();
    mirror.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Категории.selected"), QColor("#d4efdd"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Заголовок.text"), QColor("#994422"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.background"), QColor("#f3e8d4"));
    QFont custom = QApplication::font();
    custom.setPixelSize(18);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Заголовок.font"), custom);
    QTest::qWait(100);
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("settingsHeading"))->font().pixelSize(), 18);
    QCOMPARE(mirror.findChild<QLabel*>(QStringLiteral("settingsHeading"))->font().pixelSize(), 18);
    auto* caption = window.findChild<QLabel*>(QStringLiteral("settingsHeading"));
    QTRY_VERIFY(caption->width() >= caption->fontMetrics().horizontalAdvance(caption->text()) + 4);
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    QCOMPARE(search->height(), 34);
    const auto image = window.grab().toImage();
    const auto position = search->mapTo(&window, QPoint(8, 8));
    const auto dpr = image.devicePixelRatio();
    QCOMPARE(image.pixelColor(qRound(position.x() * dpr), qRound(position.y() * dpr)),
             QColor("#f3e8d4"));
    QCOMPARE(document->editor()->font(), editorFont);
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("unchanged"));
    QVERIFY(settingsChanges(*qApp)
                .value(QStringLiteral("application"))
                .toObject()
                .contains(QStringLiteral("settingsAppearance.Заголовок.font.pixelSize")));
    QVERIFY(image.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("settings-customized.png"))));
    resetSettingsAppearance(*qApp);
    QTest::qWait(100);
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("settingsHeading"))->font().pixelSize(), 16);
    window.returnToEditor();
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("unchanged"));
}
void SettingsPageTests::customizationControlsAndMenus() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1040, 840);
    window.show();
    window.showSettingsPage();
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    closeSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsFontsButtonSection")));
    addAppearanceFixtures(page);
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* check = dynamic_cast<SettingsCheckBox*>(
        page->findChild<QCheckBox*>(QStringLiteral("settingsThemeSampleCheck")));
    auto* field = page->findChild<QLineEdit*>(QStringLiteral("settingsThemeSampleField"));
    auto* combo = page->findChild<QComboBox*>(QStringLiteral("settingsThemeSampleCombo"));
    const QString longLabel = QStringLiteral(
        "Длинная подпись флажка с буквами руф и переносом на несколько строк для узкого окна");
    check->setText(longLabel);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Флажки.size"), 28);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Флажки.checked"), QColor("#166655"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Флажки.glyph"), QColor("#ffcc33"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.background"), QColor("#e5f2ff"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Выпадающие списки.shadowEnabled"), true);
    QFont font = QApplication::font();
    font.setPixelSize(20);
    font.setItalic(true);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.font"), font);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Раскрытые списки.font"), font);
    // Проверяем обычный фон поля, поэтому убираем курсор с образца.
    QTest::mouseMove(window.findChild<TitleBar*>()->settingsSearchEdit());
    QTRY_VERIFY(!field->underMouse());
    QTest::qWait(100);
    QVERIFY(check->isVisible());
    QCOMPARE(field->font().pixelSize(), 20);
    QVERIFY(field->font().italic());
    QCOMPARE(combo->view()->font().pixelSize(), 20);
    QVERIFY(qobject_cast<QGraphicsDropShadowEffect*>(combo->graphicsEffect()));
    const auto image = window.grab().toImage();
    const qreal dpr = image.devicePixelRatio();
    const auto point = field->mapTo(&window, QPoint(8, 8));
    qInfo() << "SETTINGS_SAMPLE_GEOMETRY" << window.size() << field->mapTo(&window, QPoint())
            << field->size() << check->mapTo(&window, QPoint()) << check->size();
    QVERIFY(image.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("settings-controls-customized.png"))));
    QCOMPARE(image.pixelColor(qRound(point.x() * dpr), qRound(point.y() * dpr)), QColor("#e5f2ff"));
    // Глиф флажка проверяется в окончательном снимке окна, а не по QSS.
    const QPoint origin = check->mapTo(&window, QPoint());
    const auto indicator = image.copy(qRound(origin.x() * dpr),
                                      qRound((origin.y() + (check->height() - 28) / 2.0) * dpr),
                                      qRound(28 * dpr), qRound(28 * dpr));
    bool glyphFound = false;
    for (int y = 0; y < indicator.height(); ++y)
        for (int x = 0; x < indicator.width(); ++x)
            glyphFound |= indicator.pixelColor(x, y) == QColor("#ffcc33");
    QVERIFY(glyphFound);
    QVERIFY(image.save(QDir(notex::test::testArtifactDirectory())
                           .filePath(QStringLiteral("settings-controls-customized.png"))));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Меню полей.background"), QColor("#f0dde8"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Меню полей.text"), QColor("#661122"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Меню полей.font"), font);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Неактивные пункты меню.font"), font);
    QMenu menu(field);
    auto* action = menu.addAction(QStringLiteral("Активная команда"));
    auto* inactive = menu.addAction(QStringLiteral("Неактивная команда"));
    inactive->setEnabled(false);
    menu.popup(field->mapToGlobal(QPoint(0, field->height())));
    QVERIFY(QTest::qWaitForWindowExposed(&menu));
    QCOMPARE(menu.property("notexMenuBackgroundColor").value<QColor>(), QColor("#f0dde8"));
    QTRY_COMPARE(
        menu.grab().toImage().pixelColor(qRound(4 * menu.devicePixelRatioF()),
                                         qRound(menu.height() / 2.0 * menu.devicePixelRatioF())),
        QColor("#f0dde8"));
    QVERIFY(menu.actionGeometry(action).height() >= QFontMetrics(font).height() + 14);
    QVERIFY(menu.grab().save(QDir(notex::test::testArtifactDirectory())
                                 .filePath(QStringLiteral("settings-field-menu-customized.png"))));
    menu.close();
    resetSettingsAppearance(*qApp);
    QTest::qWait(100);
    window.resize(640, 720);
    font.setPixelSize(24);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Флажки.font"), font);
    QTest::qWait(100);
    QVERIFY(window.grab().save(
        QDir(notex::test::testArtifactDirectory())
            .filePath(QStringLiteral("settings-controls-narrow-large-font.png"))));
    qInfo() << "SETTINGS_WRAPPED_CHOICE" << check->size() << check->heightForWidth(check->width());
    QVERIFY(check->height() >= check->heightForWidth(check->width()));
    auto* radio = page->findChild<QRadioButton*>(QStringLiteral("settingsThemeSampleRadio"));
    QTRY_VERIFY(radio->y() >= check->geometry().bottom() + 1);
    QVERIFY(window.grab().save(
        QDir(notex::test::testArtifactDirectory())
            .filePath(QStringLiteral("settings-controls-narrow-large-font.png"))));
}
void SettingsPageTests::customizationAnimationsCanBeInterrupted() {
    const auto restore = qScopeGuard([] { resetAnimationSettings(*qApp); });
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    auto* section =
        notex::test::prepareSettingsControls(window.settingsPage())
            ->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection"));
    auto setting = animationSettings(*qApp, AnimationRole::SettingsSection);
    setting.durationMs = 80;
    setting.enabled = true;
    setAnimationSettings(*qApp, AnimationRole::SettingsSection, setting);
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    openSettingsSection(section);
    auto* content = section->content();
    QVERIFY(content);
    QVERIFY(content->isVisible());
    QTest::qWait(20);
    closeSettingsSection(section);
    QTest::qWait(20);
    openSettingsSection(section);
    QTest::qWait(100);
    QVERIFY(settingsSectionIsOpen(section));
    QVERIFY(content->isVisible());
    QTRY_COMPARE(content->maximumHeight(), QWIDGETSIZE_MAX);
    setting = animationSettings(*qApp, AnimationRole::SettingsCategory);
    setting.durationMs = 80;
    setting.enabled = true;
    setAnimationSettings(*qApp, AnimationRole::SettingsCategory, setting);
    auto* categories = notex::test::prepareSettingsControls(window.settingsPage())
                           ->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    categories->setCurrentRow(kAppearanceRow + 1);
    QTest::qWait(20);
    categories->setCurrentRow(categories->count() - 1);
    QTest::qWait(120);
    auto* pages = notex::test::prepareSettingsControls(window.settingsPage())
                      ->findChild<QStackedWidget*>(QStringLiteral("settingsCategoryPages"));
    QTRY_VERIFY(!pages->currentWidget()->graphicsEffect());
    setAnimationsEnabled(*qApp, false);
    closeSettingsSection(section);
    QVERIFY(!content->isVisible());
}
void SettingsPageTests::customizationDefaultsBelongToProcess() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.border"), QColor("#123456"));
    setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.headerBackground"), QColor("#234567"));
    QFont font = QApplication::font();
    font.setPixelSize(31);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Кнопки.font"), font);
    QProcess probe;
    probe.start(QCoreApplication::applicationFilePath(),
                {QStringLiteral("--settings-theme-defaults-probe")});
    QVERIFY(probe.waitForFinished(30000));
    QCOMPARE(probe.exitStatus(), QProcess::NormalExit);
    QCOMPARE(probe.exitCode(), 0);
    QCOMPARE(settingsAppearanceColor(QStringLiteral("Поля.border")), QColor("#123456"));
}
void SettingsPageTests::settingsTypographyAndCenteredSearch() {
    const auto restore = qScopeGuard([] { resetSettingsAppearance(*qApp); });
    const QColor textColor(30, 30, 30);
    const auto variableFamily = QStringLiteral("Segoe UI Variable");
    const auto staticFamily = QStringLiteral("Segoe UI");
    const bool variable = QFontDatabase::hasFamily(variableFamily);
    const QString uiFamily = variable ? variableFamily
                             : QFontDatabase::hasFamily(staticFamily)
                                 ? staticFamily
                                 : QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
    const auto sample = QStringLiteral("Внешний вид — шрифты, флажки и цифры 0123456789");
    for (const auto& parameter : settingsAppearanceParameters()) {
        if (parameter.kind == SettingsAppearanceKind::Font) {
            const auto font = settingsAppearanceValue(*qApp, parameter.key).value<QFont>();
            const bool pathFont = parameter.group == QStringLiteral("Путь настроек");
            const bool heading = parameter.key == QStringLiteral("Заголовок.font");
            const bool golos = heading || parameter.key == QStringLiteral("Поиск.font") ||
                               parameter.key == QStringLiteral("Результаты поиска.emptyFont");
            const bool placeholder = parameter.key == QStringLiteral("Подсказка поиска.font");
            const bool categories = parameter.group == QStringLiteral("Категории");
            const bool inter = placeholder || categories;
            const bool semibold = pathFont ||
                                  parameter.key == QStringLiteral("Результаты поиска.font") ||
                                  parameter.key == QStringLiteral("Заголовки карточек.font") ||
                                  parameter.key == QStringLiteral("Карточки.groupTitleFont");
            const QString family = golos   ? QStringLiteral("Golos Text")
                                   : inter ? QStringLiteral("Inter")
                                           : uiFamily;
            QCOMPARE(font.families(), QStringList{family});
            QCOMPARE(QFontInfo(font).family(), family);
            QVERIFY(QRawFont::fromFont(font).supportsCharacter(0x0449U));
            const int expectedSize =
                pathFont                                                                ? 18
                : heading || parameter.key == QStringLiteral("Карточки.groupTitleFont") ? 16
                : parameter.key == QStringLiteral("Карточки.descriptionFont")           ? 13
                                                                                        : 14;
            QCOMPARE(font.pixelSize(), expectedSize);
            QCOMPARE(font.weight(), heading    ? QFont::Medium
                                    : semibold ? QFont::DemiBold
                                               : QFont::Normal);
            QFont unhinted = font;
            unhinted.setHintingPreference(QFont::PreferNoHinting);
            // Хинтинг исходного шрифта не должен менять ширину строки.
            QCOMPARE(QFontMetricsF(font).horizontalAdvance(sample),
                     QFontMetricsF(unhinted).horizontalAdvance(sample));
            QCOMPARE(font.hintingPreference(),
                     placeholder ? QFont::PreferNoHinting : QFont::PreferVerticalHinting);
            if (golos || inter || !variable)
                QVERIFY(font.variableAxisTags().isEmpty());
            else {
                QCOMPARE(font.variableAxisValue(QFont::Tag("wght")), semibold ? 600.0F : 400.0F);
                QCOMPARE(font.variableAxisValue(QFont::Tag("opsz")), 10.5F);
            }
        } else if (parameter.key.endsWith(QStringLiteral(".text")) ||
                   parameter.key.endsWith(QStringLiteral(".selectedText")) ||
                   parameter.key.endsWith(QStringLiteral(".disabledText")) ||
                   parameter.key.endsWith(QStringLiteral(".selectionText")) ||
                   parameter.key.endsWith(QStringLiteral(".placeholder"))) {
            const QColor expected =
                parameter.key == QStringLiteral("Стрелка возврата.text") ? QColor("#282828")
                : parameter.key == QStringLiteral("Заголовок.text")      ? QColor("#282828")
                : parameter.key == QStringLiteral("Поиск.selectionText") ? QColor("#282828")
                : parameter.key == QStringLiteral("Поиск.placeholder")   ? QColor("#8c8c8c")
                : parameter.key == QStringLiteral("Категории.text")      ? QColor("#141414")
                : parameter.key == QStringLiteral("Результаты поиска.text") ||
                        parameter.key == QStringLiteral("Заголовки карточек.text")
                    ? QColor("#323232")
                : parameter.key == QStringLiteral("Результаты поиска.selectedText")
                    ? QColor("#434343")
                : parameter.key == QStringLiteral("Свитчи.disabledText") ? QColor("#777777")
                                                                         : textColor;
            QCOMPARE(settingsAppearanceColor(parameter.key), expected);
        }
    }
    MainWindow window;
    auto* document = window.addUntitledDocument();
    const QFont editorFont = document->editor()->font();
    window.resize(1040, 700);
    window.show();
    auto* bar = window.findChild<TitleBar*>();
    auto* close = window.findChild<QPushButton*>(QStringLiteral("closeButton"));
    const QPoint closePosition = close->mapTo(bar, QPoint());
    window.showSettingsPage();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* page = notex::test::prepareSettingsControls(window.settingsPage());
    auto* search = bar->settingsSearchEdit();
    auto* back = window.findChild<QPushButton*>(QStringLiteral("settingsBackButton"));
    auto* caption = window.findChild<QLabel*>(QStringLiteral("settingsHeading"));
    QTest::qWait(50);
    QCOMPARE(bar->height(), 48);
    QCOMPARE(close->mapTo(bar, QPoint()), closePosition);
    QCOMPARE(back->mapTo(bar, QPoint()), QPoint());
    QCOMPARE(back->height(), 40);
    QCOMPARE(caption->mapTo(bar, QPoint()).y(), 0);
    QCOMPARE(caption->height(), 40);
    QCOMPARE(caption->font(), settingsAppearanceFont(QStringLiteral("Заголовок")));
    QCOMPARE(search->font(), settingsAppearanceFont(QStringLiteral("Поиск")));
    QVERIFY(!page->findChild<QLabel*>(QStringLiteral("settingsSessionNotice")));
    page->showChanges();
    auto* report = page->findChild<QTextEdit*>(QStringLiteral("settingsChangesText"));
    QCOMPARE(report->font(), defaultSegoeFont(14));
    const QColor fieldColor("#dcf0e4");
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.background"), fieldColor);
    setSettingsAppearanceValue(*qApp, QStringLiteral("Поиск.hover"), fieldColor);
    auto* heightControl = themeParameter<QSpinBox>(page, QStringLiteral("Поиск.height"));
    QVERIFY(heightControl);
    QCOMPARE(heightControl->minimum(), 24);
    QCOMPARE(heightControl->maximum(), 44);
    const QList<QWidget*> fixedControls{
        back, caption, window.findChild<QPushButton*>(QStringLiteral("minimizeButton")),
        window.findChild<QPushButton*>(QStringLiteral("maximizeButton")), close};
    for (const auto& dimensions :
         {QSize(1040, 34), QSize(701, 34), QSize(640, 34), QSize(1040, 24), QSize(1040, 44)}) {
        const int width = dimensions.width(), height = dimensions.height();
        window.resize(width, 700);
        QTest::qWait(30);
        QList<QRect> positions;
        for (auto* control : fixedControls)
            positions.append(QRect(control->mapTo(bar, QPoint()), control->size()));
        heightControl->setValue(height);
        QTest::qWait(50);
        const QRect bounds(search->mapTo(bar, QPoint()), search->size());
        QCOMPARE(bounds.x() * 2 + bounds.width(), bar->width());
        QCOMPARE(bounds.y(), (48 - height) / 2);
        QCOMPARE(bounds.height(), height);
        QCOMPARE(bar->height(), 48);
        for (int index = 0; index < fixedControls.size(); ++index)
            QCOMPARE(
                QRect(fixedControls[index]->mapTo(bar, QPoint()), fixedControls[index]->size()),
                positions[index]);
        QVERIFY(bounds.left() > caption->mapTo(bar, caption->rect().topRight()).x());
        QVERIFY(bounds.right() < close->mapTo(bar, QPoint()).x());
        const auto frame = window.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const auto origin = bar->mapTo(&window, QPoint());
        const auto header = frame.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                                       qRound(bar->width() * dpr), qRound(bar->height() * dpr));
        QRect fill;
        for (int y = 0; y < header.height(); ++y)
            for (int x = 0; x < header.width(); ++x)
                if (header.pixelColor(x, y) == fieldColor)
                    fill |= QRect(x, y, 1, 1);
        QVERIFY(!fill.isEmpty());
        const int right = header.width() - fill.right() - 1;
        const int bottom = header.height() - fill.bottom() - 1;
        QVERIFY2(
            qAbs(fill.left() - right) <= (header.width() - fill.width()) % 2,
            qPrintable(QStringLiteral("horizontal margins %1/%2").arg(fill.left()).arg(right)));
        QVERIFY2(qAbs(fill.top() - bottom) <= (header.height() - fill.height()) % 2,
                 qPrintable(QStringLiteral("vertical margins %1/%2").arg(fill.top()).arg(bottom)));
        qInfo() << "SETTINGS_SEARCH_CENTER" << width << height << fill.left() << right << fill.top()
                << bottom << "DPR" << dpr;
        QVERIFY(frame.save(
            QDir(notex::test::testArtifactDirectory())
                .filePath(
                    QStringLiteral("settings-centered-search-%1-%2.png").arg(width).arg(height))));
    }
    window.returnToEditor();
    QCOMPARE(bar->height(), 40);
    QCOMPARE(document->editor()->font(), editorFont);
}
// Отдельный процесс для сравнения Release до/после: числа не являются порогами CTest.
static int runSearchResultsPerformanceProbe() {
    const auto cpuMs = [] {
#ifdef Q_OS_WIN
        FILETIME creation{}, exit{}, kernel{}, user{};
        if (GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) {
            const auto ticks = [](FILETIME value) {
                return (quint64(value.dwHighDateTime) << 32) | value.dwLowDateTime;
            };
            return (ticks(kernel) + ticks(user)) / 10000.0;
        }
#endif
        return -1.0;
    };
    const auto memorySample = [](const char* phase) {
#ifdef Q_OS_WIN
        PROCESS_MEMORY_COUNTERS_EX memory{};
        if (K32GetProcessMemoryInfo(GetCurrentProcess(),
                                    reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
                                    sizeof(memory)))
            qInfo() << "RESULTS_MEMORY_MB" << phase << "private" << memory.PrivateUsage / 1048576.0
                    << "working" << memory.WorkingSetSize / 1048576.0 << "peak_working"
                    << memory.PeakWorkingSetSize / 1048576.0;
#else
        Q_UNUSED(phase)
#endif
    };
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1100, 760);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window))
        return 1;
    const auto flush = [] {
        for (int i = 0; i < 3; ++i) {
            QCoreApplication::sendPostedEvents();
            QCoreApplication::processEvents();
        }
    };
    window.showSettingsPage();
    flush();
    memorySample("settings_open");
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    auto* results = window.findChild<QListWidget*>(QStringLiteral("settingsSearchResults"));
    const auto measure = [&](const char* operation, int count, const auto& action) {
        QElapsedTimer timer;
        const qreal cpuBefore = cpuMs();
        timer.start();
        for (int i = 0; i < count; ++i) {
            action(i);
            flush();
        }
        qInfo() << "RESULTS_PERF" << operation << "count" << count << "total_ms"
                << timer.nsecsElapsed() / 1000000.0 << "cpu_ms" << cpuMs() - cpuBefore;
    };
    measure("categories_resize", 20,
            [&](int i) { window.resize(1000 + i % 2 * 100, 650 + i % 2 * 100); });
    for (const auto& query :
         {QStringLiteral("п"), QStringLiteral("пр"), QStringLiteral("про"), QStringLiteral("прок"),
          QStringLiteral("прокр"), QStringLiteral("прокру"), QStringLiteral("прокрут"),
          QStringLiteral("прокрутк"), QStringLiteral("прокрутка"), QStringLiteral("ц"),
          QStringLiteral("цв"), QStringLiteral("цве"), QStringLiteral("цвет"),
          QStringLiteral("о")}) {
        measure("typing", 1, [&](int) { search->setText(query); });
        qInfo() << "RESULTS_QUERY" << query << "count" << results->count();
    }
    search->clear();
    flush();
    measure("query", 1, [&](int) { search->setText(QStringLiteral("цвет")); });
    qInfo() << "RESULTS_COUNT" << results->count();
    measure("results_repaint", 40, [&](int) { results->viewport()->repaint(); });
    measure("results_resize", 20,
            [&](int i) { window.resize(1000 + i % 2 * 100, 650 + i % 2 * 100); });
    const auto position = window.pos();
    measure("results_move", 40, [&](int i) { window.move(position + QPoint(i % 2 * 8, 0)); });
    measure("results_scroll", 40, [&](int i) { results->verticalScrollBar()->setValue(i * 15); });
    results->verticalScrollBar()->setValue(500);
    auto* animation =
        results->findChild<QVariantAnimation*>(QStringLiteral("settingsResultsScrollAnimation"));
    measure("results_wheel", 200, [&](int i) {
        sendResultsWheel(results->viewport(), i % 4 == 0 ? 120 : -120);
        animation->setCurrentTime(qMin(16, animation->duration()));
    });
    animation->stop();
    notex::test::PaintRegionRecorder paints;
    results->viewport()->installEventFilter(&paints);
    for (const auto& query : {QStringLiteral("цвет"), QStringLiteral("о")}) {
        search->setText(query);
        flush();
        results->verticalScrollBar()->setValue(500);
        paints.clear();
        const qreal pacedCpu = cpuMs();
        QElapsedTimer paced;
        paced.start();
        for (int i = 0; i < 20; ++i) {
            sendResultsWheel(results->viewport(), -120);
            QTest::qWait(80);
        }
        QTest::qWait(250);
        qInfo() << "RESULTS_PACED_WHEEL" << query << "elapsed_ms"
                << paced.nsecsElapsed() / 1000000.0 << "cpu_ms" << cpuMs() - pacedCpu << "paints"
                << paints.paintCount() << "painted_area" << paints.paintedArea();
    }
    memorySample("before_sustained_scroll");
    for (int pass = 0; pass < 4; ++pass) {
        results->verticalScrollBar()->setValue(10000);
        flush();
        measure("sustained_wheel", 300, [&](int i) {
            sendResultsWheel(results->viewport(), i % 4 == 0 ? 120 : -120);
            animation->setCurrentTime(qMin(16, animation->duration()));
        });
        animation->stop();
        memorySample("after_sustained_scroll");
    }
    measure("repeated_typing", 60, [&](int i) {
        search->setText(i % 2 == 0 ? QStringLiteral("цве") : QStringLiteral("цвет"));
    });
    window.resize(640, 480);
    flush();
    measure("narrow_typing", 6, [&](int i) {
        search->setText(i % 2 == 0 ? QStringLiteral("п") : QStringLiteral("о"));
    });
    window.resize(320, 400);
    flush();
    measure("minimum_width_typing", 6, [&](int i) {
        search->setText(i % 2 == 0 ? QStringLiteral("п") : QStringLiteral("о"));
    });
    qInfo() << "RESULTS_IDLE_START" << QCoreApplication::applicationPid();
    const qreal idleCpu = cpuMs();
    QTest::qWait(2000);
    qInfo() << "RESULTS_IDLE_END" << "cpu_ms" << cpuMs() - idleCpu;
    memorySample("idle");
    qInfo() << "RESULTS_CPU_MS" << cpuMs();
    return 0;
}

// Замер открытия и изменения страниц, выполняемый только по явному запросу.
static int runSettingsPerformanceProbe() {
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1100, 760);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window))
        return 1;
    QTest::qWait(300);
    const auto flush = [] {
        for (int i = 0; i < 3; ++i) {
            QCoreApplication::sendPostedEvents();
            QCoreApplication::processEvents();
        }
    };
    const auto idle = [] {
        QEventLoop loop;
        QTimer::singleShot(3000, &loop, &QEventLoop::quit);
        loop.exec();
    };
    qInfo() << "PERF_IDLE_EDITOR_START";
    idle();
    qInfo() << "PERF_IDLE_EDITOR_END";
    QElapsedTimer timer;
    timer.start();
    window.showSettingsPage();
    flush();
    qInfo() << "PERF_FIRST_OPEN_MS" << timer.nsecsElapsed() / 1000000.0 << "WIDGETS"
            << window.settingsPage()->findChildren<QWidget*>().size();
    qInfo() << "PERF_IDLE_SETTINGS_START";
    idle();
    qInfo() << "PERF_IDLE_SETTINGS_END";
    window.returnToEditor();
    flush();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    qInfo() << "PERF_IDLE_CLOSED_START";
    idle();
    qInfo() << "PERF_IDLE_CLOSED_END";
    timer.restart();
    window.showSettingsPage();
    flush();
    qInfo() << "PERF_PLAIN_REOPEN_MS" << timer.nsecsElapsed() / 1000000.0;
    auto* page = window.settingsPage();
    timer.restart();
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsMenuAppearanceButtonSection")));
    openSettingsSection(
        page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ПоляSection")));
    flush();
    qInfo() << "PERF_CUSTOMIZATION_OPEN_MS" << timer.nsecsElapsed() / 1000000.0;
    auto* spin =
        page->findChild<QSpinBox*>(QStringLiteral("settingsThemeParameter_Поля.borderWidth"));
    timer.restart();
    for (int i = 0; i < 12; ++i) {
        spin->setValue(1 + i % 2);
        flush();
    }
    qInfo() << "PERF_NUMBER_MEAN_MS" << timer.nsecsElapsed() / 12000000.0;
    timer.restart();
    page->editColor(QStringLiteral("Цвет рамки"),
                    settingsAppearanceColor(QStringLiteral("Поля.border")),
                    [](const QColor& color) {
                        setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.border"), color);
                    });
    flush();
    qInfo() << "PERF_COLOR_EDITOR_OPEN_MS" << timer.nsecsElapsed() / 1000000.0;
    auto* channel = page->findChild<QSpinBox*>(QStringLiteral("colorChannel0"));
    timer.restart();
    for (int i = 0; i < 12; ++i) {
        channel->setValue(80 + i);
        flush();
    }
    qInfo() << "PERF_COLOR_MEAN_MS" << timer.nsecsElapsed() / 12000000.0;
    qInfo() << "PERF_IDLE_COLOR_START";
    idle();
    qInfo() << "PERF_IDLE_COLOR_END";
    window.returnToEditor();
    flush();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    qInfo() << "PERF_IDLE_COMPLEX_CLOSED_START";
    idle();
    qInfo() << "PERF_IDLE_COMPLEX_CLOSED_END";
    timer.restart();
    window.showSettingsPage();
    flush();
    qInfo() << "PERF_REOPEN_MS" << timer.nsecsElapsed() / 1000000.0;
    window.settingsPage()->returnToCategory();
    closeSettingsSection(window.settingsPage()->findChild<SettingsSection*>(
        QStringLiteral("settingsMenuAppearanceButtonSection")));
    for (int i = 0; i < 20; ++i) {
        window.returnToEditor();
        flush();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        window.showSettingsPage();
        flush();
    }
    window.returnToEditor();
    flush();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    qInfo() << "PERF_IDLE_REPEATED_CLOSED_START";
    idle();
    qInfo() << "PERF_IDLE_REPEATED_CLOSED_END";
    return 0;
}

int main(int argc, char** argv) {
    configureApplicationTextRasterization();
    QApplication application(argc, argv);
    application.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    application.setQuitOnLastWindowClosed(false);
    registerApplicationFonts();
    applyLogicalPixelApplicationFont(application);
    applyApplicationPalette(application);
    const bool searchProbe =
        application.arguments().contains(QStringLiteral("--search-results-performance-probe"));
    if (searchProbe ||
        application.arguments().contains(QStringLiteral("--settings-performance-probe"))) {
        qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& message) {
            const auto line = message.toUtf8();
            std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stderr);
            std::fputc('\n', stderr);
            std::fflush(stderr);
        });
        return searchProbe ? runSearchResultsPerformanceProbe() : runSettingsPerformanceProbe();
    }
    if (application.arguments().contains(QStringLiteral("--settings-theme-defaults-probe"))) {
        return application.property("notexSettingsAppearance").toMap().isEmpty() &&
                       settingsAppearanceColor(QStringLiteral("Поля.border")) ==
                           QColor("#e4e4e4") &&
                       settingsAppearanceColor(QStringLiteral("Общие.headerBackground")) ==
                           QColor("#fafafa") &&
                       settingsAppearanceFont(QStringLiteral("Кнопки")).pixelSize() == 14
                   ? 0
                   : 1;
    }
    SettingsPageTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "settings_page_tests.moc"
