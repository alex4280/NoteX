#pragma once

#include "ui/corner_radius_settings.h"

#include "ui/application_palette.h"

class QApplication;
class QFont;
class QMenu;

namespace notex::ui {

// Живое оформление каждого меню хранится у QApplication.
struct ContextMenuAppearance final {
    QColor background{245, 245, 245};
    QColor selection{228, 228, 228};
    QColor separator{QStringLiteral("#cdcdcd")};
    bool shadowEnabled = true;
    int shadowWidth = 8;
    QColor shadowColor{0, 0, 0};
    int shadowIntensity = 10;
};

enum class ContextMenuColorPart { Background, Selection, Separator, Shadow };

[[nodiscard]] ContextMenuAppearance
contextMenuAppearance(const QApplication& application, CornerRadiusRole role,
                      ApplicationTheme theme = applicationTheme());
void setContextMenuColor(QApplication& application, CornerRadiusRole role,
                         ContextMenuColorPart part, const QColor& color);
void setContextMenuShadowEnabled(QApplication& application, CornerRadiusRole role, bool enabled);
void setContextMenuShadowWidth(QApplication& application, CornerRadiusRole role, int width);
void setContextMenuShadowIntensity(QApplication& application, CornerRadiusRole role, int intensity);

// Устанавливает единое оформление всплывающих меню и подсказок, сохраняя их штатное поведение.
void installContextMenuStyle(QApplication& application);
// Назначает меню независимые настройки внешней рамки и выделения пунктов.
void setContextMenuCornerRadiusRoles(QMenu& menu, CornerRadiusRole menuRole,
                                     CornerRadiusRole itemRole);
// Обновляет уже созданные меню после изменения соответствующих независимых скруглений.
void refreshContextMenuCornerRadii(QApplication& application);
// Возвращает фактически выбранный визуальный шрифт меню, независимо от шрифта интерфейса.
[[nodiscard]] QFont contextMenuFont(const QApplication& application);
// Применяет выбранный шрифт к тексту меню, сохраняя их геометрию по базовому шрифту.
void setContextMenuFont(QApplication& application, const QFont& font);
// Пока отдельный шрифт не выбран, отключённые пункты используют общий шрифт меню.
[[nodiscard]] QFont inactiveContextMenuFont(const QApplication& application);
void setInactiveContextMenuFont(QApplication& application, const QFont& font);
[[nodiscard]] QColor inactiveContextMenuTextColor(const QApplication& application,
                                                  ApplicationTheme theme = applicationTheme());
void setInactiveContextMenuTextColor(QApplication& application, const QColor& color);
// Цвет меню независим от общего цвета интерфейса и действует также на новые меню.
[[nodiscard]] QColor contextMenuTextColor(const QApplication& application,
                                          ApplicationTheme theme = applicationTheme());
void setContextMenuTextColor(QApplication& application, const QColor& color);
// Шрифт и цвет всплывающих подсказок независимы от остальных групп текста.
[[nodiscard]] QFont toolTipFont(const QApplication& application);
void setToolTipFont(QApplication& application, const QFont& font);
[[nodiscard]] QColor toolTipTextColor(const QApplication& application,
                                      ApplicationTheme theme = applicationTheme());
void setToolTipTextColor(QApplication& application, const QColor& color);

} // namespace notex::ui
