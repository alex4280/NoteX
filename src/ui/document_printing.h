#pragma once

#include <QDateTime>
#include <QFont>
#include <QPageLayout>
#include <QPageRanges>
#include <QStringList>

#include <atomic>
#include <optional>

class QPagedPaintDevice;
class QPainter;

namespace notex::ui {

class InAppMessageDialog;

struct PrintJob {
    QStringList texts;
    QStringList names;
    QString printer;
    QPageLayout layout;
    bool usePrinterDefaults = false;
    [[nodiscard]] bool applyMargins(const QMarginsF& millimeters);
    // Отсутствие диапазона означает все страницы. Пустой явный диапазон недопустим.
    std::optional<QPageRanges> selection;
    [[nodiscard]] bool validSelection() const;
    QFont font;
    QString header;
    QString footer;
    QDateTime timestamp = QDateTime::currentDateTime();

    struct Line {
        qsizetype start;
        int length;
    };
    struct Page {
        qsizetype document;
        QList<Line> lines;
    };
    QList<Page> pages;

    void paginate(const std::atomic_bool* cancelled = nullptr);
    void drawPage(QPainter& painter, int index, const QRectF& target) const;
    [[nodiscard]] bool print(QPagedPaintDevice& device) const;
};

[[nodiscard]] std::optional<PrintJob> configurePrint(InAppMessageDialog& dialog,
                                                     const QString& title, const QString& summary,
                                                     const std::optional<QStringList>& printers,
                                                     PrintJob job);

} // namespace notex::ui
