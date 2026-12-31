#include "ui/document_printing.h"

#include "ui/document_view.h"
#include "ui/in_app_message_dialog.h"
#include "ui/main_window.h"
#include "ui/text_editor.h"

#include <QApplication>
#include <QDir>
#include <QEventLoopLocker>
#include <QFontDatabase>
#include <QLocale>
#include <QPainter>
#include <QPrinter>
#include <QPrinterInfo>
#include <QStringTokenizer>
#include <QTextLayout>
#include <QThreadPool>

#include <memory>

namespace notex::ui {

namespace {
// Одна координатная сетка для разметки, экрана и принтера. В пункте четыре единицы.
constexpr int kResolution = 288;

QTextOption lineOptions(const QFont& font) {
    QTextOption options;
    options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    options.setTabStopDistance(4 * QFontMetricsF(font).horizontalAdvance(QLatin1Char(' ')));
    return options;
}

QRect textArea(const PrintJob& job) {
    auto area = job.layout.paintRectPixels(kResolution);
    const int gap = qCeil(QFontMetricsF(job.font).height() * 1.5);
    return area.adjusted(0, job.header.isEmpty() ? 0 : gap, 0, job.footer.isEmpty() ? 0 : -gap);
}

void drawCaption(QPainter& painter, const QRect& area, const PrintJob& job, const QString& pattern,
                 int index, Qt::Alignment edge) {
    if (pattern.isEmpty())
        return;
    QString value;
    Qt::Alignment alignment = Qt::AlignHCenter;
    for (qsizetype i = 0; i < pattern.size(); ++i) {
        if (pattern.at(i) != QLatin1Char('&') || i + 1 == pattern.size()) {
            value += pattern.at(i);
            continue;
        }
        const auto code = pattern.at(++i);
        switch (code.toLower().unicode()) {
        case 'p':
            value += QString::number(index + 1);
            break;
        case 'f':
            value += job.names.value(job.pages.at(index).document);
            break;
        case 'd':
            value += QLocale().toString(job.timestamp.date(), QLocale::ShortFormat);
            break;
        case 't':
            value += job.timestamp.time().toString(QStringLiteral("HH:mm"));
            break;
        case '&':
            value += QLatin1Char('&');
            break;
        case 'l':
            alignment = Qt::AlignLeft;
            break;
        case 'r':
            alignment = Qt::AlignRight;
            break;
        case 'c':
            alignment = Qt::AlignHCenter;
            break;
        default:
            value += QLatin1Char('&');
            value += code;
            break;
        }
    }
    const QFontMetrics metrics(job.font);
    painter.drawText(area, int(alignment | edge) | Qt::TextSingleLine,
                     metrics.elidedText(value, Qt::ElideRight, area.width()));
}

bool sendToPrinter(const PrintJob& job) {
    const auto info = QPrinterInfo::printerInfo(job.printer);
    if (info.isNull())
        return false;
    QPrinter printer(info, QPrinter::HighResolution);
    if (!printer.isValid() || printer.printerName() != job.printer)
        return false;
    printer.setDocName(job.names.size() == 1
                           ? job.names.first()
                           : MainWindow::tr("NoteX — файлов: %1").arg(job.names.size()));
    return job.print(printer);
}
} // namespace

void PrintJob::paginate(const std::atomic_bool* cancelled) {
    pages.clear();
    const auto stopped = [cancelled] {
        return cancelled && cancelled->load(std::memory_order_relaxed);
    };
    if (stopped())
        return;
    font.setPixelSize(11 * kResolution / 72);
    font.setHintingPreference(QFont::PreferNoHinting);
    const QRect body = textArea(*this);
    const int capacity = body.height() / QFontMetrics(font).height();
    if (capacity <= 0 || body.width() <= 0)
        return;
    const auto options = lineOptions(font);
    for (qsizetype doc = 0; doc < texts.size(); ++doc) {
        pages.append(Page{doc, {}});
        const auto append = [&](qsizetype start, int length) {
            if (pages.last().lines.size() == capacity)
                pages.append(Page{doc, {}});
            pages.last().lines.append(Line{start, length});
        };
        qsizetype offset = 0;
        // Снимок неизменяем, ширина и шрифт одинаковы на всех страницах.
        // Для повторяющихся строк достаточно запомнить срез без копии текста.
        QStringView previousSingleLine;
        QTextLayout block;
        block.setFont(font);
        block.setTextOption(options);
        for (const QStringView paragraph : qTokenize(texts.at(doc), QLatin1Char('\n'))) {
            if (stopped()) {
                pages.clear();
                return;
            }
            if (paragraph.isEmpty()) {
                if (offset < texts.at(doc).size())
                    append(offset, 0);
            } else if (paragraph == previousSingleLine) {
                append(offset, static_cast<int>(paragraph.size()));
            } else {
                block.setText(paragraph.toString());
                block.beginLayout();
                while (!stopped()) {
                    auto line = block.createLine();
                    if (!line.isValid())
                        break;
                    line.setLineWidth(body.width());
                    append(offset + line.textStart(), line.textLength());
                }
                block.endLayout();
                if (stopped()) {
                    pages.clear();
                    return;
                }
                if (block.lineCount() == 1 && block.lineAt(0).textLength() == paragraph.size())
                    previousSingleLine = paragraph;
            }
            offset += paragraph.size() + 1;
        }
    }
}

void PrintJob::drawPage(QPainter& painter, int index, const QRectF& target) const {
    const auto& page = pages.at(index);
    const QRect area = layout.paintRectPixels(kResolution);
    const QRect body = textArea(*this);
    painter.save();
    painter.translate(target.topLeft());
    painter.scale(target.width() / area.width(), target.height() / area.height());
    painter.translate(-area.topLeft());
    painter.setClipRect(area);
    painter.setPen(Qt::black);
    painter.setFont(font);
    drawCaption(painter, area, *this, header, index, Qt::AlignTop);
    drawCaption(painter, area, *this, footer, index, Qt::AlignBottom);
    auto options = lineOptions(font);
    options.setWrapMode(QTextOption::NoWrap);
    const int step = QFontMetrics(font).height();
    int y = body.top();
    for (const auto& range : page.lines) {
        if (range.length > 0) {
            QTextLayout block(texts.at(page.document).mid(range.start, range.length), font);
            block.setTextOption(options);
            block.beginLayout();
            auto line = block.createLine();
            line.setLineWidth(body.width());
            block.endLayout();
            line.draw(&painter, QPointF(body.left(), y));
        }
        y += step;
    }
    painter.restore();
}

bool PrintJob::applyMargins(const QMarginsF& millimeters) {
    layout.setUnits(QPageLayout::Millimeter);
    const auto minimum = layout.minimumMargins();
    const QMarginsF margins(
        qMax(millimeters.left(), minimum.left()), qMax(millimeters.top(), minimum.top()),
        qMax(millimeters.right(), minimum.right()), qMax(millimeters.bottom(), minimum.bottom()));
    const auto paper = layout.fullRect();
    return margins.left() + margins.right() < paper.width() &&
           margins.top() + margins.bottom() < paper.height() && layout.setMargins(margins);
}

bool PrintJob::validSelection() const {
    return !pages.isEmpty() &&
           (!selection || (!selection->isEmpty() && selection->lastPage() <= pages.size()));
}

bool PrintJob::print(QPagedPaintDevice& device) const {
    if (!validSelection())
        return false;
    if (usePrinterDefaults ? !device.pageLayout().isEquivalentTo(layout)
                           : !device.setPageLayout(layout))
        return false;
    QPainter painter;
    if (!painter.begin(&device))
        return false;
    bool first = true;
    for (int i = 0; i < pages.size(); ++i) {
        if (selection && !selection->contains(i + 1))
            continue;
        if (!first && !device.newPage())
            return false;
        first = false;
        drawPage(painter, i, QRectF(0, 0, device.width(), device.height()));
    }
    return painter.end();
}

void MainWindow::printDocuments(bool all) {
    returnToEditor();
    const QString title = all ? tr("Печатать все") : tr("Печать");
    // Снимок для предпросмотра и печати не зависит от наличия и содержимого файла на диске.
    PrintJob input;
    input.font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    QString summary;
    for (int i = 0; i < (all ? documentCount() : 1); ++i) {
        auto* view = all ? documentAt(i) : activeDocument();
        if (!view)
            continue;
        const QString path = view->state().filePath();
        if (all && path.isEmpty() && view->editor()->document()->isEmpty())
            continue;
        input.texts << view->editor()->toPlainText();
        input.names << view->displayName();
        if (!all) {
            summary = path.isEmpty() ? view->displayName() : QDir::toNativeSeparators(path);
            if (view->isModified() || path.isEmpty())
                summary = tr("%1 (не сохранено)").arg(summary);
        }
    }
    if (input.texts.isEmpty()) {
        showMessage(MessageKind::SaveError, title, tr("Нет документов для печати."));
        return;
    }
    if (all)
        summary = tr("Файлов: %1").arg(input.texts.size());
    messageDialog().setKind(MessageKind::UnsavedChanges);
    const auto job =
        configurePrint(messageDialog(), title, summary, std::nullopt, std::move(input));
    if (!job)
        return;

    // Драйвер может ждать выбора пути PDF. До его ответа сохраняем цикл приложения, но не окно.
    QThreadPool::globalInstance()->start(
        [window = QPointer<MainWindow>(this), job, lock = std::make_shared<QEventLoopLocker>()] {
            const bool ok = sendToPrinter(*job);
            QMetaObject::invokeMethod(
                qApp,
                [window, ok, lock] {
                    if (!ok && window)
                        window->showMessage(MessageKind::SaveError, tr("Печать прервана"),
                                            tr("Печать отменена или принтер не принял задание."));
                },
                Qt::QueuedConnection);
        });
}

} // namespace notex::ui
