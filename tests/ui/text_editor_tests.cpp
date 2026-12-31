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
#include <QGroupBox>
#include <QHelpEvent>
#include <QHoverEvent>
#include <QImage>
#include <QInputMethodEvent>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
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

// Проверяет редактор, шрифты, прокрутку, каретку и подсветку строк.
class TextEditorTests final : public QObject {
    Q_OBJECT

  public:
    static void initMain() { notex::ui::configureApplicationTextRasterization(); }

  private slots:
    void initTestCase();
    void editorCaretUsesRoundedDesignAndHidesDuringSelection();
    void editingDoesNotLeaveDotsInViewport_data();
    void editingDoesNotLeaveDotsInViewport();
    void rightToLeftCaretIsFullyVisibleAndBlinksAlone_data();
    void rightToLeftCaretIsFullyVisibleAndBlinksAlone();
    void textDirectionMovesTextBetweenEdges_data();
    void textDirectionMovesTextBetweenEdges();
    void interactiveResizeUpdatesUnwrappedScrollBars();
    void cursorAndScrollRepaintOnlyChangedAreas();
    void selectionIncludesBreakAfterWidestLine();
    void plainTextDropPreservesUndoAndStatistics();
    void editorScrollBarHandleUsesSeparateHoverColor();
    void editorFontSelectionUsesLogicalPixels();
    void editorZoomPreservesGlyphProportions();
    void editorCornersFollowPanelColorsWithoutGaps();
    void controlWheelChangesZoom();
    void controlMiddleClickResetsZoom();
    void middleClickScrollsUntilCancelled();
    void middleDragScrollsUntilRelease();
    void autoScrollMarkerGeometry();
    void editorUsesRoundedInsetFrame();
    void editorHasRoundedCornersWithoutFrame();
    void editorScrollBarsUseNeutralCenteredVisuals();
    void editorPaddingTracksScrollBars();
    void lineNumbersCanBeHidden();
    void lineNumberAreaHasTenPixelSideSpacing();
    void currentLineHighlightCanBeHiddenAndDisappearsForSelection();
    void currentLineHighlightReachesRightEdgeWithoutScrollBar();
    void currentLineHighlightKeepsEdgeTextAndNumbersVisible();
    void currentLineHighlightHasNoGapsWhenScrolledHorizontally();
    void currentLineHighlightStaysSolidDuringInteractiveResize();
    void editorShadowSettingsUpdateVisibleEdge();
    void interactiveResizeUpdatesActiveWrappedLayout();
    void interactiveResizeKeepsEachViewportWidth();
};

void TextEditorTests::initTestCase() {
    QVERIFY(notex::test::verifyExpectedDevicePixelRatio());
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    notex::ui::registerApplicationFonts();
    notex::ui::applyLogicalPixelApplicationFont(*qApp);
    notex::ui::setApplicationThemeMode(*qApp, notex::ui::ApplicationThemeMode::Light);
}

void TextEditorTests::textDirectionMovesTextBetweenEdges_data() {
    QTest::addColumn<bool>("wrap");
    QTest::newRow("no-wrap") << false;
    QTest::newRow("wrap") << true;
}

void TextEditorTests::textDirectionMovesTextBetweenEdges() {
    QFETCH(bool, wrap);
    using namespace notex::ui;
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.findChild<QAction*>(QStringLiteral("wordWrapAction"))->setChecked(wrap);
    const QString text = QStringLiteral("abc אבג\nمرحبا 123");
    editor->setPlainText(text);
    window.show();
    window.activateWindow();
    editor->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    const QTextBlock first = editor->document()->begin();
    QTextCursor cursor(first.next());
    cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, 2);
    editor->setTextCursor(cursor);
    const auto inkBounds = [editor, first](const QImage& image) {
        const qreal dpr = image.devicePixelRatio();
        const QRect row = editor->cursorRect(QTextCursor(first));
        const QRect pixels(0, qRound(row.top() * dpr), image.width(), qRound(row.height() * dpr));
        return contrastingPixelBounds(image.copy(pixels), editor->palette().color(QPalette::Base));
    };
    const auto save = [](const QImage& image, const char* direction) {
        return image.save(QDir(testArtifactDirectory())
                              .filePath(QStringLiteral("reading-%1-%2.png")
                                            .arg(QString::fromLatin1(direction),
                                                 QString::fromLatin1(QTest::currentDataTag()))));
    };
    auto* numbers = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QVERIFY(numbers && numbers->isVisible());
    QCOMPARE(numbers->geometry().left(), editor->contentsRect().left());
    QCOMPARE(numbers->geometry().right() + 1, editor->viewport()->geometry().left());

    const QImage ltr = editor->viewport()->grab().toImage();
    QVERIFY(save(ltr, "ltr"));
    const QRect leftInk = inkBounds(ltr);
    QVERIFY(!leftInk.isEmpty());
    QVERIFY(leftInk.left() <= qCeil(3 * ltr.devicePixelRatio()));
    const QTextLine leftLine = first.layout()->lineAt(0);
    QVERIFY(leftLine.cursorToX(1) < leftLine.cursorToX(5));

    QTest::keyClick(editor, Qt::Key_R, Qt::ControlModifier);
    QCoreApplication::processEvents();
    QCOMPARE(numbers->geometry().right(), editor->contentsRect().right());
    QCOMPARE(numbers->geometry().left() - 1, editor->viewport()->geometry().right());
    const QImage rtl = editor->viewport()->grab().toImage();
    QVERIFY(save(rtl, "rtl"));
    const QRect rightInk = inkBounds(rtl);
    QVERIFY(!rightInk.isEmpty());
    const int rightGap = rtl.width() - 1 - rightInk.right();
    QVERIFY2(qAbs(rightGap - qRound(4 * rtl.devicePixelRatio())) <=
                 qCeil(3 * rtl.devicePixelRatio()),
             qPrintable(QStringLiteral("DPR %1, right gap %2 px, ink x = %3")
                            .arg(rtl.devicePixelRatio())
                            .arg(rightGap)
                            .arg(rightInk.left())));
    const QTextLine rightLine = first.layout()->lineAt(0);
    QVERIFY(rightLine.cursorToX(1) > rightLine.cursorToX(5));
    QCOMPARE(editor->textCursor(), cursor);
    QCOMPARE(editor->toPlainText(), text);

    QTest::keyClick(editor, Qt::Key_L, Qt::ControlModifier);
    QCoreApplication::processEvents();
    QCOMPARE(inkBounds(editor->viewport()->grab().toImage()), leftInk);
    QCOMPARE(numbers->geometry().left(), editor->contentsRect().left());
    QCOMPARE(numbers->geometry().right() + 1, editor->viewport()->geometry().left());
}

void TextEditorTests::editorCaretUsesRoundedDesignAndHidesDuringSelection() {
    using namespace notex::ui;
    const int previousFlashTime = QApplication::cursorFlashTime();
    const auto restore =
        qScopeGuard([previousFlashTime] { QApplication::setCursorFlashTime(previousFlashTime); });
    QApplication::setCursorFlashTime(0);
    MainWindow window;
    TextEditor* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QString::fromUtf8("врпр"));
    window.show();
    window.activateWindow();
    editor->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTextCursor cursor = editor->textCursor();
    cursor.setPosition(2);
    editor->setTextCursor(cursor);
    QCOMPARE(editor->cursorWidth(), 2);
    const QRect caret = editor->cursorRect();
    const QImage image = editor->viewport()->grab().toImage();
    QVERIFY(image.save(QDir(notex::test::testArtifactDirectory()).filePath("caret-rounded.png")));
    const qreal dpr = image.devicePixelRatio();
    const int x = qRound(caret.left() * dpr);
    const int y = qRound(caret.center().y() * dpr);
    const int centerX = qRound((caret.left() + 1.0) * dpr);
    QCOMPARE(image.pixelColor(centerX, y), QColor(25, 25, 18));
    if (qFuzzyCompare(dpr, 1.0)) {
        QCOMPARE(image.pixelColor(x, y), QColor(25, 25, 18));
        QCOMPARE(image.pixelColor(x + 1, y), QColor(25, 25, 18));
        QVERIFY(image.pixelColor(x - 1, y) != QColor(25, 25, 18));
        QVERIFY(image.pixelColor(x + 2, y) != QColor(25, 25, 18));
    }
    QVERIFY(image.pixelColor(x, qRound(caret.top() * dpr)) != QColor(25, 25, 18));

    // Обе стороны выделения: растр совпадает с полностью выключенной кареткой.
    for (const bool reverse : {false, true}) {
        cursor.setPosition(reverse ? 4 : 2);
        cursor.setPosition(reverse ? 2 : 4, QTextCursor::KeepAnchor);
        editor->setTextCursor(cursor);
        const QImage selected = editor->viewport()->grab().toImage();
        editor->setCursorWidth(0);
        const QImage withoutCaret = editor->viewport()->grab().toImage();
        QCOMPARE(selected, withoutCaret);
        editor->setCursorWidth(2);
    }
    QCOMPARE(editor->toPlainText(), QString::fromUtf8("врпр"));
    QCOMPARE(editor->textCursor().selectedText(), QString::fromUtf8("пр"));

    cursor.clearSelection();
    cursor.movePosition(QTextCursor::End);
    editor->setTextCursor(cursor);
    const QColor old = appearanceColor(*qApp, AppearanceColorRole::EditorCaret);
    const auto restoreColor =
        qScopeGuard([old] { setAppearanceColor(*qApp, AppearanceColorRole::EditorCaret, old); });
    setAppearanceColor(*qApp, AppearanceColorRole::EditorCaret, QColor(180, 40, 30));
    const QImage colored = editor->viewport()->grab().toImage();
    const QRect endCaret = editor->cursorRect();
    QCOMPARE(colored.pixelColor(qRound((endCaret.left() + 1.0) * dpr),
                                qRound(endCaret.center().y() * dpr)),
             QColor(180, 40, 30));
    QApplication::setCursorFlashTime(180);
    const QRect crop = QRect(qRound(endCaret.left() * dpr), qRound(endCaret.top() * dpr),
                             qRound(2 * dpr), qRound(endCaret.height() * dpr));
    const QImage visible = colored.copy(crop);
    QTRY_VERIFY(editor->viewport()->grab().toImage().copy(crop) != visible);
    QTRY_COMPARE(editor->viewport()->grab().toImage().copy(crop), visible);
    QTest::keyClick(editor, Qt::Key_X);
    QCOMPARE(editor->toPlainText(), QString::fromUtf8("врпрx"));
    editor->undo();
    QCOMPARE(editor->toPlainText(), QString::fromUtf8("врпр"));
}

void TextEditorTests::editingDoesNotLeaveDotsInViewport_data() {
    QTest::addColumn<bool>("dark");
    QTest::addColumn<bool>("largerText");
    QTest::newRow("light") << false << false;
    QTest::newRow("dark") << true << false;
    QTest::newRow("light-zoomed") << false << true;
    QTest::newRow("dark-zoomed") << true << true;
}

void TextEditorTests::editingDoesNotLeaveDotsInViewport() {
    QFETCH(bool, dark);
    QFETCH(bool, largerText);
    using namespace notex::ui;
    const auto theme = applicationThemeMode();
    const int flashTime = QApplication::cursorFlashTime();
    const auto restore = qScopeGuard([&] {
        setApplicationThemeMode(*qApp, theme);
        QApplication::setCursorFlashTime(flashTime);
    });
    setApplicationThemeMode(*qApp, dark ? ApplicationThemeMode::Dark : ApplicationThemeMode::Light);
    QApplication::setCursorFlashTime(0);

    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.resize(720, 540);
    window.show();
    window.activateWindow();
    editor->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    if (largerText) {
        auto* zoomIn = window.property("zoomInAction").value<QAction*>();
        QVERIFY(zoomIn);
        zoomIn->trigger();
        zoomIn->trigger();
    }
    QVERIFY(editor->hasFocus());

    const QStringList lines{QStringLiteral("и"),
                            QStringLiteral("ук"),
                            QStringLiteral("еи"),
                            QStringLiteral("укеи"),
                            QStringLiteral("куи"),
                            QStringLiteral("ке"),
                            QStringLiteral("и"),
                            QStringLiteral("ку"),
                            QStringLiteral("еи"),
                            QStringLiteral("укеи"),
                            QStringLiteral("ук"),
                            QStringLiteral("и"),
                            QStringLiteral("Строка с буквами у, д и р")};
    for (const auto& line : lines) {
        for (const auto letter : line) {
            QInputMethodEvent input;
            input.setCommitString(QString(letter));
            QCoreApplication::sendEvent(editor, &input);
            QCoreApplication::processEvents();
        }
        QTest::keyClick(editor, Qt::Key_Return);
        QCoreApplication::processEvents();
    }
    const QRect sample(editor->viewport()->mapTo(&window, QPoint(0, 4)),
                       QSize(360, editor->cursorRect().top() - 4));
    // Снимок экрана сохраняет результат частичной перерисовки. QWidget::grab рисует заново.
    const auto capture = [&] {
        return window.screen()
            ->grabWindow(window.winId(), sample.x(), sample.y(), sample.width(), sample.height())
            .toImage();
    };
    QTest::qWait(50);
    const QImage incremental = capture();
    QVERIFY(!incremental.isNull());
    editor->viewport()->repaint();
    QTest::qWait(50);
    const QImage repainted = capture();
    QVERIFY(!repainted.isNull());
    const auto directory = QDir(testArtifactDirectory());
    const QString name = QString::fromLatin1(QTest::currentDataTag());
    QVERIFY(incremental.save(directory.filePath(name + QStringLiteral("-incremental.png"))));
    QVERIFY(repainted.save(directory.filePath(name + QStringLiteral("-repainted.png"))));
    QCOMPARE(incremental, repainted);
}

void TextEditorTests::rightToLeftCaretIsFullyVisibleAndBlinksAlone_data() {
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("wrap");
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("hebrew") << QStringLiteral("שלום") << false;
    QTest::newRow("mixed") << QStringLiteral("مرحبا 123 NoteX؟") << true;
    QTest::newRow("long") << QString(200, QChar(u'ש')) << false;
}

void TextEditorTests::rightToLeftCaretIsFullyVisibleAndBlinksAlone() {
    QFETCH(QString, text);
    QFETCH(bool, wrap);
    using namespace notex::ui;
    const int flashTime = QApplication::cursorFlashTime();
    const QColor oldColor = appearanceColor(*qApp, AppearanceColorRole::EditorCaret);
    const auto restore = qScopeGuard([&] {
        QApplication::setCursorFlashTime(flashTime);
        setAppearanceColor(*qApp, AppearanceColorRole::EditorCaret, oldColor);
    });
    const QColor caretColor(193, 26, 132);
    QApplication::setCursorFlashTime(0);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorCaret, caretColor);

    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.findChild<QAction*>(QStringLiteral("wordWrapAction"))->setChecked(wrap);
    editor->setPlainText(text);
    window.show();
    window.activateWindow();
    editor->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTest::keyClick(editor, Qt::Key_R, Qt::ControlModifier);
    QCOMPARE(editor->textDirection(), Qt::RightToLeft);
    QCOMPARE(editor->textCursor().position(), 0);

    const auto capture = [editor] { return editor->viewport()->grab().toImage(); };
    const QImage visible = capture();
    editor->clearFocus();
    const QImage background = capture();
    const auto directory = QDir(testArtifactDirectory());
    const QString name =
        QStringLiteral("caret-rtl-%1").arg(QString::fromLatin1(QTest::currentDataTag()));
    QVERIFY(visible.save(directory.filePath(name + QStringLiteral("-visible.png"))));
    QVERIFY(background.save(directory.filePath(name + QStringLiteral("-without-caret.png"))));

    const QRect anchor = editor->cursorRect();
    const qreal dpr = visible.devicePixelRatio();
    const int right = qMin(anchor.left() + editor->cursorWidth(), editor->viewport()->width());
    const int x = qRound((right - 1) * dpr);
    const int y = qRound(anchor.center().y() * dpr);
    qInfo() << "RTL_CARET" << "anchor" << anchor << "viewport" << editor->viewport()->size()
            << "DPR" << dpr;
    QVERIFY(visible.rect().contains(x, y));
    QCOMPARE(visible.pixelColor(x, y), caretColor);

    for (int row = 0; row < visible.height(); ++row) {
        for (int column = 0; column < visible.width(); ++column) {
            if (visible.pixel(column, row) != background.pixel(column, row)) {
                QVERIFY(column >= qFloor((right - editor->cursorWidth()) * dpr) &&
                        column < qCeil(right * dpr));
                QVERIFY(row >= qFloor(anchor.top() * dpr) &&
                        row < qCeil((anchor.bottom() + 1) * dpr));
            }
        }
    }

    editor->setFocus();
    QApplication::setCursorFlashTime(400);
    QTRY_COMPARE(capture(), background);
    QTRY_COMPARE(capture(), visible);
    QTest::keyClick(editor, Qt::Key_X);
    QCOMPARE(editor->toPlainText(), QStringLiteral("x") + text);
}

void TextEditorTests::cursorAndScrollRepaintOnlyChangedAreas() {
    using namespace notex::ui;
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setPlainText(QStringLiteral("Строка для проверки\n").repeated(200));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* position = window.findChild<QLabel*>(QStringLiteral("positionLabel"));
    auto* encoding = window.findChild<QLabel*>(QStringLiteral("encodingLabel"));
    auto* numbers = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QVERIFY(position && encoding && numbers);
    QTRY_VERIFY(editor->verticalScrollBar()->isVisible());
    // Завершаем разметку и отложенный подсчёт слов до наблюдения за локальными изменениями.
    (void)editor->document()->documentLayout()->documentSize();
    QTRY_VERIFY(window.activeDocument()->wordCount() > 0);
    QTest::qWait(100);
    PaintRegionRecorder cursorPaint, encodingPaint, numberPaint;
    position->installEventFilter(&cursorPaint);
    encoding->installEventFilter(&encodingPaint);
    editor->moveCursor(QTextCursor::Right);
    QTRY_VERIFY(cursorPaint.paintCount() > 0);
    QCOMPARE(encodingPaint.paintCount(), 0);

    numbers->installEventFilter(&numberPaint);
    editor->verticalScrollBar()->setValue(20);
    QTRY_VERIFY(numberPaint.paintCount() > 0);
    QVERIFY(!numberPaint.paintedRegion().contains(numbers->rect().center()));
}

void TextEditorTests::selectionIncludesBreakAfterWidestLine() {
    using namespace notex::ui;
    MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setLineWrapMode(QTextEdit::NoWrap);
    editor->setPlainText(QStringLiteral("Текст строки\nx"));
    window.show();
    window.activateWindow();
    editor->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTextCursor end(editor->document());
    end.movePosition(QTextCursor::EndOfBlock);
    editor->moveCursor(QTextCursor::Start);
    editor->moveCursor(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
    const auto rect = editor->cursorRect(end);
    const auto image = editor->viewport()->grab().toImage();
    const auto dpr = image.devicePixelRatio();
    const auto pixel =
        image.pixelColor(qRound((rect.left() + 2) * dpr), qRound(rect.center().y() * dpr));
    QCOMPARE(pixel, editor->palette().color(QPalette::Active, QPalette::Highlight));
}

void TextEditorTests::plainTextDropPreservesUndoAndStatistics() {
    using namespace notex::ui;
    MainWindow window;
    auto* view = window.addUntitledDocument();
    auto* editor = view->editor();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QPoint pos = editor->cursorRect().center();
    QMimeData mime;
    mime.setText(QStringLiteral("раз 😀\nاثنان"));
    QDragEnterEvent enter(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor->viewport(), &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor->viewport(), &drop);
    QVERIFY(drop.isAccepted());
    QCOMPARE(editor->toPlainText(), mime.text());
    QTRY_COMPARE(view->wordCount(), 2);
    editor->undo();
    QVERIFY(editor->document()->isEmpty());
    QVERIFY(!view->isModified());
    editor->redo();
    QCOMPARE(editor->toPlainText(), mime.text());
    editor->selectAll();
    QCOMPARE(view->selectedWordCount(), 2);
}

void TextEditorTests::interactiveResizeUpdatesUnwrappedScrollBars() {
    using namespace notex::ui;
    MainWindow window;
    TextEditor* editor = window.addUntitledDocument()->editor();
    editor->setLineWrapMode(QTextEdit::NoWrap);
    editor->setPlainText(QString(75, QLatin1Char('x')) + QString(16, QLatin1Char('\n')));
    window.resize(1100, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_VERIFY(!editor->horizontalScrollBar()->isVisible());
    QTRY_VERIFY(!editor->verticalScrollBar()->isVisible());
    const auto resizing = qScopeGuard([&] {
#ifdef Q_OS_WIN
        SendMessageW(reinterpret_cast<HWND>(window.winId()), WM_EXITSIZEMOVE, 0, 0);
#else
        editor->setInteractiveResizeActive(false);
#endif
    });
#ifdef Q_OS_WIN
    SendMessageW(reinterpret_cast<HWND>(window.winId()), WM_ENTERSIZEMOVE, 0, 0);
#else
    editor->setInteractiveResizeActive(true);
#endif
    window.resize(500, 270);
    QTRY_VERIFY_WITH_TIMEOUT(editor->horizontalScrollBar()->isVisible(), 250);
    QTRY_VERIFY_WITH_TIMEOUT(editor->verticalScrollBar()->isVisible(), 250);
    QTRY_COMPARE(editor->verticalScrollBar()->pageStep(), editor->viewport()->height());
    QTRY_COMPARE(editor->horizontalScrollBar()->pageStep(), editor->viewport()->width());
    editor->horizontalScrollBar()->setValue(editor->horizontalScrollBar()->maximum());
    editor->verticalScrollBar()->setValue(editor->verticalScrollBar()->maximum());
    const QRect smallVertical = editor->verticalScrollBar()->geometry();
    const int smallMaximum = editor->horizontalScrollBar()->maximum();
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("live-resize-small.png"))));
    window.resize(700, 350);
    QTRY_VERIFY(editor->verticalScrollBar()->geometry() != smallVertical);
    QTRY_VERIFY(editor->horizontalScrollBar()->maximum() < smallMaximum);
    window.resize(1100, 650);
    QTRY_VERIFY_WITH_TIMEOUT(!editor->horizontalScrollBar()->isVisible(), 250);
    QTRY_VERIFY_WITH_TIMEOUT(!editor->verticalScrollBar()->isVisible(), 250);
    QCOMPARE(editor->horizontalScrollBar()->value(), 0);
    QCOMPARE(editor->verticalScrollBar()->value(), 0);
    QVERIFY(window.grab().save(QDir(notex::test::testArtifactDirectory())
                                   .filePath(QStringLiteral("live-resize-large.png"))));

    editor->setPlainText((QString(100, QLatin1Char('x')) + QLatin1Char('\n')).repeated(20000));
    QCoreApplication::processEvents();
    const QSizeF textSize = editor->document()->documentLayout()->documentSize();
    QSignalSpy textSizeChanges(editor->document()->documentLayout(),
                               &QAbstractTextDocumentLayout::documentSizeChanged);
    QElapsedTimer elapsed;
    elapsed.start();
    constexpr int resizeCount = 80;
    for (int step = 0; step < resizeCount; ++step) {
        window.resize(650 + (step % 20) * 15, 400 + (step % 10) * 8);
        QCoreApplication::processEvents();
    }
    qInfo("Live resize: 20000 lines, %d steps, %.3f ms/step", resizeCount,
          static_cast<double>(elapsed.nsecsElapsed()) / 1000000.0 / resizeCount);
    // Qt может доставить отложенное уведомление после загрузки большого текста.
    // Любое уведомление во время изменения окна должно сохранять размеры текста.
    for (const auto& change : textSizeChanges) {
        QCOMPARE(change.constFirst().toSizeF(), textSize);
    }
    QCOMPARE(editor->document()->documentLayout()->documentSize(), textSize);
    const int horizontalMaximum = editor->horizontalScrollBar()->maximum();
    const int verticalMaximum = editor->verticalScrollBar()->maximum();
#ifdef Q_OS_WIN
    SendMessageW(reinterpret_cast<HWND>(window.winId()), WM_EXITSIZEMOVE, 0, 0);
#else
    editor->setInteractiveResizeActive(false);
#endif
    QCoreApplication::processEvents();
    QCOMPARE(editor->horizontalScrollBar()->maximum(), horizontalMaximum);
    QCOMPARE(editor->verticalScrollBar()->maximum(), verticalMaximum);
}

void TextEditorTests::editorScrollBarHandleUsesSeparateHoverColor() {
    using notex::ui::appearanceColor;
    using notex::ui::AppearanceColorRole;
    using notex::ui::setAppearanceColor;

    const QColor originalHandle =
        appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarHandle);
    const QColor originalHover =
        appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarHandleHover);
    const QColor originalTrack = appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarTrack);
    const QColor originalArrow = appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarArrow);
    const auto restoreColors = qScopeGuard([&] {
        setAppearanceColor(*qApp, AppearanceColorRole::EditorScrollBarHandle, originalHandle);
        setAppearanceColor(*qApp, AppearanceColorRole::EditorScrollBarHandleHover, originalHover);
        setAppearanceColor(*qApp, AppearanceColorRole::EditorScrollBarTrack, originalTrack);
        setAppearanceColor(*qApp, AppearanceColorRole::EditorScrollBarArrow, originalArrow);
    });
    const QColor handleColor(QStringLiteral("#b04070"));
    const QColor hoverColor(QStringLiteral("#4070b0"));
    const QColor trackColor(QStringLiteral("#d9e7bd"));
    const QColor arrowColor(QStringLiteral("#2040a0"));
    setAppearanceColor(*qApp, AppearanceColorRole::EditorScrollBarHandle, handleColor);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorScrollBarHandleHover, hoverColor);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorScrollBarTrack, trackColor);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorScrollBarArrow, arrowColor);

    notex::ui::MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    editor->setLineWrapMode(QTextEdit::NoWrap);
    QString text;
    for (int line = 0; line < 100; ++line) {
        text += QString(200, QLatin1Char('x')) + QLatin1Char('\n');
    }
    editor->setPlainText(text);
    window.resize(600, 400);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QScrollBar* bar = editor->verticalScrollBar();
    QTRY_VERIFY(bar->isVisible());

    QStyleOptionSlider option;
    option.initFrom(bar);
    option.orientation = Qt::Vertical;
    option.minimum = bar->minimum();
    option.maximum = bar->maximum();
    option.sliderPosition = bar->sliderPosition();
    option.sliderValue = bar->value();
    option.singleStep = bar->singleStep();
    option.pageStep = bar->pageStep();
    option.upsideDown = false;
    option.subControls = QStyle::SC_All;
    const QRect slider = bar->style()->subControlRect(QStyle::CC_ScrollBar, &option,
                                                      QStyle::SC_ScrollBarSlider, bar);
    QVERIFY(!slider.isEmpty());
    const QPoint handleSample(bar->width() / 2 + 1, slider.center().y());
    QCOMPARE(bar->grab().toImage().pixelColor(handleSample), handleColor);
    QCOMPARE(bar->grab().toImage().pixelColor(0, slider.center().y()), trackColor);
    QCOMPARE(editor->cornerWidget()->palette().color(QPalette::Base), trackColor);

    const QPointF enterPosition(bar->rect().center());
    QEnterEvent enter(enterPosition, enterPosition, bar->mapToGlobal(enterPosition.toPoint()));
    QApplication::sendEvent(bar, &enter);
    QTRY_COMPARE(bar->grab().toImage().pixelColor(handleSample), hoverColor);
    // Из-за округления RGB первый цвет может совпасть за кадр до конца перехода.
    // Проверяем немедленную смену настройки при полностью наведённом ползунке.
    auto* hover = bar->findChild<QVariantAnimation*>(QStringLiteral("scrollBarHoverAnimation"),
                                                     Qt::FindDirectChildrenOnly);
    QVERIFY(hover);
    QTRY_VERIFY(hover->state() == QAbstractAnimation::Stopped &&
                hover->currentValue().toReal() == 1.0);
    const QImage hovered = bar->grab().toImage();
    QCOMPARE(hovered.pixelColor(0, slider.center().y()), trackColor);
    bool arrowPainted = false;
    for (int y = 0; y < bar->width() && !arrowPainted; ++y) {
        for (int x = 0; x < bar->width(); ++x) {
            const QColor pixel = hovered.pixelColor(x, y);
            if (qAbs(pixel.red() - arrowColor.red()) <= 12 &&
                qAbs(pixel.green() - arrowColor.green()) <= 12 &&
                qAbs(pixel.blue() - arrowColor.blue()) <= 12) {
                arrowPainted = true;
                break;
            }
        }
    }
    QVERIFY(arrowPainted);

    const QColor updatedHoverColor(QStringLiteral("#208060"));
    setAppearanceColor(*qApp, AppearanceColorRole::EditorScrollBarHandleHover, updatedHoverColor);
    QCOMPARE(bar->grab().toImage().pixelColor(handleSample), updatedHoverColor);
    QTest::mouseMove(editor->viewport(), editor->viewport()->rect().center());
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(bar, &leave);
    QTRY_COMPARE(bar->grab().toImage().pixelColor(handleSample), handleColor);
}

void TextEditorTests::editorFontSelectionUsesLogicalPixels() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* fontAction = window.findChild<QAction*>(QStringLiteral("fontAction"));
    QVERIFY(fontAction != nullptr);

    QFont selectedFont(QStringLiteral("Consolas"));
    selectedFont.setPixelSize(16);
    selectedFont.setWeight(QFont::Normal);
    selectedFont.setStyleName(QStringLiteral("Regular"));
    selectedFont.setHintingPreference(QFont::PreferNoHinting);
    QFont acceptedFont;
    bool dialogAccepted = false;
    QTimer::singleShot(0, &window, [&] {
        for (QWidget* widget : QApplication::allWidgets()) {
            auto* dialog = qobject_cast<notex::ui::LogicalPixelFontEditor*>(widget);
            if (!dialog || !dialog->isVisibleTo(dialog->window())) {
                continue;
            }

            dialog->setCurrentFont(selectedFont);
            acceptedFont = dialog->currentFont();
            dialogAccepted = true;
            notex::test::applySettingsEditor(dialog);
            return;
        }
    });
    fontAction->trigger();
    QCoreApplication::processEvents();
    QVERIFY(dialogAccepted);
    QVERIFY(acceptedFont.pixelSize() > 0);
    QCOMPARE(acceptedFont.pointSizeF(), -1.0);
    const int expectedBasePixelSize = acceptedFont.pixelSize();
    QCOMPARE(expectedBasePixelSize, 16);
    QCOMPARE(editor->font().family(), acceptedFont.family());
    QCOMPARE(editor->font().weight(), acceptedFont.weight());
    QCOMPARE(editor->font().italic(), acceptedFont.italic());
    QCOMPARE(editor->font().pixelSize(), expectedBasePixelSize);
    QCOMPARE(editor->font().pointSizeF(), -1.0);
    QCOMPARE(editor->font().hintingPreference(), QFont::PreferNoHinting);
    QVERIFY(qAbs(QFontMetricsF(editor->font(), editor).height() -
                 QFontMetricsF(acceptedFont, editor).height()) <= 1.0);

    QAction* zoomInAction = window.property("zoomInAction").value<QAction*>();
    QAction* zoomOutAction = window.property("zoomOutAction").value<QAction*>();
    QAction* resetZoomAction = window.property("resetZoomAction").value<QAction*>();
    QVERIFY(zoomInAction != nullptr);
    QVERIFY(zoomOutAction != nullptr);
    QVERIFY(resetZoomAction != nullptr);
    zoomInAction->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(editor->font().pixelSize(), 18);
    zoomInAction->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(editor->font().pixelSize(), 19);
    zoomOutAction->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(editor->font().pixelSize(), 18);
    resetZoomAction->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(editor->font().pixelSize(), 16);

    int reopenedPixelSize = -1;
    QString sizeSuffix;
    bool dialogReopened = false;
    QTimer::singleShot(0, &window, [&] {
        for (QWidget* widget : QApplication::allWidgets()) {
            auto* dialog = qobject_cast<notex::ui::LogicalPixelFontEditor*>(widget);
            if (!dialog || !dialog->isVisibleTo(dialog->window())) {
                continue;
            }

            reopenedPixelSize = dialog->currentFont().pixelSize();
            auto* sizeSpinBox =
                dialog->findChild<QSpinBox*>(QStringLiteral("fontPixelSizeSpinBox"));
            if (sizeSpinBox != nullptr) {
                sizeSuffix = sizeSpinBox->suffix();
            }
            dialogReopened = true;
            notex::test::closeSettingsEditor(dialog);
            return;
        }
    });
    fontAction->trigger();
    QCoreApplication::processEvents();
    QVERIFY(dialogReopened);
    QCOMPARE(reopenedPixelSize, expectedBasePixelSize);
    QCOMPARE(sizeSuffix, QStringLiteral(" px"));
    QCOMPARE(editor->font().pixelSize(), expectedBasePixelSize);
}

void TextEditorTests::editorZoomPreservesGlyphProportions() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    QAction* zoomInAction = window.property("zoomInAction").value<QAction*>();
    QVERIFY(zoomInAction != nullptr);

    const QString sample = QStringLiteral("NoteX 0123456789 АБВГДЕЖЗИЙКЛМНОП");
    const QFontMetricsF baseMetrics(editor->font(), editor);
    const qreal baseAspect = baseMetrics.horizontalAdvance(sample) / baseMetrics.height();
    const qreal baseAdvancePerPixel =
        baseMetrics.horizontalAdvance(sample) / editor->font().pixelSize();
    const qreal baseHeightPerPixel = baseMetrics.height() / editor->font().pixelSize();
    for (int zoom = 100; zoom <= 500; zoom += 10) {
        const QFontMetricsF metrics(editor->font(), editor);
        QCOMPARE(editor->font().pixelSize(), qRound(16.0 * zoom / 100.0));
        QCOMPARE(editor->font().hintingPreference(), QFont::PreferVerticalHinting);
        const qreal aspectDelta =
            qAbs(metrics.horizontalAdvance(sample) / metrics.height() - baseAspect);
        QVERIFY2(aspectDelta <= 0.05,
                 qPrintable(QStringLiteral("Масштаб %1%, отклонение пропорций %2")
                                .arg(zoom)
                                .arg(aspectDelta, 0, 'f', 4)));
        QVERIFY(qAbs(metrics.horizontalAdvance(sample) / editor->font().pixelSize() -
                     baseAdvancePerPixel) <= 0.05);
        QVERIFY(qAbs(metrics.height() / editor->font().pixelSize() - baseHeightPerPixel) <= 0.01);
        if (zoom < 500) {
            zoomInAction->trigger();
        }
    }
}

void TextEditorTests::editorCornersFollowPanelColorsWithoutGaps() {
    using namespace notex::ui;

    const bool originalShadow = editorShadowSettings(*qApp).enabled;
    const QColor originalCommand =
        appearanceColor(*qApp, AppearanceColorRole::CommandBarBackground);
    const QColor originalStatus = appearanceColor(*qApp, AppearanceColorRole::StatusBarBackground);
    const qreal originalRadius = cornerRadius(*qApp, CornerRadiusRole::Editor);
    const auto restoreSettings = qScopeGuard([&] {
        setEditorShadowEnabled(*qApp, originalShadow);
        setAppearanceColor(*qApp, AppearanceColorRole::CommandBarBackground, originalCommand);
        setAppearanceColor(*qApp, AppearanceColorRole::StatusBarBackground, originalStatus);
        setCornerRadius(*qApp, CornerRadiusRole::Editor, originalRadius);
    });
    setEditorShadowEnabled(*qApp, false);

    MainWindow window;
    DocumentView* document = window.addUntitledDocument();
    TextEditor* editor = document->editor();
    auto* commandBar = window.findChild<CommandBar*>();
    auto* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    QVERIFY(commandBar != nullptr);
    QVERIFY(statusBar != nullptr);
    editor->setCurrentLineHighlightEnabled(false);
    editor->setLineNumbersVisible(false);
    editor->setCursorWidth(0);
    window.resize(600, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QCOMPARE(document->layout()->contentsMargins(), QMargins(0, 0, 0, 0));
    QCOMPARE(editor->geometry(), document->rect());
    const QRect editorInWindow(editor->mapTo(&window, QPoint()), editor->size());
    const QRect commandInWindow(commandBar->mapTo(&window, QPoint()), commandBar->size());
    const QRect statusInWindow(statusBar->mapTo(&window, QPoint()), statusBar->size());
    QCOMPARE(editorInWindow.top(), commandInWindow.bottom() + 1);
    QCOMPARE(statusInWindow.top(), editorInWindow.bottom() + 1);

    const QColor commandColor(QStringLiteral("#b3c7d9"));
    const QColor statusColor(QStringLiteral("#dac7a3"));
    setAppearanceColor(*qApp, AppearanceColorRole::CommandBarBackground, commandColor);
    setAppearanceColor(*qApp, AppearanceColorRole::StatusBarBackground, statusColor);
    setCornerRadius(*qApp, CornerRadiusRole::Editor, 20.0);

    const QImage image = document->grab().toImage();
    const int right = image.width() - 1;
    const int bottom = image.height() - 1;
    QCOMPARE(image.pixelColor(0, 0), commandColor);
    QCOMPARE(image.pixelColor(right, 0), commandColor);
    QCOMPARE(image.pixelColor(0, bottom), statusColor);
    QCOMPARE(image.pixelColor(right, bottom), statusColor);
    QCOMPARE(image.pixelColor(image.width() / 2, 0),
             appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
    QCOMPARE(image.pixelColor(image.width() / 2, bottom),
             appearanceColor(*qApp, AppearanceColorRole::EditorBackground));

    setAppearanceColor(*qApp, AppearanceColorRole::StatusBarBackground, commandColor);
    const QImage symmetricImage = document->grab().toImage();
    const auto visuallyEqual = [](const QColor& first, const QColor& second) {
        return qAbs(first.red() - second.red()) <= 1 && qAbs(first.green() - second.green()) <= 1 &&
               qAbs(first.blue() - second.blue()) <= 1;
    };
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 20; ++x) {
            QVERIFY2(visuallyEqual(symmetricImage.pixelColor(x, y),
                                   symmetricImage.pixelColor(x, bottom - y)),
                     qPrintable(QStringLiteral("Левый угол: x=%1, y=%2").arg(x).arg(y)));
            QVERIFY2(visuallyEqual(symmetricImage.pixelColor(right - x, y),
                                   symmetricImage.pixelColor(right - x, bottom - y)),
                     qPrintable(QStringLiteral("Правый угол: x=%1, y=%2").arg(x).arg(y)));
        }
    }

    setCornerRadius(*qApp, CornerRadiusRole::Editor, 0.0);
    const QImage squareImage = document->grab().toImage();
    QCOMPARE(squareImage.pixelColor(0, 0),
             appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
    QCOMPARE(squareImage.pixelColor(0, squareImage.height() - 1),
             appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
}

void TextEditorTests::controlWheelChangesZoom() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* zoomLabel = window.findChild<QLabel*>(QStringLiteral("zoomLabel"));
    QWidget* lineNumberArea = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QVERIFY(zoomLabel != nullptr);
    QVERIFY(lineNumberArea != nullptr);
    QCOMPARE(editor->font().family(), QStringLiteral("Consolas"));
    QCOMPARE(editor->font().pixelSize(), 16);
    QCOMPARE(editor->font().pointSizeF(), -1.0);
    QCOMPARE(lineNumberArea->font(), editor->font());

    QWidget* viewport = editor->viewport();
    const QPointF localPosition(10.0, 10.0);
    const QPointF globalPosition = viewport->mapToGlobal(localPosition.toPoint());
    QWheelEvent zoomIn(localPosition, globalPosition, {}, QPoint(0, 120), Qt::NoButton,
                       Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(viewport, &zoomIn);
    QCOMPARE(zoomLabel->text(), QStringLiteral("110%"));
    QCOMPARE(editor->font().pixelSize(), 18);
    QCOMPARE(lineNumberArea->font(), editor->font());

    QWheelEvent zoomOut(localPosition, globalPosition, {}, QPoint(0, -120), Qt::NoButton,
                        Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(viewport, &zoomOut);
    QCOMPARE(zoomLabel->text(), QStringLiteral("100%"));
    QCOMPARE(editor->font().pixelSize(), 16);
    QCOMPARE(lineNumberArea->font(), editor->font());
}

void TextEditorTests::controlMiddleClickResetsZoom() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* zoomLabel = window.findChild<QLabel*>(QStringLiteral("zoomLabel"));
    QVERIFY(zoomLabel != nullptr);

    QWidget* viewport = editor->viewport();
    const QPointF localPosition(10.0, 10.0);
    const QPointF globalPosition = viewport->mapToGlobal(localPosition.toPoint());
    QWheelEvent zoomIn(localPosition, globalPosition, {}, QPoint(0, 120), Qt::NoButton,
                       Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(viewport, &zoomIn);
    QCOMPARE(zoomLabel->text(), QStringLiteral("110%"));

    QMouseEvent middlePress(QEvent::MouseButtonPress, localPosition, globalPosition,
                            Qt::MiddleButton, Qt::MiddleButton, Qt::ControlModifier);
    QApplication::sendEvent(viewport, &middlePress);
    QCOMPARE(zoomLabel->text(), QStringLiteral("100%"));
}

void TextEditorTests::middleClickScrollsUntilCancelled() {
    notex::ui::MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.resize(720, 480);
    window.show();
    window.activateWindow();
    editor->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* viewport = editor->viewport();
    const QPoint origin(100, 100);
    QTest::mouseClick(viewport, Qt::MiddleButton, {}, origin);
    QVERIFY(QWidget::mouseGrabber() != viewport);

    const QString text = QStringLiteral("Строка текста\n").repeated(500);
    editor->setPlainText(text);
    auto cursor = editor->textCursor();
    cursor.select(QTextCursor::WordUnderCursor);
    editor->setTextCursor(cursor);
    auto* bar = editor->verticalScrollBar();
    QTRY_VERIFY(bar->maximum() > 0);
    QTest::mouseMove(viewport, origin);
    QTest::qWait(50);
    QTest::mouseClick(viewport, Qt::MiddleButton, {}, origin);
    QCOMPARE(QWidget::mouseGrabber(), viewport);
    QTest::mouseMove(viewport, origin + QPoint(70, 3));
    QTest::qWait(70);
    QCOMPARE(bar->value(), 0);
    QTest::mouseMove(viewport, origin + QPoint(0, 80));
    QTRY_VERIFY(bar->value() > 50);
    const int first = bar->value();
    QTRY_VERIFY(bar->value() > first);
    QTest::mouseMove(viewport, origin);
    QTest::qWait(50);
    const int paused = bar->value();
    QTest::qWait(70);
    QCOMPARE(bar->value(), paused);
    QTest::mouseMove(viewport, origin - QPoint(0, 70));
    QTRY_VERIFY(bar->value() < paused);
    QTest::keyClick(editor, Qt::Key_Escape);
    QVERIFY(QWidget::mouseGrabber() != viewport);
    const int stopped = bar->value();
    QTest::qWait(70);
    QCOMPARE(bar->value(), stopped);

    for (auto button : {Qt::MiddleButton, Qt::LeftButton}) {
        QTest::mouseClick(viewport, Qt::MiddleButton, {}, origin);
        QCOMPARE(QWidget::mouseGrabber(), viewport);
        QTest::mouseClick(viewport, button, {}, origin);
        QVERIFY(QWidget::mouseGrabber() != viewport);
    }
    QCOMPARE(editor->textCursor().position(), cursor.position());
    QCOMPARE(editor->textCursor().anchor(), cursor.anchor());
    QCOMPARE(editor->toPlainText(), text);
    QVERIFY(!editor->document()->isModified());
    bar->setValue(0);
    QTest::mousePress(viewport, Qt::MiddleButton, {}, origin);
    QTest::mouseMove(viewport, origin - QPoint(0, 60));
    QTest::mouseRelease(viewport, Qt::MiddleButton, {}, origin - QPoint(0, 60));
    QVERIFY(QWidget::mouseGrabber() != viewport);
    QCOMPARE(bar->value(), 0);
    QTest::mouseClick(viewport, Qt::MiddleButton, {}, origin);
    QCOMPARE(QWidget::mouseGrabber(), viewport);
    window.addUntitledDocument();
    QTRY_VERIFY(QWidget::mouseGrabber() != viewport);
}

void TextEditorTests::middleDragScrollsUntilRelease() {
    notex::ui::MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.resize(720, 480);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    editor->setLineWrapMode(QTextEdit::NoWrap);
    editor->setPlainText((QString(300, QLatin1Char('a')) + QLatin1Char('\n')).repeated(100));
    auto* viewport = editor->viewport();
    auto* x = editor->horizontalScrollBar();
    auto* y = editor->verticalScrollBar();
    QTRY_VERIFY(x->maximum() > 500 && y->maximum() > 500);
    for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        editor->setTextDirection(direction);
        x->setValue(300);
        y->setValue(300);
        const QPoint origin(120, 120);
        const QPoint target(190, 190);
        QTest::mouseMove(viewport, origin);
        QTest::qWait(50);
        QTest::mousePress(viewport, Qt::MiddleButton, {}, origin);
        // При зажатой кнопке QTest::mouseMove посылает событие, оставляя системный
        // указатель в исходной точке. Перемещаем сам указатель, как при обычном щелчке.
        QCursor::setPos(viewport->mapToGlobal(target));
        QTRY_VERIFY_WITH_TIMEOUT(y->value() > 300, 1500);
        QVERIFY(direction == Qt::LeftToRight ? x->value() > 300 : x->value() < 300);
        QTest::mouseRelease(viewport, Qt::MiddleButton, {}, target);
        QVERIFY(QWidget::mouseGrabber() != viewport);
        const QPoint stopped(x->value(), y->value());
        QTest::qWait(70);
        QCOMPARE(QPoint(x->value(), y->value()), stopped);
    }
}

void TextEditorTests::autoScrollMarkerGeometry() {
    notex::ui::MainWindow window;
    auto* editor = window.addUntitledDocument()->editor();
    window.resize(720, 480);
    editor->setPlainText(QStringLiteral("Текст\n").repeated(200));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* viewport = editor->viewport();
    QTRY_VERIFY(editor->verticalScrollBar()->isVisible());
    const QPoint center(224, 120);
    const QPoint origin = viewport->mapFrom(editor, center);
    QTest::mouseMove(viewport, origin);
    QTest::qWait(50);
    const auto sample = [editor, center] {
        const QImage image = editor->grab().toImage();
        const qreal scale = image.devicePixelRatio();
        return image.copy(QRect((center - QPoint(20, 20)) * scale, QSize(40, 40) * scale));
    };
    const QImage before = sample();
    QTest::mouseClick(viewport, Qt::MiddleButton, {}, origin);
    const QImage marker = sample();
    editor->verticalScrollBar()->setValue(80);
    QCOMPARE(sample(), marker);
    QTest::keyClick(editor, Qt::Key_Escape);
    QCOMPARE(sample(), before);
    const QColor background = before.pixelColor(0, 0);
    QVERIFY(contrastingPixelBounds(before, background).isEmpty());
    const QRect bounds = contrastingPixelBounds(marker, background);
    qInfo() << "bounds" << bounds << marker.size();
    QVERIFY(
        before.save(QDir(testArtifactDirectory()).filePath(QStringLiteral("scroll-before.png"))));
    QVERIFY(
        marker.save(QDir(testArtifactDirectory()).filePath(QStringLiteral("scroll-after.png"))));
    QVERIFY(!bounds.isEmpty());
    QVERIFY(qAbs(bounds.left() - (marker.width() - 1 - bounds.right())) <= 1);
    QVERIFY(qAbs(bounds.top() - (marker.height() - 1 - bounds.bottom())) <= 1);
}

void TextEditorTests::editorUsesRoundedInsetFrame() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* document = window.addUntitledDocument();
    notex::ui::TextEditor* editor = document->editor();
    editor->setCursorWidth(0);

    QCOMPARE(editor->frameShape(), QFrame::NoFrame);
    QCOMPARE(editor->property("notexCornerRadius").toInt(), 9);
    QCOMPARE(editor->font().family(), QStringLiteral("Consolas"));
    QCOMPARE(editor->font().pixelSize(), 16);
    QCOMPARE(editor->font().pointSizeF(), -1.0);
    QCOMPARE(editor->font().weight(), QFont::Normal);
    QVERIFY(!editor->font().italic());

    const QMargins margins = document->layout()->contentsMargins();
    QCOMPARE(margins.left(), 0);
    QCOMPARE(margins.top(), 0);
    QCOMPARE(margins.right(), 0);
    QCOMPARE(margins.bottom(), 0);
    QCOMPARE(editor->property("notexTextHorizontalPadding").toInt(), 0);
    QCOMPARE(editor->property("notexTextRightPadding").toInt(), 4);
    QCOMPARE(editor->property("notexTextTopPadding").toInt(), 4);
    QCOMPARE(editor->property("notexTextBottomPadding").toInt(), 5);
    QVERIFY(editor->styleSheet().contains(QStringLiteral("border: none")));
    QVERIFY(!editor->property("notexScrollBarEndInset").isValid());

    QWidget* lineNumberArea = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QWidget* cornerOverlay = document->findChild<QWidget*>(QStringLiteral("editorCornerOverlay"),
                                                           Qt::FindDirectChildrenOnly);
    QWidget* shadowOverlay = window.findChild<QWidget*>(QStringLiteral("editorShadowOverlay"));
    QWidget* scrollBarCorner = editor->findChild<QWidget*>(QStringLiteral("editorScrollBarCorner"));
    QVERIFY(lineNumberArea != nullptr);
    QVERIFY(cornerOverlay != nullptr);
    QVERIFY(shadowOverlay != nullptr);
    QVERIFY(scrollBarCorner != nullptr);
    QVERIFY(editor->findChild<QWidget*>(QStringLiteral("smoothScrollOverlay")) == nullptr);
    QCOMPARE(lineNumberArea->property("notexBaselineOffset").toDouble(), 1.0);
    QCOMPARE(lineNumberArea->property("notexHorizontalPadding").toInt(), 18);
    QCOMPARE(lineNumberArea->property("notexRightAlignmentCorrection").toDouble(), 0.0);
    QVERIFY(lineNumberArea->property("notexRightAligned").toBool());
    QCOMPARE(lineNumberArea->backgroundRole(), QPalette::Base);
    QVERIFY(lineNumberArea->autoFillBackground());
    QCOMPARE(lineNumberArea->font(), editor->font());
    QVERIFY(cornerOverlay->property("notexPartOfEditorGeometry").toBool());
    QVERIFY(editor->isAncestorOf(lineNumberArea));
    QCOMPARE(cornerOverlay->parentWidget(), document);
    QVERIFY(editor->isAncestorOf(editor->verticalScrollBar()));
    QVERIFY(editor->isAncestorOf(editor->horizontalScrollBar()));
    QCOMPARE(editor->verticalScrollBar()->objectName(), QStringLiteral("editorVerticalScrollBar"));
    QCOMPARE(editor->horizontalScrollBar()->objectName(),
             QStringLiteral("editorHorizontalScrollBar"));
    QCOMPARE(editor->verticalScrollBar()->property("notexExtent").toInt(), 14);
    QCOMPARE(editor->horizontalScrollBar()->property("notexExtent").toInt(), 14);
    QCOMPARE(editor->verticalScrollBar()->property("notexHandleThickness").toInt(), 8);
    QCOMPARE(editor->horizontalScrollBar()->property("notexHandleThickness").toInt(), 8);
    QCOMPARE(editor->verticalScrollBar()->property("notexIdleHandleThickness").toInt(), 4);
    QCOMPARE(editor->horizontalScrollBar()->property("notexIdleHandleThickness").toInt(), 4);
    QCOMPARE(editor->verticalScrollBar()->property("notexHandleRadius").toInt(), 4);
    QCOMPARE(editor->horizontalScrollBar()->property("notexHandleRadius").toInt(), 4);
    QCOMPARE(editor->verticalScrollBar()->property("notexMinimumHandleLength").toInt(), 36);
    QCOMPARE(editor->horizontalScrollBar()->property("notexMinimumHandleLength").toInt(), 36);
    QVERIFY(!editor->verticalScrollBar()->property("notexHandleFrameOffset").isValid());
    QVERIFY(!editor->horizontalScrollBar()->property("notexHandleFrameOffset").isValid());
    QCOMPARE(editor->verticalScrollBar()->property("notexHoverAnimationDuration").toInt(), 200);
    QCOMPARE(editor->horizontalScrollBar()->property("notexHoverAnimationDuration").toInt(), 200);
    QCOMPARE(scrollBarCorner->property("notexHoverAnimationDuration").toInt(), 200);
    QVERIFY(lineNumberArea->testAttribute(Qt::WA_OpaquePaintEvent));

    QString manyLines;
    for (int line = 0; line < 1000; ++line) {
        manyLines +=
            QStringLiteral("Строка %1 %2\n").arg(line + 1).arg(QString(200, QLatin1Char('x')));
    }
    editor->setPlainText(manyLines);
    editor->setLineWrapMode(QTextEdit::NoWrap);
    window.resize(600, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_VERIFY(editor->verticalScrollBar()->isVisible());
    QTRY_VERIFY(editor->horizontalScrollBar()->isVisible());
    QCOMPARE(editor->verticalScrollBar()->width(), 14);
    QCOMPARE(editor->horizontalScrollBar()->height(), 14);
    QCOMPARE(cornerOverlay->geometry(), editor->geometry());
    QVERIFY(!cornerOverlay->mask().isEmpty());
    QVERIFY(cornerOverlay->mask().contains(QPoint(cornerOverlay->width() / 2, 0)));
    QVERIFY(!cornerOverlay->mask().contains(cornerOverlay->rect().center()));

    auto* verticalHoverAnimation = editor->verticalScrollBar()->findChild<QVariantAnimation*>(
        QStringLiteral("scrollBarHoverAnimation"), Qt::FindDirectChildrenOnly);
    auto* cornerHoverAnimation = scrollBarCorner->findChild<QVariantAnimation*>(
        QStringLiteral("scrollBarCornerHoverAnimation"), Qt::FindDirectChildrenOnly);
    QVERIFY(verticalHoverAnimation != nullptr);
    QVERIFY(cornerHoverAnimation != nullptr);
    QCOMPARE(verticalHoverAnimation->easingCurve().type(), QEasingCurve::InOutSine);
    QCOMPARE(cornerHoverAnimation->easingCurve().type(), QEasingCurve::InOutSine);

    const QPoint originalCursorPosition = QCursor::pos();
    QTest::mouseMove(editor->viewport(), editor->viewport()->rect().center());
    const auto stoppedAt = [](const QVariantAnimation* animation, const qreal endpoint) {
        return animation->state() == QAbstractAnimation::Stopped &&
               animation->currentValue().toReal() == endpoint;
    };
    const auto hasIntermediateFrame = [](const QSignalSpy& frames) {
        return std::any_of(frames.cbegin(), frames.cend(), [](const QList<QVariant>& frame) {
            const qreal progress = frame.constFirst().toReal();
            return progress > 0.0 && progress < 1.0;
        });
    };
    QTRY_VERIFY_WITH_TIMEOUT(
        stoppedAt(verticalHoverAnimation, 0.0) && stoppedAt(cornerHoverAnimation, 0.0), 500);

    QSignalSpy verticalEnterFrames(verticalHoverAnimation, &QVariantAnimation::valueChanged);
    QSignalSpy cornerEnterFrames(cornerHoverAnimation, &QVariantAnimation::valueChanged);
    const QPointF enterPosition(editor->verticalScrollBar()->rect().center());
    const QPointF enterGlobalPosition =
        editor->verticalScrollBar()->mapToGlobal(enterPosition.toPoint());
    QEnterEvent enterEvent(enterPosition, enterPosition, enterGlobalPosition);
    QApplication::sendEvent(editor->verticalScrollBar(), &enterEvent);
    QTRY_VERIFY_WITH_TIMEOUT(
        stoppedAt(verticalHoverAnimation, 1.0) && stoppedAt(cornerHoverAnimation, 1.0), 1000);
    QVERIFY(hasIntermediateFrame(verticalEnterFrames));
    QVERIFY(hasIntermediateFrame(cornerEnterFrames));

    QSignalSpy verticalLeaveFrames(verticalHoverAnimation, &QVariantAnimation::valueChanged);
    QSignalSpy cornerLeaveFrames(cornerHoverAnimation, &QVariantAnimation::valueChanged);
    QTest::mouseMove(editor->viewport(), editor->viewport()->rect().center());
    QEvent animatedVerticalLeave(QEvent::Leave);
    QApplication::sendEvent(editor->verticalScrollBar(), &animatedVerticalLeave);
    QTRY_VERIFY_WITH_TIMEOUT(
        stoppedAt(verticalHoverAnimation, 0.0) && stoppedAt(cornerHoverAnimation, 0.0), 1000);
    QVERIFY(hasIntermediateFrame(verticalLeaveFrames));
    QVERIFY(hasIntermediateFrame(cornerLeaveFrames));
    QCursor::setPos(originalCursorPosition);
    QCoreApplication::processEvents();

    const QRect contents = editor->contentsRect();
    const QRect viewportRect = editor->viewport()->geometry();
    QCOMPARE(viewportRect.top() - contents.top(), 4);
    QCOMPARE(viewportRect.left(), lineNumberArea->geometry().right() + 1);
    QCOMPARE(lineNumberArea->geometry().top(), viewportRect.top());
    QCOMPARE(lineNumberArea->geometry().height(), viewportRect.height());

    const auto verifyEqualNumberAreaSpacing = [editor, lineNumberArea] {
        const QString number = QString::number(editor->document()->blockCount());
        const int numberWidth = editor->fontMetrics().horizontalAdvance(number);
        const qreal numberRight =
            static_cast<qreal>(lineNumberArea->geometry().left() + lineNumberArea->width()) -
            static_cast<qreal>(lineNumberArea->property("notexHorizontalPadding").toInt()) / 2.0 +
            lineNumberArea->property("notexRightAlignmentCorrection").toDouble();
        const qreal numberLeft = numberRight - static_cast<qreal>(numberWidth);
        const qreal leftGap = numberLeft;
        const qreal rightGap = lineNumberArea->width() - numberRight;
        QVERIFY2(qAbs(leftGap - rightGap) <= 1.5,
                 qPrintable(QStringLiteral("Отступы колонки номеров: слева %1 px, справа %2 px")
                                .arg(leftGap)
                                .arg(rightGap)));
    };
    verifyEqualNumberAreaSpacing();

    const QImage lineNumberImage = lineNumberArea->grab().toImage();
    const QColor lineNumberBackground = editor->palette().color(QPalette::Base);
    const auto paintedNumberBounds = [editor, &lineNumberImage,
                                      &lineNumberBackground](const int blockNumber) {
        QTextCursor blockCursor(editor->document()->findBlockByNumber(blockNumber));
        const QRect rowRect(0, editor->cursorRect(blockCursor).top(), lineNumberImage.width(),
                            editor->cursorRect(blockCursor).height());
        return contrastingPixelBounds(lineNumberImage.copy(rowRect), lineNumberBackground);
    };
    const QRect firstNumberBounds = paintedNumberBounds(0);
    const QRect tenthNumberBounds = paintedNumberBounds(9);
    QVERIFY(!firstNumberBounds.isEmpty());
    QVERIFY(!tenthNumberBounds.isEmpty());
    QVERIFY(qAbs(firstNumberBounds.right() - tenthNumberBounds.right()) <= 2);

    QWidget* viewport = editor->viewport();
    const QPoint scrollBarTopLeft = editor->verticalScrollBar()->mapTo(editor, QPoint());
    const QRect scrollBarRect(scrollBarTopLeft, editor->verticalScrollBar()->size());
    QCOMPARE(scrollBarRect.right(), editor->contentsRect().right());
    auto* documentArea = window.findChild<QStackedWidget*>(QStringLiteral("documentArea"));
    QVERIFY(documentArea != nullptr);
    const QRect editorInDocumentArea(editor->mapTo(documentArea, QPoint()), editor->size());
    auto* frameController = window.findChild<notex::ui::WindowFrameController*>();
    QVERIFY(frameController != nullptr);
    QCOMPARE(documentArea->rect().right() - editorInDocumentArea.right(),
             frameController->rightFrameInset());
#ifdef Q_OS_WIN
    QCOMPARE(frameController->rightFrameInset(), 0);
#endif
    QCOMPARE(scrollBarRect.top(), contents.top());
    const QPoint horizontalScrollBarTopLeft =
        editor->horizontalScrollBar()->mapTo(editor, QPoint());
    const QRect horizontalScrollBarRect(horizontalScrollBarTopLeft,
                                        editor->horizontalScrollBar()->size());
    QCOMPARE(horizontalScrollBarRect.bottom(), editor->rect().bottom());
    QCOMPARE(horizontalScrollBarRect.left(), contents.left());
    QCOMPARE(scrollBarRect.bottom() + 1, horizontalScrollBarRect.top());
    QCOMPARE(horizontalScrollBarRect.right() + 1, scrollBarRect.left());
    const QPoint scrollBarCornerTopLeft = scrollBarCorner->mapTo(editor, QPoint());
    const QRect scrollBarCornerRect(scrollBarCornerTopLeft, scrollBarCorner->size());
    QCOMPARE(scrollBarCornerRect.left(), horizontalScrollBarRect.right() + 1);
    QCOMPARE(scrollBarCornerRect.top(), scrollBarRect.bottom() + 1);
    QCOMPARE(scrollBarCornerRect.right(), scrollBarRect.right());
    QCOMPARE(scrollBarCornerRect.bottom(), horizontalScrollBarRect.bottom());
    QCOMPARE(scrollBarCornerRect.size(), QSize(14, 14));

    const auto makeScrollBarOption = [](QScrollBar* scrollBar) {
        QStyleOptionSlider option;
        option.initFrom(scrollBar);
        option.orientation = scrollBar->orientation();
        option.minimum = scrollBar->minimum();
        option.maximum = scrollBar->maximum();
        option.sliderPosition = scrollBar->sliderPosition();
        option.sliderValue = scrollBar->value();
        option.singleStep = scrollBar->singleStep();
        option.pageStep = scrollBar->pageStep();
        option.upsideDown = false;
        option.subControls = QStyle::SC_All;
        return option;
    };
    const QStyleOptionSlider verticalOption = makeScrollBarOption(editor->verticalScrollBar());
    const QStyleOptionSlider horizontalOption = makeScrollBarOption(editor->horizontalScrollBar());
    const QRect topArrowButton = editor->verticalScrollBar()->style()->subControlRect(
        QStyle::CC_ScrollBar, &verticalOption, QStyle::SC_ScrollBarSubLine,
        editor->verticalScrollBar());
    const QRect leftArrowButton = editor->horizontalScrollBar()->style()->subControlRect(
        QStyle::CC_ScrollBar, &horizontalOption, QStyle::SC_ScrollBarSubLine,
        editor->horizontalScrollBar());
    QVERIFY(qAbs(topArrowButton.center().x() - editor->verticalScrollBar()->rect().center().x()) <=
            1);
    QVERIFY(qAbs(leftArrowButton.center().y() -
                 editor->horizontalScrollBar()->rect().center().y()) <= 1);
    const QPoint topArrowCenter =
        editor->verticalScrollBar()->mapTo(editor, topArrowButton.center());
    const QPoint leftArrowCenter =
        editor->horizontalScrollBar()->mapTo(editor, leftArrowButton.center());
    const QPoint cornerArrowCenter = scrollBarCornerRect.center();
    QVERIFY(qAbs((topArrowCenter.y() - contents.top()) -
                 (contents.bottom() - cornerArrowCenter.y())) <= 1);
    QVERIFY(qAbs((leftArrowCenter.x() - contents.left()) -
                 (contents.right() - cornerArrowCenter.x())) <= 1);

    editor->verticalScrollBar()->setValue(editor->verticalScrollBar()->minimum());
    editor->horizontalScrollBar()->setValue(editor->horizontalScrollBar()->minimum());
    const QPointF verticalHoverPosition = editor->verticalScrollBar()->rect().center();
    QEnterEvent verticalEnter(
        verticalHoverPosition, verticalHoverPosition,
        editor->verticalScrollBar()->mapToGlobal(verticalHoverPosition.toPoint()));
    QApplication::sendEvent(editor->verticalScrollBar(), &verticalEnter);
    const int horizontalBeforeDownArrow = editor->horizontalScrollBar()->value();
    const int verticalBeforeDownArrow = editor->verticalScrollBar()->value();
    QTest::mouseClick(scrollBarCorner, Qt::LeftButton);
    QTRY_VERIFY(editor->verticalScrollBar()->value() > verticalBeforeDownArrow);
    QCOMPARE(editor->horizontalScrollBar()->value(), horizontalBeforeDownArrow);

    editor->verticalScrollBar()->setValue(editor->verticalScrollBar()->minimum());
    editor->horizontalScrollBar()->setValue(editor->horizontalScrollBar()->minimum());
    const QPointF horizontalHoverPosition = editor->horizontalScrollBar()->rect().center();
    QEnterEvent horizontalEnter(
        horizontalHoverPosition, horizontalHoverPosition,
        editor->horizontalScrollBar()->mapToGlobal(horizontalHoverPosition.toPoint()));
    QApplication::sendEvent(editor->horizontalScrollBar(), &horizontalEnter);
    const int verticalBeforeRightArrow = editor->verticalScrollBar()->value();
    const int horizontalBeforeRightArrow = editor->horizontalScrollBar()->value();
    QTest::mouseClick(scrollBarCorner, Qt::LeftButton);
    QTRY_VERIFY(editor->horizontalScrollBar()->value() > horizontalBeforeRightArrow);
    QCOMPARE(editor->verticalScrollBar()->value(), verticalBeforeRightArrow);
    QEvent horizontalLeave(QEvent::Leave);
    QApplication::sendEvent(editor->horizontalScrollBar(), &horizontalLeave);
    QCoreApplication::processEvents();
    QVERIFY(editor->verticalScrollBar()->hasTracking());
    QVERIFY(editor->horizontalScrollBar()->hasTracking());

    const QImage documentImage = document->grab().toImage();
    const QPoint editorOrigin = editor->pos();
    const auto editorPixel = [&documentImage, editorOrigin](const int x, const int y) {
        return documentImage.pixelColor(editorOrigin.x() + x, editorOrigin.y() + y);
    };
    const QColor editorBackground = editor->palette().color(QPalette::Base);
    QCOMPARE(editorPixel(editor->width() / 2, 1), editorBackground);
    QCOMPARE(editorPixel(editor->width() / 2, editor->height() - 1), editorBackground);
    QCOMPARE(editorPixel(editor->width() - 1, editor->height() / 2), editorBackground);
    QCOMPARE(editorPixel(0, 0), notex::ui::appearanceColor(
                                    *qApp, notex::ui::AppearanceColorRole::CommandBarBackground));
    QCOMPARE(
        editorPixel(editor->width() - 1, 0),
        notex::ui::appearanceColor(*qApp, notex::ui::AppearanceColorRole::CommandBarBackground));
    QCOMPARE(
        editorPixel(0, editor->height() - 1),
        notex::ui::appearanceColor(*qApp, notex::ui::AppearanceColorRole::StatusBarBackground));
    QCOMPARE(
        editorPixel(editor->width() - 1, editor->height() - 1),
        notex::ui::appearanceColor(*qApp, notex::ui::AppearanceColorRole::StatusBarBackground));

    const QPointF zoomPosition(viewport->rect().center());
    const QPointF globalZoomPosition = viewport->mapToGlobal(zoomPosition.toPoint());
    QWheelEvent zoomIn(zoomPosition, globalZoomPosition, {}, QPoint(0, 120), Qt::NoButton,
                       Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(viewport, &zoomIn);
    QCOMPARE(editor->font().pixelSize(), 18);
    verifyEqualNumberAreaSpacing();

    QWheelEvent zoomOut(zoomPosition, globalZoomPosition, {}, QPoint(0, -120), Qt::NoButton,
                        Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(viewport, &zoomOut);
    QCOMPARE(editor->font().pixelSize(), 16);
    editor->setLineWrapMode(QTextEdit::NoWrap);
    QTRY_VERIFY(editor->horizontalScrollBar()->maximum() > 0);
    QTRY_VERIFY(editor->horizontalScrollBar()->isVisible());
    QTest::qWait(50);

    QScrollBar* verticalScrollBar = editor->verticalScrollBar();
    QTRY_VERIFY(verticalScrollBar->maximum() > editor->document()->blockCount());
    verticalScrollBar->setValue(verticalScrollBar->minimum());
    const int cursorTopBeforePixelScroll = editor->cursorRect().top();
    verticalScrollBar->setValue(verticalScrollBar->minimum() + 1);
    QCoreApplication::processEvents();
    QCOMPARE(editor->cursorRect().top(), cursorTopBeforePixelScroll - 1);

    const int previousScrollValue = verticalScrollBar->value();
    const QPointF wheelPosition(viewport->rect().center());
    const QPointF globalWheelPosition = viewport->mapToGlobal(wheelPosition.toPoint());
    QWheelEvent scrollDown(wheelPosition, globalWheelPosition, {}, QPoint(0, -120), Qt::NoButton,
                           Qt::NoModifier, Qt::ScrollUpdate, false);
    QApplication::sendEvent(viewport, &scrollDown);
    QTRY_VERIFY(verticalScrollBar->value() > previousScrollValue);

    const int valueBeforeUpwardScroll = verticalScrollBar->value();
    QWheelEvent scrollUp(wheelPosition, globalWheelPosition, {}, QPoint(0, 120), Qt::NoButton,
                         Qt::NoModifier, Qt::ScrollUpdate, false);
    QApplication::sendEvent(viewport, &scrollUp);
    QTRY_VERIFY(verticalScrollBar->value() < valueBeforeUpwardScroll);

    verticalScrollBar->setValue(verticalScrollBar->minimum());
    QStyleOptionSlider scrollBarOption;
    scrollBarOption.initFrom(verticalScrollBar);
    scrollBarOption.orientation = Qt::Vertical;
    scrollBarOption.minimum = verticalScrollBar->minimum();
    scrollBarOption.maximum = verticalScrollBar->maximum();
    scrollBarOption.sliderPosition = verticalScrollBar->sliderPosition();
    scrollBarOption.sliderValue = verticalScrollBar->value();
    scrollBarOption.singleStep = verticalScrollBar->singleStep();
    scrollBarOption.pageStep = verticalScrollBar->pageStep();
    scrollBarOption.upsideDown = false;
    scrollBarOption.subControls = QStyle::SC_All;
    const QRect sliderRect = verticalScrollBar->style()->subControlRect(
        QStyle::CC_ScrollBar, &scrollBarOption, QStyle::SC_ScrollBarSlider, verticalScrollBar);
    QVERIFY(sliderRect.isValid());

    const QPoint sliderPressPosition = sliderRect.center();
    const QPoint sliderPressGlobalPosition = verticalScrollBar->mapToGlobal(sliderPressPosition);
    QMouseEvent sliderPress(QEvent::MouseButtonPress, sliderPressPosition,
                            sliderPressGlobalPosition, Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
    QApplication::sendEvent(verticalScrollBar, &sliderPress);
    QVERIFY(verticalScrollBar->isSliderDown());

    const QPoint sliderMovePosition = sliderPressPosition + QPoint(0, 30);
    const QPoint sliderMoveGlobalPosition = verticalScrollBar->mapToGlobal(sliderMovePosition);
    QMouseEvent sliderMove(QEvent::MouseMove, sliderMovePosition, sliderMoveGlobalPosition,
                           Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(verticalScrollBar, &sliderMove);
    QVERIFY(verticalScrollBar->value() > verticalScrollBar->minimum());

    const QPoint sliderReleasePosition = sliderPressPosition + QPoint(0, 30);
    const QPoint sliderReleaseGlobalPosition =
        verticalScrollBar->mapToGlobal(sliderReleasePosition);
    QMouseEvent sliderRelease(QEvent::MouseButtonRelease, sliderReleasePosition,
                              sliderReleaseGlobalPosition, Qt::LeftButton, Qt::NoButton,
                              Qt::NoModifier);
    QApplication::sendEvent(verticalScrollBar, &sliderRelease);
    QVERIFY(!verticalScrollBar->isSliderDown());

    const int previousHorizontalValue = editor->horizontalScrollBar()->value();
    const int horizontalTarget = previousHorizontalValue < editor->horizontalScrollBar()->maximum()
                                     ? editor->horizontalScrollBar()->maximum()
                                     : editor->horizontalScrollBar()->minimum();
    QVERIFY(horizontalTarget != previousHorizontalValue);
    editor->horizontalScrollBar()->setValue(horizontalTarget);
    QCOMPARE(editor->horizontalScrollBar()->value(), horizontalTarget);
}

void TextEditorTests::editorHasRoundedCornersWithoutFrame() {
    using notex::ui::cornerRadius;
    using notex::ui::CornerRadiusRole;
    using notex::ui::setCornerRadius;

    const qreal originalRadius = cornerRadius(*qApp, CornerRadiusRole::Editor);
    const auto restoreRadius =
        qScopeGuard([&] { setCornerRadius(*qApp, CornerRadiusRole::Editor, originalRadius); });
    notex::ui::MainWindow window;
    notex::ui::DocumentView* document = window.addUntitledDocument();
    notex::ui::TextEditor* editor = document->editor();
    window.resize(600, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QWidget* cornerOverlay = window.findChild<QWidget*>(QStringLiteral("editorCornerOverlay"));
    QVERIFY(cornerOverlay != nullptr);
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("editorShadowOverlay")) != nullptr);
    QVERIFY(editor->findChild<QWidget*>(QStringLiteral("editorBorderOverlay")) == nullptr);
    QCOMPARE(editor->frameShape(), QFrame::NoFrame);
    QCOMPARE(cornerOverlay->geometry(), editor->geometry());
    QVERIFY(cornerOverlay->isVisible());
    QVERIFY(!cornerOverlay->mask().isEmpty());
    QVERIFY(!cornerOverlay->mask().contains(cornerOverlay->rect().center()));

    setCornerRadius(*qApp, CornerRadiusRole::Editor, 20.0);
    QCOMPARE(editor->property("notexCornerRadius").toReal(), 20.0);
    QVERIFY(editor->mask().isEmpty());
    const QImage roundedImage = document->grab().toImage();
    QCOMPARE(
        roundedImage.pixelColor(editor->pos()),
        notex::ui::appearanceColor(*qApp, notex::ui::AppearanceColorRole::CommandBarBackground));
    QCOMPARE(roundedImage.pixelColor(editor->pos() + QPoint(editor->width() / 2, 0)),
             notex::ui::appearanceColor(*qApp, notex::ui::AppearanceColorRole::EditorBackground));
    QVERIFY(!editor->styleSheet().contains(QStringLiteral("border-radius")));
    setCornerRadius(*qApp, CornerRadiusRole::Editor, 0.0);
    QCOMPARE(editor->property("notexCornerRadius").toReal(), 0.0);
    QVERIFY(editor->mask().isEmpty());
}

void TextEditorTests::editorScrollBarsUseNeutralCenteredVisuals() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* document = window.addUntitledDocument();
    notex::ui::TextEditor* editor = document->editor();
    QString text;
    for (int line = 0; line < 200; ++line) {
        text += QStringLiteral("Строка %1 %2\n").arg(line + 1).arg(QString(200, QLatin1Char('x')));
    }
    editor->setPlainText(text);
    editor->setLineWrapMode(QTextEdit::NoWrap);
    window.resize(600, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QScrollBar* verticalScrollBar = editor->verticalScrollBar();
    QScrollBar* horizontalScrollBar = editor->horizontalScrollBar();
    QWidget* scrollBarCorner = editor->findChild<QWidget*>(QStringLiteral("editorScrollBarCorner"));
    QVERIFY(verticalScrollBar != nullptr);
    QVERIFY(horizontalScrollBar != nullptr);
    QVERIFY(scrollBarCorner != nullptr);
    QTRY_VERIFY(verticalScrollBar->isVisible());
    QTRY_VERIFY(horizontalScrollBar->isVisible());

    const QColor editorBackground(QStringLiteral("#fafafa"));
    QCOMPARE(editor->palette().color(QPalette::Base), editorBackground);
    QVERIFY(verticalScrollBar->testAttribute(Qt::WA_OpaquePaintEvent));
    QVERIFY(horizontalScrollBar->testAttribute(Qt::WA_OpaquePaintEvent));

    const auto scrollBarOption = [](QScrollBar* scrollBar) {
        QStyleOptionSlider option;
        option.initFrom(scrollBar);
        option.orientation = scrollBar->orientation();
        option.minimum = scrollBar->minimum();
        option.maximum = scrollBar->maximum();
        option.sliderPosition = scrollBar->sliderPosition();
        option.sliderValue = scrollBar->value();
        option.singleStep = scrollBar->singleStep();
        option.pageStep = scrollBar->pageStep();
        option.upsideDown = false;
        option.subControls = QStyle::SC_All;
        return option;
    };
    const auto verifyCenteredHorizontalHandle = [&](const QImage& image) {
        QVERIFY(!image.isNull());
        const QStyleOptionSlider option = scrollBarOption(horizontalScrollBar);
        const QRect slider = horizontalScrollBar->style()->subControlRect(
            QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarSlider, horizontalScrollBar);
        const int handleCenterX = slider.center().x();
        int topMargin = 0;
        while (topMargin < image.height() &&
               image.pixelColor(handleCenterX, topMargin) == editorBackground) {
            ++topMargin;
        }
        int bottomMargin = 0;
        while (bottomMargin < image.height() &&
               image.pixelColor(handleCenterX, image.height() - 1 - bottomMargin) ==
                   editorBackground) {
            ++bottomMargin;
        }
        QCOMPARE(topMargin, bottomMargin);
    };
    const auto verifyHandleThickness = [&](QScrollBar* scrollBar, const int expectedThickness) {
        const QImage image = scrollBar->grab().toImage();
        const QStyleOptionSlider option = scrollBarOption(scrollBar);
        const QRect slider = scrollBar->style()->subControlRect(
            QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarSlider, scrollBar);
        const int extent =
            scrollBar->orientation() == Qt::Vertical ? image.width() : image.height();
        const int along =
            scrollBar->orientation() == Qt::Vertical ? slider.center().y() : slider.center().x();
        int firstPixel = -1;
        int lastPixel = -1;
        for (int cross = 0; cross < extent; ++cross) {
            const QPoint point = scrollBar->orientation() == Qt::Vertical ? QPoint(cross, along)
                                                                          : QPoint(along, cross);
            if (image.pixelColor(point) != editorBackground) {
                if (firstPixel < 0) {
                    firstPixel = cross;
                }
                lastPixel = cross;
            }
        }
        QVERIFY(firstPixel >= 0);
        QCOMPARE(lastPixel - firstPixel + 1, expectedThickness);
        QCOMPARE(firstPixel, extent - 1 - lastPixel);
    };
    const auto verifyArrow = [&editorBackground](const QImage& image,
                                                 const Qt::Orientation orientation) {
        QVERIFY(!image.isNull());
        QCOMPARE(image.pixelColor(1, 1), editorBackground);
        QCOMPARE(image.pixelColor(image.width() - 2, image.height() - 2), editorBackground);
        const QPointF centroid = contrastingPixelCentroid(image, editorBackground);
        QVERIFY(centroid.x() >= 0.0);
        const qreal crossAxisCenter = orientation == Qt::Vertical ? centroid.x() : centroid.y();
        const qreal expectedCenter = orientation == Qt::Vertical
                                         ? static_cast<qreal>(image.width()) / 2.0
                                         : static_cast<qreal>(image.height()) / 2.0;
        QVERIFY(qAbs(crossAxisCenter - expectedCenter) <= 0.25);
    };

    verifyCenteredHorizontalHandle(horizontalScrollBar->grab().toImage());
    verifyHandleThickness(verticalScrollBar, 4);
    verifyHandleThickness(horizontalScrollBar, 4);

    const QStyleOptionSlider verticalOption = scrollBarOption(verticalScrollBar);
    const QRect topArrowButton = verticalScrollBar->style()->subControlRect(
        QStyle::CC_ScrollBar, &verticalOption, QStyle::SC_ScrollBarSubLine, verticalScrollBar);
    const QPointF verticalHoverPosition = verticalScrollBar->rect().center();
    QEnterEvent verticalEnter(verticalHoverPosition, verticalHoverPosition,
                              verticalScrollBar->mapToGlobal(verticalHoverPosition.toPoint()));
    QApplication::sendEvent(verticalScrollBar, &verticalEnter);
    QTest::qWait(250);
    verifyHandleThickness(verticalScrollBar, 8);
    verifyHandleThickness(horizontalScrollBar, 4);
    const QImage topArrowImage = verticalScrollBar->grab().toImage().copy(topArrowButton);
    const QImage bottomArrowImage = scrollBarCorner->grab().toImage();
    verifyArrow(topArrowImage, Qt::Vertical);
    verifyArrow(bottomArrowImage, Qt::Vertical);
    const qreal topArrowInset = contrastingPixelCentroid(topArrowImage, editorBackground).y() -
                                topArrowImage.height() / 2.0;
    const qreal bottomArrowInset =
        contrastingPixelCentroid(bottomArrowImage, editorBackground).y() -
        bottomArrowImage.height() / 2.0;
    QVERIFY(topArrowInset >= 1.0 && topArrowInset <= 3.0);
    QVERIFY(bottomArrowInset <= -1.0 && bottomArrowInset >= -3.0);

    const QRect slider = verticalScrollBar->style()->subControlRect(
        QStyle::CC_ScrollBar, &verticalOption, QStyle::SC_ScrollBarSlider, verticalScrollBar);
    const QPoint handleSample(verticalScrollBar->width() / 2, slider.center().y());
    const QColor neutralHandleColor = verticalScrollBar->grab().toImage().pixelColor(handleSample);
    const QPoint sliderGlobalCenter = verticalScrollBar->mapToGlobal(slider.center());
    QMouseEvent sliderPress(QEvent::MouseButtonPress, slider.center(), sliderGlobalCenter,
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(verticalScrollBar, &sliderPress);
    QVERIFY(verticalScrollBar->isSliderDown());
    const QColor pressedHandleColor = verticalScrollBar->grab().toImage().pixelColor(handleSample);
    QCOMPARE(pressedHandleColor, neutralHandleColor);
    QVERIFY(pressedHandleColor != verticalScrollBar->palette().color(QPalette::Highlight));
    QMouseEvent sliderRelease(QEvent::MouseButtonRelease, slider.center(), sliderGlobalCenter,
                              Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(verticalScrollBar, &sliderRelease);
    QVERIFY(!verticalScrollBar->isSliderDown());

    QEvent verticalLeave(QEvent::Leave);
    QApplication::sendEvent(verticalScrollBar, &verticalLeave);
    const QStyleOptionSlider horizontalOption = scrollBarOption(horizontalScrollBar);
    const QRect leftArrowButton = horizontalScrollBar->style()->subControlRect(
        QStyle::CC_ScrollBar, &horizontalOption, QStyle::SC_ScrollBarSubLine, horizontalScrollBar);
    const QPointF horizontalHoverPosition = horizontalScrollBar->rect().center();
    QEnterEvent horizontalEnter(
        horizontalHoverPosition, horizontalHoverPosition,
        horizontalScrollBar->mapToGlobal(horizontalHoverPosition.toPoint()));
    QApplication::sendEvent(horizontalScrollBar, &horizontalEnter);
    QTest::qWait(250);
    const QImage horizontalScrollBarImage = horizontalScrollBar->grab().toImage();
    verifyHandleThickness(horizontalScrollBar, 8);
    const QImage leftArrowImage = horizontalScrollBarImage.copy(leftArrowButton);
    const QImage rightArrowImage = scrollBarCorner->grab().toImage();
    verifyArrow(leftArrowImage, Qt::Horizontal);
    verifyArrow(rightArrowImage, Qt::Horizontal);
    const qreal leftArrowInset = contrastingPixelCentroid(leftArrowImage, editorBackground).x() -
                                 leftArrowImage.width() / 2.0;
    const qreal rightArrowInset = contrastingPixelCentroid(rightArrowImage, editorBackground).x() -
                                  rightArrowImage.width() / 2.0;
    QVERIFY(leftArrowInset >= 1.0 && leftArrowInset <= 3.0);
    QVERIFY(rightArrowInset <= -1.0 && rightArrowInset >= -3.0);
    verifyCenteredHorizontalHandle(horizontalScrollBarImage);
}

void TextEditorTests::editorPaddingTracksScrollBars() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    editor->setLineWrapMode(QTextEdit::NoWrap);
    window.resize(600, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const auto checkPadding = [editor](const bool vertical, const bool horizontal) {
        QTRY_COMPARE(editor->verticalScrollBar()->isVisible(), vertical);
        QTRY_COMPARE(editor->horizontalScrollBar()->isVisible(), horizontal);
        const QRect contents = editor->contentsRect();
        QTRY_COMPARE(contents.right() - editor->viewport()->geometry().right(), vertical ? 14 : 4);
        QTRY_COMPARE(contents.bottom() - editor->viewport()->geometry().bottom(),
                     horizontal ? 14 : 5);
    };

    checkPadding(false, false);
    QString shortLines;
    for (int line = 0; line < 100; ++line) {
        shortLines += QStringLiteral("Строка\n");
    }
    editor->setPlainText(shortLines);
    checkPadding(true, false);
    editor->setPlainText(QString(300, QLatin1Char('x')));
    checkPadding(false, true);
    editor->setPlainText(shortLines + QString(300, QLatin1Char('x')));
    checkPadding(true, true);
    editor->clear();
    checkPadding(false, false);
}

void TextEditorTests::lineNumbersCanBeHidden() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    auto* action = window.findChild<QAction*>(QStringLiteral("lineNumbersAction"));
    QVERIFY(action != nullptr);
    QVERIFY(editor->lineNumbersVisible());
    QVERIFY(action->isChecked());

    action->trigger();

    QVERIFY(!editor->lineNumbersVisible());
    QVERIFY(!action->isChecked());
}

void TextEditorTests::lineNumberAreaHasTenPixelSideSpacing() {
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    editor->setCurrentLineHighlightEnabled(false);
    editor->setCursorWidth(0);
    editor->setPlainText(QString(9, QLatin1Char('\n')) + QStringLiteral("MMMM"));
    window.resize(600, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QWidget* gutter = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QVERIFY(gutter != nullptr);
    const QTextCursor tenthLine(editor->document()->findBlockByNumber(9));
    const QRect cursorRect = editor->cursorRect(tenthLine);
    const QImage image = gutter->grab().toImage();
    const QRect row(0, cursorRect.top(), image.width(), cursorRect.height());
    QVERIFY(image.rect().contains(row));
    const QRect ink =
        contrastingPixelBounds(image.copy(row), editor->palette().color(QPalette::Base));
    QVERIFY(!ink.isEmpty());
    QVERIFY(qAbs(ink.left() - 10) <= 1);
    QVERIFY(qAbs(image.width() - ink.right() - 1 - 10) <= 1);

    const QImage viewportImage = editor->viewport()->grab().toImage();
    const QRect textRow(0, cursorRect.top(), viewportImage.width(), cursorRect.height());
    const QRect textInk = contrastingPixelBounds(viewportImage.copy(textRow),
                                                 editor->palette().color(QPalette::Base));
    QVERIFY(!textInk.isEmpty());
    const int numberRight = gutter->geometry().left() + ink.right();
    const int textLeft = editor->viewport()->geometry().left() + textInk.left();
    const int numberToText = textLeft - numberRight - 1;
    QVERIFY2(qAbs(numberToText - 10) <= 1,
             qPrintable(QStringLiteral("От номера до текста %1 px").arg(numberToText)));
}

void TextEditorTests::currentLineHighlightCanBeHiddenAndDisappearsForSelection() {
    notex::ui::MainWindow window;
    notex::ui::DocumentView* document = window.addUntitledDocument();
    notex::ui::TextEditor* editor = document->editor();
    window.findChild<QAction*>(QStringLiteral("currentLineHighlightAction"))->setChecked(true);
    auto* action = window.findChild<QAction*>(QStringLiteral("currentLineHighlightAction"));
    QVERIFY(action != nullptr);
    QVERIFY(editor->currentLineHighlightEnabled());
    QVERIFY(action->isChecked());

    editor->setCursorWidth(0);
    // Пробел оставляет свободный пиксель у края для проверки фона подсветки.
    QString text = QStringLiteral("Первая строка\n Вторая строка");
    for (int line = 3; line <= 100; ++line) {
        text += QStringLiteral("\nСтрока %1").arg(line);
    }
    editor->setPlainText(text);
    QTextCursor cursor = editor->textCursor();
    cursor.movePosition(QTextCursor::NextBlock);
    editor->setTextCursor(cursor);
    QCOMPARE(editor->extraSelections().size(), 1);
    QVERIFY(editor->extraSelections().constFirst().format.boolProperty(
        QTextFormat::FullWidthSelection));

    window.resize(600, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QWidget* lineNumberArea = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QVERIFY(lineNumberArea != nullptr);
    QScrollBar* verticalScrollBar = editor->verticalScrollBar();
    QVERIFY(verticalScrollBar->isVisible());
    const QRect viewportRect = editor->viewport()->geometry();
    QCOMPARE(viewportRect.left(), lineNumberArea->geometry().right() + 1);
    QCOMPARE(viewportRect.right() + verticalScrollBar->width(), editor->contentsRect().right());

    editor->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    QCoreApplication::processEvents();
    QVERIFY(verticalScrollBar->isVisible());

    const int highlightedY = editor->cursorRect().center().y();
    const QColor normalColor = editor->palette().color(QPalette::Base);
    const QColor highlightColor =
        editor->extraSelections().constFirst().format.background().color();
    QVERIFY(highlightColor != normalColor);
    QVERIFY(highlightColor != editor->palette().color(QPalette::AlternateBase));
    const QImage lineNumberImage = lineNumberArea->grab().toImage();
    const QImage viewportImage = editor->viewport()->grab().toImage();
    QCOMPARE(lineNumberImage.pixelColor(0, highlightedY).rgba(), highlightColor.rgba());
    QCOMPARE(lineNumberImage.pixelColor(0, lineNumberImage.height() - 2).rgba(),
             normalColor.rgba());
    QCOMPARE(viewportImage.pixelColor(0, highlightedY).rgba(), highlightColor.rgba());
    QCOMPARE(viewportImage.pixelColor(viewportImage.width() - 1, highlightedY).rgba(),
             highlightColor.rgba());

    const int editorHighlightedY = editor->viewport()->mapTo(editor, QPoint(0, highlightedY)).y();
    const int editorNormalY = editorHighlightedY + editor->fontMetrics().height() * 2;
    QVERIFY(editorNormalY < editor->height() - 2);
    const QImage editorImage = editor->grab().toImage();
    QVERIFY(editorImage.pixelColor(1, editorHighlightedY) !=
            editorImage.pixelColor(1, editorNormalY));
    const int scrollBarTrackX = verticalScrollBar->mapTo(editor, QPoint(1, 0)).x();
    QCOMPARE(editorImage.pixelColor(scrollBarTrackX, editorHighlightedY), normalColor);

    const int scrollBarHighlightedY =
        verticalScrollBar->mapFromGlobal(editor->viewport()->mapToGlobal(QPoint(0, highlightedY)))
            .y();
    QVERIFY(scrollBarHighlightedY >= 0);
    QVERIFY(scrollBarHighlightedY < verticalScrollBar->height());
    const QImage scrollBarImage = verticalScrollBar->grab().toImage();
    QCOMPARE(scrollBarImage.pixelColor(1, scrollBarHighlightedY).rgba(), normalColor.rgba());

    QStyleOptionSlider scrollBarOption;
    scrollBarOption.initFrom(verticalScrollBar);
    scrollBarOption.orientation = Qt::Vertical;
    scrollBarOption.minimum = verticalScrollBar->minimum();
    scrollBarOption.maximum = verticalScrollBar->maximum();
    scrollBarOption.sliderPosition = verticalScrollBar->sliderPosition();
    scrollBarOption.sliderValue = verticalScrollBar->value();
    scrollBarOption.singleStep = verticalScrollBar->singleStep();
    scrollBarOption.pageStep = verticalScrollBar->pageStep();
    scrollBarOption.upsideDown = false;
    scrollBarOption.subControls = QStyle::SC_All;
    const QRect sliderRectangle = verticalScrollBar->style()->subControlRect(
        QStyle::CC_ScrollBar, &scrollBarOption, QStyle::SC_ScrollBarSlider, verticalScrollBar);
    QVERIFY(!sliderRectangle.isEmpty());
    QVERIFY(scrollBarImage.pixelColor(sliderRectangle.center()) != highlightColor);

    cursor.movePosition(QTextCursor::NextCharacter);
    cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, 3);
    editor->setTextCursor(cursor);
    QVERIFY(editor->extraSelections().isEmpty());
    QCOMPARE(lineNumberArea->grab().toImage().pixelColor(0, highlightedY).rgba(),
             normalColor.rgba());
    const QImage selectedViewportImage = editor->viewport()->grab().toImage();
    QCOMPARE(selectedViewportImage.pixelColor(0, highlightedY).rgba(), normalColor.rgba());
    QCOMPARE(
        selectedViewportImage.pixelColor(selectedViewportImage.width() - 1, highlightedY).rgba(),
        normalColor.rgba());
    const QImage selectedEditorImage = editor->grab().toImage();
    QCOMPARE(selectedEditorImage.pixelColor(1, editorHighlightedY),
             selectedEditorImage.pixelColor(1, editorNormalY));
    QCOMPARE(verticalScrollBar->grab().toImage().pixelColor(1, scrollBarHighlightedY).rgba(),
             normalColor.rgba());

    cursor.clearSelection();
    editor->setTextCursor(cursor);
    QCOMPARE(editor->extraSelections().size(), 1);

    action->trigger();
    QVERIFY(!action->isChecked());
    QVERIFY(!editor->currentLineHighlightEnabled());
    QVERIFY(editor->extraSelections().isEmpty());
}

void TextEditorTests::currentLineHighlightReachesRightEdgeWithoutScrollBar() {
    using namespace notex::ui;
    const bool originalEnabled = editorShadowSettings(*qApp).enabled;
    const auto restoreShadow = qScopeGuard([&] { setEditorShadowEnabled(*qApp, originalEnabled); });
    setEditorShadowEnabled(*qApp, false);

    MainWindow window;
    DocumentView* document = window.addUntitledDocument();
    TextEditor* editor = document->editor();
    window.findChild<QAction*>(QStringLiteral("currentLineHighlightAction"))->setChecked(true);
    editor->setPlainText(QStringLiteral("Первая строка\nВторая строка"));
    editor->setCursorWidth(0);
    window.resize(600, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(!editor->verticalScrollBar()->isVisible());

    const QColor highlight = appearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine);
    const int lineY = editor->viewport()->mapTo(editor, editor->cursorRect().center()).y();
    const QImage viewportImage = editor->viewport()->grab().toImage();
    QCOMPARE(viewportImage.pixelColor(viewportImage.width() - 1, editor->cursorRect().center().y()),
             highlight);
    const QImage image = document->grab().toImage();
    const QPoint rightPoint = editor->pos() + QPoint(editor->width() - 1, lineY);
    QCOMPARE(image.pixelColor(rightPoint), highlight);
    QCOMPARE(image.pixelColor(rightPoint + QPoint(0, editor->fontMetrics().height())),
             appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
}

void TextEditorTests::currentLineHighlightKeepsEdgeTextAndNumbersVisible() {
    using namespace notex::ui;

    MainWindow window;
    DocumentView* document = window.addUntitledDocument();
    TextEditor* editor = document->editor();
    window.findChild<QAction*>(QStringLiteral("currentLineHighlightAction"))->setChecked(true);
    editor->setLineWrapMode(QTextEdit::NoWrap);
    editor->setPlainText(QStringLiteral("Короткая строка\n") + QString(200, QLatin1Char('M')));
    editor->setCursorWidth(0);
    editor->setCurrentLineHighlightEnabled(false);
    window.resize(300, 240);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QTextCursor secondLine = editor->textCursor();
    secondLine.movePosition(QTextCursor::NextBlock);
    editor->setTextCursor(secondLine);
    QTest::mouseClick(editor->viewport(), Qt::LeftButton, Qt::NoModifier,
                      QPoint(40, editor->cursorRect().center().y()));
    QCOMPARE(editor->textCursor().blockNumber(), 1);

    QWidget* gutter = editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    QVERIFY(gutter != nullptr);
    const QRect cursorLine = editor->cursorRect();
    const int lineTop = editor->viewport()->mapTo(document, QPoint(0, cursorLine.top())).y();
    const QRect numberArea(gutter->mapTo(document, QPoint()).x(), lineTop, gutter->width(),
                           cursorLine.height());
    const auto countInk = [](const QImage& image, const QRect& area) {
        int pixels = 0;
        for (int y = area.top(); y <= area.bottom(); ++y) {
            for (int x = area.left(); x <= area.right(); ++x) {
                const QColor color = image.pixelColor(x, y);
                pixels += color.red() < 180 && color.green() < 180 && color.blue() < 180 ? 1 : 0;
            }
        }
        return pixels;
    };

    const int numberInkBefore = countInk(document->grab().toImage(), numberArea);
    QVERIFY(numberInkBefore > 0);
    editor->setCurrentLineHighlightEnabled(true);
    QCoreApplication::processEvents();
    QVERIFY(countInk(document->grab().toImage(), numberArea) >= numberInkBefore);

    QScrollBar* horizontal = editor->horizontalScrollBar();
    QVERIFY(horizontal->isVisible());
    const int glyphWidth = editor->fontMetrics().horizontalAdvance(QLatin1Char('M'));
    const QRect leftEdge(0, cursorLine.top(), 4, cursorLine.height());
    const QRect rightEdge(editor->viewport()->width() - leftEdge.width(), cursorLine.top(),
                          leftEdge.width(), cursorLine.height());
    for (const QRect& edge : {leftEdge, rightEdge}) {
        editor->setCurrentLineHighlightEnabled(false);
        QImage before;
        int inkBefore = 0;
        for (int offset = 0; offset < glyphWidth * 2 && offset <= horizontal->maximum(); ++offset) {
            horizontal->setValue(offset);
            QCoreApplication::processEvents();
            before = editor->viewport()->grab().toImage();
            inkBefore = countInk(before, edge);
            if (inkBefore > 0) {
                break;
            }
        }
        QVERIFY(inkBefore > 0);
        editor->setCurrentLineHighlightEnabled(true);
        QCoreApplication::processEvents();
        const QImage after = editor->viewport()->grab().toImage();
        QVERIFY(countInk(after, edge) >= inkBefore);
        const QColor background = appearanceColor(*qApp, AppearanceColorRole::EditorBackground);
        const QColor highlight = appearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine);
        int backgroundPixels = 0;
        for (int y = edge.top(); y <= edge.bottom(); ++y) {
            for (int x = edge.left(); x <= edge.right(); ++x) {
                if (before.pixelColor(x, y) == background) {
                    ++backgroundPixels;
                    QCOMPARE(after.pixelColor(x, y), highlight);
                }
            }
        }
        QVERIFY(backgroundPixels > 0);
    }

    const QColor originalBackground = appearanceColor(*qApp, AppearanceColorRole::EditorBackground);
    const QColor originalHighlight = appearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine);
    const auto restoreColors = qScopeGuard([&] {
        setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, originalBackground);
        setAppearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine, originalHighlight);
    });
    setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, QColor(200, 100, 100));
    const QColor customHighlight(100, 200, 200);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine, customHighlight);
    horizontal->setValue(0);
    editor->setLineWrapMode(QTextEdit::WidgetWidth);
    editor->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    QCoreApplication::processEvents();
    QVERIFY(!horizontal->isVisible());
    QTextCursor firstLine = editor->textCursor();
    firstLine.movePosition(QTextCursor::Start);
    editor->setTextCursor(firstLine);
    QCoreApplication::processEvents();
    const QImage custom = editor->viewport()->grab().toImage();
    for (const int x : {0, custom.width() - 1}) {
        const QColor pixel = custom.pixelColor(x, editor->cursorRect().center().y());
        QVERIFY2(qAbs(pixel.red() - customHighlight.red()) <= 2,
                 qPrintable(QStringLiteral("x=%1 pixel=%2").arg(x).arg(pixel.name())));
        QVERIFY2(qAbs(pixel.green() - customHighlight.green()) <= 2,
                 qPrintable(QStringLiteral("x=%1 pixel=%2").arg(x).arg(pixel.name())));
        QVERIFY(qAbs(pixel.blue() - customHighlight.blue()) <= 2);
    }
}

void TextEditorTests::currentLineHighlightHasNoGapsWhenScrolledHorizontally() {
    using namespace notex::ui;

    const QColor originalBackground = appearanceColor(*qApp, AppearanceColorRole::EditorBackground);
    const QColor originalHighlight = appearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine);
    const auto restoreColors = qScopeGuard([&] {
        setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, originalBackground);
        setAppearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine, originalHighlight);
    });
    const QColor background(QStringLiteral("#caffca"));
    const QColor highlight(QStringLiteral("#e6e6f4"));
    setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground, background);
    setAppearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine, highlight);

    MainWindow window;
    DocumentView* document = window.addUntitledDocument();
    TextEditor* editor = document->editor();
    window.findChild<QAction*>(QStringLiteral("currentLineHighlightAction"))->setChecked(true);
    editor->setLineWrapMode(QTextEdit::NoWrap);
    editor->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    editor->setPlainText(QStringLiteral("\n") + QString(200, QLatin1Char('M')));
    editor->setCursorWidth(0);
    window.resize(360, 260);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QScrollBar* horizontal = editor->horizontalScrollBar();
    QTRY_VERIFY(horizontal->isVisible());
    QVERIFY(horizontal->maximum() > 8);

    QStringList failures;
    for (const bool showNumbers : {true, false}) {
        editor->setLineNumbersVisible(showNumbers);
        QCoreApplication::processEvents();
        for (const int offset : {0, 1, 2, 3, 4, 5, horizontal->maximum() / 2,
                                 horizontal->maximum() - 4, horizontal->maximum()}) {
            horizontal->setValue(offset);
            QCoreApplication::processEvents();
            const QImage image = editor->viewport()->grab().toImage();
            const int y = qRound(editor->cursorRect().center().y() * image.devicePixelRatio());
            QVERIFY(y >= 0 && y < image.height());
            int firstMismatch = -1;
            int mismatchCount = 0;
            QColor firstColor;
            for (int x = 0; x < image.width(); ++x) {
                const QColor pixel = image.pixelColor(x, y);
                if (pixel != highlight) {
                    if (firstMismatch < 0) {
                        firstMismatch = x;
                        firstColor = pixel;
                    }
                    ++mismatchCount;
                }
            }
            if (mismatchCount > 0) {
                failures.append(
                    QStringLiteral("numbers=%1 offset=%2/%3 firstX=%4 count=%5 color=%6")
                        .arg(showNumbers)
                        .arg(offset)
                        .arg(horizontal->maximum())
                        .arg(firstMismatch)
                        .arg(mismatchCount)
                        .arg(firstColor.name()));
            }
        }
    }
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char('\n'))));
}

void TextEditorTests::currentLineHighlightStaysSolidDuringInteractiveResize() {
#ifndef Q_OS_WIN
    QSKIP("Проверка системного изменения размера относится к Windows.");
#else
    notex::ui::MainWindow window;
    notex::ui::TextEditor* editor = window.addUntitledDocument()->editor();
    window.findChild<QAction*>(QStringLiteral("currentLineHighlightAction"))->setChecked(true);
    editor->setPlainText(QStringLiteral("\n") + QString(6000, QLatin1Char('x')));
    editor->setLineWrapMode(QTextEdit::WidgetWidth);
    editor->setCursorWidth(0);
    window.resize(700, 400);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const HWND handle = reinterpret_cast<HWND>(window.winId());
    RECT originalRect{};
    QVERIFY(GetWindowRect(handle, &originalRect) != FALSE);
    SendMessageW(handle, WM_ENTERSIZEMOVE, 0, 0);
    const auto finishResize =
        qScopeGuard([handle] { SendMessageW(handle, WM_EXITSIZEMOVE, 0, 0); });
    const QColor highlight =
        notex::ui::appearanceColor(*qApp, notex::ui::AppearanceColorRole::EditorCurrentLine);
    for (int step = 1; step <= 6; ++step) {
        const int width = originalRect.right - originalRect.left + step * 35;
        QVERIFY(SetWindowPos(handle, nullptr, originalRect.left, originalRect.top, width,
                             originalRect.bottom - originalRect.top,
                             SWP_NOZORDER | SWP_NOACTIVATE) != FALSE);
        const int pageWidth = qRound(editor->document()->pageSize().width());
        const int viewportWidth = editor->viewport()->width();
        const QImage image = editor->viewport()->grab().toImage();
        const int row = qRound(editor->cursorRect().center().y() * image.devicePixelRatio());
        QVERIFY(row >= 0 && row < image.height());
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, row);
            QVERIFY2(pixel == highlight,
                     qPrintable(QStringLiteral("Ширина страницы %1, viewport %2, x=%3: %4")
                                    .arg(pageWidth)
                                    .arg(viewportWidth)
                                    .arg(x)
                                    .arg(pixel.name())));
        }
    }
    const QSizeF pageSize = editor->document()->pageSize();
    editor->document()->setPageSize(QSizeF(editor->viewport()->width() - 80, pageSize.height()));
    const QImage image = editor->viewport()->grab().toImage();
    const int row = qRound(editor->cursorRect().center().y() * image.devicePixelRatio());
    for (int x = 0; x < image.width(); ++x) {
        const QColor pixel = image.pixelColor(x, row);
        QVERIFY2(pixel == highlight, qPrintable(QStringLiteral("Страница %1, viewport %2, x=%3: %4")
                                                    .arg(editor->document()->pageSize().width())
                                                    .arg(editor->viewport()->width())
                                                    .arg(x)
                                                    .arg(pixel.name())));
    }

    const QColor originalBackground =
        notex::ui::appearanceColor(*qApp, notex::ui::AppearanceColorRole::EditorBackground);
    const QColor originalHighlight = highlight;
    const auto restoreColors = qScopeGuard([&] {
        notex::ui::setAppearanceColor(*qApp, notex::ui::AppearanceColorRole::EditorBackground,
                                      originalBackground);
        notex::ui::setAppearanceColor(*qApp, notex::ui::AppearanceColorRole::EditorCurrentLine,
                                      originalHighlight);
    });
    notex::ui::setAppearanceColor(*qApp, notex::ui::AppearanceColorRole::EditorBackground,
                                  QColor(200, 100, 100));
    const QColor customHighlight(100, 200, 200);
    notex::ui::setAppearanceColor(*qApp, notex::ui::AppearanceColorRole::EditorCurrentLine,
                                  customHighlight);
    QCoreApplication::processEvents();
    const QSizeF customPageSize = editor->document()->pageSize();
    editor->document()->setPageSize(
        QSizeF(editor->viewport()->width() - 80, customPageSize.height()));
    const QImage customImage = editor->viewport()->grab().toImage();
    const int customRow =
        qRound(editor->cursorRect().center().y() * customImage.devicePixelRatio());
    for (int x = 0; x < customImage.width(); ++x) {
        const QColor pixel = customImage.pixelColor(x, customRow);
        QVERIFY2(
            qAbs(pixel.red() - customHighlight.red()) <= 2 &&
                qAbs(pixel.green() - customHighlight.green()) <= 2 &&
                qAbs(pixel.blue() - customHighlight.blue()) <= 2,
            qPrintable(QStringLiteral("Пользовательский цвет, x=%1: %2").arg(x).arg(pixel.name())));
    }
#endif
}

void TextEditorTests::editorShadowSettingsUpdateVisibleEdge() {
    using namespace notex::ui;
    const EditorShadowSettings original = editorShadowSettings(*qApp);
    const auto restoreShadow = qScopeGuard([&] {
        setEditorShadowEnabled(*qApp, original.enabled);
        setEditorShadowWidth(*qApp, original.width);
        setEditorShadowColor(*qApp, original.color);
        setEditorShadowIntensity(*qApp, original.intensity);
    });

    MainWindow window;
    DocumentView* document = window.addUntitledDocument();
    TextEditor* editor = document->editor();
    editor->setCurrentLineHighlightEnabled(false);
    window.resize(600, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    // Края редактора должны лежать на целых физических пикселях для проверки точного цвета.
    const qreal dpr = window.devicePixelRatioF();
    window.resize(window.width(), 280 + window.statusBar()->height());
    const auto pixelRect = [&] {
        return QRect(editor->mapTo(&window, QPoint()) * dpr, editor->size() * dpr);
    };
    editor->setLineNumbersVisible(false);
    QCoreApplication::processEvents();
    const QImage defaultShadow = window.grab().toImage();
    const QRect defaultEditorRect = pixelRect();
    const QColor editorBackground = appearanceColor(*qApp, AppearanceColorRole::EditorBackground);
    QCOMPARE(editor->viewport()->geometry().left() - editor->contentsRect().left(), 6);
    for (int offset = 0; offset < qRound(6 * dpr); ++offset) {
        const QColor pixel = defaultShadow.pixelColor(defaultEditorRect.left() + offset,
                                                      defaultEditorRect.center().y());
        QCOMPARE(pixel, editorBackground);
    }
    editor->setLineNumbersVisible(true);
    setEditorShadowEnabled(*qApp, false);
    QCoreApplication::processEvents();
    QCOMPARE(document->layout()->contentsMargins(), QMargins(0, 0, 0, 0));
    const QRect unchangedEditorGeometry = editor->geometry();
    const QRect unchangedViewportGeometry = editor->viewport()->geometry();

    setEditorShadowColor(*qApp, QColor(255, 0, 0));
    setEditorShadowIntensity(*qApp, 100);
    setEditorShadowEnabled(*qApp, true);
    for (const int width : {1, 4, 12}) {
        setEditorShadowWidth(*qApp, width);
        QCoreApplication::processEvents();
        QCOMPARE(document->layout()->contentsMargins(), QMargins(0, 0, 0, 0));
        QCOMPARE(editor->geometry(), unchangedEditorGeometry);
        QCOMPARE(editor->viewport()->geometry(), unchangedViewportGeometry);
    }
    setEditorShadowWidth(*qApp, 4);
    QCoreApplication::processEvents();
    const QImage image = window.grab().toImage();
    const QRect logicalRect(editor->mapTo(&window, QPoint()), editor->size());
    const QRect editorRect = pixelRect();
    const int middleX = editorRect.center().x();
    QCOMPARE(image.pixelColor(middleX, editorRect.top() - 1), QColor(255, 0, 0));
    QCOMPARE(image.pixelColor(middleX, editorRect.bottom() + 1), QColor(255, 0, 0));
    QCOMPARE(image.pixelColor(editorRect.left(), editorRect.center().y()),
             appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
    QCOMPARE(image.pixelColor(editorRect.right(), editorRect.center().y()),
             appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
    const auto cornerStrength = [&image](const QRect& area) {
        int strongest = 0;
        for (int y = area.top(); y <= area.bottom(); ++y) {
            for (int x = area.left(); x <= area.right(); ++x) {
                const QColor pixel = image.pixelColor(x, y);
                strongest = std::max(strongest, pixel.red() - pixel.green());
            }
        }
        return strongest;
    };
    const int cornerSize = qRound(18 * dpr);
    const std::array<QRect, 4> corners{
        QRect(editorRect.left(), editorRect.top() - 3, cornerSize, cornerSize),
        QRect(editorRect.right() - cornerSize + 1, editorRect.top() - 3, cornerSize, cornerSize),
        QRect(editorRect.left(), editorRect.bottom() - cornerSize + 4, cornerSize, cornerSize),
        QRect(editorRect.right() - cornerSize + 1, editorRect.bottom() - cornerSize + 4, cornerSize,
              cornerSize),
    };
    for (const QRect& corner : corners) {
        QVERIFY(cornerStrength(corner) >= 200);
    }
    QCOMPARE(editorShadowSettings(*qApp).width, 4);

    QWidget* shadowOverlay = window.findChild<QWidget*>(QStringLiteral("editorShadowOverlay"));
    QWidget* cornerOverlay = document->findChild<QWidget*>(QStringLiteral("editorCornerOverlay"));
    QVERIFY(shadowOverlay != nullptr);
    QVERIFY(cornerOverlay != nullptr);
    editor->setLineNumbersVisible(false);
    QTRY_VERIFY(cornerOverlay->mask().contains(QPoint(0, logicalRect.height() / 2)));
    QVERIFY(!shadowOverlay->mask().contains(QPoint(logicalRect.left(), logicalRect.center().y())));
    for (const int width : {1, 4, 12}) {
        setEditorShadowWidth(*qApp, width);
        QTRY_COMPARE(editor->viewport()->geometry().left() - editor->contentsRect().left(), width);
        QVERIFY(cornerOverlay->mask().contains(QPoint(width - 1, logicalRect.height() / 2)));
    }
    setEditorShadowWidth(*qApp, 4);
    const QImage allSides = window.grab().toImage();
    const int shadowWidth = qRound(4 * dpr);
    for (int offset = 0; offset < shadowWidth; ++offset) {
        const std::array<QPoint, 2> shadowPixels{
            QPoint(editorRect.center().x(), editorRect.top() - offset - 1),
            QPoint(editorRect.center().x(), editorRect.bottom() + offset + 1),
        };
        for (const QPoint& point : shadowPixels) {
            const QColor pixel = allSides.pixelColor(point);
            QVERIFY(pixel.red() > pixel.green());
        }
        QCOMPARE(allSides.pixelColor(editorRect.left() + offset, editorRect.center().y()),
                 editorBackground);
    }
    for (const QPoint& point :
         {QPoint(editorRect.center().x(), editorRect.top() - shadowWidth - 1),
          QPoint(editorRect.center().x(), editorRect.bottom() + shadowWidth + 1),
          QPoint(editorRect.left() + shadowWidth, editorRect.center().y()),
          QPoint(editorRect.right(), editorRect.center().y())}) {
        const QColor pixel = allSides.pixelColor(point);
        QCOMPARE(pixel.red(), pixel.green());
    }
    QVERIFY(!shadowOverlay->mask().contains(QPoint(logicalRect.right(), logicalRect.center().y())));

    editor->setCursorWidth(0);
    editor->setCurrentLineHighlightEnabled(true);
    QCoreApplication::processEvents();
    const int highlightedY = qRound(
        editor->viewport()->mapTo(&window, QPoint(0, editor->cursorRect().center().y())).y() * dpr);
    const QImage highlighted = window.grab().toImage();
    const QColor highlight = appearanceColor(*qApp, AppearanceColorRole::EditorCurrentLine);
    QCOMPARE(highlighted.pixelColor(editorRect.left(), highlightedY), highlight);
    QCOMPARE(highlighted.pixelColor(editorRect.left() + shadowWidth, highlightedY), highlight);
    editor->setCurrentLineHighlightEnabled(false);

    editor->setPlainText(QString(100, QLatin1Char('\n')));
    QTRY_VERIFY(editor->verticalScrollBar()->isVisible());
    QTRY_VERIFY(
        !shadowOverlay->mask().contains(QPoint(logicalRect.right(), logicalRect.center().y())));
    const QImage withScrollBar = window.grab().toImage();
    QCOMPARE(withScrollBar.pixelColor(editorRect.left(), editorRect.center().y()),
             editorBackground);
    QCOMPARE(withScrollBar.pixelColor(editorRect.right(), editorRect.center().y()),
             appearanceColor(*qApp, AppearanceColorRole::EditorScrollBarTrack));

    editor->setLineNumbersVisible(true);
    QTRY_VERIFY(
        !shadowOverlay->mask().contains(QPoint(logicalRect.left(), logicalRect.center().y())));
    const QImage withGutter = window.grab().toImage();
    QCOMPARE(withGutter.pixelColor(editorRect.left(), editorRect.center().y()),
             appearanceColor(*qApp, AppearanceColorRole::EditorBackground));
    QCOMPARE(editor->viewport()->geometry().left(),
             editor->findChild<QWidget*>(QStringLiteral("lineNumberArea"))->geometry().right() + 1);

    setEditorShadowEnabled(*qApp, false);
    editor->setLineNumbersVisible(false);
    QTRY_VERIFY(!shadowOverlay->isVisible());
    QTRY_COMPARE(editor->viewport()->geometry().left(), editor->contentsRect().left());
    QCOMPARE(window.grab().toImage().pixelColor(editorRect.left(), editorRect.center().y()),
             appearanceColor(*qApp, AppearanceColorRole::EditorBackground));

    auto* settings = notex::test::prepareSettingsControls(window.settingsPage());
    QVERIFY(settings != nullptr);
    auto* openShadow =
        settings->findChild<QPushButton*>(QStringLiteral("settingsEditorShadowButton"));
    QVERIFY(openShadow != nullptr);
    QCOMPARE(openShadow->text(), QString::fromUtf8("Тень текстового поля…"));
    window.removeDocument(document);
    QVERIFY(!shadowOverlay->isVisible());
}

void TextEditorTests::interactiveResizeKeepsEachViewportWidth() {
    QWidget host;
    host.resize(900, 400);
    notex::ui::TextEditor editor(&host);
    editor.setLineWrapMode(QTextEdit::WidgetWidth);
    editor.setPlainText(QStringLiteral("NoteX ").repeated(80));
    editor.resize(800, 350);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));

    editor.setInteractiveResizeActive(true);
    // Внутри одного прохода обработки событий могут прийти несколько размеров подряд.
    for (const int width : {700, 500, 750, 510}) {
        editor.resize(width, 350);
        QCOMPARE(qRound(editor.document()->pageSize().width()), editor.viewport()->width());
        QCOMPARE(editor.verticalScrollBar()->pageStep(), editor.viewport()->height());
    }
    editor.setInteractiveResizeActive(false);
}

void TextEditorTests::interactiveResizeUpdatesActiveWrappedLayout() {
#ifndef Q_OS_WIN
    QSKIP("Проверка системного изменения размера относится к Windows.");
#else
    notex::ui::MainWindow window;
    notex::ui::DocumentView* hiddenDocument = window.addUntitledDocument();
    notex::ui::TextEditor* hiddenEditor = hiddenDocument->editor();
    hiddenEditor->setPlainText(QString(20000, QLatin1Char('y')));
    hiddenEditor->setLineWrapMode(QTextEdit::WidgetWidth);
    notex::ui::DocumentView* activeDocument = window.addUntitledDocument();
    notex::ui::TextEditor* editor = activeDocument->editor();
    editor->setPlainText(QString(20000, QLatin1Char('x')));
    editor->setLineWrapMode(QTextEdit::WidgetWidth);
    // Оставляем место для увеличения и на экране с масштабом 200%.
    window.resize(780, 420);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const auto visualLineCount = [](notex::ui::TextEditor* target) {
        const QTextBlock block = target->document()->firstBlock();
        const QTextLayout* layout = block.isValid() ? block.layout() : nullptr;
        return layout ? layout->lineCount() : 0;
    };

    window.activateDocument(hiddenDocument);
    QTRY_COMPARE(qRound(hiddenEditor->document()->pageSize().width()),
                 hiddenEditor->viewport()->width());
    QTRY_VERIFY(visualLineCount(hiddenEditor) > 1);
    window.activateDocument(activeDocument);
    QTRY_COMPARE(qRound(editor->document()->pageSize().width()), editor->viewport()->width());
    QTRY_VERIFY(visualLineCount(editor) > 1);

    QStatusBar* statusBar = window.findChild<QStatusBar*>(QStringLiteral("statusBar"));
    auto* documentArea = window.findChild<QStackedWidget*>(QStringLiteral("documentArea"));
    QVERIFY(statusBar != nullptr);
    QVERIFY(documentArea != nullptr);

    const QSizeF originalPageSize = editor->document()->pageSize();
    const QSizeF hiddenPageSize = hiddenEditor->document()->pageSize();
    const int originalVisualLineCount = visualLineCount(editor);
    const int hiddenVisualLineCount = visualLineCount(hiddenEditor);
    const int originalViewportWidth = editor->viewport()->width();
    const int originalVerticalPageStep = editor->verticalScrollBar()->pageStep();
    const int originalVerticalScrollBarHeight = editor->verticalScrollBar()->height();
    const HWND handle = reinterpret_cast<HWND>(window.winId());
    SendMessageW(handle, WM_ENTERSIZEMOVE, 0, 0);
    QCOMPARE(editor->lineWrapMode(), QTextEdit::WidgetWidth);
    QCOMPARE(hiddenEditor->lineWrapMode(), QTextEdit::WidgetWidth);

    RECT oldWindowRect{};
    QVERIFY(GetWindowRect(handle, &oldWindowRect) != FALSE);
    WINDOWPOS changingPosition{};
    changingPosition.hwnd = handle;
    changingPosition.x = oldWindowRect.left - 40;
    changingPosition.y = oldWindowRect.top - 30;
    changingPosition.cx = oldWindowRect.right - oldWindowRect.left + 40;
    changingPosition.cy = oldWindowRect.bottom - oldWindowRect.top + 30;
    changingPosition.flags = SWP_NOZORDER | SWP_NOACTIVATE;
    QVERIFY(SetWindowPos(handle, nullptr, changingPosition.x, changingPosition.y,
                         changingPosition.cx, changingPosition.cy,
                         changingPosition.flags) != FALSE);
    QCOMPARE(window.size(), window.windowHandle()->size());
    QCOMPARE(window.geometry().topLeft(), window.windowHandle()->position());
    QVERIFY(editor->viewport()->width() != originalViewportWidth);
    QVERIFY(editor->verticalScrollBar()->height() != originalVerticalScrollBarHeight);
    QCOMPARE(editor->lineWrapMode(), QTextEdit::WidgetWidth);
    QTRY_COMPARE_WITH_TIMEOUT(qRound(editor->document()->pageSize().width()),
                              editor->viewport()->width(), 500);
    QTRY_COMPARE_WITH_TIMEOUT(editor->verticalScrollBar()->pageStep(), editor->viewport()->height(),
                              500);
    QTRY_VERIFY_WITH_TIMEOUT(visualLineCount(editor) != originalVisualLineCount, 500);
    QVERIFY(editor->document()->pageSize() != originalPageSize);
    QVERIFY(editor->verticalScrollBar()->pageStep() != originalVerticalPageStep);
    QCOMPARE(hiddenEditor->document()->pageSize(), hiddenPageSize);
    QCOMPARE(visualLineCount(hiddenEditor), hiddenVisualLineCount);
    const QRect documentGeometry(documentArea->mapTo(&window, QPoint()), documentArea->size());
    const QRect statusGeometry(statusBar->mapTo(&window, QPoint()), statusBar->size());
    QVERIFY(!documentGeometry.intersects(statusGeometry));
    QCOMPARE(statusGeometry.bottom(), window.rect().bottom());

    const QSize topCornerSize = window.size();
    const int firstLiveVisualLineCount = visualLineCount(editor);
    QVERIFY(SetWindowPos(handle, nullptr, changingPosition.x, changingPosition.y,
                         changingPosition.cx + 30, changingPosition.cy + 20,
                         changingPosition.flags) != FALSE);
    QCOMPARE(window.size(), window.windowHandle()->size());
    QVERIFY(window.size() != topCornerSize);
    QTRY_COMPARE_WITH_TIMEOUT(qRound(editor->document()->pageSize().width()),
                              editor->viewport()->width(), 500);
    QTRY_VERIFY_WITH_TIMEOUT(visualLineCount(editor) != firstLiveVisualLineCount, 500);
    const QRect bottomStatusGeometry(statusBar->mapTo(&window, QPoint()), statusBar->size());
    QCOMPARE(bottomStatusGeometry.bottom(), window.rect().bottom());
    QCOMPARE(hiddenEditor->document()->pageSize(), hiddenPageSize);
    QCOMPARE(visualLineCount(hiddenEditor), hiddenVisualLineCount);

    const int beforeFinalMoveVisualLineCount = visualLineCount(editor);
    QVERIFY(SetWindowPos(handle, nullptr, changingPosition.x, changingPosition.y,
                         changingPosition.cx + 50, changingPosition.cy + 25,
                         changingPosition.flags) != FALSE);
    QVERIFY(SetWindowPos(handle, nullptr, changingPosition.x, changingPosition.y,
                         changingPosition.cx + 70, changingPosition.cy + 35,
                         changingPosition.flags) != FALSE);
    QCOMPARE(window.size(), window.windowHandle()->size());
    const int finalViewportWidth = editor->viewport()->width();
    const int finalViewportHeight = editor->viewport()->height();
    SendMessageW(handle, WM_EXITSIZEMOVE, 0, 0);
    QTRY_COMPARE(editor->lineWrapMode(), QTextEdit::WidgetWidth);
    QTRY_COMPARE_WITH_TIMEOUT(qRound(editor->document()->pageSize().width()), finalViewportWidth,
                              500);
    QTRY_COMPARE_WITH_TIMEOUT(editor->verticalScrollBar()->pageStep(), finalViewportHeight, 500);
    QTRY_VERIFY_WITH_TIMEOUT(visualLineCount(editor) != beforeFinalMoveVisualLineCount, 500);
    QCOMPARE(hiddenEditor->document()->pageSize(), hiddenPageSize);
    QCOMPARE(visualLineCount(hiddenEditor), hiddenVisualLineCount);
#endif
}

QTEST_MAIN(TextEditorTests)

#include "text_editor_tests.moc"
