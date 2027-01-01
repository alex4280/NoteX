#include "ui/context_menu_style.h"

#include "ui/rounded_surface_paint.h"
#include "ui/settings_appearance.h"

#include "ui/animation_settings.h"
#include "ui/application_palette.h"
#include "ui/corner_radius_settings.h"
#include "ui/hover_delay.h"

#include "ui/logical_pixel_font.h"
#include "ui/notification_appearance_settings.h"

#include "ui/smooth_scroll.h"
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDynamicPropertyChangeEvent>
#include <QEvent>
#include <QFont>
#include <QFontMetricsF>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QProxyStyle>
#include <QStyleOptionMenuItem>
#include <QTabBar>
#include <QVariant>
#include <QWidget>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace notex::ui {

namespace {

constexpr int kMenuShadowExtent = 8;
constexpr int kMenuIconExtent = 18;
constexpr int kMenuIconColumnPadding = 4;
constexpr int kMenuIconColumnWidth = kMenuIconExtent + kMenuIconColumnPadding;
constexpr int kDefaultMenuFontPixelSize = 14;
constexpr qreal kMenuCornerRadius = 9.0;
constexpr qreal kMenuBorderWidth = 1.0;
constexpr int kItemHorizontalInset = 6;
constexpr int kItemVerticalInset = 2;
constexpr qreal kItemCornerRadius = 6.0;
constexpr int kSeparatorHeight = 9;
constexpr int kMenuVerticalMargin = 5;
constexpr int kMenuIconLeadingMargin = 15;
constexpr int kSeparatorHorizontalInset = kMenuIconLeadingMargin;
constexpr int kItemContentPadding = kMenuIconLeadingMargin - kItemHorizontalInset;
constexpr int kItemColumnSpacing = kMenuIconLeadingMargin - 2;
constexpr int kShortcutSpacing = kMenuIconLeadingMargin * 2;
constexpr int kMenuWidthExpansion = 35;
constexpr int kFusionMenuWidthCompensation = 6;
constexpr int kSymmetricContentMargin = kItemHorizontalInset + kItemContentPadding;
constexpr int kStatusBulletOuterMargin = kSymmetricContentMargin;
constexpr int kStatusBulletDiameter = 6;
constexpr int kStatusBulletRadius = kStatusBulletDiameter / 2;
constexpr int kStatusBulletTextSpacing = (kStatusBulletOuterMargin + 1) / 2;
constexpr int kStatusBulletTextLeadingMargin =
    kStatusBulletOuterMargin + kStatusBulletDiameter + kStatusBulletTextSpacing;
constexpr int kStatusBulletCenterMargin = kStatusBulletOuterMargin + kStatusBulletRadius;
constexpr int kAdaptiveCheckSpacing = 8;
// Край сглаженной линии выступает на 1 px за геометрию пера.
constexpr int kAdaptiveCheckInkOffset = 1;
constexpr int kAdaptiveCheckTextInset = 3 * kAdaptiveCheckSpacing + kAdaptiveCheckInkOffset;
constexpr int kItemScaleNumerator = 3;
constexpr int kItemScaleDenominator = 2;
constexpr std::array<int, kMenuShadowExtent> kShadowAlphaBySpread{2, 2, 2, 3, 3, 4, 4, 5};
constexpr int kToolTipContentPadding = 6;
constexpr std::array<int, 6> kToolTipShadowAlphaBySpread{5, 6, 7, 9, 12, 16};
const QColor kMenuBorderColor(QStringLiteral("#d8d8d8"));
constexpr auto kStyleInstalledProperty = "notexContextMenuStyleInstalled";
constexpr auto kMenuFontProperty = "notexContextMenuFont";
constexpr auto kInactiveMenuFontProperty = "notexInactiveContextMenuFont";
constexpr auto kInactiveMenuTextColorProperty = "notexInactiveContextMenuTextColor";
constexpr auto kMenuTextColorProperty = "notexContextMenuTextColor";
constexpr auto kMenuLayoutFontProperty = "notexContextMenuLayoutFont";
constexpr auto kToolTipFontProperty = "notexToolTipFont";
constexpr auto kToolTipTextColorProperty = "notexToolTipTextColor";
constexpr auto kMenuShortcutWidthProperty = "notexMenuShortcutColumnWidth";
constexpr auto kDefaultMenuShortcutWidthProperty = "notexDefaultMenuShortcutColumnWidth";
constexpr auto kMenuLayoutShortcutWidthProperty = "notexMenuLayoutShortcutColumnWidth";
constexpr auto kSymmetricTextMarginsProperty = "notexSymmetricTextMargins";
constexpr auto kMenuCornerRadiusRoleProperty = "notexMenuCornerRadiusRole";
constexpr auto kMenuItemCornerRadiusRoleProperty = "notexMenuItemCornerRadiusRole";

[[nodiscard]] QByteArray appearancePropertyName(const CornerRadiusRole role, const char* field) {
    return QByteArray("notexContextMenuAppearance_") + QByteArray::number(static_cast<int>(role)) +
           '_' + field;
}

[[nodiscard]] bool isMenuWidget(const QWidget* widget) {
    return qobject_cast<const QMenu*>(widget) != nullptr;
}

[[nodiscard]] bool cornerRadiusSettingApplies(const QMenu& menu) {
    for (const QObject* ancestor = menu.parent(); ancestor; ancestor = ancestor->parent()) {
        if (qobject_cast<const QDialog*>(ancestor) ||
            ancestor->objectName() == QStringLiteral("settingsPage") ||
            ancestor->property("notexSettingsHeaderControl").toBool()) {
            return false;
        }
    }
    return true;
}

bool isInSettings(const QWidget* widget) {
    for (const QObject* ancestor = widget; ancestor; ancestor = ancestor->parent())
        if (ancestor->objectName() == QStringLiteral("settingsPage") ||
            ancestor->property("notexSettingsHeaderControl").toBool())
            return true;
    return false;
}

[[nodiscard]] bool belongsToCommandBar(const QMenu& menu) {
    for (const QObject* ancestor = menu.parent(); ancestor; ancestor = ancestor->parent()) {
        if (ancestor->objectName() == QStringLiteral("applicationCommandBar") ||
            ancestor->objectName() == QStringLiteral("qt_toolbar_ext_button")) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] std::optional<CornerRadiusRole> menuRole(const QMenu& menu, const char* propertyName,
                                                       const CornerRadiusRole overflowRole) {
    const QVariant value = menu.property(propertyName);
    if (value.isValid() && isValidCornerRadiusRole(value.toInt())) {
        return static_cast<CornerRadiusRole>(value.toInt());
    }
    if (belongsToCommandBar(menu)) {
        return overflowRole;
    }
    return std::nullopt;
}

[[nodiscard]] qreal menuCornerRadius(const QWidget* widget) {
    if (isInSettings(widget))
        return settingsAppearanceNumber(QStringLiteral("Меню полей.radius"));
    const auto* menu = qobject_cast<const QMenu*>(widget);
    if (!menu || !cornerRadiusSettingApplies(*menu)) {
        return kMenuCornerRadius;
    }
    const auto role =
        menuRole(*menu, kMenuCornerRadiusRoleProperty, CornerRadiusRole::CommandOverflowMenu);
    return role ? cornerRadius(*qApp, *role) : kMenuCornerRadius;
}

[[nodiscard]] qreal menuItemCornerRadius(const QWidget* widget) {
    if (isInSettings(widget))
        return settingsAppearanceNumber(QStringLiteral("Меню полей.itemRadius"));
    const auto* menu = qobject_cast<const QMenu*>(widget);
    if (!menu || !cornerRadiusSettingApplies(*menu)) {
        return kItemCornerRadius;
    }
    const auto role = menuRole(*menu, kMenuItemCornerRadiusRoleProperty,
                               CornerRadiusRole::CommandOverflowMenuItem);
    return role ? cornerRadius(*qApp, *role) : kItemCornerRadius;
}

[[nodiscard]] std::optional<CornerRadiusRole> appearanceRole(const QWidget* widget) {
    const auto* menu = qobject_cast<const QMenu*>(widget);
    if (!menu || !cornerRadiusSettingApplies(*menu)) {
        return std::nullopt;
    }
    const auto role =
        menuRole(*menu, kMenuCornerRadiusRoleProperty, CornerRadiusRole::CommandOverflowMenu);
    if (!role || *role < CornerRadiusRole::TabListMenu ||
        *role > CornerRadiusRole::FindFilterMenu) {
        return std::nullopt;
    }
    return role;
}

ContextMenuAppearance darkContextMenuAppearance() {
    ContextMenuAppearance appearance;
    appearance.background = darkPalette::panel;
    appearance.selection = darkPalette::selection;
    appearance.separator = darkPalette::border;
    return appearance;
}

[[nodiscard]] ContextMenuAppearance appearanceForWidget(const QWidget* widget) {
    if (isInSettings(widget)) {
        ContextMenuAppearance result;
        result.background = settingsAppearanceColor(QStringLiteral("Меню полей.background"));
        result.selection = settingsAppearanceColor(QStringLiteral("Меню полей.selected"));
        result.separator = settingsAppearanceColor(QStringLiteral("Меню полей.separator"));
        result.shadowEnabled = settingsAppearanceToggle(QStringLiteral("Меню полей.shadowEnabled"));
        result.shadowWidth = settingsAppearanceNumber(QStringLiteral("Меню полей.shadowWidth"));
        result.shadowColor = settingsAppearanceColor(QStringLiteral("Меню полей.shadowColor"));
        result.shadowIntensity =
            settingsAppearanceNumber(QStringLiteral("Меню полей.shadowIntensity"));
        return result;
    }
    const auto role = appearanceRole(widget);
    if (role)
        return contextMenuAppearance(*qApp, *role);
    return applicationTheme() == ApplicationTheme::Dark ? darkContextMenuAppearance()
                                                        : ContextMenuAppearance{};
}

[[nodiscard]] int shadowExtent(const ContextMenuAppearance& appearance) {
    return appearance.shadowEnabled && appearance.shadowIntensity > 0 ? appearance.shadowWidth : 0;
}

[[nodiscard]] int toolTipShadowExtent(const NotificationSurfaceAppearance& appearance) {
    return appearance.shadowEnabled && appearance.shadowIntensity > 0 ? appearance.shadowWidth : 0;
}

void applyMenuAppearanceProperties(QMenu& menu) {
    const ContextMenuAppearance appearance = appearanceForWidget(&menu);
    QPalette palette = menu.palette();
    palette.setColor(QPalette::Window, appearance.background);
    palette.setColor(QPalette::Base, appearance.background);
    palette.setColor(QPalette::Button, appearance.background);
    palette.setColor(QPalette::Highlight, appearance.selection);
    const bool settings = isInSettings(&menu);
    setPaletteTextColor(palette, settings
                                     ? settingsAppearanceColor(QStringLiteral("Меню полей.text"))
                                     : contextMenuTextColor(*qApp));
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        palette.setColor(
            QPalette::Disabled, role,
            settings ? settingsAppearanceColor(QStringLiteral("Неактивные пункты меню.text"))
                     : inactiveContextMenuTextColor(*qApp));
    }
    palette.setColor(QPalette::HighlightedText,
                     settings ? settingsAppearanceColor(QStringLiteral("Меню полей.selectedText"))
                              : palette.color(QPalette::Text));
    menu.setPalette(palette);
    menu.setProperty("notexMenuBackgroundColor", appearance.background);
    menu.setProperty("notexMenuSelectionColor", appearance.selection);
    menu.setProperty("notexMenuSeparatorColor", appearance.separator);
    menu.setProperty("notexMenuShadowExtent", shadowExtent(appearance));
    menu.setProperty("notexMenuShadowEnabled", appearance.shadowEnabled);
    menu.setProperty("notexMenuShadowColor", appearance.shadowColor);
    menu.setProperty("notexMenuShadowIntensity", appearance.shadowIntensity);
}

void refreshMenuAppearances(QApplication& application) {
    for (QWidget* widget : application.allWidgets()) {
        if (auto* menu = qobject_cast<QMenu*>(widget)) {
            applyMenuAppearanceProperties(*menu);
            menu->updateGeometry();
            if (menu->isVisible()) {
                menu->adjustSize();
            }
            menu->update();
        }
    }
}

void applyMenuCornerRadiusProperties(QMenu& menu) {
    menu.setProperty("notexCornerRadiusSettingApplies", cornerRadiusSettingApplies(menu));
    menu.setProperty("notexMenuCornerRadius", menuCornerRadius(&menu));
    menu.setProperty("notexMenuItemCornerRadius", menuItemCornerRadius(&menu));
}

[[nodiscard]] bool isToolTipWidget(const QWidget* widget) {
    return widget && widget->windowType() == Qt::ToolTip;
}

[[nodiscard]] int scaleMenuItemDimension(const int value) {
    return (value * kItemScaleNumerator + kItemScaleDenominator - 1) / kItemScaleDenominator;
}

[[nodiscard]] QFont menuLayoutFont() {
    const QVariant layoutFont = qApp->property(kMenuLayoutFontProperty);
    return toLogicalPixelFont(layoutFont.canConvert<QFont>() ? layoutFont.value<QFont>()
                                                             : qApp->font("QMenu"));
}

[[nodiscard]] QFont menuVisualFont() {
    const QVariant visualFont = qApp->property(kMenuFontProperty);
    return visualFont.canConvert<QFont>() ? visualFont.value<QFont>() : menuLayoutFont();
}

[[nodiscard]] QFont menuItemVisualFont(const QWidget* widget, bool enabled) {
    if (isInSettings(widget))
        return settingsAppearanceFont(enabled ? QStringLiteral("Меню полей")
                                              : QStringLiteral("Неактивные пункты меню"));
    const char* property = enabled ? "notexMenuVisualFont" : "notexMenuInactiveVisualFont";
    const auto font = widget ? widget->property(property) : QVariant{};
    return font.canConvert<QFont>() ? font.value<QFont>()
                                    : (enabled ? menuVisualFont() : inactiveContextMenuFont(*qApp));
}

[[nodiscard]] QFont toolTipVisualFont() {
    const QVariant visualFont = qApp->property(kToolTipFontProperty);
    return visualFont.canConvert<QFont>() ? visualFont.value<QFont>()
                                          : toLogicalPixelFont(qApp->font("QTipLabel"));
}

[[nodiscard]] QColor toolTipVisualTextColor() {
    const QVariant color = qApp->property(kToolTipTextColorProperty);
    return color.canConvert<QColor>() ? color.value<QColor>()
                                      : qApp->palette().color(QPalette::ToolTipText);
}

[[nodiscard]] QString shortcutTextForAction(const QAction& action) {
    const QString shortcut = action.shortcut().toString(QKeySequence::NativeText);
    if (!shortcut.isEmpty()) {
        return shortcut;
    }

    const int tabIndex = action.text().indexOf(QLatin1Char('\t'));
    return tabIndex >= 0 ? action.text().mid(tabIndex + 1) : QString();
}

[[nodiscard]] int menuShortcutColumnWidth(const QMenu& menu, const QFont& font) {
    const QFontMetricsF metrics(font);
    int width = 0;
    for (const QAction* action : menu.actions()) {
        if (!action || action->isSeparator()) {
            continue;
        }
        width = std::max(width, qCeil(metrics.horizontalAdvance(shortcutTextForAction(*action))));
    }
    return width;
}

void invalidateMenuShortcutColumnWidths(QMenu& menu) {
    menu.setProperty(kMenuShortcutWidthProperty, QVariant());
    menu.setProperty(kDefaultMenuShortcutWidthProperty, QVariant());
    menu.setProperty(kMenuLayoutShortcutWidthProperty, QVariant());
}

[[nodiscard]] int cachedMenuShortcutColumnWidth(const QMenu& menu, const QFont& font) {
    const char* propertyName =
        font.bold() ? kDefaultMenuShortcutWidthProperty : kMenuShortcutWidthProperty;
    const QVariant cachedWidth = menu.property(propertyName);
    if (cachedWidth.isValid()) {
        return cachedWidth.toInt();
    }

    auto activeFont = menuVisualFont();
    auto inactiveFont = inactiveContextMenuFont(*qApp);
    if (font.bold()) {
        activeFont.setBold(true);
        inactiveFont.setBold(true);
    }
    const int width = std::max(menuShortcutColumnWidth(menu, activeFont),
                               menuShortcutColumnWidth(menu, inactiveFont));
    const_cast<QMenu&>(menu).setProperty(propertyName, width);
    return width;
}

[[nodiscard]] int cachedMenuLayoutShortcutColumnWidth(const QMenu& menu) {
    const QVariant cachedWidth = menu.property(kMenuLayoutShortcutWidthProperty);
    if (cachedWidth.isValid()) {
        return cachedWidth.toInt();
    }

    const int width = menuShortcutColumnWidth(menu, menuLayoutFont());
    const_cast<QMenu&>(menu).setProperty(kMenuLayoutShortcutWidthProperty, width);
    return width;
}

[[nodiscard]] QFont defaultMenuFont() { return defaultSegoeFont(kDefaultMenuFontPixelSize); }

// Центрируем основную высоту букв по первой заглавной букве команды.
// Нижние выносы р/у не должны поднимать весь текст; метрики не учитывают хинтинг.
void drawCapCenteredText(QPainter& painter, const QRect& rect, const QString& text) {
    const qreal dpr = painter.device()->devicePixelRatioF();
    const QRectF bounds = QFontMetricsF(painter.font()).boundingRect(text);
    constexpr qreal padding = 4.0;
    const QPointF origin(std::ceil((padding - bounds.left()) * dpr) / dpr,
                         std::ceil((padding - bounds.top()) * dpr) / dpr);
    QImage raster(QSize(std::max(1, qCeil((origin.x() + bounds.right() + padding) * dpr)),
                        std::max(1, qCeil((origin.y() + bounds.bottom() + padding) * dpr))),
                  QImage::Format_ARGB32_Premultiplied);
    raster.setDevicePixelRatio(dpr);
    raster.fill(Qt::transparent);
    QPainter textPainter(&raster);
    textPainter.setFont(painter.font());
    textPainter.setPen(painter.pen());
    textPainter.drawText(origin, text.left(1));
    textPainter.end();

    int top = raster.height();
    int bottom = -1;
    for (int y = 0; y < raster.height(); ++y) {
        const auto* pixels = reinterpret_cast<const QRgb*>(raster.constScanLine(y));
        for (int x = 0; x < raster.width(); ++x) {
            if (qAlpha(pixels[x]) > 0) {
                top = std::min(top, y);
                bottom = y;
                break;
            }
        }
    }
    if (bottom < top) {
        return;
    }
    const qreal capitalCenter = (top + bottom + 1) / 2.0;
    raster.fill(Qt::transparent);
    QPainter commandPainter(&raster);
    commandPainter.setFont(painter.font());
    commandPainter.setPen(painter.pen());
    commandPainter.drawText(origin, text);
    commandPainter.end();
    // При дробном масштабе края выделения содержат неполные пиксели сглаживания.
    const qreal selectionCenter =
        (std::ceil(rect.top() * dpr) + std::floor((rect.bottom() + 1) * dpr)) / 2.0;
    const QPointF position(std::round(rect.left() * dpr) / dpr - origin.x(),
                           std::round(selectionCenter - capitalCenter) / dpr);
    painter.drawImage(position, raster);
}

void applyMenuFonts(QMenu& menu) {
    const QFont layoutFont = menuLayoutFont();
    const QFont visualFont = menuVisualFont();
    menu.setFont(layoutFont);
    menu.setProperty("notexMenuLayoutFont", layoutFont);
    menu.setProperty("notexMenuVisualFont", visualFont);
    menu.setProperty("notexMenuInactiveVisualFont", inactiveContextMenuFont(*qApp));
    menu.setProperty("notexMenuGeometryLockedToLayoutFont",
                     !menu.property(kSymmetricTextMarginsProperty).toBool());
    invalidateMenuShortcutColumnWidths(menu);
}

void refreshMenuFonts() {
    for (QWidget* widget : QApplication::allWidgets()) {
        if (auto* menu = qobject_cast<QMenu*>(widget)) {
            applyMenuFonts(*menu);
            QEvent visualFontChange(QEvent::FontChange);
            QApplication::sendEvent(menu, &visualFontChange);
            menu->updateGeometry();
            menu->update();
        }
    }
}

void configureToolTip(QWidget& toolTip) {
    const auto appearance = toolTipAppearance(*qApp).panel;
    const int extent = toolTipShadowExtent(appearance);
    toolTip.setWindowFlag(Qt::FramelessWindowHint, true);
    toolTip.setWindowFlag(Qt::NoDropShadowWindowHint, true);
    toolTip.setAttribute(Qt::WA_TranslucentBackground);
    toolTip.setAttribute(Qt::WA_NoSystemBackground);
    toolTip.setAutoFillBackground(false);
    toolTip.setFont(toolTipVisualFont());
    if (auto* label = qobject_cast<QLabel*>(&toolTip)) {
        // QTipLabel вычисляет поле только при создании; обновляем его и у открытой подсказки.
        label->setMargin(extent + kToolTipContentPadding);
    }

    QPalette toolTipPalette = toolTip.palette();
    toolTipPalette.setColor(QPalette::Window, appearance.background);
    toolTipPalette.setColor(QPalette::WindowText, toolTipVisualTextColor());
    toolTipPalette.setColor(QPalette::ToolTipBase, appearance.background);
    toolTipPalette.setColor(QPalette::ToolTipText, toolTipVisualTextColor());
    toolTip.setPalette(toolTipPalette);

    toolTip.setProperty("notexToolTipStyled", true);
    toolTip.setProperty("notexToolTipBackgroundColor", appearance.background);
    toolTip.setProperty("notexToolTipBorderEnabled", appearance.borderEnabled);
    toolTip.setProperty("notexToolTipBorderColor", appearance.borderColor);
    toolTip.setProperty("notexToolTipBorderWidth", appearance.borderWidth);
    toolTip.setProperty("notexToolTipShadowExtent", extent);
    toolTip.setProperty("notexToolTipShadowColor", appearance.shadowColor);
    toolTip.setProperty("notexToolTipShadowIntensity", appearance.shadowIntensity);
    toolTip.setProperty("notexToolTipContentPadding", kToolTipContentPadding);
    toolTip.setProperty("notexToolTipCornerRadius", appearance.radius);
}

void refreshToolTipAppearances() {
    for (QWidget* widget : QApplication::allWidgets()) {
        if (isToolTipWidget(widget)) {
            configureToolTip(*widget);
            widget->updateGeometry();
            widget->adjustSize();
            widget->update();
        }
    }
}

void paintToolTipPanel(QPainter& painter, const QRect& rectangle) {
    const auto appearance = toolTipAppearance(*qApp).panel;
    const int extent = toolTipShadowExtent(appearance);
    painter.save();
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(rectangle, Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);

    const QRectF panelRect = QRectF(rectangle).adjusted(extent, extent, -extent, -extent);
    for (int spread = extent; spread >= 1; --spread) {
        const int index = qRound((extent - spread) * 5.0 / std::max(1, extent - 1));
        QColor color = appearance.shadowColor;
        color.setAlphaF(color.alphaF() * kToolTipShadowAlphaBySpread.at(index) / 255.0 *
                        appearance.shadowIntensity / 35.0);
        painter.setBrush(color);
        painter.drawRoundedRect(panelRect.adjusted(-spread, -spread, spread, spread),
                                appearance.radius + spread, appearance.radius + spread);
    }

    painter.setBrush(appearance.background);
    painter.drawRoundedRect(panelRect, appearance.radius, appearance.radius);
    if (appearance.borderEnabled) {
        QPainterPath border;
        border.setFillRule(Qt::OddEvenFill);
        border.addRoundedRect(panelRect, appearance.radius, appearance.radius);
        const qreal width = appearance.borderWidth;
        const qreal innerRadius = std::max(0.0, appearance.radius - width);
        border.addRoundedRect(panelRect.adjusted(width, width, -width, -width), innerRadius,
                              innerRadius);
        painter.fillPath(border, appearance.borderColor);
    }
    painter.restore();
}

class ContextMenuStyle final : public QProxyStyle {
  public:
    using QProxyStyle::QProxyStyle;

    void polish(QWidget* widget) override {
        QProxyStyle::polish(widget);

        if (isToolTipWidget(widget)) {
            configureToolTip(*widget);
        }

        auto* menu = qobject_cast<QMenu*>(widget);
        if (!menu) {
            return;
        }

        applyMenuFonts(*menu);
        // Windows 11 style добавляет QMenu отдельную тень со смещением вправо и вниз.
        // NoteX рисует собственную равномерную тень, поэтому системный эффект здесь не нужен.
        menu->setGraphicsEffect(nullptr);

        menu->setWindowFlags(menu->windowFlags() | Qt::FramelessWindowHint |
                             Qt::NoDropShadowWindowHint);
        menu->setAttribute(Qt::WA_TranslucentBackground);
        menu->setAttribute(Qt::WA_NoSystemBackground);
        menu->setAutoFillBackground(false);

        menu->setProperty("notexContextMenuStyled", true);
        applyMenuCornerRadiusProperties(*menu);
        applyMenuAppearanceProperties(*menu);
        menu->setProperty("notexMenuShadowIsUniform", true);
        menu->setProperty("notexMenuIconExtent", kMenuIconExtent);
        menu->setProperty("notexMenuItemHeightScale", 1.5);
        menu->setProperty("notexMenuItemWidthScale", 1.0);
        menu->setProperty("notexMenuItemHorizontalInset", kItemHorizontalInset);
        menu->setProperty("notexMenuItemVerticalInset", kItemVerticalInset);
        menu->setProperty("notexMenuContentPadding", kItemContentPadding);
        menu->setProperty("notexMenuIconLeadingMargin", kMenuIconLeadingMargin);
        menu->setProperty("notexMenuIconTextSpacing", kItemColumnSpacing);
        menu->setProperty("notexMenuShortcutSpacing", kShortcutSpacing);
        menu->setProperty("notexMenuSeparatorHorizontalInset", kSeparatorHorizontalInset);
        menu->setProperty("notexMenuSeparatorHeight", kSeparatorHeight);
        menu->setProperty("notexMenuVerticalMargin", kMenuVerticalMargin);
        menu->setProperty("notexMenuWidthExpansion", kMenuWidthExpansion);
        menu->setProperty("notexMenuShortcutsLeftAligned", true);
        if (menu->property(kSymmetricTextMarginsProperty).toBool()) {
            menu->setProperty("notexMenuSymmetricContentMargin", kSymmetricContentMargin);
            menu->setProperty("notexMenuCheckIndicatorSymbol", QString(QChar(0x2022)));
            menu->setProperty("notexMenuCheckIndicatorCenterMargin", kStatusBulletCenterMargin);
            menu->setProperty("notexMenuCheckIndicatorOuterMargin", kStatusBulletOuterMargin);
            menu->setProperty("notexMenuCheckIndicatorDiameter", kStatusBulletDiameter);
            menu->setProperty("notexMenuCheckIndicatorTextSpacing", kStatusBulletTextSpacing);
            menu->setProperty("notexMenuCheckIndicatorTextLeadingMargin",
                              kStatusBulletTextLeadingMargin);
        }
    }

    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == qApp && event->type() == applicationThemeChangeEvent()) {
            refreshMenuAppearances(*qApp);
            refreshToolTipAppearances();
        }
        // Стиль общий для приложения. Меню всех окон обновляем одним обходом.
        if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
            isCornerRadiusProperty(
                static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName()))
            refreshContextMenuCornerRadii(*qApp);
        if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
            isSettingsAppearanceProperty(
                static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName())) {
            for (auto* widget : QApplication::allWidgets())
                if (auto* menu = qobject_cast<QMenu*>(widget); menu && isInSettings(menu)) {
                    applyMenuAppearanceProperties(*menu);
                    applyMenuCornerRadiusProperties(*menu);
                    menu->updateGeometry();
                    menu->update();
                }
        }
        if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
            isToolTipAppearanceProperty(
                static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName())) {
            refreshToolTipAppearances();
        }
        if (event->type() == QEvent::ActionAdded || event->type() == QEvent::ActionChanged ||
            event->type() == QEvent::ActionRemoved) {
            if (auto* menu = qobject_cast<QMenu*>(watched))
                invalidateMenuShortcutColumnWidths(*menu);
        }
        return QProxyStyle::eventFilter(watched, event);
    }

    [[nodiscard]] int pixelMetric(const PixelMetric metric, const QStyleOption* option,
                                  const QWidget* widget) const override {
        if (metric == PM_ToolBarExtensionExtent && widget &&
            widget->objectName() == QStringLiteral("applicationCommandBar")) {
            return widget->property("notexCommandButtonExtent").toInt() +
                   widget->property("notexCommandOverflowRightMargin").toInt();
        }
        if (metric == PM_ToolTipLabelFrameWidth && isToolTipWidget(widget)) {
            return toolTipShadowExtent(toolTipAppearance(*qApp).panel) + kToolTipContentPadding - 1;
        }
        if (isMenuWidget(widget)) {
            if (metric == PM_SmallIconSize) {
                return kMenuIconExtent;
            }
            if (metric == PM_MenuPanelWidth) {
                return shadowExtent(appearanceForWidget(widget));
            }
            if (metric == PM_MenuHMargin) {
                return 0;
            }
            if (metric == PM_MenuVMargin) {
                return isInSettings(widget)
                           ? settingsAppearanceBorderWidth(QStringLiteral("Меню полей")) + 4
                           : kMenuVerticalMargin;
            }
        }
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

    [[nodiscard]] int styleHint(const StyleHint hint, const QStyleOption* option,
                                const QWidget* widget,
                                QStyleHintReturn* returnData = nullptr) const override {
        // QMenu запрашивает прокрутку при создании, до установки свойств самого меню.
        if (hint == SH_Menu_Scrollable && widget && widget->parentWidget() &&
            (widget->parentWidget()->objectName() == QStringLiteral("tabMenuButton") ||
             widget->parentWidget()->property("notexScrollableSubmenus").toBool())) {
            return 1;
        }
        if (hint == SH_UnderlineShortcut && isInSettings(widget))
            return 0;
        if (hint == SH_TabBar_AllowWheelScrolling)
            if (const auto* tabs = qobject_cast<const QTabBar*>(widget);
                tabs && isSmoothTabScrollEvent(*tabs))
                return 1;
        if (hint == SH_Widget_Animation_Duration) {
            return animationDuration(*qApp, AnimationRole::QtWidget);
        }
        if (hint == SH_ToolTip_WakeUpDelay || hint == SH_ToolTip_FallAsleepDelay) {
            return animationTiming(*qApp)
                .value(hint == SH_ToolTip_WakeUpDelay ? QStringLiteral("toolTipWakeUpMs")
                                                      : QStringLiteral("toolTipFallAsleepMs"))
                .toInt();
        }
        if (isToolTipWidget(widget)) {
            if (hint == SH_ToolTip_Mask) {
                // Прямоугольная маска системного стиля обрезала бы скругления и тень.
                return 0;
            }
            if (hint == SH_ToolTipLabel_Opacity) {
                return 255;
            }
        }
        return QProxyStyle::styleHint(hint, option, widget, returnData);
    }

    [[nodiscard]] QSize sizeFromContents(const ContentsType type, const QStyleOption* option,
                                         const QSize& contentsSize,
                                         const QWidget* widget) const override {
        const auto* menuItem = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
        QStyleOptionMenuItem normalizedMenuItem;
        const QStyleOption* baseOption = option;
        if (type == CT_MenuItem && isMenuWidget(widget) && menuItem &&
            !widget->property(kSymmetricTextMarginsProperty).toBool()) {
            // Fusion учитывает фактическую ширину значка, из-за чего меню без значков
            // получали другую боковую геометрию. Собственный макет NoteX всегда резервирует
            // одинаковую колонку и тем самым сохраняет прежние размеры контекстных меню.
            normalizedMenuItem = *menuItem;
            normalizedMenuItem.maxIconWidth = kMenuIconColumnWidth;
            baseOption = &normalizedMenuItem;
        }

        QSize result = QProxyStyle::sizeFromContents(type, baseOption, contentsSize, widget);
        if (type != CT_MenuItem || !isMenuWidget(widget)) {
            return result;
        }

        if (menuItem && menuItem->menuItemType == QStyleOptionMenuItem::Separator) {
            result.setHeight(kSeparatorHeight);
            return result;
        }

        if (menuItem && widget->property(kSymmetricTextMarginsProperty).toBool()) {
            QFont sizingFont = menuItemVisualFont(widget, menuItem->state.testFlag(State_Enabled));
            if (menuItem->menuItemType == QStyleOptionMenuItem::DefaultItem) {
                sizingFont.setBold(true);
            }

            const int tabIndex = menuItem->text.indexOf(QLatin1Char('\t'));
            QString commandText = tabIndex >= 0 ? menuItem->text.left(tabIndex) : menuItem->text;
            // TextShowMnemonic рисует экранированный амперсанд в пути как один символ.
            commandText.replace(QStringLiteral("&&"), QStringLiteral("&"));
            const QFontMetricsF sizingMetrics(sizingFont);
            const int commandWidth = qCeil(sizingMetrics.horizontalAdvance(commandText));
            const auto* menu = qobject_cast<const QMenu*>(widget);
            const int shortcutColumnWidth =
                menu ? cachedMenuShortcutColumnWidth(*menu, sizingFont) : 0;
            // QMenu добавляет после CT_MenuItem колонку по layout-шрифту. Компенсируем только
            // разницу с реально рисуемым шрифтом, чтобы не учитывать хоткеи дважды и не обрезать
            // их.
            const int layoutShortcutColumnWidth =
                menu ? cachedMenuLayoutShortcutColumnWidth(*menu) : 0;
            const int shortcutSectionWidth =
                shortcutColumnWidth > 0 ? std::max(0, kShortcutSpacing + shortcutColumnWidth -
                                                          layoutShortcutColumnWidth)
                                        : 0;
            const bool adaptiveChecks = widget->property("notexMenuAdaptiveCheckColumn").toBool();
            const bool usesStatusBullet = menuItem->icon.isNull() &&
                                          menuItem->checkType != QStyleOptionMenuItem::NotCheckable;
            const bool hasSubmenu = menuItem->menuItemType == QStyleOptionMenuItem::SubMenu;
            const bool submenuAlignedToChecks = hasSubmenu && menuItem->menuHasCheckableItems;
            const int arrowWidth =
                hasSubmenu ? pixelMetric(PM_SmallIconSize, menuItem, widget) + kItemColumnSpacing
                           : 0;
            const int leadingSectionWidth =
                adaptiveChecks
                    ? (widget->property("notexMenuShowCheckColumn").toBool()
                           ? kItemHorizontalInset + kAdaptiveCheckTextInset
                           : kSymmetricContentMargin)
                    : (usesStatusBullet || submenuAlignedToChecks ? kStatusBulletTextLeadingMargin
                                                                  : kSymmetricContentMargin);
            result.setWidth(commandWidth + shortcutSectionWidth + leadingSectionWidth +
                            kSymmetricContentMargin + arrowWidth);
        } else {
            // Убираем дополнительный горизонтальный запас Fusion, чтобы собственное меню
            // NoteX сохранило ширину, зафиксированную до смены базового стиля.
            result.rwidth() += kMenuWidthExpansion - kFusionMenuWidthCompensation;
            if (menuItem &&
                (isInSettings(widget) || appearanceRole(widget) == CornerRadiusRole::TabListMenu ||
                 appearanceRole(widget) == CornerRadiusRole::CommandOverflowMenu ||
                 (!menuItem->state.testFlag(State_Enabled) &&
                  qApp->property(kInactiveMenuFontProperty).isValid()))) {
                // Меню Qt считает ширину по layout-шрифту, а рисуем мы другим шрифтом
                // и с более широкой колонкой значков. Резервируем все видимые колонки.
                QFont font = menuItemVisualFont(widget, menuItem->state.testFlag(State_Enabled));
                if (menuItem->menuItemType == QStyleOptionMenuItem::DefaultItem) {
                    font.setBold(true);
                }
                const QString command = menuItem->text.section(QLatin1Char('\t'), 0, 0);
                const auto* menu = qobject_cast<const QMenu*>(widget);
                const int shortcuts = menu ? cachedMenuShortcutColumnWidth(*menu, font) : 0;
                const int layoutShortcuts = menu ? cachedMenuLayoutShortcutColumnWidth(*menu) : 0;
                const int shortcutSection =
                    shortcuts > 0 ? std::max(0, kShortcutSpacing + shortcuts - layoutShortcuts) : 0;
                const int iconColumn = std::max(menuItem->maxIconWidth, kMenuIconExtent);
                const int arrowSection = menuItem->menuItemType == QStyleOptionMenuItem::SubMenu
                                             ? kMenuIconExtent + kItemColumnSpacing
                                             : 0;
                const int fullWidth = qCeil(QFontMetricsF(font).horizontalAdvance(command)) +
                                      2 * kSymmetricContentMargin + iconColumn +
                                      kItemColumnSpacing + shortcutSection + arrowSection;
                result.setWidth(std::max(result.width(), fullWidth));
            }
        }
        result.setHeight(scaleMenuItemDimension(result.height()));
        if (isInSettings(widget) && menuItem) {
            const int paddingX = settingsAppearanceNumber(QStringLiteral("Меню полей.paddingX"));
            result.rwidth() += 2 * (paddingX - kItemContentPadding);
            result.setHeight(
                qCeil(QFontMetricsF(
                          menuItemVisualFont(widget, menuItem->state.testFlag(State_Enabled)))
                          .height()) +
                2 * settingsAppearanceNumber(QStringLiteral("Меню полей.paddingY")) +
                2 * kItemVerticalInset);
        }
        if (menuItem && !menuItem->state.testFlag(State_Enabled) &&
            qApp->property(kInactiveMenuFontProperty).isValid()) {
            // Отдельный крупный шрифт отключённых пунктов должен помещаться целиком.
            result.setHeight(std::max(
                result.height(), qCeil(QFontMetricsF(menuItemVisualFont(widget, false)).height()) +
                                     2 * kItemVerticalInset));
        }
        return result;
    }

    void drawPrimitive(const PrimitiveElement element, const QStyleOption* option,
                       QPainter* painter, const QWidget* widget) const override {
        if (element == PE_PanelTipLabel && isToolTipWidget(widget) && option && painter) {
            paintToolTipPanel(*painter, option->rect);
            return;
        }
        if (element == PE_FrameMenu && isMenuWidget(widget)) {
            return;
        }
        if (element != PE_PanelMenu || !isMenuWidget(widget) || !option || !painter) {
            paintWithDelayedHover(option, widget, [&](const QStyleOption* visual) {
                QProxyStyle::drawPrimitive(element, visual, painter, widget);
            });
            return;
        }

        painter->save();
        painter->setCompositionMode(QPainter::CompositionMode_Source);
        painter->fillRect(option->rect, Qt::transparent);
        painter->setCompositionMode(QPainter::CompositionMode_SourceOver);
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);

        const ContextMenuAppearance appearance = appearanceForWidget(widget);
        const int extent = shadowExtent(appearance);
        const QRectF panelRect = QRectF(option->rect).adjusted(extent, extent, -extent, -extent);
        const qreal cornerRadius = menuCornerRadius(widget);
        for (int spread = extent; spread >= 1; --spread) {
            const int index = (extent - spread) * kMenuShadowExtent / extent;
            const int alpha =
                qRound(kShadowAlphaBySpread.at(index) * appearance.shadowIntensity / 10.0);
            QColor shadowColor = appearance.shadowColor;
            shadowColor.setAlpha(std::clamp(alpha, 0, 255));
            painter->setBrush(shadowColor);
            painter->drawRoundedRect(panelRect.adjusted(-spread, -spread, spread, spread),
                                     cornerRadius + spread, cornerRadius + spread);
        }

        painter->setBrush(appearance.background);
        painter->drawRoundedRect(panelRect, cornerRadius, cornerRadius);
        painter->setBrush(Qt::NoBrush);
        const qreal borderWidth = isInSettings(widget)
                                      ? settingsAppearanceBorderWidth(QStringLiteral("Меню полей"))
                                      : kMenuBorderWidth;
        const QColor borderColor =
            isInSettings(widget) ? settingsAppearanceColor(QStringLiteral("Меню полей.border"))
            : applicationTheme() == ApplicationTheme::Dark ? darkPalette::border
                                                           : kMenuBorderColor;
        if (borderWidth > 0) {
            painter->setPen(QPen(borderColor, borderWidth));
            const qreal borderRadius = std::max(0.0, cornerRadius - borderWidth / 2.0);
            painter->drawRoundedRect(panelRect.adjusted(borderWidth / 2.0, borderWidth / 2.0,
                                                        -borderWidth / 2.0, -borderWidth / 2.0),
                                     borderRadius, borderRadius);
        }
        painter->restore();
    }

    void drawControl(const ControlElement element, const QStyleOption* option, QPainter* painter,
                     const QWidget* widget) const override {
        const auto* menuItem = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
        if (element != CE_MenuItem || !isMenuWidget(widget) || !menuItem || !painter) {
            paintWithDelayedHover(option, widget, [&](const QStyleOption* visual) {
                QProxyStyle::drawControl(element, visual, painter, widget);
            });
            return;
        }

        if (menuItem->menuItemType == QStyleOptionMenuItem::Separator) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, false);
            painter->setPen(QPen(appearanceForWidget(widget).separator, 1.0));
            const qreal offset = appearanceRole(widget) == CornerRadiusRole::ZoomMenu
                                     ? 1.0 / painter->device()->devicePixelRatioF()
                                     : 0.0;
            const qreal lineY = static_cast<qreal>(menuItem->rect.center().y()) + 0.5 + offset;
            painter->drawLine(QPointF(menuItem->rect.left() + kSeparatorHorizontalInset, lineY),
                              QPointF(menuItem->rect.right() - kSeparatorHorizontalInset, lineY));
            painter->restore();
            return;
        }

        QStyleOptionMenuItem contentOption(*menuItem);
        const bool settings = isInSettings(widget);
        const auto role = appearanceRole(widget);
        contentOption.rect =
            menuItem->rect.adjusted(kItemHorizontalInset, 0, -kItemHorizontalInset, 0);
        if (contentOption.checkType != QStyleOptionMenuItem::NotCheckable &&
            role == CornerRadiusRole::TabListMenu) {
            contentOption.icon = QIcon{};
        }
        if (settings && !menuItem->state.testFlag(State_Enabled)) {
            painter->save();
            painter->setPen(Qt::NoPen);
            painter->setBrush(settingsAppearanceColor(QStringLiteral("Меню полей.disabled")));
            const auto radius = menuItemCornerRadius(widget);
            painter->drawRoundedRect(contentOption.rect, radius, radius);
            painter->restore();
        }
        const bool selected =
            menuItem->state.testFlag(State_Selected) &&
            (!settings || settingsAppearanceHoverEnabled(QStringLiteral("Меню полей")) ||
             !widget->property("notexMenuPointerSelection").toBool());
        if (selected && menuPointerHighlightReady(widget)) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            painter->setBrush(appearanceForWidget(widget).selection);
            const qreal itemCornerRadius = menuItemCornerRadius(widget);
            const QRectF highlight(
                contentOption.rect.adjusted(0, kItemVerticalInset, 0, -kItemVerticalInset));
            painter->drawRoundedRect(highlight, itemCornerRadius, itemCornerRadius);
            if (applicationTheme() == ApplicationTheme::Dark &&
                !widget->property("notexMenuPointerSelection").toBool()) {
                paintRoundedBorder(*painter, highlight, itemCornerRadius, 1, darkPalette::accent,
                                   widget->mapTo(widget->window(), QPoint()));
            }
            painter->restore();
        }

        contentOption.state &= ~(State_Selected | State_MouseOver | State_Sunken | State_HasFocus);
        // applyMenuAppearanceProperties уже задаёт фон палитры меню. Повторная запись
        // отделяла копию палитры и читала все параметры тени для каждой строки.

        const bool enabled = contentOption.state.testFlag(State_Enabled);
        if (settings) {
            const QColor foreground =
                settingsAppearanceColor(!enabled   ? QStringLiteral("Неактивные пункты меню.text")
                                        : selected ? QStringLiteral("Меню полей.selectedText")
                                                   : QStringLiteral("Меню полей.text"));
            setPaletteTextColor(contentOption.palette, foreground);
            contentOption.palette.setColor(QPalette::Disabled, QPalette::ButtonText, foreground);
        }
        const int smallIconSize = pixelMetric(PM_SmallIconSize, &contentOption, widget);
        const bool adaptiveChecks = widget->property("notexMenuAdaptiveCheckColumn").toBool();
        const bool usesStatusBullet =
            widget->property(kSymmetricTextMarginsProperty).toBool() &&
            contentOption.icon.isNull() &&
            contentOption.checkType != QStyleOptionMenuItem::NotCheckable &&
            (!adaptiveChecks || widget->property("notexMenuShowCheckColumn").toBool());
        const bool needsIconColumn =
            !contentOption.icon.isNull() ||
            (!adaptiveChecks && !usesStatusBullet &&
             (contentOption.maxIconWidth > 0 ||
              contentOption.checkType != QStyleOptionMenuItem::NotCheckable));
        const int iconColumnWidth =
            needsIconColumn ? std::max(contentOption.maxIconWidth, smallIconSize) : 0;

        const auto visualItemRect = [&contentOption](const QRect& logicalRect) {
            return QStyle::visualRect(contentOption.direction, contentOption.rect, logicalRect);
        };
        const int contentPadding =
            settings ? settingsAppearanceNumber(QStringLiteral("Меню полей.paddingX"))
                     : kItemContentPadding;
        int leadingEdge = contentOption.rect.left() + contentPadding;
        int trailingEdge = contentOption.rect.right() - contentPadding;
        const bool submenuAlignedToChecks =
            widget->property(kSymmetricTextMarginsProperty).toBool() &&
            contentOption.menuItemType == QStyleOptionMenuItem::SubMenu &&
            contentOption.menuHasCheckableItems && !adaptiveChecks;
        if (usesStatusBullet || submenuAlignedToChecks) {
            leadingEdge = contentOption.rect.left() +
                          (adaptiveChecks ? kAdaptiveCheckTextInset
                                          : kStatusBulletTextLeadingMargin - kItemHorizontalInset);
        }

        QRect logicalIconRect;
        if (iconColumnWidth > 0) {
            logicalIconRect = QRect(leadingEdge, contentOption.rect.top(), iconColumnWidth,
                                    contentOption.rect.height());
            leadingEdge = logicalIconRect.right() + 1 + kItemColumnSpacing;
        }

        QRect logicalArrowRect;
        if (contentOption.menuItemType == QStyleOptionMenuItem::SubMenu) {
            logicalArrowRect = QRect(trailingEdge - smallIconSize + 1, contentOption.rect.top(),
                                     smallIconSize, contentOption.rect.height());
            trailingEdge = logicalArrowRect.left() - kItemColumnSpacing;
        }

        const int tabIndex = contentOption.text.indexOf(QLatin1Char('\t'));
        const QString commandText =
            tabIndex >= 0 ? contentOption.text.left(tabIndex) : contentOption.text;
        const QString shortcutText =
            tabIndex >= 0 ? contentOption.text.mid(tabIndex + 1) : QString();

        QFont itemFont = menuItemVisualFont(widget, enabled);
        if (itemFont.family().isEmpty()) {
            itemFont = contentOption.font;
        }
        if (contentOption.menuItemType == QStyleOptionMenuItem::DefaultItem) {
            itemFont.setBold(true);
        }

        QRect logicalShortcutRect;
        if (!shortcutText.isEmpty()) {
            const int currentShortcutWidth =
                qCeil(QFontMetricsF(itemFont).horizontalAdvance(shortcutText));
            const auto* menu = qobject_cast<const QMenu*>(widget);
            const int shortcutColumnWidth = std::max(
                currentShortcutWidth, menu ? cachedMenuShortcutColumnWidth(*menu, itemFont) : 0);
            logicalShortcutRect =
                QRect(trailingEdge - shortcutColumnWidth + 1, contentOption.rect.top(),
                      shortcutColumnWidth, contentOption.rect.height());
            trailingEdge = logicalShortcutRect.left() - kShortcutSpacing;
        }
        const QRect logicalTextRect(leadingEdge, contentOption.rect.top(),
                                    std::max(0, trailingEdge - leadingEdge + 1),
                                    contentOption.rect.height());

        if (!contentOption.icon.isNull() && !logicalIconRect.isEmpty()) {
            const QIcon::Mode iconMode = !enabled   ? QIcon::Disabled
                                         : selected ? QIcon::Active
                                                    : QIcon::Normal;
            const QIcon::State iconState = contentOption.checked ? QIcon::On : QIcon::Off;
            contentOption.icon.paint(painter, visualItemRect(logicalIconRect), Qt::AlignCenter,
                                     iconMode, iconState);
        } else if (contentOption.checked && !logicalIconRect.isEmpty()) {
            QStyleOptionMenuItem checkOption(contentOption);
            checkOption.rect =
                visualItemRect(logicalIconRect)
                    .adjusted((iconColumnWidth - smallIconSize) / 2,
                              (contentOption.rect.height() - smallIconSize) / 2,
                              -(iconColumnWidth - smallIconSize + 1) / 2,
                              -(contentOption.rect.height() - smallIconSize + 1) / 2);
            checkOption.state.setFlag(State_On, true);
            QProxyStyle::drawPrimitive(PE_IndicatorMenuCheckMark, &checkOption, painter, widget);
        }

        painter->save();
        painter->setFont(itemFont);
        const QPalette::ColorGroup colorGroup = enabled ? QPalette::Active : QPalette::Disabled;
        painter->setPen(contentOption.palette.color(colorGroup, QPalette::ButtonText));
        if (contentOption.checked && usesStatusBullet) {
            painter->setRenderHint(QPainter::Antialiasing);
            const QRect logicalBulletColumn(
                contentOption.rect.left() + kStatusBulletOuterMargin - kItemHorizontalInset +
                    (adaptiveChecks ? kAdaptiveCheckInkOffset : 0),
                contentOption.rect.top(), kStatusBulletDiameter, contentOption.rect.height());
            const QPointF center = QRectF(visualItemRect(logicalBulletColumn)).center();
            if (widget->property("notexMenuUseCheckmarkIndicator").toBool()) {
                painter->setPen(QPen(contentOption.palette.color(colorGroup, QPalette::ButtonText),
                                     1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                painter->drawLine(center + QPointF(-4.0, 0.0), center + QPointF(-1.0, 3.0));
                painter->drawLine(center + QPointF(-1.0, 3.0), center + QPointF(4.0, -3.0));
            } else {
                painter->setBrush(painter->pen().color());
                painter->setPen(Qt::NoPen);
                painter->drawEllipse(center, kStatusBulletRadius, kStatusBulletRadius);
            }
            painter->setPen(contentOption.palette.color(colorGroup, QPalette::ButtonText));
        }
        int textFlags = Qt::AlignVCenter | Qt::TextShowMnemonic | Qt::TextSingleLine;
        if (!styleHint(SH_UnderlineShortcut, &contentOption, widget)) {
            textFlags |= Qt::TextHideMnemonic;
        }
        if (role == CornerRadiusRole::TabContextMenu) {
            drawCapCenteredText(*painter,
                                visualItemRect(logicalTextRect)
                                    .adjusted(0, kItemVerticalInset, 0, -kItemVerticalInset),
                                commandText);
        } else {
            painter->drawText(visualItemRect(logicalTextRect), textFlags | Qt::AlignLeft,
                              commandText);
        }
        if (!shortcutText.isEmpty() && !logicalShortcutRect.isEmpty()) {
            painter->drawText(visualItemRect(logicalShortcutRect), textFlags | Qt::AlignLeft,
                              shortcutText);
        }
        painter->restore();

        if (!logicalArrowRect.isEmpty()) {
            QStyleOptionMenuItem arrowOption(contentOption);
            arrowOption.rect = visualItemRect(logicalArrowRect);
            const PrimitiveElement arrow = contentOption.direction == Qt::RightToLeft
                                               ? PE_IndicatorArrowLeft
                                               : PE_IndicatorArrowRight;
            QProxyStyle::drawPrimitive(arrow, &arrowOption, painter, widget);
        }
    }
    void drawComplexControl(const ComplexControl control, const QStyleOptionComplex* option,
                            QPainter* painter, const QWidget* widget) const override {
        paintWithDelayedHover(option, widget, [&](const QStyleOption* visual) {
            QProxyStyle::drawComplexControl(
                control, static_cast<const QStyleOptionComplex*>(visual), painter, widget);
        });
    }
};

} // namespace

ContextMenuAppearance contextMenuAppearance(const QApplication& application,
                                            const CornerRadiusRole role,
                                            const ApplicationTheme theme) {
    ContextMenuAppearance appearance;
    const auto defaults = darkContextMenuAppearance();
    const auto color = [&application, role, theme](const char* field, const QColor& light,
                                                   const QColor& dark) {
        return themeColor(application, appearancePropertyName(role, field), light, dark, theme);
    };
    appearance.background = color("background", appearance.background, defaults.background);
    appearance.selection = color("selection", appearance.selection, defaults.selection);
    appearance.separator = color("separator", appearance.separator, defaults.separator);
    appearance.shadowColor = color("shadowColor", appearance.shadowColor, defaults.shadowColor);
    const QVariant enabled =
        application.property(appearancePropertyName(role, "shadowEnabled").constData());
    const QVariant width =
        application.property(appearancePropertyName(role, "shadowWidth").constData());
    const QVariant intensity =
        application.property(appearancePropertyName(role, "shadowIntensity").constData());
    if (enabled.isValid()) {
        appearance.shadowEnabled = enabled.toBool();
    }
    if (width.isValid()) {
        appearance.shadowWidth = std::clamp(width.toInt(), 1, 20);
    }
    if (intensity.isValid()) {
        appearance.shadowIntensity = std::clamp(intensity.toInt(), 0, 100);
    }
    return appearance;
}

void setContextMenuColor(QApplication& application, const CornerRadiusRole role,
                         const ContextMenuColorPart part, const QColor& color) {
    if (!color.isValid()) {
        return;
    }
    const char* field = nullptr;
    QColor current;
    QColor darkDefault;
    const auto defaults = darkContextMenuAppearance();
    const ContextMenuAppearance appearance = contextMenuAppearance(application, role);
    switch (part) {
    case ContextMenuColorPart::Background:
        field = "background";
        current = appearance.background;
        darkDefault = defaults.background;
        break;
    case ContextMenuColorPart::Selection:
        field = "selection";
        current = appearance.selection;
        darkDefault = defaults.selection;
        break;
    case ContextMenuColorPart::Separator:
        field = "separator";
        current = appearance.separator;
        darkDefault = defaults.separator;
        break;
    case ContextMenuColorPart::Shadow:
        field = "shadowColor";
        current = appearance.shadowColor;
        darkDefault = defaults.shadowColor;
        break;
    }
    if (current != color) {
        setThemeColor(application, appearancePropertyName(role, field), color, darkDefault);
        refreshMenuAppearances(application);
    }
}

void setContextMenuShadowEnabled(QApplication& application, const CornerRadiusRole role,
                                 const bool enabled) {
    if (contextMenuAppearance(application, role).shadowEnabled != enabled) {
        application.setProperty(appearancePropertyName(role, "shadowEnabled").constData(), enabled);
        refreshMenuAppearances(application);
    }
}

void setContextMenuShadowWidth(QApplication& application, const CornerRadiusRole role,
                               const int width) {
    const int normalized = std::clamp(width, 1, 20);
    if (contextMenuAppearance(application, role).shadowWidth != normalized) {
        application.setProperty(appearancePropertyName(role, "shadowWidth").constData(),
                                normalized);
        refreshMenuAppearances(application);
    }
}

void setContextMenuShadowIntensity(QApplication& application, const CornerRadiusRole role,
                                   const int intensity) {
    const int normalized = std::clamp(intensity, 0, 100);
    if (contextMenuAppearance(application, role).shadowIntensity != normalized) {
        application.setProperty(appearancePropertyName(role, "shadowIntensity").constData(),
                                normalized);
        refreshMenuAppearances(application);
    }
}

void installContextMenuStyle(QApplication& application) {
    initializeAnimationSettings(application);
    installHoverDelay(application);
    initializeCornerRadiusSettings(application);
    if (application.property(kStyleInstalledProperty).toBool()) {
        return;
    }

    const QFont layoutFont = toLogicalPixelFont(application.font("QMenu"));
    const QFont initialToolTipFont = defaultSegoeFont(14);
    application.setProperty(kMenuLayoutFontProperty, layoutFont);
    application.setProperty(kMenuFontProperty, defaultMenuFont());
    application.setProperty(kToolTipFontProperty, initialToolTipFont);
    application.setFont(layoutFont, "QMenu");
    application.setFont(initialToolTipFont, "QTipLabel");
    application.setProperty(kStyleInstalledProperty, true);
    // QProxyStyle без явной базы заново выбирает платформенный стиль. Оборачиваем уже
    // установленный стиль приложения, чтобы собственные меню сохраняли общую основу Fusion.
    application.setStyle(new ContextMenuStyle(application.style()));
    application.installEventFilter(application.style());
}

void setContextMenuCornerRadiusRoles(QMenu& menu, const CornerRadiusRole menuRole,
                                     const CornerRadiusRole itemRole) {
    menu.setProperty(kMenuCornerRadiusRoleProperty, static_cast<int>(menuRole));
    menu.setProperty(kMenuItemCornerRadiusRoleProperty, static_cast<int>(itemRole));
    applyMenuCornerRadiusProperties(menu);
    applyMenuAppearanceProperties(menu);
    menu.update();
}

void refreshContextMenuCornerRadii(QApplication& application) {
    for (QWidget* widget : application.allWidgets()) {
        if (auto* menu = qobject_cast<QMenu*>(widget)) {
            applyMenuCornerRadiusProperties(*menu);
            menu->update();
        }
    }
}

QFont contextMenuFont(const QApplication& application) {
    const QVariant visualFont = application.property(kMenuFontProperty);
    return visualFont.canConvert<QFont>() ? visualFont.value<QFont>()
                                          : toLogicalPixelFont(application.font("QMenu"));
}

QColor contextMenuTextColor(const QApplication& application, const ApplicationTheme theme) {
    return themeColor(application, kMenuTextColorProperty, Qt::black, darkPalette::text, theme);
}

void setContextMenuTextColor(QApplication& application, const QColor& color) {
    if (!color.isValid()) {
        return;
    }
    setThemeColor(application, kMenuTextColorProperty, color, darkPalette::text);
    for (QWidget* widget : QApplication::allWidgets()) {
        if (auto* menu = qobject_cast<QMenu*>(widget)) {
            QPalette menuPalette = menu->palette();
            setPaletteTextColor(menuPalette, color);
            menuPalette.setColor(QPalette::HighlightedText, color);
            menu->setPalette(menuPalette);
            menu->update();
        }
    }
}

void setContextMenuFont(QApplication& application, const QFont& font) {
    application.setProperty(kMenuFontProperty, toLogicalPixelFont(font));
    // Обычные меню сохраняют исходную геометрию. Меню строки состояния пересчитываются отдельно,
    // потому что для них важны точные поля относительно реально нарисованного текста.
    application.setFont(menuLayoutFont(), "QMenu");
    // Qt не видит изменения отдельного визуального шрифта; уведомляем меню явно.
    refreshMenuFonts();
}

QFont inactiveContextMenuFont(const QApplication& application) {
    const auto font = application.property(kInactiveMenuFontProperty);
    return font.canConvert<QFont>() ? font.value<QFont>() : contextMenuFont(application);
}

void setInactiveContextMenuFont(QApplication& application, const QFont& font) {
    application.setProperty(kInactiveMenuFontProperty, toLogicalPixelFont(font));
    refreshMenuFonts();
}

QColor inactiveContextMenuTextColor(const QApplication& application, const ApplicationTheme theme) {
    return themeColor(application, kInactiveMenuTextColorProperty,
                      QColor(QStringLiteral("#707070")), darkPalette::disabledText, theme);
}

void setInactiveContextMenuTextColor(QApplication& application, const QColor& color) {
    if (!color.isValid()) {
        return;
    }
    setThemeColor(application, kInactiveMenuTextColorProperty, color, darkPalette::disabledText);
    for (QWidget* widget : QApplication::allWidgets()) {
        if (auto* menu = qobject_cast<QMenu*>(widget)) {
            applyMenuAppearanceProperties(*menu);
            menu->update();
        }
    }
}

QFont toolTipFont(const QApplication& application) {
    const QVariant visualFont = application.property(kToolTipFontProperty);
    return visualFont.canConvert<QFont>() ? visualFont.value<QFont>()
                                          : toLogicalPixelFont(application.font("QTipLabel"));
}

void setToolTipFont(QApplication& application, const QFont& font) {
    const QFont logicalFont = toLogicalPixelFont(font);
    application.setProperty(kToolTipFontProperty, logicalFont);
    application.setFont(logicalFont, "QTipLabel");
    for (QWidget* widget : QApplication::allWidgets()) {
        if (isToolTipWidget(widget)) {
            configureToolTip(*widget);
            widget->updateGeometry();
            widget->adjustSize();
            widget->update();
        }
    }
}

QColor toolTipTextColor(const QApplication& application, const ApplicationTheme theme) {
    return themeColor(application, kToolTipTextColorProperty, QColor(QStringLiteral("#0a0a0a")),
                      darkPalette::text, theme);
}

void setToolTipTextColor(QApplication& application, const QColor& color) {
    if (!color.isValid()) {
        return;
    }
    setThemeColor(application, kToolTipTextColorProperty, color, darkPalette::text);
    for (QWidget* widget : QApplication::allWidgets()) {
        if (isToolTipWidget(widget)) {
            configureToolTip(*widget);
            widget->update();
        }
    }
}

} // namespace notex::ui
