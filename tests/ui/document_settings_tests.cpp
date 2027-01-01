#include "support/settings_test_support.h"
#include "support/test_artifacts.h"
#include "support/ui_test_support.h"

#include "application/application_controller.h"
#include "application/application_coordinator.h"
#include "core/document_file.h"
#include "ui/application_palette.h"
#include "ui/document_settings.h"
#include "ui/document_settings_page.h"
#include "ui/document_tab_bar.h"
#include "ui/document_view.h"
#include "ui/in_app_message_dialog.h"
#include "ui/logical_pixel_font.h"
#include "ui/main_window.h"
#include "ui/settings_changes.h"
#include "ui/settings_controls.h"
#include "ui/settings_page.h"
#include "ui/text_editor.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QPushButton>
#include <QRadioButton>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyleFactory>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>

#include <memory>

namespace {
#ifdef Q_OS_WIN
constexpr int kAppearanceRow = 1;
#else
constexpr int kAppearanceRow = 0;
#endif
} // namespace

using namespace notex::ui;
using namespace notex::core;
using namespace notex::application;

class DocumentSettingsTests final : public QObject {
    Q_OBJECT
  public:
    static void initMain() { configureApplicationTextRasterization(); }
  private slots:
    void initTestCase();
    void cleanup();
    void defaultsAndNewDocuments();
    void tabInsertsSelectedWhitespace_data();
    void tabInsertsSelectedWhitespace();
    void lastTabClosePolicy();
    void windowCloseStillProtectsUnsavedText();
    void externalLaunchUsesSelectedWindowPolicy();
    void invalidEncodingPreservesOpenDocument();
    void controlsSynchronizeAndRender();
    void panelPositionsAreIndependentAndShared();
    void smartCopyTrimsOnlySelectionEdges_data();
    void smartCopyTrimsOnlySelectionEdges();
    void smartCopyCommandsPreserveDocument();
    void smartCopyDoesNotTrimCut();
    void smartCopyControlsSynchronizeAndRender();
    void webSearchMenuOpensEncodedSelection_data();
    void webSearchMenuOpensEncodedSelection();
    void webSearchControlsApplyToAllWindows();
    void webSearchTemplateShowsOnePlaceholder_data();
    void webSearchTemplateShowsOnePlaceholder();

  public slots:
    void captureWebSearch(const QUrl& url) { openedWebSearch_ = url; }

  private:
    QUrl openedWebSearch_;
};

void DocumentSettingsTests::initTestCase() {
    qApp->setQuitOnLastWindowClosed(false);
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    registerApplicationFonts();
    applyLogicalPixelApplicationFont(*qApp);
    applyApplicationPalette(*qApp);
}

void DocumentSettingsTests::cleanup() { setDocumentSettings(*qApp, DocumentSettings{}); }

void DocumentSettingsTests::defaultsAndNewDocuments() {
    MainWindow window;
    ApplicationController controller(window);
    controller.initialize({});
    auto* original = window.activeDocument();
    const auto defaults = documentSettings(*qApp);
    QVERIFY(defaults.allowClosingLastTab);
    QVERIFY(!defaults.externalFilesInNewWindow);
    QVERIFY(!defaults.smartCopy);
    QCOMPARE(defaults.webSearchEngine, WebSearchEngine::Google);
    QCOMPARE(defaults.encodingFallback, EncodingFallback::Automatic);
    QCOMPARE(defaults.tabSpaces, 0);
    QCOMPARE(original->state().encoding(), TextEncoding::Utf8);
    QCOMPARE(original->state().lineEnding(), LineEnding::Crlf);
    QVERIFY(!original->isModified());
    const auto reportBefore = settingsChanges(*qApp).value("application").toObject();
    QVERIFY(reportBefore.isEmpty());

    auto selected = defaults;
    selected.newDocumentEncoding = TextEncoding::Utf16BeBom;
    selected.newDocumentLineEnding = LineEnding::Cr;
    setDocumentSettings(*qApp, selected);
    window.newRequested();
    auto* created = window.activeDocument();
    QCOMPARE(created->state().encoding(), TextEncoding::Utf16BeBom);
    QCOMPARE(created->state().lineEnding(), LineEnding::Cr);
    QVERIFY(!created->isModified());
    QCOMPARE(original->state().encoding(), TextEncoding::Utf8);
    QCOMPARE(original->state().lineEnding(), LineEnding::Crlf);
    QVERIFY(!original->isModified());
    MainWindow other;
    QCOMPARE(other.addUntitledDocument()->state().encoding(), TextEncoding::Utf16BeBom);
    // Открытие существующего файла не применяет формат нового документа.
    QTemporaryDir directory;
    const QString path = directory.filePath("existing.txt");
    QVERIFY(
        DocumentFile().save(path, "first\nsecond", TextEncoding::Utf8Bom, LineEnding::Lf).success);
    window.fileDropped(path);
    QCOMPARE(window.activeDocument()->state().encoding(), TextEncoding::Utf8Bom);
    QCOMPARE(window.activeDocument()->state().lineEnding(), LineEnding::Lf);
    const auto report = settingsChanges(*qApp).value("application").toObject();
    QCOMPARE(report.value("documents.newDocumentEncoding").toObject().value("default").toInt(),
             static_cast<int>(TextEncoding::Utf8));
    setDocumentSettings(*qApp, defaults);
    QVERIFY(settingsChanges(*qApp).value("application").toObject().isEmpty());
}

void DocumentSettingsTests::tabInsertsSelectedWhitespace_data() {
    QTest::addColumn<int>("spaces");
    QTest::addColumn<QString>("expected");
    QTest::newRow("tab") << 0 << QStringLiteral("\t");
    QTest::newRow("two") << 2 << QStringLiteral("  ");
    QTest::newRow("four") << 4 << QStringLiteral("    ");
    QTest::newRow("eight") << 8 << QStringLiteral("        ");
}

void DocumentSettingsTests::tabInsertsSelectedWhitespace() {
    QFETCH(int, spaces);
    QFETCH(QString, expected);
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("a\tb"));
    auto settings = documentSettings(*qApp);
    settings.tabSpaces = spaces;
    setDocumentSettings(*qApp, settings);
    QCOMPARE(editor->toPlainText(), QStringLiteral("a\tb"));
    editor->moveCursor(QTextCursor::End);
    QTest::keyClick(editor, Qt::Key_Tab);
    QCOMPARE(editor->toPlainText(), QStringLiteral("a\tb") + expected);
    editor->undo();
    QCOMPARE(editor->toPlainText(), QStringLiteral("a\tb"));
    editor->selectAll();
    QTest::keyClick(editor, Qt::Key_Tab);
    QCOMPARE(editor->toPlainText(), expected);
    editor->undo();
    QCOMPARE(editor->toPlainText(), QStringLiteral("a\tb"));
    editor->setReadOnly(true);
    QTest::keyClick(editor, Qt::Key_Tab);
    QCOMPARE(editor->toPlainText(), QStringLiteral("a\tb"));
}

void DocumentSettingsTests::lastTabClosePolicy() {
    MainWindow window;
    ApplicationController controller(window);
    controller.initialize({});
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto settings = documentSettings(*qApp);
    settings.allowClosingLastTab = false;
    setDocumentSettings(*qApp, settings);
    auto* document = window.activeDocument();
    auto* bar = window.findChild<DocumentTabBar*>();
    QVERIFY(bar);
    auto* close = qobject_cast<QAbstractButton*>(bar->tabButton(0, QTabBar::RightSide));
    QVERIFY(close && !close->isEnabled());
    QTest::keyClick(document->editor(), Qt::Key_W, Qt::ControlModifier);
    QTest::mouseClick(bar, Qt::MiddleButton, Qt::NoModifier, bar->tabRect(0).center());
    window.documentCloseRequested(document);
    QVERIFY(window.isVisible());
    QCOMPARE(window.documentCount(), 1);
    QCOMPARE(window.activeDocument(), document);
    window.setDocumentPinned(document, true);
    window.documentCloseRequested(document);
    QVERIFY(window.isVisible());
    window.newRequested();
    QCOMPARE(window.documentCount(), 2);
    QVERIFY(close->isEnabled());
    window.documentCloseRequested(window.activeDocument());
    QCOMPARE(window.documentCount(), 1);
    QVERIFY(!close->isEnabled());
    settings.allowClosingLastTab = true;
    setDocumentSettings(*qApp, settings);
    QVERIFY(close->isEnabled());
    window.documentCloseRequested(document);
    QVERIFY(!window.isVisible());
}

void DocumentSettingsTests::windowCloseStillProtectsUnsavedText() {
    MainWindow window;
    ApplicationController controller(window);
    controller.initialize({});
    window.show();
    auto settings = documentSettings(*qApp);
    settings.allowClosingLastTab = false;
    setDocumentSettings(*qApp, settings);
    auto* document = window.activeDocument();
    document->editor()->setPlainText("unsaved");
    const auto answer = [&window](const QString& text) {
        QTimer::singleShot(0, &window, [&window, text] {
            auto* dialog = window.findChild<InAppMessageDialog*>();
            QVERIFY(dialog && dialog->isActive());
            for (auto* button : dialog->findChildren<QAbstractButton*>()) {
                if (button->text() == text) {
                    button->click();
                    QCoreApplication::processEvents();
                    return;
                }
            }
            QTest::keyClick(dialog, Qt::Key_Escape);
            QFAIL("Не найдена кнопка ответа");
        });
    };
    answer(QStringLiteral("Отмена"));
    QVERIFY(!window.close());
    QVERIFY(window.isVisible());
    QCOMPARE(document->editor()->toPlainText(), QStringLiteral("unsaved"));
    QVERIFY(document->isModified());
    answer(QStringLiteral("Не сохранять"));
    QVERIFY(window.close());
}

void DocumentSettingsTests::externalLaunchUsesSelectedWindowPolicy() {
    QTemporaryDir directory;
    const QString path = directory.filePath("external.txt");
    QVERIFY(DocumentFile().save(path, "external", TextEncoding::Utf8, LineEnding::Crlf).success);
    ApplicationCoordinator coordinator;
    auto* first = coordinator.createWindow();
    coordinator.handleExternalLaunch({path});
    QCOMPARE(coordinator.windowCount(), 1);
    QCOMPARE(first->documentCount(), 2);
    auto settings = documentSettings(*qApp);
    settings.externalFilesInNewWindow = true;
    setDocumentSettings(*qApp, settings);
    coordinator.handleExternalLaunch({path});
    QCOMPARE(coordinator.windowCount(), 2);
    auto* second = coordinator.lastActiveWindow();
    QVERIFY(second && second != first);
    QCOMPARE(second->documentCount(), 1);
    QCOMPARE(second->activeDocument()->state().filePath(), path);
    QCOMPARE(first->documentCount(), 2);
    // Запуск без файла продолжает создавать вкладку в последнем окне.
    coordinator.handleExternalLaunch({});
    QCOMPARE(coordinator.windowCount(), 2);
    QCOMPARE(second->documentCount(), 2);
    // Внутреннее открытие использует контроллер своего окна и не создаёт окно.
    second->fileDropped(path);
    QCOMPARE(coordinator.windowCount(), 2);
    QCOMPARE(second->documentCount(), 2);
    settings.externalFilesInNewWindow = false;
    setDocumentSettings(*qApp, settings);
    coordinator.handleExternalLaunch({path});
    QCOMPARE(coordinator.windowCount(), 2);
    QCOMPARE(second->documentCount(), 2);
}

void DocumentSettingsTests::invalidEncodingPreservesOpenDocument() {
    QTemporaryDir directory;
    const QString path = directory.filePath("invalid.txt");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(QByteArray::fromHex("cff0e8e2e5f2")), 6);
    file.close();
    MainWindow window;
    ApplicationController controller(window);
    controller.initialize({});
    auto* original = window.activeDocument();
    original->editor()->setPlainText("keep me");
    window.show();
    auto settings = documentSettings(*qApp);
    settings.encodingFallback = EncodingFallback::Utf8;
    setDocumentSettings(*qApp, settings);
    bool errorShown = false;
    QTimer::singleShot(0, &window, [&] {
        auto* message = window.findChild<InAppMessageDialog*>();
        errorShown = message && message->isActive();
        if (message) {
            QTest::keyClick(message, Qt::Key_Escape);
        }
    });
    window.fileDropped(path);
    QVERIFY(errorShown);
    QCOMPARE(window.documentCount(), 1);
    QCOMPARE(window.activeDocument(), original);
    QCOMPARE(original->editor()->toPlainText(), QStringLiteral("keep me"));
    QVERIFY(original->isModified());
    settings.encodingFallback = EncodingFallback::Windows1251;
    setDocumentSettings(*qApp, settings);
    window.fileDropped(path);
    QCOMPARE(window.documentCount(), 2);
    QCOMPARE(window.activeDocument()->editor()->toPlainText(), QStringLiteral("Привет"));
}

void DocumentSettingsTests::panelPositionsAreIndependentAndShared() {
    MainWindow first;
    first.addUntitledDocument();
    first.showSettingsPage();
    first.show();
    QVERIFY(QTest::qWaitForWindowExposed(&first));
    MainWindow second;
    second.addUntitledDocument();
    second.showSettingsPage();

    const auto combo = [](const MainWindow& window, const char* name) {
        return window.findChild<QComboBox*>(QString::fromLatin1(name));
    };
    auto* vertical = combo(first, "settingsFindPanelPositionVertical");
    auto* horizontal = combo(first, "settingsFindPanelPositionHorizontal");
    auto* lineVertical = combo(first, "settingsGoToLinePanelPositionVertical");
    auto* lineHorizontal = combo(first, "settingsGoToLinePanelPositionHorizontal");
    QVERIFY(vertical && horizontal && lineVertical && lineHorizontal);
    QCOMPARE(vertical->currentText(), QStringLiteral("Сверху"));
    QCOMPARE(horizontal->currentText(), QStringLiteral("Справа"));
    QCOMPARE(lineVertical->currentText(), QStringLiteral("Сверху"));
    QCOMPARE(lineHorizontal->currentText(), QStringLiteral("Справа"));

    second.show();
    QVERIFY(QTest::qWaitForWindowExposed(&second));
    for (auto* window : {&first, &second}) {
        auto* categories = window->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
        const auto interfaceItems =
            categories->findItems(QStringLiteral("Интерфейс"), Qt::MatchExactly);
        QCOMPARE(interfaceItems.size(), 1);
        categories->setCurrentItem(interfaceItems.first());
    }
    auto* mirroredVertical = combo(second, "settingsFindPanelPositionVertical");
    auto* mirroredHorizontal = combo(second, "settingsGoToLinePanelPositionHorizontal");
    QVERIFY(vertical->isVisible() && horizontal->isVisible());
    QVERIFY(lineVertical->isVisible() && lineHorizontal->isVisible());
    QVERIFY(mirroredVertical && mirroredVertical->isVisible());
    QVERIFY(mirroredHorizontal && mirroredHorizontal->isVisible());
    QTest::keyClick(vertical, Qt::Key_End);
    QTest::keyClick(lineHorizontal, Qt::Key_Home);
    QTRY_COMPARE(vertical->currentText(), QStringLiteral("Снизу"));
    QTRY_COMPARE(lineHorizontal->currentText(), QStringLiteral("Слева"));
    QCOMPARE(mirroredVertical->currentText(), QStringLiteral("Снизу"));
    QCOMPARE(mirroredHorizontal->currentText(), QStringLiteral("Слева"));
    const auto selected = documentSettings(*qApp);
    QCOMPARE(selected.findPanelPosition.vertical, PanelAlignment::End);
    QCOMPARE(selected.findPanelPosition.horizontal, PanelAlignment::End);
    QCOMPARE(selected.goToLinePanelPosition.vertical, PanelAlignment::Start);
    QCOMPARE(selected.goToLinePanelPosition.horizontal, PanelAlignment::Start);
    auto values = documentSettingsValues(*qApp);
    values.insert(QStringLiteral("findPanelVerticalPosition"), 3);
    QVERIFY(!documentSettingsFromValues(values).has_value());
}

void DocumentSettingsTests::controlsSynchronizeAndRender() {
    MainWindow first;
    first.addUntitledDocument();
    first.show();
    auto* general = notex::test::prepareSettingsControls(first.settingsPage());
    QVERIFY(general);
    DocumentSettingsPage allSettings(&first);
    auto* dialog = &allSettings;
    dialog->show();
    QVERIFY(QTest::qWaitForWindowExposed(dialog));
    MainWindow second;
    DocumentSettingsPage mirror(&second);
    const auto check = [dialog](const char* name) {
        return dialog->findChild<QCheckBox*>(QString::fromLatin1(name));
    };
    auto* allow = check("allowClosingLastTabCheckBox");
    auto* external = check("externalFilesInNewWindowCheckBox");
    QVERIFY(allow && external);
    QVERIFY(allow->isChecked());
    QVERIFY(!external->isChecked());
    allow->setChecked(false);
    external->setChecked(true);
    QCOMPARE(
        mirror.findChild<QCheckBox*>(QStringLiteral("allowClosingLastTabCheckBox"))->isChecked(),
        false);
    QCOMPARE(mirror.findChild<QCheckBox*>(QStringLiteral("externalFilesInNewWindowCheckBox"))
                 ->isChecked(),
             true);
    for (const auto& choice : {QStringLiteral("newDocumentLineEnding2RadioButton"),
                               QStringLiteral("newDocumentEncoding3RadioButton"),
                               QStringLiteral("encodingFallback1RadioButton"),
                               QStringLiteral("tabSpaces8RadioButton")}) {
        auto* button = dialog->findChild<QRadioButton*>(choice);
        QVERIFY(button);
        button->setChecked(true);
        QVERIFY(mirror.findChild<QRadioButton*>(choice)->isChecked());
    }
    QCOMPARE(documentSettings(*qApp).newDocumentLineEnding, LineEnding::Cr);
    QCOMPARE(documentSettings(*qApp).newDocumentEncoding, TextEncoding::Utf16LeBom);
    QCOMPARE(documentSettings(*qApp).encodingFallback, EncodingFallback::Utf8);
    QCOMPARE(documentSettings(*qApp).tabSpaces, 8);
    const auto folder = QDir(notex::test::testArtifactDirectory());
    auto* scroll = dialog->findChild<QScrollArea*>();
    QVERIFY(scroll);
    setDocumentSettings(*qApp, DocumentSettings{});
    QCoreApplication::processEvents();
    QVERIFY(dialog->grab().save(folder.filePath("document-settings-top.png")));
    scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    QCoreApplication::processEvents();
    QVERIFY(dialog->grab().save(folder.filePath("document-settings-bottom.png")));
    // Все подписи доступны прокруткой без горизонтального обрезания.
    QCOMPARE(scroll->horizontalScrollBar()->maximum(), 0);
    for (auto* label : dialog->findChildren<QLabel*>()) {
        QVERIFY(label->wordWrap());
        QVERIFY(label->height() >= label->heightForWidth(label->width()));
    }
}

void DocumentSettingsTests::smartCopyTrimsOnlySelectionEdges_data() {
    QTest::addColumn<QString>("source");
    QTest::addColumn<QString>("expected");
    QTest::newRow("edges") << QStringLiteral(" \t\n\n  Привет  мир\t \n\t ")
                           << QStringLiteral("Привет  мир");
    QTest::newRow("internal-lines") << QStringLiteral("\n\t first\n\n  second\t value \n")
                                    << QStringLiteral("first\n\n  second\t value");
    QTest::newRow("whitespace-only") << QStringLiteral(" \t\n \n\t ") << QString();
    QTest::newRow("clean") << QStringLiteral("Привет\n世界") << QStringLiteral("Привет\n世界");
    QTest::newRow("plain-text-separators") << QStringLiteral("  Я\u00a0😀\u2028строка\nконец  ")
                                           << QStringLiteral("Я 😀\nстрока\nконец");
}

void DocumentSettingsTests::smartCopyTrimsOnlySelectionEdges() {
    QFETCH(QString, source);
    QFETCH(QString, expected);
    QVERIFY(notex::test::waitForClipboardIdle());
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
    auto* document =
        window.addDocument(source, tr("Проверка"), {}, TextEncoding::Utf8, LineEnding::Lf);
    auto* editor = document->editor();
    editor->selectAll();
    QVERIFY(notex::test::waitForClipboardIdle());
    editor->copy();
    const auto plainText = editor->toPlainText();
    QCOMPARE(QApplication::clipboard()->text(), plainText);
    auto settings = documentSettings(*qApp);
    settings.smartCopy = true;
    setDocumentSettings(*qApp, settings);
    QVERIFY(notex::test::waitForClipboardIdle());
    editor->copy();
    QCOMPARE(QApplication::clipboard()->text(), expected);
    QCOMPARE(editor->toPlainText(), plainText);
    QVERIFY(!document->isModified());
    QCOMPARE(editor->textCursor().selectionStart(), 0);
    QCOMPARE(editor->textCursor().selectionEnd(), source.size());
    QVERIFY(!editor->document()->isUndoAvailable());
}

void DocumentSettingsTests::smartCopyCommandsPreserveDocument() {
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
    auto* editor = window.addUntitledDocument()->editor();
    const QString source = QStringLiteral("prefix[ \t first\n\n  second \t ]suffix");
    editor->setPlainText(source);
    auto cursor = editor->textCursor();
    cursor.setPosition(7);
    cursor.setPosition(source.size() - 7, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    auto settings = documentSettings(*qApp);
    settings.smartCopy = true;
    setDocumentSettings(*qApp, settings);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateWindow();
    editor->setFocus();
    QTRY_VERIFY(window.isActiveWindow());
    auto* copy = window.findChild<QAction*>(QStringLiteral("copyAction"));
    auto* button = window.findChild<QToolButton*>(QStringLiteral("copyCommandButton"));
    QVERIFY(copy && button);
    const QString expected = QStringLiteral("first\n\n  second");
    for (int command = 0; command < 4; ++command) {
        QVERIFY(notex::test::waitForClipboardIdle());
        // Подготавливаем отличающийся буфер, чтобы старый результат не скрыл сбой команды.
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
                                     QApplication::clipboard()->setText(QStringLiteral("previous"));
                                     return QApplication::clipboard()->text() ==
                                            QStringLiteral("previous");
                                 })(),
                                 2000);
        QVERIFY(notex::test::waitForClipboardIdle());
        switch (command) {
        case 0:
            QTest::keyClick(editor, Qt::Key_C, Qt::ControlModifier);
            break;
        case 1:
            QTest::keyClick(editor, Qt::Key_Insert, Qt::ControlModifier);
            break;
        case 2:
            button->click();
            QCoreApplication::processEvents();
            break;
        case 3:
            copy->trigger();
            QCoreApplication::processEvents();
            break;
        }
        QCOMPARE(QApplication::clipboard()->text(), expected);
        QCOMPARE(editor->toPlainText(), source);
        QCOMPARE(editor->textCursor().selectionStart(), 7);
    }
    editor->setReadOnly(true);
    QVERIFY(notex::test::waitForClipboardIdle());
    editor->copy();
    QCOMPARE(QApplication::clipboard()->text(), expected);
    editor->setReadOnly(false);
    cursor = editor->textCursor();
    cursor.clearSelection();
    editor->setTextCursor(cursor);
    QVERIFY(notex::test::waitForClipboardIdle());
    QApplication::clipboard()->setText(QStringLiteral("keep clipboard"));
    QVERIFY(notex::test::waitForClipboardIdle());
    editor->copy();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("keep clipboard"));
    MainWindow other;
    auto* otherEditor = other.addUntitledDocument()->editor();
    otherEditor->setPlainText(QStringLiteral("  other  "));
    otherEditor->selectAll();
    QVERIFY(notex::test::waitForClipboardIdle());
    otherEditor->copy();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("other"));
    settings.smartCopy = false;
    setDocumentSettings(*qApp, settings);
    QVERIFY(notex::test::waitForClipboardIdle());
    otherEditor->copy();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("  other  "));
}

void DocumentSettingsTests::smartCopyDoesNotTrimCut() {
    auto originalClipboard = std::make_unique<QMimeData>();
    if (const auto* original = QApplication::clipboard()->mimeData()) {
        for (const auto& format : original->formats()) {
            originalClipboard->setData(format, original->data(format));
        }
    }
    const auto restore =
        qScopeGuard([&] { QApplication::clipboard()->setMimeData(originalClipboard.release()); });
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    const QString source = QStringLiteral("prefix[ \t first\n\n  second \t ]suffix");
    editor->setPlainText(source);
    auto cursor = editor->textCursor();
    cursor.setPosition(7);
    cursor.setPosition(source.size() - 7, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    auto settings = documentSettings(*qApp);
    settings.smartCopy = true;
    setDocumentSettings(*qApp, settings);
    QTest::qWait(50);
    editor->cut();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral(" \t first\n\n  second \t "));
    QCOMPARE(editor->toPlainText(), QStringLiteral("prefix[]suffix"));
    editor->undo();
    QCOMPARE(editor->toPlainText(), source);
}

void DocumentSettingsTests::smartCopyControlsSynchronizeAndRender() {
    MainWindow first;
    first.addUntitledDocument();
    first.show();
    MainWindow second;
    const auto open = [](MainWindow& window) {
        window.showSettingsPage();
        auto* general = window.settingsPage();
        general->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"))
            ->setCurrentRow(kAppearanceRow + 1);
        return general->findChild<QWidget*>(QStringLiteral("settingsEditorPage"));
    };
    auto* dialog = open(first);
    QVERIFY(dialog);
    QVERIFY(QTest::qWaitForWindowExposed(dialog));
    auto* enabled = dialog->findChild<QCheckBox*>(QStringLiteral("smartCopyCheckBox"));
    QVERIFY(enabled);
    auto* card = qobject_cast<SettingsCard*>(enabled->parentWidget()->parentWidget());
    QVERIFY(card);
    QCOMPARE(card->heading()->text(), QStringLiteral("Умное копирование"));
    QVERIFY(enabled->accessibleDescription().endsWith(QStringLiteral("в буфер обмена.")));
    QVERIFY(!enabled->isChecked());
    const QDir folder(notex::test::testArtifactDirectory());
    QVERIFY(dialog->grab().save(folder.filePath("smart-copy-off.png")));
    auto* mirror = open(second);
    QVERIFY(mirror);
    card->heading()->click();
    QVERIFY(documentSettings(*qApp).smartCopy);
    QVERIFY(mirror->findChild<QCheckBox*>(QStringLiteral("smartCopyCheckBox"))->isChecked());
    const auto changes = settingsChanges(*qApp)
                             .value("application")
                             .toObject()
                             .value("documents.smartCopy")
                             .toObject();
    QCOMPARE(changes.value("default").toBool(), false);
    QCOMPARE(changes.value("current").toBool(), true);
    QVERIFY(dialog->grab().save(folder.filePath("smart-copy-on.png")));
    enabled->setChecked(false);
    QVERIFY(!mirror->findChild<QCheckBox*>(QStringLiteral("smartCopyCheckBox"))->isChecked());
    QVERIFY(
        !settingsChanges(*qApp).value("application").toObject().contains("documents.smartCopy"));
}

void DocumentSettingsTests::webSearchMenuOpensEncodedSelection_data() {
    QTest::addColumn<int>("engine");
    QTest::addColumn<QString>("address");
    QTest::addColumn<bool>("select");
    QTest::addColumn<QByteArray>("expected");
    const QByteArray query("%D1%91%D0%B6%20%F0%9F%98%80%20%26%2B%23%25%3D%20%2F%3F");
    const auto row = [](const char* name, WebSearchEngine engine, const QString& address,
                        bool select, const QByteArray& expected) {
        QTest::newRow(name) << static_cast<int>(engine) << address << select << expected;
    };
    row("bing", WebSearchEngine::Bing, {}, true, "https://www.bing.com/search?q=" + query);
    row("google", WebSearchEngine::Google, {}, true, "https://www.google.com/search?q=" + query);
    row("duckduckgo", WebSearchEngine::DuckDuckGo, {}, true, "https://duckduckgo.com/?q=" + query);
    row("custom", WebSearchEngine::Custom,
        QStringLiteral(" http://example.test/search/{0}?lang=ru&q={0} "), true,
        "http://example.test/search/" + query + "?lang=ru&q=" + query);
    row("no-selection", WebSearchEngine::Bing, {}, false, {});
    row("missing-placeholder", WebSearchEngine::Custom, QStringLiteral("https://example.test/"),
        true, {});
    row("placeholder-in-host", WebSearchEngine::Custom, QStringLiteral("https://{0}.test/search"),
        true, {});
    row("unsupported-scheme", WebSearchEngine::Custom, QStringLiteral("file:///test/{0}"), true,
        {});
}

void DocumentSettingsTests::webSearchMenuOpensEncodedSelection() {
    QFETCH(int, engine);
    QFETCH(QString, address);
    QFETCH(bool, select);
    QFETCH(QByteArray, expected);
    const auto restore = qScopeGuard([] {
        QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
        QDesktopServices::unsetUrlHandler(QStringLiteral("http"));
    });
    QDesktopServices::setUrlHandler(QStringLiteral("https"), this, "captureWebSearch");
    QDesktopServices::setUrlHandler(QStringLiteral("http"), this, "captureWebSearch");
    openedWebSearch_.clear();
    auto settings = documentSettings(*qApp);
    settings.webSearchEngine = static_cast<WebSearchEngine>(engine);
    settings.webSearchTemplate = address;
    setDocumentSettings(*qApp, settings);

    MainWindow window;
    auto* document = window.addUntitledDocument();
    auto* editor = document->editor();
    const QString text = QStringLiteral("[  ёж\n😀 &+#%= /?  ]");
    editor->setPlainText(text);
    document->setModified(false);
    auto cursor = editor->textCursor();
    if (select) {
        cursor.setPosition(1);
        cursor.setPosition(text.size() - 1, QTextCursor::KeepAnchor);
        editor->setTextCursor(cursor);
    }
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    bool inspected = false;
    QTimer::singleShot(0, &window, [&] {
        auto* menu = window.findChild<QMenu*>(QStringLiteral("editorContextMenu"));
        const auto close = qScopeGuard([&] {
            if (menu)
                menu->close();
        });
        QVERIFY(menu && menu->isVisible());
        auto* action = menu->findChild<QAction*>(QStringLiteral("webSearchAction"));
        QCOMPARE(action != nullptr, select);
        if (action) {
            QCOMPARE(action->isEnabled(), !expected.isEmpty());
            if (settings.webSearchEngine == WebSearchEngine::Google) {
                const QDir folder(notex::test::testArtifactDirectory());
                QVERIFY(menu->grab().save(folder.filePath(QStringLiteral("web-search-menu.png"))));
            }
            if (action->isEnabled()) {
                QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier,
                                  menu->actionGeometry(action).center());
            }
        }
        inspected = true;
    });
    QVERIFY(QMetaObject::invokeMethod(editor, "customContextMenuRequested", Qt::DirectConnection,
                                      Q_ARG(QPoint, QPoint(20, 20))));
    QVERIFY(inspected);
    QCOMPARE(openedWebSearch_.toEncoded(), expected);
    QCOMPARE(editor->toPlainText(), text);
    QCOMPARE(editor->textCursor().selectedText(), cursor.selectedText());
    QVERIFY(!document->isModified());
}

void DocumentSettingsTests::webSearchControlsApplyToAllWindows() {
    QVERIFY(notex::test::verifyExpectedDevicePixelRatio());
    const auto theme = applicationThemeMode();
    const auto restoreTheme = qScopeGuard([&] { setApplicationThemeMode(*qApp, theme); });
    setApplicationThemeMode(*qApp, ApplicationThemeMode::Light);
    MainWindow first;
    first.addUntitledDocument();
    first.show();
    MainWindow second;
    const auto open = [](MainWindow& window) {
        window.showSettingsPage();
        auto* settings = window.settingsPage();
        settings->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"))
            ->setCurrentRow(kAppearanceRow + 1);
        return settings->findChild<QWidget*>(QStringLiteral("settingsEditorPage"));
    };
    auto* page = open(first);
    auto* mirror = open(second);
    QVERIFY(page && mirror);
    QVERIFY(QTest::qWaitForWindowExposed(&first));
    auto* bing = page->findChild<QRadioButton*>(QStringLiteral("webSearchEngine0RadioButton"));
    auto* google = page->findChild<QRadioButton*>(QStringLiteral("webSearchEngine1RadioButton"));
    auto* custom = page->findChild<QRadioButton*>(QStringLiteral("webSearchEngine3RadioButton"));
    auto* field = page->findChild<QLineEdit*>(QStringLiteral("webSearchTemplateEdit"));
    auto* error = page->findChild<QLabel*>(QStringLiteral("webSearchTemplateError"));
    auto* mirrorField = mirror->findChild<QLineEdit*>(QStringLiteral("webSearchTemplateEdit"));
    QVERIFY(bing && google && custom && field && error && mirrorField);
    QTRY_VERIFY(google->isVisible());
    QVERIFY(google->isChecked());
    QVERIFY(!field->isVisible());
    const QDir folder(notex::test::testArtifactDirectory());
    QTest::qWait(250);
    QVERIFY(page->grab().save(folder.filePath(QStringLiteral("web-search-settings-light.png"))));

    custom->click();
    QCOMPARE(documentSettings(*qApp).webSearchEngine, WebSearchEngine::Custom);
    QVERIFY(field->isVisible());
    QVERIFY(error->isVisible());
    setApplicationThemeMode(*qApp, ApplicationThemeMode::Dark);
    QTest::qWait(250);
    QVERIFY(page->grab().save(folder.filePath(QStringLiteral("web-search-settings-dark.png"))));
    const QString address = QStringLiteral("https://example.test/?q={0}");
    QTest::keyClicks(field, address);
    QCOMPARE(documentSettings(*qApp).webSearchTemplate, address);
    QCOMPARE(mirrorField->text(), address);
    QVERIFY(!error->isVisible());
    bing->click();
    QCOMPARE(documentSettings(*qApp).webSearchEngine, WebSearchEngine::Bing);
    QVERIFY(!field->isVisible());
    custom->click();
    QCOMPARE(field->text(), address);
    QVERIFY(!error->isVisible());
}

void DocumentSettingsTests::webSearchTemplateShowsOnePlaceholder_data() {
    QTest::addColumn<bool>("dark");
    QTest::newRow("light") << false;
    QTest::newRow("dark") << true;
}

void DocumentSettingsTests::webSearchTemplateShowsOnePlaceholder() {
    QFETCH(bool, dark);
    QVERIFY(notex::test::verifyExpectedDevicePixelRatio());
    const auto theme = applicationThemeMode();
    const auto restoreTheme = qScopeGuard([&] { setApplicationThemeMode(*qApp, theme); });
    setApplicationThemeMode(*qApp, dark ? ApplicationThemeMode::Dark : ApplicationThemeMode::Light);
    MainWindow window;
    window.addUntitledDocument();
    window.show();
    window.showSettingsPage();
    auto* settings = window.settingsPage();
    settings->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"))
        ->setCurrentRow(kAppearanceRow + 1);
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* custom =
        settings->findChild<QRadioButton*>(QStringLiteral("webSearchEngine3RadioButton"));
    auto* field = settings->findChild<QLineEdit*>(QStringLiteral("webSearchTemplateEdit"));
    QVERIFY(custom && field);
    QVERIFY(!field->isVisible());
    custom->click();
    QVERIFY(field->isVisible());
    QTest::qWait(250);

    const QImage actual = field->grab().toImage();
    const QDir folder(notex::test::testArtifactDirectory());
    QVERIFY(
        actual.save(folder.filePath(dark ? QStringLiteral("web-search-placeholder-dark.png")
                                         : QStringLiteral("web-search-placeholder-light.png"))));

    // Убираем только штатную подсказку Qt. Видимое изображение поля должно совпасть.
    const auto originalPalette = field->palette();
    auto referencePalette = originalPalette;
    referencePalette.setColor(QPalette::PlaceholderText, Qt::transparent);
    field->setPalette(referencePalette);
    const QImage single = field->grab().toImage();
    const auto example = field->placeholderText();
    field->setPlaceholderText({});
    const QImage empty = field->grab().toImage();
    field->setPlaceholderText(example);
    field->setPalette(originalPalette);
    QVERIFY(single != empty);
    QVERIFY2(actual == single, "The native placeholder was drawn over the NoteX placeholder");
}

QTEST_MAIN(DocumentSettingsTests)
#include "document_settings_tests.moc"
