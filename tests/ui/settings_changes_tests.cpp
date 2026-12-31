#include "support/settings_test_support.h"
#include "support/test_artifacts.h"
#include "support/ui_test_support.h"
#include <QDialog>

#include "ui/animation_settings.h"
#include "ui/appearance_color_settings.h"
#include "ui/application_palette.h"
#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/document_settings.h"
#include "ui/editor_shadow_settings.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/logical_pixel_font.h"
#include "ui/logical_pixel_font_editor.h"
#include "ui/main_window.h"
#include "ui/menu_visibility_settings.h"
#include "ui/message_appearance_page.h"
#include "ui/message_appearance_settings.h"
#include "ui/notification_appearance_settings.h"
#include "ui/settings_appearance.h"
#include "ui/settings_changes.h"
#include "ui/settings_page.h"
#include "ui/title_bar.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QList>
#include <QListWidget>
#include <QMimeData>
#include <QProcess>
#include <QPushButton>
#include <QScopeGuard>
#include <QStyleFactory>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>
#include <QTextEdit>
#include <QTextStream>
#include <QTimer>

#include <algorithm>
#include <memory>

using namespace notex::ui;

namespace {

void configureApplication() {
    qApp->setQuitOnLastWindowClosed(false);
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    registerApplicationFonts();
    applyLogicalPixelApplicationFont(*qApp);
    applyApplicationPalette(*qApp);
}

bool changeFont(MainWindow& window, const char* actionName) {
    auto* action = window.findChild<QAction*>(QString::fromLatin1(actionName));
    if (!action) {
        return false;
    }
    bool changed = false;
    QTimer::singleShot(0, &window, [&] {
        auto* dialog = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
        if (dialog) {
            QFont font = dialog->currentFont();
            font.setPixelSize(font.pixelSize() + 3);
            dialog->setCurrentFont(font);
            dialog->setCurrentColor(QColor(QStringLiteral("#2468ab")));
            changed = true;
            notex::test::applySettingsEditor(dialog);
        } else if (auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            modal->reject();
        }
    });
    action->trigger();
    QCoreApplication::processEvents();
    return changed;
}

bool changeWindowSettings(MainWindow& window) {
    for (const char* actionName :
         {"wordWrapAction", "lineNumbersAction", "currentLineHighlightAction", "statusBarAction",
          "findCyclicAction", "findCaseAction", "findWholeWordAction",
          "closeDocumentPanelsOnSwitchAction"}) {
        auto* action = window.findChild<QAction*>(QString::fromLatin1(actionName));
        if (!action) {
            return false;
        }
        action->setChecked(!action->isChecked());
    }
    auto* zoom = window.property("zoomInAction").value<QAction*>();
    if (!zoom) {
        return false;
    }
    zoom->trigger();
    QCoreApplication::processEvents();
    for (const char* name :
         {"fontAction", "lineNumberFontAction", "statusBarFontAction", "activeTabFontAction",
          "inactiveTabFontAction", "notificationFontAction", "contextMenuFontAction",
          "toolTipFontAction", "interfaceFontAction"}) {
        if (!changeFont(window, name)) {
            return false;
        }
    }
    auto* bar = window.findChild<TitleBar*>();
    if (!bar) {
        return false;
    }
    auto colors = bar->colorScheme();
    colors.panelBackground = QColor(QStringLiteral("#ddccbb"));
    bar->setColorScheme(colors);
    return true;
}

void changeApplicationSettings() {
    DocumentSettings documents;
    documents.allowClosingLastTab = false;
    documents.externalFilesInNewWindow = true;
    documents.smartCopy = true;
    documents.newDocumentLineEnding = notex::core::LineEnding::Cr;
    documents.newDocumentEncoding = notex::core::TextEncoding::Utf16BeBom;
    documents.encodingFallback = notex::core::EncodingFallback::Utf8;
    documents.tabSpaces = 4;
    setDocumentSettings(*qApp, documents);
    setMenuFunctionVisible(*qApp, MenuSurface::CommandBar, QStringLiteral("copyAction"), false);
    setMenuFunctionVisible(*qApp, MenuSurface::EditorContextMenu, QStringLiteral("pasteAction"),
                           false);
    setCommandBarHidden(*qApp, true);
    auto menuOrder = defaultMenuFunctionOrder(MenuSurface::CommandBar);
    menuOrder.swapItemsAt(1, 2);
    setMenuFunctionOrder(*qApp, MenuSurface::CommandBar, menuOrder);
    auto inactiveFont = contextMenuFont(*qApp);
    inactiveFont.setPixelSize(24);
    inactiveFont.setItalic(true);
    setInactiveContextMenuFont(*qApp, inactiveFont);
    setInactiveContextMenuTextColor(*qApp, QColor(QStringLiteral("#8193a5")));
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
        const auto role = static_cast<AnimationRole>(i);
        auto animation = animationSettings(*qApp, role);
        animation.enabled = false;
        animation.durationMs += 31;
        setAnimationSettings(*qApp, role, animation);
    }
    auto timing = animationTiming(*qApp);
    for (auto it = timing.begin(); it != timing.end(); ++it) {
        if (it.value().metaType().id() == QMetaType::Bool) {
            it.value() = !it.value().toBool();
        } else {
            it.value() = it.value().toInt() + 37;
        }
    }
    setAnimationTiming(*qApp, timing);
    auto effects = qtAnimationEffects(*qApp);
    for (auto it = effects.begin(); it != effects.end(); ++it) {
        it.value() = !it.value().toBool();
    }
    setQtAnimationEffects(*qApp, effects);
    setAnimationsEnabled(*qApp, false);
    for (int index = 0; index < static_cast<int>(AppearanceColorRole::Count); ++index) {
        setAppearanceColor(*qApp, static_cast<AppearanceColorRole>(index), QColor(30, 80, index));
    }
    for (int index = 0; index < static_cast<int>(CornerRadiusRole::Count); ++index) {
        setCornerRadius(*qApp, static_cast<CornerRadiusRole>(index), 21.5);
    }
    for (int index = static_cast<int>(CornerRadiusRole::TabListMenu);
         index <= static_cast<int>(CornerRadiusRole::FindFilterMenu); ++index) {
        const auto role = static_cast<CornerRadiusRole>(index);
        for (const auto part : {ContextMenuColorPart::Background, ContextMenuColorPart::Selection,
                                ContextMenuColorPart::Separator, ContextMenuColorPart::Shadow}) {
            setContextMenuColor(*qApp, role, part, QColor(40, 70, 100, 150));
        }
        setContextMenuShadowEnabled(*qApp, role, false);
        setContextMenuShadowWidth(*qApp, role, 13);
        setContextMenuShadowIntensity(*qApp, role, 62);
    }
    setEditorShadowEnabled(*qApp, false);
    setEditorShadowWidth(*qApp, 10);
    setEditorShadowColor(*qApp, Qt::red);
    setEditorShadowIntensity(*qApp, 73);
    auto notification = notificationAppearance(*qApp);
    for (auto* surface : {&notification.panel}) {
        surface->background = QColor(40, 90, 140);
        surface->borderEnabled = !surface->borderEnabled;
        surface->borderColor = Qt::blue;
        surface->borderWidth = 4;
        surface->shadowEnabled = !surface->shadowEnabled;
        surface->shadowColor = Qt::red;
        surface->shadowWidth = 12;
        surface->shadowIntensity = 61;
    }
    setNotificationAppearance(*qApp, notification);
    auto toolTip = toolTipAppearance(*qApp);
    toolTip.panel = notification.panel;
    toolTip.panel.radius = 17.5;
    // Значения должны отличаться и от собственных исходных настроек подсказок.
    toolTip.panel.borderEnabled = !defaultToolTipAppearance().panel.borderEnabled;
    setToolTipAppearance(*qApp, toolTip);
    for (const auto part :
         {FindPanelColorPart::Background, FindPanelColorPart::Border,
          FindPanelColorPart::FieldBackground, FindPanelColorPart::FieldBorder,
          FindPanelColorPart::ButtonBackground, FindPanelColorPart::Text,
          FindPanelColorPart::Placeholder, FindPanelColorPart::Glyph, FindPanelColorPart::Shadow,
          FindPanelColorPart::FieldShadow, FindPanelColorPart::FieldFocusBorder,
          FindPanelColorPart::DisabledGlyph, FindPanelColorPart::FieldSelection}) {
        setFindPanelColor(*qApp, part, QColor(100, 200, 30, 180));
    }
    setFindPanelBorderEnabled(*qApp, true);
    setFindPanelBorderWidth(*qApp, 3);
    setFindPanelFieldBorderEnabled(*qApp, false);
    setFindPanelFieldBorderWidth(*qApp, 2);
    setFindPanelShadowEnabled(*qApp, false);
    setFindPanelShadowWidth(*qApp, 11);
    setFindPanelShadowIntensity(*qApp, 66);
    setFindPanelFieldShadowEnabled(*qApp, true);
    setFindPanelFieldShadowWidth(*qApp, 4);
    setFindPanelFieldShadowIntensity(*qApp, 77);
    QFont font = findPanelAppearance(*qApp).fieldFont;
    font.setPixelSize(23);
    setFindPanelFieldFont(*qApp, font);
    font.setPixelSize(21);
    setFindPanelPlaceholderFont(*qApp, font);
    for (int index = 0; index < static_cast<int>(MessageKind::Count); ++index) {
        const auto kind = static_cast<MessageKind>(index);
        auto message = messageAppearance(*qApp, kind);
        message.card.radius = 29;
        message.backdrop.dimEnabled = false;
        setMessageAppearance(*qApp, kind, message);
    }
}

QJsonObject windowChanges(const QJsonObject& report, const QString& title) {
    for (const auto& item : report.value(QStringLiteral("windows")).toArray()) {
        if (item.toObject().value(QStringLiteral("title")).toString() == title) {
            return item.toObject().value(QStringLiteral("changes")).toObject();
        }
    }
    return {};
}

} // namespace

class SettingsChangesTests final : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase();
    void cleanup();
    void allApplicationSettingGroupsAreIncluded();
    void windowSettingsAndFontsAreIncluded();
    void restoringDefaultsRemovesChanges();
    void colorChangesBelongToTheirTheme();
    void reportIsAvailableFromBothSettingsWindows();
    void emptyReportFollowsSettings();
    void uiSettingsWithoutStorageStartWithDefaults();

  private:
    QVariantMap originalProperties_;
    QFont initialFont_;
    QPalette initialPalette_;
    QFont initialToolTipFont_;
};

void SettingsChangesTests::initTestCase() {
    configureApplication();
    MainWindow pristine;
    QCOMPARE(appearanceColor(*qApp, AppearanceColorRole::CommandBarSeparator), QColor("#b4b4b4"));
    QCOMPARE(appearanceColor(*qApp, AppearanceColorRole::EditorCaret), QColor("#191912"));
    const auto editorSettings = pristine.settingsValues().value(QStringLiteral("editor")).toMap();
    QCOMPARE(editorSettings.value(QStringLiteral("textColor")).value<QColor>(), QColor("#0b0b0b"));
    QCOMPARE(editorSettings.value(QStringLiteral("currentLineHighlight")).toBool(), false);
    const auto report = settingsChanges(*qApp);
    QVERIFY(report.value(QStringLiteral("application")).toObject().isEmpty());
    QVERIFY(report.value(QStringLiteral("windows")).toArray().isEmpty());
    QVERIFY(report.value(QStringLiteral("messages")).toObject().isEmpty());
    initialFont_ = QApplication::font();
    initialPalette_ = QApplication::palette();
    initialToolTipFont_ = toolTipFont(*qApp);
    for (const auto& name : qApp->dynamicPropertyNames()) {
        originalProperties_.insert(QString::fromLatin1(name), qApp->property(name.constData()));
    }
}

void SettingsChangesTests::cleanup() {
    QApplication::setFont(initialFont_);
    QApplication::setPalette(initialPalette_);
    setToolTipFont(*qApp, initialToolTipFont_);
    for (const auto& name : qApp->dynamicPropertyNames()) {
        if (!originalProperties_.contains(QString::fromLatin1(name))) {
            qApp->setProperty(name.constData(), QVariant());
        }
    }
    for (auto it = originalProperties_.cbegin(); it != originalProperties_.cend(); ++it) {
        qApp->setProperty(it.key().toLatin1().constData(), it.value());
    }
    applyAnimationEnvironment(*qApp);
}

void SettingsChangesTests::allApplicationSettingGroupsAreIncluded() {
    MainWindow window;
    changeApplicationSettings();
    const auto report = settingsChanges(*qApp);
    QCOMPARE(report.value(QStringLiteral("format")).toString(),
             QStringLiteral("NoteX.settingsChanges"));
    QCOMPARE(report.value(QStringLiteral("messages")).toObject().size(),
             static_cast<int>(MessageKind::Count));
    const auto shared = report.value(QStringLiteral("application")).toObject();
    QVERIFY(shared.contains(QStringLiteral("menuVisibility.commandBar.copyAction")));
    QVERIFY(shared.contains(QStringLiteral("menuVisibility.editorContextMenu.pasteAction")));
    QVERIFY(shared.contains(QStringLiteral("menuVisibility.hideCommandBar")));
    QVERIFY(shared.contains(QStringLiteral("menuVisibility.order.commandBar")));
    QVERIFY(shared.contains(QStringLiteral("inactiveContextMenuText.font.pixelSize")));
    QVERIFY(shared.contains(QStringLiteral("inactiveContextMenuText.color")));
    for (const char* key :
         {"allowClosingLastTab", "externalFilesInNewWindow", "smartCopy", "newDocumentLineEnding",
          "newDocumentEncoding", "encodingFallback", "tabSpaces"}) {
        QVERIFY(shared.contains(QStringLiteral("documents.") + QString::fromLatin1(key)));
    }
    QVERIFY(shared.contains(QStringLiteral("animations.enabled")));
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
        const auto prefix = QStringLiteral("animations.transitions.") +
                            animationSettingId(static_cast<AnimationRole>(i));
        QVERIFY(shared.contains(prefix + QStringLiteral(".enabled")));
        QVERIFY(shared.contains(prefix + QStringLiteral(".durationMs")));
    }
    for (const auto& key : animationTiming(*qApp).keys()) {
        QVERIFY(shared.contains(QStringLiteral("animations.timing.") + key));
    }
    for (const auto& key : qtAnimationEffects(*qApp).keys()) {
        QVERIFY(shared.contains(QStringLiteral("animations.qtEffects.") + key));
    }
    for (int index = 0; index < static_cast<int>(AppearanceColorRole::Count); ++index) {
        const auto key = QStringLiteral("colors.") +
                         appearanceColorSettingId(static_cast<AppearanceColorRole>(index));
        QCOMPARE(shared.value(key).toObject().value(QStringLiteral("current")).toString(),
                 QColor(30, 80, index).name(QColor::HexArgb));
    }
    for (int index = 0; index < static_cast<int>(CornerRadiusRole::Count); ++index) {
        const auto key = QStringLiteral("cornerRadii.") +
                         cornerRadiusSettingId(static_cast<CornerRadiusRole>(index));
        QCOMPARE(shared.value(key).toObject().value(QStringLiteral("current")).toDouble(), 21.5);
    }
    for (int index = static_cast<int>(CornerRadiusRole::TabListMenu);
         index <= static_cast<int>(CornerRadiusRole::FindFilterMenu); ++index) {
        const auto prefix = QStringLiteral("menus.") +
                            cornerRadiusSettingId(static_cast<CornerRadiusRole>(index)) +
                            QLatin1Char('.');
        for (const char* field : {"background", "selection", "separator", "shadowColor",
                                  "shadowEnabled", "shadowWidth", "shadowIntensity"}) {
            QVERIFY2(shared.contains(prefix + QString::fromLatin1(field)), field);
        }
    }
    for (const char* field : {"enabled", "width", "color", "intensity"}) {
        QVERIFY(shared.contains(QStringLiteral("editorShadow.") + QString::fromLatin1(field)));
    }
    for (const char* surface : {"panel"}) {
        for (const char* field :
             {"background", "borderEnabled", "borderColor", "borderWidth", "shadowEnabled",
              "shadowColor", "shadowWidth", "shadowIntensity"}) {
            const QString key = QStringLiteral("notificationAppearance.") +
                                QString::fromLatin1(surface) + QLatin1Char('.') +
                                QString::fromLatin1(field);
            QVERIFY2(shared.contains(key), qPrintable(key));
        }
    }
    QVERIFY(!shared.contains(QStringLiteral("notificationAppearance.closeButton.background")));
    QVERIFY(!shared.contains(QStringLiteral("notificationAppearance.glyph")));
    for (const char* field : {"background", "borderEnabled", "borderColor", "borderWidth", "radius",
                              "shadowEnabled", "shadowColor", "shadowWidth", "shadowIntensity"}) {
        const auto key = QStringLiteral("toolTipAppearance.panel.") + QString::fromLatin1(field);
        QVERIFY2(shared.contains(key), qPrintable(key));
    }
    QVERIFY(!shared.contains(
        QStringLiteral("cornerRadii.notexNotificationCloseHighlightCornerRadius")));
    for (const char* field : {"background",
                              "border",
                              "fieldBackground",
                              "fieldBorder",
                              "fieldFocusBorder",
                              "buttonBackground",
                              "text",
                              "placeholder",
                              "glyph",
                              "disabledGlyph",
                              "fieldSelection",
                              "fieldFont.pixelSize",
                              "placeholderFont.pixelSize",
                              "borderEnabled",
                              "borderWidth",
                              "fieldBorderEnabled",
                              "fieldBorderWidth",
                              "shadowEnabled",
                              "shadowWidth",
                              "shadowColor",
                              "shadowIntensity",
                              "fieldShadowEnabled",
                              "fieldShadowWidth",
                              "fieldShadowColor",
                              "fieldShadowIntensity"}) {
        QVERIFY2(shared.contains(QStringLiteral("findPanel.") + QString::fromLatin1(field)), field);
    }
    QVERIFY(report.value(QStringLiteral("windows")).toArray().isEmpty());
}

void SettingsChangesTests::windowSettingsAndFontsAreIncluded() {
    MainWindow first;
    first.setWindowTitle(QStringLiteral("First NoteX"));
    MainWindow second;
    second.setWindowTitle(QStringLiteral("Second NoteX"));
    QVERIFY(changeWindowSettings(first));
    second.findChild<QAction*>(QStringLiteral("wordWrapAction"))->setChecked(true);
    const auto report = settingsChanges(*qApp);
    const auto changes = windowChanges(report, first.windowTitle());
    for (const char* key : {"editor.wordWrap",
                            "editor.lineNumbers",
                            "editor.currentLineHighlight",
                            "statusBar.visible",
                            "zoomPercent",
                            "search.cyclic",
                            "search.caseSensitive",
                            "search.wholeWords",
                            "documentPanels.closeOnTabSwitch",
                            "editor.font.pixelSize",
                            "editor.textColor",
                            "editor.lineNumberFont.pixelSize",
                            "editor.lineNumberTextColor",
                            "statusBar.font.pixelSize",
                            "statusBar.textColor",
                            "tabs.activeFont.pixelSize",
                            "tabs.inactiveFont.pixelSize",
                            "titleBarColors.activeTabText",
                            "titleBarColors.inactiveTabText",
                            "titleBarColors.panelBackground",
                            "notifications.font.pixelSize",
                            "notifications.textColor"}) {
        QVERIFY2(changes.contains(QString::fromLatin1(key)), key);
    }
    QCOMPARE(changes.value(QStringLiteral("zoomPercent"))
                 .toObject()
                 .value(QStringLiteral("current"))
                 .toInt(),
             110);
    QVERIFY(
        windowChanges(report, second.windowTitle()).contains(QStringLiteral("editor.wordWrap")));
    const auto global = report.value(QStringLiteral("application")).toObject();
    for (const char* key :
         {"interface.font.pixelSize", "interface.textColor", "contextMenuText.font.pixelSize",
          "contextMenuText.color", "toolTips.font.pixelSize", "toolTips.textColor"}) {
        QVERIFY2(global.contains(QString::fromLatin1(key)), key);
    }
    // Размер текста сообщений зависит от общего размера, но сравнивается с начальным образцом.
    const auto messages = report.value(QStringLiteral("messages")).toObject();
    QCOMPARE(messages.size(), static_cast<int>(MessageKind::Count));
    const auto messageSize = messages.value(QStringLiteral("unsavedChanges"))
                                 .toObject()
                                 .value(QStringLiteral("changes"))
                                 .toObject()
                                 .value(QStringLiteral("message.font.pixelSize"))
                                 .toObject();
    QCOMPARE(messageSize.value(QStringLiteral("default")).toInt(),
             qMax(14, initialFont_.pixelSize()));
    QCOMPARE(messageSize.value(QStringLiteral("current")).toInt(),
             qMax(14, QApplication::font().pixelSize()));
    QCOMPARE(defaultMessageAppearance(*qApp).message.font.pixelSize(),
             qMax(14, QApplication::font().pixelSize()));
    MainWindow createdAfterChanges;
    const auto again = settingsChanges(*qApp);
    QCOMPARE(again.value(QStringLiteral("application")),
             report.value(QStringLiteral("application")));
    QCOMPARE(windowChanges(again, first.windowTitle()), changes);
}

void SettingsChangesTests::restoringDefaultsRemovesChanges() {
    MainWindow window;
    auto* wrap = window.findChild<QAction*>(QStringLiteral("wordWrapAction"));
    const auto oldColor = appearanceColor(*qApp, AppearanceColorRole::EditorBackground);
    const auto oldRadius = cornerRadius(*qApp, CornerRadiusRole::Editor);
    const auto oldMessage = messageAppearance(*qApp, MessageKind::SaveError);
    wrap->setChecked(true);
    setMenuFunctionVisible(*qApp, MenuSurface::CommandBar, QStringLiteral("copyAction"), false);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, Qt::red);
    setCornerRadius(*qApp, CornerRadiusRole::Editor, 25);
    auto changed = oldMessage;
    changed.card.radius = 25;
    setMessageAppearance(*qApp, MessageKind::SaveError, changed);
    QVERIFY(!settingsChanges(*qApp).value(QStringLiteral("application")).toObject().isEmpty());
    wrap->setChecked(false);
    resetMenuVisibility(*qApp);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, oldColor);
    setCornerRadius(*qApp, CornerRadiusRole::Editor, oldRadius);
    setMessageAppearance(*qApp, MessageKind::SaveError, oldMessage);
    const auto report = settingsChanges(*qApp);
    QVERIFY(report.value(QStringLiteral("application")).toObject().isEmpty());
    QVERIFY(report.value(QStringLiteral("windows")).toArray().isEmpty());
    QVERIFY(report.value(QStringLiteral("messages")).toObject().isEmpty());
}

void SettingsChangesTests::colorChangesBelongToTheirTheme() {
    const auto restore = qScopeGuard([] {
        setApplicationThemeMode(*qApp, ApplicationThemeMode::System);
        qApp->styleHints()->setColorScheme(Qt::ColorScheme::Light);
        QCoreApplication::processEvents();
    });
    MainWindow first;
    MainWindow second;
    auto* title = first.findChild<TitleBar*>();
    auto* otherTitle = second.findChild<TitleBar*>();
    QVERIFY(title && otherTitle);
    const auto background = AppearanceColorRole::EditorBackground;
    const auto textKey = QStringLiteral("Карточки.descriptionText");
    const QColor darkOverride("#b2ccbb");
    const QColor lightOverride("#d3ddc0");

    setAppearanceColor(*qApp, background, lightOverride);
    setSettingsAppearanceValue(*qApp, textKey, QColor("#526540"));
    setApplicationThemeMode(*qApp, ApplicationThemeMode::Dark);
    auto report = settingsChanges(*qApp);
    const auto shared = report.value(QStringLiteral("application")).toObject();
    const auto modeChange = shared.value(QStringLiteral("theme")).toObject();
    QCOMPARE(modeChange.value(QStringLiteral("default")), QStringLiteral("system"));
    QCOMPARE(modeChange.value(QStringLiteral("current")), QStringLiteral("dark"));
    QCOMPARE(shared.size(), 3);
    QVERIFY(report.value(QStringLiteral("windows")).toArray().isEmpty());

    const auto darkDescription = settingsAppearanceColor(textKey);
    QCOMPARE(appearanceColor(*qApp, background), QColor("#262626"));
    setAppearanceColor(*qApp, background, darkOverride);
    setSettingsAppearanceValue(*qApp, textKey, QColor("#ceeac3"));
    auto titleColors = title->colorScheme();
    titleColors.activeTabText = QColor("#efca74");
    title->setColorScheme(titleColors);
    QCOMPARE(otherTitle->colorScheme().activeTabText, QColor("#ececec"));

    auto message = messageAppearance(*qApp, MessageKind::SaveError);
    message.card.background = QColor("#34317a");
    setMessageAppearance(*qApp, MessageKind::SaveError, message);
    QVERIFY(
        messageAppearance(*qApp, MessageKind::SaveError, ApplicationTheme::Light).card.background !=
        message.card.background);

    setApplicationThemeMode(*qApp, ApplicationThemeMode::Light);
    QCOMPARE(appearanceColor(*qApp, background), lightOverride);
    QCOMPARE(settingsAppearanceColor(textKey), QColor("#526540"));
    QCOMPARE(title->colorScheme().activeTabText, otherTitle->colorScheme().activeTabText);
    report = settingsChanges(*qApp);
    const auto lightChanges = report.value(QStringLiteral("application")).toObject();
    QCOMPARE(
        lightChanges.value(QStringLiteral("theme")).toObject().value(QStringLiteral("current")),
        QStringLiteral("light"));
    const auto darkChange =
        lightChanges.value(QStringLiteral("darkColors.notexEditorBackgroundColor")).toObject();
    QCOMPARE(darkChange.value(QStringLiteral("default")), QStringLiteral("#ff262626"));
    QCOMPARE(darkChange.value(QStringLiteral("current")), QStringLiteral("#ffb2ccbb"));
    const auto window = report.value(QStringLiteral("windows")).toArray().first().toObject();
    QVERIFY(window.value(QStringLiteral("changes"))
                .toObject()
                .contains(QStringLiteral("darkColors.titleBarColors.activeTabText")));

    setApplicationThemeMode(*qApp, ApplicationThemeMode::Dark);
    QCOMPARE(appearanceColor(*qApp, background), darkOverride);
    QCOMPARE(settingsAppearanceColor(textKey), QColor("#ceeac3"));
    QCOMPARE(title->colorScheme().activeTabText, titleColors.activeTabText);
    QCOMPARE(messageAppearance(*qApp, MessageKind::SaveError).card.background,
             message.card.background);
    resetSettingsAppearance(*qApp, QStringLiteral("Карточки"));
    QCOMPARE(settingsAppearanceColor(textKey), darkDescription);
    setApplicationThemeMode(*qApp, ApplicationThemeMode::Light);
    QCOMPARE(settingsAppearanceColor(textKey), QColor("#526540"));
}

void SettingsChangesTests::reportIsAvailableFromBothSettingsWindows() {
    auto originalClipboard = std::make_unique<QMimeData>();
    if (const auto* original = QApplication::clipboard()->mimeData()) {
        for (const auto& format : original->formats()) {
            originalClipboard->setData(format, original->data(format));
        }
    }
    const auto restore = qScopeGuard([&] {
        const bool idle = notex::test::waitForClipboardIdle();
        QApplication::clipboard()->setMimeData(originalClipboard.release());
        QVERIFY(idle);
    });
    MainWindow window;
    window.setWindowTitle(QStringLiteral("Same document — NoteX"));
    window.property("zoomInAction").value<QAction*>()->trigger();
    MainWindow other;
    other.setWindowTitle(window.windowTitle());
    other.property("zoomInAction").value<QAction*>()->trigger();
    other.property("zoomInAction").value<QAction*>()->trigger();
    window.findChild<QAction*>(QStringLiteral("wordWrapAction"))->setChecked(true);
    setEditorShadowWidth(*qApp, 11);
    auto message = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    message.card.radius = 27;
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, message);
    auto* general = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(general);
    notex::test::showEmbeddedSettingsPage(general);
    QVERIFY(QTest::qWaitForWindowExposed(general));
    auto* categories = general->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
    QVERIFY(categories);
    MessageAppearancePage messages(&window);
    for (QWidget* settings : {static_cast<QWidget*>(general), static_cast<QWidget*>(&messages)}) {
        auto* open = settings->findChild<QPushButton*>(QStringLiteral("messageChangesButton"));
        if (settings != general)
            QVERIFY(open);
        QTimer::singleShot(0, settings, [&, settings] {
            auto* dialog =
                settings->window()->findChild<QWidget*>(QStringLiteral("settingsChangesPage"));
            const auto close = qScopeGuard([&] { categories->setCurrentRow(0); });
            QVERIFY(dialog);
            QVERIFY(dialog->isVisible());
            auto* text = dialog->findChild<QTextEdit*>(QStringLiteral("settingsChangesText"));
            auto* copy =
                dialog->findChild<QPushButton*>(QStringLiteral("settingsChangesCopyButton"));
            QVERIFY(text && copy);
            QVERIFY(text->isReadOnly());
            const auto content = text->toPlainText();
            const auto jsonStart = content.indexOf(QLatin1Char('{'));
            QVERIFY(jsonStart > 0);
            const auto prefix = content.left(jsonStart);
            QVERIFY(
                prefix.contains(QStringLiteral("сначала уточни нужное значение этого параметра")));
            QVERIFY(prefix.contains(
                QStringLiteral("Не выбирай значение по порядку или названию окон")));
            const auto report = QJsonDocument::fromJson(content.mid(jsonStart).toUtf8());
            QCOMPARE(report.object(), settingsChanges(*qApp));
            const auto zoom = [](const QJsonObject& changes) {
                return changes.value(QStringLiteral("zoomPercent"))
                    .toObject()
                    .value(QStringLiteral("current"))
                    .toInt();
            };
            QList<int> windowZooms;
            for (const auto& entry : report.object().value(QStringLiteral("windows")).toArray()) {
                const auto recorded = entry.toObject();
                QCOMPARE(recorded.value(QStringLiteral("title")).toString(), window.windowTitle());
                windowZooms.append(zoom(recorded.value(QStringLiteral("changes")).toObject()));
            }
            std::sort(windowZooms.begin(), windowZooms.end());
            QCOMPARE(windowZooms, QList<int>({110, 120}));
            QVERIFY(!report.object().value(QStringLiteral("application")).toObject().isEmpty());
            QVERIFY(!report.object().value(QStringLiteral("windows")).toArray().isEmpty());
            QVERIFY(!report.object().value(QStringLiteral("messages")).toObject().isEmpty());
            QVERIFY(notex::test::waitForClipboardIdle());
            copy->click();
            QCoreApplication::processEvents();
            QCOMPARE(QApplication::clipboard()->text(), text->toPlainText());
            auto* instruction = dialog->findChild<QCheckBox*>(
                QStringLiteral("settingsChangesAdditionalInstructionCheckBox"));
            QVERIFY(instruction);
            instruction->setChecked(false);
            QTRY_COMPARE(QJsonDocument::fromJson(text->toPlainText().toUtf8()).object(),
                         settingsChanges(*qApp));
            instruction->setChecked(true);
            QTRY_COMPARE(text->toPlainText(), content);
            QVERIFY(dialog->grab().save(
                QDir(notex::test::testArtifactDirectory())
                    .filePath(QStringLiteral("all-settings-changes-preview.png"))));
        });
        if (settings == general)
            general->showChanges();
        else
            open->click();
        QCoreApplication::processEvents();
    }
    QVERIFY(general->grab().save(QDir(notex::test::testArtifactDirectory())
                                     .filePath(QStringLiteral("all-settings-ui-preview.png"))));
}

void SettingsChangesTests::emptyReportFollowsSettings() {
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    window.settingsPage()->showChanges();
    auto* empty = window.findChild<QLabel*>(QStringLiteral("settingsChangesEmpty"));
    auto* report = window.findChild<QTextEdit*>(QStringLiteral("settingsChangesText"));
    auto* copy = window.findChild<QPushButton*>(QStringLiteral("settingsChangesCopyButton"));
    QVERIFY(empty && report && copy);
    QVERIFY(empty->isVisible());
    QVERIFY(!report->isVisible());
    QVERIFY(!copy->isEnabled());
    const auto initialWidth = editorShadowSettings(*qApp).width;
    setEditorShadowWidth(*qApp, initialWidth + 1);
    QTRY_VERIFY(report->isVisible());
    QVERIFY(copy->isEnabled());
    setEditorShadowWidth(*qApp, initialWidth);
    QTRY_VERIFY(empty->isVisible());
    QVERIFY(!copy->isEnabled());
}

void SettingsChangesTests::uiSettingsWithoutStorageStartWithDefaults() {
    // Этот процесс проверяет UI без PortableSettings; переносимые настройки проверяются отдельно.
    QTemporaryDir directory(QDir(notex::test::testArtifactDirectory())
                                .filePath(QStringLiteral("settings-ui-tests-XXXXXX")));
    QVERIFY(directory.isValid());
    const QByteArray legacy("[Settings]\nlegacy=true\n");
    for (const auto& name : {QStringLiteral("NoteX.ini"), QStringLiteral("NoteX.messages.ini")}) {
        QFile file(directory.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(legacy), legacy.size());
    }
    const auto initialFiles = QDir(directory.path()).entryList(QDir::Files);
    for (const auto& mode : {QStringLiteral("changed"), QStringLiteral("fresh")}) {
        QProcess process;
        process.setWorkingDirectory(directory.path());
        process.start(QCoreApplication::applicationFilePath(),
                      {QStringLiteral("--ui-settings-probe"), mode});
        QVERIFY(process.waitForStarted());
        // Холодный процесс выбирает девять шрифтов и обходит весь UI; оставляем
        // запас для системного каталога шрифтов и расширенного реестра оформления.
        QVERIFY2(process.waitForFinished(60000), qPrintable(process.errorString()));
        QCOMPARE(process.exitStatus(), QProcess::NormalExit);
        QCOMPARE(process.exitCode(), 0);
        const auto report = QJsonDocument::fromJson(process.readAllStandardOutput()).object();
        QCOMPARE(report.value(QStringLiteral("format")).toString(),
                 QStringLiteral("NoteX.settingsChanges"));
        const bool fresh = mode == QStringLiteral("fresh");
        QCOMPARE(report.value(QStringLiteral("application")).toObject().isEmpty(), fresh);
        QCOMPARE(report.value(QStringLiteral("windows")).toArray().isEmpty(), fresh);
        QCOMPARE(report.value(QStringLiteral("messages")).toObject().isEmpty(), fresh);
        QCOMPARE(QDir(directory.path()).entryList(QDir::Files), initialFiles);
        for (const auto& name : initialFiles) {
            QFile file(directory.filePath(name));
            QVERIFY(file.open(QIODevice::ReadOnly));
            QCOMPARE(file.readAll(), legacy);
        }
    }
}

int main(int argc, char* argv[]) {
    configureApplicationTextRasterization();
    QApplication application(argc, argv);
    const auto arguments = application.arguments();
    if (arguments.size() == 3 && arguments.at(1) == QStringLiteral("--ui-settings-probe")) {
        configureApplication();
        MainWindow window;
        if (arguments.at(2) == QStringLiteral("changed")) {
            if (!changeWindowSettings(window)) {
                return 2;
            }
            changeApplicationSettings();
        }
        const auto report = settingsChanges(application);
        window.close();
        QTextStream(stdout) << QJsonDocument(report).toJson(QJsonDocument::Compact);
        return 0;
    }
    SettingsChangesTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "settings_changes_tests.moc"
