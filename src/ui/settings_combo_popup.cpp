#include "ui/settings_combo_popup.h"

#include "ui/logical_pixel_font.h"
#include "ui/rounded_surface_paint.h"
#include "ui/settings_appearance.h"
#include "ui/settings_controls.h"

#include <QApplication>
#include <QFrame>
#include <QImage>
#include <QLayout>
#include <QPainterPath>
#include <QScreen>
#include <QScrollBar>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QtMath>
#include <array>
#include <cmath>
#include <memory>

namespace notex::ui {
namespace {
const QString kGroup = QStringLiteral("Раскрытые списки");
int number(const char* field) {
    return settingsAppearanceNumber(kGroup + QLatin1Char('.') + QLatin1String(field));
}
QColor color(const char* field) {
    return settingsAppearanceColor(kGroup + QLatin1Char('.') + QLatin1String(field));
}
int shadowExtent() {
    return settingsAppearanceToggle(kGroup + QStringLiteral(".shadowEnabled"))
               ? number("shadowWidth")
               : 0;
}

// Единое покрытие поверхности, рамки и тени: отдельное сглаживание соседних
// колец теряет слабую альфу на дугах и повторно смешивает рамку с краем фона.
// Расстояние до настоящей окружности задаёт один профиль вдоль всех нормалей.
QImage popupSurface(const QSize& logicalSize, qreal dpr) {
    QImage image(logicalSize * dpr, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    const int extent = qRound(shadowExtent() * dpr);
    const qreal halfWidth = image.width() / 2.0 - extent;
    const qreal halfHeight = image.height() / 2.0 - extent;
    const qreal radius =
        qBound(0.0, qreal(qRound(number("radius") * dpr)), qMin(halfWidth, halfHeight));
    const int border = settingsAppearanceBorderWidth(kGroup);
    const int stroke = border > 0 ? qMax(1, qRound(border * dpr)) : 0;
    const auto background = color("background"), outline = color("border"),
               shadow = color("shadowColor");
    const qreal shadowAlpha = shadow.alphaF() * number("shadowIntensity") / 100.0;
    const auto rgba = [](const QColor& c) {
        const qreal alpha = c.alphaF() * 255;
        return std::array<qreal, 4>{c.redF() * alpha, c.greenF() * alpha, c.blueF() * alpha, alpha};
    };
    const auto fill = rgba(background), line = rgba(outline);
    auto edgeColor = line;
    for (int i = 0; i < 4; ++i)
        edgeColor[i] += fill[i] * (1 - outline.alphaF());
    const auto encode = [](const std::array<qreal, 4>& c, qreal divisor = 1) {
        return qRgba(qRound(c[0] / divisor), qRound(c[1] / divisor), qRound(c[2] / divisor),
                     qRound(c[3] / divisor));
    };
    const QRgb solidFill = encode(fill);
    const auto distance = [&](qreal x, qreal y) {
        const qreal dx = std::abs(x - image.width() / 2.0) - halfWidth + radius;
        const qreal dy = std::abs(y - image.height() / 2.0) - halfHeight + radius;
        return (dx > 0 && dy > 0 ? std::hypot(dx, dy) : qMax(dx, dy)) - radius;
    };
    constexpr int samples = 8;
    for (int y = 0; y < image.height(); ++y) {
        auto* pixels = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const qreal center = distance(x + .5, y + .5);
            if (center < -stroke - 1) {
                pixels[x] = solidFill;
                continue;
            }
            if (center > extent + 1) {
                pixels[x] = 0;
                continue;
            }
            std::array<qreal, 4> sum{};
            for (int sy = 0; sy < samples; ++sy)
                for (int sx = 0; sx < samples; ++sx) {
                    const qreal d = distance(x + (sx + .5) / samples, y + (sy + .5) / samples);
                    if (d <= 0) {
                        const auto& c = d >= -stroke && stroke > 0 ? edgeColor : fill;
                        for (int i = 0; i < 4; ++i)
                            sum[i] += c[i];
                    } else if (d < extent && extent > 0) {
                        const qreal alpha = shadowAlpha * (extent - qFloor(d)) / extent * 255;
                        sum[0] += shadow.redF() * alpha;
                        sum[1] += shadow.greenF() * alpha;
                        sum[2] += shadow.blueF() * alpha;
                        sum[3] += alpha;
                    }
                }
            pixels[x] = encode(sum, samples * samples);
        }
    }
    return image;
}

// Растровые метрики подписей не пересчитываются на каждом кадре наведения.
class ComboPopupDelegate final : public QStyledItemDelegate {
  public:
    ComboPopupDelegate(QComboBox* combo, QListView* view)
        : QStyledItemDelegate(view), combo_(combo), view_(view) {}

    void measure() const {
        updateFont();
        QStringList items;
        for (int row = 0; row < combo_->count(); ++row)
            items.append(combo_->itemText(row));
        if (measured_ && items_ == items)
            return;
        items_ = std::move(items);
        labels_.clear();
        rasters_.clear();
        naturalWidth_ = 0;
        for (const auto& text : items_)
            naturalWidth_ = qMax(naturalWidth_, label(text).inkWidth);
        measured_ = true;
    }

    int sidePadding() const {
        const int bar = view_->verticalScrollBar()->property("notexExtent").toInt();
        return settingsAppearanceBorderWidth(kGroup) + number("panelPadding") + number("paddingX") +
               qMax(number("checkSize") + number("checkGap"), bar);
    }
    int minimumPopupWidth() const {
        measure();
        return qCeil(
            (naturalWidth_ + 2 * qCeil(sidePadding() * dpr_) + 2 * qRound(shadowExtent() * dpr_)) /
            dpr_);
    }
    void clearMeasurements() const {
        labels_.clear();
        rasters_.clear();
        items_.clear();
        measured_ = false;
    }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex& index) const override {
        const QFontMetrics metrics(view_->font());
        const int mark = number("checkSize") + number("checkGap");
        const auto text = index.data(Qt::DisplayRole).toString();
        const auto measured = labels_.constFind(text);
        const int width = measured != labels_.cend() && dpr_ > 0
                              ? qCeil((*measured)->inkWidth / dpr_)
                              : metrics.horizontalAdvance(text);
        return {width + 2 * number("paddingX") + mark,
                qMax(metrics.height(), number("checkSize")) + 2 * number("paddingY")};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& source,
               const QModelIndex& index) const override {
        QStyleOptionViewItem option(source);
        initStyleOption(&option, index);
        const bool enabled = option.state.testFlag(QStyle::State_Enabled);
        const bool pointer = view_->property("settingsPointerSelection").toBool();
        const bool highlighted = enabled && option.state.testFlag(QStyle::State_Selected) &&
                                 (!pointer || settingsAppearanceHoverEnabled(kGroup));
        const auto origin = view_->viewport()->mapTo(view_->window(), QPoint());
        painter->save();
        painter->setClipRect(option.rect);
        // Выделение доходит до области полосы; исходный узкий ползунок оставляет 5 px.
        if (highlighted || !enabled)
            paintRoundedFill(*painter, QRectF(option.rect), number("itemRadius"),
                             color(!enabled  ? "disabled"
                                   : pointer ? "hover"
                                             : "selected"),
                             origin);
        painter->setFont(view_->font());
        painter->setPen(color(!enabled ? "disabledText" : highlighted ? "selectedText" : "text"));
        updateColumn();
        const qreal dpr = dpr_;
        const int mark = number("checkSize"), gap = number("checkGap");
        const QRectF bounds(option.rect);
        const auto text = option.text;
        const auto& textBlock = label(text);
        const qreal top = qRound((bounds.top() + origin.y()) * dpr);
        const qreal bottom = qRound((bounds.bottom() + origin.y()) * dpr);
        const qreal y =
            (top + qFloor((bottom - top - reference_->mainHeight) / 2.0) - reference_->top) / dpr -
            origin.y();
        painter->drawImage(QPointF(columnLeft_ / dpr - origin.x(), y + textBlock.top / dpr),
                           labelImage(text, painter->pen().color()));
        if (index.row() == combo_->currentIndex()) {
            const QRectF logical((columnLeft_ - qRound((mark + gap) * dpr)) / dpr - origin.x(),
                                 option.rect.center().y() + 0.5 - mark / 2.0, mark, mark);
            const auto check =
                QStyle::visualRect(view_->layoutDirection(), option.rect, logical.toRect());
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(QPen(color(enabled ? "glyph" : "disabledText"),
                                 number("checkStroke") / 10.0, Qt::SolidLine, Qt::RoundCap,
                                 Qt::RoundJoin));
            QPainterPath path;
            path.moveTo(check.left() + mark * 0.2, check.top() + mark * 0.5);
            path.lineTo(check.left() + mark * 0.42, check.top() + mark * 0.72);
            path.lineTo(check.left() + mark * 0.8, check.top() + mark * 0.28);
            painter->drawPath(path);
        }
        painter->restore();
    }

  private:
    void updateFont() const {
        const qreal dpr = view_->devicePixelRatioF();
        const auto rasterization = textRasterization(*qApp);
        if (font_ == view_->font() && dpr_ == dpr && rasterization_ == rasterization)
            return;
        clearMeasurements();
        font_ = view_->font();
        dpr_ = dpr;
        rasterization_ = rasterization;
        reference_ = std::make_unique<SettingsTextBlock>(QStringLiteral("Н"), font_,
                                                         view_->viewport(), 100, dpr);
    }
    const SettingsTextBlock& label(const QString& text) const {
        auto& result = labels_[text];
        if (!result)
            result = std::make_shared<SettingsTextBlock>(
                text, font_, view_->viewport(), QFontMetricsF(font_).horizontalAdvance(text) + 4,
                dpr_, true);
        return *result;
    }
    const QImage& labelImage(const QString& text, const QColor& color) const {
        auto& cached = rasters_[text];
        if (!cached.image.isNull() && cached.color == color)
            return cached.image;
        cached.color = color;
        cached.image = label(text).singleLineImage(color, dpr_);
        return cached.image;
    }
    void updateColumn() const {
        updateFont();
        if (!measured_)
            measure();
        const int shadow = qRound(shadowExtent() * dpr_);
        const int panel = qRound(view_->window()->width() * dpr_) - 2 * shadow;
        columnLeft_ = shadow + (panel - naturalWidth_) / 2;
    }
    QComboBox* const combo_;
    QListView* const view_;
    mutable QFont font_;
    mutable qreal dpr_ = 0;
    mutable TextRasterization rasterization_ = TextRasterization::FreeTypeGray;
    mutable std::unique_ptr<SettingsTextBlock> reference_;
    mutable QHash<QString, std::shared_ptr<SettingsTextBlock>> labels_;
    struct LabelRaster {
        QColor color;
        QImage image;
    };
    mutable QHash<QString, LabelRaster> rasters_;
    mutable QStringList items_;
    mutable bool measured_ = false;
    mutable int naturalWidth_ = 0;
    mutable int columnLeft_ = 0;
};

class ComboPopupView final : public QListView {
  public:
    explicit ComboPopupView(QComboBox* combo) : QListView(combo), combo_(combo) {
        setProperty("settingsComboPopupView", true);
        setProperty("settingsAppearanceDelegate", true);
        setItemDelegate(new ComboPopupDelegate(combo, this));
        setMouseTracking(true);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }

    void refresh(bool opening = false) {
        auto* popup = window();
        if (popup == combo_->window())
            return;
        if (!popup->property("settingsComboPopup").toBool()) {
            popup->setProperty("settingsComboPopup", true);
            popup->setObjectName(QStringLiteral("settingsComboPopup"));
            popup->setWindowFlags(popup->windowFlags() | Qt::FramelessWindowHint |
                                  Qt::NoDropShadowWindowHint);
            popup->setAttribute(Qt::WA_TranslucentBackground);
            popup->setAutoFillBackground(false);
            popup->installEventFilter(this);
        }
        if (auto* frame = qobject_cast<QFrame*>(popup))
            frame->setFrameShape(QFrame::NoFrame);
        const auto popupSheet =
            QStringLiteral("#settingsComboPopup { border: none; background: transparent; }");
        if (popup->styleSheet() != popupSheet)
            popup->setStyleSheet(popupSheet);
        const int margin = shadowExtent() + settingsAppearanceBorderWidth(kGroup);
        popup->setContentsMargins(margin, margin, margin, margin);
        popup->layout()->setContentsMargins(0, 0, 0, 0);
        const int padding = number("panelPadding");
        setViewportMargins(padding, padding, padding, padding);
        alignScrollBar();
        setFrameShape(QFrame::NoFrame);
        // Qt мог скрыть полосу при setView до применения темы QComboBox.
        setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setAutoFillBackground(false);
        viewport()->setAutoFillBackground(false);
        setFont(settingsAppearanceFont(kGroup));
        auto* delegate = static_cast<ComboPopupDelegate*>(itemDelegate());
        if (opening || popup->isVisible())
            delegate->measure();
        const auto viewSheet = QStringLiteral(
            "QListView { border: none; padding: 0; background: transparent; outline: none; }");
        if (styleSheet() != viewSheet)
            setStyleSheet(viewSheet);
        doItemsLayout();
        const int width =
            qMax(combo_->width() + 2 * shadowExtent(),
                 (opening || popup->isVisible()
                      ? delegate->minimumPopupWidth()
                      : sizeHintForColumn(0) + 2 * (margin + padding) + 2 * shadowExtent()));
        popup->setMinimumWidth(qMin(width, combo_->screen()->availableGeometry().width()));
        surface_ = {};
        popup->update();
        viewport()->update();
    }

  protected:
    bool event(QEvent* event) override {
        const bool handled = QListView::event(event);
        if (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Resize ||
            event->type() == QEvent::Show)
            alignScrollBar();
        return handled;
    }
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == window() && event->type() == QEvent::Hide) {
            surface_ = {}; // Закрытые списки не удерживают дополнительные полноразмерные растры.
            static_cast<ComboPopupDelegate*>(itemDelegate())->clearMeasurements();
        }
        if (watched == window() && event->type() == QEvent::Paint) {
            QPainter painter(window());
            updateSurface();
            painter.setCompositionMode(QPainter::CompositionMode_Source);
            painter.drawImage(QPoint(), surface_);
            return true;
        }
        return QListView::eventFilter(watched, event);
    }

  private:
    void updateSurface() {
        const qreal dpr = window()->devicePixelRatioF();
        if (surface_.size() != window()->size() * dpr || surface_.devicePixelRatio() != dpr)
            surface_ = popupSurface(window()->size(), dpr);
    }
    void alignScrollBar() {
        const int padding = number("panelPadding");
        // Qt скрывает контейнер полосы, оставляя сам QScrollBar формально показанным.
        const QMargins content(padding, padding,
                               verticalScrollBar()->isVisibleTo(this) ? 0 : padding, padding);
        if (viewportMargins() != content)
            setViewportMargins(content);
        auto* container = verticalScrollBar()->parentWidget();
        if (!container || !container->layout())
            return;
        const QMargins margins;
        if (container->layout()->contentsMargins() != margins)
            container->layout()->setContentsMargins(margins);
    }
    QComboBox* const combo_;
    QImage surface_;

  public:
    void finishLayout() {
        alignScrollBar();
        doItemsLayout();
    }
};
} // namespace

void prepareSettingsComboPopup(QComboBox* combo) {
    if (!dynamic_cast<ComboPopupView*>(combo->view()))
        combo->setView(new ComboPopupView(combo));
    static_cast<ComboPopupView*>(combo->view())->refresh();
}

void SettingsComboBox::showPopup() {
    prepareSettingsComboPopup(this);
    static_cast<ComboPopupView*>(view())->refresh(true);
    // Отмена оставляет подсветку у view, но следующий выбор начинается с принятого значения.
    view()->setCurrentIndex(model()->index(currentIndex(), modelColumn(), rootModelIndex()));
    QComboBox::showPopup();
    auto* popup = view()->window();
    if (!popup->isVisible())
        return;
    auto bounds = popup->geometry();
    const int extent = shadowExtent();
    const auto available = screen()->availableGeometry();
    const auto below = mapToGlobal(QPoint(0, height()));
    const int belowTop = below.y() + 4 - extent;
    const int aboveTop = mapToGlobal(QPoint()).y() - bounds.height() - 4 + extent;
    if (belowTop + bounds.height() <= available.bottom() + 1)
        bounds.moveTop(belowTop);
    else if (aboveTop >= available.top())
        bounds.moveTop(aboveTop);
    bounds.moveLeft(mapToGlobal(QPoint()).x() - extent);
    bounds.moveLeft(qBound(available.left(), bounds.left(),
                           qMax(available.left(), available.right() + 1 - bounds.width())));
    bounds.moveTop(qBound(available.top(), bounds.top(),
                          qMax(available.top(), available.bottom() + 1 - bounds.height())));
    popup->setGeometry(bounds);
    static_cast<ComboPopupView*>(view())->finishLayout();
}

} // namespace notex::ui
