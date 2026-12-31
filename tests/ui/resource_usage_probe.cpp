// Сравнение ресурсов на одной машине: реальные страницы, вкладки и собственный большой файл.
// Запускается явно, отдельно от CTest; память измеряется без принудительной очистки working set.
#include "application/application_controller.h"
#include "application/application_coordinator.h"
#include "ui/appearance_color_settings.h"
#include "ui/application_palette.h"
#include "ui/corner_radius_settings.h"
#include "ui/document_printing.h"
#include "ui/document_view.h"
#include "ui/in_app_message_dialog.h"
#include "ui/logical_pixel_font.h"
#include "ui/logical_pixel_font_editor.h"
#include "ui/main_window.h"
#include "ui/settings_controls.h"
#include "ui/settings_page.h"
#include "ui/text_editor.h"
#include "ui/title_bar.h"

#include <QAbstractEventDispatcher>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFontDatabase>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPageSize>
#include <QPointer>
#include <QScrollBar>
#include <QStyleFactory>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QThread>
#include <QTimer>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <numeric>

#ifdef Q_OS_WIN
#include <QAbstractNativeEventFilter>
#include <qt_windows.h>

#include <psapi.h>
#endif

using namespace notex::ui;

namespace {
class EventCounts final : public QObject {
  public:
    int awake = 0;
    int timers = 0;
    int paints = 0;
    int activationChanges = 0;

    bool eventFilter(QObject* object, QEvent* event) override {
        timers += event->type() == QEvent::Timer;
        paints += event->type() == QEvent::Paint;
        activationChanges += event->type() == QEvent::ActivationChange && object->isWidgetType() &&
                             static_cast<QWidget*>(object)->isWindow();
        return false;
    }
};

// В отличие от qWait не будит поток для периодической обработки событий.
void runLoop(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms, Qt::PreciseTimer, &loop, &QEventLoop::quit);
    loop.exec();
}

qreal cpuMs() {
#ifdef Q_OS_WIN
    FILETIME creation{}, exit{}, kernel{}, user{};
    if (GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) {
        const auto ticks = [](FILETIME value) {
            return (quint64(value.dwHighDateTime) << 32) | value.dwLowDateTime;
        };
        return (ticks(kernel) + ticks(user)) / 10000.0;
    }
#endif
    return -1;
}

void flush() {
    for (int i = 0; i < 3; ++i) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

void sample(const char* phase, MainWindow& window) {
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS_EX memory{};
    DWORD handles = 0;
    GetProcessHandleCount(GetCurrentProcess(), &handles);
    if (K32GetProcessMemoryInfo(GetCurrentProcess(),
                                reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
                                sizeof(memory)))
        qInfo() << "MEMORY_MB" << phase << "private" << memory.PrivateUsage / 1048576.0 << "working"
                << memory.WorkingSetSize / 1048576.0 << "peak_commit"
                << memory.PeakPagefileUsage / 1048576.0 << "peak_working"
                << memory.PeakWorkingSetSize / 1048576.0 << "handles" << handles << "gdi"
                << GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) << "user"
                << GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
#endif
    int activeTimers = 0;
    for (auto* timer : window.findChildren<QTimer*>())
        activeTimers += timer->isActive();
    qInfo() << "OBJECTS" << phase << "widgets" << window.findChildren<QWidget*>().size()
            << "active_child_qtimers" << activeTimers << "children"
            << window.findChildren<QObject*>().size() << "all_widgets"
            << QApplication::allWidgets().size();
}

template <class Action> void measure(const char* name, Action action, bool drain = true) {
    EventCounts counts;
    qApp->installEventFilter(&counts);
    QObject::connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake,
                     &counts, [&] { ++counts.awake; });
    QElapsedTimer elapsed;
    const qreal cpu = cpuMs();
    elapsed.start();
    action();
    if (drain)
        flush();
    const qreal cpuAfter = cpuMs();
    const auto wall = elapsed.nsecsElapsed() / 1000000.0;
    const auto used = cpu >= 0 && cpuAfter >= 0 ? cpuAfter - cpu : -1;
    const int cores = QThread::idealThreadCount();
    qInfo() << "TIME" << name << "wall_ms" << wall << "cpu_ms" << used << "cpu_pct"
            << (used >= 0 && cores > 0 && wall > 0 ? 100 * used / wall / cores : -1) << "awake"
            << counts.awake << "timers" << counts.timers << "paints" << counts.paints
            << "activation_changes" << counts.activationChanges;
}

void idleMinute(MainWindow& window, const char* name, bool activate = true) {
    if (activate) {
        window.activateWindow();
#ifdef Q_OS_WIN
        const auto current = GetCurrentThreadId();
        const auto foreground = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
        const bool attached =
            foreground && foreground != current && AttachThreadInput(current, foreground, TRUE);
        SetForegroundWindow(reinterpret_cast<HWND>(window.winId()));
        if (attached)
            AttachThreadInput(current, foreground, FALSE);
#endif
        window.activeDocument()->editor()->setFocus();
    }
    runLoop(1000);
    qInfo() << "STATE" << name << "active" << window.isActiveWindow() << "minimized"
            << window.isMinimized() << "tabs" << window.documentCount() << "editor_focus"
            << window.activeDocument()->editor()->hasFocus();
    // Запас на округление системного времени срабатывания до миллисекунд.
    measure(name, [] { runLoop(60100); }, false);
}

void auditTabs(MainWindow& window, bool longIdle) {
    window.activateWindow();
    window.activeDocument()->editor()->setFocus();
    if (longIdle) {
        idleMinute(window, "active_1");
        QWidget other;
        other.setWindowTitle(QStringLiteral("NoteX — проверка неактивного окна"));
        other.show();
        other.activateWindow();
        idleMinute(window, "inactive_1", false);
        window.showMinimized();
        idleMinute(window, "minimized_1", false);
        window.showNormal();
        other.hide();
        window.activateWindow();
    }
    for (int count : {1, 10, 40}) {
        measure(count == 1    ? "type_1"
                : count == 10 ? "type_10"
                              : "type_40",
                [&] {
                    while (window.documentCount() < count) {
                        window.addUntitledDocument();
                        flush();
                    }
                    for (int i = 0; i < 200; ++i) {
                        if (i % 5 == 0)
                            window.activateDocument(i / 5 % count);
                        window.activeDocument()->editor()->insertPlainText(QStringLiteral("x"));
                        flush();
                    }
                });
        if (longIdle && count > 1)
            idleMinute(window, count == 10 ? "active_10" : "active_40");
    }
    while (window.documentCount() > 1)
        window.removeDocument(window.activeDocument());
    window.activeDocument()->editor()->clear();
    flush();
}

#ifdef Q_OS_WIN
// Отдельный прогон без записи содержимого сообщений. Для контроля сначала
// измеряем пустое окно Qt в таком же окружении, без виджетов NoteX.
class NativeEvents final : public QAbstractNativeEventFilter {
  public:
    bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override {
        if (type == QByteArrayLiteral("windows_generic_MSG"))
            ++messages[static_cast<const MSG*>(message)->message];
        return false;
    }

    void observe(QWidget& window, const char* name) {
        window.showMinimized();
        runLoop(1000);
        messages.clear();
        qApp->installNativeEventFilter(this);
        measure(name, [] { runLoop(60100); }, false);
        qApp->removeNativeEventFilter(this);
        qInfo() << "WIN_MESSAGES" << name << messages;
    }

  private:
    QMap<UINT, int> messages;
};
#endif

void idle(const char* name) {
    QTest::qWait(300); // Окончание обычных переходов до измерения простоя.
    measure(name, [] { QTest::qWait(2000); });
}

// Каждый размер запускается отдельно: системные пики относятся ко всему времени жизни процесса.
int auditMemory(MainWindow& window, notex::application::ApplicationController& controller,
                const QString& mode) {
    const auto observe = [&](const QByteArray& phase) {
        flush();
        sample(phase.constData(), window);
    };
    observe("startup");
    idle("idle");
    observe("idle");
    if (mode == QStringLiteral("themes")) {
        for (int i = 1; i <= 200; ++i) {
            setApplicationThemeMode(*qApp, i % 2 ? ApplicationThemeMode::Dark
                                                 : ApplicationThemeMode::Light);
            flush();
            if (i % 20 == 0)
                observe("theme_" + QByteArray::number(i));
        }
    } else if (mode == QStringLiteral("cycles")) {
        for (const int total : {10, 40, 100}) {
            while (window.documentCount() < total) {
                window.addUntitledDocument();
                flush();
            }
            observe("tabs_" + QByteArray::number(total));
        }
        while (window.documentCount() > 1)
            window.documentCloseRequested(window.activeDocument());
        observe("tabs_closed");
        notex::application::ApplicationCoordinator coordinator;
        for (int i = 1; i <= 5; ++i) {
            for (int j = 0; j < 3; ++j)
                coordinator.createWindow();
            observe("windows_" + QByteArray::number(i));
            while (coordinator.windowCount()) {
                if (!coordinator.lastActiveWindow()->close())
                    return 5;
                flush();
            }
            observe("windows_closed_" + QByteArray::number(i));
        }
        auto* menu = window.findChild<QMenu*>(QStringLiteral("statusEncodingMenu"));
        for (int i = 1; i <= 60; ++i) {
            menu->popup(window.mapToGlobal(QPoint(50, 50)));
            flush();
            menu->hide();
            window.findChild<QAction*>(QStringLiteral("replaceAction"))->trigger();
            flush();
            window.findChild<FindReplaceDialog*>()->hide();
            QTimer::singleShot(20, &window, [&window] {
                if (auto* dialog = window.findChild<InAppMessageDialog*>())
                    QTest::keyClick(dialog, Qt::Key_Escape);
            });
            (void)window.askAboutUnsavedChanges();
            setApplicationThemeMode(*qApp, i % 2 ? ApplicationThemeMode::Dark
                                                 : ApplicationThemeMode::Light);
            setInterfaceTextColor(*qApp, QColor(i, 100, 150));
            window.activeDocument()->editor()->setFont(defaultSegoeFont(14 + i % 5));
            flush();
            if (i % 10 == 0)
                observe("ui_" + QByteArray::number(i));
        }
    } else if (mode == QStringLiteral("edit") || mode == QStringLiteral("search") ||
               mode == QStringLiteral("print") || mode == QStringLiteral("preview")) {
        auto* view = window.addUntitledDocument();
        auto* editor = view->editor();
        const int rows = mode == QStringLiteral("edit")     ? 100000
                         : mode == QStringLiteral("search") ? 250
                                                            : 10000;
        measure("paste", [&] {
            editor->insertPlainText(
                QStringLiteral("alpha beta gamma 0123456789 abcdefghijklmnopqrstuvwxyz\n")
                    .repeated(rows));
        });
        observe("pasted");
        if (mode == QStringLiteral("edit")) {
            editor->selectAll();
            editor->textCursor().removeSelectedText();
            observe("deleted");
            editor->undo();
            observe("undo");
            editor->redo();
            observe("redo");
        } else if (mode == QStringLiteral("search")) {
            for (int i = 1; i <= 10; ++i) {
                editor->setSearchHighlights(QStringLiteral("a"), false, false);
                observe("matches_" + QByteArray::number(i));
                editor->clearSearchHighlights();
                observe("cleared_" + QByteArray::number(i));
            }
        } else {
            for (int i = 1; i <= 3; ++i) {
                const bool waitForPage = mode == QStringLiteral("preview");
                bool observed = false;
                QTimer close;
                QElapsedTimer elapsed;
                elapsed.start();
                QObject::connect(&close, &QTimer::timeout, &window, [&] {
                    auto* dialog = window.findChild<InAppMessageDialog*>();
                    if (!dialog || !dialog->isActive())
                        return;
                    auto* sheet = dialog->findChild<QWidget*>(QStringLiteral("printSheet"));
                    observed = !waitForPage || (sheet && sheet->isVisible());
                    if (!observed && elapsed.elapsed() < 30000)
                        return;
                    close.stop();
                    if (waitForPage && observed)
                        qInfo() << "PREVIEW_MS" << elapsed.nsecsElapsed() / 1e6;
                    sample(observed ? "preview" : "no_preview", window);
                    QTest::keyClick(dialog, Qt::Key_Escape);
                });
                if (waitForPage)
                    close.setTimerType(Qt::PreciseTimer);
                close.start(waitForPage ? 10 : 400);
                window.findChild<QAction*>(QStringLiteral("printAction"))->trigger();
                if (!observed)
                    return 10;
                observe("preview_closed");
            }
        }
        window.removeDocument(view);
        observe("document_closed");
    } else {
        const bool repeat = mode == QStringLiteral("lines");
        const int mib = repeat ? 1 : mode.toInt();
        if (mib != 1 && mib != 10 && mib != 50 && mib != 100)
            return 6;
        QTemporaryDir directory;
        if (!directory.isValid())
            return 2;
        const auto path = directory.filePath(QStringLiteral("audit.txt"));
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return 3;
        const auto line = QByteArray("alpha beta gamma 0123456789 abcdefghijklmnopqrstuvwxyz ")
                              .repeated(5)
                              .left(254) +
                          "\r\n";
        const auto batch = line.repeated(256);
        for (int i = 0; i < mib * 16; ++i)
            if (file.write(batch) != batch.size())
                return 4;
        file.close();
        for (int i = 1; i <= (repeat ? 100 : 1); ++i) {
            measure("open", [&] { controller.handleExternalLaunch({path}); });
            QPointer<DocumentView> view = window.activeDocument();
            if (view->editor()->document()->blockCount() != mib * 4096 + 1)
                return 7;
            if (!repeat) {
                observe("opened");
                QTest::qWait(1000);
                observe("settled");
                view->editor()->insertPlainText(QStringLiteral("x"));
                measure("save", [&] { window.saveRequested(); });
                if (view->isModified() || file.size() != mib * 1048576 + 1)
                    return 8;
                observe("saved");
            }
            window.documentCloseRequested(view);
            flush();
            if (view)
                return 9;
            if (!repeat || i % 10 == 0)
                observe("closed_" + QByteArray::number(i));
        }
    }
    idle("final_idle");
    observe("final");
    return 0;
}

// Один процесс на сочетание размера, режима переноса и редактора, чтобы память
// предыдущего документа и накопленная история не влияли на следующий замер.
int editorBench(const QStringList& args) {
    if (args.size() != 5 && args.size() != 6)
        return 2;
    const int fontPixels = args.size() == 6 ? args.at(5).toInt() : 16;
    if (fontPixels < 1)
        return 2;
    const bool native = args.at(2) == QStringLiteral("qt");
    const bool wrap = args.at(4) == QStringLiteral("wrap");
    const bool mixed = args.at(3) == QStringLiteral("mixed");
    const bool longLine = mixed || args.at(3) == QStringLiteral("long");
    bool ok = false;
    const int lines = args.at(3).toInt(&ok);
    if ((!ok && !longLine) || lines < 0 || (!native && args.at(2) != QStringLiteral("notex")) ||
        (!wrap && args.at(4) != QStringLiteral("nowrap")))
        return 2;
    const bool clipboard = QGuiApplication::platformName() == QStringLiteral("offscreen");
    if (clipboard)
        QApplication::clipboard()->setText(QStringLiteral("test"));
    std::unique_ptr<QWidget> surface;
    DocumentView* view = nullptr;
    QTextEdit* edit = nullptr;
    if (native) {
        edit = new QTextEdit;
        surface.reset(edit);
        edit->setAcceptRichText(false);
    } else {
        auto* window = new MainWindow;
        surface.reset(window);
        if (!window->activeDocument())
            window->addUntitledDocument();
        view = window->activeDocument();
        edit = view->editor();
    }
    edit->setFont(defaultSegoeFont(fontPixels));
    edit->setLineWrapMode(wrap ? QTextEdit::WidgetWidth : QTextEdit::NoWrap);
    surface->resize(1100, 760);
    surface->show();
    edit->setFocus();
    if (!QTest::qWaitForWindowExposed(surface.get()))
        return 1;
    const auto line = QStringLiteral("alpha бета 123");
    if (longLine)
        edit->setPlainText(
            (mixed ? line + u' ' : QStringLiteral("alpha beta 123 ")).repeated(10000));
    else if (lines)
        edit->setPlainText((line + u'\n').repeated(lines - 1) + line);
    if (view)
        view->setModified(false);
    auto* doc = edit->document();
    const auto position = [&](int pos, bool select = false) {
        auto cursor = edit->textCursor();
        cursor.setPosition(pos, select ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
        edit->setTextCursor(cursor);
    };
    const int end = doc->characterCount() - 1;
    position(end);
    flush();
    qInfo() << "GEOMETRY" << doc->blockCount() << doc->size() << edit->cursorRect()
            << edit->viewport()->size() << QThread::idealThreadCount() << "font_px" << fontPixels;
    if (view) {
        const int expected = longLine ? 30000 : 3 * lines;
        QElapsedTimer timeout;
        timeout.start();
        while (view->wordCount() != expected) {
            view->refreshTextStatistics();
            if (timeout.hasExpired(60000))
                return 3;
        }
    }
    const auto bench = [&](const char* name, int count, auto action) {
        flush();
        QList<double> times;
        times.reserve(count);
        EventCounts events;
        qApp->installEventFilter(&events);
        const auto start = cpuMs();
        QElapsedTimer timer;
        for (int i = 0; i < count; ++i) {
            timer.start();
            action(i);
            flush();
            times.append(timer.nsecsElapsed() / 1e6);
        }
        const auto cpu = cpuMs() - start;
        qApp->removeEventFilter(&events);
        std::sort(times.begin(), times.end());
        const double total = std::accumulate(times.begin(), times.end(), 0.0);
        double memory = -1;
#ifdef Q_OS_WIN
        PROCESS_MEMORY_COUNTERS_EX info{};
        if (K32GetProcessMemoryInfo(GetCurrentProcess(),
                                    reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&info),
                                    sizeof(info)))
            memory = info.PrivateUsage / 1048576.0;
#endif
        qInfo().noquote() << "BENCH" << args.mid(2, 3).join(u' ') << name << count << total / count
                          << times.at((95 * count - 1) / 100) << times.last() << total
                          << (start < 0 ? -1 : cpu) << memory << events.paints;
    };
    const int count = mixed || lines >= 1000000 ? 3 : lines >= 100000 || longLine ? 20 : 40;
    const auto key = [&](Qt::Key k) { QTest::keyClick(edit, k); };
    for (const int pos : {0, end / 2, end}) {
        position(pos);
        const char* name = pos == 0 ? "start" : pos == end ? "end" : "middle";
        bench(name, count, [&](int) { key(Qt::Key_X); });
        bench(pos == 0     ? "backspace"
              : pos == end ? "erase_end"
                           : "erase_middle",
              count, [&](int) { key(Qt::Key_Backspace); });
        if (doc->characterCount() != end + 1)
            return 4;
        if (!end)
            break;
    }
    if (mixed)
        return 0;
    bench("split_join", std::min(count, 5), [&](int) {
        key(Qt::Key_Return);
        flush();
        key(Qt::Key_Backspace);
    });
    if (end) {
        bench("select_all", 1, [&](int) { edit->selectAll(); });
        bench("adjust", std::min(count, 20), [&](int i) { position(end - 1 - i % 2, true); });
        position(0);
        bench("arrows", 20, [&](int i) { key(i % 2 ? Qt::Key_Left : Qt::Key_Right); });
        bench("mouse", 10, [&](int i) {
            QTest::mouseClick(edit->viewport(), Qt::LeftButton, Qt::NoModifier,
                              QPoint(25 + i * 5, 10 + i * 10));
        });
        bench("goto", 3, [&](int i) {
            edit->setTextCursor(
                QTextCursor(doc->findBlockByNumber(i % 2 ? 0 : doc->blockCount() / 2)));
            edit->ensureCursorVisible();
        });
        auto* bar = edit->verticalScrollBar();
        bench("scroll", 20, [&](int i) { bar->setValue((i + 1) * 80); });
    }
    position(end);
    const auto bulk = (line + u'\n').repeated(10000);
    bench("insert_10k", 1, [&](int) { edit->insertPlainText(bulk); });
    bench("undo", 1, [&](int) { edit->undo(); });
    bench("redo", 1, [&](int) { edit->redo(); });
    // Внеэкранная платформа Qt хранит буфер в процессе и не меняет буфер пользователя.
    if (clipboard) {
        position(end);
        position(doc->characterCount() - 1, true);
        bench("copy", 1, [&](int) {
            if (view)
                view->editor()->copy();
            else
                edit->copy();
        });
        bench("cut", 1, [&](int) { edit->cut(); });
        bench("paste", 1, [&](int) { edit->paste(); });
    }
    if (lines == 10000) {
        bench("zoom", 1, [&](int) { edit->zoomIn(); });
        bench("font", 1, [&](int) {
            QFont font(QStringLiteral("Consolas"));
            font.setPixelSize(18);
            edit->setFont(font);
        });
        bench("wrap_toggle", 1, [&](int) {
            edit->setLineWrapMode(wrap ? QTextEdit::NoWrap : QTextEdit::WidgetWidth);
        });
        bench("rtl", 1, [&](int) {
            if (view) {
                view->editor()->setTextDirection(Qt::RightToLeft);
            } else {
                auto options = doc->defaultTextOption();
                options.setTextDirection(Qt::RightToLeft);
                doc->setDefaultTextOption(options);
                edit->setLayoutDirection(Qt::RightToLeft);
            }
        });
    }
    return 0;
}

void compareEditorTyping() {
    const auto text =
        QStringLiteral("alpha beta gamma delta 0123456789 abcdefghijklmnopqrstuvwxyz\n")
            .repeated(100000);
    const auto exercise = [&](QTextEdit* editor, QWidget* surface, const char* name) {
        editor->setFont(defaultSegoeFont(16));
        editor->setPlainText(text);
        surface->resize(1000, 650);
        surface->show();
        flush();
        QTest::qWait(500);
        qreal insertionMs = 0;
        measure(name, [&] {
            for (int i = 0; i < 20; ++i) {
                QElapsedTimer timer;
                timer.start();
                editor->insertPlainText(QStringLiteral("word "));
                insertionMs += timer.nsecsElapsed() / 1000000.0;
                QTest::qWait(300);
            }
        });
        qInfo() << "INSERT_CALLS_MS" << name << insertionMs;
    };
    {
        QTextEdit editor;
        exercise(&editor, &editor, "qt_text_edit");
    }
    {
        TextEditor editor;
        exercise(&editor, &editor, "notex_text_editor");
    }
    {
        DocumentView document(QStringLiteral("typing"));
        exercise(document.editor(), &document, "notex_document_view");
    }
}
} // namespace

static int interactionAudit() {
    notex::application::ApplicationCoordinator coordinator;
    const auto timed = [](const char* name, auto action) {
        QElapsedTimer timer;
        timer.start();
        action();
        flush();
        const auto elapsed = timer.nsecsElapsed();
        std::printf("ACTION %s %.4f\n", name, elapsed / 1e6);
        std::fflush(stdout);
    };
    MainWindow* window = nullptr;
    timed("first_window", [&] { window = coordinator.createWindow(); });
    auto* editor = window->activeDocument()->editor();
    timed("first_key", [&] { QTest::keyClick(editor, Qt::Key_A); });
    if (editor->toPlainText() != QStringLiteral("a"))
        return 2;
    editor->undo();
    flush();
    sample("ready", *window);
    auto* tabs = window->findChild<QTabBar*>();
    auto* menu = window->findChild<QMenu*>(QStringLiteral("statusEncodingMenu"));
    auto* replace = window->findChild<QAction*>(QStringLiteral("replaceAction"));
    if (!tabs || !menu || !replace)
        return 3;
    for (int i = 0; i < 10; ++i)
        timed("new_tab", [&] { window->newRequested(); });
    if (window->documentCount() != 11)
        return 8;
    for (int i = 0; i < 20; ++i)
        timed("switch_tab", [&] { window->activateDocument(i % 10); });
    for (int i = 0; i < 8; ++i)
        timed("move_tab", [&] { tabs->moveTab(i % 2, 1 - i % 2); });
    for (int i = 0; i < 4; ++i) {
        MainWindow* other = nullptr;
        timed("new_window", [&] { other = coordinator.createWindow(); });
        timed("activate_window", [&] {
            window->raise();
            window->activateWindow();
        });
        timed("activate_window", [&] {
            other->raise();
            other->activateWindow();
        });
        timed("transfer", [&] { window->transferDocument(window->activeDocument(), *other); });
        timed("merge", [&] { other->mergeDocumentsInto(*window, 0); });
        timed("close_window", [&] { other->close(); });
    }
    while (window->documentCount() > 1)
        timed("close_tab", [&] { window->documentCloseRequested(window->activeDocument()); });
    auto* title = window->findChild<TitleBar*>();
    auto* font = window->findChild<QAction*>(QStringLiteral("fontAction"));
    if (!title || !font)
        return 6;
    for (int i = 0; i < 6; ++i) {
        timed(i ? "menu" : "first_menu", [&] { menu->popup(window->mapToGlobal(QPoint(50, 50))); });
        menu->hide();
        flush();
        timed(i ? "commands" : "first_commands",
              [&] { title->commandMenu().popup(window->mapToGlobal(QPoint(60, 60))); });
        title->commandMenu().hide();
        flush();
        timed(i ? "context" : "first_context", [&] {
            QTimer::singleShot(0, window, [window] {
                if (auto* popup = window->findChild<QMenu*>(QStringLiteral("editorContextMenu"))) {
                    popup->repaint();
                    popup->close();
                }
            });
            window->activeDocument()->editor()->customContextMenuRequested(QPoint(30, 30));
        });
        timed(i ? "dialog" : "first_dialog", [&] {
            QTimer::singleShot(0, window, [window] {
                if (auto* dialog = window->findChild<InAppMessageDialog*>()) {
                    dialog->repaint();
                    QTest::keyClick(dialog, Qt::Key_Escape);
                }
            });
            (void)window->askAboutUnsavedChanges();
        });
        timed(i ? "replace" : "first_replace", [&] { replace->trigger(); });
        window->findChild<FindReplaceDialog*>()->hide();
        flush();
        timed(i ? "settings" : "first_settings", [&] { window->showSettingsPage(); });
        auto* list = window->findChild<QListWidget*>(QStringLiteral("settingsCategoryList"));
        auto* search = window->findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
        if (!list || list->count() < 2 || !search)
            return 4;
        timed("category", [&] { list->setCurrentRow(1); });
        timed("category_back", [&] { list->setCurrentRow(0); });
        timed("search", [&] { search->setText(QStringLiteral("шрифт")); });
        timed("refine_search", [&] { search->setText(QStringLiteral("шрифт ре")); });
        timed("repeat_search", [&] { search->setText(QStringLiteral("шрифт")); });
        timed("clear_search", [&] { search->clear(); });
        timed("close_settings", [&] { window->returnToEditor(); });
    }
    for (int i = 0; i < 3; ++i) {
        timed(i ? "font_picker" : "first_font_picker", [&] { font->trigger(); });
        window->returnToEditor();
        flush();
    }
    auto* second = coordinator.createWindow();
    flush();
    for (int i = 0; i < 6; ++i) {
        timed("theme", [&] {
            setApplicationThemeMode(*qApp, i % 2 ? ApplicationThemeMode::Light
                                                 : ApplicationThemeMode::Dark);
        });
        timed("status_color", [&] {
            setAppearanceColor(*qApp, AppearanceColorRole::StatusBarHighlight, QColor(i, 100, 150));
        });
        timed("command_color", [&] {
            setAppearanceColor(*qApp, AppearanceColorRole::CommandBarSeparator,
                               QColor(i, 100, 150));
        });
        timed("radius", [&] { setCornerRadius(*qApp, CornerRadiusRole::ZoomMenu, 4 + i); });
        timed("font",
              [&] { window->activeDocument()->editor()->setFont(defaultSegoeFont(14 + i % 3)); });
    }
    auto* choose = second->findChild<QAction*>(QStringLiteral("interfaceFontAction"));
    if (!choose)
        return 9;
    choose->trigger();
    flush();
    auto* picker = second->findChild<LogicalPixelFontEditor*>();
    if (!picker)
        return 10;
    auto selected = picker->currentFont();
    for (int i = 0; i < 4; ++i) {
        selected.setPixelSize(14 + i % 2);
        timed("interface_font", [&] { picker->appearanceChanged(selected, QColor(i, 100, 150)); });
        timed("interface_color", [&] { picker->appearanceChanged(selected, QColor(i, 120, 130)); });
    }
    second->returnToEditor();
    flush();
    timed("close_all", [&] { QApplication::closeAllWindows(); });
    PrintJob job;
    job.font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    job.layout =
        QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(10, 10, 10, 10));
    const auto row = QStringLiteral("alpha beta gamma 0123456789 abcdefghijklmnopqrstuvwxyz\n");
    QString varied;
    for (int i = 0; i < 10000; ++i)
        varied += QString::number(i) + row;
    for (int i = 0; i < 2; ++i) {
        job.texts = {i ? row.repeated(10000) : varied};
        timed(i ? "print_repeated" : "print_varied", [&] { job.paginate(); });
        if (job.pages.isEmpty())
            return 7;
    }
    return coordinator.windowCount() == 0 ? 0 : 5;
}

int main(int argc, char** argv) {
    configureApplicationTextRasterization();
    QApplication application(argc, argv);
    application.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    application.setQuitOnLastWindowClosed(false);
    registerApplicationFonts();
    applyLogicalPixelApplicationFont(application);
    applyApplicationPalette(application);
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& message) {
        const auto line = message.toUtf8();
        std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stderr);
        std::fputc('\n', stderr);
        std::fflush(stderr);
    });
    if (application.arguments().contains(QStringLiteral("--interaction-audit")))
        return interactionAudit();
    if (application.arguments().contains(QStringLiteral("--editor-bench")))
        return editorBench(application.arguments());
    if (application.arguments().contains(QStringLiteral("--compare-editors"))) {
        compareEditorTyping();
        return 0;
    }

#ifdef Q_OS_WIN
    const bool nativeAudit = application.arguments().contains(QStringLiteral("--idle-events"));
    if (nativeAudit) {
        QWidget control;
        NativeEvents().observe(control, "qt_minimized");
    }
#endif
    MainWindow window;
    notex::application::ApplicationController controller(window);
    controller.initialize({});
    window.resize(1100, 760);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window))
        return 1;
#ifdef Q_OS_WIN
    if (nativeAudit) {
        NativeEvents().observe(window, "notex_minimized");
        return 0;
    }
#endif
    if (application.arguments().contains(QStringLiteral("--memory-audit")))
        return auditMemory(window, controller, application.arguments().last());
    const bool longIdle = application.arguments().contains(QStringLiteral("--cpu-audit"));
    if (longIdle || application.arguments().contains(QStringLiteral("--cpu-actions")))
        auditTabs(window, longIdle);
    idle("editor_idle");
    sample("editor", window);
    measure("40_empty_tabs", [&] {
        for (int i = 0; i < 40; ++i) {
            window.addUntitledDocument();
            flush();
        }
    });
    idle("tabs_idle");
    sample("40_tabs", window);
    measure("close_40_tabs", [&] {
        while (window.documentCount() > 1) {
            window.removeDocument(window.activeDocument());
            flush();
        }
    });
    sample("tabs_closed", window);

    QTemporaryDir directory;
    if (!directory.isValid())
        return 2;
    const auto path = directory.filePath(QStringLiteral("large.txt"));
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return 3;
        const QByteArray line =
            QByteArrayLiteral("NoteX performance sample: alpha beta gamma delta 0123456789 "
                              "abcdefghijklmnopqrstuvwxyz\r\n");
        for (int i = 0; i < 100000; ++i)
            if (file.write(line) != line.size())
                return 4;
    }
    measure("open_8mb_100k_lines", [&] { controller.handleExternalLaunch({path}); });
    sample("large_file", window);
    auto* document = window.activeDocument();
    auto* editor = document->editor();
    QTimer heartbeat;
    QElapsedTimer heartbeatClock;
    qint64 maximumGap = 0;
    heartbeat.setInterval(5);
    QObject::connect(&heartbeat, &QTimer::timeout, &application,
                     [&] { maximumGap = qMax(maximumGap, heartbeatClock.restart()); });
    heartbeatClock.start();
    const bool audit =
        longIdle || application.arguments().contains(QStringLiteral("--cpu-actions"));
    if (!audit)
        heartbeat.start();
    measure("edit_20_times", [&] {
        for (int i = 0; i < 20; ++i) {
            editor->insertPlainText(QStringLiteral("word "));
            runLoop(300);
        }
    });
    heartbeat.stop();
    if (!audit)
        qInfo() << "MAX_UI_GAP_MS" << maximumGap;
    if (audit) {
        measure("scroll_200", [&] {
            auto* bar = editor->verticalScrollBar();
            for (int i = 1; i <= 200; ++i) {
                bar->setValue(i * 80);
                flush();
            }
        });
    }
    editor->moveCursor(QTextCursor::Start);
    measure("large_file_resize_20", [&] {
        editor->setInteractiveResizeActive(true);
        for (int i = 0; i < 20; ++i) {
            window.resize(1000 + i % 2 * 100, 650 + i % 2 * 100);
            flush();
        }
        editor->setInteractiveResizeActive(false);
    });
    // Собственный временный документ можно закрыть без диалога. Снимаем наблюдение
    // через тот же контроллер, который открыл файл.
    document->setModified(false);
    measure("close_large_file", [&] { window.documentCloseRequested(document); });
    sample("large_closed", window);

    measure("settings_open", [&] { window.showSettingsPage(); });
    sample("settings", window);
    auto* page = window.settingsPage();
    measure("settings_sections", [&] {
        page->openSection(page->findChild<SettingsSection*>(
            QStringLiteral("settingsMenuAppearanceButtonSection")));
        page->openSection(
            page->findChild<SettingsSection*>(QStringLiteral("settingsTheme_ПоляSection")));
    });
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"));
    measure("settings_search_first", [&] { search->setText(QStringLiteral("о")); });
    measure("settings_search_20", [&] {
        for (int i = 0; i < 20; ++i) {
            search->setText(i % 2 ? QStringLiteral("цвет") : QStringLiteral("о"));
            flush();
        }
    });
    search->clear();
    measure("font_editor_first",
            [&] { window.findChild<QAction*>(QStringLiteral("fontAction"))->trigger(); });
    sample("font_editor", window);
    auto* family = page->findChild<QComboBox*>(QStringLiteral("fontFamilyComboBox"));
    measure("font_list_first", [&] { family->showPopup(); });
    family->hidePopup();
    measure("font_selection_10", [&] {
        for (int i = 0; i < 10; ++i) {
            family->setCurrentIndex((i * 7) % family->count());
            flush();
        }
    });
    idle("font_idle");
    measure("settings_close", [&] { window.returnToEditor(); });
    sample("settings_closed", window);
    const bool extended = application.arguments().contains(QStringLiteral("--extended"));
    const int fontCycles = extended ? 100 : 10;
    for (int i = 0; i < fontCycles; ++i) {
        window.showSettingsPage();
        window.findChild<QAction*>(QStringLiteral("fontAction"))->trigger();
        flush();
        window.returnToEditor();
        flush();
        if (extended && (i + 1) % 10 == 0) {
            qInfo() << "FONT_CYCLES" << i + 1;
            sample("font_cycles_closed", window);
        }
    }
    sample(extended ? "100_font_cycles_closed" : "10_font_cycles_closed", window);
    if (longIdle)
        idleMinute(window, "return_idle");
    else
        idle("final_idle");
    return 0;
}
