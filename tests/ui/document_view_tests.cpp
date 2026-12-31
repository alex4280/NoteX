// Регрессии точного эталона сохранения и статистики при последовательных правках.
#include "ui/document_view.h"
#include "ui/main_window.h"
#include "ui/settings_page.h"
#include "ui/text_editor.h"

#include <QAbstractTextDocumentLayout>
#include <QAction>
#include <QPointer>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSpinBox>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QtTest>
#include <algorithm>
#include <memory>

using namespace notex::ui;

namespace {
int referenceWordCount(const QString& text) {
    const QRegularExpression expression(QStringLiteral("[\\p{L}\\p{M}\\p{N}_]+"));
    auto matches = expression.globalMatch(text);
    int count = 0;
    while (matches.hasNext()) {
        matches.next();
        ++count;
    }
    return count;
}
} // namespace

class DocumentViewTests final : public QObject {
    Q_OBJECT
  private slots:
    void savedTextMatchesExactlyAcrossChunkBoundaries();
    void longSavedLinesKeepIndependentChangeFlags();
    void statisticsMatchUnicodeAndRepeatedEdits();
    void editsDuringPendingStatisticsKeepCorrectTotals();
    void selectionMovesAcrossCachedAndPendingBlocks();
    void splitJoinKeepsIndependentModificationFlags();
    void layoutMatchesQtAfterLocalEdits();
    void immediateEditKeepsLastLineReachable();
    void disablingLayoutPausesPendingBlocks();
    void markerHitTestingStillFindsFormattedBlocks();
    void inactiveTabDefersStatisticsAndKeepsModificationState();
    void searchFormattingDoesNotRestartStatistics();
    void bulkHighlightsPreserveLayoutSelectionAndUndo();
    void standaloneEditorReleasesCornerOverlay();
    void fontPreviewDoesNotLayOutHiddenDocuments();
};

void DocumentViewTests::savedTextMatchesExactlyAcrossChunkBoundaries() {
    DocumentView view(QStringLiteral("snapshot"));
    auto* editor = view.editor();
    QStringList lines;
    for (int i = 0; i < 770; ++i)
        lines.append(QStringLiteral("%1: Сохранённая строка _123 😀").arg(i));
    // Включая пустые строки, нулевой символ и несжимаемый короткий фрагмент.
    lines[255].clear();
    lines[256] = QString(QChar(0)) + QStringLiteral("alpha");
    lines[511] = QStringLiteral("a!Я;1+/x%3?Q");
    editor->setPlainText(lines.join(QLatin1Char('\n')));
    view.setModified(false);
    const auto saved = editor->toPlainText();
    for (const int number : {0, 254, 255, 256, 257, 510, 511, 512, 769}) {
        auto block = editor->document()->findBlockByNumber(number);
        QTextCursor cursor(block);
        cursor.insertText(QStringLiteral("X"));
        QVERIFY(view.isModified());
        cursor.deletePreviousChar();
        QVERIFY(!view.isModified());
        if (block.length() > 1) {
            cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
            const auto original = cursor.selectedText();
            cursor.insertText(QStringLiteral("Z"));
            QVERIFY(view.isModified());
            cursor.deletePreviousChar();
            cursor.insertText(original);
            QVERIFY(!view.isModified());
        }
    }
    QTextCursor cursor(editor->document()->findBlockByNumber(256));
    cursor.insertText(QStringLiteral("extra\nlines\n"));
    QVERIFY(view.isModified());
    editor->undo();
    QCOMPARE(editor->toPlainText(), saved);
    QVERIFY(!view.isModified());
    editor->setPlainText(QStringLiteral("other"));
    QVERIFY(view.isModified());
    editor->setPlainText(saved);
    QVERIFY(!view.isModified());
    editor->insertPlainText(QStringLiteral("new saved text"));
    view.setModified(false);
    editor->undo();
    QVERIFY(view.isModified());
    editor->redo();
    QVERIFY(!view.isModified());
}

void DocumentViewTests::longSavedLinesKeepIndependentChangeFlags() {
    DocumentView view(QStringLiteral("long"));
    auto* editor = view.editor();
    const QString line = QString(65535, u'a') + QStringLiteral("😀") + QString(70000, u'b');
    editor->setPlainText(line + QStringLiteral("\n\nlast"));
    view.setModified(false);
    const auto replace = [&](int position, QChar value) {
        QTextCursor cursor(editor->document());
        cursor.setPosition(position);
        cursor.setPosition(position + 1, QTextCursor::KeepAnchor);
        cursor.insertText(QString(value));
    };
    replace(131072, u'c');
    QVERIFY(view.isModified());
    replace(int(line.size()) + 2, u'z');
    replace(131072, u'b');
    QVERIFY(view.isModified());
    replace(int(line.size()) + 2, u'l');
    QVERIFY(!view.isModified());
    editor->undo();
    QVERIFY(view.isModified());
    editor->redo();
    QVERIFY(!view.isModified());
}

void DocumentViewTests::statisticsMatchUnicodeAndRepeatedEdits() {
    DocumentView view(QStringLiteral("statistics"));
    auto* editor = view.editor();
    // Категории Letter, Mark, Number, в том числе за пределами BMP.
    const QString unicode = QString::fromUtf8("ёж foo_bar ① Ⅻ á \u0301 𐐀𐐁 😀 123\n\nконец");
    const QStringList fragments{
        unicode,   QStringLiteral("!"), QStringLiteral("\n"), QStringLiteral(" two words "),
        QString(), QStringLiteral("_")};
    editor->setPlainText(unicode);
    QRandomGenerator random(7319);
    for (int step = 0; step < 150; ++step) {
        const auto text = editor->toPlainText();
        const int length = int(text.size());
        QTextCursor cursor(editor->document());
        int first = int(random.bounded(quint32(length + 1)));
        if (first < length && text.at(first).isLowSurrogate())
            --first;
        int last = std::min(length, first + int(random.bounded(12U)));
        if (last < length && text.at(last).isLowSurrogate())
            ++last;
        cursor.setPosition(first);
        cursor.setPosition(last, QTextCursor::KeepAnchor);
        cursor.insertText(fragments.at(random.bounded(quint32(fragments.size()))));
        view.refreshTextStatistics();
        QCOMPARE(view.wordCount(), referenceWordCount(editor->toPlainText()));
        editor->selectAll();
        QCOMPARE(view.selectedWordCount(), view.wordCount());
        if (step % 7 == 0) {
            editor->undo();
            view.refreshTextStatistics();
            QCOMPARE(view.wordCount(), referenceWordCount(editor->toPlainText()));
        }
    }
    editor->clear();
    view.refreshTextStatistics();
    QCOMPARE(view.wordCount(), 0);
}

void DocumentViewTests::editsDuringPendingStatisticsKeepCorrectTotals() {
    DocumentView view(QStringLiteral("pending"));
    auto* editor = view.editor();
    editor->setPlainText(QStringLiteral("alpha beta гамма\n").repeated(12000));
    view.refreshTextStatistics();
    QTextCursor cursor(editor->document());
    cursor.insertText(QStringLiteral("new\nwords\n"));
    cursor.setPosition(editor->document()->characterCount() / 2);
    cursor.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor, 20);
    cursor.removeSelectedText();
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(QStringLiteral(" end"));
    const int expected = referenceWordCount(editor->toPlainText());
    QTRY_COMPARE(view.wordCount(), expected);
    editor->selectAll();
    QCOMPARE(view.selectedWordCount(), expected);
    cursor.setPosition(2);
    cursor.setPosition(editor->document()->characterCount() - 4, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    QCOMPARE(view.selectedWordCount(), referenceWordCount(cursor.selectedText()));
}

void DocumentViewTests::selectionMovesAcrossCachedAndPendingBlocks() {
    DocumentView view(QStringLiteral("selection"));
    auto* editor = view.editor();
    const auto text = QStringLiteral("ёж_123 𐐀\n\nكتاب Ⅻ\nabć xyz\n").repeated(350);
    editor->setPlainText(text);
    const int size = int(text.size());
    const auto check = [&](int start, int end) {
        QTextCursor cursor(editor->document());
        cursor.setPosition(start);
        cursor.setPosition(end, QTextCursor::KeepAnchor);
        editor->setTextCursor(cursor);
        QCOMPARE(view.selectedWordCount(), referenceWordCount(cursor.selectedText()));
    };
    check(0, size);
    check(size - 2, 1);
    check(5, size - 7);
    QTRY_COMPARE(view.wordCount(), referenceWordCount(text));
    QRandomGenerator random(899);
    for (int i = 0; i < 80; ++i) {
        const auto boundary = [&] {
            const int pos = int(random.bounded(quint32(size)));
            return text.at(pos).isLowSurrogate() ? pos - 1 : pos;
        };
        const int start = boundary();
        const int end = boundary();
        check(start, end);
        check(start, 0);
        check(size, end);
    }
    check(0, size);
    QTextCursor cursor(editor->document()->findBlockByNumber(80));
    cursor.insertText(QStringLiteral("слово "));
    QCOMPARE(view.wordCount(), referenceWordCount(text) + 1);
    check(0, size + 6);
    editor->undo();
    check(0, size);
}

void DocumentViewTests::splitJoinKeepsIndependentModificationFlags() {
    DocumentView view(QStringLiteral("changes"));
    auto* editor = view.editor();
    const auto text = QStringLiteral("первая\nвторая\nтретья\n").repeated(1000);
    editor->setPlainText(text);
    view.setModified(false);
    const auto at = [editor](int row) {
        return QTextCursor(editor->document()->findBlockByNumber(row));
    };
    at(5).insertText(QStringLiteral("!"));
    at(100).insertBlock();
    at(1500).insertBlock();
    at(2300).insertText(QStringLiteral("?"));
    at(101).deletePreviousChar();
    at(1500).deletePreviousChar();
    QVERIFY(view.isModified());
    at(5).deleteChar();
    QVERIFY(view.isModified());
    at(2298).deleteChar();
    QCOMPARE(editor->toPlainText(), text);
    QVERIFY(!view.isModified());
    at(20).insertBlock();
    at(24).deletePreviousChar();
    QVERIFY(view.isModified());
    editor->undo();
    editor->undo();
    QVERIFY(!view.isModified());
    editor->redo();
    QVERIFY(view.isModified());
    view.setModified(false);
    editor->undo();
    QVERIFY(view.isModified());
    editor->redo();
    QVERIFY(!view.isModified());
}

void DocumentViewTests::immediateEditKeepsLastLineReachable() {
    // Вставка до первого таймера Qt не должна оставлять ещё не показанные
    // абзацы с нулевой высотой. Все строки помещаются без переноса.
    for (const int row : {0, 350}) {
        DocumentView view(QStringLiteral("layout"));
        view.resize(600, 360);
        view.show();
        auto* editor = view.editor();
        const auto text =
            QStringLiteral("alpha beta gamma\n").repeated(500) + QStringLiteral("last line");
        editor->setPlainText(text);
        auto* document = editor->document();
        QTextCursor cursor(document->findBlockByNumber(row));
        cursor.insertText(QStringLiteral("edited "));
        editor->setTextCursor(cursor);
        const auto size = document->size();
        auto* layout = document->documentLayout();
        const auto first = layout->blockBoundingRect(document->firstBlock());
        const auto last = layout->blockBoundingRect(document->lastBlock());
        QVERIFY(first.height() > 0);
        QCOMPARE(last.height(), first.height());
        QCOMPARE(last.top() - first.top(), 500 * first.height());
        QVERIFY(size.height() >= last.bottom());
        editor->moveCursor(QTextCursor::End);
        QTRY_VERIFY(editor->viewport()->rect().intersects(editor->cursorRect()));
        editor->undo();
        QCOMPARE(editor->toPlainText(), text);
    }
}

void DocumentViewTests::disablingLayoutPausesPendingBlocks() {
    QTextDocument document;
    auto* layout = document.documentLayout();
    document.setTextWidth(800);
    document.setPlainText(QStringLiteral("alpha beta\n").repeated(4000));
    document.setLayoutEnabled(false);
    auto font = document.defaultFont();
    font.setPixelSize(22);
    document.setDefaultFont(font);
    QSignalSpy sizes(layout, &QAbstractTextDocumentLayout::documentSizeChanged);
    // Даём сработать и отложенному уведомлению, и таймеру следующей порции Qt.
    QTest::qWait(100);
    QCOMPARE(sizes.count(), 0);
    QCOMPARE(document.lastBlock().layout()->lineCount(), 0);
    document.setLayoutEnabled(true);
    QVERIFY(document.size().height() > 4000);
    QCOMPARE(document.lastBlock().layout()->lineCount(), 1);
}

void DocumentViewTests::layoutMatchesQtAfterLocalEdits() {
    // У контрольного документа тот же шрифт и параметры, без оптимизации SDK.
    for (const int width : {-1, 180}) {
        QTextDocument reference;
        QTextDocument actual;
        actual.setProperty("_notex_incremental_layout", true);
        const auto text =
            QStringLiteral("abc\n\nمرحبا 123\nещё 😀\n").repeated(240) + QString(80, u'W');
        for (auto* doc : {&reference, &actual}) {
            doc->setTextWidth(width);
            doc->setPlainText(text);
        }
        const auto verify = [&] {
            QCOMPARE(actual.size(), reference.size());
            QCOMPARE(actual.idealWidth(), reference.idealWidth());
            QCOMPARE(actual.blockCount(), reference.blockCount());
            for (int row = 0; row < actual.blockCount(); row += 11) {
                const auto block = actual.findBlockByNumber(row);
                const auto rect = actual.documentLayout()->blockBoundingRect(block);
                QCOMPARE(rect, reference.documentLayout()->blockBoundingRect(
                                   reference.findBlockByNumber(row)));
                QCOMPARE(actual.documentLayout()->hitTest(rect.center(), Qt::FuzzyHit),
                         reference.documentLayout()->hitTest(rect.center(), Qt::FuzzyHit));
            }
        };
        verify();
        for (const int row : {0, 330, 1, 660}) {
            for (auto* doc : {&reference, &actual}) {
                QTextCursor cursor(doc->findBlockByNumber(row));
                cursor.insertText(row == 0 ? QString(120, u'W') : QStringLiteral("טקסט"));
            }
            verify();
        }
        for (int i = 0; i < 4; ++i) {
            actual.undo();
            reference.undo();
            verify();
        }
        for (auto* doc : {&reference, &actual}) {
            QTextCursor cursor(doc->findBlockByNumber(100));
            cursor.insertBlock();
        }
        verify();
        actual.undo();
        reference.undo();
        verify();
    }
}

void DocumentViewTests::markerHitTestingStillFindsFormattedBlocks() {
    DocumentView view(QStringLiteral("markers"));
    auto* doc = view.editor()->document();
    doc->setTextWidth(400);
    doc->setPlainText(QStringLiteral("one\ntwo\nthree"));
    auto* layout = doc->documentLayout();
    QVERIFY(!layout->blockWithMarkerAt(QPointF(30, 10)).isValid());
    QTextCursor cursor(doc->findBlockByNumber(1));
    auto format = cursor.blockFormat();
    format.setLeftMargin(40);
    format.setMarker(QTextBlockFormat::MarkerType::Checked);
    cursor.setBlockFormat(format);
    const auto point = layout->blockBoundingRect(cursor.block()).topLeft() + QPointF(38, 2);
    QCOMPARE(layout->blockWithMarkerAt(point), cursor.block());
    doc->undo();
    QVERIFY(!layout->blockWithMarkerAt(point).isValid());
}

void DocumentViewTests::inactiveTabDefersStatisticsAndKeepsModificationState() {
    MainWindow window;
    auto* first = window.addUntitledDocument();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QSignalSpy modifications(first, &DocumentView::modificationChanged);
    first->editor()->insertPlainText(QStringLiteral("one "));
    first->editor()->insertPlainText(QStringLiteral("two"));
    QCOMPARE(modifications.count(), 1);
    window.addUntitledDocument();
    first->editor()->insertPlainText(QStringLiteral(" three"));
    QSignalSpy statistics(first, &DocumentView::textStatisticsChanged);
    QTest::qWait(400);
    QCOMPARE(statistics.count(), 0);
    window.activateDocument(first);
    QTRY_COMPARE(first->wordCount(), 3);
    first->editor()->selectAll();
    QCOMPARE(first->selectedWordCount(), 3);
    first->editor()->textCursor().removeSelectedText();
    QCOMPARE(modifications.count(), 2);
    QVERIFY(!first->isModified());
}

void DocumentViewTests::searchFormattingDoesNotRestartStatistics() {
    DocumentView view(QStringLiteral("formatting"));
    auto* editor = view.editor();
    editor->setPlainText(QStringLiteral("alpha beta\n").repeated(200));
    view.refreshTextStatistics();
    QTRY_COMPARE(view.wordCount(), 400);
    view.setModified(false);
    QVERIFY(!editor->findChild<QSyntaxHighlighter*>());
    QSignalSpy statistics(&view, &DocumentView::textStatisticsChanged);
    editor->setSearchHighlights(QStringLiteral("alpha"), false, false);
    QPointer<QSyntaxHighlighter> highlighter = editor->findChild<QSyntaxHighlighter*>();
    QVERIFY(highlighter);
    QCoreApplication::processEvents();
    QCOMPARE(statistics.count(), 0);
    QVERIFY(!view.isModified());
    editor->clearSearchHighlights();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(highlighter.isNull());
    QCOMPARE(statistics.count(), 0);
    QVERIFY(!view.isModified());
}

void DocumentViewTests::bulkHighlightsPreserveLayoutSelectionAndUndo() {
    DocumentView view(QStringLiteral("search"));
    view.resize(600, 360);
    view.show();
    auto* editor = view.editor();
    const auto text = QStringLiteral("alpha beta gamma\n").repeated(500);
    view.loadText(text);
    auto* document = editor->document();
    // Завершаем начальную порционную разметку до первой правки.
    const auto size = document->size();
    QVERIFY(size.height() > editor->height());
    QTextCursor cursor(document->findBlockByNumber(350));
    cursor.insertText(QStringLiteral("edited "));
    cursor.movePosition(QTextCursor::NextWord, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    editor->ensureCursorVisible();
    QCoreApplication::processEvents();
    QCOMPARE(document->size(), size);
    const int scroll = editor->verticalScrollBar()->value();
    QVERIFY(scroll > 0);
    editor->setSearchHighlights(QStringLiteral("beta"), true, true);
    QCoreApplication::processEvents();
    QVERIFY(document->isLayoutEnabled());
    QCOMPARE(document->size(), size);
    QCOMPARE(editor->verticalScrollBar()->value(), scroll);
    QCOMPARE(editor->textCursor().selectionStart(), cursor.selectionStart());
    QCOMPARE(editor->textCursor().selectedText(), QStringLiteral("alpha "));
    QCOMPARE(document->findBlockByNumber(499).layout()->formats().size(), 1);
    QVERIFY(view.isModified());
    editor->undo();
    QCOMPARE(editor->toPlainText(), text);
    QVERIFY(!view.isModified());
    document->setLayoutEnabled(false);
    editor->setSearchHighlights(QStringLiteral("gamma"), true, true);
    QVERIFY(!document->isLayoutEnabled());
    document->setLayoutEnabled(true);
    editor->clearSearchHighlights();
    QVERIFY(document->firstBlock().layout()->formats().isEmpty());
}

void DocumentViewTests::standaloneEditorReleasesCornerOverlay() {
    auto editor = std::make_unique<TextEditor>();
    QPointer<QWidget> overlay;
    for (auto* widget : QApplication::topLevelWidgets())
        if (widget->objectName() == QStringLiteral("editorCornerOverlay")) {
            QVERIFY(!overlay);
            overlay = widget;
        }
    QVERIFY(overlay);
    editor.reset();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(overlay.isNull());
}

void DocumentViewTests::fontPreviewDoesNotLayOutHiddenDocuments() {
    MainWindow window;
    auto* document =
        window.addDocument(QStringLiteral("alpha beta\n").repeated(4000), QStringLiteral("preview"),
                           {}, notex::core::TextEncoding::Utf8, notex::core::LineEnding::Lf);
    auto* editor = document->editor();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    editor->insertPlainText(QStringLiteral("changed "));
    const auto text = editor->toPlainText();
    const int undoSteps = editor->document()->availableUndoSteps();
    window.findChild<QAction*>(QStringLiteral("fontAction"))->trigger();
    QCoreApplication::processEvents();
    auto* size =
        window.settingsPage()->findChild<QSpinBox*>(QStringLiteral("fontPixelSizeSpinBox"));
    QVERIFY(size);
    QSignalSpy layouts(editor->document()->documentLayout(),
                       &QAbstractTextDocumentLayout::documentSizeChanged);
    for (const int pixels : {21, 22, 23}) {
        size->setValue(pixels);
        QCoreApplication::processEvents();
        QCOMPARE(editor->font().pixelSize(), pixels);
    }
    QCOMPARE(layouts.count(), 0);
    window.returnToEditor();
    QVERIFY(editor->document()->isLayoutEnabled());
    QCOMPARE(editor->font().pixelSize(), 23);
    QCOMPARE(editor->toPlainText(), text);
    QCOMPARE(editor->document()->availableUndoSteps(), undoSteps);
    QVERIFY(document->isModified());
    QVERIFY(editor->document()->documentLayout()->documentSize().height() > editor->height());
}

QTEST_MAIN(DocumentViewTests)
#include "document_view_tests.moc"
