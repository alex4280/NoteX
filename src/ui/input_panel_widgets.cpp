#include "ui/input_panel_widgets.h"

#include "ui/editor_shadow_paint.h"

#include <QApplication>
#include <QFontMetrics>
#include <QLayout>
#include <QPainterPath>

namespace notex::ui {
namespace {
constexpr int kPanelPadding = 6;
constexpr int kFieldMinimumHeight = 32;
} // namespace

int inputPanelFieldHeight(const FindPanelAppearance& appearance) {
    return std::max({kFieldMinimumHeight, QFontMetrics(appearance.fieldFont).height() + 8,
                     QFontMetrics(appearance.placeholderFont).height() + 8});
}

QString inputPanelFieldStyle(const QString& selector, const FindPanelAppearance& appearance,
                             qreal radius) {
    const int borderWidth = appearance.fieldBorderEnabled ? appearance.fieldBorderWidth : 0;
    const QString border =
        appearance.fieldBorderEnabled
            ? QStringLiteral("%1px solid %2").arg(borderWidth).arg(appearance.fieldBorder.name())
            : QStringLiteral("none");
    const QString focusRule = appearance.fieldBorderEnabled
                                  ? selector + QStringLiteral(":focus { border-color: %1; }")
                                                   .arg(appearance.fieldFocusBorder.name())
                                  : QString();
    return QStringLiteral("%1 { padding: 0 %2px 2px %2px; background: %3;"
                          " color: %4; border: %5; border-radius: %6px; }%7")
        .arg(selector)
        .arg(std::max(0, 10 - borderWidth))
        .arg(appearance.fieldBackground.name(), appearance.text.name(), border)
        .arg(radius)
        .arg(focusRule);
}

void applyInputPanelFieldSelection(QWidget& field, const FindPanelAppearance& appearance) {
    QPalette fieldPalette = field.palette();
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        fieldPalette.setColor(group, QPalette::Highlight, appearance.fieldSelection);
    }
    field.setPalette(fieldPalette);
}

void paintInputPanelFieldShadow(QPainter& painter, const QRectF& rect, qreal radius,
                                const FindPanelAppearance& appearance) {
    paintEditorShadow(painter, rect, radius,
                      {appearance.fieldShadowEnabled, appearance.fieldShadowWidth,
                       appearance.fieldShadowColor, appearance.fieldShadowIntensity});
}

int refreshInputPanelAppearance(QWidget& panel, QLayout& layout,
                                const QList<FindPanelLineEdit*>& fields) {
    const FindPanelAppearance appearance = findPanelAppearance(*qApp);
    const int shadowExtent = appearance.shadowEnabled && appearance.shadowIntensity > 0 &&
                                     appearance.shadowColor.alpha() > 0
                                 ? appearance.shadowWidth
                                 : 0;
    layout.setContentsMargins(shadowExtent + kPanelPadding, shadowExtent + kPanelPadding,
                              shadowExtent + kPanelPadding, shadowExtent + kPanelPadding);
    panel.setProperty("notexFindPanelCornerRadius",
                      cornerRadius(*qApp, CornerRadiusRole::FindPanel));
    panel.setProperty("notexFindPanelBackgroundColor", appearance.background);
    panel.setProperty("notexFindPanelBorderColor", appearance.border);
    panel.setProperty("notexFindPanelBorderEnabled", appearance.borderEnabled);
    panel.setProperty("notexFindPanelBorderWidth", appearance.borderWidth);
    panel.setProperty("notexFindPanelFieldBorderColor", appearance.fieldBorder);
    panel.setProperty("notexFindPanelFieldFocusBorderColor", appearance.fieldFocusBorder);
    panel.setProperty("notexFindPanelFieldBorderEnabled", appearance.fieldBorderEnabled);
    panel.setProperty("notexFindPanelFieldBorderWidth", appearance.fieldBorderWidth);
    panel.setProperty("notexFindPanelShadowExtent", shadowExtent);
    panel.setProperty("notexFindPanelShadowColor", appearance.shadowColor);
    panel.setProperty("notexFindPanelShadowIntensity", appearance.shadowIntensity);
    panel.setProperty("notexFindPanelFieldShadowEnabled", appearance.fieldShadowEnabled);
    panel.setProperty("notexFindPanelFieldShadowWidth", appearance.fieldShadowWidth);
    panel.setProperty("notexFindPanelFieldShadowColor", appearance.fieldShadowColor);
    panel.setProperty("notexFindPanelFieldShadowIntensity", appearance.fieldShadowIntensity);
    QString rules;
    for (FindPanelLineEdit* field : fields) {
        const auto role =
            static_cast<CornerRadiusRole>(field->property("notexInputCornerRadiusRole").toInt());
        rules += inputPanelFieldStyle(QStringLiteral("QLineEdit#") + field->objectName(),
                                      appearance, cornerRadius(*qApp, role));
    }
    // При смене шрифта приложения Qt обновляет наследуемый шрифт styled-панели
    // только после повторного применения стиля.
    if (panel.styleSheet() != rules || panel.font() != QApplication::font())
        panel.setStyleSheet(rules);
    for (FindPanelLineEdit* field : fields) {
        field->setFont(appearance.fieldFont);
        field->setHintAppearance(appearance.placeholderFont, appearance.placeholder);
        applyInputPanelFieldSelection(*field, appearance);
        field->setMinimumHeight(inputPanelFieldHeight(appearance));
    }
    return shadowExtent;
}

void paintInputPanel(QPainter& painter, const QWidget& panel, const QRect& surfaceRect,
                     const int shadowExtent, const QList<FindPanelLineEdit*>& fields) {
    const QRectF surface(surfaceRect);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    const FindPanelAppearance appearance = findPanelAppearance(*qApp);
    const qreal radius = cornerRadius(*qApp, CornerRadiusRole::FindPanel);
    if (appearance.shadowEnabled && appearance.shadowIntensity > 0) {
        for (int spread = shadowExtent; spread >= 1; --spread) {
            QColor shadow = appearance.shadowColor;
            const int alpha =
                qRound((5.0 + 11.0 * (shadowExtent - spread) / std::max(1, shadowExtent - 1)) *
                       appearance.shadowIntensity / 100.0);
            shadow.setAlpha(alpha);
            painter.setBrush(shadow);
            painter.drawRoundedRect(surface.adjusted(-spread, -spread, spread, spread),
                                    radius + spread, radius + spread);
        }
    }
    painter.setBrush(appearance.background);
    painter.drawRoundedRect(surface, radius, radius);
    if (appearance.fieldShadowEnabled && appearance.fieldShadowIntensity > 0 &&
        appearance.fieldShadowColor.alpha() > 0) {
        QPainterPath interior;
        interior.addRoundedRect(surface, radius, radius);
        painter.save();
        painter.setClipPath(interior);
        for (FindPanelLineEdit* field : fields) {
            if (!field->isVisible()) {
                continue;
            }
            const auto role = static_cast<CornerRadiusRole>(
                field->property("notexInputCornerRadiusRole").toInt());
            paintInputPanelFieldShadow(painter,
                                       QRectF(QRect(field->mapTo(&panel, QPoint()), field->size())),
                                       cornerRadius(*qApp, role), appearance);
        }
        painter.restore();
    }
    if (appearance.borderEnabled) {
        const qreal borderWidth = appearance.borderWidth;
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(appearance.border, borderWidth));
        const qreal borderRadius = std::max(0.0, radius - borderWidth / 2.0);
        painter.drawRoundedRect(surface.adjusted(borderWidth / 2.0, borderWidth / 2.0,
                                                 -borderWidth / 2.0, -borderWidth / 2.0),
                                borderRadius, borderRadius);
    }
}
} // namespace notex::ui
