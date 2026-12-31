#pragma once

#include "ui/application_palette.h"
#include <QFont>
#include <QList>
#include <QVariantMap>

class QApplication;
class QByteArray;
class QWidget;
class QPainter;
class QRectF;

namespace notex::ui {

inline constexpr int kSettingsPathContentGap = 6;

// Один реестр описывает доступные параметры темы, контролы настройки и отчёт.
enum class SettingsAppearanceKind { Color, Number, Toggle, Font };
struct SettingsAppearanceParameter final {
    QString key;
    QString label;
    QString group; // Пустая группа размещает параметр прямо на странице «Меню настроек».
    SettingsAppearanceKind kind;
    QVariant initial;
    int minimum = 0;
    int maximum = 100;
};

[[nodiscard]] const QList<SettingsAppearanceParameter>& settingsAppearanceParameters();
// Цвет хранится отдельно от QFont, но редактируется вместе с ним.
[[nodiscard]] QString settingsAppearanceFontColorKey(const QString& fontKey);
// Цвет с собственным шрифтом ведёт к единственному редактору этого шрифта.
[[nodiscard]] QString settingsAppearanceEditorKey(const SettingsAppearanceParameter& parameter);
[[nodiscard]] QVariant settingsAppearanceValue(const QApplication& application, const QString& key);
[[nodiscard]] QColor settingsAppearanceColor(const QString& key);
[[nodiscard]] int settingsAppearanceNumber(const QString& key);
[[nodiscard]] bool settingsAppearanceToggle(const QString& key);
// Элементы без отдельного переключателя сохраняют стандартное наведение.
[[nodiscard]] bool settingsAppearanceHoverEnabled(const QString& group);
// Отключение рамки сохраняет её цвет и толщину для следующего включения.
[[nodiscard]] int settingsAppearanceBorderWidth(const QString& group);
// Тень рисуется вокруг заданной поверхности, не меняя её видимую геометрию.
void drawSettingsAppearanceShadow(QPainter& painter, const QRectF& bounds, qreal radius,
                                  const QString& group);
[[nodiscard]] QFont settingsAppearanceFont(const QString& group);
void setSettingsAppearanceValue(QApplication& application, const QString& key,
                                const QVariant& value);
void resetSettingsAppearance(QApplication& application, const QString& group = {});
[[nodiscard]] QVariantMap settingsAppearanceValues(const QApplication& application,
                                                   ApplicationTheme theme = applicationTheme());
[[nodiscard]] bool isSettingsAppearanceProperty(const QByteArray& name);
// Итоговый однотонный фон основной области. Невалиден, если требуется
// смешивание с предками окна; непрозрачный результат пригоден для переноса пикселей Qt.
[[nodiscard]] QColor settingsContentBackground();

// Оформляет существующие и вновь открываемые контролы; документы и образцы не меняет.
void applySettingsAppearance(QWidget* root);
void applySettingsPageStyleSheet(QWidget* page);
void installSettingsAppearance(QWidget* root);
[[nodiscard]] QWidget* createSettingsAppearancePage(QWidget* parent);
// Роль задаёт независимую типографику, сохраняя стандартную семантику QWidget.
void setSettingsTextRole(QWidget* widget, const QString& role);

} // namespace notex::ui
