#include "ui/settings_controls.h"

#include "ui/application_palette.h"

#include "ui/animation_settings.h"
#include "ui/appearance_color_settings.h"
#include "ui/custom_color_palette.h"
#include "ui/logical_pixel_font.h"
#include "ui/logical_pixel_font_editor.h"
#include "ui/main_window.h"
#include "ui/rounded_surface_paint.h"
#include "ui/settings_appearance.h"
#include "ui/settings_changes.h"
#include "ui/settings_color_button.h"
#include "ui/settings_page.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QDynamicPropertyChangeEvent>
#include <QFile>
#include <QFormLayout>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QIcon>
#include <QIconEngine>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointer>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionFrame>
#include <QStyleOptionSpinBox>
#include <QStylePainter>
#include <QSvgRenderer>
#include <QTabWidget>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QtMath>
#include <cmath>
#include <memory>
#include <vector>

namespace notex::ui {

SettingsTextBlock::SettingsTextBlock(const QString& text, const QFont& font, const QWidget* device,
                                     qreal width, qreal dpr, bool measureHorizontal)
    : layout(text, font, device), lineWidth(width) {
    if (text.isEmpty())
        return;
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(option);
    layout.setCacheEnabled(true);
    layout.beginLayout();
    qreal lineBottom = 0;
    qreal rasterWidth = 0;
    int baseline = 0;
    for (auto line = layout.createLine(); line.isValid(); line = layout.createLine()) {
        line.setLineWidth(qMax(1.0, width));
        baseline = qRound((lineBottom + line.ascent()) * dpr);
        line.setPosition(QPointF(0, baseline / dpr - line.ascent()));
        lineBottom += line.height();
        rasterWidth = qMax(rasterWidth, line.naturalTextWidth());
    }
    layout.endLayout();

    const int margin = qCeil(font.pixelSize() * dpr);
    QImage mask(qCeil(rasterWidth * dpr) + 2 * margin, qCeil(lineBottom * dpr) + 2 * margin,
                QImage::Format_ARGB32_Premultiplied);
    mask.setDevicePixelRatio(dpr);
    mask.fill(Qt::transparent);
    QPainter painter(&mask);
    layout.draw(&painter, QPointF(margin / dpr, margin / dpr));
    painter.end();
    int first = mask.height(), last = -1, firstX = mask.width(), lastX = -1;
    for (int y = 0; y < mask.height(); ++y) {
        const auto* pixels = reinterpret_cast<const QRgb*>(mask.constScanLine(y));
        if (!measureHorizontal) {
            if (std::any_of(pixels, pixels + mask.width(),
                            [](QRgb px) { return qAlpha(px) > 0; })) {
                first = qMin(first, y);
                last = y;
            }
            continue;
        }
        for (int x = 0; x < mask.width(); ++x)
            if (qAlpha(pixels[x]) > 0) {
                first = qMin(first, y);
                last = y;
                firstX = qMin(firstX, x);
                lastX = qMax(lastX, x);
            }
    }
    if (last >= first) {
        top = first - margin;
        height = last + 1 - first;
        if (measureHorizontal) {
            left = firstX - margin;
            inkWidth = lastX + 1 - firstX;
        }
        lastBaseline = baseline - top;
        // Нижние выносы остаются видимыми, но не увеличивают оптическую высоту.
        mainHeight = baseline > top ? qMin(height, baseline - top) : height;
    }
}

qreal SettingsTextBlock::unwrappedWidth() const {
    if (layout.lineCount() > 1)
        return qInf();
    return layout.lineCount() ? layout.lineAt(0).naturalTextWidth() : 0.0;
}

QImage SettingsTextBlock::singleLineImage(const QColor& color, qreal dpr) const {
    if (inkWidth == 0 || height == 0 || layout.lineCount() != 1)
        return {};
    const int margin = qCeil(layout.font().pixelSize() * dpr);
    QImage image(qCeil(unwrappedWidth() * dpr) + 2 * margin,
                 qCeil(layout.lineAt(0).height() * dpr) + 2 * margin,
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setPen(color);
    layout.draw(&painter, QPointF(margin / dpr, margin / dpr));
    painter.end();
    auto cropped = image.copy(left + margin, top + margin, inkWidth, height);
    cropped.setDevicePixelRatio(dpr);
    return cropped;
}

QString settingsColorText(const QColor& color) {
    return color.name(color.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb).toUpper();
}

namespace {
constexpr int kColorSwatchSize = 14;

// Значок использует размеры запрошенного DPR и сохраняет цвет в любом состоянии кнопки.
class SettingsColorSwatch final : public QIconEngine {
  public:
    explicit SettingsColorSwatch(const QColor& color) : color_(color) {}
    QIconEngine* clone() const override { return new SettingsColorSwatch(color_); }

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode,
               QIcon::State state) override {
        painter->drawPixmap(rect.topLeft(), scaledPixmap(rect.size(), mode, state,
                                                         painter->device()->devicePixelRatioF()));
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override {
        return scaledPixmap(size, mode, state, 1);
    }

    QPixmap scaledPixmap(const QSize& size, QIcon::Mode, QIcon::State, qreal scale) override {
        if (size.isEmpty())
            return {};
        // Усредняем готовый значок один раз: у внешнего края нет двух
        // наложенных полупрозрачных контуров от заливки и рамки.
        constexpr int samples = 4;
        const QSize pixels = size * scale;
        const qreal rasterScale = scale * samples;
        QImage image(pixels * samples, QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(rasterScale);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        const QRectF bounds(QPointF(), QSizeF(pixels) / scale);
        const auto prefix = QStringLiteral("Кнопки.swatch");
        const qreal radius =
            qMin<qreal>(settingsAppearanceNumber(prefix + QStringLiteral("Radius")),
                        qMin(bounds.width(), bounds.height()) / 2);
        const int width = settingsAppearanceToggle(prefix + QStringLiteral("BorderEnabled"))
                              ? settingsAppearanceNumber(prefix + QStringLiteral("BorderWidth"))
                              : 0;
        if (width > 0) {
            const auto border = settingsAppearanceColor(prefix + QStringLiteral("Border"));
            painter.fillPath(roundedFillPath(painter, bounds, radius), softenedBorder(border));
            const auto inside = bounds.adjusted(width, width, -width, -width);
            if (!inside.isEmpty())
                painter.fillPath(roundedFillPath(painter, inside, qMax(0.0, radius - width)),
                                 color_);
        } else {
            painter.fillPath(roundedFillPath(painter, bounds, radius), color_);
        }
        painter.end();
        auto result = QPixmap::fromImage(
            image.scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        result.setDevicePixelRatio(scale);
        return result;
    }

  private:
    QColor softenedBorder(const QColor& border) const {
        if (border.saturationF() >= 0.12)
            return border;
        // Светлый образец сохраняет серую рамку. На тёмном уменьшаем
        // контраст, сохраняя оттенок выбранной рамки и её непрозрачность.
        const qreal lightness = 1 - color_.alphaF() * (1 - color_.lightnessF());
        const qreal amount = 0.55 * qBound(0.0, (0.65 - lightness) / 0.65, 1.0);
        const auto mix = [amount](qreal edge, qreal fill) { return edge + amount * (fill - edge); };
        return QColor::fromRgbF(mix(border.redF(), color_.redF()),
                                mix(border.greenF(), color_.greenF()),
                                mix(border.blueF(), color_.blueF()), border.alphaF());
    }
    const QColor color_;
};

// Маленький ограниченный кэш хранит только границы H, а не растры карточек.
// Растеризация и сканирование одного шрифта не повторяются на каждом кадре прокрутки.
QPair<int, int> capitalInkBounds(const QFont& font, qreal dpr) {
    struct Measurement {
        QFont font;
        qreal dpr;
        QPair<int, int> bounds;
    };
    static QList<Measurement> cache;
    for (const auto& item : cache)
        if (item.font == font && item.dpr == dpr)
            return item.bounds;
    const QFontMetricsF metrics(font);
    QImage capital(QSize(qCeil((metrics.horizontalAdvance(QStringLiteral("H")) + 4) * dpr),
                         qCeil((metrics.height() + 4) * dpr)),
                   QImage::Format_ARGB32_Premultiplied);
    capital.setDevicePixelRatio(dpr);
    capital.fill(Qt::transparent);
    QPainter reference(&capital);
    reference.setFont(font);
    reference.setPen(Qt::black);
    reference.drawText(QPointF(2, metrics.ascent() + 2), QStringLiteral("H"));
    reference.end();
    int first = capital.height(), last = -1;
    for (int y = 0; y < capital.height(); ++y) {
        const auto* pixels = reinterpret_cast<const QRgb*>(capital.constScanLine(y));
        if (std::any_of(pixels, pixels + capital.width(),
                        [](QRgb pixel) { return qAlpha(pixel); })) {
            first = qMin(first, y);
            last = y;
        }
    }
    if (cache.size() == 16)
        cache.removeFirst();
    cache.append({font, dpr, {first, last}});
    return {first, last};
}

void drawArrow(QPainter& painter, const QRectF& bounds, const QColor& color, bool up) {
    static const QIcon downIcon(QStringLiteral(":/icons/settings-down.svg"));
    static const QIcon upIcon(QStringLiteral(":/icons/settings-up.svg"));
    const auto& icon = up ? upIcon : downIcon;
    auto glyph = icon.pixmap(bounds.size().toSize(), painter.device()->devicePixelRatioF());
    if (glyph.isNull())
        return;
    {
        QPainter tint(&glyph);
        tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tint.fillRect(QRectF(QPointF(), glyph.deviceIndependentSize()), color);
    }
    painter.drawPixmap(bounds, glyph, QRectF(glyph.rect()));
}

void drawChoice(QPainter& painter, const QRectF& bounds, bool radio, bool checked, bool enabled,
                bool hovered) {
    const QString group = radio ? QStringLiteral("Выбор варианта") : QStringLiteral("Флажки");
    QColor fill = settingsAppearanceColor(
        group + (checked ? QStringLiteral(".checked") : QStringLiteral(".background")));
    if (!enabled)
        fill = settingsAppearanceColor(group + QStringLiteral(".disabled"));
    else if (hovered && !checked && settingsAppearanceHoverEnabled(group))
        fill = settingsAppearanceColor(group + QStringLiteral(".hover"));
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(fill);
    const int radius = settingsAppearanceNumber(group + QStringLiteral(".radius"));
    const auto* deviceWidget = dynamic_cast<const QWidget*>(painter.device());
    const auto origin =
        deviceWidget ? deviceWidget->mapTo(deviceWidget->window(), QPoint()) : QPoint();
    const auto indicator = bounds.adjusted(1, 1, -1, -1);
    const bool selectedRadio = radio && checked;
    int border = settingsAppearanceBorderWidth(group);
    if (selectedRadio) {
        border = settingsAppearanceToggle(group + QStringLiteral(".checkedBorderEnabled"))
                     ? settingsAppearanceNumber(group + QStringLiteral(".borderWidth"))
                     : 0;
        if (settingsAppearanceToggle(group + QStringLiteral(".checkedShadowEnabled")))
            paintRoundedShadow(painter, indicator, radius,
                               settingsAppearanceNumber(group + QStringLiteral(".shadowWidth")),
                               settingsAppearanceNumber(group + QStringLiteral(".shadowIntensity")),
                               settingsAppearanceColor(group + QStringLiteral(".shadowColor")),
                               origin);
    } else {
        drawSettingsAppearanceShadow(painter, indicator, radius, group);
    }
    if (radio)
        paintRoundedFill(painter, indicator, radius, fill, origin);
    else
        painter.drawRoundedRect(indicator, radius, radius);
    paintRoundedBorder(painter, indicator, radius, border,
                       settingsAppearanceColor(group + QStringLiteral(".border")), origin);
    if (!checked)
        return;
    painter.setPen(QPen(settingsAppearanceColor(group + QStringLiteral(".glyph")), 2, Qt::SolidLine,
                        Qt::RoundCap, Qt::RoundJoin));
    if (radio) {
        painter.setBrush(settingsAppearanceColor(group + QStringLiteral(".glyph")));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(bounds.adjusted(bounds.width() * .32, bounds.height() * .32,
                                            -bounds.width() * .32, -bounds.height() * .32));
    } else {
        painter.drawLine(bounds.topLeft() + QPointF(bounds.width() * .23, bounds.height() * .52),
                         bounds.topLeft() + QPointF(bounds.width() * .43, bounds.height() * .72));
        painter.drawLine(bounds.topLeft() + QPointF(bounds.width() * .43, bounds.height() * .72),
                         bounds.topLeft() + QPointF(bounds.width() * .78, bounds.height() * .30));
    }
}

int navigationNumber(const char* field) {
    return settingsAppearanceNumber(QStringLiteral("Результаты поиска.") + QLatin1String(field));
}
QColor navigationColor(const char* field) {
    return settingsAppearanceColor(QStringLiteral("Результаты поиска.") + QLatin1String(field));
}
int navigationBorder() {
    return settingsAppearanceBorderWidth(QStringLiteral("Результаты поиска"));
}
int navigationShadowExtent() {
    return settingsAppearanceToggle(QStringLiteral("Результаты поиска.shadowEnabled"))
               ? navigationNumber("shadowWidth")
               : 0;
}
int headingNumber(const char* field) {
    return settingsAppearanceNumber(QStringLiteral("Заголовки карточек.") + QLatin1String(field));
}
int headingHorizontalInset() { return qMax(0, headingNumber("paddingX") - navigationBorder()); }

constexpr int kCardHorizontalPadding = 24;
constexpr int kCardHighlightGap = 6;

QRect cardFramePixels(const QWidget& widget) {
    const auto origin = widget.mapTo(widget.window(), QPoint());
    const int shadow = navigationShadowExtent();
    const qreal dpr = widget.devicePixelRatioF();
    const QPoint first(qRound((origin.x() + shadow) * dpr), qRound((origin.y() + shadow) * dpr));
    const QPoint end(qRound((origin.x() + widget.width() - shadow) * dpr),
                     qRound((origin.y() + widget.height() - shadow) * dpr));
    return QRect(first, QSize(end.x() - first.x(), end.y() - first.y()));
}
QRect cardInnerPixels(const QWidget& widget) {
    const int border = qRound(navigationBorder() * widget.devicePixelRatioF());
    return cardFramePixels(widget).adjusted(border, border, -border, -border);
}

struct SettingsRowBand {
    int top;
    int height;
    int bottom() const { return top + height; }
};

int settingsRowSeparatorPixels(qreal dpr);
int choicePadding(const QString& group, const char* axis);

class SettingsRowCardGroup final : public QFrame {
  public:
    using QFrame::QFrame;

    QRect framePixels() const;
    SettingsRowBand contentBand(const SettingsCard* target) const;
    void refreshMargins();

  protected:
    void paintEvent(QPaintEvent*) override;

  private:
    QList<SettingsCard*> orderedRows() const;
};

// Название и подсказка делят одну оптическую ось с шевроном.
class SettingsHeadingButton final : public QPushButton {
  public:
    SettingsHeadingButton(const QString& text, SettingsCard* parent, SettingsRowCardGroup* group)
        : QPushButton(text, parent), row_(parent), group_(group) {
        auto policy = sizePolicy();
        policy.setHeightForWidth(true);
        policy.setHorizontalPolicy(QSizePolicy::Preferred);
        policy.setVerticalPolicy(QSizePolicy::Preferred);
        setSizePolicy(policy);
    }

    void setControl(QWidget* control, bool fillHeight) {
        control_ = control;
        fillControlHeight_ = fillHeight;
        control_->setAccessibleName(text());
        setFocusProxy(control_);
        refreshLayout();
    }
    void refreshLayout() {
        // До первого resizeEvent ширина условна. Расчёт с ней только вытесняет
        // из кеша разметку текста для фактической ширины строки.
        if (!testAttribute(Qt::WA_PendingResizeEvent))
            positionControl();
        updateGeometry();
        update();
    }
    int heightForWidth(int width) const override {
        const auto& blocks = textBlocks(width);
        const qreal dpr = devicePixelRatioF();
        if (hasPixelPadding()) {
            const int height = bandHeight(width);
            if (group_)
                return qCeil((height + settingsRowSeparatorPixels(dpr)) / dpr);
            // Округление каждого края рамки может занять дополнительный физический пиксель.
            const int border = navigationBorder();
            return qCeil((height + 2 * qRound(border * dpr)) / dpr) - 2 * border;
        }
        const int padding = qMax(qRound(headingNumber("paddingY") * dpr), blocks.bottomOverhang());
        const int textHeight = blocks.mainHeight() + 2 * padding;
        const qreal controlHeight =
            control_ ? control_->sizeHint().height() : headingNumber("arrowSize") + arrowStroke();
        return qMax(navigationNumber("minimumHeight"),
                    qCeil(qMax(textHeight, qCeil(controlHeight * dpr)) / dpr));
    }
    void alignContentToPixels() {
        pixelAligned_ = true;
        blocks_.reset();
    }
    bool hasPixelPadding() const { return group_ || pixelAligned_; }
    QRect innerPixels() const { return group_ ? cardInnerPixels(*group_) : cardInnerPixels(*row_); }
    SettingsRowBand contentBand() const {
        return group_ ? group_->contentBand(row_)
                      : SettingsRowBand{innerPixels().top(), bandHeight(width())};
    }
    int bandHeight(int width) const {
        const qreal dpr = devicePixelRatioF();
        const auto& blocks = textBlocks(width);
        const int verticalPadding = blocks.description.height > 0 ? 22 : 28;
        // Нижние выносы могут заходить в поле, но должны целиком помещаться в строке.
        const int textHeight =
            blocks.alignedHeight() + 2 * qMax(verticalPadding, blocks.bottomOverhang());
        const int controlHeight = !control_
                                      ? 0
                                      : qCeil((fillControlHeight_ ? control_->sizeHint().height()
                                                                  : control_->minimumHeight()) *
                                              dpr);
        return qMax(qRound(navigationNumber("minimumHeight") * dpr),
                    qMax(textHeight, controlHeight));
    }
    QRectF alignedTrack(const SettingsSwitch& toggle, const QRectF& track) const {
        const qreal dpr = devicePixelRatioF();
        const auto band = contentBand();
        const auto origin = toggle.mapTo(window(), QPoint());
        const int width = qRound(track.width() * dpr);
        const int height = qRound(track.height() * dpr);
        const int right = innerPixels().right() + 1 - kCardHorizontalPadding;
        const int top = band.top + qRound((band.height - height) / 2.0);
        return QRectF((right - width) / dpr - origin.x(), top / dpr - origin.y(), width / dpr,
                      height / dpr);
    }
    // Высоту раскладка запрашивает через heightForWidth при известной ширине.
    QSize sizeHint() const override { return {200, navigationNumber("minimumHeight")}; }
    QSize minimumSizeHint() const override {
        return {qCeil(horizontalInset() + trailingReserve()) + 1, 0};
    }

  protected:
    void resizeEvent(QResizeEvent* event) override {
        QPushButton::resizeEvent(event);
        positionControl();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const auto origin = mapTo(window(), QPoint());
        const auto& blocks = textBlocks(width());
        const qreal dpr = devicePixelRatioF();
        const int top = qRound(origin.y() * dpr);
        const int bottom = qRound((origin.y() + height()) * dpr);
        const auto band = hasPixelPadding() ? contentBand() : SettingsRowBand{top, bottom - top};
        const int inkHeight = hasPixelPadding() ? blocks.alignedHeight() : blocks.mainHeight();
        const int textTop = band.top + qRound((band.height - inkHeight) / 2.0);
        const int textLeft = hasPixelPadding() ? innerPixels().left() + kCardHorizontalPadding : 0;
        const auto textX = [&](const SettingsTextBlock& block, int inset) {
            const int x = hasPixelPadding()
                              ? textLeft + qRound(inset * dpr) - block.left
                              : qRound((origin.x() + horizontalInset() + inset) * dpr);
            return x / dpr - origin.x();
        };
        const auto& title = blocks.title;
        painter.setPen(settingsAppearanceColor(
            isEnabled() ? QStringLiteral("Заголовки карточек.text")
                        : QStringLiteral("Заголовки карточек.disabledText")));
        title.layout.draw(&painter,
                          QPointF(textX(title, 0), (textTop - title.top) / dpr - origin.y()));
        if (blocks.description.height > 0) {
            painter.setPen(settingsAppearanceColor(QStringLiteral("Карточки.descriptionText")));
            blocks.description.layout.draw(
                &painter,
                QPointF(textX(blocks.description, descriptionInset()),
                        (textTop + blocks.descriptionOffset() - blocks.description.top) / dpr -
                            origin.y()));
        }
        if (control_)
            return;
        const int arrowSize = headingNumber("arrowSize");
        const qreal arrowHalfWidth =
            (isCheckable() ? arrowSize : arrowSize / 2.0) / 2 + arrowStroke() / 2;
        const qreal arrowX = hasPixelPadding()
                                 ? (innerPixels().right() + 1 - kCardHorizontalPadding) / dpr -
                                       origin.x() - arrowHalfWidth
                                 : width() - arrowInset() - arrowWidth() / 2.0;
        QPointF arrow(arrowX, (band.top + band.height / 2.0) / dpr - origin.y());
        if (isCheckable()) {
            painter.translate(arrow);
            painter.rotate(isChecked() ? -90 : 90);
            arrow = {};
        }
        drawSettingsChevron(
            painter, arrow, arrowSize,
            QPen(settingsAppearanceColor(QStringLiteral("Заголовки карточек.arrow")), arrowStroke(),
                 Qt::SolidLine, Qt::RoundCap));
    }

  private:
    void positionControl() {
        if (!control_)
            return;
        const auto size = control_->sizeHint();
        const int controlHeight = fillControlHeight_ ? height() : qMin(size.height(), height());
        const int x = width() - controlInset() - size.width();
        if (hasPixelPadding() && !fillControlHeight_) {
            control_->setGeometry(centeredControlRect(x, size.width(), controlHeight));
        } else {
            control_->setGeometry(x, qRound((height() - controlHeight) / 2.0), size.width(),
                                  controlHeight);
        }
    }
    QRect centeredControlRect(int x, int width, int height) const {
        const auto band = contentBand();
        const qreal dpr = devicePixelRatioF();
        const int originY = mapTo(window(), QPoint()).y();
        const auto offset = [=](int top, int extent) {
            return qAbs(qRound((originY + top) * dpr) + qRound((originY + top + extent) * dpr) -
                        band.top - band.bottom());
        };
        const auto centeredTop = [=](int extent) {
            const qreal top = (band.top + band.bottom()) / (2 * dpr) - originY - extent / 2.0;
            const int upper = qFloor(top);
            const int lower = qCeil(top);
            return offset(upper, extent) < offset(lower, extent) ? upper : lower;
        };
        int top = centeredTop(height);
        // Когда целочисленная геометрия Qt не даёт нужного центра, меняем высоту на один
        // логический пиксель, если это улучшает симметрию видимой рамки.
        if (offset(top, height) > 1 && height > qMax(1, control_->minimumHeight())) {
            const int shorterTop = centeredTop(height - 1);
            if (offset(shorterTop, height - 1) < offset(top, height)) {
                top = shorterTop;
                --height;
            }
        }
        return QRect(x, top, width, height);
    }
    int controlInset() const {
        if (hasPixelPadding())
            return fillControlHeight_
                       ? qMax(0, horizontalInset() -
                                     choicePadding(QStringLiteral("Свитчи"), "paddingX"))
                       : horizontalInset();
        // У переключателя есть своё поле между границей виджета и дорожкой.
        return fillControlHeight_ ? settingsAppearanceNumber(QStringLiteral("Карточки.paddingX"))
                                  : horizontalInset();
    }
    static qreal arrowStroke() { return headingNumber("arrowStroke") / 10.0; }
    static qreal arrowWidth() { return headingNumber("arrowSize") / 2.0 + arrowStroke(); }
    static int arrowInset() { return qMax(0, navigationNumber("arrowInset") - navigationBorder()); }
    qreal trailingReserve() const {
        if (control_)
            return qMax(arrowInset(), controlInset()) + control_->sizeHint().width() + 6;
        return (hasPixelPadding() ? horizontalInset() : arrowInset()) +
               (isCheckable() && hasPixelPadding() ? headingNumber("arrowSize") + arrowStroke()
                                                   : arrowWidth()) +
               6;
    }
    int horizontalInset() const {
        return hasPixelPadding() ? qRound(kCardHorizontalPadding / devicePixelRatioF())
                                 : headingHorizontalInset();
    }
    static int descriptionInset() {
        return settingsAppearanceNumber(QStringLiteral("Карточки.descriptionInset"));
    }

    struct Blocks {
        Blocks(const SettingsHeadingButton& button, const QFont& font, int width, int inset,
               int gap, qreal dpr)
            : title(button.text(), button.font(), &button, width, dpr, button.hasPixelPadding()),
              description(button.accessibleDescription(), font, &button, width - inset, dpr,
                          button.hasPixelPadding()),
              gap(gap) {}
        SettingsTextBlock title;
        SettingsTextBlock description;
        int gap;
        int descriptionOffset() const {
            // Нижние выносы меняют край рисунка слова, но не базовую линию.
            // Отсчитываем интервал от неё и оставляем место выносам при малом зазоре.
            return title.height ? qMax(title.height, title.lastBaseline + gap) : 0;
        }
        int mainHeight() const {
            return description.height ? descriptionOffset() + description.mainHeight
                                      : title.mainHeight;
        }
        int bottomOverhang() const {
            const auto& last = description.height ? description : title;
            return last.height - last.mainHeight;
        }
        int alignedHeight() const {
            // Закругление буквы может выступать на один пиксель ниже основной высоты.
            return mainHeight() + (description.height == 0 && bottomOverhang() == 1 ? 1 : 0);
        }
    };
    const Blocks& textBlocks(int width) const {
        const qreal dpr = devicePixelRatioF();
        const int space = qMax(1, qFloor(width - horizontalInset() - trailingReserve()));
        const int inset = descriptionInset();
        const int gap =
            qRound(settingsAppearanceNumber(QStringLiteral("Карточки.descriptionGap")) * dpr);
        const auto descriptionFont = toLogicalPixelFont(
            settingsAppearanceValue(*qApp, QStringLiteral("Карточки.descriptionFont"))
                .value<QFont>());
        if (!blocks_ || blocks_->gap != gap || blocks_->title.layout.text() != text() ||
            blocks_->title.layout.font() != font() ||
            blocks_->description.layout.text() != accessibleDescription() ||
            blocks_->description.layout.font() != descriptionFont || measuredDpr_ != dpr ||
            (blocks_->title.lineWidth != space && blocks_->title.unwrappedWidth() > space) ||
            (blocks_->description.lineWidth != space - inset &&
             blocks_->description.unwrappedWidth() > space - inset)) {
            blocks_ = std::make_unique<Blocks>(*this, descriptionFont, space, inset, gap, dpr);
            measuredDpr_ = dpr;
        }
        return *blocks_;
    }
    mutable std::unique_ptr<Blocks> blocks_;
    mutable qreal measuredDpr_ = 0;
    QWidget* control_ = nullptr;
    bool fillControlHeight_ = false;
    bool pixelAligned_ = false;
    SettingsCard* const row_;
    SettingsRowCardGroup* const group_;
};

class SettingsObserver;
// Фильтр QApplication получает каждое событие каждого виджета. Одного фильтра
// достаточно для всех полей; число открытых подразделов не умножает обработку мыши и paint.
class SettingsObserverHub final : public QObject {
  public:
    explicit SettingsObserverHub(QObject* parent) : QObject(parent) {
        qApp->installEventFilter(this);
    }
    QList<QPointer<SettingsObserver>> observers;

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};

SettingsObserverHub* settingsObserverHub(bool create = true) {
    static QPointer<SettingsObserverHub> hub;
    if (!hub && create)
        hub = new SettingsObserverHub(qApp);
    return hub;
}

class SettingsObserver final : public QObject {
  public:
    explicit SettingsObserver(QWidget* owner)
        : QObject(owner), owner_(owner),
          coalesced_(owner->property("settingsCoalesceRefresh").toBool()) {
        setObjectName(QStringLiteral("settingsValueObserver"));
        settingsObserverHub()->observers.append(this);
        owner->installEventFilter(this);
        if (auto* window = qobject_cast<MainWindow*>(owner->window())) {
            connect(window, &MainWindow::windowSettingsChanged, this, [this] { requestRefresh(); });
        }
    }
    ~SettingsObserver() override {
        if (auto* hub = settingsObserverHub(false))
            hub->observers.removeAll(this);
    }
    std::vector<std::function<void()>> refreshers;
    void requestRefresh() {
        // При следующем Show значения читаются заново из их единственного источника.
        if (refreshing_ || !owner_->isVisible())
            return;
        if (!coalesced_) {
            refreshNow();
            return;
        }
        if (pending_)
            return;
        pending_ = true;
        QTimer::singleShot(0, this, [this] {
            pending_ = false;
            if (owner_->isVisible())
                refreshNow();
        });
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == owner_ && event->type() == QEvent::Show) {
            refreshNow();
            return false;
        }
        if (watched == owner_ && coalesced_ &&
            (event->type() == QEvent::ApplicationFontChange ||
             event->type() == QEvent::ApplicationPaletteChange)) {
            requestRefresh();
        }
        return false;
    }

  private:
    void refreshNow() {
        if (refreshing_)
            return;
        refreshing_ = true;
        for (const auto& refresh : refreshers)
            refresh();
        refreshing_ = false;
    }
    QWidget* owner_;
    bool refreshing_ = false;
    bool coalesced_ = false;
    bool pending_ = false;
};

bool SettingsObserverHub::eventFilter(QObject* watched, QEvent* event) {
    if (watched == qApp && (event->type() == QEvent::DynamicPropertyChange ||
                            event->type() == applicationThemeChangeEvent())) {
        const auto current = observers;
        for (const auto& observer : current)
            if (observer)
                observer->requestRefresh();
    }
    return false;
}

// Поле HSV рисует выбранный оттенок, белый и чёрный без платформенного диалога.
class ColorField final : public QWidget {
  public:
    explicit ColorField(QWidget* parent) : QWidget(parent) {
        setSettingsTextRole(this, QStringLiteral("Цветовое поле"));
        setMinimumHeight(settingsAppearanceNumber(QStringLiteral("Цветовое поле.minimumHeight")));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        setAccessibleName(tr("Насыщенность и яркость цвета"));
    }
    QColor color = Qt::black;
    std::function<void(const QColor&)> changed;

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const QRectF area = QRectF(rect()).adjusted(1, 1, -1, -1);
        painter.fillRect(area, QColor::fromHsvF(qMax(0.0, color.hsvHueF()), 1, 1));
        QLinearGradient saturation(area.topLeft(), area.topRight());
        saturation.setColorAt(0, Qt::white);
        saturation.setColorAt(1, Qt::transparent);
        painter.fillRect(area, saturation);
        QLinearGradient value(area.topLeft(), area.bottomLeft());
        value.setColorAt(0, Qt::transparent);
        value.setColorAt(1, Qt::black);
        painter.fillRect(area, value);
        painter.setRenderHint(QPainter::Antialiasing);
        const QPointF point(area.left() + color.hsvSaturationF() * area.width(),
                            area.top() + (1 - color.valueF()) * area.height());
        painter.setPen(QPen(settingsAppearanceColor(QStringLiteral("Цветовое поле.marker")), 2));
        const qreal marker =
            settingsAppearanceNumber(QStringLiteral("Цветовое поле.markerSize")) / 2.0;
        painter.drawEllipse(point, marker, marker);
        if (settingsAppearanceToggle(QStringLiteral("Цветовое поле.borderEnabled"))) {
            painter.setPen(
                QPen(settingsAppearanceColor(QStringLiteral("Цветовое поле.border")), 1));
            painter.drawRect(area);
        }
    }
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton)
            select(event->position());
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        if (event->buttons().testFlag(Qt::LeftButton))
            select(event->position());
    }
    void select(const QPointF& point) {
        const qreal saturation = qBound(0.0, (point.x() - 1) / qMax(1, width() - 2), 1.0);
        const qreal value = qBound(0.0, 1 - (point.y() - 1) / qMax(1, height() - 2), 1.0);
        changed(QColor::fromHsvF(qMax(0.0, color.hsvHueF()), saturation, value, color.alphaF()));
    }
};

SettingsPage* settingsHost(QWidget& anchor) {
    for (QWidget* parent = &anchor; parent; parent = parent->parentWidget()) {
        if (auto* page = qobject_cast<SettingsPage*>(parent))
            return page;
    }
    auto* window = anchor.window();
    if (auto* owner = qobject_cast<MainWindow*>(window))
        return owner->settingsPage();
    return window->findChild<SettingsPage*>();
}

void embedStandalone(QWidget* anchor, QWidget* editor) {
    // Используется компонентными тестами и встраиваемыми страницами без MainWindow.
    QWidget* host = anchor;
    while (host->parentWidget() && !host->layout())
        host = host->parentWidget();
    if (!host->layout())
        new QVBoxLayout(host);
    editor->setParent(host);
    host->layout()->addWidget(editor);
    editor->show();
}

} // namespace

void setSettingsColorButton(QPushButton* button, const QColor& color) {
    if (button->property("notexSelectedColor").value<QColor>() == color && !button->icon().isNull())
        return;
    button->setProperty("notexSelectedColor", color);
    button->setIcon(QIcon(new SettingsColorSwatch(color)));
    button->setText(color.name(QColor::HexRgb).toUpper());
    if (auto* picker = dynamic_cast<SettingsColorButton*>(button)) {
        picker->refreshAppearance();
        picker->refreshColor();
    } else {
        button->setIconSize(QSize(kColorSwatchSize, kColorSwatchSize));
    }
}

void drawSettingsChevron(QPainter& painter, const QPointF& center, int size, const QPen& pen) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(pen);
    const qreal half = size / 2.0;
    painter.drawLine(center + QPointF(-half / 2, -half), center + QPointF(half / 2, 0));
    painter.drawLine(center + QPointF(half / 2, 0), center + QPointF(-half / 2, half));
    painter.restore();
}

void paintSettingsRowHighlight(QPainter& painter, const QRectF& row, int top, int bottom,
                               int border, const QColor& color, const QPoint& origin) {
    const qreal dpr = painter.device()->devicePixelRatioF();
    const int x = qMax(navigationNumber("highlightInsetX"), border);
    const int y = qRound(navigationNumber("highlightInsetY") * dpr);
    const QRectF bounds(row.left() + x, (top + y) / dpr - origin.y(), row.width() - 2 * x,
                        (bottom - top - 2 * y) / dpr);
    paintRoundedFill(painter, bounds, navigationNumber("highlightRadius"), color, origin);
}

void paintSettingsWidgetBorder(QPainter& painter, const QWidget& widget) {
    const QString group = widget.property("settingsSurfaceRole").toString();
    if (group.isEmpty() ||
        (widget.parentWidget() && (qobject_cast<QAbstractSpinBox*>(widget.parentWidget()) ||
                                   qobject_cast<QLineEdit*>(widget.parentWidget()))))
        return;
    if (qobject_cast<const QAbstractItemView*>(&widget) &&
        group != QStringLiteral("Раскрытые списки"))
        return;
    int width = settingsAppearanceBorderWidth(group);
    QColor color = settingsAppearanceColor(group + QStringLiteral(".border"));
    if (group == QStringLiteral("Палитра") && widget.property("settingsPaletteIndex").isValid()) {
        const auto* button = qobject_cast<const QAbstractButton*>(&widget);
        if (button && button->isChecked() && width > 0) {
            width = settingsAppearanceNumber(QStringLiteral("Палитра.selectedWidth"));
            color = settingsAppearanceColor(QStringLiteral("Палитра.selected"));
        }
    }
    if (applicationTheme() == ApplicationTheme::Dark && widget.hasFocus() && widget.isEnabled()) {
        width = qMax(1, width);
        color = darkPalette::accent;
    }
    paintRoundedBorder(painter, QRectF(widget.rect()),
                       settingsAppearanceNumber(group + QStringLiteral(".radius")), width, color,
                       widget.mapTo(widget.window(), QPoint()));
}

void SettingsTabBar::paintEvent(QPaintEvent* event) {
    QTabBar::paintEvent(event);
    if (property("settingsSurfaceRole").toString() != QStringLiteral("Внутренние вкладки"))
        return;
    QPainter painter(this);
    for (int index = 0; index < count(); ++index) {
        const auto area = QRectF(tabRect(index));
        paintRoundedBorder(painter, area,
                           settingsAppearanceNumber(QStringLiteral("Внутренние вкладки.radius")),
                           settingsAppearanceBorderWidth(QStringLiteral("Внутренние вкладки")),
                           settingsAppearanceColor(QStringLiteral("Внутренние вкладки.border")),
                           mapTo(window(), QPoint()));
        if (index == currentIndex()) {
            const int width =
                settingsAppearanceNumber(QStringLiteral("Внутренние вкладки.indicatorWidth"));
            painter.fillRect(
                area.adjusted(0, area.height() - width, 0, 0),
                settingsAppearanceColor(QStringLiteral("Внутренние вкладки.indicator")));
        }
    }
}

void drawSettingsChoice(QPainter& painter, const QRectF& bounds, bool radio, bool checked,
                        bool enabled, bool hovered) {
    drawChoice(painter, bounds, radio, checked, enabled, hovered);
}

void animateSettingsTransition(QWidget* widget, AnimationRole role) {
    const int duration = animationDuration(*qApp, role);
    if (duration <= 0 || !widget->isVisible()) {
        if (qobject_cast<QGraphicsOpacityEffect*>(widget->graphicsEffect()))
            widget->setGraphicsEffect(nullptr);
        return;
    }
    auto* effect = qobject_cast<QGraphicsOpacityEffect*>(widget->graphicsEffect());
    if (!effect) {
        effect = new QGraphicsOpacityEffect(widget);
        widget->setGraphicsEffect(effect);
    }
    auto* animation = effect->findChild<QPropertyAnimation*>();
    if (!animation) {
        animation = new QPropertyAnimation(effect, "opacity", effect);
        QObject::connect(animation, &QPropertyAnimation::finished, widget,
                         [widget] { widget->setGraphicsEffect(nullptr); });
    }
    animation->stop();
    animation->setStartValue(0.25);
    animation->setEndValue(1.0);
    animation->setDuration(duration);
    animation->setEasingCurve(animationSettings(*qApp, role).easing);
    animation->start();
}

SettingsCardHoverAnimation::SettingsCardHoverAnimation(QObject* parent)
    : QVariantAnimation(parent) {
    setObjectName(QStringLiteral("settingsCardHoverAnimation"));
    setStartValue(0.0);
    setEndValue(0.0);
}

void SettingsCardHoverAnimation::setHovered(bool hovered, bool animate) {
    const qreal progress = currentValue().toReal();
    const qreal target = hovered ? 1.0 : 0.0;
    stop();
    if (progress == target)
        return;
    setCurrentTime(0);
    setStartValue(progress);
    setEndValue(target);
    if (animate)
        configureAnimation(*this, AnimationRole::SettingsCardHover, qAbs(target - progress));
    else
        setDuration(0);
    start();
}

QColor SettingsCardHoverAnimation::background(const QString& group) const {
    const QColor normal = settingsAppearanceColor(group + QStringLiteral(".background"));
    const qreal progress = currentValue().toReal();
    if (progress <= 0.0 || !settingsAppearanceHoverEnabled(group))
        return normal;
    const QColor hovered = settingsAppearanceColor(group + QStringLiteral(".hover"));
    if (progress >= 1.0)
        return hovered;
    // Смешиваем с учётом альфы, чтобы прозрачная подложка не затемняла цвет.
    const qreal from = (1.0 - progress) * normal.alphaF();
    const qreal to = progress * hovered.alphaF();
    const qreal alpha = from + to;
    if (alpha == 0.0)
        return Qt::transparent;
    return QColor::fromRgbF((from * normal.redF() + to * hovered.redF()) / alpha,
                            (from * normal.greenF() + to * hovered.greenF()) / alpha,
                            (from * normal.blueF() + to * hovered.blueF()) / alpha, alpha);
}

void SettingsPageSurface::setContentBackground(const QColor& color) {
    setAutoFillBackground(false);
    setAttribute(Qt::WA_OpaquePaintEvent, color.isValid());
    if (background_ != color) {
        background_ = color;
        update();
    }
}

bool SettingsPageSurface::event(QEvent* event) {
    const bool handled = QWidget::event(event);
    if (event->type() == QEvent::StyleChange || event->type() == QEvent::Polish)
        setAttribute(Qt::WA_OpaquePaintEvent, background_.isValid());
    return handled;
}

void SettingsPageSurface::paintEvent(QPaintEvent* event) {
    if (background_.isValid()) {
        QPainter painter(this);
        painter.fillRect(event->rect(), background_);
    }
}

SettingsComboBox::SettingsComboBox(QWidget* parent) : QComboBox(parent) {
    // Layout получает новый минимум без отложенного adjustSize(), который
    // уменьшает уже показанное поле и сдвигает открытое меню.
    const auto changed = [this] {
        textWidth_ = -1;
        updateGeometry();
    };
    connect(this, &QComboBox::currentTextChanged, this, changed);
    connect(model(), &QAbstractItemModel::rowsInserted, this, changed);
    connect(model(), &QAbstractItemModel::rowsRemoved, this, changed);
    connect(model(), &QAbstractItemModel::dataChanged, this, changed);
    connect(model(), &QAbstractItemModel::modelReset, this, changed);
}

QSize SettingsComboBox::sizeHint() const {
    auto size = QComboBox::sizeHint();
    // В форме печати ширину задают колонки, от списка нужна только высота.
    if (sizePolicy().horizontalPolicy() == QSizePolicy::Ignored)
        return size;
    QStyleOptionComboBox option;
    initStyleOption(&option);
    option.rect = QRect(QPoint(), size);
    const auto field =
        style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, this);
    if (textWidth_ < 0 || measuredFont_ != font() || iconWidth_ != iconSize().width()) {
        measuredFont_ = font();
        iconWidth_ = iconSize().width();
        const QFontMetrics metrics(measuredFont_);
        const auto width = [&metrics](const QString& text) {
            return qMax(metrics.horizontalAdvance(text), metrics.boundingRect(text).width());
        };
        textWidth_ = width(currentText());
        for (int row = 0; row < count(); ++row)
            textWidth_ = qMax(textWidth_,
                              width(itemText(row)) + (itemIcon(row).isNull() ? 0 : iconWidth_ + 4));
    }
    size.setWidth(qMax(size.width(), textWidth_ + size.width() - field.width() + 4));
    return size;
}

QSize SettingsComboBox::minimumSizeHint() const { return sizeHint(); }

void SettingsComboBox::paintEvent(QPaintEvent*) {
    QStyleOptionComboBox option;
    initStyleOption(&option);
    if (!settingsAppearanceHoverEnabled(QStringLiteral("Выпадающие списки")))
        option.state &= ~QStyle::State_MouseOver;
    QStylePainter painter(this);
    option.subControls &= ~QStyle::SC_ComboBoxArrow;
    painter.drawComplexControl(QStyle::CC_ComboBox, option);
    painter.drawControl(QStyle::CE_ComboBoxLabel, option);
    const int size = settingsAppearanceNumber(QStringLiteral("Выпадающие списки.arrowSize"));
    const QRectF arrow(width() - size - 6, (height() - size) / 2.0, size, size);
    drawArrow(painter, arrow,
              settingsAppearanceColor(isEnabled()
                                          ? QStringLiteral("Выпадающие списки.glyph")
                                          : QStringLiteral("Выпадающие списки.disabledText")),
              option.state.testFlag(QStyle::State_On));
    paintSettingsWidgetBorder(painter, *this);
}

void SettingsComboBox::wheelEvent(QWheelEvent* event) { event->ignore(); }
void SettingsSpinBox::wheelEvent(QWheelEvent* event) { event->ignore(); }
void SettingsDoubleSpinBox::wheelEvent(QWheelEvent* event) { event->ignore(); }

void keepFocusOffSettingsFields(QWidget* page) {
    const auto* focused = QApplication::focusWidget();
    if (page && focused && page->isAncestorOf(focused))
        page->setFocus(Qt::OtherFocusReason);
}

SettingsTabWidget::SettingsTabWidget(QWidget* parent) : QTabWidget(parent) {
    setTabBar(new SettingsTabBar(this));
    connect(this, &QTabWidget::currentChanged, this,
            [this](int index) { keepFocusOffSettingsFields(widget(index)); });
}

namespace {
void configureNumberField(QAbstractSpinBox& field) {
    field.setButtonSymbols(QAbstractSpinBox::NoButtons);
    field.setAlignment(Qt::AlignRight);
}

QSize numberFieldSize(QSize natural) {
    // При крупном шрифте или длинном суффиксе поле может быть шире 80 px.
    natural.setWidth(qMax(80, natural.width()));
    return natural;
}

void paintSpin(QAbstractSpinBox* widget, QStyleOptionSpinBox option) {
    if (!settingsAppearanceHoverEnabled(QStringLiteral("Поля")))
        option.state &= ~QStyle::State_MouseOver;
    QStylePainter painter(widget);
    option.subControls &= ~(QStyle::SC_SpinBoxUp | QStyle::SC_SpinBoxDown);
    painter.drawComplexControl(QStyle::CC_SpinBox, option);
    paintSettingsWidgetBorder(painter, *widget);
}
} // namespace
SettingsSpinBox::SettingsSpinBox(QWidget* parent) : QSpinBox(parent) {
    configureNumberField(*this);
}
QSize SettingsSpinBox::sizeHint() const { return numberFieldSize(QSpinBox::sizeHint()); }
void SettingsSpinBox::paintEvent(QPaintEvent*) {
    QStyleOptionSpinBox option;
    initStyleOption(&option);
    paintSpin(this, option);
}
SettingsDoubleSpinBox::SettingsDoubleSpinBox(QWidget* parent) : QDoubleSpinBox(parent) {
    configureNumberField(*this);
}
QSize SettingsDoubleSpinBox::sizeHint() const {
    return numberFieldSize(QDoubleSpinBox::sizeHint());
}
void SettingsDoubleSpinBox::paintEvent(QPaintEvent*) {
    QStyleOptionSpinBox option;
    initStyleOption(&option);
    paintSpin(this, option);
}
void SettingsLineEdit::paintEvent(QPaintEvent* event) {
    QLineEdit::paintEvent(event);
    {
        QPainter painter(this);
        paintSettingsWidgetBorder(painter, *this);
    }
    if (!text().isEmpty() || placeholderText().isEmpty())
        return;
    QStyleOptionFrame option;
    initStyleOption(&option);
    QRect area = style()->subElementRect(QStyle::SE_LineEditContents, &option, this);
    const auto margins = textMargins();
    area.adjust(margins.left() + 2, margins.top(), -margins.right() - 2, -margins.bottom());
    if (isClearButtonEnabled())
        area.adjust(0, 0, -20, 0);
    QPainter painter(this);
    const bool search = objectName() == QStringLiteral("settingsSearchEdit") ||
                        property("settingsTextRole").toString() == QStringLiteral("Поиск");
    painter.setFont(settingsAppearanceFont(search ? QStringLiteral("Подсказка поиска")
                                                  : QStringLiteral("Подсказки полей")));
    painter.setPen(settingsAppearanceColor(search ? QStringLiteral("Поиск.placeholder")
                                                  : QStringLiteral("Поля.placeholder")));
    painter.setClipRect(area);
    const QString visible =
        QFontMetrics(painter.font()).elidedText(placeholderText(), Qt::ElideRight, area.width());
    painter.drawText(area, Qt::AlignVCenter | Qt::AlignLeft, visible);
}

namespace {
// Минимальная высота меняется во время layout при сужении поля. Повторный
// проход после resize устраняет старые координаты соседних строк у Qt.
void resizeWrappedChoice(QWidget* widget) {
    const int desired = widget->heightForWidth(widget->width());
    if (widget->minimumHeight() == desired)
        return;
    widget->setMinimumHeight(desired);
    if (auto* container = widget->parentWidget())
        QTimer::singleShot(0, container, [container] {
            if (auto* layout = container->layout()) {
                layout->invalidate();
                layout->activate();
            }
            container->updateGeometry();
        });
}
void enableWrapping(QWidget* widget) {
    auto policy = widget->sizePolicy();
    policy.setHeightForWidth(true);
    policy.setHorizontalPolicy(QSizePolicy::Preferred);
    policy.setVerticalPolicy(QSizePolicy::Preferred);
    widget->setSizePolicy(policy);
}
int choicePadding(const QString& group, const char* axis) {
    // Резервируем место для обоих состояний, чтобы подпись не смещалась при выборе.
    const bool withShadow =
        settingsAppearanceToggle(group + QStringLiteral(".shadowEnabled")) ||
        (group == QStringLiteral("Выбор варианта") &&
         settingsAppearanceToggle(group + QStringLiteral(".checkedShadowEnabled")));
    const int shadow =
        withShadow ? settingsAppearanceNumber(group + QStringLiteral(".shadowWidth")) : 0;
    // Запас предотвращает обрезание внешнего кольца при дробном DPR.
    const int extent = shadow + (shadow > 0 && group == QStringLiteral("Свитчи") ? 2 : 0);
    return qMax(extent, settingsAppearanceNumber(group + QLatin1Char('.') + QLatin1String(axis)));
}
// Подписанный переключатель занимает строку целиком, чтобы текст мог переноситься,
// а индикатор не смещался при разной длине подписей.
bool choiceUsesRightEdge(const QWidget* widget, const QString& label) {
    if (label.isEmpty())
        return false;
    for (auto* parent = widget->parentWidget(); parent; parent = parent->parentWidget()) {
        if (parent->property("settingsCardSurface").toBool())
            return true;
        if (parent->property("settingsPageContent").toBool())
            break;
    }
    return false;
}
int choiceHeight(const QWidget* widget, const QString& group, const QString& label, int width) {
    const bool toggle = group == QStringLiteral("Свитчи");
    const int indicator = settingsAppearanceNumber(
        group + (toggle ? QStringLiteral(".width") : QStringLiteral(".size")));
    const int indicatorHeight =
        toggle ? settingsAppearanceNumber(group + QStringLiteral(".height")) : indicator;
    const int spacing = settingsAppearanceNumber(group + QStringLiteral(".spacing"));
    const int x = choicePadding(group, "paddingX");
    const int y = choicePadding(group, "paddingY");
    const int textHeight =
        label.isEmpty()
            ? 0
            : widget->fontMetrics()
                  .boundingRect(QRect(0, 0, qMax(1, width - indicator - spacing - 2 * x), 10000),
                                Qt::TextWordWrap, label)
                  .height();
    return qMax(indicatorHeight, textHeight) + 2 * y;
}
void paintChoice(QWidget* widget, QPainter& painter, const QString& group, const QString& label,
                 bool radio, bool checked) {
    const int size = settingsAppearanceNumber(group + QStringLiteral(".size"));
    const int x = choicePadding(group, "paddingX");
    const bool leadingLabel = !radio && choiceUsesRightEdge(widget, label);
    const int indicatorX = leadingLabel ? widget->width() - x - size : x;
    drawChoice(painter, QRectF(indicatorX, (widget->height() - size) / 2.0, size, size), radio,
               checked, widget->isEnabled(), widget->underMouse());
    painter.setPen(settingsAppearanceColor(
        group + (widget->isEnabled() ? QStringLiteral(".text") : QStringLiteral(".disabledText"))));
    const int offset = size + settingsAppearanceNumber(group + QStringLiteral(".spacing"));
    painter.drawText(widget->rect().adjusted(leadingLabel ? 0 : x + offset, 0,
                                             leadingLabel ? -x - offset : -x, 0),
                     Qt::AlignVCenter | Qt::TextWordWrap, label);
}
} // namespace
SettingsCheckBox::SettingsCheckBox(QWidget* parent) : QCheckBox(parent) { enableWrapping(this); }
SettingsCheckBox::SettingsCheckBox(const QString& text, QWidget* parent)
    : SettingsCheckBox(parent) {
    setText(text);
}
SettingsRadioButton::SettingsRadioButton(QWidget* parent) : QRadioButton(parent) {
    enableWrapping(this);
}
SettingsRadioButton::SettingsRadioButton(const QString& text, QWidget* parent)
    : SettingsRadioButton(parent) {
    setText(text);
}
int SettingsCheckBox::heightForWidth(int width) const {
    return choiceHeight(this, QStringLiteral("Флажки"), text(), width);
}
QSize SettingsCheckBox::minimumSizeHint() const {
    return QSize(32, heightForWidth(qMax(32, width())));
}
void SettingsCheckBox::resizeEvent(QResizeEvent* event) {
    QCheckBox::resizeEvent(event);
    resizeWrappedChoice(this);
}
void SettingsCheckBox::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    QPainter painter(this);
    paintChoice(this, painter, QStringLiteral("Флажки"), text(), false, isChecked());
}

SettingsSwitch::SettingsSwitch(QWidget* parent) : QCheckBox(parent) {
    enableWrapping(this);
    setProperty("settingsSwitch", true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover);
}
SettingsSwitch::SettingsSwitch(const QString& text, QWidget* parent) : SettingsSwitch(parent) {
    setText(text);
}
int SettingsSwitch::heightForWidth(int width) const {
    return choiceHeight(this, QStringLiteral("Свитчи"), text(), width);
}
QSize SettingsSwitch::sizeHint() const {
    const auto group = QStringLiteral("Свитчи");
    const int width =
        settingsAppearanceNumber(group + QStringLiteral(".width")) +
        2 * choicePadding(group, "paddingX") +
        (text().isEmpty() ? 0
                          : settingsAppearanceNumber(group + QStringLiteral(".spacing")) +
                                fontMetrics().horizontalAdvance(text()));
    return QSize(width, heightForWidth(width));
}
QSize SettingsSwitch::minimumSizeHint() const {
    const int width = settingsAppearanceNumber(QStringLiteral("Свитчи.width")) +
                      2 * choicePadding(QStringLiteral("Свитчи"), "paddingX") +
                      (text().isEmpty() ? 0 : 24);
    return QSize(width, heightForWidth(qMax(width, this->width())));
}
QRect SettingsSwitch::textRect() const {
    const auto group = QStringLiteral("Свитчи");
    const int x = choicePadding(group, "paddingX");
    const int offset = settingsAppearanceNumber(group + QStringLiteral(".width")) +
                       settingsAppearanceNumber(group + QStringLiteral(".spacing"));
    const bool leadingLabel = choiceUsesRightEdge(this, text());
    return rect().adjusted(leadingLabel ? 0 : x + offset, 0, leadingLabel ? -x - offset : -x, 0);
}
void SettingsSwitch::resizeEvent(QResizeEvent* event) {
    QCheckBox::resizeEvent(event);
    resizeWrappedChoice(this);
}
namespace {
QRectF switchTrackRect(const SettingsSwitch& toggle) {
    const auto group = QStringLiteral("Свитчи");
    const int width = settingsAppearanceNumber(group + QStringLiteral(".width"));
    const int height = settingsAppearanceNumber(group + QStringLiteral(".height"));
    const int padding = choicePadding(group, "paddingX");
    const int x =
        choiceUsesRightEdge(&toggle, toggle.text()) ? toggle.width() - padding - width : padding;
    const QRectF track(x, (toggle.height() - height) / 2.0, width, height);
    if (const auto* heading = dynamic_cast<const SettingsHeadingButton*>(toggle.parentWidget());
        heading && heading->hasPixelPadding())
        return heading->alignedTrack(toggle, track);
    return track;
}

void paintSwitchText(const SettingsSwitch& toggle, QPainter& painter) {
    const auto text = toggle.text();
    if (text.isEmpty())
        return;
    const QRect label = toggle.textRect();
    painter.setFont(toggle.font());
    painter.setPen(settingsAppearanceColor(toggle.isEnabled()
                                               ? QStringLiteral("Свитчи.text")
                                               : QStringLiteral("Свитчи.disabledText")));
    const QFontMetricsF metrics(toggle.font());
    if (!text.contains(QLatin1Char('\n')) && metrics.horizontalAdvance(text) <= label.width()) {
        // Основную высоту букв центрируем по дорожке; нижние выносы не сдвигают строку.
        const qreal dpr = toggle.devicePixelRatioF();
        const auto [first, last] = capitalInkBounds(toggle.font(), dpr);
        const qreal originY = toggle.mapTo(toggle.window(), QPoint()).y();
        const auto track = switchTrackRect(toggle);
        const qreal center =
            (qRound((originY + track.top()) * dpr) + qRound((originY + track.bottom()) * dpr)) /
            2.0;
        const qreal shift = (qRound(center - (first + last + 1) / 2.0) - originY * dpr) / dpr;
        painter.drawText(QPointF(label.left(), metrics.ascent() + 2 + shift), text);
    } else {
        painter.drawText(label, Qt::AlignVCenter | Qt::TextWordWrap, text);
    }
}
} // namespace

void SettingsSwitch::paintEvent(QPaintEvent*) {
    const auto group = QStringLiteral("Свитчи");
    const auto number = [&](const char* key) {
        return settingsAppearanceNumber(group + QLatin1Char('.') + QLatin1String(key));
    };
    const auto color = [&](const char* key) {
        return settingsAppearanceColor(group + QLatin1Char('.') + QLatin1String(key));
    };
    QPainter painter(this);
    const auto track = switchTrackRect(*this);
    const QPoint origin = mapTo(window(), QPoint());
    const bool hovered = underMouse() && settingsAppearanceHoverEnabled(group);
    const QColor fill = !isEnabled()  ? color("disabled")
                        : isChecked() ? color(hovered ? "checkedHover" : "checked")
                                      : color(hovered ? "hover" : "background");
    drawSettingsAppearanceShadow(painter, track, number("radius"), group);
    paintRoundedFill(painter, track, number("radius"), fill, origin);
    paintRoundedBorder(painter, track, number("radius"), settingsAppearanceBorderWidth(group),
                       color("border"), origin);
    const qreal inset =
        qMin<qreal>(number("thumbInset"), (qMin(track.width(), track.height()) - 2) / 2);
    const qreal size =
        qMin<qreal>(number("thumbSize"), qMin(track.width(), track.height()) - 2 * inset);
    const bool right = isChecked() != (layoutDirection() == Qt::RightToLeft);
    const QRectF thumb(right ? track.right() - inset - size : track.left() + inset,
                       track.center().y() - size / 2, size, size);
    paintRoundedFill(painter, thumb, number("thumbRadius"),
                     color(!isEnabled() ? "disabledThumb" : "thumb"), origin);
    if (hasFocus() && isEnabled())
        paintRoundedBorder(painter, track.adjusted(-2, -2, 2, 2), number("radius") + 2, 1,
                           color("focus"), origin);
    paintSwitchText(*this, painter);
}

namespace {
class SearchClearAppearance final : public QObject {
  public:
    explicit SearchClearAppearance(QToolButton* button) : QObject(button), button_(button) {
        setObjectName(QStringLiteral("settingsSearchClearAppearance"));
        button->installEventFilter(this);
        button->setAttribute(Qt::WA_StyledBackground, false);
    }

  protected:
    bool eventFilter(QObject*, QEvent* event) override {
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave)
            button_->update();
        if (event->type() != QEvent::Paint || !button_->isEnabled() ||
            (!button_->underMouse() && !button_->isDown()) ||
            !settingsAppearanceToggle(QStringLiteral("Поиск.clearHoverEnabled")))
            return false;
        const auto number = [](const char* key) {
            return settingsAppearanceNumber(QStringLiteral("Поиск.clear") + QLatin1String(key));
        };
        const auto color = [](const char* key) {
            return settingsAppearanceColor(QStringLiteral("Поиск.clear") + QLatin1String(key));
        };
        const int shadow = settingsAppearanceToggle(QStringLiteral("Поиск.clearShadowEnabled"))
                               ? number("ShadowWidth")
                               : 0;
        const int extent = shadow > 0 ? shadow + 1 : 0;
        const int x = qMax(extent, number("PaddingX"));
        const int y = qMax(extent, number("PaddingY"));
        const QPoint origin = button_->mapTo(button_->window(), QPoint());
        const qreal dpr = button_->devicePixelRatioF();
        const int side = qRound(qMin(button_->width(), button_->height()) * dpr);
        const QPointF corner(
            qRound((origin.x() + button_->width() / 2.0) * dpr - side / 2.0) / dpr - origin.x(),
            qRound((origin.y() + button_->height() / 2.0) * dpr - side / 2.0) / dpr - origin.y());
        // Штатная кнопка Qt прямоугольная. Выделение — квадрат вокруг значка;
        // независимые отступы применяются уже к нему, на физической сетке экрана.
        const QRectF bounds = QRectF(corner, QSizeF(side / dpr, side / dpr)).adjusted(x, y, -x, -y);
        QPainter painter(button_);
        paintRoundedShadow(painter, bounds, number("Radius"), shadow, number("ShadowIntensity"),
                           color("ShadowColor"), origin);
        paintRoundedFill(painter, bounds, number("Radius"),
                         color(button_->isDown() ? "Pressed" : "Hover"), origin);
        paintRoundedBorder(painter, bounds, number("Radius"),
                           settingsAppearanceToggle(QStringLiteral("Поиск.clearBorderEnabled"))
                               ? number("BorderWidth")
                               : 0,
                           color("Border"), origin);
        return false; // QLineEditIconButton рисует значок поверх готовой поверхности.
    }

  private:
    QToolButton* button_;
};
} // namespace
void installSettingsSearchClearAppearance(QToolButton* button) {
    if (!button->findChild<QObject*>(QStringLiteral("settingsSearchClearAppearance"),
                                     Qt::FindDirectChildrenOnly))
        new SearchClearAppearance(button);
    button->update();
}

int SettingsRadioButton::heightForWidth(int width) const {
    return choiceHeight(this, QStringLiteral("Выбор варианта"), text(), width);
}
QSize SettingsRadioButton::minimumSizeHint() const {
    return QSize(32, heightForWidth(qMax(32, width())));
}
void SettingsRadioButton::resizeEvent(QResizeEvent* event) {
    QRadioButton::resizeEvent(event);
    resizeWrappedChoice(this);
}
void SettingsRadioButton::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    QPainter painter(this);
    paintChoice(this, painter, QStringLiteral("Выбор варианта"), text(), true, isChecked());
}

namespace {
// QLabel с переносом предлагает Qt «оптимальную» ширину уже с разбитой строкой.
// Для подписи параметра предпочитаем одну строку, если рядом помещается поле.
class SettingsFormLabelItem final : public QWidgetItem {
  public:
    SettingsFormLabelItem(QLabel* label, QFormLayout& form, const QLayoutItem& field)
        : QWidgetItem(label), label_(label), form_(form), field_(field) {}

    QSize sizeHint() const override {
        const QSize wrapped = QWidgetItem::sizeHint();
        if (isEmpty())
            return wrapped;
        const int width = preferredWidth(wrapped.width());
        return QSize(width, QWidgetItem::heightForWidth(width));
    }

    int heightForWidth(int width) const override {
        // QFormLayout измеряет высоту по ширине колонки, но саму подпись
        // ограничивает её предпочтительной шириной.
        return QWidgetItem::heightForWidth(
            qMin(width, preferredWidth(QWidgetItem::sizeHint().width())));
    }

    void setGeometry(const QRect& rect) override {
        auto bounds = rect;
        // У штатного QFormLayout есть предел высоты подписи относительно sizeHint.
        // После переноса оставляем место всем строкам в уже измеренной строке формы.
        bounds.setHeight(qMax(rect.height(), heightForWidth(rect.width())));
        QWidgetItem::setGeometry(bounds);
    }

  private:
    int preferredWidth(int wrappedWidth) const {
        if (label_->text().contains(QLatin1Char('\n')))
            return wrappedWidth;
        const auto* card = form_.parentWidget();
        const auto padding = card->layout()->contentsMargins();
        const int available = card->contentsRect().width() - padding.left() - padding.right();
        const auto margins = label_->contentsMargins();
        const int flags = Qt::TextSingleLine | (label_->buddy() ? Qt::TextShowMnemonic : 0);
        const int naturalWidth = label_->fontMetrics().size(flags, label_->text()).width() +
                                 margins.left() + margins.right() + 2 * label_->margin() +
                                 qMax(0, label_->indent());
        if (naturalWidth + field_.sizeHint().width() + form_.horizontalSpacing() > available)
            return wrappedWidth;
        return naturalWidth;
    }

    QLabel* const label_;
    const QFormLayout& form_;
    const QLayoutItem& field_;
};

// Рисует линии в промежутках между строками, не вмешиваясь в раскладку полей.
class SettingsFormCard final : public SettingsFrame {
  public:
    explicit SettingsFormCard(QWidget* parent) : SettingsFrame(parent) {
        auto* fields = new QVBoxLayout(this);
        form_ = new QFormLayout;
        form_->setObjectName(QStringLiteral("settingsCardForm"));
        form_->setContentsMargins(0, 0, 0, 0);
        form_->setRowWrapPolicy(QFormLayout::WrapLongRows);
        form_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        fields->addLayout(form_);
    }
    QFormLayout* form() const { return form_; }

  protected:
    void resizeEvent(QResizeEvent* event) override {
        SettingsFrame::resizeEvent(event);
        if (event->size().width() != event->oldSize().width())
            form_->invalidate();
    }

    void paintEvent(QPaintEvent* event) override {
        SettingsFrame::paintEvent(event);
        const int thickness = settingsAppearanceNumber(QStringLiteral("Карточки.separatorWidth"));
        if (form_->rowCount() < 2 || thickness == 0 ||
            !settingsAppearanceToggle(QStringLiteral("Карточки.separatorEnabled")))
            return;
        const int inset = qMax(settingsAppearanceNumber(QStringLiteral("Карточки.separatorInset")),
                               settingsAppearanceBorderWidth(QStringLiteral("Карточки")) + 1);
        if (2 * inset >= width())
            return;
        QPainter painter(this);
        const auto color = settingsAppearanceColor(QStringLiteral("Карточки.separator"));
        const qreal dpr = devicePixelRatioF();
        const QPoint origin = mapTo(window(), QPoint());
        const auto snap = [dpr](qreal position, int offset) {
            return qRound((position + offset) * dpr) / dpr - offset;
        };
        const qreal left = snap(inset, origin.x());
        const qreal right = snap(width() - inset, origin.x());
        const qreal lineHeight = qMax(1, qRound(thickness * dpr)) / dpr;
        QRect previous;
        for (int row = 0; row < form_->rowCount(); ++row) {
            QRect bounds;
            for (const auto role :
                 {QFormLayout::LabelRole, QFormLayout::FieldRole, QFormLayout::SpanningRole})
                if (const auto* item = form_->itemAt(row, role); item && !item->isEmpty())
                    bounds |= item->geometry();
            if (bounds.isEmpty())
                continue;
            if (!previous.isEmpty()) {
                const int gap = bounds.top() - previous.bottom() - 1;
                const qreal y = snap(bounds.top() - (gap + lineHeight) / 2, origin.y());
                if (gap >= lineHeight)
                    painter.fillRect(QRectF(left, y, right - left, lineHeight), color);
            }
            previous = bounds;
        }
    }

  private:
    QFormLayout* form_;
};
QVBoxLayout* addCardGroup(QVBoxLayout* layout, const QString& title) {
    layout->setObjectName(QStringLiteral("settingsCardsLayout"));
    auto* group = new QWidget(layout->parentWidget());
    auto* parts = new QVBoxLayout(group);
    parts->setContentsMargins(0, 0, 0, 0);
    parts->setSpacing(0);
    if (!title.isEmpty()) {
        auto* heading = new QLabel(title, group);
        heading->setObjectName(QStringLiteral("settingsCardGroupTitle"));
        heading->setWordWrap(true);
        setSettingsTextRole(heading, QStringLiteral("Карточки"));
        parts->addWidget(heading);
    }
    layout->addWidget(group);
    return parts;
}

void addCardSurface(QVBoxLayout* parts, SettingsFrame* card, const QString& title,
                    const QString& name) {
    card->setObjectName(name);
    card->setProperty("settingsCard", true);
    card->setProperty("settingsCardSurface", true);
    card->setProperty("settingsCardTitle", title);
    setSettingsTextRole(card, QStringLiteral("Карточки"));
    parts->addWidget(card);
}
} // namespace

QFormLayout* addSettingsCard(QVBoxLayout* layout, const QString& title, const QString& name) {
    auto* parts = addCardGroup(layout, title);
    auto* card = new SettingsFormCard(parts->parentWidget());
    addCardSurface(parts, card, title, name);
    return card->form();
}

QVBoxLayout* addSettingsColumnCard(QVBoxLayout* layout, const QString& title) {
    auto* parts = addCardGroup(layout, title);
    auto* card = new SettingsFrame(parts->parentWidget());
    addCardSurface(parts, card, title, {});
    return new QVBoxLayout(card);
}

namespace {
int settingsRowSeparatorPixels(qreal dpr) {
    const int width = settingsAppearanceNumber(QStringLiteral("Карточки.separatorWidth"));
    return width > 0 && settingsAppearanceToggle(QStringLiteral("Карточки.separatorEnabled"))
               ? qMax(1, qRound(width * dpr))
               : 0;
}

QList<SettingsCard*> SettingsRowCardGroup::orderedRows() const {
    auto rows = findChildren<SettingsCard*>();
    std::sort(rows.begin(), rows.end(), [this](const auto* first, const auto* second) {
        return first->mapTo(this, QPoint()).y() < second->mapTo(this, QPoint()).y();
    });
    return rows;
}

QRect SettingsRowCardGroup::framePixels() const {
    auto frame = cardFramePixels(*this);
    frame.setBottom(contentBand(nullptr).top - 1 +
                    qRound(navigationBorder() * devicePixelRatioF()));
    return frame;
}

SettingsRowBand SettingsRowCardGroup::contentBand(const SettingsCard* target) const {
    const int line = settingsRowSeparatorPixels(devicePixelRatioF());
    int y = cardInnerPixels(*this).top();
    const auto rows = orderedRows();
    for (const auto* row : rows) {
        const auto* heading = static_cast<SettingsHeadingButton*>(row->heading());
        const int height = heading->bandHeight(heading->width());
        if (row == target)
            return {y, height};
        y += height + line;
    }
    return {rows.isEmpty() ? y : y - line, 0};
}

void SettingsRowCardGroup::refreshMargins() {
    const int y = navigationShadowExtent() + navigationBorder();
    layout()->setContentsMargins(0, y, 0, y);
}

void SettingsRowCardGroup::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    const auto origin = mapTo(window(), QPoint());
    const int radius = navigationNumber("radius");
    const qreal dpr = devicePixelRatioF();
    const auto frame = framePixels();
    const QRectF surface(QPointF(frame.topLeft()) / dpr - origin, QSizeF(frame.size()) / dpr);
    drawSettingsAppearanceShadow(painter, surface, radius, QStringLiteral("Результаты поиска"));
    paintRoundedFill(painter, surface, radius, navigationColor("background"), origin);
    const int linePixels = settingsRowSeparatorPixels(dpr);
    if (linePixels > 0) {
        const auto inside = cardInnerPixels(*this);
        const int left = inside.left() + kCardHorizontalPadding;
        const int right = inside.right() + 1 - kCardHorizontalPadding;
        if (right > left) {
            const auto rows = orderedRows();
            int y = inside.top();
            for (qsizetype i = 0; i + 1 < rows.size(); ++i) {
                const auto* heading = static_cast<SettingsHeadingButton*>(rows.at(i)->heading());
                y += heading->bandHeight(heading->width());
                painter.fillRect(QRectF(left / dpr - origin.x(), y / dpr - origin.y(),
                                        (right - left) / dpr, linePixels / dpr),
                                 settingsAppearanceColor(QStringLiteral("Карточки.separator")));
                y += linePixels;
            }
        }
    }
    paintRoundedBorder(painter, surface, radius, navigationBorder(), navigationColor("border"),
                       origin);
}
} // namespace

SettingsCard* addSettingsControlCard(QVBoxLayout* layout, const QString& title) {
    auto* parent = layout->parentWidget();
    SettingsRowCardGroup* group = nullptr;
    for (auto* ancestor = parent; ancestor && !group; ancestor = ancestor->parentWidget())
        group = dynamic_cast<SettingsRowCardGroup*>(ancestor);
    auto* card = new SettingsCard(title, {}, parent, group);
    if (!group)
        card->alignContentToPixels();
    layout->addWidget(card);
    return card;
}

QVBoxLayout* addSettingsRowCardGroup(QVBoxLayout* layout, const QString& name,
                                     const QString& title) {
    auto* parts = title.isEmpty() ? layout : addCardGroup(layout, title);
    auto* group = new SettingsRowCardGroup(parts->parentWidget());
    group->setObjectName(name);
    group->setProperty("settingsCardTitle", title);
    auto* rows = new QVBoxLayout(group);
    rows->setSpacing(0);
    group->refreshMargins();
    parts->addWidget(group);
    return rows;
}

SettingsSwitch* addSettingsSwitchCard(QVBoxLayout* layout, const QString& title,
                                      const QString& description, const QString& name) {
    auto* card = addSettingsControlCard(layout, title);
    card->setDescription(description);
    auto* toggle = card->addSwitch();
    toggle->setObjectName(name);
    return toggle;
}

SettingsComboBox* addSettingsComboCard(QVBoxLayout* layout, const QString& title,
                                       const QString& name) {
    auto* combo = addSettingsControlCard(layout, title)->addComboBox();
    combo->setObjectName(name);
    return combo;
}

void addSettingsResetCard(QVBoxLayout* layout, const QString& label, QPushButton* reset) {
    const int index = layout->count() - 1;
    auto* item = layout->itemAt(index);
    Q_ASSERT(item && item->widget());
    auto* preceding = item->widget();
    const auto alignment = item->alignment();
    const int stretch = layout->stretch(index);
    layout->removeWidget(preceding);

    // Расстояние внутри пары независимо от общего шага карточек страницы.
    auto* pair = new QVBoxLayout;
    pair->setContentsMargins(0, 0, 0, 0);
    pair->setSpacing(0);
    layout->addLayout(pair, stretch);
    pair->addWidget(preceding, stretch, alignment);
    const auto spacing = [] {
        return settingsAppearanceNumber(QStringLiteral("Карточки.resetSpacing"));
    };
    auto* gap = new QSpacerItem(0, spacing(), QSizePolicy::Minimum, QSizePolicy::Fixed);
    pair->addSpacerItem(gap);
    auto* form = addSettingsCard(pair, {}, QStringLiteral("settingsResetCard"));
    pair->setObjectName(QString());
    reset->setAccessibleName(reset->text());
    reset->setText(QCoreApplication::translate("SettingsControls", "Сбросить"));
    form->addRow(label, reset);
    watchSettings(form->parentWidget(), [pair, gap, spacing] {
        const int height = spacing();
        if (gap->sizeHint().height() != height) {
            gap->changeSize(0, height, QSizePolicy::Minimum, QSizePolicy::Fixed);
            pair->invalidate();
        }
    });
}

void alignSettingsForm(QFormLayout& form) {
    form.setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    form.setLabelAlignment(Qt::AlignLeft);
    form.setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form.setRowWrapPolicy(QFormLayout::WrapLongRows);
    const auto* owner = form.parentWidget();
    form.setHorizontalSpacing(
        owner && owner->objectName() == QStringLiteral("settingsBasicColorPopup")
            ? settingsAppearanceNumber(QStringLiteral("Быстрый выбор цвета.labelSpacing"))
            : 12);
    for (int row = 0; row < form.rowCount(); ++row) {
        auto* field = form.itemAt(row, QFormLayout::FieldRole);
        if (auto* label = form.itemAt(row, QFormLayout::LabelRole)) {
            if (auto* text = qobject_cast<QLabel*>(label->widget())) {
                text->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                if (field && form.objectName() == QLatin1String("settingsCardForm") &&
                    !dynamic_cast<SettingsFormLabelItem*>(label)) {
                    const std::unique_ptr<QLayoutItem> replaced(form.takeAt(form.indexOf(text)));
                    form.setItem(row, QFormLayout::LabelRole,
                                 new SettingsFormLabelItem(text, form, *field));
                }
            }
        }
        if (auto* wholeRow = form.itemAt(row, QFormLayout::SpanningRole)) {
            // У подписанных переключателей текст и индикатор находятся по
            // разным краям виджета. Для этого нужна ширина всей строки.
            if (qobject_cast<QPushButton*>(wholeRow->widget()))
                wholeRow->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        } else if (field) {
            field->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        }
    }
}

namespace {
// Растрируем только надпись для привязки к видимому краю последней строки.
QRect lastLabelInk(QWidget& label, const QRect& area, qreal dpr, qreal verticalPhase) {
    if (area.isEmpty())
        return {};
    QImage mask(qCeil(label.width() * dpr), qCeil(label.height() * dpr),
                QImage::Format_ARGB32_Premultiplied);
    mask.setDevicePixelRatio(dpr);
    mask.fill(Qt::transparent);
    QPainter painter(&mask);
    painter.translate(0, verticalPhase / dpr);
    if (const auto* toggle = dynamic_cast<const SettingsSwitch*>(&label))
        paintSwitchText(*toggle, painter);
    else
        label.render(&painter, QPoint(), QRegion(), QWidget::RenderFlags{});
    painter.end();

    QRect ink;
    const int left = qMax(0, qRound(area.left() * dpr));
    const int right = qMin(mask.width(), qRound((area.right() + 1) * dpr));
    for (int y = qMin(mask.height(), qRound((area.bottom() + 1) * dpr)) - 1;
         y >= qMax(0, qRound(area.top() * dpr)); --y) {
        const auto* line = reinterpret_cast<const QRgb*>(mask.constScanLine(y));
        bool hasInk = false;
        for (int x = left; x < right; ++x)
            if (qAlpha(line[x]) > 0) {
                ink |= QRect(x, y, 1, 1);
                hasInk = true;
            }
        if (!hasInk && !ink.isEmpty())
            break;
    }
    return ink;
}

class SettingsWarningButton final : public QToolButton {
  public:
    SettingsWarningButton(SettingsSwitch& toggle, QWidget& label, const QString& warning,
                          std::function<bool()> visible, std::function<void()> open)
        : QToolButton(toggle.parentWidget()), toggle_(&toggle), label_(&label),
          originalToolTip_(label.toolTip()), visible_(std::move(visible)) {
        setProperty("settingsDependencyWarning", true);
        setProperty("settingsWarningFor", toggle.objectName());
        setFocusPolicy(Qt::TabFocus);
        setToolTip(warning);
        setAccessibleName(
            QCoreApplication::translate("SettingsControls", "Предупреждение о зависимости"));
        setAccessibleDescription(warning);
        if (open) {
            setCursor(Qt::PointingHandCursor);
            connect(this, &QToolButton::clicked, this, std::move(open));
        } else {
            connect(this, &QToolButton::clicked, this, [this] {
                QToolTip::showText(mapToGlobal(rect().bottomLeft()), toolTip(), this);
            });
        }
        hide();
        label.installEventFilter(this);
        if (&label != &toggle)
            toggle.installEventFilter(this);
        parentWidget()->installEventFilter(this);
        watchSettings(&toggle, [guard = QPointer<SettingsWarningButton>(this)] {
            if (guard)
                guard->schedule();
        });
        schedule();
    }

  protected:
    bool eventFilter(QObject*, QEvent* event) override {
        switch (event->type()) {
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::Resize:
        case QEvent::Move:
        case QEvent::FontChange:
        case QEvent::StyleChange:
        case QEvent::LayoutRequest:
        case QEvent::DevicePixelRatioChange:
            schedule();
            break;
        default:
            break;
        }
        return false;
    }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        svg_.render(&painter, glyph_);
        if (hasFocus())
            paintRoundedBorder(painter, QRectF(rect()), 3, 1, palette().highlight().color(),
                               mapTo(window(), QPoint()));
    }

  private:
    void schedule() {
        if (pending_)
            return;
        pending_ = true;
        QTimer::singleShot(0, this, [this] {
            pending_ = false;
            place();
        });
    }

    void place() {
        if (!label_ || !toggle_)
            return;
        const bool active = label_->isVisible() && toggle_->isVisible() && visible_();
        if (!active) {
            label_->setToolTip(originalToolTip_);
            hide();
            return;
        }

        const bool insideSwitch = label_.data() == toggle_.data();
        const QRect area = insideSwitch ? toggle_->textRect() : label_->contentsRect();
        const qreal dpr = devicePixelRatioF();
        const auto root = window();
        const auto origin = label_->mapTo(root, QPoint());
        const int top = qRound(origin.y() * dpr);
        const auto ink = lastLabelInk(*label_, area, dpr, origin.y() * dpr - top)
                             .translated(qRound(origin.x() * dpr), top);
        const auto group = QStringLiteral("Значок предупреждения.");
        const int diameter = qRound(settingsAppearanceNumber(group + QStringLiteral("size")) * dpr);
        const int x = ink.right() + 1 + qRound(6 * dpr);
        int rowTop = origin.y(), rowBottom = rowTop + label_->height();
        int centerTop = qRound(rowTop * dpr), centerBottom = qRound(rowBottom * dpr);
        const auto switchOrigin = toggle_->mapTo(root, QPoint());
        const int switchBottom = switchOrigin.y() + toggle_->height();
        const bool sameRow = rowBottom > switchOrigin.y() && rowTop < switchBottom;
        if (sameRow) {
            const auto track = switchTrackRect(*toggle_);
            centerTop = qRound((switchOrigin.y() + track.top()) * dpr);
            centerBottom = qRound((switchOrigin.y() + track.bottom()) * dpr);
        }
        int limit = insideSwitch
                        ? origin.x() + area.right() + 1
                        : parentWidget()->mapTo(root, QPoint(parentWidget()->width(), 0)).x();
        if (!insideSwitch) {
            if (sameRow) {
                limit = qMin(limit, switchOrigin.x());
                rowTop = qMin(rowTop, switchOrigin.y());
                rowBottom = qMax(rowBottom, switchBottom);
            }
        }
        // Выносы букв определяют край подписи по X, а по Y значок следует своей строке.
        const int y = qRound((centerTop + centerBottom - diameter) / 2.0);
        if (ink.isEmpty() || x + diameter > qRound(limit * dpr) || y < qRound(rowTop * dpr) ||
            y + diameter > qRound(rowBottom * dpr)) {
            // При нехватке места подсказка доступна на подписи, раскладка не меняется.
            label_->setToolTip(toolTip());
            hide();
            return;
        }
        label_->setToolTip(originalToolTip_);

        const QRectF badge(x / dpr, y / dpr, diameter / dpr, diameter / dpr);
        const auto hit = badge.adjusted(-2, -2, 2, 2).toAlignedRect();
        setGeometry(QRect(parentWidget()->mapFrom(root, hit.topLeft()), hit.size()));
        glyph_ = QRectF((x - qRound(hit.x() * dpr)) / dpr, badge.y() - hit.y(), badge.width(),
                        badge.height());
        refreshSvg(settingsAppearanceColor(group + QStringLiteral("background")),
                   settingsAppearanceColor(group + QStringLiteral("mark")));
        show();
        raise();
        update();
    }

    void refreshSvg(const QColor& circle, const QColor& mark) {
        if (circle == circle_ && mark == mark_)
            return;
        circle_ = circle;
        mark_ = mark;
        QFile file(QStringLiteral(":/icons/settings-warning.svg"));
        if (!file.open(QIODevice::ReadOnly))
            return;
        auto source = file.readAll();
        source.replace("#246BD1", circle.name().toLatin1());
        source.replace("#FFFFFF", mark.name().toLatin1());
        source.replace("fill-opacity=\"1\"",
                       "fill-opacity=\"" + QByteArray::number(circle.alphaF()) + '"');
        source.replace("<g opacity=\"1\"",
                       "<g opacity=\"" + QByteArray::number(mark.alphaF()) + '"');
        svg_.load(source);
    }

    QPointer<SettingsSwitch> toggle_;
    QPointer<QWidget> label_;
    QString originalToolTip_;
    std::function<bool()> visible_;
    QSvgRenderer svg_;
    QColor circle_;
    QColor mark_;
    QRectF glyph_;
    bool pending_ = false;
};
} // namespace

QToolButton* installSettingsSwitchWarning(SettingsSwitch& toggle, QWidget& label,
                                          const QString& warning, std::function<bool()> visible,
                                          std::function<void()> open) {
    auto* icon =
        new SettingsWarningButton(toggle, label, warning, std::move(visible), std::move(open));
    QWidget::setTabOrder(&toggle, icon);
    return icon;
}

void watchSettings(QWidget* owner, std::function<void()> refresh) {
    auto* observer = owner->findChild<QObject*>(QStringLiteral("settingsValueObserver"),
                                                Qt::FindDirectChildrenOnly);
    if (!observer)
        observer = new SettingsObserver(owner);
    static_cast<SettingsObserver*>(observer)->refreshers.push_back(std::move(refresh));
}

SettingsCard::SettingsCard(const QString& title, const QString& name, QWidget* parent,
                           QWidget* sharedSurface)
    : QFrame(parent), layout_(new QVBoxLayout(this)), sharedSurface_(sharedSurface) {
    layout_->setContentsMargins(0, 0, 0, 0);
    layout_->setSpacing(0);
    heading_ =
        new SettingsHeadingButton(title, this, static_cast<SettingsRowCardGroup*>(sharedSurface));
    heading_->setObjectName(name);
    heading_->setProperty("settingsSectionHeading", true);
    heading_->installEventFilter(this);
    layout_->addWidget(heading_);
    refreshSurface();
    connect(heading_, &QPushButton::clicked, this, &SettingsCard::activated);
}

void SettingsCard::setDescription(const QString& description) {
    heading_->setAccessibleDescription(description);
    heading_->updateGeometry();
    heading_->update();
}

void SettingsCard::alignContentToPixels() {
    static_cast<SettingsHeadingButton*>(heading_)->alignContentToPixels();
    refreshSurface();
}

void SettingsCard::setExpandableContent(QWidget* content) {
    Q_ASSERT(!expandableContent_);
    expandableContent_ = content;
    layout_->addWidget(content);
    heading_->setCheckable(true);
    connect(heading_, &QPushButton::toggled, content, &QWidget::setVisible);
    connect(heading_, &QPushButton::toggled, this, qOverload<>(&QWidget::update));
    heading_->setChecked(true);
    refreshSurface();
}

SettingsSwitch* SettingsCard::addSwitch() {
    auto* toggle = new SettingsSwitch(heading_);
    toggle->setAccessibleDescription(heading_->accessibleDescription());
    static_cast<SettingsHeadingButton*>(heading_)->setControl(toggle, true);
    toggle->installEventFilter(this);
    connect(this, &SettingsCard::activated, toggle, &QCheckBox::click);
    return toggle;
}

SettingsComboBox* SettingsCard::addComboBox() {
    auto* combo = new SettingsComboBox(heading_);
    static_cast<SettingsHeadingButton*>(heading_)->setControl(combo, false);
    combo->installEventFilter(this);
    connect(this, &SettingsCard::activated, combo, &SettingsComboBox::showPopup);
    return combo;
}

SettingsSection::SettingsSection(const QString& title, const QString& name, QWidget* parent)
    : SettingsCard(title, name, parent) {
    setObjectName(name + QStringLiteral("Section"));
}

void SettingsSection::setContent(QWidget* content) {
    content_ = content;
    content_->setParent(this);
    content_->hide();
}
void SettingsSection::setContentFactory(std::function<QWidget*()> factory) {
    contentFactory_ = std::move(factory);
}
void SettingsSection::ensureContent() {
    if (content_ || !contentFactory_)
        return;
    setContent(contentFactory_());
    emit contentCreated(content_);
    for (auto* tabs : content_->findChildren<QTabWidget*>())
        if (navigationIndexes_.contains(tabs->objectName()))
            tabs->setCurrentIndex(navigationIndexes_.value(tabs->objectName()));
    for (auto* combo : content_->findChildren<QComboBox*>())
        if (navigationIndexes_.contains(combo->objectName()))
            combo->setCurrentIndex(navigationIndexes_.value(combo->objectName()));
    navigationIndexes_.clear();
}
QVariantMap SettingsSection::navigationState() const {
    QVariantMap indexes;
    for (auto it = navigationIndexes_.cbegin(); it != navigationIndexes_.cend(); ++it)
        indexes.insert(it.key(), it.value());
    if (content_) {
        indexes.clear();
        for (auto* tabs : content_->findChildren<QTabWidget*>())
            if (!tabs->objectName().isEmpty())
                indexes.insert(tabs->objectName(), tabs->currentIndex());
        for (auto* combo : content_->findChildren<QComboBox*>())
            if (combo->objectName() == QStringLiteral("contextMenuKindComboBox") ||
                combo->objectName() == QStringLiteral("messageKindComboBox") ||
                combo->objectName() == QStringLiteral("messageButtonComboBox"))
                indexes.insert(combo->objectName(), combo->currentIndex());
    }
    return {{QStringLiteral("indexes"), indexes}};
}
void SettingsSection::restoreNavigationState(const QVariantMap& state) {
    const auto indexes = state.value(QStringLiteral("indexes")).toMap();
    for (auto it = indexes.cbegin(); it != indexes.cend(); ++it)
        navigationIndexes_.insert(it.key(), it.value().toInt());
    if (content_) {
        for (auto* tabs : content_->findChildren<QTabWidget*>())
            if (navigationIndexes_.contains(tabs->objectName()))
                tabs->setCurrentIndex(navigationIndexes_.value(tabs->objectName()));
        for (auto* combo : content_->findChildren<QComboBox*>())
            if (navigationIndexes_.contains(combo->objectName()))
                combo->setCurrentIndex(navigationIndexes_.value(combo->objectName()));
        navigationIndexes_.clear();
    }
}
void SettingsCard::refreshSurface() {
    const int margin = navigationShadowExtent() + navigationBorder();
    if (auto* group = static_cast<SettingsRowCardGroup*>(sharedSurface_))
        group->refreshMargins();
    const int verticalMargin = sharedSurface_ ? 0 : margin;
    layout_->setContentsMargins(margin, verticalMargin, margin, verticalMargin);
    auto* heading = static_cast<SettingsHeadingButton*>(heading_);
    if (expandableContent_ && expandableContent_->layout()) {
        const int x = heading->hasPixelPadding()
                          ? qRound(kCardHorizontalPadding / devicePixelRatioF())
                          : headingHorizontalInset();
        const int y = settingsAppearanceNumber(QStringLiteral("Карточки.paddingY"));
        const int divider =
            settingsAppearanceToggle(QStringLiteral("Карточки.separatorEnabled"))
                ? settingsAppearanceNumber(QStringLiteral("Карточки.separatorWidth"))
                : 0;
        expandableContent_->layout()->setContentsMargins(x, qMax(y, divider), x, y);
    }
    heading->refreshLayout();
    update();
}

QColor SettingsCard::headingHighlight() const {
    const auto group = QStringLiteral("Заголовки карточек");
    if (!heading_->isEnabled())
        return Qt::transparent;
    if (heading_->hasFocus())
        return settingsAppearanceColor(group + QStringLiteral(".focus"));
    if (!hover_ || !settingsAppearanceHoverEnabled(group))
        return Qt::transparent;
    auto color = settingsAppearanceColor(group + QStringLiteral(".hover"));
    color.setAlphaF(color.alphaF() * hover_->currentValue().toReal());
    return color;
}

void SettingsCard::setHeadingHovered(bool hovered, bool animate) {
    if (hovered && !hover_) {
        hover_ = new SettingsCardHoverAnimation(this);
        connect(hover_, &QVariantAnimation::valueChanged, this, [this] {
            // У раскрытой карточки меняется только подсветка заголовка.
            if (expandableContent_ && heading_->isChecked()) {
                const auto* heading = static_cast<SettingsHeadingButton*>(heading_);
                const int bottom =
                    heading->hasPixelPadding()
                        ? qCeil(heading->contentBand().bottom() / devicePixelRatioF()) -
                              mapTo(window(), QPoint()).y()
                        : expandableContent_->y();
                update(0, 0, width(), bottom + 1);
            } else {
                update();
            }
        });
    }
    if (hover_)
        hover_->setHovered(hovered, animate);
}

bool SettingsCard::event(QEvent* event) {
    if (event->type() == QEvent::Enter && !expandableContent_)
        setHeadingHovered(true);
    else if (event->type() == QEvent::Leave || event->type() == QEvent::Hide)
        setHeadingHovered(false, event->type() != QEvent::Hide);
    return QFrame::event(event);
}

bool SettingsCard::eventFilter(QObject* watched, QEvent* event) {
    if (watched == heading_ && expandableContent_ &&
        (event->type() == QEvent::Enter || event->type() == QEvent::Leave))
        setHeadingHovered(event->type() == QEvent::Enter);
    if ((watched == heading_ || watched == heading_->focusProxy()) &&
        (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut ||
         event->type() == QEvent::EnabledChange))
        update();
    return QFrame::eventFilter(watched, event);
}

void SettingsCard::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    const int shadow = navigationShadowExtent();
    auto surface = QRectF(rect()).adjusted(shadow, shadow, -shadow, -shadow);
    const auto origin = mapTo(window(), QPoint());
    const int radius = navigationNumber("radius");
    const int border = navigationBorder();
    const qreal dpr = devicePixelRatioF();
    const int edge = qRound(border * dpr);
    const auto* heading = static_cast<SettingsHeadingButton*>(heading_);
    const bool expanded = expandableContent_ && heading_->isChecked();
    const bool aligned = !sharedSurface_ && heading->hasPixelPadding();
    const auto band = aligned ? heading->contentBand() : SettingsRowBand{};
    if (aligned && !expanded)
        surface.setBottom((band.bottom() + edge) / dpr - origin.y());
    const int top = aligned ? band.top : qRound((surface.top() + origin.y()) * dpr) + edge;
    const int bottom = aligned    ? band.bottom()
                       : expanded ? qRound((expandableContent_->y() + origin.y()) * dpr)
                                  : qRound((surface.bottom() + origin.y()) * dpr) - edge;
    const auto group = QStringLiteral("Заголовки карточек");
    auto fill =
        settingsAppearanceColor(group + (heading_->isEnabled() ? QStringLiteral(".background")
                                                               : QStringLiteral(".disabled")));
    if (sharedSurface_) {
        // У строк остаются собственные размеры и области ввода, а рамка и тень общие.
        const auto highlight = headingHighlight();
        if (fill.alpha() > 0 || highlight.alpha() > 0) {
            const auto* rowGroup = static_cast<const SettingsRowCardGroup*>(sharedSurface_);
            const auto frame = rowGroup->framePixels();
            const auto inside = frame.adjusted(edge, edge, -edge, -edge);
            const auto rowBand = heading->contentBand();
            const int gap = kCardHighlightGap;
            const QRectF bounds((inside.left() + gap) / dpr - origin.x(),
                                (rowBand.top + gap) / dpr - origin.y(),
                                (inside.width() - 2 * gap) / dpr, (rowBand.height - 2 * gap) / dpr);
            const QRectF sharedBounds(QPointF(frame.topLeft()) / dpr - origin,
                                      QSizeF(frame.size()) / dpr);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setClipPath(roundedFillPath(painter, sharedBounds, radius, origin),
                                Qt::IntersectClip);
            paintRoundedFill(painter, bounds, navigationNumber("highlightRadius"), fill, origin);
            paintRoundedFill(painter, bounds, navigationNumber("highlightRadius"), highlight,
                             origin);
        }
        return;
    }
    drawSettingsAppearanceShadow(painter, surface, radius, QStringLiteral("Результаты поиска"));
    const auto background = navigationColor("background");
    if (!expandableContent_ && heading_->isEnabled()) {
        if (heading_->hasFocus())
            fill = settingsAppearanceColor(group + QStringLiteral(".focus"));
        else if (hover_)
            fill = hover_->background(group);
    }
    const qreal under = background.alphaF() * (1 - fill.alphaF());
    const qreal alpha = fill.alphaF() + under;
    // Одна заливка до внешнего края сохраняет плавность углов даже у полупрозрачной подсветки.
    const auto channel = [&](qreal front, qreal back) {
        return (front * fill.alphaF() + back * under) / alpha;
    };
    const auto color = alpha > 0
                           ? QColor::fromRgbF(channel(fill.redF(), background.redF()),
                                              channel(fill.greenF(), background.greenF()),
                                              channel(fill.blueF(), background.blueF()), alpha)
                           : QColor(Qt::transparent);
    if (expanded) {
        const auto snap = [dpr](qreal value, int offset) {
            return qRound((value + offset) * dpr) / dpr - offset;
        };
        const qreal dividerY = bottom / dpr - origin.y();
        QRectF lower(rect());
        lower.setTop(dividerY);
        QRectF upper(rect());
        upper.setBottom(dividerY);
        painter.save();
        painter.setClipRect(lower);
        paintRoundedFill(painter, surface, radius, background, origin);
        painter.setClipRect(upper);
        paintRoundedFill(painter, surface, radius, color, origin);
        painter.restore();
        const int thickness = settingsAppearanceNumber(QStringLiteral("Карточки.separatorWidth"));
        const int inset =
            qMax(settingsAppearanceNumber(QStringLiteral("Карточки.separatorInset")), border + 1);
        if (thickness > 0 && 2 * inset < surface.width() &&
            settingsAppearanceToggle(QStringLiteral("Карточки.separatorEnabled"))) {
            const auto inside = heading->innerPixels();
            const qreal left = aligned ? (inside.left() + kCardHorizontalPadding) / dpr - origin.x()
                                       : snap(surface.left() + inset, origin.x());
            const qreal right =
                aligned ? (inside.right() + 1 - kCardHorizontalPadding) / dpr - origin.x()
                        : snap(surface.right() - inset, origin.x());
            if (right > left)
                painter.fillRect(
                    QRectF(left, dividerY, right - left, qMax(1, qRound(thickness * dpr)) / dpr),
                    settingsAppearanceColor(QStringLiteral("Карточки.separator")));
        }
    } else {
        paintRoundedFill(painter, surface, radius, color, origin);
    }
    if (const auto highlight = expandableContent_ ? headingHighlight() : QColor(Qt::transparent);
        highlight.alpha() > 0) {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setClipPath(roundedFillPath(painter, surface, radius, origin), Qt::IntersectClip);
        if (aligned) {
            const auto inside = heading->innerPixels();
            const int gap = kCardHighlightGap;
            const QRectF bounds((inside.left() + gap) / dpr - origin.x(),
                                (top + gap) / dpr - origin.y(), (inside.width() - 2 * gap) / dpr,
                                (bottom - top - 2 * gap) / dpr);
            paintRoundedFill(painter, bounds, navigationNumber("highlightRadius"), highlight,
                             origin);
        } else {
            paintSettingsRowHighlight(painter, surface, top, bottom, border, highlight, origin);
        }
        painter.restore();
    }
    paintRoundedBorder(painter, surface, radius, border, navigationColor("border"), origin);
}
void SettingsCard::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton)
        event->accept();
    else
        QFrame::mousePressEvent(event);
}
void SettingsCard::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()) &&
        (!expandableContent_ || !heading_->isChecked() ||
         event->position().y() < expandableContent_->y())) {
        if (expandableContent_)
            heading_->click();
        else
            emit activated();
        event->accept();
    } else
        QFrame::mouseReleaseEvent(event);
}

namespace {
class SettingsHueSlider final : public QSlider {
  public:
    using QSlider::QSlider;

  protected:
    void wheelEvent(QWheelEvent* event) override { event->ignore(); }
};
} // namespace

SettingsColorEditor::SettingsColorEditor(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("settingsColorEditor"));
    auto* layout = new QVBoxLayout(this);
    auto* field = new ColorField(this);
    colorField_ = field;
    field->changed = [this](const QColor& color) { chooseColor(color); };
    layout->addWidget(field);
    auto* form = addSettingsCard(layout, {});
    auto* hue = new SettingsHueSlider(Qt::Horizontal, this);
    hue->setObjectName(QStringLiteral("colorHueSlider"));
    hue->setAccessibleName(tr("Оттенок"));
    hue->setRange(0, 359);
    form->addRow(tr("Оттенок"), hue);
    connect(hue, &QSlider::valueChanged, this, [this](int value) {
        chooseColor(QColor::fromHsv(value, qMax(1, color_.hsvSaturation()), qMax(1, color_.value()),
                                    color_.alpha()));
    });
    hex_ = new SettingsLineEdit(this);
    hex_->setObjectName(QStringLiteral("colorHexEdit"));
    hex_->setAccessibleName(tr("Цвет HEX: RRGGBB или AARRGGBB"));
    form->addRow(tr("HEX"), hex_);
    connect(hex_, &QLineEdit::editingFinished, this, [this] {
        QString value = hex_->text().trimmed();
        if (!value.startsWith(QLatin1Char('#')))
            value.prepend(QLatin1Char('#'));
        const QColor color(value);
        if (color.isValid() && (value.size() == 7 || value.size() == 9))
            chooseColor(color);
        else
            updateControls();
    });
    const QStringList labels{tr("Красный"), tr("Зелёный"), tr("Синий"), tr("Непрозрачность")};
    for (int i = 0; i < 4; ++i) {
        auto* channel = new SettingsSpinBox(this);
        channels_[i] = channel;
        channel->setObjectName(QStringLiteral("colorChannel%1").arg(i));
        channel->setRange(0, 255);
        channel->setAccessibleName(labels[i]);
        form->addRow(labels[i], channel);
        connect(channel, &QSpinBox::valueChanged, this, [this] {
            chooseColor(QColor(channels_[0]->value(), channels_[1]->value(), channels_[2]->value(),
                               channels_[3]->value()));
        });
    }
    swatch_ = new QLabel(tr("Образец выбранного цвета"), this);
    swatch_->setObjectName(QStringLiteral("colorSample"));
    swatch_->setProperty("notexSettingsPreview", true);
    swatch_->setMinimumHeight(48);
    auto* swatchContainer = new SettingsFrame(this);
    swatchContainer->setProperty("settingsPreviewContainer", true);
    auto* swatchLayout = new QVBoxLayout(swatchContainer);
    swatchLayout->addWidget(swatch_);
    layout->addWidget(swatchContainer);
    auto* paletteNotice = new QLabel(tr("Пользовательские цвета — только в текущем запуске"), this);
    setSettingsTextRole(paletteNotice, QStringLiteral("Пояснения"));
    layout->addWidget(paletteNotice);
    auto* palette = new QGridLayout;
    paletteLayout_ = palette;
    palette->setSpacing(settingsAppearanceNumber(QStringLiteral("Палитра.spacing")));
    for (int i = 0; i < 16; ++i) {
        auto* button = new SettingsPushButton(this);
        button->setObjectName(QStringLiteral("customColor%1").arg(i));
        button->setAccessibleName(tr("Пользовательский цвет %1").arg(i + 1));
        const int size = settingsAppearanceNumber(QStringLiteral("Палитра.size"));
        button->setMinimumSize(size, size);
        button->setCheckable(true);
        button->setAcceptDrops(true);
        button->setProperty("settingsPaletteIndex", i);
        button->installEventFilter(this);
        paletteButtons_.append(button);
        palette->addWidget(button, i / 8, i % 8);
        connect(button, &QPushButton::clicked, this, [this, i] {
            paletteIndex_ = i;
            chooseColor(customColorValues().value(i).value<QColor>());
            updatePalette();
        });
    }
    layout->addLayout(palette);
    auto* store = new SettingsPushButton(tr("Запомнить цвет в выбранной ячейке"), this);
    store->setObjectName(QStringLiteral("storeCustomColorButton"));
    layout->addWidget(store);
    connect(store, &QPushButton::clicked, this, [this] {
        auto colors = customColorValues();
        colors[paletteIndex_] = color_;
        restoreCustomColors(colors);
        updatePalette();
    });
    watchSettings(this, [this, palette] {
        palette->setSpacing(settingsAppearanceNumber(QStringLiteral("Палитра.spacing")));
        for (auto* button : paletteButtons_) {
            const int size = settingsAppearanceNumber(QStringLiteral("Палитра.size"));
            button->setMinimumSize(size, size);
        }
        colorField_->setMinimumHeight(
            settingsAppearanceNumber(QStringLiteral("Цветовое поле.minimumHeight")));
        colorField_->update();
        updatePalette();
        updatePaletteLayout();
    });
    qApp->installEventFilter(this);
    connect(this, &QObject::destroyed, qApp, [this] { qApp->removeEventFilter(this); });
    updateControls();
    updatePalette();
}

void SettingsColorEditor::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updatePaletteLayout();
}
void SettingsColorEditor::updatePaletteLayout() {
    if (!paletteLayout_)
        return;
    const int size = settingsAppearanceNumber(QStringLiteral("Палитра.size"));
    const int spacing = settingsAppearanceNumber(QStringLiteral("Палитра.spacing"));
    const int columns = qBound(1, (contentsRect().width() - 24 + spacing) / (size + spacing), 8);
    if (columns == paletteColumns_)
        return;
    paletteColumns_ = columns;
    for (int i = 0; i < paletteButtons_.size(); ++i) {
        auto* button = paletteButtons_.at(i);
        paletteLayout_->removeWidget(button);
        paletteLayout_->addWidget(button, i / columns, i % columns);
    }
}

void SettingsColorEditor::chooseColor(const QColor& color) {
    if (!color.isValid() || color_ == color)
        return;
    setCurrentColor(color);
    emit colorChanged(color_);
}

SettingsSurfaceSample::SettingsSurfaceSample(QWidget* parent) : QWidget(parent) {
    setProperty("notexSettingsPreview", true);
    setMinimumHeight(110);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}
void SettingsSurfaceSample::setAppearance(const NotificationSurfaceAppearance& surface,
                                          const QFont& font, const QColor& color,
                                          const QString& text) {
    surface_ = surface;
    textColor_ = color;
    text_ = text;
    setFont(font);
    setMinimumHeight(qMax(110, fontMetrics().height() + 40 + surface_.shadowWidth * 2));
    update();
}
void SettingsSurfaceSample::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const int extent = surface_.shadowEnabled ? surface_.shadowWidth : 0;
    const QRectF area = QRectF(rect()).adjusted(extent + 8, extent + 8, -extent - 8, -extent - 8);
    painter.setPen(Qt::NoPen);
    paintRoundedShadow(painter, area, surface_.radius, extent, surface_.shadowIntensity,
                       surface_.shadowColor, mapTo(window(), QPoint()));
    paintRoundedFill(painter, area, surface_.radius, surface_.background,
                     mapTo(window(), QPoint()));
    if (surface_.borderEnabled)
        paintRoundedBorder(painter, area, surface_.radius, surface_.borderWidth,
                           surface_.borderColor, mapTo(window(), QPoint()));
    painter.setPen(textColor_);
    painter.drawText(area.adjusted(16, 12, -16, -12), Qt::AlignCenter | Qt::TextWordWrap, text_);
}
void SettingsColorEditor::setCurrentColor(const QColor& color) {
    if (!color.isValid())
        return;
    color_ = color;
    updateControls();
}
void SettingsColorEditor::updateControls() {
    const QSignalBlocker blocker(hex_);
    hex_->setText(settingsColorText(color_));
    const int values[]{color_.red(), color_.green(), color_.blue(), color_.alpha()};
    for (int i = 0; i < 4; ++i) {
        const QSignalBlocker guard(channels_[i]);
        channels_[i]->setValue(values[i]);
    }
    auto* hue = findChild<QSlider*>(QStringLiteral("colorHueSlider"));
    const QSignalBlocker hueBlocker(hue);
    hue->setValue(qMax(0, color_.hsvHue()));
    static_cast<ColorField*>(colorField_)->color = color_;
    colorField_->update();
    swatch_->setStyleSheet(
        QStringLiteral("background: %1; border-radius: 8px; padding: 12px; color: %2;")
            .arg(color_.name(QColor::HexArgb),
                 color_.lightness() < 128 ? QStringLiteral("white") : QStringLiteral("#26222f")));
}
void SettingsColorEditor::updatePalette() {
    const auto colors = customColorValues();
    for (int i = 0; i < paletteButtons_.size(); ++i) {
        const QSignalBlocker guard(paletteButtons_[i]);
        paletteButtons_[i]->setChecked(i == paletteIndex_);
        const auto rules =
            QStringLiteral("background: %1; border: %2px solid %3; border-radius: %4px; "
                           "border-color: transparent;")
                .arg(colors.value(i).value<QColor>().name(QColor::HexArgb))
                .arg(!settingsAppearanceToggle(QStringLiteral("Палитра.borderEnabled"))
                         ? 0
                         : settingsAppearanceNumber(i == paletteIndex_
                                                        ? QStringLiteral("Палитра.selectedWidth")
                                                        : QStringLiteral("Палитра.borderWidth")))
                .arg(settingsAppearanceColor(i == paletteIndex_ ? QStringLiteral("Палитра.selected")
                                                                : QStringLiteral("Палитра.border"))
                         .name(QColor::HexArgb))
                .arg(settingsAppearanceNumber(QStringLiteral("Палитра.radius")));
        if (paletteButtons_[i]->styleSheet() != rules)
            paletteButtons_[i]->setStyleSheet(rules);
    }
}
bool SettingsColorEditor::eventFilter(QObject* watched, QEvent* event) {
    if (watched->property("settingsPaletteIndex").isValid()) {
        if (event->type() == QEvent::DragEnter) {
            auto* drag = static_cast<QDragEnterEvent*>(event);
            if (drag->mimeData()->hasColor()) {
                drag->acceptProposedAction();
                return true;
            }
        } else if (event->type() == QEvent::Drop) {
            auto* drop = static_cast<QDropEvent*>(event);
            const auto color = qvariant_cast<QColor>(drop->mimeData()->colorData());
            if (color.isValid()) {
                auto colors = customColorValues();
                colors[watched->property("settingsPaletteIndex").toInt()] = color;
                restoreCustomColors(colors);
                drop->acceptProposedAction();
                return true;
            }
        }
    }
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
        static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() == "notexCustomColors") {
        updatePalette();
    }
    return QWidget::eventFilter(watched, event);
}

void editSettingsColor(QWidget* anchor, const QString& title, const QColor& initial,
                       std::function<void(const QColor&)> apply) {
    if (auto* page = settingsHost(*anchor)) {
        page->editColor(title, initial, std::move(apply));
        return;
    }
    auto* editor = new SettingsColorEditor(anchor);
    editor->setCurrentColor(initial);
    QObject::connect(editor, &SettingsColorEditor::colorChanged, editor, std::move(apply));
    embedStandalone(anchor, editor);
}
void editSettingsFont(QWidget* anchor, const QString& title, const QFont& initial,
                      const QColor& color, std::function<void(const QFont&, const QColor&)> apply,
                      bool editColor) {
    if (auto* page = settingsHost(*anchor)) {
        page->editFont(title, initial, color, std::move(apply), editColor);
        return;
    }
    auto* editor = new LogicalPixelFontEditor(initial, anchor, editColor);
    editor->setCurrentColor(color);
    QObject::connect(editor, &LogicalPixelFontEditor::appearanceChanged, editor, std::move(apply));
    embedStandalone(anchor, editor);
}
void showEmbeddedSettingsChanges(QWidget* anchor) {
    if (auto* page = settingsHost(*anchor)) {
        page->showChanges();
    } else {
        auto* report = anchor->window()->findChild<QWidget*>(QStringLiteral("settingsChangesPage"));
        if (!report)
            report = createSettingsChangesPage(anchor);
        embedStandalone(anchor, report);
    }
}

void applySettingsStyle(QWidget* root) { installSettingsAppearance(root); }

} // namespace notex::ui
