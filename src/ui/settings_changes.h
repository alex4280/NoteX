#pragma once

#include <QJsonObject>
#include <QVariantMap>

class QApplication;
class QFont;
class QWidget;

namespace notex::ui {

class MainWindow;

// Неизменяемый образец исходных настроек для сравнения, без чтения/записи на диск.
// Вызывается до пользовательских изменений; настройки окна добавляются после создания UI.
void initializeSettingsChangeTracking(QApplication& application,
                                      const MainWindow* window = nullptr);
[[nodiscard]] QFont initialInterfaceFont(const QApplication& application);

// Цвета в #AARRGGBB, шрифты с параметрами Qt и OpenType, плоские пути default/current.
[[nodiscard]] QJsonObject settingsDifferences(const QVariantMap& defaults,
                                              const QVariantMap& current);

// Все настройки процесса, включая независимые настройки всех открытых окон и сообщений.
// Документы, пути и введённые поисковые запросы не являются настройками программы.
[[nodiscard]] QJsonObject settingsChanges(const QApplication& application);
QWidget* createSettingsChangesPage(QWidget* parent, const QString& heading = {});
void showSettingsChanges(QWidget* parent);

} // namespace notex::ui
