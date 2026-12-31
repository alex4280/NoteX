#include "ui/message_text_label.h"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QImage>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QTextBoundaryFinder>
#include <QTextLayout>

#include <algorithm>
#include <cmath>

namespace notex::ui {
namespace {

constexpr int kLineGap = 10;
constexpr int kRasterPadding = 4;

QPair<qreal, qreal> inkRows(const QImage& image, const qreal originY) {
    int top = image.height();
    int bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        const auto* pixels = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(pixels[x]) > 0) {
                top = std::min(top, y);
                bottom = y;
                break;
            }
        }
    }
    const qreal dpr = image.devicePixelRatio();
    return bottom < 0 ? QPair<qreal, qreal>{0, 0}
                      : QPair<qreal, qreal>{top / dpr - originY, (bottom - top + 1) / dpr};
}

// Измеряем тот же рисунок Qt, который увидит пользователь, включая сглаживание и fallback-шрифт.
// Временный снимок содержит одну строку; готовая раскладка кэшируется до смены
// текста/шрифта/ширины.
QPair<qreal, qreal> visibleRows(const QTextLine& line, const qreal dpr) {
    QImage image(QSize(qCeil((line.naturalTextWidth() + 2 * kRasterPadding) * dpr),
                       qCeil((line.height() + 2 * kRasterPadding) * dpr)),
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setPen(Qt::black);
    // Итоговые строки имеют базовую линию на физической сетке. Другая фаза при
    // измерении меняет растровую высоту и сдвигает интервалы на дробном DPR.
    const qreal originY = std::round((kRasterPadding + line.ascent()) * dpr) / dpr - line.ascent();
    line.draw(&painter, QPointF(kRasterPadding, originY));
    painter.end();
    return inkRows(image, originY);
}

qreal capitalLineHeight(const QFont& font, const qreal dpr) {
    // Единая высота строки, даже если в её тексте только маленькие буквы.
    // Растровое измерение учитывает реальные заглавные буквы и цифры выбранного шрифта.
    QTextLayout reference(QStringLiteral("H\u041d0123456789"), font);
    reference.beginLayout();
    QTextLine line = reference.createLine();
    line.setLineWidth(10000);
    line.setLeadingIncluded(false);
    const qreal height = visibleRows(line, dpr).second;
    reference.endLayout();
    return height;
}

qreal mainInkBottom(const QTextLine& line, const QFont& font, const qreal dpr) {
    // У «H» нет нижнего хвоста. Рисуем её на базовой линии последней строки тем же шрифтом,
    // чтобы учесть hinting и сглаживание, а не условный descent из метрик шрифта.
    const QFontMetrics metrics(font);
    QImage image(
        QSize(qCeil((metrics.horizontalAdvance(QStringLiteral("H")) + 2 * kRasterPadding) * dpr),
              qCeil((line.height() + 2 * kRasterPadding) * dpr)),
        QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setFont(font);
    painter.setPen(Qt::black);
    const qreal baseline = std::round((kRasterPadding + line.ascent()) * dpr) / dpr;
    painter.drawText(QPointF(kRasterPadding, baseline), QStringLiteral("H"));
    painter.end();
    const auto [top, height] = inkRows(image, baseline - line.ascent());
    return top + height;
}

} // namespace

MessageTextLabel::MessageTextLabel(QWidget* parent) : QLabel(parent) {
    setTextFormat(Qt::PlainText);
    setWordWrap(true);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    setAutoFillBackground(false);
}

MessageTextLabel::~MessageTextLabel() = default;

int MessageTextLabel::naturalTextWidth() const {
    int result = 0;
    for (const QString& line : text().split(QChar::LineFeed)) {
        result = std::max(result, fontMetrics().horizontalAdvance(line));
    }
    return result;
}

void MessageTextLabel::prepareLayout(const int width) const {
    const int actualWidth = std::max(1, width);
    const qreal dpr = devicePixelRatioF();
    if (layout_ && layoutWidth_ == actualWidth && layoutFont_ == font() && layoutText_ == text() &&
        qFuzzyCompare(layoutDpr_, dpr)) {
        return;
    }
    layoutWidth_ = actualWidth;
    layoutFont_ = font();
    layoutText_ = text();
    layoutDpr_ = dpr;
    QString shaped = layoutText_;
    shaped.replace(QChar::LineFeed, QChar::LineSeparator);
    layout_ = std::make_unique<QTextLayout>(shaped, layoutFont_);
    QTextOption option(Qt::AlignLeft);
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout_->setTextOption(option);
    layout_->setCacheEnabled(true);
    textHeight_ = 0;
    firstLineHeight_ = 0;
    bottomOverhang_ = 0;
    // Слагаемые округляются в физических пикселях до суммирования. Иначе
    // дробная базовая линия иногда сокращает зазор на пиксель.
    const int lineStep = qRound(capitalLineHeight(layoutFont_, dpr) * dpr) + qRound(kLineGap * dpr);
    int baseline = 0;
    qreal inkTop = 0;
    qreal inkBottom = 0;
    QTextLine lastVisibleLine;
    layout_->beginLayout();
    while (true) {
        QTextLine line = layout_->createLine();
        if (!line.isValid()) {
            break;
        }
        line.setLineWidth(actualWidth);
        line.setLeadingIncluded(false);
        const auto [top, height] = visibleRows(line, dpr);
        if (height > 0 && firstLineHeight_ == 0) {
            firstLineHeight_ = qCeil(height);
            baseline = qRound((line.ascent() - top) * dpr);
        }
        line.setPosition(QPointF(0, baseline / dpr - line.ascent()));
        if (height > 0) {
            inkTop = std::min(inkTop, line.y() + top);
            inkBottom = std::max(inkBottom, line.y() + top + height);
            baseline += lineStep;
            lastVisibleLine = line;
        }
    }
    layout_->endLayout();
    if (lastVisibleLine.isValid()) {
        // Всё содержимое сохраняем целиком даже при высоком знаке в середине строки.
        if (inkTop < 0) {
            for (int index = 0; index < layout_->lineCount(); ++index) {
                QTextLine line = layout_->lineAt(index);
                line.setPosition(line.position() - QPointF(0, inkTop));
            }
            inkBottom -= inkTop;
        }
        textHeight_ = qCeil(inkBottom);
        const qreal mainBottom =
            lastVisibleLine.y() + mainInkBottom(lastVisibleLine, layoutFont_, dpr);
        // Layout использует целую высоту виджета: запас после ceil тоже находится
        // ниже основной линии букв и не должен увеличивать следующий зазор.
        bottomOverhang_ = std::max(0, qRound(textHeight_ - mainBottom));
    }
}

int MessageTextLabel::heightForWidth(const int width) const {
    prepareLayout(width);
    return textHeight_;
}

int MessageTextLabel::firstLineHeight(const int width) const {
    prepareLayout(width);
    return firstLineHeight_;
}

int MessageTextLabel::bottomOverhang(const int width) const {
    prepareLayout(width);
    return bottomOverhang_;
}

QSize MessageTextLabel::sizeHint() const {
    const int preferredWidth = std::clamp(naturalTextWidth(), 1, 720);
    return QSize(preferredWidth, heightForWidth(preferredWidth));
}

QSize MessageTextLabel::minimumSizeHint() const { return QSize(1, firstLineHeight(width())); }

void MessageTextLabel::paintEvent(QPaintEvent*) {
    prepareLayout(width());
    QPainter painter(this);
    // Дробное положение дочернего виджета тоже меняет фазу растра. Согласуем её
    // с измерением строк, не меняя геометрию layout или размер шрифта.
    const qreal deviceOriginY = painter.deviceTransform().map(QPointF()).y();
    painter.translate(0, (std::round(deviceOriginY) - deviceOriginY) / devicePixelRatioF());
    painter.setPen(palette().color(QPalette::WindowText));
    QList<QTextLayout::FormatRange> selection;
    if (hasSelectedText()) {
        QTextCharFormat format;
        format.setBackground(palette().color(QPalette::Highlight));
        format.setForeground(palette().color(QPalette::HighlightedText));
        selection.append({selectionStart(), static_cast<int>(selectedText().size()), format});
    }
    layout_->draw(&painter, QPointF(), selection);
}

int MessageTextLabel::textPosition(const QPointF& position) const {
    prepareLayout(width());
    int result = static_cast<int>(text().size());
    for (int index = 0; index < layout_->lineCount(); ++index) {
        const QTextLine line = layout_->lineAt(index);
        result = line.xToCursor(position.x());
        if (position.y() < line.y() + line.height()) {
            break;
        }
    }
    return result;
}

void MessageTextLabel::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton &&
        textInteractionFlags().testFlag(Qt::TextSelectableByMouse)) {
        selectionAnchor_ = textPosition(event->position());
        setSelection(selectionAnchor_, 0);
        setFocus(Qt::MouseFocusReason);
        event->accept();
        update();
        return;
    }
    QLabel::mousePressEvent(event);
}

void MessageTextLabel::mouseMoveEvent(QMouseEvent* event) {
    if (event->buttons().testFlag(Qt::LeftButton) &&
        textInteractionFlags().testFlag(Qt::TextSelectableByMouse)) {
        const int current = textPosition(event->position());
        setSelection(std::min(selectionAnchor_, current), std::abs(current - selectionAnchor_));
        event->accept();
        update();
        return;
    }
    QLabel::mouseMoveEvent(event);
}

void MessageTextLabel::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton &&
        textInteractionFlags().testFlag(Qt::TextSelectableByMouse)) {
        const int position = textPosition(event->position());
        QTextBoundaryFinder finder(QTextBoundaryFinder::Word, text());
        finder.setPosition(position);
        const int start = std::max(0, static_cast<int>(finder.toPreviousBoundary()));
        finder.setPosition(position);
        const int end = static_cast<int>(finder.toNextBoundary());
        selectionAnchor_ = start;
        setSelection(start, std::max(0, end - start));
        event->accept();
        update();
        return;
    }
    QLabel::mouseDoubleClickEvent(event);
}

void MessageTextLabel::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton &&
        textInteractionFlags().testFlag(Qt::TextSelectableByMouse)) {
        if (hasSelectedText() && QApplication::clipboard()->supportsSelection()) {
            QApplication::clipboard()->setText(
                selectedText().replace(QChar::ParagraphSeparator, QChar::LineFeed),
                QClipboard::Selection);
        }
        event->accept();
        update();
        return;
    }
    QLabel::mouseReleaseEvent(event);
}

void MessageTextLabel::copySelection() {
    if (hasSelectedText()) {
        QApplication::clipboard()->setText(
            selectedText().replace(QChar::ParagraphSeparator, QChar::LineFeed));
    }
}

void MessageTextLabel::contextMenuEvent(QContextMenuEvent* event) {
    if (!textInteractionFlags().testFlag(Qt::TextSelectableByMouse)) {
        return;
    }
    QMenu menu(this);
    menu.addAction(tr("Копировать"), this, &MessageTextLabel::copySelection)
        ->setEnabled(hasSelectedText());
    menu.addAction(tr("Выделить всё"), this, [this] {
        setSelection(0, static_cast<int>(text().size()));
        update();
    });
    menu.exec(event->globalPos());
}

void MessageTextLabel::keyPressEvent(QKeyEvent* event) {
    if (event->matches(QKeySequence::Copy)) {
        copySelection();
        event->accept();
    } else if (event->matches(QKeySequence::SelectAll)) {
        setSelection(0, static_cast<int>(text().size()));
        update();
        event->accept();
    } else {
        QLabel::keyPressEvent(event);
    }
}

} // namespace notex::ui
