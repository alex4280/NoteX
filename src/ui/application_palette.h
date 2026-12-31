#pragma once

#include <QColor>
#include <QEvent>
#include <QVariantMap>

class QApplication;
class QPalette;

namespace notex::ui {

enum class ApplicationTheme { Light, Dark };
enum class ApplicationThemeMode { System, Light, Dark };

namespace darkPalette {
inline const QColor titleBar{34, 34, 34};
inline const QColor editor{38, 38, 38};
inline const QColor panel{48, 48, 48};
inline const QColor control{54, 54, 54};
inline const QColor hover{64, 64, 64};
inline const QColor selection{76, 76, 76};
inline const QColor border{130, 130, 130};
inline const QColor text{236, 236, 236};
inline const QColor secondaryText{190, 190, 190};
inline const QColor disabledText{156, 156, 156};
inline const QColor accent{204, 204, 204};
inline const QColor currentLine{45, 45, 45};
} // namespace darkPalette

[[nodiscard]] ApplicationTheme applicationTheme();
[[nodiscard]] ApplicationThemeMode applicationThemeMode();
[[nodiscard]] QEvent::Type applicationThemeChangeEvent();
void setApplicationThemeMode(QApplication& application, ApplicationThemeMode mode);
void applyApplicationPalette(QApplication& application);

[[nodiscard]] QColor interfaceTextColor(const QApplication& application, ApplicationTheme theme);
void setInterfaceTextColor(QApplication& application, const QColor& color);

// Цвета светлой темы используют прежние свойства. Тёмные правки принадлежат тому же объекту.
[[nodiscard]] QColor themeColor(const QObject& owner, const QByteArray& key, const QColor& light,
                                const QColor& dark, ApplicationTheme theme = applicationTheme());
void setThemeColor(QObject& owner, const QByteArray& key, const QColor& color,
                   const QColor& darkDefault, const QByteArray& changeProperty = {});

// Числа, переключатели и шрифты остаются общими. Цвета вложенных групп зависят от темы.
[[nodiscard]] QVariantMap themeAppearanceValues(const QObject& owner, const QByteArray& property,
                                                const QVariantMap& darkDefaults,
                                                ApplicationTheme theme = applicationTheme());
void setThemeAppearanceValues(QObject& owner, const QByteArray& property, const QVariantMap& values,
                              const QVariantMap& darkDefaults);
void restoreDarkThemeColors(QObject& owner, const QVariantMap& changes);
[[nodiscard]] QVariantMap darkThemeColorChanges(const QObject& owner);

// Меняет цвет доступного текста, сохраняя фон, выделение и вид отключённых элементов.
void setPaletteTextColor(QPalette& palette, const QColor& color);

} // namespace notex::ui
