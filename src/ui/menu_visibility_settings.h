#pragma once

#include <QList>
#include <QStringList>
#include <QVariantMap>

class QApplication;

namespace notex::ui {

enum class MenuSurface { CommandBar, EditorContextMenu };

inline constexpr char kMenuVisibilityProperty[] = "notexMenuVisibility";
inline constexpr char kMenuSeparatorId[] = "separator";

// Общая видимость команд; горячие клавиши и доступность команды хранятся в QAction окна.
[[nodiscard]] QString menuSurfaceId(MenuSurface surface);
[[nodiscard]] QList<QStringList> menuFunctionGroups(MenuSurface surface);
[[nodiscard]] QStringList defaultMenuFunctionOrder(MenuSurface surface);
[[nodiscard]] bool validMenuFunctionOrder(MenuSurface surface, const QStringList& order);
[[nodiscard]] QStringList menuFunctionOrder(const QApplication& application, MenuSurface surface);
// В готовом меню нет крайних, соседних разделителей и границ пустых групп.
[[nodiscard]] QStringList visibleMenuFunctionOrder(const QApplication& application,
                                                   MenuSurface surface);
bool setMenuFunctionOrder(QApplication& application, MenuSurface surface, const QStringList& order);
[[nodiscard]] bool commandBarHidden(const QApplication& application);
void setCommandBarHidden(QApplication& application, bool hidden);
[[nodiscard]] bool validMenuVisibilityValues(const QVariantMap& values);
[[nodiscard]] QVariantMap menuVisibilityValues(const QApplication& application);
[[nodiscard]] bool menuFunctionVisible(const QApplication& application, MenuSurface surface,
                                       const QString& actionName);
void setMenuFunctionVisible(QApplication& application, MenuSurface surface,
                            const QString& actionName, bool visible);
void resetMenuVisibility(QApplication& application);
void showAllMenuFunctions(QApplication& application);

} // namespace notex::ui
