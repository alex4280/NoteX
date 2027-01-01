#include "ui/settings_page.h"
#include "ui/document_settings.h"
#include "ui/document_settings_page.h"

#include "ui/animation_settings_page.h"

#include "ui/appearance_color_settings.h"
#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/editor_shadow_settings.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/logical_pixel_font_editor.h"
#include "ui/menu_visibility_settings.h"
#include "ui/message_appearance_page.h"
#include "ui/notification_appearance_page.h"
#include "ui/settings_changes.h"
#include "ui/theme_icon.h"
#include "ui/title_bar.h"

#include "ui/animation_settings.h"
#include "ui/logical_pixel_font.h"
#include "ui/main_window.h"
#include "ui/rounded_surface_paint.h"
#include "ui/settings_appearance.h"
#include "ui/settings_color_button.h"
#include "ui/settings_controls.h"
#include "ui/settings_search_catalog.h"
#include "ui/smooth_scroll.h"
#include "ui/status_bar_settings.h"
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCache>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QCursor>
#include <QDoubleSpinBox>
#include <QDynamicPropertyChangeEvent>
#include <QEnterEvent>
#include <QFontMetricsF>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPersistentModelIndex>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTextLayout>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariant>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QtMath>

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <optional>

namespace notex::ui {

namespace {

constexpr int kSettingsBottomGap = 14;
QPair<int, int> settingsColumnGutters(int width);

const auto searchResultsRole = QStringLiteral("Результаты поиска");

int resultNumber(const char* field) {
    return settingsAppearanceNumber(searchResultsRole + QLatin1Char('.') + QLatin1String(field));
}
QColor resultColor(const char* field) {
    return settingsAppearanceColor(searchResultsRole + QLatin1Char('.') + QLatin1String(field));
}
bool resultToggle(const char* field) {
    return settingsAppearanceToggle(searchResultsRole + QLatin1Char('.') + QLatin1String(field));
}
QFont resultFont(const char* field) {
    return toLogicalPixelFont(
        settingsAppearanceValue(*qApp, searchResultsRole + QLatin1Char('.') + QLatin1String(field))
            .value<QFont>());
}
int resultShadowExtent() { return resultToggle("shadowEnabled") ? resultNumber("shadowWidth") : 0; }
int resultSeparatorWidth() {
    return resultToggle("separatorEnabled") ? resultNumber("separatorWidth") : 0;
}
int resultBorderWidth(bool empty) {
    if (empty)
        return resultToggle("emptyFrameEnabled") ? resultNumber("emptyBorderWidth") : 0;
    return settingsAppearanceBorderWidth(searchResultsRole);
}
int resultRadius(bool empty) {
    if (empty)
        return resultToggle("emptyFrameEnabled") ? resultNumber("emptyRadius") : 0;
    return resultNumber("radius");
}

// Qt хранит результаты, прокручивает список и обрабатывает навигацию с клавиатуры.
// Нажатая мышью строка подсвечивается только пока указатель находится над ней.
class SettingsSearchResults final : public QListWidget {
  public:
    explicit SettingsSearchResults(QWidget* parent);
    void reserveScrollBarSpace();
    void refreshAppearance();
    void refreshBackground();
    int resultWidth() const {
        const int width = contentsRect().width();
        const auto [left, right] = settingsColumnGutters(width);
        return qMax(1, width - left - right);
    }
    int endSpacing() const { return kSettingsBottomGap; }
    QModelIndex indexAt(const QPoint& point) const override {
        const auto index = QListWidget::indexAt(point);
        if (index.isValid() && index.row() == count() - 1 &&
            point.y() >= visualRect(index).bottom() + 1 - endSpacing())
            return {};
        return index;
    }
    bool isSelected(const QModelIndex& index) const {
        return selectionModel()->isSelected(index) || (pressed_ == index && pointer_ == index);
    }
    bool isHovered(const QModelIndex& index) const {
        return pointer_ == index && settingsAppearanceHoverEnabled(searchResultsRole);
    }
    bool isHighlighted(const QModelIndex& index) const {
        return index.flags().testFlag(Qt::ItemIsEnabled) && (isSelected(index) || isHovered(index));
    }
    QRectF surfaceBounds(int shadow) const {
        const auto first = visualItemRect(item(0));
        const auto last = visualItemRect(item(count() - 1));
        return QRectF(first.united(last)).adjusted(shadow, shadow, -shadow, -shadow - endSpacing());
    }

  protected:
    void resizeEvent(QResizeEvent* event) override {
        QListWidget::resizeEvent(event);
        scheduleScrollMargins();
    }
    bool eventFilter(QObject* watched, QEvent* event) override {
        if ((watched == verticalScrollBar() || watched == horizontalScrollBar()) &&
            (event->type() == QEvent::Show || event->type() == QEvent::Hide ||
             event->type() == QEvent::StyleChange))
            scheduleScrollMargins();
        return QListWidget::eventFilter(watched, event);
    }
    bool viewportEvent(QEvent* event) override {
        switch (event->type()) {
        case QEvent::StyleChange:
            refreshBackground();
            break;
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick: {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                clearSelection();
                updateHighlight(pressed_);
                pressed_ = indexAt(mouse->position().toPoint());
                setPointerIndex(pressed_);
                updateHighlight(pressed_);
            }
            break;
        }
        case QEvent::MouseMove: {
            const auto point = static_cast<QMouseEvent*>(event)->position().toPoint();
            setPointerIndex(viewport()->rect().contains(point) ? indexAt(point) : QModelIndex{});
            break;
        }
        case QEvent::Leave:
            setPointerIndex({});
            break;
        case QEvent::Hide:
            setPointerIndex({});
            Q_FALLTHROUGH();
        case QEvent::MouseButtonRelease:
        case QEvent::UngrabMouse:
            if (pressed_.isValid()) {
                updateHighlight(pressed_);
                pressed_ = QModelIndex{};
            }
            break;
        default:
            break;
        }
        return QListWidget::viewportEvent(event);
    }
    void scrollContentsBy(int dx, int dy) override {
        QListWidget::scrollContentsBy(dx, dy);
        if (viewport()->underMouse())
            setPointerIndex(indexAt(viewport()->mapFromGlobal(QCursor::pos())));
    }
    QItemSelectionModel::SelectionFlags selectionCommand(const QModelIndex& index,
                                                         const QEvent* event) const override {
        if (event &&
            (event->type() == QEvent::MouseButtonPress ||
             event->type() == QEvent::MouseButtonRelease ||
             event->type() == QEvent::MouseButtonDblClick || event->type() == QEvent::MouseMove))
            return QItemSelectionModel::NoUpdate;
        return QListWidget::selectionCommand(index, event);
    }
    void paintEvent(QPaintEvent* event) override {
        if (background_.isValid()) {
            QPainter painter(viewport());
            painter.fillRect(event->rect(), background_);
        }
        const auto* first = item(0);
        const bool empty = first && !first->flags().testFlag(Qt::ItemIsEnabled);
        if (!first || (empty && !resultToggle("emptyFrameEnabled"))) {
            QListWidget::paintEvent(event);
            return;
        }
        const auto bounds = surfaceBounds(empty ? 0 : resultShadowExtent());
        const auto origin = viewport()->mapTo(window(), QPoint());
        const int radius = resultRadius(empty);
        {
            QPainter painter(viewport());
            if (!empty)
                drawSettingsAppearanceShadow(painter, bounds, radius, searchResultsRole);
            paintRoundedFill(painter, bounds, radius,
                             resultColor(empty ? "emptyBackground" : "background"), origin);
        }
        QListWidget::paintEvent(event);
        QPainter painter(viewport());
        paintRoundedBorder(painter, bounds, radius, resultBorderWidth(empty),
                           resultColor(empty ? "emptyBorder" : "border"), origin);
    }

  private:
    void scheduleScrollMargins();
    void updateHighlight(const QModelIndex& index) {
        if (!index.isValid())
            return;
        // Разделитель над выделением принадлежит предыдущей строке.
        auto dirty = visualRect(index);
        if (index.row() > 0)
            dirty |= visualRect(index.siblingAtRow(index.row() - 1));
        viewport()->update(dirty.intersected(viewport()->rect()));
    }
    void setPointerIndex(const QModelIndex& index) {
        if (pointer_ != index) {
            const auto previous = pointer_;
            pointer_ = index;
            if (settingsAppearanceHoverEnabled(searchResultsRole)) {
                updateHighlight(previous);
                updateHighlight(pointer_);
            } else if (pressed_.isValid()) {
                updateHighlight(pressed_);
            }
        }
    }

    QPersistentModelIndex pressed_;
    QPersistentModelIndex pointer_;
    QColor background_;
    bool scrollMarginsPending_ = false;
};

struct SearchResultText {
    const SettingsTextBlock& title;
    const SettingsTextBlock& path;
};

// Размер и отрисовка строки используют одну раскладку и одни границы текста.
class SearchResultDelegate final : public QStyledItemDelegate {
  public:
    explicit SearchResultDelegate(SettingsSearchResults* view)
        : QStyledItemDelegate(view), view_(view) {
        const auto invalidate = [this] { invalidateCache(); };
        connect(view->model(), &QAbstractItemModel::modelReset, this, invalidate);
        connect(view->model(), &QAbstractItemModel::rowsInserted, this, invalidate);
        connect(view->model(), &QAbstractItemModel::rowsRemoved, this, invalidate);
        connect(view->model(), &QAbstractItemModel::dataChanged, this,
                [this](const QModelIndex& first, const QModelIndex& last) {
                    invalidateCache();
                    for (int row = first.row(); row <= last.row(); ++row)
                        measurements_.remove(measurementKey(first.siblingAtRow(row)));
                });
    }

    void invalidateCache() {
        sizes_.clear();
        // Раскладки зависят от текста, шрифта, ширины и DPR, а не от номера строки.
        // Пересоздание результатов поиска не должно выбрасывать пригодные раскладки.
    }

    void invalidateAppearance() {
        invalidateCache();
        measurements_.clear();
        metrics_.width = -1;
    }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex& index) const override {
        const bool empty = !index.flags().testFlag(Qt::ItemIsEnabled);
        const int width = view_->resultWidth();
        const qreal dpr = view_->devicePixelRatioF();
        prepareCache(dpr, empty, width);
        const int shadow = metrics_.shadow;
        const qreal available = metrics_.available;
        if (const auto found = sizes_.constFind(index.row()); found != sizes_.cend()) {
            if (found->size.width() == width || found->unwrappedWidth <= available)
                return QSize(width, found->size.height());
        }
        const int key = measurementKey(index);
        const auto* text = measurements_.object(key);
        if (!text || (text->lineWidth != available && text->unwrappedWidth > available)) {
            const auto value = index.data().toString();
            const auto title = measureBlock(value.section(QLatin1Char('\n'), 0, 0), titleFont_,
                                            available, dpr, titles_, titleMeasurements_);
            const auto path = measureBlock(value.section(QLatin1Char('\n'), 1), pathFont_,
                                           available, dpr, paths_, pathMeasurements_);
            const auto& last = path.height > 0 ? path : title;
            auto measurement = std::make_unique<TextMeasurement>(TextMeasurement{
                available, qMax(title.unwrappedWidth, path.unwrappedWidth),
                path.height > 0 ? title.height + metrics_.gap + path.mainHeight : title.mainHeight,
                last.height - last.mainHeight});
            text = measurement.get();
            measurements_.insert(key, measurement.release());
        }
        const int top = index.row() == 0 ? metrics_.edge : 0;
        const int bottom = index.row() == view_->count() - 1 ? metrics_.edge : metrics_.separator;
        const int padding = qMax(metrics_.padding, text->bottomOverhang);
        const int textHeight = text->height + 2 * padding;
        const int height = qMax(
            metrics_.minimum, qCeil((top + bottom + qMax(metrics_.arrowHeight, textHeight)) / dpr));
        const QSize size(
            width, height + (index.row() == 0 ? shadow : 0) +
                       (index.row() == view_->count() - 1 ? shadow + view_->endSpacing() : 0));
        sizes_.insert(index.row(), {size, text->unwrappedWidth});
        return size;
    }
    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        const bool empty = !index.flags().testFlag(Qt::ItemIsEnabled);
        const int shadow = empty ? 0 : resultShadowExtent();
        const bool first = index.row() == 0;
        const bool last = index.row() == view_->count() - 1;
        const auto row = QRectF(option.rect)
                             .adjusted(shadow, first ? shadow : 0, -shadow,
                                       last ? -shadow - view_->endSpacing() : 0);
        const auto origin = view_->viewport()->mapTo(view_->window(), QPoint());
        const int border = resultBorderWidth(empty);
        const bool selected = !empty && view_->isSelected(index);
        const qreal dpr = painter->device()->devicePixelRatioF();
        const int edge = qRound(border * dpr);
        const int separator = last ? 0 : qRound(resultSeparatorWidth() * dpr);
        const int rowBottom = qRound((row.bottom() + origin.y()) * dpr);
        // Выделение и текст отсчитываются от внутренних краёв рамки и разделителей.
        // Скрытие разделителя сохраняет его место и геометрию строки.
        const int top = qRound((row.top() + origin.y()) * dpr) + (first ? edge : 0);
        const int bottom = rowBottom - (last ? edge : separator);
        if (view_->isHighlighted(index)) {
            painter->save();
            if (first || last) {
                painter->setRenderHint(QPainter::Antialiasing);
                painter->setClipPath(roundedFillPath(*painter, view_->surfaceBounds(shadow),
                                                     resultNumber("radius"), origin),
                                     Qt::IntersectClip);
            }
            paintSettingsRowHighlight(*painter, row, top, bottom, border,
                                      resultColor(selected ? "selected" : "hover"), origin);
            painter->restore();
        }

        if (separator > 0 && (!resultToggle("separatorHideOnHighlight") ||
                              (!view_->isHighlighted(index) &&
                               !view_->isHighlighted(index.siblingAtRow(index.row() + 1))))) {
            const int inset = qMax(resultNumber("separatorInset"), border + 1);
            paintRoundedFill(*painter,
                             QRectF(row.left() + inset, (rowBottom - separator) / dpr - origin.y(),
                                    row.width() - 2 * inset, separator / dpr),
                             0, resultColor("separator"), origin);
        }

        const auto area = textArea(row, empty);
        const auto& text = layoutText(index, area.width(), dpr, empty);
        const int textTop = top + qRound((bottom - top - textHeightPixels(text, dpr)) / 2.0);
        const qreal x = qRound((area.left() + origin.x()) * dpr) / dpr - origin.x();
        const QColor title = resultColor(empty ? "emptyText" : selected ? "selectedText" : "text");
        painter->save();
        painter->setClipRect(row, Qt::IntersectClip);
        painter->setPen(title);
        text.title.layout.draw(painter, QPointF(x, (textTop - text.title.top) / dpr - origin.y()));
        if (text.path.height > 0) {
            if (!empty)
                painter->setPen(resultColor(selected ? "selectedPathText" : "pathText"));
            const int pathTop = textTop + text.title.height + textGapPixels(dpr);
            text.path.layout.draw(painter,
                                  QPointF(x, (pathTop - text.path.top) / dpr - origin.y()));
        }
        if (!empty) {
            const QPointF center(row.right() - resultNumber("arrowInset") - arrowWidth() / 2,
                                 (top + bottom) / (2 * dpr) - origin.y() +
                                     resultNumber("arrowOffsetY"));
            drawSettingsChevron(*painter, center, resultNumber("arrowSize"),
                                QPen(resultColor(selected ? "selectedArrow" : "arrow"),
                                     arrowStroke(), Qt::SolidLine, Qt::RoundCap));
        }
        painter->restore();
    }

  private:
    static int measurementKey(const QModelIndex& index) {
        // Номер записи каталога сохраняется при каждом поиске; номер строки — нет.
        // У надписи пустого результата нет записи каталога.
        const auto entry = index.data(Qt::UserRole);
        return entry.isValid() ? entry.toInt() : -index.row() - 1;
    }
    static qreal arrowStroke() { return resultNumber("arrowStroke") / 10.0; }
    static qreal arrowWidth() { return resultNumber("arrowSize") / 2.0 + arrowStroke(); }
    static QRectF textArea(const QRectF& row, bool empty) {
        const int border = resultBorderWidth(empty);
        if (empty) {
            const int inset = qMax(resultNumber("emptyPaddingX"), border);
            return row.adjusted(inset, 0, -inset, 0);
        }
        const int inset = qMax(resultNumber("paddingX"), border + 1);
        return row.adjusted(inset, 0, -resultNumber("arrowInset") - arrowWidth() - 6, 0);
    }
    static int textGapPixels(qreal dpr) { return qRound(resultNumber("textGap") * dpr); }
    static int textHeightPixels(const SearchResultText& text, qreal dpr) {
        return text.path.height > 0 ? text.title.height + textGapPixels(dpr) + text.path.mainHeight
                                    : text.title.mainHeight;
    }
    struct BlockMeasurement {
        qreal lineWidth;
        qreal unwrappedWidth;
        int height;
        int mainHeight;
    };
    BlockMeasurement measureBlock(const QString& text, const QFont& font, qreal width, qreal dpr,
                                  QCache<QString, SettingsTextBlock>& layouts,
                                  QCache<QString, BlockMeasurement>& measurements) const {
        if (const auto* cached = measurements.object(text))
            if (cached->lineWidth == width || cached->unwrappedWidth <= width)
                return *cached;
        const auto& layout = layoutBlock(text, font, width, dpr, layouts);
        const BlockMeasurement measurement{width, layout.unwrappedWidth(), layout.height,
                                           layout.mainHeight};
        auto stored = std::make_unique<BlockMeasurement>(measurement);
        measurements.insert(text, stored.release());
        return measurement;
    }
    const SettingsTextBlock& layoutBlock(const QString& text, const QFont& font, qreal width,
                                         qreal dpr,
                                         QCache<QString, SettingsTextBlock>& cache) const {
        if (const auto* cached = cache.object(text)) {
            if (cached->lineWidth == width || cached->unwrappedWidth() <= width)
                return *cached;
        }
        auto layout =
            std::make_unique<SettingsTextBlock>(text, font, view_->viewport(), width, dpr);
        const auto* result = layout.get();
        cache.insert(text, layout.release());
        return *result;
    }
    SearchResultText layoutText(const QModelIndex& index, qreal width, qreal dpr,
                                bool empty) const {
        prepareCache(dpr, empty, view_->resultWidth());
        const auto text = index.data().toString();
        return {layoutBlock(text.section(QLatin1Char('\n'), 0, 0), titleFont_, width, dpr, titles_),
                layoutBlock(text.section(QLatin1Char('\n'), 1), pathFont_, width, dpr, paths_)};
    }
    // У всех строк выдачи одна геометрия. Изменение оформления сбрасывает
    // метрики через refreshAppearance, изменение окна проверяем по ширине и DPR.
    struct RowMetrics {
        int width = -1;
        bool empty = false;
        qreal available = 0;
        int shadow = 0;
        int gap = 0;
        int edge = 0;
        int separator = 0;
        int padding = 0;
        int arrowHeight = 0;
        int minimum = 0;
    };
    mutable RowMetrics metrics_;

    void prepareCache(qreal dpr, bool empty, int width) const {
        if (metrics_.width == width && metrics_.empty == empty && layoutDpr_ == dpr &&
            (empty || titleFont_ == view_->font()))
            return;
        const int shadow = empty ? 0 : resultShadowExtent();
        const int edge = resultBorderWidth(empty);
        metrics_.width = width;
        metrics_.empty = empty;
        metrics_.shadow = shadow;
        metrics_.available = textArea(QRectF(shadow, 0, width - 2 * shadow, 0), empty).width();
        metrics_.gap = textGapPixels(dpr);
        metrics_.edge = qRound(edge * dpr);
        metrics_.separator = qRound(resultSeparatorWidth() * dpr);
        metrics_.padding = qRound(resultNumber(empty ? "emptyPaddingY" : "paddingY") * dpr);
        metrics_.arrowHeight = empty ? 0
                                     : qCeil((resultNumber("arrowSize") + arrowStroke() +
                                              2 * qAbs(resultNumber("arrowOffsetY"))) *
                                             dpr);
        metrics_.minimum =
            qMax(empty ? 0 : resultNumber("minimumHeight"), 2 * (resultRadius(empty) + edge));
        const auto titleFont = empty ? resultFont("emptyFont") : view_->font();
        const auto pathFont = empty ? titleFont : resultFont("pathFont");
        if (dpr != layoutDpr_ || titleFont != titleFont_ || pathFont != pathFont_) {
            titles_.clear();
            paths_.clear();
            sizes_.clear();
            measurements_.clear();
            titleMeasurements_.clear();
            pathMeasurements_.clear();
            layoutDpr_ = dpr;
            titleFont_ = titleFont;
            pathFont_ = pathFont;
        }
    }
    SettingsSearchResults* view_;
    // Названия и пути повторяются у разных результатов. Храним каждый блок отдельно,
    // с ограниченным числом раскладок, вместо двух полных раскладок на каждый результат.
    mutable QCache<QString, SettingsTextBlock> titles_{32};
    mutable QCache<QString, SettingsTextBlock> paths_{32};
    // Один заголовок параметра и один путь встречаются у многих результатов.
    // Для размеров невидимых строк сохраняем только числа, без растров и QTextLayout.
    mutable QCache<QString, BlockMeasurement> titleMeasurements_{256};
    mutable QCache<QString, BlockMeasurement> pathMeasurements_{256};
    // Для невидимых результатов достаточно небольших метрик. Они переживают смену
    // запроса, даже когда полные QTextLayout уже вытеснены из кэшей отрисовки.
    struct TextMeasurement {
        qreal lineWidth;
        qreal unwrappedWidth;
        int height;
        int bottomOverhang;
    };
    mutable QCache<int, TextMeasurement> measurements_{1024};
    // Размеры всех строк малы и не должны вытесняться кэшем раскладки видимого текста.
    struct RowSize {
        QSize size;
        qreal unwrappedWidth;
    };
    mutable QHash<int, RowSize> sizes_;
    mutable qreal layoutDpr_ = 0;
    mutable QFont titleFont_;
    mutable QFont pathFont_;
};

SettingsSearchResults::SettingsSearchResults(QWidget* parent) : QListWidget(parent) {
    setProperty("settingsAppearanceDelegate", true);
    setItemDelegate(new SearchResultDelegate(this));
    setResizeMode(QListView::Adjust);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMouseTracking(true);
    connect(selectionModel(), &QItemSelectionModel::selectionChanged, viewport(),
            qOverload<>(&QWidget::update));
    refreshBackground();
}

void SettingsSearchResults::refreshAppearance() {
    static_cast<SearchResultDelegate*>(itemDelegate())->invalidateAppearance();
    finishSmoothScroll(*this);
    refreshBackground();
    scheduleScrollMargins();
}

void SettingsSearchResults::refreshBackground() {
    // Рисуем тот же фон локально, чтобы Qt переносил готовые пиксели и обновлял
    // только открывшуюся полосу. Полупрозрачный фон сохраняет смешивание с предками.
    background_ = settingsContentBackground();
    viewport()->setAttribute(Qt::WA_OpaquePaintEvent, background_.isValid());
    viewport()->update();
}

void SettingsSearchResults::reserveScrollBarSpace() {
    for (auto* bar : {verticalScrollBar(), horizontalScrollBar()}) {
        bar->installEventFilter(this);
        connect(bar, &QScrollBar::rangeChanged, this,
                &SettingsSearchResults::scheduleScrollMargins);
    }
    installSmoothScroll(*this, QStringLiteral("searchResults"));
    scheduleScrollMargins();
}

void SettingsSearchResults::scheduleScrollMargins() {
    if (scrollMarginsPending_)
        return;
    scrollMarginsPending_ = true;
    // Qt сначала раскладывает свои полосы. Справа дополняем отсутствующую полосу.
    // Нижний отступ принадлежит концу списка и прокручивается вместе с ним.
    QTimer::singleShot(0, this, [this] {
        scrollMarginsPending_ = false;
        const auto* vertical = verticalScrollBar();
        const auto [left, right] = settingsColumnGutters(contentsRect().width());
        const int scrollWidth = vertical->isVisibleTo(this) ? vertical->sizeHint().width() : 0;
        const QMargins margins(left, 0, qMax(0, right - scrollWidth), 0);
        if (viewportMargins() != margins)
            setViewportMargins(margins);
    });
}

QImage breadcrumbInk(const QString& text, const QFont& font, qreal dpr, const QColor& color) {
    const QFontMetricsF metrics(font);
    QImage image(QSize(qCeil((metrics.horizontalAdvance(text) + 4) * dpr),
                       qCeil((metrics.height() + 4) * dpr)),
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setFont(font);
    painter.setPen(color);
    painter.drawText(QPointF(2, metrics.ascent() + 2), text);
    painter.end();
    return image;
}
QRect breadcrumbCapitalBounds(QFont font, qreal dpr) {
    font.setOverline(false);
    const auto image = breadcrumbInk(QStringLiteral("H"), font, dpr, Qt::black);
    QRect bounds;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (qAlpha(image.pixel(x, y)) > 0)
                bounds |= QRect(x, y, 1, 1);
    return bounds;
}

constexpr int kBreadcrumbTextVerticalInset = 16;

QFont breadcrumbFont(const char* state) {
    return toLogicalPixelFont(settingsAppearanceValue(*qApp, QStringLiteral("Путь настроек.") +
                                                                 QLatin1String(state) +
                                                                 QStringLiteral("Font"))
                                  .value<QFont>());
}
int breadcrumbHeight() {
    int minimum = settingsAppearanceNumber(QStringLiteral("Путь настроек.arrowSize")) + 8;
    for (const char* state : {"current", "previous", "hovered"})
        minimum = qMax(minimum, QFontMetrics(breadcrumbFont(state)).height() + 4);
    return qMax(minimum, settingsAppearanceNumber(QStringLiteral("Путь настроек.height")));
}

// Буквы и стрелки используют центр видимой строки. Если высота строки близка
// к минимуму, ограничиваем смещение так, чтобы сохранить поля текста.
class SettingsBreadcrumbPanel final : public QWidget {
  public:
    SettingsBreadcrumbPanel(QWidget* search, QWidget* content, QWidget* parent)
        : QWidget(parent), search_(search), content_(content) {}
    QRect capitalBounds(const QFont& font) const {
        const qreal dpr = devicePixelRatioF();
        if (!qFuzzyCompare(cachedDpr_, dpr)) {
            cachedDpr_ = dpr;
            cachedBounds_.clear();
        }
        const auto existing = cachedBounds_.constFind(font);
        if (existing != cachedBounds_.cend())
            return existing.value();
        const QRect bounds = breadcrumbCapitalBounds(font, dpr);
        if (cachedBounds_.size() == 3)
            cachedBounds_.clear();
        cachedBounds_.insert(font, bounds);
        return bounds;
    }
    qreal physicalCenter() const {
        const qreal dpr = devicePixelRatioF();
        const int top = qRound(search_->mapTo(window(), QPoint(0, search_->height())).y() * dpr);
        const int bottom = qRound(content_->mapTo(window(), QPoint()).y() * dpr);
        const int rowTop = qRound(mapTo(window(), QPoint()).y() * dpr);
        const int rowHeight = qRound(height() * dpr);
        int capitalHeight = 0;
        for (const char* mode : {"current", "previous", "hovered"})
            capitalHeight = qMax(capitalHeight, capitalBounds(breadcrumbFont(mode)).height());
        const qreal offset =
            (rowHeight - capitalHeight) / 2.0 - qRound(kBreadcrumbTextVerticalInset * dpr);
        if (offset < 0) {
            return (top + bottom) / 2.0;
        }
        const qreal rowCenter = rowTop + rowHeight / 2.0;
        return qBound(rowCenter - offset, (top + bottom) / 2.0, rowCenter + offset);
    }

  private:
    QWidget* search_;
    QWidget* content_;
    mutable QHash<QFont, QRect> cachedBounds_;
    mutable qreal cachedDpr_ = 0;
};

const SettingsBreadcrumbPanel& breadcrumbPanel(const QWidget& widget) {
    return *static_cast<const SettingsBreadcrumbPanel*>(widget.parentWidget());
}

// Размеры не зависят от наведения: все три шрифта учитываются заранее.
class SettingsBreadcrumbButton final : public QPushButton {
  public:
    SettingsBreadcrumbButton(const QString& text, QWidget* parent, bool leading)
        : QPushButton(text, parent), leading_(leading) {
        setSettingsTextRole(this, QStringLiteral("Путь настроек"));
        setAccessibleName(text);
        setToolTip(text);
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }
    QSize sizeHint() const override {
        if (cachedSize_.isValid())
            return cachedSize_;
        qreal width = 0;
        for (const char* state : {"current", "previous", "hovered"})
            width = qMax(width, QFontMetricsF(breadcrumbFont(state)).horizontalAdvance(text()));
        cachedSize_ = QSize(qCeil(width) + horizontalPadding(), breadcrumbHeight());
        return cachedSize_;
    }
    QSize minimumSizeHint() const override { return QSize(24, sizeHint().height()); }
    void invalidateMetrics() {
        cachedSize_ = {};
        ink_ = {};
        updateGeometry();
    }
    void refreshAppearance() {
        const auto nextFont = breadcrumbFont(state());
        if (font() != nextFont)
            setFont(nextFont);
        const auto nextSize = sizeHint();
        if (height() != nextSize.height())
            setFixedHeight(nextSize.height());
        update();
    }

  protected:
    bool event(QEvent* event) override {
        const bool handled = QPushButton::event(event);
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave ||
            event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut ||
            event->type() == QEvent::EnabledChange)
            refreshAppearance();
        return handled;
    }
    void changeEvent(QEvent* event) override {
        QPushButton::changeEvent(event);
        if (event->type() == QEvent::FontChange)
            updateGeometry();
    }
    void paintEvent(QPaintEvent*) override {
        const auto mode = state();
        const auto textFont = breadcrumbFont(mode);
        const qreal dpr = devicePixelRatioF();
        const auto label = QFontMetrics(textFont).elidedText(
            text(), Qt::ElideMiddle, qMax(1, width() - horizontalPadding()));
        // Общая высота основных букв сохраняет одну строку для всех подписей:
        // й, д, р, у и многоточие не должны сдвигать её вверх или вниз.
        const auto& panel = breadcrumbPanel(*this);
        const auto bounds = panel.capitalBounds(textFont);
        const qreal center = (bounds.top() + bounds.bottom() + 1) / 2.0;
        const qreal origin = mapTo(window(), QPoint()).y() * dpr;
        const qreal target = panel.physicalCenter();
        const qreal y = (std::round(target - center) - origin) / dpr;
        const auto color = settingsAppearanceColor(QStringLiteral("Путь настроек.") +
                                                   QLatin1String(mode) + QStringLiteral("Text"));
        const auto rasterization = textRasterization(*qApp);
        // Только последняя видимая подпись. Положение относительно панели вычисляется заново.
        if (ink_.isNull() || ink_.devicePixelRatio() != dpr || inkText_ != label ||
            inkColor_ != color || inkFont_ != textFont || inkRasterization_ != rasterization) {
            ink_ = breadcrumbInk(label, textFont, dpr, color);
            inkText_ = label;
            inkColor_ = color;
            inkFont_ = textFont;
            inkRasterization_ = rasterization;
        }
        QPainter painter(this);
        painter.drawImage(QPointF(leading_ ? -2 : 6, y), ink_);
    }

  private:
    int horizontalPadding() const { return leading_ ? 8 : 16; }
    const char* state() const noexcept {
        return !isEnabled() ? "current" : (underMouse() || hasFocus()) ? "hovered" : "previous";
    }
    mutable QSize cachedSize_;
    QImage ink_;
    QString inkText_;
    QFont inkFont_;
    QColor inkColor_;
    TextRasterization inkRasterization_{};
    const bool leading_;
};

// Геометрическая стрелка центрируется по той же видимой высоте, что и буквы.
class SettingsBreadcrumbSeparator final : public QWidget {
  public:
    explicit SettingsBreadcrumbSeparator(QWidget* parent) : QWidget(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }
    QSize sizeHint() const override {
        return QSize(settingsAppearanceNumber(QStringLiteral("Путь настроек.arrowSize")) + 8,
                     breadcrumbHeight());
    }
    void refreshAppearance() {
        if (size() != sizeHint())
            setFixedSize(sizeHint());
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        const qreal dpr = devicePixelRatioF();
        const qreal origin = mapTo(window(), QPoint()).y() * dpr;
        const qreal centerY = (breadcrumbPanel(*this).physicalCenter() - origin) / dpr;
        const qreal half =
            settingsAppearanceNumber(QStringLiteral("Путь настроек.arrowSize")) / 2.0;
        const qreal x = width() / 2.0;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(
            QPen(settingsAppearanceColor(QStringLiteral("Путь настроек.arrow")),
                 settingsAppearanceNumber(QStringLiteral("Путь настроек.arrowStroke")) / 10.0,
                 Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawLine(QPointF(x - half / 2, centerY - half), QPointF(x + half / 2, centerY));
        painter.drawLine(QPointF(x + half / 2, centerY), QPointF(x - half / 2, centerY + half));
    }
};

QScrollBar* categoryScrollBar(QWidget* category) {
    if (auto* scroll = qobject_cast<QScrollArea*>(category))
        return scroll->verticalScrollBar();
    return nullptr;
}

// Общая колонка центрируется между выделением категорий и правым краем окна.
QPair<int, int> settingsColumnGutters(int width) {
    constexpr int maximumColumnWidth = 1000;
    const int categoryGap = settingsAppearanceNumber(QStringLiteral("Общие.categoryGap"));
    const int minimumRight =
        settingsAppearanceNumber(QStringLiteral("Общие.scrollBarGap")) +
        settingsAppearanceNumber(QStringLiteral("Вертикальная прокрутка.extent"));
    const int spare = qMax(minimumRight, width - maximumColumnWidth);
    const int right = qBound(minimumRight, (spare + categoryGap + 1) / 2, spare);
    return {spare - right, right};
}

void alignSettingsContent(QWidget& content) {
    if (auto* layout = content.layout())
        layout->setContentsMargins(0, layout->contentsMargins().top(), 0, 0);
}

class SettingsCardsScrollArea final : public QScrollArea {
  public:
    using QScrollArea::QScrollArea;

    SettingsPageSurface* createCategory(const QString& name) {
        // Поиск и восстановление пути используют дерево всех карточек. Подключаем
        // его к расчёту диапазона прокрутки только при первом выборе категории.
        category_ = new SettingsPageSurface(viewport());
        category_->setObjectName(name);
        return category_;
    }
    void activateCategory() {
        if (widget())
            return;
        setWidget(category_);
        installSmoothScroll(*this, category_->objectName());
    }

    void updateGutters() {
        if (!widget() || !widget()->layout())
            return;
        const auto [leftGutter, rightGutter] = settingsColumnGutters(width());
        const QRect viewportRect = viewport()->geometry();
        const int left = qMax(0, leftGutter - viewportRect.left());
        const int right = qMax(0, rightGutter - (width() - viewportRect.right() - 1));
        auto* layout = widget()->layout();
        const QMargins margins(left, layout->contentsMargins().top(), right, kSettingsBottomGap);
        if (layout->contentsMargins() != margins)
            layout->setContentsMargins(margins);
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        const bool handled = QScrollArea::eventFilter(watched, event);
        if (watched == widget() && event->type() == QEvent::Resize)
            updateGutters();
        return handled;
    }
    bool viewportEvent(QEvent* event) override {
        const bool handled = QScrollArea::viewportEvent(event);
        if (event->type() == QEvent::Resize)
            updateGutters();
        return handled;
    }
    void showEvent(QShowEvent* event) override {
        QScrollArea::showEvent(event);
        updateGutters();
    }

  private:
    SettingsPageSurface* category_ = nullptr;
};

const auto categoryRole = QStringLiteral("Категории");
// Оптическое смещение подписи в логических пикселях.
constexpr auto kCategoryLabelLeftShiftRole = Qt::UserRole;
constexpr auto kCategoryIconFileNameRole = Qt::UserRole + 1;

int categoryNumber(const char* field) {
    return settingsAppearanceNumber(categoryRole + QLatin1Char('.') + QLatin1String(field));
}
QColor categoryColor(const char* field) {
    return settingsAppearanceColor(categoryRole + QLatin1Char('.') + QLatin1String(field));
}
int categoryShadow() {
    return settingsAppearanceToggle(QStringLiteral("Категории.shadowEnabled"))
               ? categoryNumber("shadowWidth")
               : 0;
}
int categoryTrailingMargin() {
    return qMin(categoryShadow(), settingsAppearanceNumber(QStringLiteral("Общие.categoryGap")));
}

// Размер выделения и позиции содержимого рассчитываются в физических пикселях.
// Модель, область нажатия, клавиатурная навигация и подсказки остаются у QListWidget.
class SettingsCategoryDelegate final : public QStyledItemDelegate {
  public:
    explicit SettingsCategoryDelegate(QListWidget* view) : QStyledItemDelegate(view), view_(view) {
        view_->setMouseTracking(true);
        view_->viewport()->installEventFilter(this);
        connect(view_, &QAbstractItemView::entered, this, [this](const QModelIndex& index) {
            if (view_->viewport()->underMouse())
                hoverCategory(index);
        });
        connect(view_, &QAbstractItemView::viewportEntered, this, [this] { hoverCategory({}); });
        const auto invalidateMetrics = [this] { content_.reset(); };
        auto* model = view_->model();
        connect(model, &QAbstractItemModel::dataChanged, this,
                [this](const QModelIndex&, const QModelIndex&, const QList<int>& roles) {
                    if (roles.isEmpty() || roles.contains(Qt::DecorationRole))
                        icons_.clear();
                    content_.reset();
                });
        connect(model, &QAbstractItemModel::rowsInserted, this, invalidateMetrics);
        connect(model, &QAbstractItemModel::rowsRemoved, this, invalidateMetrics);
        connect(model, &QAbstractItemModel::modelReset, this, invalidateMetrics);
    }

    bool setCompact(bool compact) {
        if (compact_ == compact)
            return false;
        compact_ = compact;
        return true;
    }
    bool isCompact() const { return compact_; }

    int width(bool compact) const { return rowSize(compact).width(); }
    void invalidateMetrics() { content_.reset(); }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override {
        return rowSize(compact_);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        const auto row = geometry(compact_);
        const auto origin = view_->viewport()->mapTo(view_->window(), QPoint());
        const QPointF topLeft(
            qRound((origin.x() + option.rect.x() + categoryShadow()) * dpr_) / dpr_ - origin.x(),
            qRound((origin.y() + option.rect.y() + verticalMargin()) * dpr_) / dpr_ - origin.y());
        const QRectF area(topLeft, QSizeF(row.size) / dpr_);
        const int radius = categoryNumber("radius");
        const bool enabled = option.state.testFlag(QStyle::State_Enabled);
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const auto* animation = hovers_.value(index);
        const auto fill = !enabled    ? categoryColor("disabled")
                          : selected  ? categoryColor("selected")
                          : animation ? animation->background(categoryRole)
                                      : categoryColor("background");
        paintRoundedShadow(*painter, area, radius, categoryShadow(),
                           categoryNumber("shadowIntensity"), categoryColor("shadowColor"), origin);
        paintRoundedFill(*painter, area, radius, fill, origin);
        paintRoundedBorder(*painter, area, radius, settingsAppearanceBorderWidth(categoryRole),
                           categoryColor("border"), origin);
        const auto& glyph = icon(index, enabled ? QIcon::Normal : QIcon::Disabled);
        const QPointF iconTopLeft(qFloor(row.iconCenter.x() - glyph.width() / 2.0),
                                  qFloor(row.iconCenter.y() - glyph.height() / 2.0));
        painter->drawImage(topLeft + iconTopLeft / dpr_, glyph);
        if (!compact_) {
            auto& label = textRaster(index);
            const auto color = categoryColor(!enabled   ? "disabledText"
                                             : selected ? "selectedText"
                                                        : "text");
            if (label.color != color) {
                label.color = color;
                label.image = label.block->singleLineImage(color, dpr_);
            }
            const int leftShift = qRound(index.data(kCategoryLabelLeftShiftRole).toInt() * dpr_);
            const QPoint textTopLeft =
                row.textBaseline - QPoint(leftShift, label.block->lastBaseline);
            painter->drawImage(topLeft + QPointF(textTopLeft) / dpr_, label.image);
        }
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == view_->viewport()) {
            if (event->type() == QEvent::Enter) {
                hoverCategory(
                    view_->indexAt(static_cast<QEnterEvent*>(event)->position().toPoint()));
            } else if (event->type() == QEvent::Leave) {
                hoverCategory({});
            } else if (event->type() == QEvent::Hide) {
                hovered_ = QModelIndex();
                for (auto* animation : hovers_)
                    animation->setHovered(false, false);
            }
        }
        return QStyledItemDelegate::eventFilter(watched, event);
    }

  private:
    struct RowGeometry {
        QSize size;
        QPointF iconCenter;
        QPoint textBaseline;
    };
    struct ContentMetrics {
        QSize iconSize{0, 0};
        QRect textBounds;
        QSize normalRow;
        QSize compactRow;
    };
    struct TextRaster {
        std::shared_ptr<SettingsTextBlock> block;
        QColor color;
        QImage image;
    };

    int verticalMargin() const { return qMax(categoryShadow(), categoryNumber("spacing")); }

    void updateRasters() const {
        const auto dpr = view_->devicePixelRatioF();
        const auto font = view_->font();
        const auto mode = textRasterization(*qApp);
        if (dpr_ != dpr || iconSize_ != view_->iconSize()) {
            icons_.clear();
            iconSize_ = view_->iconSize();
            content_.reset();
        }
        if (dpr_ == dpr && font_ == font && mode_ == mode)
            return;
        dpr_ = dpr;
        font_ = font;
        mode_ = mode;
        labels_.clear();
        content_.reset();
        auto referenceFont = font_;
        referenceFont.setUnderline(false);
        referenceFont.setOverline(false);
        referenceFont.setStrikeOut(false);
        const SettingsTextBlock capital(QStringLiteral("Н"), referenceFont, view_->viewport(), 100,
                                        dpr_);
        capitalCenter_ = capital.mainHeight / 2.0 - capital.lastBaseline;
    }

    const QImage& icon(const QModelIndex& index, QIcon::Mode mode = QIcon::Normal) const {
        const auto glyph = index.data(Qt::DecorationRole).value<QIcon>();
        const auto key = qMakePair(glyph.cacheKey(), static_cast<int>(mode));
        auto found = icons_.constFind(key);
        if (found != icons_.cend())
            return found.value();
        const auto raster = glyph.pixmap(iconSize_, dpr_, mode).toImage();
        QRect ink;
        for (int y = 0; y < raster.height(); ++y)
            for (int x = 0; x < raster.width(); ++x)
                if (qAlpha(raster.pixel(x, y)) > 0)
                    ink |= QRect(x, y, 1, 1);
        auto cropped = ink.isEmpty() ? QImage{} : raster.copy(ink);
        if (!cropped.isNull())
            cropped.setDevicePixelRatio(dpr_);
        return icons_.insert(key, std::move(cropped)).value();
    }

    TextRaster& textRaster(const QModelIndex& index) const {
        const auto text = index.data(Qt::DisplayRole).toString();
        auto& label = labels_[text];
        if (!label.block)
            label.block = std::make_shared<SettingsTextBlock>(
                text, font_, view_->viewport(), QFontMetricsF(font_).horizontalAdvance(text) + 4,
                dpr_, true);
        return label;
    }

    ContentMetrics& contentMetrics() const {
        updateRasters();
        if (!content_) {
            content_.emplace();
            for (int row = 0; row < view_->count(); ++row) {
                const auto index = view_->model()->index(row, 0);
                content_->iconSize = content_->iconSize.expandedTo(icon(index).size());
                const auto& text = *textRaster(index).block;
                content_->textBounds |= QRect(0, -text.lastBaseline, text.inkWidth, text.height);
            }
        }
        return *content_;
    }

    RowGeometry geometry(bool compact) const {
        const auto& content = contentMetrics();
        const auto iconSize = content.iconSize;
        const int left = qRound(categoryNumber("iconInset") * dpr_);
        const int vertical = qRound(categoryNumber("paddingY") * dpr_);
        const qreal iconCenterX = left + iconSize.width() / 2.0;
        if (compact)
            return {{2 * left + iconSize.width(), 2 * vertical + iconSize.height()},
                    {iconCenterX, vertical + iconSize.height() / 2.0},
                    {}};

        // Общая базовая линия сохраняет положение текста. Иконки центрируем по высоте
        // заглавных, а в высоте выделения учитываем также выступающие части всех букв.
        const int iconTop = qFloor(capitalCenter_ - iconSize.height() / 2.0);
        const QRect visible = content.textBounds.united(QRect(QPoint(0, iconTop), iconSize));
        const int baseline = vertical - visible.top();
        const int textX = left + iconSize.width() + qRound(categoryNumber("iconTextGap") * dpr_);
        const int right = qRound(categoryNumber("textInset") * dpr_);
        return {{textX + content.textBounds.width() + right, visible.height() + 2 * vertical},
                {iconCenterX, baseline + capitalCenter_},
                {textX, baseline}};
    }

    QSize rowSize(bool compact) const {
        auto& content = contentMetrics();
        auto& row = compact ? content.compactRow : content.normalRow;
        if (!row.isValid()) {
            const auto size = geometry(compact).size;
            row = {qCeil(size.width() / dpr_) + categoryShadow() + categoryTrailingMargin(),
                   qCeil(size.height() / dpr_) + 2 * verticalMargin()};
        }
        return row;
    }

    void hoverCategory(const QModelIndex& index) {
        if (hovered_ == index)
            return;
        if (auto* previous = hovers_.value(hovered_))
            previous->setHovered(false);
        hovered_ = index;
        if (!index.isValid() || !view_->viewport()->isVisible())
            return;
        auto*& animation = hovers_[hovered_];
        if (!animation) {
            animation = new SettingsCardHoverAnimation(this);
            connect(animation, &QVariantAnimation::valueChanged, this, [this, row = hovered_] {
                if (row.isValid())
                    view_->viewport()->update(view_->visualRect(row));
            });
        }
        animation->setHovered(true);
    }

    QListWidget* const view_;
    bool compact_ = false;
    mutable qreal dpr_ = 0;
    mutable QFont font_;
    mutable QSize iconSize_;
    mutable TextRasterization mode_ = TextRasterization::FreeTypeGray;
    mutable qreal capitalCenter_ = 0;
    mutable std::optional<ContentMetrics> content_;
    mutable QHash<QString, TextRaster> labels_;
    mutable QHash<QPair<qint64, int>, QImage> icons_;
    QPersistentModelIndex hovered_;
    QHash<QPersistentModelIndex, SettingsCardHoverAnimation*> hovers_;
};

// Ширина навигации следует за самой широкой строкой и текущим шрифтом.
class SettingsCategoryList final : public SettingsListWidget {
  public:
    explicit SettingsCategoryList(QWidget* parent)
        : SettingsListWidget(parent), delegate_(new SettingsCategoryDelegate(this)) {
        setIconSize(QSize(20, 20));
        // При переполнении полоса остаётся снаружи зазора между выделением и карточкой.
        setLayoutDirection(Qt::RightToLeft);
        setItemDelegate(delegate_);
        setProperty("settingsAppearanceDelegate", true);
        connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, [this] { updateGeometry(); });
    }

    void fitToPage(int availableWidth) {
        if (delegate_->setCompact(availableWidth < delegate_->width(false) + 340)) {
            doItemsLayout();
            if (currentItem())
                scrollToItem(currentItem());
            updateGeometry();
        }
    }

    void invalidateMetrics() { delegate_->invalidateMetrics(); }

    QSize sizeHint() const override {
        QSize result = QListWidget::sizeHint();
        result.setWidth(widthHint(delegate_->isCompact()));
        return result;
    }

    QSize minimumSizeHint() const override {
        QSize result = QListWidget::minimumSizeHint();
        result.setWidth(widthHint(true));
        return result;
    }

  protected:
    void resizeEvent(QResizeEvent* event) override {
        QListWidget::resizeEvent(event);
        if (currentItem())
            scrollToItem(currentItem());
    }

  private:
    int widthHint(bool compact) const {
        const auto* bar = verticalScrollBar();
        return delegate_->width(compact) + (bar->maximum() > 0 ? bar->sizeHint().width() : 0);
    }
    SettingsCategoryDelegate* const delegate_;
};

class MenuVisibilityPage final : public QWidget {
  public:
    explicit MenuVisibilityPage(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("menuVisibilityDialog"));
        setWindowTitle(tr("Отображение функций"));

        hidePanel_ = new SettingsSwitch(tr("Скрывать панель меню"), this);
        hidePanel_->setObjectName(QStringLiteral("hideCommandBarCheckBox"));
        connect(hidePanel_, &QCheckBox::toggled, this,
                [](bool hidden) { setCommandBarHidden(*qApp, hidden); });
        auto* tabs = new SettingsTabWidget(this);
        installSmoothTabScroll(*tabs->tabBar(), QStringLiteral("menuVisibilityTabs"));
        for (const auto surface : {MenuSurface::CommandBar, MenuSurface::EditorContextMenu}) {
            const int index = static_cast<int>(surface);
            auto* content = new QWidget(tabs);
            auto* contentLayout = new QVBoxLayout(content);
            auto* order = addSettingsColumnCard(contentLayout, {});
            auto* list = new SettingsListWidget(content);
            list->setProperty("settingsCommandList", true);
            list->setObjectName(menuSurfaceId(surface) + QStringLiteral("OrderList"));
            installSmoothScroll(*list, list->objectName());
            list->setAccessibleName(tr("Функции и разделители"));
            lists_[index] = list;
            order->addWidget(list);
            auto* controls = new QHBoxLayout;
            up_[index] = new SettingsPushButton(tr("Выше"), content);
            down_[index] = new SettingsPushButton(tr("Ниже"), content);
            auto* reset = new SettingsPushButton(tr("Сбросить расположение"), content);
            up_[index]->setObjectName(menuSurfaceId(surface) + QStringLiteral("MoveUpButton"));
            down_[index]->setObjectName(menuSurfaceId(surface) + QStringLiteral("MoveDownButton"));
            reset->setObjectName(menuSurfaceId(surface) + QStringLiteral("ResetOrderButton"));
            controls->addWidget(up_[index]);
            controls->addWidget(down_[index]);
            controls->addStretch();
            order->addLayout(controls);
            addSettingsResetCard(contentLayout, tr("Порядок команд и разделителей"), reset);
            connect(list, &QListWidget::itemChanged, this, [surface](QListWidgetItem* item) {
                const auto name = item->data(Qt::UserRole).toString();
                if (name != kMenuSeparatorId) {
                    setMenuFunctionVisible(*qApp, surface, name, item->checkState() == Qt::Checked);
                }
            });
            connect(list, &QListWidget::currentRowChanged, this,
                    [this, index] { updateMoveButtons(index); });
            connect(up_[index], &QPushButton::clicked, this,
                    [this, index] { moveSelected(index, -1); });
            connect(down_[index], &QPushButton::clicked, this,
                    [this, index] { moveSelected(index, 1); });
            connect(reset, &QPushButton::clicked, this, [surface] {
                setMenuFunctionOrder(*qApp, surface, defaultMenuFunctionOrder(surface));
            });
            tabs->addTab(content, surface == MenuSurface::CommandBar ? tr("Панель меню")
                                                                     : tr("Меню редактора"));
        }
        auto* note =
            new QLabel(tr("Изменения применяются сразу во всех окнах. Горячие клавиши "
                          "продолжают работать. Настройки можно открыть сочетанием «Ctrl+,».\n"
                          "Выберите пункт и используйте «Выше» или «Ниже». Разделители "
                          "нельзя ставить в начало или конец списка."),
                       this);
        note->setWordWrap(true);
        setSettingsTextRole(note, QStringLiteral("Пояснения"));
        auto* showAll = new SettingsPushButton(tr("Показать все функции"), this);
        showAll->setObjectName(QStringLiteral("showAllMenuFunctionsButton"));
        connect(showAll, &QPushButton::clicked, this, [] { showAllMenuFunctions(*qApp); });
        auto* layout = new QVBoxLayout(this);
        layout->addWidget(hidePanel_);
        layout->addWidget(tabs);
        layout->addWidget(note);
        layout->addWidget(showAll);

        refreshValues();
        qApp->installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
            static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() ==
                kMenuVisibilityProperty) {
            refreshValues();
        }
        return QWidget::eventFilter(watched, event);
    }

  private:
    QStringList listOrder(int index) const {
        QStringList result;
        for (int row = 0; row < lists_[index]->count(); ++row) {
            result.append(lists_[index]->item(row)->data(Qt::UserRole).toString());
        }
        return result;
    }

    void updateMoveButtons(int index) {
        const int row = lists_[index]->currentRow();
        const auto order = listOrder(index);
        for (int delta : {-1, 1}) {
            auto candidate = order;
            const int target = row + delta;
            bool allowed = row >= 0 && target >= 0 && target < candidate.size();
            if (allowed) {
                candidate.swapItemsAt(row, target);
                allowed = validMenuFunctionOrder(static_cast<MenuSurface>(index), candidate);
            }
            (delta < 0 ? up_[index] : down_[index])->setEnabled(allowed);
        }
    }

    void moveSelected(int index, int delta) {
        auto order = listOrder(index);
        const int row = lists_[index]->currentRow();
        const int target = row + delta;
        if (row < 0 || target < 0 || target >= order.size()) {
            return;
        }
        order.swapItemsAt(row, target);
        if (setMenuFunctionOrder(*qApp, static_cast<MenuSurface>(index), order)) {
            lists_[index]->setCurrentRow(target);
        }
    }

    void refreshValues() {
        const QSignalBlocker hideBlocker(hidePanel_);
        hidePanel_->setChecked(commandBarHidden(*qApp));
        for (int index = 0; index < 2; ++index) {
            auto* list = lists_[index];
            const QSignalBlocker blocker(list);
            const auto surface = static_cast<MenuSurface>(index);
            const auto order = menuFunctionOrder(*qApp, surface);
            if (listOrder(index) != order) {
                const auto selected = list->currentItem()
                                          ? list->currentItem()->data(Qt::UserRole).toString()
                                          : QString();
                list->clear();
                for (const auto& name : order) {
                    auto* owner = window();
                    auto* action = owner ? owner->findChild<QAction*>(name) : nullptr;
                    auto* item = new QListWidgetItem(name == kMenuSeparatorId
                                                         ? tr("— Разделитель —")
                                                         : (action ? action->text() : name),
                                                     list);
                    item->setData(Qt::UserRole, name);
                    if (name != kMenuSeparatorId) {
                        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
                                       Qt::ItemIsUserCheckable);
                    } else {
                        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                    }
                    if (name == selected) {
                        list->setCurrentItem(item);
                    }
                }
                if (list->currentRow() < 0) {
                    list->setCurrentRow(0);
                }
            }
            for (int row = 0; row < list->count(); ++row) {
                auto* item = list->item(row);
                const auto name = item->data(Qt::UserRole).toString();
                if (name != kMenuSeparatorId) {
                    item->setCheckState(menuFunctionVisible(*qApp, surface, name) ? Qt::Checked
                                                                                  : Qt::Unchecked);
                }
            }
            updateMoveButtons(index);
        }
    }

    QCheckBox* hidePanel_ = nullptr;
    QListWidget* lists_[2]{};
    QPushButton* up_[2]{};
    QPushButton* down_[2]{};
};

QString settingsText(const char* sourceText) {
    return QCoreApplication::translate("SettingsPage", sourceText);
}

using StatusGroupMember = StatusBarGroup StatusBarSettings::*;

void addStatusOrderList(QVBoxLayout* layout, const QString& title, const QString& prefix,
                        StatusGroupMember member) {
    auto* card = addSettingsColumnCard(layout, title);
    auto* parent = card->parentWidget();
    auto* list = new SettingsListWidget(parent);
    list->setObjectName(prefix + QStringLiteral("OrderList"));
    list->setProperty("settingsCommandList", true);
    list->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    list->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    list->setAccessibleName(title);
    installSmoothScroll(*list, list->objectName());
    card->addWidget(list);
    auto* buttons = new QHBoxLayout;
    card->addLayout(buttons);
    auto* up = new SettingsPushButton(settingsText("Выше"), parent);
    auto* down = new SettingsPushButton(settingsText("Ниже"), parent);
    auto* reset = new SettingsPushButton(settingsText("Сбросить"), parent);
    up->setObjectName(prefix + QStringLiteral("MoveUpButton"));
    down->setObjectName(prefix + QStringLiteral("MoveDownButton"));
    reset->setObjectName(prefix + QStringLiteral("ResetButton"));
    reset->setToolTip(settingsText("Восстановить порядок и показать все элементы группы"));
    buttons->addWidget(up);
    buttons->addWidget(down);
    buttons->addStretch();
    buttons->addWidget(reset);
    const auto updateButtons = [list, up, down] {
        up->setEnabled(list->currentRow() > 0);
        down->setEnabled(list->currentRow() >= 0 && list->currentRow() + 1 < list->count());
    };
    const auto refresh = [list, member, updateButtons] {
        const QSignalBlocker blocker(list);
        const auto group = statusBarSettings(*qApp).*member;
        const auto selected = list->currentItem()
                                  ? list->currentItem()->data(Qt::UserRole).toString()
                                  : group.order.first();
        const QHash<QString, QString> titles{
            {QStringLiteral("inputModeLabel"), settingsText("Режим перезаписи (OVR)")},
            {QStringLiteral("positionLabel"), settingsText("Позиция курсора")},
            {QStringLiteral("characterCountLabel"), settingsText("Количество символов")},
            {QStringLiteral("wordCountLabel"), settingsText("Количество слов")},
            {QStringLiteral("lineCountLabel"), settingsText("Количество строк")},
            {QStringLiteral("encodingLabel"), settingsText("Кодировка")},
            {QStringLiteral("lineEndingLabel"), settingsText("Окончание строк")},
            {QStringLiteral("zoomLabel"), settingsText("Масштаб")}};
        for (int row = 0; row < group.order.size(); ++row) {
            const auto& id = group.order.at(row);
            auto* item = list->item(row);
            if (!item) {
                item = new QListWidgetItem(list);
                item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            }
            if (item->data(Qt::UserRole).toString() != id) {
                item->setData(Qt::UserRole, id);
                item->setText(titles.value(id));
            }
            item->setCheckState(group.hidden.contains(id) ? Qt::Unchecked : Qt::Checked);
            if (id == selected)
                list->setCurrentRow(row);
        }
        updateButtons();
    };
    refresh();
    watchSettings(list, refresh);
    QObject::connect(list, &QListWidget::currentRowChanged, list, updateButtons);
    QObject::connect(list, &QListWidget::itemChanged, list, [member](QListWidgetItem* item) {
        auto settings = statusBarSettings(*qApp);
        auto& hidden = (settings.*member).hidden;
        const auto id = item->data(Qt::UserRole).toString();
        if (item->checkState() == Qt::Checked)
            hidden.remove(id);
        else
            hidden.insert(id);
        setStatusBarSettings(*qApp, settings);
    });
    const auto move = [list, member](int delta) {
        auto settings = statusBarSettings(*qApp);
        auto& order = (settings.*member).order;
        const int row = list->currentRow();
        if (row >= 0 && row + delta >= 0 && row + delta < order.size()) {
            order.swapItemsAt(row, row + delta);
            setStatusBarSettings(*qApp, settings);
        }
    };
    QObject::connect(up, &QPushButton::clicked, list, [move] { move(-1); });
    QObject::connect(down, &QPushButton::clicked, list, [move] { move(1); });
    QObject::connect(reset, &QPushButton::clicked, list, [member] {
        auto settings = statusBarSettings(*qApp);
        auto& group = settings.*member;
        group.order = (StatusBarSettings{}.*member).order;
        group.hidden.clear();
        setStatusBarSettings(*qApp, settings);
    });
}

QWidget* createStatusOrderPage(QWidget* parent) {
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    auto* note =
        new QLabel(settingsText("Отметьте нужные элементы. Порядок сверху вниз соответствует "
                                "порядку слева направо в строке состояния."),
                   page);
    note->setWordWrap(true);
    setSettingsTextRole(note, QStringLiteral("Пояснения"));
    layout->addWidget(note);
    addStatusOrderList(layout, settingsText("Курсор и статистика"),
                       QStringLiteral("statusStatistics"), &StatusBarSettings::statistics);
    addStatusOrderList(layout, settingsText("Формат и масштаб"), QStringLiteral("statusFormat"),
                       &StatusBarSettings::format);
    return page;
}

class TitleBarColorPage final : public QWidget {
  public:
    explicit TitleBarColorPage(TitleBar* titleBar, QWidget* parent, bool hiddenCommandBar = false)
        : QWidget(parent), titleBar_(titleBar), hiddenCommandBar_(hiddenCommandBar) {
        setObjectName(hiddenCommandBar ? QStringLiteral("hiddenCommandBarColorsPage")
                                       : QStringLiteral("titleBarColorDialog"));
        setWindowTitle(hiddenCommandBar ? settingsText("Панель команд")
                                        : settingsText("Цвета панели заголовка"));

        auto* layout = new QVBoxLayout(this);
        auto* content = new QWidget(this);
        auto* cards = new QVBoxLayout(content);
        QHash<QString, QFormLayout*> forms;
        QList<std::pair<SettingsColorButton*, QColor TitleBarColorScheme::*>> buttons;
        for (const auto& field : kTitleBarColorFields) {
            if (!hiddenCommandBar && (field.value == &TitleBarColorScheme::activeTabText ||
                                      field.value == &TitleBarColorScheme::inactiveTabText)) {
                continue;
            }
            const auto id = QString::fromLatin1(field.key);
            const QString title = id.startsWith(QStringLiteral("window")) ||
                                          id.startsWith(QStringLiteral("closeWindow"))
                                      ? settingsText("Кнопки окна")
                                  : id.startsWith(QStringLiteral("activeTab")) ||
                                          id.startsWith(QStringLiteral("inactiveTab")) ||
                                          id == QStringLiteral("tabSeparator")
                                      ? settingsText("Вкладки")
                                  : id == QStringLiteral("panelBackground")
                                      ? settingsText("Фон панели")
                                      : settingsText("Навигация вкладок");
            auto* form = forms.value(title);
            if (!form) {
                form = addSettingsCard(cards, title);
                forms.insert(title, form);
            }
            const bool sharedEditorColor =
                hiddenCommandBar && field.value == &TitleBarColorScheme::activeTabBackground;
            const auto label = sharedEditorColor
                                   ? settingsText("Фон текстового поля и активной вкладки")
                                   : settingsText(field.label);
            auto* button = new SettingsColorButton(content);
            button->setObjectName((hiddenCommandBar ? QStringLiteral("hiddenCommandBarColorButton_")
                                                    : QStringLiteral("titleBarColorButton_")) +
                                  id);
            button->setProperty("notexTitleBarColorRole", id);
            button->setAccessibleName(settingsText("Выбрать цвет: %1").arg(label));
            buttons.append({button, field.value});
            connect(button, &QPushButton::clicked, this,
                    [this, button, field, id, label, sharedEditorColor] {
                        button->choose(
                            settingsText("Цвет: %1").arg(label), editableColors().*field.value,
                            [this, button, field, id, sharedEditorColor](const QColor& selected) {
                                if (sharedEditorColor) {
                                    setAppearanceColor(*qApp, AppearanceColorRole::EditorBackground,
                                                       selected);
                                } else if (hiddenCommandBar_) {
                                    auto overrides = titleBar_->hiddenCommandBarColors();
                                    overrides.insert(id, selected);
                                    titleBar_->setHiddenCommandBarColors(overrides);
                                } else {
                                    auto colors = titleBar_->colorScheme();
                                    colors.*field.value = selected;
                                    titleBar_->setColorScheme(colors);
                                }
                                setSettingsColorButton(button, selected);
                            });
                    });
            form->addRow(label + QStringLiteral(":"), button);
        }
        layout->addWidget(content);

        if (hiddenCommandBar) {
            auto* reset = new SettingsPushButton(
                settingsText("Вернуть автоматические цвета заголовка"), this);
            reset->setObjectName(QStringLiteral("hiddenCommandBarResetColorsButton"));
            connect(reset, &QPushButton::clicked, this,
                    [this] { titleBar_->setHiddenCommandBarColors({}); });
            layout->addWidget(reset, 0, Qt::AlignLeft);
        }

        const auto refresh = [this, buttons] {
            const auto colors = editableColors();
            for (const auto& [button, field] : buttons) {
                setSettingsColorButton(button, colors.*field);
            }
        };
        refresh();
        watchSettings(this, refresh);
    }

  private:
    [[nodiscard]] TitleBarColorScheme editableColors() const {
        if (!hiddenCommandBar_) {
            return titleBar_->colorScheme();
        }
        auto colors = titleBar_->hiddenCommandBarColorScheme();
        colors.activeTabBackground = appearanceColor(*qApp, AppearanceColorRole::EditorBackground);
        return colors;
    }

    TitleBar* const titleBar_;
    const bool hiddenCommandBar_;
};

struct AppearanceColorEntry final {
    AppearanceColorRole role;
    const char* label;
    const char* objectName;
};

class AppearanceColorPage final : public QWidget {
  public:
    explicit AppearanceColorPage(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("appearanceColorDialog"));
        setWindowTitle(settingsText("Цвета панелей и редактора"));

        auto* cards = new QVBoxLayout(this);
        QHash<QString, QFormLayout*> forms;
        const std::initializer_list<AppearanceColorEntry> entries = {
            {AppearanceColorRole::CommandBarBackground, "Панель меню", "commandBarBackground"},
            {AppearanceColorRole::CommandBarHighlight, "Выделение на панели меню",
             "commandBarHighlight"},
            {AppearanceColorRole::CommandBarSeparator, "Разделители на панели меню",
             "commandBarSeparator"},
            {AppearanceColorRole::CommandOverflowHighlight, "Выделение стрелки скрытых команд",
             "commandOverflowHighlight"},
            {AppearanceColorRole::CommandOverflowArrow, "Стрелка скрытых команд",
             "commandOverflowArrow"},
            {AppearanceColorRole::StatusBarBackground, "Строка состояния", "statusBarBackground"},
            {AppearanceColorRole::StatusBarHighlight, "Выделение в строке состояния",
             "statusBarHighlight"},
            {AppearanceColorRole::EditorBackground, "Текстовое поле", "editorBackground"},
            {AppearanceColorRole::EditorCurrentLine, "Текущая строка", "editorCurrentLine"},
            {AppearanceColorRole::EditorSelection, "Выделение текста", "editorSelection"},
            {AppearanceColorRole::EditorCaret, "Текстовый курсор", "editorCaret"},
            {AppearanceColorRole::EditorScrollBarHandle, "Ползунки прокрутки без наведения",
             "editorScrollBarHandle"},
            {AppearanceColorRole::EditorScrollBarHandleHover, "Ползунки прокрутки при наведении",
             "editorScrollBarHandleHover"},
            {AppearanceColorRole::EditorScrollBarArrow, "Стрелки прокрутки",
             "editorScrollBarArrow"},
            {AppearanceColorRole::EditorScrollBarTrack, "Зоны полос прокрутки",
             "editorScrollBarTrack"},
        };
        for (const AppearanceColorEntry& entry : entries) {
            const QLatin1String id(entry.objectName);
            const QString title =
                id.startsWith(QLatin1String("command"))        ? settingsText("Панель меню")
                : id.startsWith(QLatin1String("status"))       ? settingsText("Строка состояния")
                : id.startsWith(QLatin1String("editorScroll")) ? settingsText("Прокрутка редактора")
                                                               : settingsText("Текстовое поле");
            auto* form = forms.value(title);
            if (!form) {
                form = addSettingsCard(cards, title);
                forms.insert(title, form);
            }
            auto* button = new SettingsColorButton(this);
            button->setObjectName(QStringLiteral("appearanceColorButton_") +
                                  QString::fromLatin1(entry.objectName));
            button->setProperty("notexAppearanceColorRole", static_cast<int>(entry.role));
            button->setAccessibleName(
                settingsText("Выбрать цвет: %1").arg(settingsText(entry.label)));
            setSettingsColorButton(button, appearanceColor(*qApp, entry.role));
            connect(button, &QPushButton::clicked, this, [this, button, entry] {
                button->choose(settingsText(entry.label), appearanceColor(*qApp, entry.role),
                               [button, entry](const QColor& selected) {
                                   setAppearanceColor(*qApp, entry.role, selected);
                                   setSettingsColorButton(button, selected);
                               });
            });
            watchSettings(this, [button, entry] {
                setSettingsColorButton(button, appearanceColor(*qApp, entry.role));
            });
            form->addRow(settingsText(entry.label) + QStringLiteral(":"), button);
        }
    }
};

class EditorShadowPage final : public QWidget {
  public:
    explicit EditorShadowPage(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("editorShadowDialog"));
        setWindowTitle(settingsText("Тень текстового поля"));

        const EditorShadowSettings shadow = editorShadowSettings(*qApp);

        auto* form = addSettingsCard(new QVBoxLayout(this), {});
        auto* enabled = new SettingsSwitch(settingsText("Показывать тень"), this);
        enabled->setObjectName(QStringLiteral("editorShadowEnabledCheckBox"));
        enabled->setChecked(shadow.enabled);
        connect(enabled, &QCheckBox::toggled, this,
                [](const bool checked) { setEditorShadowEnabled(*qApp, checked); });
        form->addRow(enabled);

        auto* width = new SettingsSpinBox(this);
        width->setObjectName(QStringLiteral("editorShadowWidthSpinBox"));
        const auto widthLabel = settingsText("Ширина:");
        width->setAccessibleName(widthLabel);
        width->setRange(1, 12);
        width->setSuffix(QStringLiteral(" px"));
        width->setValue(shadow.width);
        connect(width, &QSpinBox::valueChanged, this,
                [](const int value) { setEditorShadowWidth(*qApp, value); });
        form->addRow(widthLabel, width);

        auto* color = new SettingsColorButton(this);
        color->setObjectName(QStringLiteral("editorShadowColorButton"));
        color->setAccessibleName(settingsText("Выбрать цвет тени"));
        setSettingsColorButton(color, shadow.color);
        connect(color, &QPushButton::clicked, this, [this, color] {
            color->choose(settingsText("Цвет тени"), editorShadowSettings(*qApp).color,
                          [color](const QColor& selected) {
                              setEditorShadowColor(*qApp, selected);
                              setSettingsColorButton(color, selected);
                          });
        });
        form->addRow(settingsText("Цвет:"), color);

        auto* intensity = new SettingsSpinBox(this);
        intensity->setObjectName(QStringLiteral("editorShadowIntensitySpinBox"));
        const auto intensityLabel = settingsText("Интенсивность:");
        intensity->setAccessibleName(intensityLabel);
        intensity->setRange(0, 100);
        intensity->setSuffix(QStringLiteral(" %"));
        intensity->setValue(shadow.intensity);
        connect(intensity, &QSpinBox::valueChanged, this,
                [](const int value) { setEditorShadowIntensity(*qApp, value); });
        form->addRow(intensityLabel, intensity);
        watchSettings(this, [enabled, width, color, intensity] {
            const auto current = editorShadowSettings(*qApp);
            const QSignalBlocker a(enabled), b(width), c(intensity);
            enabled->setChecked(current.enabled);
            width->setValue(current.width);
            intensity->setValue(current.intensity);
            setSettingsColorButton(color, current.color);
        });
    }
};

QColor findPanelColor(const FindPanelAppearance& value, FindPanelColorPart part) {
    switch (part) {
    case FindPanelColorPart::Background:
        return value.background;
    case FindPanelColorPart::FieldBackground:
        return value.fieldBackground;
    case FindPanelColorPart::ButtonBackground:
        return value.buttonBackground;
    case FindPanelColorPart::Glyph:
        return value.glyph;
    case FindPanelColorPart::DisabledGlyph:
        return value.disabledGlyph;
    case FindPanelColorPart::Text:
        return value.text;
    case FindPanelColorPart::Placeholder:
        return value.placeholder;
    case FindPanelColorPart::FieldSelection:
        return value.fieldSelection;
    case FindPanelColorPart::Border:
        return value.border;
    case FindPanelColorPart::Shadow:
        return value.shadowColor;
    case FindPanelColorPart::FieldBorder:
        return value.fieldBorder;
    case FindPanelColorPart::FieldFocusBorder:
        return value.fieldFocusBorder;
    case FindPanelColorPart::FieldShadow:
        return value.fieldShadowColor;
    }
    return {};
}

class FindPanelAppearancePage final : public QWidget {
  public:
    explicit FindPanelAppearancePage(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("findPanelAppearanceDialog"));
        setWindowTitle(settingsText("Внешний вид встроенных панелей"));

        const FindPanelAppearance appearance = findPanelAppearance(*qApp);
        auto* content = new QWidget(this);
        auto* contentLayout = new QVBoxLayout(content);
        const auto groupForm = [contentLayout](const char* title) {
            return addSettingsCard(contentLayout, settingsText(title));
        };
        const auto addColor = [this](QFormLayout* form, const char* label, const char* objectName,
                                     const FindPanelColorPart part, const QColor& initial) {
            auto* button = new SettingsColorButton(this);
            button->setObjectName(QString::fromLatin1(objectName));
            button->setAccessibleName(settingsText("Выбрать цвет: %1").arg(settingsText(label)));
            setSettingsColorButton(button, initial);
            connect(button, &QPushButton::clicked, this, [this, button, label, part] {
                button->choose(settingsText(label),
                               button->property("notexSelectedColor").value<QColor>(),
                               [button, part](const QColor& selected) {
                                   setFindPanelColor(*qApp, part, selected);
                                   setSettingsColorButton(button, selected);
                               });
            });
            watchSettings(this, [button, part] {
                setSettingsColorButton(button, findPanelColor(findPanelAppearance(*qApp), part));
            });
            form->addRow(settingsText(label) + QStringLiteral(":"), button);
            return button;
        };
        const auto addCheck = [this](QFormLayout* form, const char* label, const char* objectName,
                                     const bool initial, auto setter) {
            auto* check = new SettingsSwitch(settingsText(label), this);
            check->setObjectName(QString::fromLatin1(objectName));
            check->setChecked(initial);
            connect(check, &QCheckBox::toggled, this,
                    [setter](const bool enabled) { setter(*qApp, enabled); });
            watchSettings(this, [check, name = QString::fromLatin1(objectName)] {
                const auto current = findPanelAppearance(*qApp);
                const bool value =
                    name == "findPanelBorderEnabledCheckBox"        ? current.borderEnabled
                    : name == "findPanelShadowEnabledCheckBox"      ? current.shadowEnabled
                    : name == "findPanelFieldBorderEnabledCheckBox" ? current.fieldBorderEnabled
                                                                    : current.fieldShadowEnabled;
                const QSignalBlocker blocker(check);
                check->setChecked(value);
            });
            form->addRow(check);
        };
        const auto addSpin = [this](QFormLayout* form, const char* label, const char* objectName,
                                    const int initial, const int maximum, const char* suffix,
                                    auto setter) {
            auto* spin = new SettingsSpinBox(this);
            spin->setObjectName(QString::fromLatin1(objectName));
            spin->setAccessibleName(settingsText(label) + QStringLiteral(":"));
            spin->setRange(maximum == 100 ? 0 : 1, maximum);
            spin->setSuffix(settingsText(suffix));
            spin->setValue(initial);
            connect(spin, &QSpinBox::valueChanged, this,
                    [setter](const int value) { setter(*qApp, value); });
            watchSettings(this, [spin, name = QString::fromLatin1(objectName)] {
                const auto current = findPanelAppearance(*qApp);
                const int value =
                    name == "findPanelBorderWidthSpinBox"        ? current.borderWidth
                    : name == "findPanelShadowWidthSpinBox"      ? current.shadowWidth
                    : name == "findPanelShadowIntensitySpinBox"  ? current.shadowIntensity
                    : name == "findPanelFieldBorderWidthSpinBox" ? current.fieldBorderWidth
                    : name == "findPanelFieldShadowWidthSpinBox" ? current.fieldShadowWidth
                                                                 : current.fieldShadowIntensity;
                const QSignalBlocker blocker(spin);
                spin->setValue(value);
            });
            form->addRow(settingsText(label) + QStringLiteral(":"), spin);
        };

        auto* fontForm = groupForm("Шрифты полей");
        const auto addFont = [this, fontForm](const char* label, const char* objectName,
                                              const char* title, const bool placeholder) {
            auto* button = new SettingsPushButton(this);
            button->setObjectName(QString::fromLatin1(objectName));
            button->setAccessibleName(settingsText(label));
            const auto refresh = [button, placeholder] {
                const auto current = findPanelAppearance(*qApp);
                const auto font =
                    toLogicalPixelFont(placeholder ? current.placeholderFont : current.fieldFont);
                button->setText(
                    settingsText("%1 · %2 px").arg(font.family()).arg(font.pixelSize()));
            };
            refresh();
            watchSettings(button, refresh);
            connect(button, &QPushButton::clicked, this, [button, title, placeholder] {
                const auto current = findPanelAppearance(*qApp);
                editSettingsFont(button, settingsText(title),
                                 placeholder ? current.placeholderFont : current.fieldFont,
                                 placeholder ? current.placeholder : current.text,
                                 [placeholder](const QFont& selected, const QColor& color) {
                                     setFindPanelColor(*qApp,
                                                       placeholder ? FindPanelColorPart::Placeholder
                                                                   : FindPanelColorPart::Text,
                                                       color);
                                     if (placeholder)
                                         setFindPanelPlaceholderFont(*qApp, selected);
                                     else
                                         setFindPanelFieldFont(*qApp, selected);
                                 });
            });
            fontForm->addRow(settingsText(label) + QStringLiteral(":"), button);
        };
        addFont("Введённый текст", "findPanelFieldFontButton", "Шрифт текста полей", false);
        addFont("Подсказки «Найти» и «Заменить»", "findPanelPlaceholderFontButton",
                "Шрифт подсказок полей", true);

        auto* colorForm = groupForm("Цвета");
        addColor(colorForm, "Фон панели", "findPanelBackgroundColorButton",
                 FindPanelColorPart::Background, appearance.background);
        addColor(colorForm, "Фон полей", "findPanelFieldColorButton",
                 FindPanelColorPart::FieldBackground, appearance.fieldBackground);
        addColor(colorForm, "Подсветка значков", "findPanelButtonColorButton",
                 FindPanelColorPart::ButtonBackground, appearance.buttonBackground);
        addColor(colorForm, "Цвет значков", "findPanelGlyphColorButton", FindPanelColorPart::Glyph,
                 appearance.glyph);
        addColor(colorForm, "Неактивные значки", "findPanelDisabledGlyphColorButton",
                 FindPanelColorPart::DisabledGlyph, appearance.disabledGlyph);
        addColor(colorForm, "Выделение текста в полях", "findPanelFieldSelectionColorButton",
                 FindPanelColorPart::FieldSelection, appearance.fieldSelection);

        auto* panelForm = groupForm("Рамка панели");
        addCheck(panelForm, "Показывать рамку", "findPanelBorderEnabledCheckBox",
                 appearance.borderEnabled, setFindPanelBorderEnabled);
        addSpin(panelForm, "Толщина рамки", "findPanelBorderWidthSpinBox", appearance.borderWidth,
                6, " px", setFindPanelBorderWidth);
        addColor(panelForm, "Цвет рамки", "findPanelBorderColorButton", FindPanelColorPart::Border,
                 appearance.border);
        panelForm = groupForm("Тень панели");
        addCheck(panelForm, "Показывать тень", "findPanelShadowEnabledCheckBox",
                 appearance.shadowEnabled, setFindPanelShadowEnabled);
        addSpin(panelForm, "Ширина тени", "findPanelShadowWidthSpinBox", appearance.shadowWidth, 20,
                " px", setFindPanelShadowWidth);
        addColor(panelForm, "Цвет тени", "findPanelShadowColorButton", FindPanelColorPart::Shadow,
                 appearance.shadowColor);
        addSpin(panelForm, "Интенсивность тени", "findPanelShadowIntensitySpinBox",
                appearance.shadowIntensity, 100, " %", setFindPanelShadowIntensity);

        auto* fieldsForm = groupForm("Рамка полей");
        addCheck(fieldsForm, "Показывать рамку", "findPanelFieldBorderEnabledCheckBox",
                 appearance.fieldBorderEnabled, setFindPanelFieldBorderEnabled);
        addSpin(fieldsForm, "Толщина рамки", "findPanelFieldBorderWidthSpinBox",
                appearance.fieldBorderWidth, 4, " px", setFindPanelFieldBorderWidth);
        addColor(fieldsForm, "Цвет рамки", "findPanelFieldBorderColorButton",
                 FindPanelColorPart::FieldBorder, appearance.fieldBorder);
        addColor(fieldsForm, "Рамка активного поля", "findPanelFieldFocusBorderColorButton",
                 FindPanelColorPart::FieldFocusBorder, appearance.fieldFocusBorder);
        fieldsForm = groupForm("Тень полей");
        addCheck(fieldsForm, "Показывать тень", "findPanelFieldShadowEnabledCheckBox",
                 appearance.fieldShadowEnabled, setFindPanelFieldShadowEnabled);
        addSpin(fieldsForm, "Ширина тени", "findPanelFieldShadowWidthSpinBox",
                appearance.fieldShadowWidth, 12, " px", setFindPanelFieldShadowWidth);
        addColor(fieldsForm, "Цвет тени", "findPanelFieldShadowColorButton",
                 FindPanelColorPart::FieldShadow, appearance.fieldShadowColor);
        addSpin(fieldsForm, "Интенсивность тени", "findPanelFieldShadowIntensitySpinBox",
                appearance.fieldShadowIntensity, 100, " %", setFindPanelFieldShadowIntensity);
        contentLayout->addStretch();

        auto* layout = new QVBoxLayout(this);
        layout->addWidget(content);
    }
};

struct ContextMenuEntry final {
    CornerRadiusRole role;
    const char* label;
    const char* objectName;
};

// Каждая группа управляет только одним меню; изменения сразу применяются ко всем окнам.
class ContextMenuAppearancePage final : public QWidget {
  public:
    explicit ContextMenuAppearancePage(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("contextMenuAppearanceDialog"));
        setWindowTitle(settingsText("Цвета и тени контекстных меню"));

        auto* content = new QWidget(this);
        auto* contentLayout = new QVBoxLayout(content);
        const std::initializer_list<ContextMenuEntry> entries = {
            {CornerRadiusRole::TabListMenu, "Меню команд", "tabList"},
            {CornerRadiusRole::TabContextMenu, "Меню вкладки", "tabContext"},
            {CornerRadiusRole::EditorContextMenu, "Меню редактора", "editorContext"},
            {CornerRadiusRole::CommandOverflowMenu, "Меню переполнения панели команд",
             "commandOverflow"},
            {CornerRadiusRole::FilePathMenu, "Меню пути к файлу", "filePath"},
            {CornerRadiusRole::EncodingMenu, "Меню кодировки", "encoding"},
            {CornerRadiusRole::LineEndingMenu, "Меню окончаний строк", "lineEnding"},
            {CornerRadiusRole::ZoomMenu, "Меню масштаба", "zoom"},
            {CornerRadiusRole::FindFilterMenu, "Меню параметров поиска", "findFilter"},
        };
        auto* selection = new SettingsComboBox(content);
        selection->setObjectName(QStringLiteral("contextMenuKindComboBox"));
        selection->setAccessibleName(settingsText("Контекстное меню"));
        auto* stack = new QStackedWidget(content);
        stack->setObjectName(QStringLiteral("contextMenuSettingsPages"));
        for (const ContextMenuEntry& entry : entries) {
            selection->addItem(settingsText(entry.label), static_cast<int>(entry.role));
            auto* page = new QWidget(stack);
            auto* pageLayout = new QVBoxLayout(page);
            addMenuGroup(pageLayout, page, entry);
            stack->addWidget(page);
        }
        auto* selector = new QFormLayout;
        selector->addRow(settingsText("Контекстное меню:"), selection);
        alignSettingsForm(*selector);
        contentLayout->addLayout(selector);
        contentLayout->addWidget(stack);
        connect(selection, &QComboBox::currentIndexChanged, stack,
                &QStackedWidget::setCurrentIndex);
        connect(stack, &QStackedWidget::currentChanged, selection, &QComboBox::setCurrentIndex);
        contentLayout->addStretch();

        auto* layout = new QVBoxLayout(this);
        layout->addWidget(content);
    }

  private:
    void addMenuGroup(QVBoxLayout* layout, QWidget* parent, const ContextMenuEntry& entry) {
        auto* form = addSettingsCard(layout, settingsText("Цвета"));
        const QString key = QString::fromLatin1(entry.objectName);
        const CornerRadiusRole role = entry.role;
        const ContextMenuAppearance appearance = contextMenuAppearance(*qApp, role);
        const auto addColor = [this, &form, parent, key, role](const char* label, const char* field,
                                                               const ContextMenuColorPart part,
                                                               const QColor& initial) {
            auto* button = new SettingsColorButton(parent);
            button->setObjectName(QStringLiteral("contextMenuColor_") + key + QLatin1Char('_') +
                                  QString::fromLatin1(field));
            button->setAccessibleName(settingsText("Выбрать цвет: %1").arg(settingsText(label)));
            setSettingsColorButton(button, initial);
            connect(button, &QPushButton::clicked, this, [this, button, label, role, part] {
                const ContextMenuAppearance current = contextMenuAppearance(*qApp, role);
                QColor initialColor;
                switch (part) {
                case ContextMenuColorPart::Background:
                    initialColor = current.background;
                    break;
                case ContextMenuColorPart::Selection:
                    initialColor = current.selection;
                    break;
                case ContextMenuColorPart::Separator:
                    initialColor = current.separator;
                    break;
                case ContextMenuColorPart::Shadow:
                    initialColor = current.shadowColor;
                    break;
                }
                button->choose(settingsText(label), initialColor,
                               [button, role, part](const QColor& selected) {
                                   setContextMenuColor(*qApp, role, part, selected);
                                   setSettingsColorButton(button, selected);
                               });
            });
            watchSettings(this, [button, role, part] {
                const auto value = contextMenuAppearance(*qApp, role);
                const QColor color = part == ContextMenuColorPart::Background  ? value.background
                                     : part == ContextMenuColorPart::Selection ? value.selection
                                     : part == ContextMenuColorPart::Separator ? value.separator
                                                                               : value.shadowColor;
                setSettingsColorButton(button, color);
            });
            form->addRow(settingsText(label) + QStringLiteral(":"), button);
        };
        addColor("Фон меню", "background", ContextMenuColorPart::Background, appearance.background);
        addColor("Выделение пунктов", "selection", ContextMenuColorPart::Selection,
                 appearance.selection);
        addColor("Линии разделителей", "separator", ContextMenuColorPart::Separator,
                 appearance.separator);

        form = addSettingsCard(layout, settingsText("Тень"));
        auto* shadowEnabled = new SettingsSwitch(settingsText("Показывать тень"), parent);
        shadowEnabled->setObjectName(QStringLiteral("contextMenuShadowEnabled_") + key);
        shadowEnabled->setChecked(appearance.shadowEnabled);
        connect(shadowEnabled, &QCheckBox::toggled, this,
                [role](const bool checked) { setContextMenuShadowEnabled(*qApp, role, checked); });
        form->addRow(shadowEnabled);

        auto* shadowWidth = new SettingsSpinBox(parent);
        shadowWidth->setObjectName(QStringLiteral("contextMenuShadowWidth_") + key);
        shadowWidth->setAccessibleName(settingsText("Ширина тени:"));
        shadowWidth->setRange(1, 20);
        shadowWidth->setSuffix(QStringLiteral(" px"));
        shadowWidth->setValue(appearance.shadowWidth);
        connect(shadowWidth, &QSpinBox::valueChanged, this,
                [role](const int width) { setContextMenuShadowWidth(*qApp, role, width); });
        form->addRow(settingsText("Ширина тени:"), shadowWidth);
        addColor("Цвет тени", "shadow", ContextMenuColorPart::Shadow, appearance.shadowColor);

        auto* shadowIntensity = new SettingsSpinBox(parent);
        shadowIntensity->setObjectName(QStringLiteral("contextMenuShadowIntensity_") + key);
        shadowIntensity->setAccessibleName(settingsText("Интенсивность тени:"));
        shadowIntensity->setRange(0, 100);
        shadowIntensity->setSuffix(QStringLiteral(" %"));
        shadowIntensity->setValue(appearance.shadowIntensity);
        connect(shadowIntensity, &QSpinBox::valueChanged, this, [role](const int intensity) {
            setContextMenuShadowIntensity(*qApp, role, intensity);
        });
        form->addRow(settingsText("Интенсивность тени:"), shadowIntensity);
        watchSettings(this, [role, shadowEnabled, shadowWidth, shadowIntensity] {
            const auto current = contextMenuAppearance(*qApp, role);
            const QSignalBlocker a(shadowEnabled), b(shadowWidth), c(shadowIntensity);
            shadowEnabled->setChecked(current.shadowEnabled);
            shadowWidth->setValue(current.shadowWidth);
            shadowIntensity->setValue(current.shadowIntensity);
        });
    }
};

struct CornerRadiusEntry final {
    CornerRadiusRole role;
    const char* label;
    const char* objectName;
};

void addCornerRadiusGroup(QVBoxLayout* layout, QWidget* parent, const char* title,
                          const std::initializer_list<CornerRadiusEntry> entries) {
    auto* form = addSettingsCard(layout, settingsText(title));
    for (const CornerRadiusEntry& entry : entries) {
        auto* spinBox = new SettingsDoubleSpinBox(parent);
        spinBox->setObjectName(QString::fromLatin1(entry.objectName));
        spinBox->setAccessibleName(settingsText(entry.label));
        spinBox->setRange(kMinimumCornerRadius, kMaximumCornerRadius);
        spinBox->setDecimals(kCornerRadiusDecimals);
        spinBox->setSingleStep(kCornerRadiusStep);
        spinBox->setSuffix(QStringLiteral(" px"));
        spinBox->setKeyboardTracking(false);
        spinBox->setProperty("notexCornerRadiusRole", static_cast<int>(entry.role));
        spinBox->setValue(cornerRadius(*qApp, entry.role));
        QObject::connect(
            spinBox, &QDoubleSpinBox::valueChanged, spinBox,
            [role = entry.role](const double value) { setCornerRadius(*qApp, role, value); });
        form->addRow(settingsText(entry.label) + QStringLiteral(":"), spinBox);
    }
}

QWidget* createCornerRadiusPage(QWidget* parent) {
    auto* dialog = new QWidget(parent);
    dialog->setObjectName(QStringLiteral("cornerRadiusDialog"));
    dialog->setWindowTitle(settingsText("Скругления"));

    auto* content = new QWidget(dialog);
    auto* contentLayout = new QVBoxLayout(content);
    addCornerRadiusGroup(
        contentLayout, content, "Контекстные меню",
        {{CornerRadiusRole::TabListMenu, "Меню команд", "cornerRadiusTabListMenuSpinBox"},
         {CornerRadiusRole::TabContextMenu, "Меню вкладки", "cornerRadiusTabContextMenuSpinBox"},
         {CornerRadiusRole::EditorContextMenu, "Меню редактора",
          "cornerRadiusEditorContextMenuSpinBox"},
         {CornerRadiusRole::CommandOverflowMenu, "Меню переполнения панели команд",
          "cornerRadiusCommandOverflowMenuSpinBox"},
         {CornerRadiusRole::FilePathMenu, "Меню пути к файлу", "cornerRadiusFilePathMenuSpinBox"},
         {CornerRadiusRole::EncodingMenu, "Меню кодировки", "cornerRadiusEncodingMenuSpinBox"},
         {CornerRadiusRole::LineEndingMenu, "Меню окончаний строк",
          "cornerRadiusLineEndingMenuSpinBox"},
         {CornerRadiusRole::ZoomMenu, "Меню масштаба", "cornerRadiusZoomMenuSpinBox"}});
    addCornerRadiusGroup(contentLayout, content, "Параметры поиска",
                         {{CornerRadiusRole::FindFilterMenu, "Меню параметров поиска",
                           "cornerRadiusFindFilterMenuSpinBox"},
                          {CornerRadiusRole::FindFilterMenuItem, "Пункт меню параметров поиска",
                           "cornerRadiusFindFilterMenuItemSpinBox"}});
    addCornerRadiusGroup(
        contentLayout, content, "Всплывающие уведомления",
        {{CornerRadiusRole::SaveRequiredNotification, "Уведомление о необходимости сохранения",
          "cornerRadiusSaveRequiredNotificationSpinBox"}});
    addCornerRadiusGroup(
        contentLayout, content, "Поверхности",
        {{CornerRadiusRole::CommandBar, "Панель меню", "cornerRadiusCommandBarSpinBox"},
         {CornerRadiusRole::Editor, "Текстовое поле", "cornerRadiusEditorSpinBox"}});
    addCornerRadiusGroup(
        contentLayout, content, "Выделения пунктов меню",
        {{CornerRadiusRole::TabListMenuItem, "Пункт меню команд",
          "cornerRadiusTabListMenuItemSpinBox"},
         {CornerRadiusRole::TabContextMenuItem, "Пункт меню вкладки",
          "cornerRadiusTabContextMenuItemSpinBox"},
         {CornerRadiusRole::EditorContextMenuItem, "Пункт меню редактора",
          "cornerRadiusEditorContextMenuItemSpinBox"},
         {CornerRadiusRole::CommandOverflowMenuItem, "Пункт меню переполнения панели команд",
          "cornerRadiusCommandOverflowMenuItemSpinBox"},
         {CornerRadiusRole::FilePathMenuItem, "Пункт меню пути к файлу",
          "cornerRadiusFilePathMenuItemSpinBox"},
         {CornerRadiusRole::EncodingMenuItem, "Пункт меню кодировки",
          "cornerRadiusEncodingMenuItemSpinBox"},
         {CornerRadiusRole::LineEndingMenuItem, "Пункт меню окончаний строк",
          "cornerRadiusLineEndingMenuItemSpinBox"},
         {CornerRadiusRole::ZoomMenuItem, "Пункт меню масштаба",
          "cornerRadiusZoomMenuItemSpinBox"}});
    addCornerRadiusGroup(
        contentLayout, content, "Вкладки и навигация",
        {{CornerRadiusRole::ActiveTabHighlight, "Активная вкладка",
          "cornerRadiusActiveTabHighlightSpinBox"},
         {CornerRadiusRole::InactiveTabHighlight, "Неактивная вкладка",
          "cornerRadiusInactiveTabHighlightSpinBox"},
         {CornerRadiusRole::ActiveTabCloseHighlight, "Крестик активной вкладки",
          "cornerRadiusActiveTabCloseHighlightSpinBox"},
         {CornerRadiusRole::InactiveTabCloseHighlight, "Крестик неактивной вкладки",
          "cornerRadiusInactiveTabCloseHighlightSpinBox"},
         {CornerRadiusRole::TabScrollLeftHighlight, "Прокрутка вкладок влево",
          "cornerRadiusTabScrollLeftHighlightSpinBox"},
         {CornerRadiusRole::TabScrollRightHighlight, "Прокрутка вкладок вправо",
          "cornerRadiusTabScrollRightHighlightSpinBox"},
         {CornerRadiusRole::TabMenuButtonHighlight, "Кнопка меню команд",
          "cornerRadiusTabMenuButtonHighlightSpinBox"},
         {CornerRadiusRole::NewTabButtonHighlight, "Кнопка новой вкладки",
          "cornerRadiusNewTabButtonHighlightSpinBox"}});
    addCornerRadiusGroup(
        contentLayout, content, "Панель команд",
        {{CornerRadiusRole::NewCommandHighlight, "Новый документ",
          "cornerRadiusNewCommandHighlightSpinBox"},
         {CornerRadiusRole::NewWindowCommandHighlight, "Новое окно",
          "cornerRadiusNewWindowCommandHighlightSpinBox"},
         {CornerRadiusRole::OpenCommandHighlight, "Открыть",
          "cornerRadiusOpenCommandHighlightSpinBox"},
         {CornerRadiusRole::SaveCommandHighlight, "Сохранить",
          "cornerRadiusSaveCommandHighlightSpinBox"},
         {CornerRadiusRole::SaveAllCommandHighlight, "Сохранить все",
          "cornerRadiusSaveAllCommandHighlightSpinBox"},
         {CornerRadiusRole::SaveAsCommandHighlight, "Сохранить как",
          "cornerRadiusSaveAsCommandHighlightSpinBox"},
         {CornerRadiusRole::PrintCommandHighlight, "Печать",
          "cornerRadiusPrintCommandHighlightSpinBox"},
         {CornerRadiusRole::PrintAllCommandHighlight, "Печатать все",
          "cornerRadiusPrintAllCommandHighlightSpinBox"},
         {CornerRadiusRole::UndoCommandHighlight, "Отменить",
          "cornerRadiusUndoCommandHighlightSpinBox"},
         {CornerRadiusRole::CutCommandHighlight, "Вырезать",
          "cornerRadiusCutCommandHighlightSpinBox"},
         {CornerRadiusRole::CopyCommandHighlight, "Копировать",
          "cornerRadiusCopyCommandHighlightSpinBox"},
         {CornerRadiusRole::PasteCommandHighlight, "Вставить",
          "cornerRadiusPasteCommandHighlightSpinBox"},
         {CornerRadiusRole::DeleteCommandHighlight, "Удалить",
          "cornerRadiusDeleteCommandHighlightSpinBox"},
         {CornerRadiusRole::FindCommandHighlight, "Найти",
          "cornerRadiusFindCommandHighlightSpinBox"},
         {CornerRadiusRole::GoToLineCommandHighlight, "Перейти к строке",
          "cornerRadiusGoToLineCommandHighlightSpinBox"},
         {CornerRadiusRole::ReplaceCommandHighlight, "Заменить",
          "cornerRadiusReplaceCommandHighlightSpinBox"},
         {CornerRadiusRole::SelectAllCommandHighlight, "Выделить всё",
          "cornerRadiusSelectAllCommandHighlightSpinBox"},
         {CornerRadiusRole::SettingsCommandHighlight, "Настройки",
          "cornerRadiusSettingsCommandHighlightSpinBox"},
         {CornerRadiusRole::FullScreenCommandHighlight, "Во весь экран",
          "cornerRadiusFullScreenCommandHighlightSpinBox"},
         {CornerRadiusRole::AlwaysOnTopCommandHighlight, "Поверх остальных приложений",
          "cornerRadiusAlwaysOnTopCommandHighlightSpinBox"},
         {CornerRadiusRole::CommandOverflowButtonHighlight, "Стрелка скрытых команд",
          "cornerRadiusCommandOverflowButtonHighlightSpinBox"}});
    addCornerRadiusGroup(contentLayout, content, "Кнопки окна",
                         {{CornerRadiusRole::MinimizeButtonHighlight, "Свернуть",
                           "cornerRadiusMinimizeButtonHighlightSpinBox"},
                          {CornerRadiusRole::MaximizeButtonHighlight, "Развернуть или восстановить",
                           "cornerRadiusMaximizeButtonHighlightSpinBox"},
                          {CornerRadiusRole::CloseButtonHighlight, "Закрыть окно",
                           "cornerRadiusCloseButtonHighlightSpinBox"}});
    addCornerRadiusGroup(contentLayout, content, "Строка состояния",
                         {{CornerRadiusRole::FilePathStatusHighlight, "Путь к файлу",
                           "cornerRadiusFilePathStatusHighlightSpinBox"},
                          {CornerRadiusRole::ZoomStatusHighlight, "Масштаб",
                           "cornerRadiusZoomStatusHighlightSpinBox"},
                          {CornerRadiusRole::EncodingStatusHighlight, "Кодировка",
                           "cornerRadiusEncodingStatusHighlightSpinBox"},
                          {CornerRadiusRole::LineEndingStatusHighlight, "Окончания строк",
                           "cornerRadiusLineEndingStatusHighlightSpinBox"}});
    addCornerRadiusGroup(
        contentLayout, content, "Поиск, замена и панели действий",
        {{CornerRadiusRole::FindPanel, "Панель", "cornerRadiusFindPanelSpinBox"},
         {CornerRadiusRole::FindField, "Поля поиска, перехода и переименования",
          "cornerRadiusFindFieldSpinBox"},
         {CornerRadiusRole::ReplaceField, "Поле «Заменить»", "cornerRadiusReplaceFieldSpinBox"},
         {CornerRadiusRole::FindDisclosureHighlight, "Раскрыть параметры",
          "cornerRadiusFindDisclosureHighlightSpinBox"},
         {CornerRadiusRole::FindAllHighlight, "Найти всё", "cornerRadiusFindAllHighlightSpinBox"},
         {CornerRadiusRole::FindNextHighlight, "Следующее совпадение",
          "cornerRadiusFindNextHighlightSpinBox"},
         {CornerRadiusRole::FindPreviousHighlight, "Предыдущее совпадение",
          "cornerRadiusFindPreviousHighlightSpinBox"},
         {CornerRadiusRole::FindCloseHighlight, "Закрыть панель",
          "cornerRadiusFindCloseHighlightSpinBox"},
         {CornerRadiusRole::ReplaceOneHighlight, "Заменить",
          "cornerRadiusReplaceOneHighlightSpinBox"},
         {CornerRadiusRole::ReplaceAllHighlight, "Заменить всё",
          "cornerRadiusReplaceAllHighlightSpinBox"},
         {CornerRadiusRole::FindFiltersHighlight, "Меню параметров",
          "cornerRadiusFindFiltersHighlightSpinBox"}});
    contentLayout->addStretch();

    auto* layout = new QVBoxLayout(dialog);
    layout->addWidget(content);

    return dialog;
}

} // namespace

SettingsPage::SettingsPage(QAction* wordWrapAction, QAction* fontAction,
                           QAction* lineNumberFontAction, QAction* lineNumbersAction,
                           QAction* currentLineHighlightAction, QAction* statusBarAction,
                           QAction* interfaceFontAction, QAction* statusBarFontAction,
                           QAction* activeTabFontAction, QAction* inactiveTabFontAction,
                           QAction* contextMenuFontAction, QAction* inactiveContextMenuFontAction,
                           QAction* notificationFontAction, QAction* toolTipFontAction,
                           QAction* closeDocumentPanelsOnSwitchAction, TitleBar* titleBar,
                           QWidget* parent)
    : QWidget(parent) {
    setObjectName(QStringLiteral("settingsPage"));
    // Устанавливаем общий QSS до создания детей, чтобы не менять стиль всего дерева.
    applySettingsPageStyleSheet(this);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 0, 0);
    root->setSpacing(14);
    search_ = titleBar->settingsSearchEdit();
    connect(titleBar, &TitleBar::settingsBackRequested, this, &SettingsPage::backRequested);
    categories_ = new SettingsCategoryList(this);
    categories_->setObjectName(QStringLiteral("settingsCategoryList"));
    categories_->setAccessibleName(tr("Категории настроек"));
    categories_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    installSmoothScroll(*categories_, QStringLiteral("settingsCategories"));
    categories_->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    categories_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    pages_ = new QStackedWidget(this);
    pages_->setObjectName(QStringLiteral("settingsCategoryPages"));
    rightStack_ = new QStackedWidget(this);
    rightStack_->setObjectName(QStringLiteral("settingsRightStack"));
    rightStack_->addWidget(pages_);
    auto* searchResults = new SettingsSearchResults(this);
    results_ = searchResults;
    results_->setObjectName(QStringLiteral("settingsSearchResults"));
    results_->setAccessibleName(tr("Результаты поиска настроек"));
    rightStack_->addWidget(results_);
    // Поиск использует готовый список и не создаёт элементы интерфейса при вводе.
    applySettingsAppearance(results_);
    searchResults->reserveScrollBarSpace();
    auto* rightPane = new QWidget(this);
    auto* rightLayout = new QVBoxLayout(rightPane);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(kSettingsPathContentGap);
    auto* breadcrumbRow = new QWidget(rightPane);
    breadcrumbRowLayout_ = new QHBoxLayout(breadcrumbRow);
    breadcrumbRowLayout_->setContentsMargins(0, 0, 0, 0);
    breadcrumbs_ = new SettingsBreadcrumbPanel(search_, rightStack_, breadcrumbRow);
    breadcrumbs_->setObjectName(QStringLiteral("settingsBreadcrumbs"));
    breadcrumbs_->setAccessibleName(tr("Путь настроек"));
    breadcrumbs_->setAttribute(Qt::WA_StyledBackground);
    breadcrumbLayout_ = new QHBoxLayout(breadcrumbs_);
    breadcrumbLayout_->setContentsMargins(0, 0, 0, 0);
    breadcrumbLayout_->setSpacing(4);
    breadcrumbRowLayout_->addWidget(breadcrumbs_);
    rightLayout->addWidget(breadcrumbRow);
    rightLayout->addWidget(rightStack_, 1);
    auto* body = new QHBoxLayout;
    body->setObjectName(QStringLiteral("settingsBodyLayout"));
    body->setSpacing(0);
    body->addWidget(categories_);
    body->addWidget(rightPane, 1);
    root->addLayout(body, 1);
    const auto addCategory = [this](const QString& name, const char* icon, int labelLeftShift = 0) {
        const QString fileName =
            QStringLiteral("settings-category-%1.svg").arg(QLatin1String(icon));
        auto* item =
            new QListWidgetItem(sharedThemeIcon(themeIconResource(fileName)), name, categories_);
        item->setData(kCategoryIconFileNameRole, fileName);
        item->setToolTip(name);
        item->setData(kCategoryLabelLeftShiftRole, labelLeftShift);
    };
    const auto page = [this, &addCategory](const QString& name, const char* icon,
                                           const char* objectName, int labelLeftShift = 0) {
        addCategory(name, icon, labelLeftShift);
        auto* scroll = new SettingsCardsScrollArea(pages_);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        auto* content = scroll->createCategory(QString::fromLatin1(objectName));
        auto* layout = new QVBoxLayout(content);
        layout->setObjectName(QStringLiteral("settingsCardsLayout"));
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(12);
        if (!pages_->count())
            scroll->activateCategory();
        pages_->addWidget(scroll);
        return layout;
    };
#ifdef Q_OS_WIN
    auto* general = page(tr("Общие"), "general", "settingsGeneralPage");
    auto* install =
        addSettingsSwitchCard(general, tr("Автоматически скачивать и устанавливать обновления"), {},
                              QStringLiteral("settingsAutoInstall"));
    auto* check = addSettingsSwitchCard(general, tr("Проверять наличие обновлений"), {},
                                        QStringLiteral("settingsAutoCheck"));
    auto refreshUpdates = [install, check] {
        QSignalBlocker first(install), second(check);
        check->setChecked(!qApp->property("updates.disableChecks").toBool());
        install->setChecked(!qApp->property("updates.disableInstall").toBool());
        install->setEnabled(check->isChecked());
    };
    refreshUpdates();
    watchSettings(install, refreshUpdates);
    connect(install, &QCheckBox::toggled, this,
            [](bool value) { qApp->setProperty("updates.disableInstall", !value); });
    connect(check, &QCheckBox::toggled, this,
            [](bool value) { qApp->setProperty("updates.disableChecks", !value); });
    general->addStretch();
#endif
    auto* appearance = page(tr("Внешний вид"), "appearance", "settingsGeneralAppearancePage");
    auto* editor = page(tr("Редактор"), "editor", "settingsEditorPage");
    auto* formatting = page(tr("Форматирование"), "format", "settingsFormattingPage", 1);
    auto* tabs = page(tr("Вкладки и окна"), "windows", "settingsTabsAndWindowsPage");
    auto* interface = page(tr("Интерфейс"), "interface", "settingsInterfacePage");
    developerCategory_ = pages_->count();
    auto* developer = page(tr("Для разработчиков"), "developer", "settingsAppearancePage");
    const auto unavailable = [](QVBoxLayout* layout, const QString& title, const char* name,
                                bool hasChoices = false) {
        auto* card = addSettingsControlCard(layout, title);
        const auto status = tr("Пока недоступно");
        card->setDescription(status);
        QWidget* control;
        if (hasChoices) {
            auto* combo = card->addComboBox();
            combo->addItem(QStringLiteral("—"));
            control = combo;
        } else {
            control = card->addSwitch();
        }
        control->setObjectName(QString::fromLatin1(name));
        control->setAccessibleDescription(status);
        card->setEnabled(false);
    };
    auto* theme = addSettingsControlCard(appearance, tr("Тема приложения"))->addComboBox();
    theme->setObjectName(QStringLiteral("settingsAppTheme"));
    theme->addItem(tr("Как в системе"), static_cast<int>(ApplicationThemeMode::System));
    theme->addItem(tr("Светлая"), static_cast<int>(ApplicationThemeMode::Light));
    theme->addItem(tr("Тёмная"), static_cast<int>(ApplicationThemeMode::Dark));
    const auto refreshTheme = [theme] {
        const QSignalBlocker blocker(theme);
        theme->setCurrentIndex(theme->findData(static_cast<int>(applicationThemeMode())));
    };
    refreshTheme();
    watchSettings(theme, refreshTheme);
    connect(theme, &QComboBox::activated, this, [theme](int index) {
        setApplicationThemeMode(*qApp,
                                static_cast<ApplicationThemeMode>(theme->itemData(index).toInt()));
    });
    auto* editorFontLayout = addSettingsCard(appearance, {});
    unavailable(appearance, tr("Анимации интерфейса"), "settingsInterfaceAnimations");
    const auto section = [](QVBoxLayout* layout, const QString& title, const QString& description,
                            const char* name, std::function<QWidget*()> factory) {
        auto* card = new SettingsSection(title, QString::fromLatin1(name), layout->parentWidget());
        card->setDescription(description);
        card->setContentFactory(std::move(factory));
        layout->addWidget(card);
        return card;
    };
    auto* fonts = new QWidget(this);
    auto* fontCards = new QVBoxLayout(fonts);
    auto* fontLayout = addSettingsCard(fontCards, {});
    const QList<QPair<QAction*, QString>> fontActions{
        {fontAction, QStringLiteral("settingsFontButton")},
        {lineNumberFontAction, QStringLiteral("settingsLineNumberFontButton")},
        {interfaceFontAction, QStringLiteral("settingsInterfaceFontButton")},
        {statusBarFontAction, QStringLiteral("settingsStatusBarFontButton")},
        {activeTabFontAction, QStringLiteral("settingsActiveTabFontButton")},
        {inactiveTabFontAction, QStringLiteral("settingsInactiveTabFontButton")},
        {contextMenuFontAction, QStringLiteral("settingsContextMenuFontButton")},
        {inactiveContextMenuFontAction, QStringLiteral("settingsInactiveContextMenuFontButton")},
    };
    for (const auto& entry : fontActions) {
        auto* form = entry.first == fontAction ? editorFontLayout : fontLayout;
        auto* button = new SettingsPushButton(tr("Шрифт…"), form->parentWidget());
        button->setObjectName(entry.second);
        button->setAccessibleName(entry.first->text());
        button->setProperty("settingsFontButton", true);
        button->setAccessibleDescription(tr("Семейство, начертание, размер, хинтинг и цвет"));
        connect(button, &QPushButton::clicked, entry.first, &QAction::trigger);
        button->setProperty("settingsFontAction", entry.first->objectName());
        form->addRow(entry.first->text(), button);
    }
    if (supportsTextRasterization()) {
        auto* mode = addSettingsComboCard(fontCards, tr("Сглаживание текста"),
                                          QStringLiteral("settingsTextRasterization"));
        mode->setToolTip(tr("LCD использует субпиксели экрана. На прозрачных слоях и "
                            "при неизвестном порядке субпикселей используется серое сглаживание."));
        mode->addItem(tr("Серое (DirectWrite)"),
                      static_cast<int>(TextRasterization::DirectWriteGray));
        mode->addItem(tr("Серое (FreeType)"), static_cast<int>(TextRasterization::FreeTypeGray));
        mode->addItem(tr("Субпиксельное (LCD)"), static_cast<int>(TextRasterization::FreeTypeLcd));
        const auto refreshMode = [mode] {
            const QSignalBlocker blocker(mode);
            mode->setCurrentIndex(mode->findData(static_cast<int>(textRasterization(*qApp))));
        };
        refreshMode();
        watchSettings(mode, refreshMode);
        connect(mode, &QComboBox::activated, this, [mode](int index) {
            setTextRasterization(*qApp,
                                 static_cast<TextRasterization>(mode->itemData(index).toInt()));
        });
    }
    auto* fontSection = new SettingsSection(tr("Шрифты"), QStringLiteral("settingsFontsButton"),
                                            developer->parentWidget());
    fontSection->setDescription(
        tr("Сглаживание текста и шрифты нумерации строк, вкладок, меню и других элементов окна."));
    fontSection->setContent(fonts);
    developer->addWidget(fontSection);
    section(developer, tr("Меню настроек…"),
            tr("Цвета, шрифты и размеры элементов самой страницы настроек."),
            "settingsMenuAppearanceButton", [this] { return createSettingsAppearancePage(this); });
    section(developer, tr("Цвета панели заголовка…"),
            tr("Фон верхней панели, вкладки и значки кнопок окна."), "settingsTitleBarColorsButton",
            [this, titleBar] { return new TitleBarColorPage(titleBar, this); });
    section(developer, tr("Панель команд…"),
            tr("Цвета при скрытой панели команд. Фон заголовка общий со строкой состояния, фон "
               "активной вкладки — с текстовым полем."),
            "settingsCommandBarColorsButton", [this, titleBar] {
                return new TitleBarColorPage(titleBar, this, /*hiddenCommandBar=*/true);
            });
    section(developer, tr("Цвета панелей и редактора…"),
            tr("Панель меню, строка состояния, документ и полосы прокрутки."),
            "settingsAppearanceColorsButton", [this] { return new AppearanceColorPage(this); });
    section(developer, tr("Тень текстового поля…"),
            tr("Видимость, ширина, цвет и насыщенность тени вокруг редактора."),
            "settingsEditorShadowButton", [this] { return new EditorShadowPage(this); });
    section(developer, tr("Цвета и тени контекстных меню…"),
            tr("Фон, подсветка, разделители и тень каждого меню."),
            "settingsContextMenuAppearanceButton",
            [this] { return new ContextMenuAppearancePage(this); });
    section(developer, tr("Скругления…"), tr("Форма углов вкладок, кнопок, меню и панелей."),
            "settingsCornerRadiusButton", [this] { return createCornerRadiusPage(this); });
    section(developer, tr("Внешний вид встроенных панелей…"),
            tr("Оформление поиска, замены, перехода к строке и переименования."),
            "settingsFindPanelAppearanceButton",
            [this] { return new FindPanelAppearancePage(this); });
    section(developer, tr("Сообщения приложения…"),
            tr("Оформление диалогов, кнопок и фона окна под ними."),
            "settingsMessageAppearanceButton", [this] { return new MessageAppearancePage(this); });
    section(developer, tr("Уведомления приложения…"),
            tr("Шрифт, фон, рамка и тень кратких уведомлений."),
            "settingsNotificationAppearanceButton", [this, notificationFontAction] {
                return new NotificationAppearancePage(notificationFontAction, this);
            });
    section(developer, tr("Всплывающие подсказки…"),
            tr("Оформление подсказок, появляющихся при наведении."),
            "settingsToolTipAppearanceButton", [this, toolTipFontAction] {
                return new NotificationAppearancePage(toolTipFontAction, this,
                                                      PopupAppearanceTarget::ToolTips);
            });
    auto* animations = section(
        developer, tr("Анимации…"), tr("Переходы, подсветка при наведении и мигание курсора."),
        "settingsAnimationsButton", [this] { return new AnimationSettingsPage(this); });
    editor->addWidget(
        createDocumentSettingsPage(DocumentSettingsSection::Editor, editor->parentWidget()));
    auto* editorRows = addSettingsRowCardGroup(editor, QStringLiteral("settingsEditorOptionsCard"),
                                               tr("Отображение текста"));
    addToggle(editorRows, wordWrapAction, QStringLiteral("settingsWordWrapCheckBox"));
    addToggle(editorRows, lineNumbersAction, QStringLiteral("settingsLineNumbersCheckBox"));
    addToggle(editorRows, currentLineHighlightAction,
              QStringLiteral("settingsCurrentLineHighlightCheckBox"));
    unavailable(editor, tr("Проверка орфографии"), "settingsSpellCheck");
    editor->addWidget(
        createDocumentSettingsPage(DocumentSettingsSection::WebSearch, editor->parentWidget()));
    auto* formatOptions =
        createDocumentSettingsPage(DocumentSettingsSection::Formatting, formatting->parentWidget());
    alignSettingsContent(*formatOptions);
    formatting->addWidget(formatOptions);
    auto* windowRows = addSettingsRowCardGroup(tabs, QStringLiteral("settingsWindowOptionsCard"));
    auto* windowOptions = createDocumentSettingsPage(DocumentSettingsSection::TabsAndWindows,
                                                     windowRows->parentWidget());
    alignSettingsContent(*windowOptions);
    windowOptions->layout()->setObjectName(QString{});
    windowOptions->layout()->setSpacing(0);
    windowRows->addWidget(windowOptions);
    addToggle(windowRows, closeDocumentPanelsOnSwitchAction,
              QStringLiteral("settingsCloseDocumentPanelsOnSwitchCheckBox"),
              closeDocumentPanelsOnSwitchAction->toolTip());
    section(interface, tr("Отображение функций…"),
            tr("Видимость и порядок команд в панели меню и меню редактора."),
            "settingsMenuVisibilityButton", [this] { return new MenuVisibilityPage(this); })
        ->alignContentToPixels();
    section(interface, tr("Прокрутка…"),
            tr("Плавность, скорость и шаг колеса в редакторе и других областях."),
            "settingsScrollButton",
            [this, animations] {
                return createScrollSettingsPage(this,
                                                [this, animations] { openSection(animations); });
            })
        ->alignContentToPixels();
    const auto addPanelPosition = [this,
                                   interface](const QString& title, const QString& name,
                                              DocumentPanelPosition DocumentSettings::* member) {
        auto* rows = addSettingsRowCardGroup(interface, name + QStringLiteral("Card"), title);
        const auto addAxis = [this, rows, member,
                              name](const QString& label, const QString& suffix,
                                    PanelAlignment DocumentPanelPosition::* axis,
                                    const QStringList& choices) {
            auto* combo = addSettingsComboCard(rows, label, name + suffix);
            for (const auto& choice : choices)
                combo->addItem(choice);
            const auto refresh = [combo, member, axis] {
                const QSignalBlocker blocker(combo);
                combo->setCurrentIndex(static_cast<int>((documentSettings(*qApp).*member).*axis));
            };
            refresh();
            watchSettings(combo, refresh);
            connect(combo, &QComboBox::activated, this, [member, axis](int index) {
                auto settings = documentSettings(*qApp);
                (settings.*member).*axis = static_cast<PanelAlignment>(index);
                setDocumentSettings(*qApp, settings);
            });
        };
        addAxis(tr("По вертикали"), QStringLiteral("Vertical"), &DocumentPanelPosition::vertical,
                {tr("Сверху"), tr("Посередине"), tr("Снизу")});
        addAxis(tr("По горизонтали"), QStringLiteral("Horizontal"),
                &DocumentPanelPosition::horizontal, {tr("Слева"), tr("Посередине"), tr("Справа")});
    };
    addPanelPosition(tr("Положение панели поиска и замены"),
                     QStringLiteral("settingsFindPanelPosition"),
                     &DocumentSettings::findPanelPosition);
    addPanelPosition(tr("Положение панели перехода к строке"),
                     QStringLiteral("settingsGoToLinePanelPosition"),
                     &DocumentSettings::goToLinePanelPosition);
    auto* statusRows = addSettingsRowCardGroup(interface, QStringLiteral("settingsStatusBarCard"),
                                               tr("Строка состояния"));
    addToggle(statusRows, statusBarAction, QStringLiteral("settingsStatusBarCheckBox"));
    auto* side = addSettingsComboCard(statusRows, tr("Расположение пути"),
                                      QStringLiteral("settingsStatusPathSide"));
    side->addItems({tr("Слева"), tr("Справа")});
    const auto refreshSide = [side] {
        side->setCurrentIndex(statusBarSettings(*qApp).pathOnRight ? 1 : 0);
    };
    refreshSide();
    watchSettings(side, refreshSide);
    connect(side, &QComboBox::activated, this, [](int index) {
        auto settings = statusBarSettings(*qApp);
        settings.pathOnRight = index == 1;
        setStatusBarSettings(*qApp, settings);
    });
    const auto addStatusToggle = [statusRows](const QString& name, const QString& title,
                                              const QString& description, auto value) {
        auto* toggle = addSettingsSwitchCard(statusRows, title, description, name);
        const auto refresh = [toggle, value] {
            const QSignalBlocker blocker(toggle);
            auto settings = statusBarSettings(*qApp);
            toggle->setChecked(value(settings));
        };
        refresh();
        watchSettings(toggle, refresh);
        connect(toggle, &QCheckBox::toggled, toggle, [value](bool checked) {
            auto settings = statusBarSettings(*qApp);
            value(settings) = checked;
            setStatusBarSettings(*qApp, settings);
        });
    };
    addStatusToggle(QStringLiteral("settingsStatusPath"), tr("Показывать путь к файлу"), {},
                    [](StatusBarSettings& s) -> bool& { return s.showPath; });
    addStatusToggle(QStringLiteral("settingsStatusReloadOnClick"), tr("Перезагрузка в один клик"),
                    tr("Нажатие на синий значок изменённого файла сразу перезагружает файл с диска "
                       "без открытия меню."),
                    [](StatusBarSettings& s) -> bool& { return s.reloadOnClick; });
    addStatusToggle(QStringLiteral("settingsStatusStatistics"), tr("Курсор и статистика"),
                    tr("Позиция курсора, режим перезаписи, количество символов, слов и строк."),
                    [](StatusBarSettings& s) -> bool& { return s.statistics.visible; });
    addStatusToggle(QStringLiteral("settingsStatusFormat"), tr("Формат и масштаб"),
                    tr("Кодировка, окончание строк и масштаб."),
                    [](StatusBarSettings& s) -> bool& { return s.format.visible; });
    section(interface, tr("Элементы строки состояния…"),
            tr("Выберите, какие показатели отображать в каждой группе и в каком порядке."),
            "settingsStatusOrderButton", [this] { return createStatusOrderPage(this); })
        ->alignContentToPixels();
    unavailable(interface, tr("Размер интерфейса"), "settingsInterfaceSize", /*hasChoices=*/true);
    const auto commandBarDescription = tr(
        "Показывает значки команд под вкладками. Команды также доступны по стрелке слева вверху.");
    auto* commandBar = addSettingsSwitchCard(interface, tr("Панель команд"), commandBarDescription,
                                             QStringLiteral("settingsCommandBar"));
    commandBar->setAccessibleDescription(commandBarDescription);
    const auto refreshCommandBar = [commandBar] {
        const QSignalBlocker blocker(commandBar);
        commandBar->setChecked(!commandBarHidden(*qApp));
    };
    refreshCommandBar();
    watchSettings(commandBar, refreshCommandBar);
    connect(commandBar, &QCheckBox::toggled, this,
            [](bool visible) { setCommandBarHidden(*qApp, !visible); });
    for (auto* layout : {appearance, editor, formatting, tabs, interface})
        layout->addStretch();
    categories_->setCurrentRow(0);
    connect(pages_, &QStackedWidget::currentChanged, this,
            [this](int index) { keepFocusOffSettingsFields(pages_->widget(index)); });
    connect(rightStack_, &QStackedWidget::currentChanged, this,
            [this](int index) { keepFocusOffSettingsFields(rightStack_->widget(index)); });
    connect(categories_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0)
            return;
        cancelSearch();
        showCategory(row);
    });
    connect(categories_, &QListWidget::itemClicked, this, [this] {
        if (rightStack_->currentWidget() == results_ || !resultQuery_.isEmpty()) {
            cancelSearch();
            showCategory(categories_->currentRow());
        }
    });
    connect(search_, &QLineEdit::textChanged, this, [this](const QString& query) {
        // При пересоздании скрытой страницы запрос будет восстановлен в showEvent.
        if (isVisible())
            search(query);
    });
    connect(results_, &QListWidget::itemActivated, this, &SettingsPage::activateResult);
    connect(results_, &QListWidget::itemClicked, this, &SettingsPage::activateResult);
    const auto refreshFontSummaries = [this](QWidget* container) {
        auto* owner = qobject_cast<MainWindow*>(window());
        if (!owner)
            return;
        const auto values = owner->settingsValues();
        for (auto* summary : container->findChildren<QPushButton*>()) {
            if (!summary->property("settingsFontButton").toBool())
                continue;
            const auto action = summary->property("settingsFontAction").toString();
            QFont font;
            QColor color;
            const auto editor = values.value(QStringLiteral("editor")).toMap();
            if (action == "fontAction" || action == "lineNumberFontAction") {
                const bool lines = action == "lineNumberFontAction";
                font =
                    editor.value(lines ? QStringLiteral("lineNumberFont") : QStringLiteral("font"))
                        .value<QFont>();
                color = editor
                            .value(lines ? QStringLiteral("lineNumberTextColor")
                                         : QStringLiteral("textColor"))
                            .value<QColor>();
            } else if (action == "statusBarFontAction") {
                const auto bar = values.value(QStringLiteral("statusBar")).toMap();
                font = bar.value(QStringLiteral("font")).value<QFont>();
                color = bar.value(QStringLiteral("textColor")).value<QColor>();
            } else if (action == "activeTabFontAction" || action == "inactiveTabFontAction") {
                const bool active = action == "activeTabFontAction";
                font = values.value(QStringLiteral("tabs"))
                           .toMap()
                           .value(active ? QStringLiteral("activeFont")
                                         : QStringLiteral("inactiveFont"))
                           .value<QFont>();
                color = values.value(QStringLiteral("titleBarColors"))
                            .toMap()
                            .value(active ? QStringLiteral("activeTabText")
                                          : QStringLiteral("inactiveTabText"))
                            .value<QColor>();
            } else if (action == "contextMenuFontAction" ||
                       action == "inactiveContextMenuFontAction") {
                const bool inactive = action == "inactiveContextMenuFontAction";
                font = inactive ? inactiveContextMenuFont(*qApp) : contextMenuFont(*qApp);
                color =
                    inactive ? inactiveContextMenuTextColor(*qApp) : contextMenuTextColor(*qApp);
            } else {
                font = QApplication::font();
                color = QApplication::palette().color(QPalette::WindowText);
            }
            auto text =
                tr("%1 · %2 px").arg(font.family()).arg(toLogicalPixelFont(font).pixelSize());
            if (action != "fontAction")
                text += tr(" · %1").arg(color.name(QColor::HexRgb).toUpper());
            summary->setText(text);
        }
    };
    auto* editorFontCard = editorFontLayout->parentWidget();
    watchSettings(editorFontCard,
                  [editorFontCard, refreshFontSummaries] { refreshFontSummaries(editorFontCard); });
    watchSettings(fonts, [fonts, refreshFontSummaries] { refreshFontSummaries(fonts); });
    observeSections(this);
    updateBreadcrumbs();
    applySettingsStyle(this);
    qApp->installEventFilter(this);
    connect(this, &QObject::destroyed, qApp, [this] { qApp->removeEventFilter(this); });
}

void SettingsPage::addToggle(QVBoxLayout* layout, QAction* action, const QString& objectName,
                             const QString& description) {
    auto* toggle = addSettingsSwitchCard(layout, action->text(), description, objectName);
    toggle->setToolTip(action->toolTip());
    toggle->setAccessibleDescription(action->toolTip());
    toggle->setChecked(action->isChecked());
    connect(toggle, &QCheckBox::toggled, action, &QAction::setChecked);
    connect(action, &QAction::toggled, toggle, [toggle](bool checked) {
        const QSignalBlocker blocker(toggle);
        toggle->setChecked(checked);
    });
}

void SettingsPage::refreshCornerRadiusValues(const QApplication& application) {
    for (auto* spin : findChildren<QDoubleSpinBox*>()) {
        const auto property = spin->property("notexCornerRadiusRole");
        if (!property.isValid() || !isValidCornerRadiusRole(property.toInt()))
            continue;
        const QSignalBlocker blocker(spin);
        spin->setValue(cornerRadius(application, static_cast<CornerRadiusRole>(property.toInt())));
    }
}

SettingsSection* SettingsPage::currentSection() const noexcept {
    return currentSections_.isEmpty() ? nullptr : currentSections_.last();
}
QList<SettingsSection*> SettingsPage::sectionPath(SettingsSection* section) const {
    QList<SettingsSection*> path;
    while (section && sectionLocations_.contains(section)) {
        path.prepend(section);
        section = sectionLocations_.value(section).parent;
    }
    return path;
}
SettingsSection* SettingsPage::sectionForControl(QWidget* control) const {
    for (auto* ancestor = control; ancestor && ancestor != this;
         ancestor = ancestor->parentWidget())
        if (auto* section = qobject_cast<SettingsSection*>(ancestor))
            return section;
    SettingsSection* owner = nullptr;
    int depth = -1;
    for (auto it = sectionLocations_.cbegin(); it != sectionLocations_.cend(); ++it) {
        auto* content = it.key()->content();
        if (content && (content == control || content->isAncestorOf(control))) {
            const int candidateDepth = sectionPath(it.key()).size();
            if (candidateDepth > depth) {
                owner = it.key();
                depth = candidateDepth;
            }
        }
    }
    return owner;
}
void SettingsPage::clearEditors() {
    while (!editorPages_.isEmpty()) {
        auto* page = editorPages_.takeLast();
        rightStack_->removeWidget(page);
        for (auto* child : page->findChildren<QWidget*>())
            child->setObjectName(QString());
        page->deleteLater();
    }
}
void SettingsPage::openSection(SettingsSection* section) {
    if (!section || !sectionLocations_.contains(section))
        return;
    clearEditors();
    const auto path = sectionPath(section);
    categories_->setCurrentRow(sectionLocations_.value(section).category);
    currentSections_ = path;
    section->ensureContent();
    if (!section->content())
        return;
    auto& location = sectionLocations_[section];
    const bool created = !location.page;
    if (created) {
        auto* scroll = new SettingsCardsScrollArea(rightStack_);
        scroll->setObjectName(section->objectName() + QStringLiteral("Page"));
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        auto* container = new SettingsPageSurface(scroll);
        auto* layout = new QVBoxLayout(container);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* content = section->content();
        if (content->findChildren<SettingsSection*>().isEmpty() &&
            !content->findChild<QLayout*>(QStringLiteral("settingsCardsLayout"))) {
            auto* surface = new SettingsFrame(container);
            surface->setProperty("settingsCard", true);
            surface->setProperty("settingsCardSurface", true);
            setSettingsTextRole(surface, QStringLiteral("Карточки"));
            auto* fields = new QVBoxLayout(surface);
            fields->addWidget(content);
            layout->addWidget(surface);
        } else {
            // Список подразделов уже состоит из отдельных карточек. Общая
            // поверхность скрыла бы промежутки с фоном страницы между ними.
            alignSettingsContent(*content);
            layout->addWidget(content);
        }
        section->content()->show();
        layout->addStretch();
        scroll->setWidget(container);
        installSmoothScroll(*scroll,
                            section->objectName() == QLatin1String("settingsScrollButtonSection")
                                ? QStringLiteral("scrollSettings")
                                : scrollSectionProfile(section->objectName()));
        rightStack_->addWidget(scroll);
        location.page = scroll;
    }
    rightStack_->setCurrentWidget(location.page);
    updateBreadcrumbs();
    applySettingsAppearance(this);
    if (created) {
        auto* scroll = location.page.data();
        const int savedScroll = location.restoredScroll;
        location.restoredScroll = 0;
        QTimer::singleShot(0, scroll, [scroll, savedScroll] {
            scroll->verticalScrollBar()->setValue(savedScroll);
        });
    }
    animateSettingsTransition(location.page, AnimationRole::SettingsSection);
}
void SettingsPage::restoreSectionPath(const QStringList& names) {
    for (const auto& name : names) {
        auto* section = findChild<SettingsSection*>(name);
        if (!section)
            break;
        openSection(section);
    }
}
void SettingsPage::updateBreadcrumbs() {
    QStringList titles;
    if (rightStack_->currentWidget() == results_)
        titles.append(tr("Результаты поиска"));
    else {
        if (!resultQuery_.isEmpty())
            titles.append(tr("К результатам поиска"));
        titles.append(categories_->currentItem()->text());
        for (auto* section : currentSections_)
            titles.append(section->heading()->text().remove(QChar(0x2026)));
        for (auto* page : editorPages_)
            titles.append(page->windowTitle());
    }
    bool same = titles.size() == breadcrumbButtons_.size();
    for (int index = 0; same && index < titles.size(); ++index)
        same = breadcrumbButtons_.at(index)->text() == titles.at(index);
    if (same) {
        updateBreadcrumbLayout();
        return;
    }
    while (auto* rawItem = breadcrumbLayout_->takeAt(0)) {
        const std::unique_ptr<QLayoutItem> item(rawItem);
        if (auto* widget = item->widget()) {
            widget->hide();
            widget->setObjectName(QString());
            widget->deleteLater();
        }
    }
    breadcrumbButtons_.clear();
    breadcrumbSeparators_.clear();
    breadcrumbOverflow_ = new SettingsBreadcrumbButton(QStringLiteral("…"), breadcrumbs_, true);
    breadcrumbOverflow_->setObjectName(QStringLiteral("settingsBreadcrumbOverflow"));
    breadcrumbOverflow_->setAccessibleName(tr("Предыдущие уровни настроек"));
    breadcrumbLayout_->addWidget(breadcrumbOverflow_);
    auto* overflowSeparator = new SettingsBreadcrumbSeparator(breadcrumbs_);
    overflowSeparator->setObjectName(QStringLiteral("settingsBreadcrumbOverflowSeparator"));

    breadcrumbOverflowSeparator_ = overflowSeparator;
    breadcrumbLayout_->addWidget(overflowSeparator);
    connect(breadcrumbOverflow_, &QPushButton::clicked, this, [this] {
        auto* menu = new QMenu(breadcrumbOverflow_);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        for (int index = 0; index < breadcrumbButtons_.size() - 1; ++index)
            if (breadcrumbButtons_.at(index)->isHidden()) {
                auto* action = menu->addAction(breadcrumbButtons_.at(index)->text());
                connect(action, &QAction::triggered, this,
                        [this, index] { navigateBreadcrumb(index); });
            }
        menu->popup(breadcrumbOverflow_->mapToGlobal(QPoint(0, breadcrumbOverflow_->height())));
    });
    for (int index = 0; index < titles.size(); ++index) {
        auto* button = new SettingsBreadcrumbButton(titles.at(index), breadcrumbs_, index == 0);
        button->setObjectName(QStringLiteral("settingsBreadcrumb_%1").arg(index));
        button->setEnabled(index != titles.size() - 1);
        connect(button, &QPushButton::clicked, this, [this, index] { navigateBreadcrumb(index); });
        breadcrumbButtons_.append(button);
        breadcrumbLayout_->addWidget(button);
        if (index != titles.size() - 1) {
            auto* separator = new SettingsBreadcrumbSeparator(breadcrumbs_);
            separator->setObjectName(QStringLiteral("settingsBreadcrumbSeparator_%1").arg(index));

            breadcrumbSeparators_.append(separator);
            breadcrumbLayout_->addWidget(separator);
        }
    }
    breadcrumbLayout_->addStretch();
    updateBreadcrumbLayout();
}
void SettingsPage::updateBreadcrumbLayout() {
    if (breadcrumbButtons_.isEmpty())
        return;
    const int rowWidth = breadcrumbRowLayout_->parentWidget()->width();
    const auto [left, right] = settingsColumnGutters(rowWidth);
    const QMargins margins(left, 0, right, 0);
    if (breadcrumbRowLayout_->contentsMargins() != margins)
        breadcrumbRowLayout_->setContentsMargins(margins);
    const int visibleWidth = qMax(0, rowWidth - left - right);
    if (breadcrumbs_->height() != breadcrumbHeight())
        breadcrumbs_->setFixedHeight(breadcrumbHeight());
    for (auto* button : breadcrumbButtons_)
        static_cast<SettingsBreadcrumbButton*>(button)->refreshAppearance();
    if (breadcrumbOverflow_)
        static_cast<SettingsBreadcrumbButton*>(breadcrumbOverflow_)->refreshAppearance();
    for (auto* separator : breadcrumbSeparators_)
        static_cast<SettingsBreadcrumbSeparator*>(separator)->refreshAppearance();
    if (breadcrumbOverflowSeparator_)
        static_cast<SettingsBreadcrumbSeparator*>(breadcrumbOverflowSeparator_)
            ->refreshAppearance();
    int hidden = 0;
    const int spacing = breadcrumbLayout_->spacing();
    const auto requiredWidth = [&](int hiddenCount) {
        int width = hiddenCount > 0
                        ? breadcrumbOverflow_->sizeHint().width() +
                              breadcrumbOverflowSeparator_->sizeHint().width() + 2 * spacing
                        : 0;
        for (int index = hiddenCount; index < breadcrumbButtons_.size(); ++index) {
            width += breadcrumbButtons_.at(index)->sizeHint().width();
            if (index < breadcrumbSeparators_.size())
                width += breadcrumbSeparators_.at(index)->sizeHint().width() + 2 * spacing;
        }
        return width;
    };
    while (hidden < breadcrumbButtons_.size() - 1 && requiredWidth(hidden) > visibleWidth)
        ++hidden;
    breadcrumbOverflow_->setVisible(hidden > 0);
    breadcrumbOverflowSeparator_->setVisible(hidden > 0);
    for (int index = 0; index < breadcrumbButtons_.size(); ++index)
        breadcrumbButtons_.at(index)->setVisible(index >= hidden);
    for (int index = 0; index < breadcrumbSeparators_.size(); ++index)
        breadcrumbSeparators_.at(index)->setVisible(index >= hidden);
    auto* current = breadcrumbButtons_.last();
    const int otherWidth = requiredWidth(hidden) - current->sizeHint().width();
    current->setMaximumWidth(qMax(24, visibleWidth - otherWidth));
}
void SettingsPage::navigateBreadcrumb(int index) {
    if (!resultQuery_.isEmpty()) {
        if (index == 0) {
            showSearchResults();
            return;
        }
        --index;
    }
    if (index == 0) {
        returnToCategory();
    } else if (index <= currentSections_.size())
        openSection(currentSections_.at(index - 1));
    else {
        const int editorsToKeep = index - currentSections_.size();
        while (editorPages_.size() > editorsToKeep)
            popEditor();
    }
}
void SettingsPage::pushEditor(const QString& title, QWidget* editor) {
    editor->setWindowTitle(title);
    editor->setAccessibleName(title);
    auto* page = new QWidget(rightStack_);
    page->setWindowTitle(title);
    page->setObjectName(QStringLiteral("settingsDetailPage"));
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new SettingsCardsScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(editor);
    installSmoothScroll(*scroll, qobject_cast<LogicalPixelFontEditor*>(editor)
                                     ? QStringLiteral("fontEditor")
                                     : QStringLiteral("colorEditor"));
    layout->addWidget(scroll, 1);
    editorPages_.append(page);
    rightStack_->setCurrentIndex(rightStack_->addWidget(page));
    updateBreadcrumbs();
    applySettingsAppearance(this);
}
void SettingsPage::popEditor() {
    if (editorPages_.isEmpty())
        return;
    auto* page = editorPages_.takeLast();
    rightStack_->removeWidget(page);
    page->deleteLater();
    rightStack_->setCurrentWidget(!editorPages_.isEmpty() ? editorPages_.last()
                                  : currentSection()
                                      ? sectionLocations_.value(currentSection()).page.data()
                                      : static_cast<QWidget*>(pages_));
    updateBreadcrumbs();
    applySettingsAppearance(this);
}
void SettingsPage::returnToCategory() {
    const bool changed = rightStack_->currentWidget() != pages_;
    clearEditors();
    currentSections_.clear();
    rightStack_->setCurrentWidget(pages_);
    updateBreadcrumbs();
    if (changed && pages_->currentIndex() == categories_->currentRow()) {
        applySettingsAppearance(this);
        restoreCategoryScroll();
    }
}
void SettingsPage::editColor(const QString& title, const QColor& initial,
                             std::function<void(const QColor&)> apply) {
    if (auto* owner = qobject_cast<MainWindow*>(window()))
        owner->showSettingsPage();
    auto* editor = new SettingsColorEditor(this);
    editor->setCurrentColor(initial);
    connect(editor, &SettingsColorEditor::colorChanged, editor, std::move(apply));
    pushEditor(title, editor);
}
void SettingsPage::editFont(const QString& title, const QFont& initial, const QColor& color,
                            std::function<void(const QFont&, const QColor&)> apply,
                            bool editColor) {
    auto* editor = new LogicalPixelFontEditor(initial, this, editColor);
    editor->setCurrentColor(color);
    connect(editor, &LogicalPixelFontEditor::appearanceChanged, editor, std::move(apply));
    pushEditor(title, editor);
}
void SettingsPage::showChanges() {
    if (categories_->currentRow() == developerCategory_) {
        cancelSearch();
        showCategory(categories_->currentRow());
    } else {
        categories_->setCurrentRow(developerCategory_);
    }
    auto* scroll = static_cast<QScrollArea*>(pages_->widget(developerCategory_));
    QTimer::singleShot(0, this, [this, scroll] {
        if (rightStack_->currentWidget() == pages_ && pages_->currentWidget() == scroll)
            scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    });
}

void SettingsPage::showCategory(int row) {
    auto* category = static_cast<SettingsCardsScrollArea*>(pages_->widget(row));
    category->activateCategory();
    // Отчёт строится только при открытии своей категории.
    if (row == developerCategory_ && !changesReport_) {
        auto* content = category->widget();
        changesReport_ = createSettingsChangesPage(content, tr("Список изменений"));
        alignSettingsContent(*changesReport_);
        auto* layout = static_cast<QVBoxLayout*>(content->layout());
        layout->addWidget(changesReport_);
        layout->addStretch();
    }
    returnToCategory();
    pages_->setCurrentIndex(row);
    applySettingsAppearance(this);
    restoreCategoryScroll();
    animateSettingsTransition(category, AnimationRole::SettingsCategory);
}

void SettingsPage::cancelSearch() {
    beforeSearchCategory_ = -1;
    beforeSearchSections_.clear();
    resultQuery_.clear();
    results_->clear();
    search_->clear();
}

void SettingsPage::showSearchResults() {
    const auto query = resultQuery_;
    resultQuery_.clear();
    search_->setText(query);
    if (resultRow_ >= 0 && resultRow_ < results_->count())
        results_->setCurrentRow(resultRow_);
    results_->setFocus();
    results_->verticalScrollBar()->setValue(resultScroll_);
}

static void removeSearchEllipses(QString& text) {
    if (!text.contains(u'…') && !text.contains(QLatin1String("...")))
        return;
    static const QRegularExpression ellipses(QStringLiteral("\\s*(?:…|\\.{3})(?=\\s*(?:→|$))"));
    text.remove(ellipses);
}

void SettingsPage::indexSettings() {
    entries_.clear();
    QSet<QString> lazyNames;
    for (const auto& group : detail::lazySettingsSearchGroups)
        for (int i = group.first; i < group.first + group.count; ++i)
            lazyNames.insert(QString::fromUtf8(detail::lazySettingsSearchControls[i].name));
    QHash<QWidget*, QString> groupDescriptions;
    QSet<QWidget*> indexed;
    const auto indexControls = [&](QWidget* root, int category) {
        for (auto* control : root->findChildren<QWidget*>()) {
            if (indexed.contains(control))
                continue;
            indexed.insert(control);
            if (control->objectName().isEmpty() ||
                (!qobject_cast<QAbstractButton*>(control) &&
                 !qobject_cast<QAbstractSpinBox*>(control) && !qobject_cast<QComboBox*>(control)))
                continue;
            const auto name = control->objectName();
            // Поиск оформления использует тот же реестр, даже до создания его полей.
            if (name.startsWith(QStringLiteral("settingsThemeParameter_")) ||
                name.startsWith(QStringLiteral("settingsTheme_")) ||
                name.startsWith(QStringLiteral("settingsThemeReset")) || lazyNames.contains(name) ||
                name.startsWith(QStringLiteral("scrollProfile_")) ||
                name.startsWith(QStringLiteral("scrollEnabled_")) ||
                name.startsWith(QStringLiteral("scrollDuration_")) ||
                name.startsWith(QStringLiteral("scrollStep_")) ||
                name == QStringLiteral("ScrollLeftButton") ||
                name == QStringLiteral("ScrollRightButton"))
                continue;
            QString title = control->accessibleName();
            // Описание карточки помогает при просмотре раздела, но не является
            // именем параметра. Иначе запросы про отдельные поля находят и карточку.
            QString description = control->property("settingsSectionHeading").toBool()
                                      ? QString()
                                      : control->accessibleDescription();
            if (auto* button = qobject_cast<QAbstractButton*>(control); title.isEmpty() && button)
                title = button->text();
            QStringList groups;
            QStringList sectionNames;
            if (auto* owner = sectionForControl(control)) {
                category = sectionLocations_.value(owner).category;
                for (auto* section : sectionPath(owner)) {
                    groups.append(section->heading()->text());
                    sectionNames.append(section->objectName());
                }
            }
            for (QWidget* ancestor = control->parentWidget(); ancestor && ancestor != this;
                 ancestor = ancestor->parentWidget()) {
                const auto* group = qobject_cast<QGroupBox*>(ancestor);
                const QString groupTitle =
                    group ? group->title() : ancestor->property("settingsCardTitle").toString();
                if (!groupTitle.isEmpty()) {
                    groups.prepend(groupTitle);
                    if (!groupDescriptions.contains(ancestor)) {
                        QStringList labels;
                        if (const auto* card = qobject_cast<SettingsCard*>(ancestor))
                            labels.append(card->heading()->accessibleDescription());
                        for (const auto* label : ancestor->findChildren<QLabel*>())
                            labels.append(label->text());
                        groupDescriptions.insert(ancestor, labels.join(QLatin1Char(' ')));
                    }
                    description += QLatin1Char(' ') + groupDescriptions.value(ancestor);
                }
                if (title.isEmpty()) {
                    if (auto* form = qobject_cast<QFormLayout*>(ancestor->layout())) {
                        if (auto* label = qobject_cast<QLabel*>(form->labelForField(control)))
                            title = label->text();
                    }
                }
            }
            title.remove(QLatin1Char('&'));
            if (title.isEmpty())
                continue;
            groups.prepend(categories_->item(category)->text());
            entries_.append({control, title, groups.join(QStringLiteral(" → ")),
                             description + QLatin1Char(' ') + control->toolTip(), category, name,
                             sectionNames});
        }
    };
    for (int category = 0; category < pages_->count(); ++category)
        indexControls(pages_->widget(category), category);
    if (!changesReport_)
        entries_.append({nullptr,
                         tr("Добавить инструкцию для переноса настроек"),
                         categories_->item(developerCategory_)->text() + QStringLiteral(" → ") +
                             tr("Список изменений"),
                         tr("Дополнительная инструкция"),
                         developerCategory_,
                         QStringLiteral("settingsChangesAdditionalInstructionCheckBox"),
                         {}});
    for (auto it = sectionLocations_.cbegin(); it != sectionLocations_.cend(); ++it)
        if (it.key()->content())
            indexControls(it.key()->content(), it.value().category);
    for (const auto& group : detail::lazySettingsSearchGroups) {
        const QString sectionName = QString::fromUtf8(group.section);
        auto* section = findChild<SettingsSection*>(sectionName);
        const int category = sectionLocations_.value(section).category;
        QString path = categories_->item(category)->text() + QStringLiteral(" → ") +
                       section->heading()->text();
        if (*group.groups)
            path += QStringLiteral(" → ") + tr(group.groups);
        for (int i = group.first; i < group.first + group.count; ++i) {
            const auto& control = detail::lazySettingsSearchControls[i];
            entries_.append({nullptr,
                             tr(control.title),
                             path,
                             tr(group.description),
                             category,
                             QString::fromUtf8(control.name),
                             {sectionName}});
        }
    }
    const QString outer = QStringLiteral("settingsMenuAppearanceButtonSection");
    const QString path = categories_->item(developerCategory_)->text() + QStringLiteral(" → ") +
                         findChild<SettingsSection*>(outer)->heading()->text();
    QSet<QString> groups;
    const auto add = [&](const QString& title, const QString& entryPath, const QString& name,
                         const QStringList& sections, const QString& terms = {}) {
        entries_.append({nullptr, title, entryPath,
                         tr("Изменения действуют во всех окнах.") + QLatin1Char(' ') + terms,
                         developerCategory_, name, sections});
    };
    QHash<QString, QString> parameterGroups;
    for (const auto& parameter : settingsAppearanceParameters())
        parameterGroups.insert(parameter.key, parameter.group);
    for (const auto& parameter : settingsAppearanceParameters()) {
        const auto group = parameter.group;
        const auto inner = QStringLiteral("settingsTheme_") + group + QStringLiteral("Section");
        const auto groupPath = path + QStringLiteral(" → ") + group;
        if (!groups.contains(group)) {
            groups.insert(group);
            add(group, path, QStringLiteral("settingsTheme_") + group, {outer});
            add(tr("Сбросить эту группу"), groupPath, QStringLiteral("settingsThemeReset_") + group,
                {outer, inner});
        }
        const auto editorKey = settingsAppearanceEditorKey(parameter);
        const auto editorGroup = parameterGroups.value(editorKey);
        const auto role = editorKey.section(QLatin1Char('.'), 0, 0);
        add(parameter.label, path + QStringLiteral(" → ") + editorGroup,
            QStringLiteral("settingsThemeParameter_") + editorKey,
            {outer, QStringLiteral("settingsTheme_") + editorGroup + QStringLiteral("Section")},
            role == editorGroup ? QString{} : role);
    }
    add(tr("Сбросить всё оформление меню настроек"), path, QStringLiteral("settingsThemeResetAll"),
        {outer});
    const auto scrollOuter = QStringLiteral("settingsScrollButtonSection");
    const int scrollCategory =
        sectionLocations_.value(findChild<SettingsSection*>(scrollOuter)).category;
    for (const auto& profile : scrollProfiles()) {
        const auto button = QStringLiteral("scrollProfile_") + profile.id;
        // Поиск показывает одну строку на область. Поле выбирается при переходе.
        QString description =
            tr("Плавная прокрутка колесом Максимальная длительность прокрутки, мс "
               "Расстояние за шаг колеса, px");
        for (const auto direction : {Qt::Vertical, Qt::Horizontal}) {
            if (profile.directions.testFlag(direction))
                description +=
                    QLatin1Char(' ') + (direction == Qt::Vertical ? tr("Вертикальная прокрутка")
                                                                  : tr("Горизонтальная прокрутка"));
        }
        const auto suffix = profile.directions.testFlag(Qt::Vertical)
                                ? QStringLiteral("_vertical")
                                : QStringLiteral("_horizontal");
        entries_.append({nullptr,
                         profile.label,
                         tr("Интерфейс → Прокрутка"),
                         description,
                         scrollCategory,
                         QStringLiteral("scrollEnabled_") + profile.id + suffix,
                         {scrollOuter, button + QStringLiteral("Section")}});
    }
    for (auto& entry : entries_)
        removeSearchEllipses(entry.title);
}
void SettingsPage::observeSections(QWidget* root, SettingsSection* owner) {
    for (auto* section : root->findChildren<SettingsSection*>()) {
        if (sectionLocations_.contains(section))
            continue;
        SettingsSection* parent = owner;
        for (auto* ancestor = section->parentWidget(); ancestor && ancestor != root;
             ancestor = ancestor->parentWidget())
            if (auto* candidate = qobject_cast<SettingsSection*>(ancestor)) {
                parent = candidate;
                break;
            }
        int category = parent ? sectionLocations_.value(parent).category : 0;
        if (!parent)
            for (int index = 0; index < pages_->count(); ++index)
                if (pages_->widget(index)->isAncestorOf(section)) {
                    category = index;
                    break;
                }
        const auto state = restoredSectionStates_.value(section->objectName()).toMap();
        sectionLocations_.insert(
            section, {parent, category, {}, state.value(QStringLiteral("scroll")).toInt()});
        section->restoreNavigationState(state);
        restoredSectionStates_.remove(section->objectName());
        connect(section, &SettingsSection::contentCreated, this,
                &SettingsPage::prepareSectionContent, Qt::UniqueConnection);
        connect(section, &SettingsSection::activated, this,
                [this, section] { openSection(section); });
    }
}
void SettingsPage::prepareSectionContent(QWidget* content) {
    observeSections(content, qobject_cast<SettingsSection*>(sender()));
    if (content->isVisibleTo(this))
        applySettingsAppearance(this);
}
void SettingsPage::search(const QString& query) {
    const QString needle = query.trimmed();
    if (needle.isEmpty()) {
        // После перехода к параметру поле пустое, а выдача остаётся доступной.
        if (!resultQuery_.isEmpty())
            return;
        results_->clear();
        if (beforeSearchCategory_ >= 0) {
            const int category = beforeSearchCategory_, scroll = beforeSearchScroll_;
            const auto path = beforeSearchSections_;
            beforeSearchCategory_ = -1;
            beforeSearchSections_.clear();
            categories_->setCurrentRow(category);
            returnToCategory();
            restoreSectionPath(path);
            auto* current = rightStack_->currentWidget() == pages_ ? pages_->currentWidget()
                                                                   : rightStack_->currentWidget();
            if (auto* bar = categoryScrollBar(current))
                bar->setValue(scroll);
        }
        return;
    }
    // Новый запрос со страницы параметра получает собственную точку возврата.
    if (!resultQuery_.isEmpty()) {
        resultQuery_.clear();
        beforeSearchCategory_ = -1;
    }
    if (entries_.isEmpty())
        indexSettings();
    if (beforeSearchCategory_ < 0) {
        beforeSearchCategory_ = categories_->currentRow();
        beforeSearchSections_.clear();
        for (auto* section : currentSections_)
            beforeSearchSections_.append(section->objectName());
        auto* current = rightStack_->currentWidget() == pages_ ? pages_->currentWidget()
                                                               : rightStack_->currentWidget();
        auto* bar = categoryScrollBar(current);
        beforeSearchScroll_ = bar ? bar->value() : 0;
    }
    if (rightStack_->currentWidget() != results_)
        returnToCategory();
    results_->clear();
    const auto words = needle.simplified().split(QLatin1Char(' '));
    const QHash<QString, QString> aliases{
        {QStringLiteral("settingsLineNumbersCheckBox"), tr("номера строк показать номера")},
        {QStringLiteral("settingsWordWrapCheckBox"), tr("перенос длинных строк автоматический")},
        {QStringLiteral("settingsCurrentLineHighlightCheckBox"), tr("выделить активную строку")},
        {QStringLiteral("settingsStatusBarCheckBox"), tr("панель статуса нижняя строка")},
        {QStringLiteral("settingsStatusOrderButton"),
         tr("порядок статус бар курсор перезапись символы слова строки кодировка окончание строк "
            "масштаб")},
        {QStringLiteral("settingsFontButton"), tr("размер текста документа буквы")},
        {QStringLiteral("externalFilesInNewWindowCheckBox"), tr("открытие файлов из проводника")},
        {QStringLiteral("settingsChangesAdditionalInstructionCheckBox"),
         tr("дополнительная инструкция")},
    };
    struct Match {
        int entry;
        std::array<int, 4> rank;
    };
    QList<Match> matches;
    const auto contains = [](const QString& field, const QString& word) {
        return field.contains(word, Qt::CaseInsensitive);
    };
    // При дописывании запроса каждое прежнее слово остаётся условием поиска.
    // До сортировки сохраняем порядок индекса для равных оценок.
    const bool refine = !lastSearch_.isEmpty() && needle.startsWith(lastSearch_);
    const auto candidates = refine ? matchingEntries_ : QList<int>{};
    matchingEntries_.clear();
    lastSearch_ = needle;
    const auto count = refine ? candidates.size() : entries_.size();
    for (int n = 0; n < count; ++n) {
        const int i = refine ? candidates.at(n) : n;
        const auto& entry = entries_.at(i);
        const auto alias = aliases.value(entry.controlName);
        const auto& title = entry.title;
        std::array<int, 4> rank{title.compare(needle, Qt::CaseInsensitive) == 0};
        bool matched = true;
        for (const auto& word : words) {
            if (contains(title, word))
                ++rank[1];
            else if (contains(alias, word))
                ++rank[2];
            else if (contains(entry.path, word))
                ++rank[3];
            else if (!contains(entry.description, word)) {
                matched = false;
                break;
            }
        }
        if (matched) {
            matchingEntries_.append(i);
            matches.append({i, rank});
        }
    }
    std::stable_sort(matches.begin(), matches.end(),
                     [](const Match& a, const Match& b) { return a.rank > b.rank; });
    for (const auto& match : matches) {
        const auto& entry = entries_[match.entry];
        auto path = entry.path;
        removeSearchEllipses(path);
        auto item = std::make_unique<QListWidgetItem>(entry.title + QLatin1Char('\n') + path);
        item->setData(Qt::UserRole, match.entry);
        results_->addItem(item.release());
    }
    if (results_->count() == 0) {
        auto* item = new QListWidgetItem(
            tr("Ничего не найдено\nПопробуйте другое название параметра."), results_);
        item->setFlags(Qt::NoItemFlags);
    }
    if (rightStack_->currentWidget() != results_) {
        rightStack_->setCurrentWidget(results_);
        updateBreadcrumbs();
        applySettingsAppearance(this);
    }
}
void SettingsPage::activateResult(QListWidgetItem* item) {
    if (!item || !item->data(Qt::UserRole).isValid())
        return;
    auto entry = entries_.at(item->data(Qt::UserRole).toInt());
    if (entry.controlName.startsWith(QLatin1String("scrollEnabled_"))) {
        const auto query = search_->text().toCaseFolded();
        const auto prefix = query.contains(tr("шаг")) || query.contains(tr("расстояни"))
                                ? QStringLiteral("scrollStep_")
                            : query.contains(tr("длитель")) || query.contains(tr("мс"))
                                ? QStringLiteral("scrollDuration_")
                                : QStringLiteral("scrollEnabled_");
        entry.controlName.replace(0, int(sizeof("scrollEnabled_") - 1), prefix);
        if (query.contains(tr("горизонт")))
            entry.controlName =
                entry.controlName.left(entry.controlName.lastIndexOf(QLatin1Char('_'))) +
                QStringLiteral("_horizontal");
    }
    resultQuery_ = search_->text();
    resultRow_ = results_->row(item);
    resultScroll_ = results_->verticalScrollBar()->value();
    {
        const QSignalBlocker categoryBlock(categories_);
        search_->clear();
        categories_->setCurrentRow(entry.category);
    }
    showCategory(entry.category);
    for (const auto& name : entry.sectionNames) {
        if (auto* section = findChild<SettingsSection*>(name)) {
            openSection(section);
        }
    }
    if (!entry.control && !entry.controlName.isEmpty())
        entry.control = findChild<QWidget*>(entry.controlName);
    if (!entry.control)
        return;
    if (auto* section = qobject_cast<SettingsSection*>(entry.control->parentWidget());
        section && section->heading() == entry.control)
        return;
    for (QWidget* ancestor = entry.control->parentWidget(); ancestor && ancestor != this;
         ancestor = ancestor->parentWidget()) {
        if (auto* card = qobject_cast<SettingsCard*>(ancestor);
            card && card->heading()->isCheckable())
            card->heading()->setChecked(true);
        if (auto* stack = qobject_cast<QStackedWidget*>(ancestor->parentWidget()))
            stack->setCurrentWidget(ancestor);
        if (auto* tabs = qobject_cast<QTabWidget*>(ancestor->parentWidget()))
            tabs->setCurrentWidget(ancestor);
    }
    QTimer::singleShot(0, this, [this, entry] {
        if (!entry.control || !entry.control->isVisibleTo(this))
            return;
        auto* current = rightStack_->currentWidget() == pages_ ? pages_->widget(entry.category)
                                                               : rightStack_->currentWidget();
        if (auto* scroll = qobject_cast<QScrollArea*>(current))
            scroll->ensureWidgetVisible(entry.control, 20, 40);
        animateSettingsTransition(current, AnimationRole::SettingsResult);
        // Результат поиска указывает на конкретное поле, которое можно сразу изменить.
        entry.control->setFocus(Qt::OtherFocusReason);
    });
}
void SettingsPage::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    updateCategoryWidth();
    if (!search_->text().isEmpty())
        search(search_->text());
    restoreCategoryScroll();
}
void SettingsPage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updateCategoryWidth();
}

void SettingsPage::updateCategoryWidth() {
    if (auto* body = findChild<QLayout*>(QStringLiteral("settingsBodyLayout")))
        body->setSpacing(settingsAppearanceNumber(QStringLiteral("Общие.categoryGap")) -
                         categoryTrailingMargin());
    static_cast<SettingsCategoryList*>(categories_)->fitToPage(width());
}
void SettingsPage::restoreCategoryScroll() {
    const int category = pages_->currentIndex();
    if (!restoredScroll_.contains(category))
        return;
    QTimer::singleShot(0, this, [this, category] {
        if (pages_->currentIndex() != category || !pages_->isVisibleTo(this) ||
            !restoredScroll_.contains(category))
            return;
        if (auto* bar = categoryScrollBar(pages_->widget(category)))
            bar->setValue(restoredScroll_.take(category));
    });
}
QVariantMap SettingsPage::navigationState() const {
    QVariantMap sections = restoredSectionStates_;
    for (auto it = sectionLocations_.cbegin(); it != sectionLocations_.cend(); ++it) {
        auto state = it.key()->navigationState();
        state.insert(QStringLiteral("scroll"), it.value().page
                                                   ? it.value().page->verticalScrollBar()->value()
                                                   : it.value().restoredScroll);
        sections.insert(it.key()->objectName(), state);
    }
    QStringList path;
    for (auto* section : currentSections_)
        path.append(section->objectName());
    QVariantList scroll;
    for (int i = 0; i < pages_->count(); ++i) {
        auto* bar = categoryScrollBar(pages_->widget(i));
        scroll.append(restoredScroll_.value(i, bar ? bar->value() : 0));
    }
    return {{QStringLiteral("category"), categories_->currentRow()},
            {QStringLiteral("sectionPath"), path},
            {QStringLiteral("sections"), sections},
            {QStringLiteral("scroll"), scroll},
            {QStringLiteral("beforeSearchCategory"), beforeSearchCategory_},
            {QStringLiteral("beforeSearchSections"), beforeSearchSections_},
            {QStringLiteral("beforeSearchScroll"), beforeSearchScroll_},
            {QStringLiteral("searchText"), search_->text()},
            {QStringLiteral("resultQuery"), resultQuery_},
            {QStringLiteral("resultScroll"), resultScroll_},
            {QStringLiteral("resultRow"), resultRow_}};
}
void SettingsPage::restoreNavigationState(const QVariantMap& state) {
    if (state.isEmpty())
        return;
    restoredSectionStates_ = state.value(QStringLiteral("sections")).toMap();
    for (auto it = sectionLocations_.begin(); it != sectionLocations_.end(); ++it) {
        const auto sectionState = restoredSectionStates_.take(it.key()->objectName()).toMap();
        it.key()->restoreNavigationState(sectionState);
        it->restoredScroll = sectionState.value(QStringLiteral("scroll")).toInt();
    }
    categories_->setCurrentRow(state.value(QStringLiteral("category")).toInt());
    const auto scroll = state.value(QStringLiteral("scroll")).toList();
    for (int i = 0; i < scroll.size(); ++i)
        restoredScroll_.insert(i, scroll.at(i).toInt());
    beforeSearchCategory_ = state.value(QStringLiteral("beforeSearchCategory"), -1).toInt();
    beforeSearchSections_ = state.value(QStringLiteral("beforeSearchSections")).toStringList();
    beforeSearchScroll_ = state.value(QStringLiteral("beforeSearchScroll")).toInt();
    restoreSectionPath(state.value(QStringLiteral("sectionPath")).toStringList());
    resultQuery_ = state.value(QStringLiteral("resultQuery")).toString();
    resultScroll_ = state.value(QStringLiteral("resultScroll")).toInt();
    resultRow_ = state.value(QStringLiteral("resultRow"), -1).toInt();
    search_->setText(state.value(QStringLiteral("searchText")).toString());
    updateBreadcrumbs();
}
bool SettingsPage::eventFilter(QObject* watched, QEvent* event) {
    const bool categoryMetricsChanged =
        watched == categories_ &&
        (event->type() == QEvent::FontChange || event->type() == QEvent::DevicePixelRatioChange);
    const bool rasterizationChanged =
        watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
        static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() ==
            "notexQtTextRasterization";
    if (categoryMetricsChanged || rasterizationChanged)
        QTimer::singleShot(0, this, [this] {
            updateCategoryWidth();
            categories_->doItemsLayout();
            categories_->updateGeometry();
        });
    if ((event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest) &&
        (watched == breadcrumbs_ ||
         (breadcrumbRowLayout_ && watched == breadcrumbRowLayout_->parentWidget())))
        updateBreadcrumbLayout();
    const bool themeChanged = watched == qApp && event->type() == applicationThemeChangeEvent();
    if (themeChanged) {
        for (int row = 0; row < categories_->count(); ++row) {
            auto* item = categories_->item(row);
            item->setIcon(sharedThemeIcon(
                themeIconResource(item->data(kCategoryIconFileNameRole).toString())));
        }
    }
    if (themeChanged || (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
                         isSettingsAppearanceProperty(
                             static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName()))) {
        static_cast<SettingsCategoryList*>(categories_)->invalidateMetrics();
        for (auto* button : breadcrumbButtons_)
            static_cast<SettingsBreadcrumbButton*>(button)->invalidateMetrics();
        if (breadcrumbOverflow_)
            static_cast<SettingsBreadcrumbButton*>(breadcrumbOverflow_)->invalidateMetrics();
        updateCategoryWidth();
        for (auto* area : findChildren<QScrollArea*>())
            if (auto* cards = dynamic_cast<SettingsCardsScrollArea*>(area);
                cards && cards->isVisibleTo(this))
                cards->updateGutters();
        static_cast<SettingsSearchResults*>(results_)->refreshAppearance();
        updateBreadcrumbLayout();
        breadcrumbs_->update();
    }
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
        static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() ==
            "notexAnimationsEnabled")
        static_cast<SettingsSearchResults*>(results_)->refreshAppearance();
    if (themeChanged ||
        (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
         static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() ==
             appearanceColorSettingId(AppearanceColorRole::SettingsBackground).toUtf8()))
        refreshBackgroundColor();
    if (!isVisible() || event->type() != QEvent::KeyPress)
        return QWidget::eventFilter(watched, event);
    auto* widget = qobject_cast<QWidget*>(watched);
    bool settingsControl = widget && (widget == this || isAncestorOf(widget));
    if (widget && widget->window() == window())
        for (auto* ancestor = widget; ancestor; ancestor = ancestor->parentWidget())
            settingsControl |= ancestor->property("notexSettingsHeaderControl").toBool();
    if (settingsControl) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Escape) {
            if (QApplication::activePopupWidget())
                return false;
            if (const auto* hex = qobject_cast<const QLineEdit*>(widget);
                hex && hex->property("settingsInlineColorHex").toBool() && !hex->isReadOnly())
                return false;
            if (!search_->text().isEmpty())
                search_->clear();
            else
                emit backRequested();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
void SettingsPage::refreshBackgroundColor() {
    static_cast<SettingsSearchResults*>(results_)->refreshBackground();
    update();
}
void SettingsPage::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), appearanceColor(*qApp, AppearanceColorRole::SettingsBackground));
    painter.fillRect(QRect(categories_->mapTo(this, QPoint()), categories_->size()),
                     settingsAppearanceColor(QStringLiteral("Общие.navigationBackground")));
    painter.fillRect(QRect(rightStack_->mapTo(this, QPoint()), rightStack_->size()),
                     settingsAppearanceColor(QStringLiteral("Общие.contentBackground")));
}
void SettingsPage::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (property("settingsApplyingAppearance").toBool())
        return;
    if (event->type() == QEvent::ApplicationFontChange ||
        event->type() == QEvent::ApplicationPaletteChange)
        applySettingsAppearance(this);
    if (event->type() != QEvent::FontChange)
        return;
    QTimer::singleShot(0, this, [this] {
        if (!isVisible())
            return;
        applySettingsAppearance(this);
        if (categories_->currentItem())
            categories_->scrollToItem(categories_->currentItem());
    });
}
} // namespace notex::ui
