#include "ui/settings_color_button.h"

#include "ui/rounded_surface_paint.h"
#include "ui/settings_appearance.h"

#include <QApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMargins>
#include <QMouseEvent>
#include <QPainterPath>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScreen>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpacerItem>
#include <QStyleOptionButton>
#include <QStyleOptionFrame>
#include <QTextLayout>
#include <QVBoxLayout>
#include <QtMath>

#include <array>
#include <tuple>

namespace notex::ui {
namespace {
const auto pickerGroup = QStringLiteral("Быстрый выбор цвета");

int pickerNumber(const char* field) {
    return settingsAppearanceNumber(pickerGroup + QLatin1Char('.') + QLatin1String(field));
}

QColor pickerColor(const char* field) {
    return settingsAppearanceColor(pickerGroup + QLatin1Char('.') + QLatin1String(field));
}

bool pickerToggle(const char* field) {
    return settingsAppearanceToggle(pickerGroup + QLatin1Char('.') + QLatin1String(field));
}

int pickerShadowExtent(const char* prefix) {
    const auto key = pickerGroup + QLatin1Char('.') + QLatin1String(prefix);
    return settingsAppearanceToggle(key + QStringLiteral("Enabled"))
               ? settingsAppearanceNumber(key + QStringLiteral("Width"))
               : 0;
}

QMargins fieldBleed() {
    const int marker = qCeil(pickerNumber("markerSize") / 2.0) + pickerShadowExtent("markerShadow");
    const int extent = qMax(marker, pickerShadowExtent("fieldShadow")) + 1;
    return QMargins(extent, extent, extent, extent);
}

QMargins hueBleed() {
    const int radius = qCeil(pickerNumber("thumbSize") / 2.0);
    const int thumbShadow = pickerShadowExtent("thumbShadow");
    const int trackShadow = pickerShadowExtent("trackShadow");
    const int x = qMax(trackShadow, radius + thumbShadow) + 1;
    const int y =
        qMax(trackShadow, qMax(0, radius - pickerNumber("trackHeight") / 2) + thumbShadow) + 1;
    return QMargins(x, y, x, y);
}

QString rgbCode(const QColor& color) { return color.name(QColor::HexRgb).toUpper(); }

QColor parseRgb(QString value, int alpha) {
    value = value.trimmed();
    if (!value.startsWith(QLatin1Char('#')))
        value.prepend(QLatin1Char('#'));
    if (value.size() != 7)
        return {};
    QColor result(value);
    if (result.isValid())
        result.setAlpha(alpha);
    return result;
}

// QLineEdit 6.8 добавляет горизонтальный отступ 2 px внутри содержимого.
constexpr int lineEditMargin = 2;

struct TextInk {
    qreal left = 0;
    qreal right = 0;
    qreal advance = 0;
};

// Выделение QLineEdit начинается до видимого края цифры. Компенсируем
// только ту часть бокового отступа, которая помещается в штатном поле.
int hexTextMargin(const TextInk& hash, const TextInk& code, int gap) {
    return qRound(hash.right + gap - qMin(code.left, qreal(lineEditMargin)));
}

TextInk measureTextInk(const QString& text, const QFont& font, const QWidget* device) {
    if (text.isEmpty())
        return {};
    const qreal dpr = device->devicePixelRatioF();
    QTextLayout layout(text, font, device);
    layout.beginLayout();
    const auto line = layout.createLine();
    layout.endLayout();
    const int margin = qCeil((font.pixelSize() + 4) * dpr);
    QImage image(QSize(qCeil(line.naturalTextWidth() * dpr) + 2 * margin,
                       qCeil(line.height() * dpr) + 2 * margin),
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setPen(Qt::white);
    layout.draw(&painter, QPointF(margin / dpr, margin / dpr));
    painter.end();
    int first = image.width(), last = -1;
    for (int y = 0; y < image.height(); ++y) {
        const auto* pixels = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x)
            if (qAlpha(pixels[x])) {
                first = qMin(first, x);
                last = qMax(last, x);
            }
    }
    if (last < first)
        return {0, line.naturalTextWidth(), line.naturalTextWidth()};
    return {(first - margin) / dpr, (last + 1 - margin) / dpr, line.naturalTextWidth()};
}

void configureHexInput(QLineEdit& edit) {
    edit.setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    edit.setLayoutDirection(Qt::LeftToRight);
    edit.setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("\\s*#?[0-9A-Fa-f]{0,6}\\s*")), &edit));
    QObject::connect(&edit, &QLineEdit::textEdited, &edit, [&edit](const QString& value) {
        int prefix = 0;
        while (prefix < value.size() && value.at(prefix).isSpace())
            ++prefix;
        if (prefix < value.size() && value.at(prefix) == QLatin1Char('#'))
            ++prefix;
        const auto code = value.mid(prefix).trimmed();
        if (code != value) {
            const int cursor = edit.cursorPosition();
            edit.setText(code);
            edit.setCursorPosition(qMax(0, cursor - prefix));
        }
    });
}

// Одна базовая линия для неизменяемого префикса и штатного текста QLineEdit.
void drawHexPrefix(QPainter& painter, const QLineEdit& edit, const QRect& area) {
    const auto metrics = edit.fontMetrics();
    const int fontHeight = qMax(metrics.height(), metrics.boundingRect(edit.text()).height());
    const int top = area.y() + (area.height() - fontHeight + 1) / 2;
    QTextLayout prefix(QStringLiteral("#"), edit.font(), &edit);
    prefix.beginLayout();
    const auto line = prefix.createLine();
    prefix.endLayout();
    painter.setPen(edit.palette().color(edit.isEnabled() ? QPalette::Active : QPalette::Disabled,
                                        QPalette::Text));
    // Как при измерении контура, начало глифа лежит на физическом пикселе.
    // На дробном DPR учитываем также положение поля внутри окна.
    const qreal left = area.x() + lineEditMargin;
    const auto transform = painter.deviceTransform();
    const qreal deviceX = transform.map(QPointF(left, 0)).x();
    const qreal aligned = left + (qRound(deviceX) - deviceX) / transform.m11();
    prefix.draw(&painter, QPointF(aligned, top - qRound(line.ascent()) + metrics.ascent()));
}

// В модели поля меню только RGB-цифры. Решётка занимает текстовый отступ,
// поэтому выделение, удаление и копирование работают со штатным QLineEdit.
class PopupColorHexEdit final : public SettingsFramedWidget<QLineEdit> {
  public:
    explicit PopupColorHexEdit(QWidget* parent) : SettingsFramedWidget<QLineEdit>(parent) {
        configureHexInput(*this);
        connect(this, &QLineEdit::textChanged, this, [this] { refreshPrefix(); });
    }

  protected:
    bool event(QEvent* event) override {
        const bool handled = SettingsFramedWidget<QLineEdit>::event(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange ||
            event->type() == QEvent::DevicePixelRatioChange)
            refreshPrefix();
        return handled;
    }
    void paintEvent(QPaintEvent* event) override {
        QLineEdit::paintEvent(event);
        QStyleOptionFrame option;
        initStyleOption(&option);
        const auto area = style()->subElementRect(QStyle::SE_LineEditContents, &option, this);
        QPainter painter(this);
        drawHexPrefix(painter, *this, area);
    }

  private:
    void refreshPrefix() {
        if (measuredFont_ == font() && measuredDpr_ == devicePixelRatioF() &&
            measuredCode_ == text())
            return;
        measuredFont_ = font();
        measuredDpr_ = devicePixelRatioF();
        measuredCode_ = text();
        const auto hash = measureTextInk(QStringLiteral("#"), font(), this);
        const auto code = measureTextInk(text(), font(), this);
        constexpr int gap = 2;
        setTextMargins(hexTextMargin(hash, code, gap), 0, 0, 0);
    }

    QFont measuredFont_;
    qreal measuredDpr_ = 0;
    QString measuredCode_;
};

void setHueStops(QLinearGradient& gradient) {
    for (int index = 0; index <= 6; ++index)
        gradient.setColorAt(index / 6.0, QColor::fromHsv((index * 60) % 360, 255, 255));
}

// Здесь центр движется с дробной точностью. Привязка каждой окружности
// отдельно к пиксельной сетке меняла толщину обводки при движении.
void paintIndicatorRing(QPainter& painter, const QPointF& center, qreal radius, qreal width,
                        const QColor& color) {
    if (width <= 0 || radius <= 0 || color.alpha() == 0)
        return;
    QPainterPath ring;
    ring.setFillRule(Qt::OddEvenFill);
    ring.addEllipse(center, radius, radius);
    if (radius > width)
        ring.addEllipse(center, radius - width, radius - width);
    painter.fillPath(ring, color);
}

QImage roundedCoverage(const QSize& size, qreal dpr, const QRectF& bounds, qreal radius) {
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillPath(roundedFillPath(painter, bounds, radius), Qt::white);
    return image;
}

class SaturationValueField final : public QWidget {
  public:
    explicit SaturationValueField(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("basicColorField"));
        setAccessibleName(QCoreApplication::translate("BasicColorPopup", "Насыщенность и яркость"));
        setFocusPolicy(Qt::StrongFocus);
    }
    qreal hue = 0;
    qreal saturation = 0;
    qreal value = 0;
    std::function<void(qreal, qreal)> changed;

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF area = spectrum();
        const auto origin = mapTo(window(), QPoint());
        const int radius = pickerNumber("fieldRadius");
        paintRoundedShadow(painter, area, radius, pickerShadowExtent("fieldShadow"),
                           pickerNumber("fieldShadowIntensity"), pickerColor("fieldShadow"),
                           origin);

        // Рамка и градиент занимают непересекающиеся области. Сглаживание
        // применяется один раз, без жёсткого clipPath и второй рамки поверх.
        refreshGradient();
        const qreal dpr = devicePixelRatioF();
        const auto snap = [dpr](qreal value, qreal offset) {
            return qRound((value + offset) * dpr) / dpr - offset;
        };
        const QRectF aligned(
            QPointF(snap(area.left(), origin.x()), snap(area.top(), origin.y())),
            QPointF(snap(area.right(), origin.x()), snap(area.bottom(), origin.y())));
        refreshSurface(QSize(qRound(aligned.width() * dpr), qRound(aligned.height() * dpr)), dpr);
        painter.drawImage(aligned.topLeft(), surface_);

        const auto point =
            area.topLeft() + QPointF(saturation * area.width(), (1 - value) * area.height());
        const qreal markerRadius = pickerNumber("markerSize") / 2.0;
        const int outline =
            pickerToggle("markerOutlineEnabled") ? pickerNumber("markerOutlineWidth") : 0;
        const int border = pickerToggle("markerBorderEnabled") ? pickerNumber("markerStroke") : 0;
        const QRectF bounds(point.x() - markerRadius, point.y() - markerRadius, markerRadius * 2,
                            markerRadius * 2);
        paintRoundedShadow(painter, bounds, markerRadius, pickerShadowExtent("markerShadow"),
                           pickerNumber("markerShadowIntensity"), pickerColor("markerShadow"),
                           origin);
        const qreal innerRadius = qMax(0.0, markerRadius - outline - border);
        QPainterPath fill;
        fill.addEllipse(point, innerRadius, innerRadius);
        painter.fillPath(fill, pickerToggle("markerUsesColor")
                                   ? QColor::fromHsvF(hue, saturation, value)
                                   : pickerColor("markerFill"));
        paintIndicatorRing(painter, point, markerRadius, outline, pickerColor("markerOutline"));
        paintIndicatorRing(painter, point, markerRadius - outline, border, pickerColor("marker"));
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton)
            select(event->position());
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        if (event->buttons().testFlag(Qt::LeftButton))
            select(event->position());
    }
    void keyPressEvent(QKeyEvent* event) override {
        const auto key = event->key();
        if (key == Qt::Key_Left || key == Qt::Key_Right) {
            changed(qBound(0.0, saturation + (key == Qt::Key_Left ? -.01 : .01), 1.0), value);
        } else if (key == Qt::Key_Up || key == Qt::Key_Down) {
            changed(saturation, qBound(0.0, value + (key == Qt::Key_Down ? -.01 : .01), 1.0));
        } else {
            QWidget::keyPressEvent(event);
        }
    }

  private:
    QRectF spectrum() const {
        const auto bleed = fieldBleed();
        const int x = bleed.left() + pickerNumber("fieldInsetX");
        const int y = bleed.top() + pickerNumber("fieldInsetY");
        return QRectF(rect()).adjusted(x, y, -x, -y);
    }
    void select(const QPointF& point) {
        const auto area = spectrum();
        changed(qBound(0.0, (point.x() - area.left()) / area.width(), 1.0),
                qBound(0.0, (area.bottom() - point.y()) / area.height(), 1.0));
    }
    void refreshGradient() {
        if (gradientHue_ == hue)
            return;
        gradientHue_ = hue;
        gradient_ = QImage(256, 256, QImage::Format_RGB32);
        QPainter painter(&gradient_);
        const QRect area = gradient_.rect();
        QLinearGradient horizontal(.5, 0, gradient_.width() - .5, 0);
        horizontal.setColorAt(0, Qt::white);
        horizontal.setColorAt(1, QColor::fromHsvF(hue, 1, 1));
        painter.fillRect(area, horizontal);
        QLinearGradient vertical(0, .5, 0, gradient_.height() - .5);
        vertical.setColorAt(0, QColor(0, 0, 0, 0));
        vertical.setColorAt(1, Qt::black);
        painter.fillRect(area, vertical);
    }

    void refreshSurface(const QSize& size, qreal dpr) {
        const int radius = pickerNumber("fieldRadius");
        const int borderWidth =
            pickerToggle("fieldBorderEnabled") ? pickerNumber("fieldBorderWidth") : 0;
        const QRgb border = qPremultiply(pickerColor("fieldBorder").rgba());
        const auto key = std::make_tuple(size, dpr, hue, radius, borderWidth, border);
        if (!surface_.isNull() && key == surfaceKey_)
            return;
        surfaceKey_ = key;
        surface_ = QImage(size, QImage::Format_ARGB32_Premultiplied);
        surface_.setDevicePixelRatio(dpr);
        const QRectF bounds(QPointF(), QSizeF(size) / dpr);
        const auto outer = roundedCoverage(size, dpr, bounds, radius);
        const qreal stroke = borderWidth > 0 ? qMax(1, qRound(borderWidth * dpr)) / dpr : 0;
        const auto inner =
            borderWidth > 0
                ? roundedCoverage(size, dpr, bounds.adjusted(stroke, stroke, -stroke, -stroke),
                                  qMax(0.0, radius - stroke))
                : outer;
        const auto gradient =
            gradient_.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        for (int y = 0; y < size.height(); ++y) {
            const auto* outside = reinterpret_cast<const QRgb*>(outer.constScanLine(y));
            const auto* inside = reinterpret_cast<const QRgb*>(inner.constScanLine(y));
            const auto* colors = reinterpret_cast<const QRgb*>(gradient.constScanLine(y));
            auto* output = reinterpret_cast<QRgb*>(surface_.scanLine(y));
            for (int x = 0; x < size.width(); ++x) {
                const int fill = qAlpha(inside[x]);
                const int rim = qMax(0, qAlpha(outside[x]) - fill);
                output[x] = qRgba((qRed(colors[x]) * fill + qRed(border) * rim + 127) / 255,
                                  (qGreen(colors[x]) * fill + qGreen(border) * rim + 127) / 255,
                                  (qBlue(colors[x]) * fill + qBlue(border) * rim + 127) / 255,
                                  fill + (qAlpha(border) * rim + 127) / 255);
            }
        }
    }
    qreal gradientHue_ = -1;
    QImage gradient_;
    QImage surface_;
    std::tuple<QSize, qreal, qreal, int, int, QRgb> surfaceKey_;
};

// Положение бегунка и расчёт значения под мышью используют один отрезок.
class HueSlider final : public QSlider {
  public:
    explicit HueSlider(QWidget* parent) : QSlider(Qt::Horizontal, parent) {
        setObjectName(QStringLiteral("basicColorHue"));
        setAccessibleName(QCoreApplication::translate("BasicColorPopup", "Оттенок"));
        // 0 и 360 — один красный. Верхняя граница без повтора не позволяет
        // бегунку перескочить в начало после выбора правого края.
        setRange(0, 3599);
        setSingleStep(36);
        setPageStep(180);
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const qreal radius = pickerNumber("thumbSize") / 2.0;
        const QRectF track = trackRect();
        const auto origin = mapTo(window(), QPoint());
        const int trackRadius = pickerNumber("trackRadius");
        paintRoundedShadow(painter, track, trackRadius, pickerShadowExtent("trackShadow"),
                           pickerNumber("trackShadowIntensity"), pickerColor("trackShadow"),
                           origin);
        QLinearGradient gradient(track.topLeft(), track.topRight());
        setHueStops(gradient);
        painter.fillPath(roundedFillPath(painter, track, trackRadius, origin), gradient);
        if (pickerToggle("trackBorderEnabled"))
            paintRoundedBorder(painter, track, trackRadius, pickerNumber("trackBorderWidth"),
                               pickerColor("trackBorder"), origin);
        const QPointF center(track.left() + track.width() * value() / maximum(),
                             track.center().y());
        const int border =
            pickerToggle("thumbBorderEnabled") ? pickerNumber("thumbBorderWidth") : 0;
        const int outline =
            pickerToggle("thumbOutlineEnabled") ? pickerNumber("thumbOutlineWidth") : 0;
        const qreal innerRadius = qMax(0.0, radius - outline - border);
        const QRectF bounds(center.x() - radius, center.y() - radius, radius * 2, radius * 2);
        paintRoundedShadow(painter, bounds, radius, pickerShadowExtent("thumbShadow"),
                           pickerNumber("thumbShadowIntensity"), pickerColor("thumbShadow"),
                           origin);
        QPainterPath fill;
        fill.addEllipse(center, innerRadius, innerRadius);
        painter.fillPath(fill, pickerToggle("thumbUsesColor")
                                   ? QColor::fromHsvF(value() / 3600.0, 1, 1)
                                   : pickerColor("thumb"));
        paintIndicatorRing(painter, center, radius, outline, pickerColor("thumbOutline"));
        paintIndicatorRing(painter, center, radius - outline, border, pickerColor("thumbBorder"));
    }
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton)
            return;
        setSliderDown(true);
        select(event->position().x());
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        if (isSliderDown())
            select(event->position().x());
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && isSliderDown()) {
            select(event->position().x());
            setSliderDown(false);
        }
    }
    void wheelEvent(QWheelEvent* event) override { event->ignore(); }

  private:
    QRectF trackRect() const {
        const auto bleed = hueBleed();
        const int x = bleed.left() + pickerNumber("trackInsetX");
        return QRectF(rect()).adjusted(x, bleed.top(), -x, -bleed.bottom());
    }
    void select(qreal x) {
        const auto track = trackRect();
        setValue(
            qRound(maximum() * qBound(0.0, (x - track.left()) / qMax(1.0, track.width()), 1.0)));
    }
};

class BasicColorPopup final : public QWidget {
  public:
    BasicColorPopup(SettingsColorButton* anchor, const QString& title, const QColor& initial,
                    std::function<void(const QColor&)> apply)
        : QWidget(anchor, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint),
          apply_(std::move(apply)) {
        setAttribute(Qt::WA_DeleteOnClose);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setObjectName(QStringLiteral("settingsBasicColorPopup"));
        setAccessibleName(title);
        setLayoutDirection(Qt::LeftToRight);
        auto* layout = new QVBoxLayout(this);
        auto* upper = new QHBoxLayout;
        field_ = new SaturationValueField(this);
        hue_ = new HueSlider(this);
        // Layout резервирует видимые поверхности. Сами виджеты шире слотов,
        // чтобы круги на краях и собственные тени помещались за их границами.
        fieldSlot_ = new QWidget(this);
        fieldSlot_->setObjectName(QStringLiteral("basicColorFieldSurface"));
        fieldSlot_->setAttribute(Qt::WA_TransparentForMouseEvents);
        fieldSlot_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        hueSlot_ = new QWidget(this);
        hueSlot_->setObjectName(QStringLiteral("basicColorHueSurface"));
        hueSlot_->setAttribute(Qt::WA_TransparentForMouseEvents);
        upper->addWidget(fieldSlot_);
        auto* right = new QVBoxLayout;
        auto* values = new QFormLayout;
        hex_ = new PopupColorHexEdit(this);
        hex_->setObjectName(QStringLiteral("basicColorHex"));
        hex_->setAccessibleName(QStringLiteral("HEX"));
        values->addRow(QStringLiteral("HEX"), hex_);
        connect(hex_, &QLineEdit::editingFinished, this, [this] {
            const auto parsed = parseRgb(hex_->text(), color_.alpha());
            if (parsed.isValid())
                selectRgb(parsed);
            else
                hex_->setText(rgbCode(color_).mid(1));
        });
        const std::array<QString, 3> labels{tr("Красный"), tr("Зелёный"), tr("Синий")};
        for (int i = 0; i < 3; ++i) {
            auto* channel = new SettingsSpinBox(this);
            channels_[i] = channel;
            channel->setRange(0, 255);
            channel->setKeyboardTracking(false);
            channel->setAccessibleName(labels[i]);
            channel->setObjectName(QStringLiteral("basicColorChannel%1").arg(i));
            values->addRow(labels[i], channel);
            connect(channel, &QSpinBox::valueChanged, this, [this] {
                selectRgb(QColor(channels_[0]->value(), channels_[1]->value(),
                                 channels_[2]->value(), color_.alpha()));
            });
        }
        right->addLayout(values);
        right->addStretch();
        upper->addLayout(right);
        layout->addLayout(upper);
        auto* fieldGap = new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
        layout->addSpacerItem(fieldGap);
        layout->addWidget(hueSlot_);
        auto* buttonGap = new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
        layout->addSpacerItem(buttonGap);
        auto* advanced = new SettingsPushButton(tr("Расширенные настройки…"), this);
        advanced->setObjectName(QStringLiteral("basicColorAdvancedButton"));
        layout->addWidget(advanced, 0, Qt::AlignRight);
        connect(advanced, &QPushButton::clicked, this, [this, anchor, title] {
            const auto color = color_;
            auto apply = apply_;
            close();
            editSettingsColor(anchor, title, color, std::move(apply));
        });
        field_->changed = [this](qreal saturation, qreal value) {
            select(QColor::fromHsvF(field_->hue, saturation, value, color_.alphaF()));
        };
        connect(hue_, &QSlider::valueChanged, this, [this](int hue) {
            select(
                QColor::fromHsvF(hue / 3600.0, field_->saturation, field_->value, color_.alphaF()));
        });
        const auto refresh = [=] {
            const auto field = fieldBleed();
            const auto hue = hueBleed();
            const int contentPadding =
                qMax(pickerNumber("padding"),
                     qMax(qMax(field.left(), field.top()), qMax(hue.left(), hue.top())));
            const int margin = contentPadding + pickerShadowExtent("shadow");
            layout->setContentsMargins(margin, margin, margin, margin);
            layout->setSpacing(0);
            fieldGap->changeSize(0,
                                 qMax(pickerNumber("trackSpacing"), field.bottom() + hue.top() + 1),
                                 QSizePolicy::Minimum, QSizePolicy::Fixed);
            buttonGap->changeSize(0, qMax(pickerNumber("buttonSpacing"), hue.bottom() + 1),
                                  QSizePolicy::Minimum, QSizePolicy::Fixed);
            layout->invalidate();
            upper->setSpacing(
                qMax(pickerNumber("columnSpacing"), qMax(field.right(), hue.right()) + 1));
            values->setVerticalSpacing(pickerNumber("rowSpacing"));
            values->setHorizontalSpacing(pickerNumber("labelSpacing"));
            const auto sizeInput = [](QWidget* input) {
                input->setFixedWidth(pickerNumber("inputWidth"));
                const int height = pickerNumber("inputHeight");
                input->setMinimumHeight(height);
                input->setMaximumHeight(height > 0 ? height : QWIDGETSIZE_MAX);
            };
            sizeInput(hex_);
            for (auto* channel : channels_)
                sizeInput(channel);
            fieldSlot_->setFixedWidth(pickerNumber("fieldWidth"));
            fieldSlot_->setMinimumHeight(pickerNumber("fieldHeight"));
            hueSlot_->setFixedHeight(pickerNumber("trackHeight"));
            layout->activate();
            if (isVisible() && size() != sizeHint())
                place(*anchor);
            updateSurfaces();
            field_->update();
            hue_->update();
            update();
        };
        refresh();
        watchSettings(this, refresh);
        setColor(initial);
        installSettingsAppearance(this);
    }

    void syncColor(const QColor& color) {
        if (color_.rgba() != color.rgba())
            setColor(color);
    }

    void place(const QWidget& anchor) {
        // adjustSize ограничивает окно двумя третями экрана и сжимает нижнюю
        // кнопку при крупном шрифте. Меню должно вмещать свой layout целиком.
        resize(sizeHint());
        layout()->activate();
        updateSurfaces();
        const int gap = pickerNumber("anchorGap");
        QPoint position =
            anchor.mapToGlobal(QPoint(anchor.width() - width(), anchor.height() + gap));
        if (const auto* display = anchor.screen()) {
            const QRect available = display->availableGeometry();
            position.setX(qBound(available.left(), position.x(),
                                 qMax(available.left(), available.right() - width() + 1)));
            if (position.y() + height() > available.bottom() + 1)
                position.setY(
                    qMax(available.top(), anchor.mapToGlobal(QPoint()).y() - height() - gap));
        }
        move(position);
    }

  protected:
    bool event(QEvent* event) override {
        const bool handled = QWidget::event(event);
        if (event->type() == QEvent::LayoutRequest && fieldSlot_) {
            if (isVisible() && size() != sizeHint())
                place(*parentWidget());
            else
                updateSurfaces();
        }
        return handled;
    }
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        layout()->activate();
        updateSurfaces();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const int radius = pickerNumber("radius");
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(rect(), Qt::transparent);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        const int extent = pickerShadowExtent("shadow");
        const QRectF surface = QRectF(rect()).adjusted(extent, extent, -extent, -extent);
        paintRoundedShadow(painter, surface, radius, extent, pickerNumber("shadowIntensity"),
                           pickerColor("shadowColor"));
        paintRoundedFill(painter, surface, radius, pickerColor("background"));
        paintRoundedBorder(painter, surface, radius, settingsAppearanceBorderWidth(pickerGroup),
                           pickerColor("border"));
    }
    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Escape)
            close();
        else
            QWidget::keyPressEvent(event);
    }

  private:
    void updateSurfaces() {
        const auto extend = [](const QWidget& slot, const QMargins& margins) {
            return slot.geometry().adjusted(-margins.left(), -margins.top(), margins.right(),
                                            margins.bottom());
        };
        field_->setGeometry(extend(*fieldSlot_, fieldBleed()));
        hue_->setGeometry(extend(*hueSlot_, hueBleed()));
        field_->raise();
        hue_->raise();
    }
    void selectRgb(const QColor& color) {
        const qreal hue = color.hsvHueF();
        select(hue < 0 ? QColor::fromHsvF(field_->hue, color.hsvSaturationF(), color.valueF(),
                                          color.alphaF())
                       : color);
    }
    void select(const QColor& color) {
        const bool changed = color.rgba() != color_.rgba();
        setColor(color);
        if (changed)
            apply_(color_.toRgb());
    }
    void setColor(const QColor& color) {
        color_ = color;
        if (color.hsvHueF() >= 0)
            field_->hue = color.hsvHueF();
        field_->saturation = color.hsvSaturationF();
        field_->value = color.valueF();
        field_->update();
        const QSignalBlocker sliderBlock(hue_);
        hue_->setValue(qRound(field_->hue * 3600));
        hex_->setText(rgbCode(color).mid(1));
        const std::array<int, 3> rgb{color.red(), color.green(), color.blue()};
        for (int i = 0; i < 3; ++i) {
            const QSignalBlocker blocker(channels_[i]);
            channels_[i]->setValue(rgb[i]);
        }
    }

    QColor color_;
    std::function<void(const QColor&)> apply_;
    SaturationValueField* field_ = nullptr;
    HueSlider* hue_ = nullptr;
    QWidget* fieldSlot_ = nullptr;
    QWidget* hueSlot_ = nullptr;
    QLineEdit* hex_ = nullptr;
    std::array<QSpinBox*, 3> channels_{};
};

int swatchGap() { return settingsAppearanceNumber(QStringLiteral("Кнопки.swatchGap")); }

int dividerPosition(int swatchWidth) {
    return swatchGap() + swatchWidth +
           settingsAppearanceNumber(QStringLiteral("Кнопки.swatchDividerGap"));
}

int swatchOffsetY() { return settingsAppearanceNumber(QStringLiteral("Кнопки.swatchOffsetY")); }

int hashGap() { return settingsAppearanceNumber(QStringLiteral("Кнопки.swatchHexGap")); }

// Решётка рисуется в текстовом отступе QLineEdit. В модели ввода только шесть
// цифр: штатные выделение, буфер обмена и удаление не затрагивают префикс.
class InlineColorHexEdit final : public QLineEdit {
  public:
    using QLineEdit::QLineEdit;
    struct Geometry {
        int x;
        int margin;
        int width;
        int buttonWidth;
    };

    Geometry textGeometry(const QString& code, int swatchWidth) const {
        if (measuredFont_ != font() || measuredDpr_ != devicePixelRatioF() ||
            measuredCode_ != code) {
            measuredFont_ = font();
            measuredDpr_ = devicePixelRatioF();
            measuredCode_ = code;
            hash_ = measureTextInk(QStringLiteral("#"), font(), this);
            code_ = measureTextInk(code, font(), this);
        }
        const int prefixStart = dividerPosition(swatchWidth) + 1 +
                                settingsAppearanceNumber(QStringLiteral("Кнопки.swatchTextGap"));
        const int x = qRound(prefixStart - lineEditMargin - hash_.left);
        const int margin = hexTextMargin(hash_, code_, hashGap());
        const int width = qCeil(qMax(code_.advance, code_.right)) + margin + 2 * lineEditMargin + 2;
        const int buttonWidth =
            qFloor(x + margin + lineEditMargin + code_.right +
                   settingsAppearanceNumber(QStringLiteral("Кнопки.swatchRightGap")));
        return {x, margin, width, buttonWidth};
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        QLineEdit::paintEvent(event);
        QStyleOptionFrame option;
        initStyleOption(&option);
        const QRect area = style()->subElementRect(QStyle::SE_LineEditContents, &option, this);
        QPainter painter(this);
        drawHexPrefix(painter, *this, area);
    }

  private:
    mutable QFont measuredFont_;
    mutable qreal measuredDpr_ = 0;
    mutable QString measuredCode_;
    mutable TextInk hash_;
    mutable TextInk code_;
};

} // namespace

SettingsColorButton::SettingsColorButton(QWidget* parent) : SettingsPushButton(parent) {
    hex_ = new InlineColorHexEdit(this);
    setAttribute(Qt::WA_Hover);
    hex_->setObjectName(QStringLiteral("settingsInlineColorHex"));
    hex_->setAccessibleName(tr("Код цвета HEX"));
    hex_->setProperty("settingsInlineColorHex", true);
    hex_->setFocusPolicy(Qt::NoFocus);
    hex_->setAttribute(Qt::WA_TransparentForMouseEvents);
    hex_->setFrame(false);
    hex_->setReadOnly(true);
    configureHexInput(*hex_);
    hex_->setStyleSheet(QStringLiteral("QLineEdit { border: none; background: transparent; "
                                       "padding: 0; margin: 0; }"));
    hex_->installEventFilter(this);
    connect(hex_, &QLineEdit::textChanged, this, [this] {
        if (applyHex_) {
            layoutHex();
            updateGeometry();
        }
    });
    setToolTip(tr("Миниатюра открывает выбор цвета. Нажмите на HEX или клавишу F2 для ввода."));
}

QSize SettingsColorButton::sizeHint() const {
    if (!hex_)
        return SettingsPushButton::sizeHint();
    QStyleOptionButton option;
    initStyleOption(&option);
    option.icon = {};
    option.text.clear();
    const auto* editor = static_cast<const InlineColorHexEdit*>(hex_);
    const QString code = applyHex_ ? hex_->text().left(6).leftJustified(6, QLatin1Char('0'))
                                   : text().mid(1).leftJustified(6, QLatin1Char('0'));
    const auto geometry = editor->textGeometry(code, iconSize().width());
    const QSize content(geometry.buttonWidth,
                        qMax(iconSize().height(), fontMetrics().height() + 2));
    QSize size = style()->sizeFromContents(QStyle::CT_PushButton, &option, content, this);
    size.setWidth(geometry.buttonWidth);
    return size.expandedTo(
        QSize(0, qMax(iconSize().height() + 2 * (qAbs(swatchOffsetY()) + 1),
                      settingsAppearanceNumber(QStringLiteral("Кнопки.minimumHeight")))));
}

QSize SettingsColorButton::minimumSizeHint() const { return sizeHint(); }

QRect SettingsColorButton::swatchRect() const {
    return QRect(swatchGap(), (height() - iconSize().height()) / 2 + swatchOffsetY(),
                 iconSize().width(), iconSize().height());
}

void SettingsColorButton::layoutHex() {
    const QString code = applyHex_ ? hex_->text().left(6).leftJustified(6, QLatin1Char('0'))
                                   : text().mid(1).leftJustified(6, QLatin1Char('0'));
    const auto geometry =
        static_cast<InlineColorHexEdit*>(hex_)->textGeometry(code, iconSize().width());
    hex_->setTextMargins(geometry.margin, 0, 0, 0);
    hex_->setGeometry(geometry.x, 0, geometry.width, height());
}

void SettingsColorButton::refreshAppearance() {
    const int size = qMax(14, 2 * settingsAppearanceNumber(QStringLiteral("Кнопки.swatchRadius")));
    if (iconSize() != QSize(size, size))
        setIconSize(QSize(size, size));
    hex_->setFont(font());
    auto colors = hex_->palette();
    colors.setColor(QPalette::Text, palette().color(QPalette::ButtonText));
    colors.setColor(QPalette::Disabled, QPalette::Text,
                    settingsAppearanceColor(QStringLiteral("Кнопки.disabledText")));
    hex_->setPalette(colors);
    layoutHex();
    updateGeometry();
    update();
}

void SettingsColorButton::refreshColor() {
    if (!applyHex_) {
        hex_->setText(text().mid(1));
        layoutHex();
        updateGeometry();
    }
    if (popup_)
        static_cast<BasicColorPopup*>(popup_.data())
            ->syncColor(property("notexSelectedColor").value<QColor>());
}

void SettingsColorButton::paintEvent(QPaintEvent*) {
    const auto group = QStringLiteral("Кнопки");
    const auto state =
        !isEnabled() ? QStringLiteral(".disabled")
        : (underMouse() || hex_->underMouse()) && settingsAppearanceHoverEnabled(group)
            ? QStringLiteral(".hover")
            : QStringLiteral(".background");
    QPainter painter(this);
    paintRoundedFill(painter, QRectF(rect()), settingsAppearanceNumber(group + ".radius"),
                     settingsAppearanceColor(group + state), mapTo(window(), QPoint()));
    const QRect swatch = swatchRect();
    icon().paint(&painter, swatch);
    auto divider = palette().color(QPalette::ButtonText);
    divider.setAlpha(35);
    const int dividerTop = (height() - swatch.height()) / 2;
    painter.fillRect(QRectF(dividerPosition(swatch.width()), dividerTop, 1, swatch.height()),
                     divider);
}

void SettingsColorButton::resizeEvent(QResizeEvent* event) {
    SettingsPushButton::resizeEvent(event);
    layoutHex();
}

void SettingsColorButton::mouseReleaseEvent(QMouseEvent* event) {
    editOnClick_ = event->button() == Qt::LeftButton &&
                   event->position().x() >= dividerPosition(iconSize().width());
    SettingsPushButton::mouseReleaseEvent(event);
    editOnClick_ = false;
}

void SettingsColorButton::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_F2) {
        editOnClick_ = true;
        click();
        editOnClick_ = false;
    } else {
        SettingsPushButton::keyPressEvent(event);
    }
}

void SettingsColorButton::choose(const QString& title, const QColor& color,
                                 std::function<void(const QColor&)> apply) {
    setSettingsColorButton(this, color);
    const auto commit = [this, apply = std::move(apply)](const QColor& selected) {
        apply(selected);
        setSettingsColorButton(this, selected);
    };
    if (editOnClick_) {
        applyHex_ = commit;
        hex_->setAttribute(Qt::WA_TransparentForMouseEvents, false);
        hex_->setReadOnly(false);
        hex_->setText(rgbCode(color).mid(1));
        hex_->setFocus(Qt::OtherFocusReason);
        hex_->selectAll();
        update();
        return;
    }
    if (popup_)
        return;
    auto* popup = new BasicColorPopup(this, title, color, commit);
    popup_ = popup;
    popup->place(*this);
    popup->show();
}

bool SettingsColorButton::eventFilter(QObject* watched, QEvent* event) {
    if (watched == hex_ && (event->type() == QEvent::Enter || event->type() == QEvent::Leave))
        update();
    if (watched == hex_ && applyHex_) {
        if (event->type() == QEvent::FocusOut)
            finishHex(true);
        else if (event->type() == QEvent::KeyPress) {
            const auto key = static_cast<QKeyEvent*>(event)->key();
            if (key == Qt::Key_Escape || key == Qt::Key_Return || key == Qt::Key_Enter) {
                finishHex(key != Qt::Key_Escape);
                setFocus(Qt::OtherFocusReason);
                return true;
            }
        }
    }
    return SettingsPushButton::eventFilter(watched, event);
}

void SettingsColorButton::finishHex(bool apply) {
    auto callback = std::move(applyHex_);
    applyHex_ = {};
    const auto color = property("notexSelectedColor").value<QColor>();
    const auto parsed = parseRgb(hex_->text(), color.alpha());
    hex_->setReadOnly(true);
    hex_->setAttribute(Qt::WA_TransparentForMouseEvents);
    hex_->deselect();
    if (apply && parsed.isValid() && parsed.rgba() != color.rgba())
        callback(parsed);
    refreshColor();
    update();
}

} // namespace notex::ui
