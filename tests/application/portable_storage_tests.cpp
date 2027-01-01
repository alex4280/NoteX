#include "application/application_coordinator.h"
#include "application/portable_settings.h"
#include "application/portable_storage.h"
#include "application/single_instance_channel.h"
#include "core/document_file.h"
#include "support/test_artifacts.h"
#include "ui/animation_settings.h"
#include "ui/appearance_color_settings.h"
#include "ui/application_palette.h"
#include "ui/command_bar.h"
#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/custom_color_palette.h"
#include "ui/document_settings.h"
#include "ui/document_view.h"
#include "ui/editor_shadow_settings.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/logical_pixel_font.h"
#include "ui/main_window.h"
#include "ui/menu_visibility_settings.h"
#include "ui/message_appearance_settings.h"
#include "ui/notification_appearance_settings.h"
#include "ui/platform/file_dialog.h"
#include "ui/settings_appearance.h"
#include "ui/settings_changes.h"
#include "ui/settings_controls.h"
#include "ui/smooth_scroll.h"
#include "ui/status_bar_settings.h"
#include "ui/text_editor.h"
#include "ui/title_bar.h"
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QLineEdit>
#include <QMimeData>

#include <QAction>
#include <QApplication>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QJsonArray>
#include <QProcess>
#include <QPushButton>
#include <QScopeGuard>
#include <QScreen>
#include <QSettings>
#include <QStyleFactory>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <thread>
#endif

using namespace notex::application;
using namespace notex::ui;

namespace {

QByteArray contents(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

#ifdef Q_OS_WIN
struct WindowSearch final {
    DWORD pid;
    QString title;
    HWND handle = nullptr;
};

BOOL CALLBACK findWindow(HWND handle, LPARAM parameter) {
    auto& search = *reinterpret_cast<WindowSearch*>(parameter);
    DWORD pid = 0;
    GetWindowThreadProcessId(handle, &pid);
    if (pid != search.pid || !IsWindowVisible(handle))
        return TRUE;
    wchar_t title[512] = {};
    GetWindowTextW(handle, title, 512);
    if (!search.title.isEmpty() && !QString::fromWCharArray(title).contains(search.title))
        return TRUE;
    search.handle = handle;
    return FALSE;
}

HWND processWindow(const DWORD pid, const QString& title = {}) {
    WindowSearch search{pid, title};
    EnumWindows(findWindow, reinterpret_cast<LPARAM>(&search));
    return search.handle;
}

QImage captureLayeredWindow(HWND window) {
    RECT bounds{};
    if (!GetWindowRect(window, &bounds))
        return {};
    const int width = bounds.right - bounds.left;
    const int height = bounds.bottom - bounds.top;
    const HDC screen = GetDC(nullptr);
    const auto releaseScreen = qScopeGuard([&] { ReleaseDC(nullptr, screen); });
    const HDC buffer = CreateCompatibleDC(screen);
    const auto releaseBuffer = qScopeGuard([&] { DeleteDC(buffer); });
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    const HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!bitmap || !pixels)
        return {};
    const auto releaseBitmap = qScopeGuard([&] { DeleteObject(bitmap); });
    const HGDIOBJ previous = SelectObject(buffer, bitmap);
    const auto restoreBitmap = qScopeGuard([&] { SelectObject(buffer, previous); });
    if (!BitBlt(buffer, 0, 0, width, height, screen, bounds.left, bounds.top, SRCCOPY | CAPTUREBLT))
        return {};
    return QImage(static_cast<const uchar*>(pixels), width, height, QImage::Format_RGB32).copy();
}

bool copyPackage(const QString& source, const QString& destination) {
    if (!QDir().mkpath(destination))
        return false;
    for (const auto& entry :
         QDir(source).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden)) {
        if (entry.fileName() == QStringLiteral("data"))
            continue;
        const auto target = QDir(destination).filePath(entry.fileName());
        if (entry.isDir() ? !copyPackage(entry.filePath(), target)
                          : !QFile::copy(entry.filePath(), target))
            return false;
    }
    return true;
}
#endif

// Обходим реестры UI, чтобы новые роли и параметры попадали в проверку
// автоматически. Страницы и редакторы настроек в этом процессе не создаются.
void changeRegisteredSettings() {
    for (const auto mode : {ApplicationThemeMode::Dark, ApplicationThemeMode::Light}) {
        setApplicationThemeMode(*qApp, mode);
        const auto color = mode == ApplicationThemeMode::Dark ? QColor(20, 32, 18, 211)
                                                              : QColor(231, 202, 189, 199);
        for (int i = 0; i < static_cast<int>(AppearanceColorRole::Count); ++i)
            setAppearanceColor(*qApp, static_cast<AppearanceColorRole>(i), color);
        for (int i = 0; i < static_cast<int>(MessageKind::Count); ++i) {
            const auto kind = static_cast<MessageKind>(i);
            auto value = messageAppearance(*qApp, kind);
            value.backdrop.blurEnabled = true;
            value.backdrop.blurTintColor = color;
            for (auto& button : value.buttons)
                button.hoverColor = color;
            setMessageAppearance(*qApp, kind, value);
        }
        for (const auto& item : settingsAppearanceParameters()) {
            QVariant value;
            switch (item.kind) {
            case SettingsAppearanceKind::Color:
                value = color;
                break;
            case SettingsAppearanceKind::Number:
                value = item.initial.toInt() == item.minimum ? item.maximum : item.minimum;
                break;
            case SettingsAppearanceKind::Font:
                value = defaultSegoeFont(21);
                break;
            case SettingsAppearanceKind::Toggle:
                value = !item.initial.toBool();
                break;
            }
            setSettingsAppearanceValue(*qApp, item.key, value);
        }
    }
    for (const auto& profile : scrollProfiles())
        for (const auto axis : {Qt::Horizontal, Qt::Vertical})
            if (profile.directions.testFlag(axis))
                setScrollSettings(profile.id, axis, {false, 316, 126});
    for (int i = 0; i < static_cast<int>(CornerRadiusRole::Count); ++i)
        setCornerRadius(*qApp, static_cast<CornerRadiusRole>(i), 3.75);
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i)
        setAnimationSettings(*qApp, static_cast<AnimationRole>(i),
                             {false, 363, QEasingCurve::Linear});
    setAnimationsEnabled(*qApp, false);
}

int probe(const QString& root, const QString& mode) {
    const PortableStorage storage(root);
    storage.configureQtSettings();
    if (!storage.prepare().succeeded()) {
        return 2;
    }
    PortableSettings settings(storage, *qApp);
    const auto loaded = settings.load();
    if (!loaded.succeeded()) {
        return 3;
    }
    if (mode == "registry")
        changeRegisteredSettings();
    MainWindow window;
    settings.restoreWindow(window);
    if (mode == QStringLiteral("change")) {
        setApplicationThemeMode(*qApp, ApplicationThemeMode::Light);
        auto font = qApp->font();
        font.setPixelSize(18);
        font.setHintingPreference(QFont::PreferFullHinting);
        font.setVariableAxis(QFont::Tag("wght"), 450.0f);
        font.setFeature(QFont::Tag("liga"), 1);
        font.setLetterSpacing(QFont::AbsoluteSpacing, 0.5);
        qApp->setFont(font);
        setInterfaceTextColor(*qApp, QColor("#172535"));
        setTextRasterization(*qApp, TextRasterization::DirectWriteGray);
        setFindPanelFieldFont(*qApp, font);
        setFindPanelFieldShadowWidth(*qApp, 8);
        setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, QColor("#efefcd"));
        setContextMenuColor(*qApp, CornerRadiusRole::TabListMenu, ContextMenuColorPart::Selection,
                            QColor("#dceefd"));
        setContextMenuShadowWidth(*qApp, CornerRadiusRole::TabListMenu, 11);
        setEditorShadowIntensity(*qApp, 13);
        setCornerRadius(*qApp, CornerRadiusRole::TabListMenu, 7.5);
        setSettingsAppearanceValue(*qApp, QStringLiteral("Общие.categoryGap"), 9);
        setScrollSettings(QStringLiteral("documentTabs"), Qt::Horizontal, {false, 413, 137});
        qApp->setProperty("notexSettingsChangesAdditionalInstruction", false);
        StatusBarSettings layout;
        layout.statistics.order.move(0, 3);
        layout.statistics.hidden.insert("lineCountLabel");
        layout.format.visible = false;
        layout.format.order.move(1, 0);
        layout.pathOnRight = true;
        layout.reloadOnClick = true;
        setStatusBarSettings(*qApp, layout);
        auto notification = notificationAppearance(*qApp);
        notification.panel.background = QColor(16, 23, 45, 99);
        setNotificationAppearance(*qApp, notification);
        auto tip = toolTipAppearance(*qApp);
        tip.panel.radius = 13.5;
        setToolTipAppearance(*qApp, tip);
        setToolTipFont(*qApp, font);
        auto windowValues = window.persistentSettingsValues();
        auto editor = windowValues.value("editor").toMap();
        editor["font"] = font;
        editor["textColor"] = QColor("#412357");
        windowValues["editor"] = editor;
        windowValues["zoomPercent"] = 133;
        windowValues["search"] =
            QVariantMap{{"caseSensitive", true}, {"wholeWords", true}, {"cyclic", false}};
        windowValues["hiddenCommandBarColors"] =
            QVariantMap{{"panelBackground", QColor("#617281")}};
        window.restoreSettings(windowValues);
        auto documents = documentSettings(*qApp);
        documents.smartCopy = true;
        documents.tabSpaces = 4;
        setDocumentSettings(*qApp, documents);
        setMenuFunctionVisible(*qApp, MenuSurface::CommandBar, QStringLiteral("copyAction"), false);
        setMenuFunctionVisible(*qApp, MenuSurface::EditorContextMenu, QStringLiteral("pasteAction"),
                               false);
        setCommandBarHidden(*qApp, true);
        auto order = defaultMenuFunctionOrder(MenuSurface::CommandBar);
        order.swapItemsAt(1, 2);
        if (!setMenuFunctionOrder(*qApp, MenuSurface::CommandBar, order)) {
            return 5;
        }
        order = defaultMenuFunctionOrder(MenuSurface::EditorContextMenu);
        order.move(order.indexOf(QStringLiteral("selectAllAction")), 0);
        if (!setMenuFunctionOrder(*qApp, MenuSurface::EditorContextMenu, order)) {
            return 6;
        }
        auto inactiveFont = contextMenuFont(*qApp);
        inactiveFont.setPixelSize(23);
        inactiveFont.setItalic(true);
        setInactiveContextMenuFont(*qApp, inactiveFont);
        setInactiveContextMenuTextColor(*qApp, QColor(QStringLiteral("#618293")));
        setAnimationSettings(*qApp, AnimationRole::TabInsertion,
                             {true, 371, QEasingCurve::InOutCubic});
        auto appearance = messageAppearance(*qApp, MessageKind::SaveError);
        appearance.card.background = QColor(QStringLiteral("#123456"));
        appearance.message.font.setVariableAxis(QFont::Tag("wght"), 537.0f);
        appearance.message.font.setFeature(QFont::Tag("liga"), 0);
        setMessageAppearance(*qApp, MessageKind::SaveError, appearance);
        auto custom = customColorValues();
        custom[2] = QColor(3, 7, 19, 103);
        restoreCustomColors(custom);
        window.findChild<QAction*>(QStringLiteral("wordWrapAction"))->setChecked(true);
        window.findChild<QAction*>(QStringLiteral("lineNumbersAction"))->setChecked(false);
        setApplicationThemeMode(*qApp, ApplicationThemeMode::Dark);
        setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, QColor("#283142"));
        setInterfaceTextColor(*qApp, QColor("#cba987"));
        setThemeColor(window, "editor.textColor", QColor("#abcdec"), darkPalette::text);
        auto* title = window.findChild<TitleBar*>();
        auto scheme = title->colorScheme();
        scheme.activeTabText = QColor("#eeeaaa");
        title->setColorScheme(scheme);
        title->setHiddenCommandBarColors({{"panelBackground", QColor("#212732")}});
        auto darkMessage = messageAppearance(*qApp, MessageKind::SaveError);
        darkMessage.card.background = QColor("#48484a");
        setMessageAppearance(*qApp, MessageKind::SaveError, darkMessage);
        setFindPanelColor(*qApp, FindPanelColorPart::Background, QColor("#373747"));
        setSettingsAppearanceValue(*qApp, QStringLiteral("Поля.placeholder"), QColor("#ababcc"));
        auto timing = animationTiming(*qApp);
        timing["hoverDelayMs"] = 95;
        setAnimationTiming(*qApp, timing);
        setQtAnimationEffects(*qApp, qtAnimationEffects(*qApp));
        if (!settings.saveWindow(window).succeeded())
            return 4;
    } else if (mode == "reset") {
        setApplicationThemeMode(*qApp, ApplicationThemeMode::System);
        setDocumentSettings(*qApp, {});
        setStatusBarSettings(*qApp, {});
        resetScrollSettings();
        window.findChild<QAction*>("wordWrapAction")->setChecked(false);
        if (!settings.saveWindow(window).succeeded())
            return 4;
    } else if ((mode == "resave" || mode == "registry") &&
               !settings.saveWindow(window).succeeded()) {
        return 4;
    }
    const auto documents = documentSettings(*qApp);
    const auto appearance =
        messageAppearance(*qApp, MessageKind::SaveError, ApplicationTheme::Light);
    const auto report = QJsonObject{
        {"changes", settingsChanges(*qApp)},
        {"theme", static_cast<int>(applicationThemeMode())},
        {"darkBackground",
         appearanceColor(*qApp, AppearanceColorRole::EditorBackground, ApplicationTheme::Dark)
             .name()},
        {"lightBackground",
         appearanceColor(*qApp, AppearanceColorRole::EditorBackground, ApplicationTheme::Light)
             .name()},
        {"darkEditor", window.settingsValues(ApplicationTheme::Dark)
                           .value("editor")
                           .toMap()
                           .value("textColor")
                           .value<QColor>()
                           .name()},
        {"lightEditor", window.settingsValues(ApplicationTheme::Light)
                            .value("editor")
                            .toMap()
                            .value("textColor")
                            .value<QColor>()
                            .name()},
        {"darkMessage", messageAppearance(*qApp, MessageKind::SaveError, ApplicationTheme::Dark)
                            .card.background.name()},
        {"status", QJsonObject::fromVariantMap(statusBarSettings(*qApp).values())},
        {"scroll", QJsonObject::fromVariantMap(scrollSettingsValues())},
        {QStringLiteral("menuHidden"), window.findChild<CommandBar*>()->isHidden()},
        {QStringLiteral("commandOrder"),
         QJsonArray::fromStringList(menuFunctionOrder(*qApp, MenuSurface::CommandBar))},
        {QStringLiteral("contextOrder"),
         QJsonArray::fromStringList(menuFunctionOrder(*qApp, MenuSurface::EditorContextMenu))},
        {QStringLiteral("inactiveFontPixels"), inactiveContextMenuFont(*qApp).pixelSize()},
        {QStringLiteral("inactiveFontItalic"), inactiveContextMenuFont(*qApp).italic()},
        {QStringLiteral("inactiveFontColor"),
         inactiveContextMenuTextColor(*qApp, ApplicationTheme::Light).name()},
        {QStringLiteral("toolbarCopy"),
         menuFunctionVisible(*qApp, MenuSurface::CommandBar, QStringLiteral("copyAction"))},
        {QStringLiteral("menuCopy"),
         menuFunctionVisible(*qApp, MenuSurface::EditorContextMenu, QStringLiteral("copyAction"))},
        {QStringLiteral("menuPaste"),
         menuFunctionVisible(*qApp, MenuSurface::EditorContextMenu, QStringLiteral("pasteAction"))},
        {QStringLiteral("smartCopy"), documents.smartCopy},
        {QStringLiteral("customColorAlpha"), customColorValues().at(2).value<QColor>().alpha()},
        {QStringLiteral("tabSpaces"), documents.tabSpaces},
        {QStringLiteral("animationMs"),
         animationSettings(*qApp, AnimationRole::TabInsertion).durationMs},
        {QStringLiteral("messageColor"), appearance.card.background.name()},
        {QStringLiteral("axis"), appearance.message.font.variableAxisValue(QFont::Tag("wght"))},
        {QStringLiteral("feature"),
         static_cast<qint64>(appearance.message.font.featureValue(QFont::Tag("liga")))},
        {QStringLiteral("wordWrap"),
         window.findChild<QAction*>(QStringLiteral("wordWrapAction"))->isChecked()},
        {QStringLiteral("lineNumbers"),
         window.findChild<QAction*>(QStringLiteral("lineNumbersAction"))->isChecked()},
    };
    QTextStream(stdout) << QJsonDocument(report).toJson(QJsonDocument::Compact);
    return 0;
}

} // namespace

// Изолированные проверки путей, INI, миграции и нового процесса; пользовательские данные не
// используются.
class PortableStorageTests final : public QObject {
    Q_OBJECT
  private slots:
    void pathsIgnoreWorkingDirectory();
    void iniRoundTripPreservesTypes();
    void settingsSurviveNewProcessAndMove();
    void recentDocumentsPersistAcrossWindowsAndRestarts();
    void qtFileDialogStateStaysInsideData();
    void legacyMessagesAreCopiedAndRetained();
    void corruptSettingsAreNotOverwritten();
    void previousFormatIsBackedUp();
    void invalidGroupsAreNotOverwritten();
    void lastAcceptedWindowWinsWithoutSessionData();
    void invalidSettingsAreRejected_data();
    void invalidSettingsAreRejected();
    void partialDocumentSettingsUseDefaults();
    void olderMenuSettingsUseDefaultLayout();
    void blockedDataDirectoryFails();
    void readOnlySettingsFail();
    void copiesUseIndependentChannels();
    void copiedLiveLockDoesNotBlockAnotherFolder();
    void userDocumentsRemainUnrestricted();
    void cancelledCloseDoesNotSaveSettings();
    void nativeFileDialogsCancelWithoutQtRegistryWrites();
    void packagedApplicationRestoresSettingsAfterRestart();
};

void PortableStorageTests::pathsIgnoreWorkingDirectory() {
    QTemporaryDir other;
    QVERIFY(other.isValid());
    const auto previous = QDir::currentPath();
    const PortableStorage before;
    QVERIFY(QDir::setCurrent(other.path()));
    const PortableStorage after;
    QVERIFY(QDir::setCurrent(previous));
    QCOMPARE(before.dataDirectory(), after.dataDirectory());
    QCOMPARE(after.dataDirectory(), QDir(QCoreApplication::applicationDirPath()).filePath("data"));
    QCOMPARE(before.serverName(), after.serverName());
}

void PortableStorageTests::iniRoundTripPreservesTypes() {
    QTemporaryDir root;
    const PortableStorage storage(root.path());
    QFont font(QStringLiteral("Consolas"));
    font.setPixelSize(19);
    font.setStyleName("Bold Italic");
    font.setWeight(QFont::Bold);
    font.setItalic(true);
    font.setUnderline(true);
    font.setOverline(true);
    font.setStrikeOut(true);
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setStyleStrategy(QFont::NoSubpixelAntialias);
    font.setStretch(110);
    font.setCapitalization(QFont::SmallCaps);
    font.setLetterSpacing(QFont::AbsoluteSpacing, 1.5);
    font.setWordSpacing(2.5);
    font.setKerning(false);
    font.setVariableAxis(QFont::Tag("wght"), 537.0f);
    font.setFeature(QFont::Tag("liga"), 0);
    const QVariantMap values{
        {QStringLiteral("application"),
         QVariantMap{{QStringLiteral("font"), font},
                     {QStringLiteral("color"), QColor(7, 21, 44, 93)},
                     {QStringLiteral("nested"), QVariantMap{{QStringLiteral("bool"), false},
                                                            {QStringLiteral("integer"), 42},
                                                            {QStringLiteral("real"), 2.5}}}}},
        {QStringLiteral("window"),
         QVariantMap{{QStringLiteral("geometry"), QByteArray("geometry")}}}};
    QVERIFY2(storage.save(values).succeeded(), qPrintable(storage.save(values).error));
    const auto loaded = storage.load();
    QVERIFY2(loaded.succeeded(), qPrintable(loaded.error));
    const auto restored = loaded.values.value("application").toMap().value("font").value<QFont>();
    QCOMPARE(restored.resolveMask(), font.resolveMask());
    QCOMPARE(restored.capitalization(), font.capitalization());
    QCOMPARE(restored.hintingPreference(), font.hintingPreference());
    QCOMPARE(restored.styleStrategy(), font.styleStrategy());
    QCOMPARE(restored.featureValue(QFont::Tag("liga")), font.featureValue(QFont::Tag("liga")));
    QCOMPARE(loaded.values, values);
    QCOMPARE(loaded.values.value("application")
                 .toMap()
                 .value("font")
                 .value<QFont>()
                 .variableAxisValue(QFont::Tag("wght")),
             537.0f);
    QCOMPARE(QDir(root.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot), QStringList{"data"});
    QCOMPARE(QDir(storage.dataDirectory()).entryList(QDir::Files | QDir::Hidden),
             QStringList{"settings.ini"});
}

void PortableStorageTests::settingsSurviveNewProcessAndMove() {
    QTemporaryDir source;
    QTemporaryDir destination;
    QTemporaryDir working;
    const auto run = [&](const QString& root, const QString& mode) {
        QProcess process;
        process.setWorkingDirectory(working.path());
        process.start(QCoreApplication::applicationFilePath(), {"--portable-probe", root, mode});
        if (!process.waitForFinished(30000) || process.exitCode() != 0) {
            qWarning() << process.readAllStandardError() << process.errorString();
            return QJsonObject{};
        }
        return QJsonDocument::fromJson(process.readAllStandardOutput()).object();
    };
    const auto defaults = run(source.path(), QStringLiteral("read"));
    QVERIFY(!defaults.isEmpty());
    QVERIFY(!defaults.value("menuHidden").toBool());
    QCOMPARE(defaults.value("commandOrder").toArray(),
             QJsonArray::fromStringList(defaultMenuFunctionOrder(MenuSurface::CommandBar)));
    QCOMPARE(defaults.value("contextOrder").toArray(),
             QJsonArray::fromStringList(defaultMenuFunctionOrder(MenuSurface::EditorContextMenu)));
    const auto changed = run(source.path(), QStringLiteral("change"));
    QVERIFY(!changed.isEmpty());
    QVERIFY(changed.value("smartCopy").toBool());
    QCOMPARE(changed.value("customColorAlpha").toInt(), 103);
    QCOMPARE(changed.value("tabSpaces").toInt(), 4);
    QCOMPARE(changed.value("animationMs").toInt(), 371);
    QCOMPARE(changed.value("messageColor").toString(), QStringLiteral("#123456"));
    QCOMPARE(changed.value("axis").toInt(), 537);
    QVERIFY(changed.value("wordWrap").toBool());
    QVERIFY(!changed.value("lineNumbers").toBool());
    QVERIFY(!changed.value("toolbarCopy").toBool());
    QVERIFY(changed.value("menuCopy").toBool());
    QVERIFY(!changed.value("menuPaste").toBool());
    QVERIFY(changed.value("menuHidden").toBool());
    QVERIFY(changed.value("commandOrder").toArray() != defaults.value("commandOrder").toArray());
    QVERIFY(changed.value("contextOrder").toArray() != defaults.value("contextOrder").toArray());
    QCOMPARE(changed.value("inactiveFontPixels").toInt(), 23);
    QVERIFY(changed.value("inactiveFontItalic").toBool());
    QCOMPARE(changed.value("inactiveFontColor").toString(), QStringLiteral("#618293"));
    QCOMPARE(changed.value("theme").toInt(), static_cast<int>(ApplicationThemeMode::Dark));
    QCOMPARE(changed.value("lightBackground").toString(), "#efefcd");
    QCOMPARE(changed.value("darkBackground").toString(), "#283142");
    QCOMPARE(changed.value("darkEditor").toString(), "#abcdec");
    QCOMPARE(changed.value("lightEditor").toString(), "#412357");
    QCOMPARE(changed.value("darkMessage").toString(), "#48484a");
    QVERIFY(changed.value("status") != defaults.value("status"));
    QVERIFY(changed.value("scroll") != defaults.value("scroll"));
    const auto changes = changed.value("changes").toObject();
    QVERIFY(changes.value("application").toObject().contains("documents.smartCopy"));
    QVERIFY(!changes.value("windows").toArray().isEmpty());
    const auto fresh = run(source.path(), QStringLiteral("read"));
    QCOMPARE(fresh, changed);
    QCOMPARE(run(source.path(), "resave"), changed);
    QCOMPARE(run(source.path(), "read"), changed);
    QVERIFY(QDir().mkpath(PortableStorage(destination.path()).dataDirectory()));
    QVERIFY(QFile::copy(PortableStorage(source.path()).settingsFilePath(),
                        PortableStorage(destination.path()).settingsFilePath()));
    // Старое расположение становится недоступным: зависимость от него не сможет пройти проверку.
    QVERIFY(source.remove());
    const auto moved = run(destination.path(), QStringLiteral("read"));
    QCOMPARE(moved, changed);
    const auto reset = run(destination.path(), "reset");
    QCOMPARE(reset.value("status"), defaults.value("status"));
    QCOMPARE(reset.value("scroll"), defaults.value("scroll"));
    QCOMPARE(reset.value("theme"), defaults.value("theme"));
    QCOMPARE(reset.value("wordWrap"), defaults.value("wordWrap"));
    QVERIFY(!reset.value("changes")
                 .toObject()
                 .value("application")
                 .toObject()
                 .contains("documents.smartCopy"));
    QCOMPARE(run(destination.path(), "read"), reset);
    QTemporaryDir registry;
    const auto all = run(registry.path(), "registry");
    QVERIFY(!all.isEmpty());
    QCOMPARE(all.value("theme").toInt(), static_cast<int>(ApplicationThemeMode::Light));
    QCOMPARE(run(registry.path(), "resave"), all);
    QCOMPARE(run(registry.path(), "read"), all);
    QCOMPARE(QDir(working.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
             QStringList{});
}

void PortableStorageTests::recentDocumentsPersistAcrossWindowsAndRestarts() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    PortableStorage storage(root.path());
    QStringList paths;
    for (int i = 0; i < 21; ++i) {
        QFile file(root.filePath(QStringLiteral("Текст & %1.txt").arg(i)));
        QVERIFY(file.open(QIODevice::WriteOnly));
        paths.prepend(file.fileName());
    }
    {
        PortableSettings settings(storage, *qApp);
        QVERIFY(settings.load().succeeded());
        ApplicationCoordinator coordinator;
        connect(&coordinator, &ApplicationCoordinator::recentDocumentsChanged, &coordinator,
                [&](const QStringList& items) {
                    QVERIFY(settings.saveRecentDocuments(items).succeeded());
                });
        auto* first = coordinator.createWindow({paths.last()});
        auto* second = coordinator.createWindow();
        QCOMPARE(settings.recentDocuments(), QStringList{paths.last()});
        QVERIFY(settings.saveWindow(*first).succeeded());
        const auto snapshot = storage.load().values.value("window");
        second->findChild<QAction*>("wordWrapAction")->setChecked(true);
        for (int i = 19; i >= 0; --i)
            second->fileDropped(paths.at(i));
        paths.removeLast();
        QCOMPARE(settings.recentDocuments(), paths);
        second->fileDropped(paths.at(7));
        paths.move(7, 0);
        QCOMPARE(second->documentCount(), 21);
        const auto saved = storage.load();
        QVERIFY(saved.succeeded());
        QCOMPARE(saved.values.value("recentDocuments").toStringList(), paths);
        QCOMPARE(saved.values.value("window"), snapshot);
        QVERIFY(settings.saveWindow(*first).succeeded());
    }
    PortableSettings next(storage, *qApp);
    QVERIFY(next.load().succeeded());
    QCOMPARE(next.recentDocuments(), paths);
    QVERIFY(next.saveRecentDocuments({}).succeeded());
    PortableSettings cleared(storage, *qApp);
    QVERIFY(cleared.load().succeeded());
    QVERIFY(cleared.recentDocuments().isEmpty());
}

void PortableStorageTests::qtFileDialogStateStaysInsideData() {
    QTemporaryDir root;
    const PortableStorage storage(root.path());
    QVERIFY(storage.prepare().succeeded());
    storage.configureQtSettings();
    for (const auto scope : {QSettings::UserScope, QSettings::SystemScope}) {
        QSettings qt(QSettings::IniFormat, scope, QStringLiteral("QtProject"));
        QCOMPARE(QFileInfo(qt.fileName()).absolutePath(), storage.dataDirectory());
        QCOMPARE(qt.format(), QSettings::IniFormat);
    }
#ifndef Q_OS_WIN
    for (const bool native : {true, false}) {
        QFileDialog dialog;
        dialog.setOption(QFileDialog::DontUseNativeDialog, !native);
        dialog.setDirectory(root.path());
    }
    QSettings qt(QSettings::UserScope, QStringLiteral("QtProject"));
    qt.sync();
    QCOMPARE(qt.status(), QSettings::NoError);
    QVERIFY(qt.contains(QStringLiteral("FileDialog/qtVersion")));
    QVERIFY(QFileInfo::exists(qt.fileName()));
#else
    // Scope-конструктор Qt на Windows жёстко выбирает NativeFormat: приложение
    // поэтому использует IFileDialog и не создаёт QFileDialog вообще.
    QSettings legacy(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("QtProject"));
    const QStringList keys = legacy.allKeys();
    QVariantMap before;
    for (const QString& key : keys)
        before.insert(key, legacy.value(key));
    {
        SettingsColorEditor dialog;
        dialog.setCurrentColor(QColor("#2468ac"));
        dialog.show();
        QTest::qWait(20);
        auto* add = dialog.findChild<QPushButton*>(QStringLiteral("storeCustomColorButton"));
        QVERIFY(add);
        add->click();
        QCOMPARE(customColorValues().at(0).value<QColor>(), QColor("#2468ac"));
        auto* cell = dialog.findChild<QPushButton*>(QStringLiteral("customColor3"));
        QVERIFY(cell && cell->acceptDrops());
        QMimeData mime;
        mime.setColorData(QColor(33, 44, 55, 128));
        QDragEnterEvent enter(QPoint(5, 5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(cell, &enter);
        QVERIFY(enter.isAccepted());
        QDropEvent drop(QPointF(5, 5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(cell, &drop);
        QVERIFY(drop.isAccepted());
        QCOMPARE(customColorValues().at(3).value<QColor>(), QColor(33, 44, 55, 128));
        QVERIFY(dialog.grab().save(QDir(notex::test::testArtifactDirectory())
                                       .filePath(QStringLiteral("portable-color-dialog.png"))));
        dialog.close();
    }
    legacy.sync();
    QCOMPARE(legacy.allKeys(), keys);
    for (const QString& key : keys)
        QCOMPARE(legacy.value(key), before.value(key));
#endif
}

void PortableStorageTests::legacyMessagesAreCopiedAndRetained() {
    QTemporaryDir root;
    const PortableStorage storage(root.path());
    QVERIFY(storage.prepare().succeeded());
    {
        QSettings legacy(storage.legacyMessagesFilePath(), QSettings::IniFormat);
        legacy.setValue(
            "Messages/saveError",
            QVariantMap{{QStringLiteral("card"),
                         QVariantMap{{QStringLiteral("background"), QColor("#abcdef")}}}});
        legacy.sync();
    }
    const auto original = contents(storage.legacyMessagesFilePath());
    PortableSettings settings(storage, *qApp);
    QVERIFY(settings.load().succeeded());
    // Старый файл содержал только светлую палитру независимо от текущей темы ОС.
    setApplicationThemeMode(*qApp, ApplicationThemeMode::Light);
    QCOMPARE(messageAppearance(*qApp, MessageKind::SaveError).card.background, QColor("#abcdef"));
    QVERIFY(storage.load().succeeded());
    QVERIFY(QFileInfo::exists(storage.settingsFilePath()));
    QCOMPARE(contents(storage.legacyMessagesFilePath()), original);
    // После переноса старый файл не перезаписывает новые настройки.
    auto appearance = messageAppearance(*qApp, MessageKind::SaveError);
    appearance.card.background = QColor("#778899");
    setMessageAppearance(*qApp, MessageKind::SaveError, appearance);
    MainWindow window;
    QVERIFY(settings.saveWindow(window).succeeded());
    PortableSettings next(storage, *qApp);
    QVERIFY(next.load().succeeded());
    QCOMPARE(messageAppearance(*qApp, MessageKind::SaveError).card.background, QColor("#778899"));
    QCOMPARE(contents(storage.legacyMessagesFilePath()), original);
}

void PortableStorageTests::corruptSettingsAreNotOverwritten() {
    QTemporaryDir root;
    const PortableStorage storage(root.path());
    QVERIFY(storage.prepare().succeeded());
    QFile broken(storage.settingsFilePath());
    QVERIFY(broken.open(QIODevice::WriteOnly));
    const QByteArray bytes("[General]\nformatVersion=999\n");
    QCOMPARE(broken.write(bytes), bytes.size());
    broken.close();
    QVERIFY(!storage.load().succeeded());
    QCOMPARE(contents(storage.settingsFilePath()), bytes);
}

void PortableStorageTests::previousFormatIsBackedUp() {
    QTemporaryDir root;
    const PortableStorage storage(root.path());
    QVERIFY(storage.prepare().succeeded());
    {
        QSettings old(storage.settingsFilePath(), QSettings::IniFormat);
        old.setValue("formatVersion", 1);
        old.setValue("Settings/application", QVariantMap{{"textColor", QColor("#334455")}});
        old.setValue("Settings/window", QVariantMap{{"zoomPercent", 145}});
        old.sync();
        QCOMPARE(old.status(), QSettings::NoError);
    }
    const auto original = contents(storage.settingsFilePath());
    PortableSettings settings(storage, *qApp);
    QVERIFY(settings.load().succeeded());
    MainWindow window;
    settings.restoreWindow(window);
    QCOMPARE(window.settingsValues().value("zoomPercent").toInt(), 145);
    QCOMPARE(interfaceTextColor(*qApp, ApplicationTheme::Light), QColor("#334455"));
    const auto backup = storage.settingsFilePath() + ".v1.bak";
    QFile existing(backup);
    QVERIFY(existing.open(QIODevice::WriteOnly));
    QCOMPARE(existing.write("other"), 5);
    existing.close();
    QVERIFY(!settings.saveWindow(window).succeeded());
    QCOMPARE(contents(backup), QByteArray("other"));
    QCOMPARE(contents(storage.settingsFilePath()), original);
    QVERIFY(existing.remove());
    QVERIFY(settings.saveWindow(window).succeeded());
    QCOMPARE(contents(backup), original);
    // Восстановление исходного файла после прерванного обновления формата.
    QVERIFY(QFile::remove(storage.settingsFilePath()));
    QVERIFY(QFile::copy(backup, storage.settingsFilePath()));
    QVERIFY(settings.saveWindow(window).succeeded());
    QCOMPARE(contents(backup), original);
    QVERIFY(storage.load().succeeded());
    QVERIFY(contents(storage.settingsFilePath()) != original);
}

void PortableStorageTests::invalidGroupsAreNotOverwritten() {
    const auto invalid = QList<QVariantMap>{
        {{"theme", 9}},
        {{"textRasterization", -1}},
        {{"font", "Consolas"}},
        {{"statusBarLayout",
          QVariantMap{{"format", QVariantMap{{"order", QStringList{"zoomLabel", "zoomLabel"}}}}}}},
        {{"properties", QVariantMap{{"notexEditorShadowWidth", -1}}}},
        {{"properties",
          QVariantMap{{"notexAnimation_tabInsertion", QVariantMap{{"durationMs", 7000}}}}}},
        {{"properties", QVariantMap{{"notexSettingsAppearance",
                                     QVariantMap{{QStringLiteral("Общие.categoryGap"), -1}}}}}},
        {{"darkColors", QVariantMap{{"editor", QVariantMap{{"current", false}}}}}}};
    MainWindow window;
    for (const auto& shared : invalid) {
        QTemporaryDir root;
        const PortableStorage storage(root.path());
        QVERIFY(storage.save({{"application", shared}}).succeeded());
        const auto bytes = contents(storage.settingsFilePath());
        PortableSettings settings(storage, *qApp);
        QVERIFY2(!settings.load().succeeded(), qPrintable(shared.firstKey()));
        QVERIFY(!settings.saveWindow(window).succeeded());
        QCOMPARE(contents(storage.settingsFilePath()), bytes);
    }
    QTemporaryDir root;
    const PortableStorage storage(root.path());
    QVERIFY(storage.save({{"window", QVariantMap{{"zoomPercent", 999}}}}).succeeded());
    PortableSettings settings(storage, *qApp);
    QVERIFY(!settings.load().succeeded());
    auto bytes = contents(storage.settingsFilePath());
    bytes[bytes.indexOf("values=") + 9] ^= 1;
    QFile file(storage.settingsFilePath());
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(bytes), bytes.size());
    file.close();
    QVERIFY(!storage.load().succeeded());
    QVERIFY(!storage.save({}).succeeded());
    QCOMPARE(contents(storage.settingsFilePath()), bytes);
}

void PortableStorageTests::lastAcceptedWindowWinsWithoutSessionData() {
    for (const bool reverse : {true, false}) {
        QTemporaryDir root;
        const PortableStorage storage(root.path());
        PortableSettings settings(storage, *qApp);
        QVERIFY(settings.load().succeeded());
        MainWindow a, b;
        for (auto* window : {&a, &b}) {
            settings.restoreWindow(*window);
            window->setSettingsSaveHandler(
                [&, window] { return settings.saveWindow(*window).succeeded(); });
            window->addUntitledDocument()->editor()->setPlainText("session-document");
            window->findChild<QLineEdit*>("findTextEdit")->setText("session-query");
            window->findChild<QLineEdit*>("replaceTextEdit")->setText("session-replace");
        }
        a.findChild<QAction*>("wordWrapAction")->setChecked(true);
        QVERIFY(!b.findChild<QAction*>("wordWrapAction")->isChecked());
        auto& first = reverse ? b : a;
        auto& last = reverse ? a : b;
        QVERIFY(first.close());
        const auto bytes = contents(storage.settingsFilePath());
        QVERIFY(!bytes.isEmpty());
        last.setCloseRequestHandler([] { return false; });
        QVERIFY(!last.close());
        QCOMPARE(contents(storage.settingsFilePath()), bytes);
        last.setCloseRequestHandler([] { return true; });
        QVERIFY(last.close());
        const auto read = storage.load();
        QVERIFY(read.succeeded());
        QByteArray payload;
        QDataStream out(&payload, QIODevice::WriteOnly);
        out << read.values;
        QByteArray marker;
        QDataStream needle(&marker, QIODevice::WriteOnly);
        needle << QStringLiteral("session-");
        QVERIFY(!payload.contains(marker.mid(4)));
        PortableSettings next(storage, *qApp);
        QVERIFY(next.load().succeeded());
        MainWindow restored;
        next.restoreWindow(restored);
        QCOMPARE(restored.documentCount(), 0);
        QCOMPARE(restored.findChild<QAction*>("wordWrapAction")->isChecked(), reverse);
        QVERIFY(restored.findChild<QLineEdit*>("findTextEdit")->text().isEmpty());
    }
}

void PortableStorageTests::invalidSettingsAreRejected_data() {
    QTest::addColumn<QVariant>("properties");
    QTest::newRow("invalid-properties") << QVariant(QStringLiteral("broken"));
    QTest::newRow("invalid-menu-group") << QVariant(
        QVariantMap{{QString::fromLatin1(kMenuVisibilityProperty), QStringLiteral("broken")}});
    QTest::newRow("invalid-menu-surface") << QVariant(
        QVariantMap{{QString::fromLatin1(kMenuVisibilityProperty),
                     QVariantMap{{QStringLiteral("commandBar"), QStringLiteral("broken")}}}});
    QTest::newRow("invalid-menu-command") << QVariant(QVariantMap{
        {QString::fromLatin1(kMenuVisibilityProperty),
         QVariantMap{{QStringLiteral("editorContextMenu"),
                      QVariantMap{{QStringLiteral("copyAction"), QStringLiteral("false")}}}}}});
    const auto menuRow = [](const char* name, const QVariantMap& values) {
        QTest::newRow(name) << QVariant(
            QVariantMap{{QString::fromLatin1(kMenuVisibilityProperty), values}});
    };
    menuRow("invalid-hide-panel", {{QStringLiteral("hideCommandBar"), QStringLiteral("false")}});
    menuRow("invalid-order-group", {{QStringLiteral("order"), QStringLiteral("broken")}});
    menuRow("invalid-order-type",
            {{QStringLiteral("order"),
              QVariantMap{{QStringLiteral("editorContextMenu"), QStringLiteral("broken")}}}});
    const auto orderRow = [&](const char* name, const QStringList& order) {
        menuRow(name, {{QStringLiteral("order"),
                        QVariantMap{{QStringLiteral("editorContextMenu"), order}}}});
    };
    auto order = defaultMenuFunctionOrder(MenuSurface::EditorContextMenu);
    order.swapItemsAt(0, 1);
    orderRow("leading-separator", order);
    order = defaultMenuFunctionOrder(MenuSurface::EditorContextMenu);
    order.swapItemsAt(order.lastIndexOf(QStringLiteral("separator")), order.size() - 1);
    orderRow("trailing-separator", order);
    order = defaultMenuFunctionOrder(MenuSurface::EditorContextMenu);
    order[2] = QStringLiteral("copyAction");
    orderRow("duplicate-command", order);
    order[2] = QStringLiteral("unknownAction");
    orderRow("unknown-command", order);
    order = defaultMenuFunctionOrder(MenuSurface::EditorContextMenu);
    order.removeAll(QStringLiteral("pasteAction"));
    orderRow("missing-command", order);
    QTest::newRow("invalid-document-group") << QVariant(
        QVariantMap{{QString::fromLatin1(kDocumentSettingsProperty), QStringLiteral("broken")}});
    const auto row = [](const char* name, const char* key, const QVariant& value) {
        QTest::newRow(name) << QVariant(
            QVariantMap{{QString::fromLatin1(kDocumentSettingsProperty),
                         QVariantMap{{QString::fromLatin1(key), value}}}});
    };
    row("negative-encoding", "newDocumentEncoding", -1);
    row("unknown-encoding", "newDocumentEncoding", 5);
    row("negative-ending", "newDocumentLineEnding", -1);
    row("unknown-ending", "newDocumentLineEnding", 3);
    row("negative-fallback", "encodingFallback", -1);
    row("unknown-fallback", "encodingFallback", 3);
    row("negative-tab", "tabSpaces", -1);
    row("unsupported-tab", "tabSpaces", 3);
    row("text-tab", "tabSpaces", QStringLiteral("4"));
    row("fractional-tab", "tabSpaces", 4.5);
    row("text-encoding", "newDocumentEncoding", QStringLiteral("0"));
    row("text-ending", "newDocumentLineEnding", QStringLiteral("0"));
    row("text-fallback", "encodingFallback", QStringLiteral("0"));
    row("text-smart-copy", "smartCopy", QStringLiteral("false"));
    row("integer-close-policy", "allowClosingLastTab", 1);
    row("integer-window-policy", "externalFilesInNewWindow", 0);
}

void PortableStorageTests::invalidSettingsAreRejected() {
    QFETCH(QVariant, properties);
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const PortableStorage storage(root.path());
    const QVariantMap values{
        {QStringLiteral("application"), QVariantMap{{QStringLiteral("properties"), properties}}},
        {QStringLiteral("window"), QVariantMap{}}};
    QVERIFY(storage.save(values).succeeded());
    const auto originalFile = contents(storage.settingsFilePath());
    const auto originalProperty = qApp->property(kDocumentSettingsProperty);
    const auto restore =
        qScopeGuard([&] { qApp->setProperty(kDocumentSettingsProperty, originalProperty); });
    auto current = DocumentSettings{};
    current.smartCopy = true;
    current.tabSpaces = 8;
    setDocumentSettings(*qApp, current);
    const auto before = documentSettingsValues(*qApp);
    PortableSettings settings(storage, *qApp);
    const auto loaded = settings.load();
    QVERIFY2(!loaded.succeeded(), "Invalid document settings were silently accepted");
    QVERIFY(loaded.error.contains(QDir::toNativeSeparators(storage.settingsFilePath())));
    QCOMPARE(documentSettingsValues(*qApp), before);
    QCOMPARE(contents(storage.settingsFilePath()), originalFile);
}

void PortableStorageTests::olderMenuSettingsUseDefaultLayout() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const PortableStorage storage(root.path());
    const auto original = qApp->property(kMenuVisibilityProperty);
    const auto restore = qScopeGuard([&] { qApp->setProperty(kMenuVisibilityProperty, original); });
    resetMenuVisibility(*qApp);
    const QVariantMap oldVisibility{
        {QStringLiteral("commandBar"), QVariantMap{{QStringLiteral("copyAction"), false}}}};
    QVERIFY(storage
                .save({{QStringLiteral("application"),
                        QVariantMap{{QStringLiteral("properties"),
                                     QVariantMap{{QString::fromLatin1(kMenuVisibilityProperty),
                                                  oldVisibility}}}}}})
                .succeeded());
    PortableSettings settings(storage, *qApp);
    QVERIFY(settings.load().succeeded());
    QVERIFY(!commandBarHidden(*qApp));
    QCOMPARE(menuFunctionOrder(*qApp, MenuSurface::CommandBar),
             defaultMenuFunctionOrder(MenuSurface::CommandBar));
    QCOMPARE(menuFunctionOrder(*qApp, MenuSurface::EditorContextMenu),
             defaultMenuFunctionOrder(MenuSurface::EditorContextMenu));
    QVERIFY(!menuFunctionVisible(*qApp, MenuSurface::CommandBar, QStringLiteral("copyAction")));
    QVERIFY(
        menuFunctionVisible(*qApp, MenuSurface::EditorContextMenu, QStringLiteral("copyAction")));
}

void PortableStorageTests::partialDocumentSettingsUseDefaults() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const PortableStorage storage(root.path());
    QVERIFY(storage
                .save({{QStringLiteral("application"),
                        QVariantMap{{QStringLiteral("properties"),
                                     QVariantMap{{QString::fromLatin1(kDocumentSettingsProperty),
                                                  QVariantMap{{QStringLiteral("smartCopy"), true},
                                                              {"futureField", 123}}},
                                                 {"futureProperty", QColor("#123456")}}}}},
                       {QStringLiteral("window"), QVariantMap{{"futureGroup", 42}}}})
                .succeeded());
    const auto originalProperty = qApp->property(kDocumentSettingsProperty);
    const auto restore =
        qScopeGuard([&] { qApp->setProperty(kDocumentSettingsProperty, originalProperty); });
    PortableSettings settings(storage, *qApp);
    QVERIFY(settings.load().succeeded());
    QVERIFY(!qApp->property("futureProperty").isValid());
    const auto documents = documentSettings(*qApp);
    QVERIFY(documents.smartCopy);
    QCOMPARE(documents.tabSpaces, 0);
    QCOMPARE(documents.newDocumentEncoding, notex::core::TextEncoding::Utf8);
    QCOMPARE(documents.newDocumentLineEnding, notex::core::LineEnding::Crlf);
    QCOMPARE(documents.encodingFallback, notex::core::EncodingFallback::Automatic);
}

void PortableStorageTests::blockedDataDirectoryFails() {
    QTemporaryDir root;
    const PortableStorage storage(root.path());
    QFile blocked(storage.dataDirectory());
    QVERIFY(blocked.open(QIODevice::WriteOnly));
    blocked.close();
    QVERIFY(!storage.prepare().succeeded());
    QVERIFY(!storage.save({}).succeeded());
    QVERIFY(!QFileInfo::exists(storage.settingsFilePath()));
}

void PortableStorageTests::readOnlySettingsFail() {
    QTemporaryDir root;
    const PortableStorage storage(root.path());
    QVERIFY(storage.save({}).succeeded());
    const auto bytes = contents(storage.settingsFilePath());
    const auto permissions = QFile::permissions(storage.settingsFilePath());
    QVERIFY(QFile::setPermissions(storage.settingsFilePath(), QFileDevice::ReadOwner));
    const auto prepared = storage.prepare();
    const auto saved = storage.save({});
    QVERIFY(QFile::setPermissions(storage.settingsFilePath(), permissions));
    QVERIFY2(!prepared.succeeded(), "Read-only file unexpectedly writable");
    QVERIFY(!saved.succeeded());
    QCOMPARE(contents(storage.settingsFilePath()), bytes);
}

void PortableStorageTests::copiesUseIndependentChannels() {
    QTemporaryDir first;
    QTemporaryDir second;
    const PortableStorage a(first.path());
    const PortableStorage b(second.path());
    QVERIFY(a.prepare().succeeded());
    QVERIFY(b.prepare().succeeded());
    QVERIFY(a.serverName() != b.serverName());
    {
        SingleInstanceChannel channelA(a);
        SingleInstanceChannel channelB(b);
        QCOMPARE(channelA.startOrForward({}), StartupDisposition::Primary);
        QCOMPARE(channelB.startOrForward({}), StartupDisposition::Primary);
        QVERIFY(QFileInfo::exists(a.instanceLockPath()));
        QVERIFY(QFileInfo::exists(b.instanceLockPath()));
    }
    QVERIFY(!QFileInfo::exists(a.instanceLockPath()));
    QVERIFY(!QFileInfo::exists(b.instanceLockPath()));
}

void PortableStorageTests::userDocumentsRemainUnrestricted() {
    QTemporaryDir app;
    QTemporaryDir documents;
    const PortableStorage storage(app.path());
    QVERIFY(storage.prepare().succeeded());
    const auto path = documents.filePath(QStringLiteral("документ.txt"));
    const notex::core::DocumentFile files;
    const auto saved = files.save(path, QStringLiteral("Портативный NoteX\n"),
                                  notex::core::TextEncoding::Utf8, notex::core::LineEnding::Lf);
    QVERIFY(saved.success);
    const auto opened = files.load(path);
    QVERIFY(opened.success);
    QCOMPARE(opened.document.text, QStringLiteral("Портативный NoteX\n"));
}

void PortableStorageTests::copiedLiveLockDoesNotBlockAnotherFolder() {
    QTemporaryDir source;
    QTemporaryDir copy;
    const PortableStorage a(source.path());
    const PortableStorage b(copy.path());
    QVERIFY(a.prepare().succeeded());
    QVERIFY(b.prepare().succeeded());
    SingleInstanceChannel original(a);
    QCOMPARE(original.startOrForward({}), StartupDisposition::Primary);
    QVERIFY(QFile::copy(a.instanceLockPath(), b.instanceLockPath()));
    SingleInstanceChannel copied(b);
    QCOMPARE(copied.startOrForward({}), StartupDisposition::Primary);
    QVERIFY(QFileInfo::exists(a.instanceLockPath()));
    QVERIFY(QFileInfo::exists(b.instanceLockPath()));
}

void PortableStorageTests::cancelledCloseDoesNotSaveSettings() {
    MainWindow window;
    window.addUntitledDocument();
    int saves = 0;
    window.setSettingsSaveHandler([&] {
        ++saves;
        return true;
    });
    window.setCloseRequestHandler([] { return false; });
    QVERIFY(!window.close());
    QCOMPARE(saves, 0);
    QCOMPARE(window.documentCount(), 1);
    window.setCloseRequestHandler([] { return true; });
    QVERIFY(window.close());
    QCOMPARE(saves, 1);
}

void PortableStorageTests::nativeFileDialogsCancelWithoutQtRegistryWrites() {
#ifdef Q_OS_WIN
    QSettings legacy(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("QtProject"));
    QVariantMap before;
    for (const QString& key : legacy.allKeys())
        before.insert(key, legacy.value(key));
    for (const bool save : {false, true}) {
        std::thread closer([] {
            for (int i = 0; i < 500; ++i) {
                WindowSearch search{GetCurrentProcessId(), {}};
                EnumWindows(
                    [](HWND handle, LPARAM parameter) -> BOOL {
                        auto& found = *reinterpret_cast<WindowSearch*>(parameter);
                        DWORD pid = 0;
                        GetWindowThreadProcessId(handle, &pid);
                        wchar_t className[64] = {};
                        GetClassNameW(handle, className, 64);
                        if (pid == found.pid && IsWindowVisible(handle) &&
                            QString::fromWCharArray(className) == QStringLiteral("#32770")) {
                            found.handle = handle;
                            return FALSE;
                        }
                        return TRUE;
                    },
                    reinterpret_cast<LPARAM>(&search));
                if (search.handle) {
                    PostMessageW(search.handle, WM_CLOSE, 0, 0);
                    return;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        });
        const auto result =
            chooseDocumentFile(nullptr, save ? QStringLiteral("новый.txt") : QString(), save);
        closer.join();
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        QVERIFY(result.path.isEmpty());
    }
    legacy.sync();
    QVariantMap after;
    for (const QString& key : legacy.allKeys())
        after.insert(key, legacy.value(key));
    QCOMPARE(after, before);
#else
    QSKIP("Windows native dialog implementation; Linux uses redirected Qt INI");
#endif
}

void PortableStorageTests::packagedApplicationRestoresSettingsAfterRestart() {
#ifdef Q_OS_WIN
    QTemporaryDir fixture(QDir(notex::test::testArtifactDirectory()).filePath("package-XXXXXX"));
    QVERIFY(fixture.isValid());
    const auto original = fixture.filePath(QStringLiteral("original"));
    const auto moved = fixture.filePath(QStringLiteral("moved"));
    const auto working = fixture.filePath(QStringLiteral("working"));
    QVERIFY(QDir().mkpath(working));
    const QString executable = QString::fromUtf8(NOTEX_PACKAGED_EXECUTABLE);
    QVERIFY(copyPackage(QFileInfo(executable).absolutePath(), original));
    QProcess seed;
    seed.start(QCoreApplication::applicationFilePath(), {"--portable-probe", original, "change"});
    QVERIFY(seed.waitForFinished(30000));
    QCOMPARE(seed.exitCode(), 0);
    const auto seededSettings = contents(PortableStorage(original).settingsFilePath());
    const auto seededValues = PortableStorage(original).load().values;
    QVERIFY(!seededSettings.isEmpty());
    QFile document(QDir(working).filePath(QStringLiteral("external.txt")));
    QVERIFY(document.open(QIODevice::WriteOnly));
    document.write(QStringLiteral("Проверка переносимого NoteX\n").toUtf8());
    document.close();
    const auto initialDocument = contents(document.fileName());
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.remove(QStringLiteral("QT_PLUGIN_PATH"));
    environment.remove(QStringLiteral("QTDIR"));
    environment.insert(QStringLiteral("PATH"),
                       qEnvironmentVariable("SystemRoot") + QStringLiteral("/System32"));
    enum class Launch { Change, Restore, Fresh, ReadOnly, Blocked };
    const auto launch = [&](const QString& root, Launch mode) {
        const bool blocked = mode == Launch::Blocked;
        QProcess process;
        process.setProcessEnvironment(environment);
        process.setWorkingDirectory(working);
        process.start(QDir(root).filePath(QFileInfo(executable).fileName()),
                      {QStringLiteral("external.txt")});
        if (!process.waitForStarted()) {
            qWarning() << "Package startup failed" << process.errorString();
            return false;
        }
        HWND handle = nullptr;
        for (int i = 0; i < 500 && !handle && process.state() == QProcess::Running; ++i) {
            QTest::qWait(10);
            handle =
                processWindow(static_cast<DWORD>(process.processId()),
                              blocked ? QStringLiteral("NoteX") : QStringLiteral("external.txt"));
        }
        if (!handle) {
            qWarning() << "No package window" << process.exitCode()
                       << process.readAllStandardError();
            return false;
        }
        const auto onTop = [&] {
            return (GetWindowLongPtrW(handle, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
        };
        if (!blocked && onTop() != (mode == Launch::Restore || mode == Launch::ReadOnly))
            return false;
        if (blocked) {
            // Windows может оставить дочерний процесс теста за активным приложением.
            // Поднимаем только собственную карточку теста для снимка готового экрана.
            SetWindowPos(handle, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        }
        QTest::qWait(600); // Дождаться заданной в профиле анимации создания вкладки (371 ms).
        // DC всего экрана включает layered-карточку; DC desktop HWND в QScreen её не захватывает.
        const auto screenshot =
            blocked ? captureLayeredWindow(handle)
                    : qApp->primaryScreen()->grabWindow(reinterpret_cast<WId>(handle)).toImage();
        bool cardVisible = true;
        if (blocked) {
            const auto pixels = screenshot.convertToFormat(QImage::Format_RGB32);
            const QColor darkBackground("#303030");
            qsizetype background = 0;
            for (int y = 0; y < pixels.height(); ++y) {
                for (int x = 0; x < pixels.width(); ++x) {
                    const QColor color = pixels.pixelColor(x, y);
                    if (color == darkBackground ||
                        (color.red() >= 230 && color.green() >= 230 && color.blue() >= 230))
                        ++background;
                }
            }
            // Карточка ошибки занимает большую часть кадра при любой системной теме.
            cardVisible = background > static_cast<qsizetype>(pixels.width()) * pixels.height() / 2;
        }
        if (!screenshot.save(QDir(notex::test::testArtifactDirectory())
                                 .filePath(blocked ? QStringLiteral("package-write-error.png")
                                                   : QStringLiteral("package-moved.png"))))
            return false;
        if (!blocked) {
            const auto background =
                screenshot.pixelColor(screenshot.width() / 2, screenshot.height() / 2);
            if ((background == QColor("#283142")) != (mode != Launch::Fresh)) {
                qWarning() << "Unexpected editor background" << background;
                return false;
            }
        }
        if (mode == Launch::Change) {
            PostMessageW(handle, WM_KEYDOWN, VK_F12, 1);
            PostMessageW(handle, WM_KEYUP, VK_F12, 1);
            QTest::qWait(350);
            handle = processWindow(static_cast<DWORD>(process.processId()), "external.txt");
            if (!handle || !onTop()) {
                qWarning() << "F12 did not enable always on top";
                return false;
            }
            QProcess second;
            second.setWorkingDirectory(working);
            second.setProcessEnvironment(environment);
            second.start(process.program(), process.arguments());
            auto expected = seededValues;
            expected.insert("recentDocuments", QStringList{document.fileName()});
            if (!second.waitForFinished(10000) || second.exitCode() != 0 ||
                PortableStorage(root).load().values != expected || !onTop())
                return false;
        }
        PostMessageW(handle, WM_CLOSE, 0, 0);
        if (mode == Launch::ReadOnly) {
            HWND error = nullptr;
            for (int i = 0; i < 300 && !error; ++i) {
                QTest::qWait(10);
                error = processWindow(static_cast<DWORD>(process.processId()),
                                      QStringLiteral("Служебные данные"));
            }
            if (!error)
                return false;
            PostMessageW(error, WM_CLOSE, 0, 0);
        }
        if (!process.waitForFinished(10000))
            return false;
        return cardVisible && process.exitStatus() == QProcess::NormalExit &&
               process.exitCode() == (blocked ? 1 : 0);
    };
    QVERIFY(launch(original, Launch::Change));
    QVERIFY(contents(PortableStorage(original).settingsFilePath()) != seededSettings);
    QVERIFY(launch(original, Launch::Restore));
    const auto saved = PortableStorage(original).load();
    QVERIFY(saved.succeeded());
    QVERIFY(
        saved.values.value("window").toMap().value("editor").toMap().value("wordWrap").toBool());
    QVERIFY(QDir(fixture.path()).rename(QStringLiteral("original"), QStringLiteral("moved")));
    QVERIFY(!QFileInfo::exists(original));
    QVERIFY(launch(moved, Launch::Restore));
    const auto reloaded = PortableStorage(moved).load();
    QVERIFY(reloaded.succeeded());
    QCOMPARE(reloaded.values.value("application"), saved.values.value("application"));
    QCOMPARE(reloaded.values.value("window").toMap().value("editor"),
             saved.values.value("window").toMap().value("editor"));
    const auto fresh = fixture.filePath(QStringLiteral("fresh"));
    QVERIFY(copyPackage(QFileInfo(executable).absolutePath(), fresh));
    QVERIFY(launch(fresh, Launch::Fresh));
    const auto clean = PortableStorage(fresh).load();
    QVERIFY(clean.succeeded());
    QCOMPARE(clean.values.value("application").toMap().value("theme").toInt(), 0);
    QVERIFY(
        !clean.values.value("window").toMap().value("editor").toMap().value("wordWrap").toBool());
    const auto settingsPath = PortableStorage(moved).settingsFilePath();
    const auto oldAttributes = GetFileAttributesW(reinterpret_cast<LPCWSTR>(settingsPath.utf16()));
    QVERIFY(SetFileAttributesW(reinterpret_cast<LPCWSTR>(settingsPath.utf16()),
                               oldAttributes | FILE_ATTRIBUTE_READONLY));
    const auto restoreFileAttributes = qScopeGuard([&] {
        SetFileAttributesW(reinterpret_cast<LPCWSTR>(settingsPath.utf16()), oldAttributes);
    });
    const auto beforeReadOnly = contents(settingsPath);
    QVERIFY(launch(moved, Launch::ReadOnly));
    QCOMPARE(contents(settingsPath), beforeReadOnly);
    const auto beforeDenied = contents(PortableStorage(moved).settingsFilePath());
    const QString account =
        qEnvironmentVariable("USERDOMAIN") + '\\' + qEnvironmentVariable("USERNAME");
    QProcess acl;
    acl.start(QStringLiteral("icacls"), {QDir::toNativeSeparators(moved), QStringLiteral("/deny"),
                                         account + QStringLiteral(":(OI)(CI)(WD,AD,WEA,WA)")});
    QVERIFY(acl.waitForFinished(10000));
    QCOMPARE(acl.exitCode(), 0);
    const auto restoreAccess = qScopeGuard([&] {
        QProcess restore;
        restore.start(QStringLiteral("icacls"),
                      {QDir::toNativeSeparators(moved), QStringLiteral("/remove:d"), account});
        restore.waitForFinished(10000);
    });
    QVERIFY(launch(moved, Launch::Blocked));
    QCOMPARE(contents(PortableStorage(moved).settingsFilePath()), beforeDenied);
    QCOMPARE(contents(document.fileName()), initialDocument);
    QCOMPARE(QDir(working).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
             QStringList{QStringLiteral("external.txt")});
#else
    QSKIP("Packaged Windows executable; Linux runtime is not available on this host");
#endif
}

int main(int argc, char* argv[]) {
    configureApplicationTextRasterization();
    QApplication application(argc, argv);
    application.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    registerApplicationFonts();
    applyLogicalPixelApplicationFont(application);
    applyApplicationPalette(application);
    application.setApplicationName(QStringLiteral("NoteX"));
    if (application.arguments().size() == 4 &&
        application.arguments().at(1) == "--portable-probe") {
        return probe(application.arguments().at(2), application.arguments().at(3));
    }
    QTemporaryDir isolatedQt;
    PortableStorage(isolatedQt.path()).configureQtSettings();
    PortableStorageTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "portable_storage_tests.moc"
