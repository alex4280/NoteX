#include "application/portable_settings.h"
#include "application/portable_storage.h"
#include "application/single_instance_channel.h"
#include "core/document_file.h"
#include "support/test_artifacts.h"
#include "ui/animation_settings.h"
#include "ui/application_palette.h"
#include "ui/command_bar.h"
#include "ui/context_menu_style.h"
#include "ui/custom_color_palette.h"
#include "ui/document_settings.h"
#include "ui/logical_pixel_font.h"
#include "ui/main_window.h"
#include "ui/menu_visibility_settings.h"
#include "ui/message_appearance_settings.h"
#include "ui/platform/file_dialog.h"
#include "ui/settings_changes.h"
#include "ui/settings_controls.h"
#include <QDragEnterEvent>
#include <QDropEvent>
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
    MainWindow window;
    settings.restoreWindow(window);
    if (mode == QStringLiteral("change")) {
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
        window.resize(873, 619);
        if (!settings.saveWindow(window).succeeded()) {
            return 4;
        }
    }
    const auto documents = documentSettings(*qApp);
    const auto appearance = messageAppearance(*qApp, MessageKind::SaveError);
    const auto report = QJsonObject{
        {QStringLiteral("menuHidden"), window.findChild<CommandBar*>()->isHidden()},
        {QStringLiteral("commandOrder"),
         QJsonArray::fromStringList(menuFunctionOrder(*qApp, MenuSurface::CommandBar))},
        {QStringLiteral("contextOrder"),
         QJsonArray::fromStringList(menuFunctionOrder(*qApp, MenuSurface::EditorContextMenu))},
        {QStringLiteral("inactiveFontPixels"), inactiveContextMenuFont(*qApp).pixelSize()},
        {QStringLiteral("inactiveFontItalic"), inactiveContextMenuFont(*qApp).italic()},
        {QStringLiteral("inactiveFontColor"), inactiveContextMenuTextColor(*qApp).name()},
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
        {QStringLiteral("width"), window.width()},
        {QStringLiteral("height"), window.height()}};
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
    void qtFileDialogStateStaysInsideData();
    void legacyMessagesAreCopiedAndRetained();
    void corruptSettingsAreNotOverwritten();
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
    void packagedApplicationUsesSessionSettingsAfterRestart();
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
    const auto fresh = run(source.path(), QStringLiteral("read"));
    QCOMPARE(fresh, changed);
    QVERIFY(QDir().mkpath(PortableStorage(destination.path()).dataDirectory()));
    QVERIFY(QFile::copy(PortableStorage(source.path()).settingsFilePath(),
                        PortableStorage(destination.path()).settingsFilePath()));
    // Старое расположение становится недоступным: зависимость от него не сможет пройти проверку.
    QVERIFY(source.remove());
    const auto moved = run(destination.path(), QStringLiteral("read"));
    QCOMPARE(moved, changed);
    QCOMPARE(QDir(working.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
             QStringList{});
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
    QVERIFY(
        storage
            .save({{QStringLiteral("application"),
                    QVariantMap{{QStringLiteral("properties"),
                                 QVariantMap{{QString::fromLatin1(kDocumentSettingsProperty),
                                              QVariantMap{{QStringLiteral("smartCopy"), true}}}}}}},
                   {QStringLiteral("window"), QVariantMap{}}})
            .succeeded());
    const auto originalProperty = qApp->property(kDocumentSettingsProperty);
    const auto restore =
        qScopeGuard([&] { qApp->setProperty(kDocumentSettingsProperty, originalProperty); });
    PortableSettings settings(storage, *qApp);
    QVERIFY(settings.load().succeeded());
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

void PortableStorageTests::packagedApplicationUsesSessionSettingsAfterRestart() {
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
    int defaultClientWidth = 0;
    const auto launch = [&](const QString& root, const bool blocked) {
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
        if (!blocked) {
            RECT client{};
            if (!GetClientRect(handle, &client) || IsZoomed(handle)) {
                return false;
            }
            const int width = client.right - client.left;
            // Прежний INI задаёт 873 px и скрытую панель; его образец окна не применяется.
            if (width == 873 || (defaultClientWidth != 0 && width != defaultClientWidth)) {
                return false;
            }
            defaultClientWidth = width;
        }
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
            // Изменённое состояние реального окна не должно переходить в следующий процесс.
            ShowWindow(handle, SW_MAXIMIZE);
            QTest::qWait(100);
        }
        PostMessageW(handle, WM_CLOSE, 0, 0);
        if (!process.waitForFinished(10000))
            return false;
        return cardVisible && process.exitStatus() == QProcess::NormalExit &&
               process.exitCode() == (blocked ? 1 : 0);
    };
    QVERIFY(launch(original, false));
    QCOMPARE(contents(PortableStorage(original).settingsFilePath()), seededSettings);
    const auto saved = PortableStorage(original).load();
    QVERIFY(saved.succeeded());
    QVERIFY(
        saved.values.value("window").toMap().value("editor").toMap().value("wordWrap").toBool());
    QVERIFY(QDir(fixture.path()).rename(QStringLiteral("original"), QStringLiteral("moved")));
    QVERIFY(!QFileInfo::exists(original));
    QVERIFY(launch(moved, false));
    QCOMPARE(contents(PortableStorage(moved).settingsFilePath()), seededSettings);
    const auto reloaded = PortableStorage(moved).load();
    QVERIFY(reloaded.succeeded());
    QCOMPARE(reloaded.values.value("application"), saved.values.value("application"));
    QCOMPARE(reloaded.values.value("window").toMap().value("editor"),
             saved.values.value("window").toMap().value("editor"));
    const auto fresh = fixture.filePath(QStringLiteral("fresh"));
    QVERIFY(copyPackage(QFileInfo(executable).absolutePath(), fresh));
    QVERIFY(launch(fresh, false));
    QVERIFY(!QFileInfo::exists(PortableStorage(fresh).settingsFilePath()));
    const auto settingsPath = PortableStorage(moved).settingsFilePath();
    const auto oldAttributes = GetFileAttributesW(reinterpret_cast<LPCWSTR>(settingsPath.utf16()));
    QVERIFY(SetFileAttributesW(reinterpret_cast<LPCWSTR>(settingsPath.utf16()),
                               oldAttributes | FILE_ATTRIBUTE_READONLY));
    const auto restoreFileAttributes = qScopeGuard([&] {
        SetFileAttributesW(reinterpret_cast<LPCWSTR>(settingsPath.utf16()), oldAttributes);
    });
    QVERIFY(launch(moved, false));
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
    QVERIFY(launch(moved, true));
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
