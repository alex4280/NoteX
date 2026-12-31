#include "ui/smooth_scroll.h"

#include "ui/animation_settings.h"
#include "ui/settings_appearance.h"
#include "ui/settings_controls.h"
#include <QApplication>
#include <QCoreApplication>
#include <QFormLayout>
#include <QLabel>
#include <QSet>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace notex::ui {
namespace {
QString text(const char* value) { return QCoreApplication::translate("SmoothScroll", value); }

} // namespace

const QList<ScrollProfile>& scrollProfiles() {
    static const auto profiles = [] {
        QList<ScrollProfile> result;
        const auto add = [&](const char* id, const char* label,
                             Qt::Orientations directions = Qt::Vertical | Qt::Horizontal) {
            result.append({QString::fromLatin1(id), text(label), directions});
        };
        add("editor", "Текст документа");
        add("documentTabs", "Вкладки документов", Qt::Horizontal);
        add("settingsCategories", "Категории настроек слева", Qt::Vertical);
        add("settingsGeneralAppearancePage", "Настройки → Внешний вид");
        add("settingsAppearancePage", "Настройки → Для разработчиков");
        add("settingsEditorPage", "Настройки → Редактор");
        add("settingsFormattingPage", "Настройки → Форматирование");
        add("settingsTabsAndWindowsPage", "Настройки → Вкладки и окна");
        add("settingsInterfacePage", "Настройки → Интерфейс");
        add("searchResults", "Результаты поиска настроек", Qt::Vertical);
        add("fontEditor", "Выбор шрифта");
        add("colorEditor", "Выбор цвета");
        add("settingsChanges", "Список изменений настроек", Qt::Vertical);
        add("scrollSettings", "Настройки → Прокрутка");
        add("messageText", "Сообщения → Текст", Qt::Vertical);
        add("messageCard", "Сообщения → Вся карточка");
        add("documentOptions", "Общая страница параметров документов");
        add("animationTabs", "Анимации → Панель вкладок", Qt::Horizontal);
        add("messageAppearanceTabs", "Сообщения приложения → Панель вкладок", Qt::Horizontal);
        add("menuVisibilityTabs", "Отображение функций → Панель вкладок", Qt::Horizontal);
        add("commandBarOrderList", "Отображение функций → Панель меню");
        add("editorContextMenuOrderList", "Отображение функций → Меню редактора");
        add("statusStatisticsOrderList", "Строка состояния → Курсор и статистика");
        add("statusFormatOrderList", "Строка состояния → Формат и масштаб");
        add("comboLists", "Выпадающие списки настроек");
        add("fontFamilyList", "Выбор шрифта → Список шрифтов");
        add("fontStyleList", "Выбор шрифта → Начертание");
        add("fontHintingList", "Выбор шрифта → Сглаживание");
        add("messageKindComboBox", "Сообщения приложения → Список сообщений");
        add("messageButtonComboBox", "Сообщения приложения → Список кнопок");
        add("contextMenuKindComboBox", "Оформление контекстных меню → Список меню");
        add("animationEasingLists", "Анимации → Списки кривых");
        const std::pair<const char*, const char*> sections[] = {
            {"settingsFontsButton", "Для разработчиков → Шрифты"},
            {"settingsMenuAppearanceButton", "Для разработчиков → Меню настроек"},
            {"settingsTitleBarColorsButton", "Для разработчиков → Цвета панели заголовка"},
            {"settingsCommandBarColorsButton", "Для разработчиков → Панель команд"},
            {"settingsAppearanceColorsButton", "Для разработчиков → Цвета панелей и редактора"},
            {"settingsEditorShadowButton", "Для разработчиков → Тень текстового поля"},
            {"settingsContextMenuAppearanceButton",
             "Для разработчиков → Цвета и тени контекстных меню"},
            {"settingsCornerRadiusButton", "Для разработчиков → Скругления"},
            {"settingsFindPanelAppearanceButton",
             "Для разработчиков → Внешний вид встроенных панелей"},
            {"settingsMessageAppearanceButton", "Для разработчиков → Сообщения приложения"},
            {"settingsNotificationAppearanceButton", "Для разработчиков → Уведомления приложения"},
            {"settingsToolTipAppearanceButton", "Для разработчиков → Всплывающие подсказки"},
            {"settingsAnimationsButton", "Для разработчиков → Анимации"},
            {"settingsMenuVisibilityButton", "Интерфейс → Отображение функций"},
            {"settingsStatusOrderButton", "Интерфейс → Элементы строки состояния"},
        };
        for (const auto& entry : sections)
            result.append(
                {scrollSectionProfile(QString::fromLatin1(entry.first) + QStringLiteral("Section")),
                 text(entry.second)});
        QSet<QString> groups;
        for (const auto& parameter : settingsAppearanceParameters()) {
            if (parameter.group.isEmpty() || groups.contains(parameter.group))
                continue;
            groups.insert(parameter.group);
            result.append({scrollSectionProfile(QStringLiteral("settingsTheme_") + parameter.group +
                                                QStringLiteral("Section")),
                           text("Меню настроек → %1").arg(parameter.group)});
        }
        for (const auto* title :
             {"Вкладки", "Панели", "Меню настроек", "Сообщения", "Наведение", "Qt и курсор"})
            result.append({QStringLiteral("animationPage.") + text(title),
                           text("Анимации → %1").arg(text(title))});
        for (const auto* title : {"Карточка", "Шрифты", "Кнопки", "Фон окна"})
            result.append({QStringLiteral("messageAppearancePage.") + text(title),
                           text("Сообщения приложения → %1").arg(text(title))});
        return result;
    }();
    return profiles;
}

QWidget* createScrollSettingsPage(QWidget* parent, std::function<void()> openAnimations) {
    auto* page = new QWidget(parent);
    page->setObjectName(QStringLiteral("smoothScrollSettingsPage"));
    auto* layout = new QVBoxLayout(page);
    auto* description =
        new QLabel(text("Выберите область. Для каждого направления отдельно "
                        "настраиваются плавность, максимальная длительность и "
                        "расстояние за шаг колеса. Тачпад и перетаскивание ползунка "
                        "сохраняют прямой отклик. Настройки общие для окон текущего запуска."),
                   page);
    description->setWordWrap(true);
    setSettingsTextRole(description, QStringLiteral("Пояснения"));
    layout->addWidget(description);
    for (const auto& profile : scrollProfiles()) {
        auto* section =
            new SettingsSection(profile.label, QStringLiteral("scrollProfile_") + profile.id, page);
        section->setDescription(
            profile.directions == Qt::Horizontal
                ? text("Плавность, длительность и шаг горизонтальной прокрутки колесом.")
            : profile.directions == Qt::Vertical
                ? text("Плавность, длительность и шаг вертикальной прокрутки колесом.")
                : text("Плавность, длительность и шаг прокрутки для каждого направления."));
        section->setContentFactory([section, profile, openAnimations] {
            auto* content = new QWidget(section);
            auto* cards = new QVBoxLayout(content);
            for (const auto direction : {Qt::Vertical, Qt::Horizontal}) {
                if (!profile.directions.testFlag(direction))
                    continue;
                auto* form = addSettingsCard(cards, direction == Qt::Vertical
                                                        ? text("Вертикальная прокрутка")
                                                        : text("Горизонтальная прокрутка"));
                form->setRowWrapPolicy(QFormLayout::WrapAllRows);
                const auto suffix =
                    profile.id + (direction == Qt::Vertical ? QStringLiteral("_vertical")
                                                            : QStringLiteral("_horizontal"));
                auto* enabled = new SettingsSwitch(text("Плавная прокрутка колесом"), content);
                auto* duration = new SettingsSpinBox(content);
                auto* step = new SettingsSpinBox(content);
                enabled->setObjectName(QStringLiteral("scrollEnabled_") + suffix);
                duration->setObjectName(QStringLiteral("scrollDuration_") + suffix);
                step->setObjectName(QStringLiteral("scrollStep_") + suffix);
                duration->setRange(0, 1000);
                duration->setSuffix(text(" мс"));
                step->setRange(10, 600);
                step->setSuffix(text(" px"));
                const auto add = [form](const QString& label, QWidget* field) {
                    field->setAccessibleName(label);
                    form->addRow(label, field);
                };
                enabled->setAccessibleName(text("Плавная прокрутка колесом"));
                form->addRow(enabled);
                installSettingsSwitchWarning(
                    *enabled, *enabled,
                    text("Плавная прокрутка требует включённых анимаций. Нажмите, чтобы открыть "
                         "настройки анимаций."),
                    [] { return !animationsEnabled(*qApp); }, openAnimations);
                add(text("Максимальная длительность прокрутки, мс"), duration);
                add(text("Расстояние за шаг колеса, px"), step);
                const auto refresh = [profile, direction, enabled, duration, step] {
                    const auto settings = scrollSettings(profile.id, direction);
                    const QSignalBlocker a(enabled), b(duration), c(step);
                    enabled->setChecked(settings.enabled);
                    duration->setValue(settings.durationMs);
                    step->setValue(settings.step);
                };
                refresh();
                watchSettings(content, refresh);
                const auto apply = [profile, direction, enabled, duration, step] {
                    setScrollSettings(profile.id, direction,
                                      {enabled->isChecked(), duration->value(), step->value()});
                };
                QObject::connect(enabled, &QCheckBox::toggled, content, apply);
                QObject::connect(duration, &QSpinBox::valueChanged, content, apply);
                QObject::connect(step, &QSpinBox::valueChanged, content, apply);
            }
            auto* reset = new SettingsPushButton(text("Сбросить эту область"), content);
            QObject::connect(reset, &QPushButton::clicked, content, [profile] {
                for (const auto direction : {Qt::Vertical, Qt::Horizontal})
                    if (profile.directions.testFlag(direction))
                        setScrollSettings(profile.id, direction, {});
            });
            addSettingsResetCard(cards, text("Настройки этой области"), reset);
            return content;
        });
        layout->addWidget(section);
    }
    auto* reset = new SettingsPushButton(text("Сбросить всю прокрутку"), page);
    QObject::connect(reset, &QPushButton::clicked, page, [] { resetScrollSettings(); });
    addSettingsResetCard(layout, text("Настройки прокрутки"), reset);
    return page;
}
} // namespace notex::ui
