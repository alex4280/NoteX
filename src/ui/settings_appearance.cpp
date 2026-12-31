#include "ui/settings_appearance.h"

#include "ui/appearance_color_settings.h"
#include "ui/logical_pixel_font.h"
#include "ui/rounded_scroll_bar.h"
#include "ui/rounded_surface_paint.h"
#include "ui/settings_color_button.h"
#include "ui/settings_combo_popup.h"
#include "ui/settings_controls.h"
#include "ui/smooth_scroll.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDynamicPropertyChangeEvent>
#include <QFormLayout>
#include <QGraphicsDropShadowEffect>
#include <QGroupBox>
#include <QHash>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>

#include <algorithm>

namespace notex::ui {
namespace {
constexpr char kProperty[] = "notexSettingsAppearance";
QString text(const char* value) { return QCoreApplication::translate("SettingsAppearance", value); }

QList<SettingsAppearanceParameter> makeParameters() {
    QList<SettingsAppearanceParameter> result;
    constexpr auto results = "Результаты поиска";
    const auto add = [&](const char* group, const char* name, const char* label,
                         SettingsAppearanceKind kind, const QVariant& initial, int min = 0,
                         int max = 100) {
        result.append({QString::fromUtf8(group) + QLatin1Char('.') + QString::fromLatin1(name),
                       text(label), text(group), kind, initial, min, max});
    };
    const auto color = [&](const char* group, const char* name, const char* label,
                           const char* initial) {
        add(group, name, label, SettingsAppearanceKind::Color, QColor(QLatin1String(initial)));
    };
    const auto number = [&](const char* group, const char* name, const char* label, int initial,
                            int min, int max) {
        add(group, name, label, SettingsAppearanceKind::Number, initial, min, max);
    };
    const auto font = [&](const char* group, const char* name = "font",
                          const char* label = "Шрифт") {
        const bool golos = qstrcmp(group, "Поиск") == 0 ||
                           (qstrcmp(group, results) == 0 && qstrcmp(name, "emptyFont") == 0);
        const bool placeholder = qstrcmp(group, "Подсказка поиска") == 0;
        const bool inter = placeholder || qstrcmp(group, "Категории") == 0;
        const bool semibold =
            qstrcmp(group, results) == 0 || qstrcmp(group, "Заголовки карточек") == 0;
        QFont initial;
        if (golos || inter) {
            initial.setFamily(golos ? QStringLiteral("Golos Text") : QStringLiteral("Inter"));
            initial.setPixelSize(14);
            initial.setStyleName(QStringLiteral("Regular"));
            initial.setStyle(QFont::StyleNormal);
            initial.setWeight(QFont::Normal);
            initial.setStretch(QFont::Unstretched);
            initial.setLetterSpacing(QFont::PercentageSpacing, 100.0);
            initial.setWordSpacing(0.0);
            initial.setHintingPreference(placeholder ? QFont::PreferNoHinting
                                                     : QFont::PreferVerticalHinting);
            initial = toLogicalPixelFont(initial);
        } else {
            initial = defaultSegoeFont(14, semibold ? QFont::DemiBold : QFont::Normal);
        }
        add(group, name, label, SettingsAppearanceKind::Font, initial);
    };
    color("Общие", "pageBackground", "Фон страницы", "#fafafa");
    color("Общие", "headerBackground", "Фон заголовка", "#fafafa");
    color("Общие", "navigationBackground", "Фон навигации", "#00a3dfdf");
    color("Общие", "contentBackground", "Фон области содержимого", "#00c51212");
    number("Общие", "marginX", "Отступ страницы слева, px", 10, 0, 48);
    number("Общие", "categoryGap", "От выделений категорий до карточек, px", 16, 0, 48);
    number("Общие", "scrollBarGap", "От карточек до области прокрутки, px", 10, 0, 48);
    number("Общие", "cardSpacing", "Расстояние между карточками, px", 4, 0, 40);
    const auto hover = [&](const char* group, bool initial = true) {
        add(group, "hoverEnabled", "Выделять при наведении", SettingsAppearanceKind::Toggle,
            initial);
    };
    const auto frame = [&](const char* group) {
        add(group, "borderEnabled", "Показывать рамку", SettingsAppearanceKind::Toggle, true);
        add(group, "shadowEnabled", "Показывать тень", SettingsAppearanceKind::Toggle, false);
        color(group, "shadowColor", "Цвет тени", "#000000");
        number(group, "shadowWidth", "Размер тени, px", 6, 0, 20);
        number(group, "shadowIntensity", "Интенсивность тени, %", 15, 0, 100);
    };
    const auto surface = [&](const char* group, const char* background, int radius, int paddingX,
                             int paddingY, bool states = true, const char* foreground = "#1e1e1e",
                             const char* border = "#dcd5e7") {
        color(group, "background", "Фон", background);
        color(group, "text", "Цвет текста", foreground);
        color(group, "border", "Цвет рамки", border);
        number(group, "borderWidth", "Толщина рамки, px", 1, 0, 3);
        frame(group);
        number(group, "radius", "Скругление, px", radius, 0, 40);
        if (qstrcmp(group, "Категории") == 0) {
            number(group, "iconInset", "От левого края выделения до иконки, px", 10, 0, 48);
            number(group, "iconTextGap", "От иконки до названия, px", 10, 0, 48);
            number(group, "textInset", "От названия до правого края выделения, px", 20, 0, 48);
        } else {
            number(group, "paddingX", "Горизонтальные отступы, px", paddingX, 0, 32);
        }
        number(group, "paddingY", "Вертикальные отступы, px", paddingY, 0, 24);
        font(group);
        if (states) {
            hover(group);
            color(group, "hover", "Фон при наведении", "#dfebfc");
            color(group, "selected", "Фон выбранного элемента", "#cfe1fa");
            color(group, "selectedText", "Текст выбранного элемента", "#1e1e1e");
            color(group, "disabled", "Фон отключённого элемента", "#f6f5f8");
            color(group, "disabledText", "Текст отключённого элемента", "#1e1e1e");
        }
    };
    QFont headingFont(QStringLiteral("Golos Text"));
    headingFont.setPixelSize(16);
    headingFont.setStyleName(QStringLiteral("Medium"));
    headingFont.setStyle(QFont::StyleNormal);
    headingFont.setWeight(QFont::Medium);
    headingFont.setStretch(QFont::Unstretched);
    headingFont.setLetterSpacing(QFont::PercentageSpacing, 100.0);
    headingFont.setWordSpacing(0.0);
    headingFont.setHintingPreference(QFont::PreferVerticalHinting);
    add("Заголовок", "font", "Шрифт надписи «Настройки»", SettingsAppearanceKind::Font,
        toLogicalPixelFont(headingFont));
    result.last().group = text("Общие");
    color("Заголовок", "text", "Цвет надписи «Настройки»", "#282828");
    result.last().group = text("Общие");
    surface("Стрелка возврата", "#00000000", 10, 5, 5, true, "#282828", "#000000");
    number("Стрелка возврата", "size", "Размер стрелки, px", 12, 8, 24);
    number("Стрелка возврата", "stroke", "Толщина стрелки, десятые px", 12, 5, 40);
    add("Кнопки окна", "override", "Отдельные цвета в настройках", SettingsAppearanceKind::Toggle,
        true);
    hover("Кнопки окна");
    color("Кнопки окна", "glyph", "Цвет значков", "#282828");
    color("Кнопки окна", "hover", "Фон наведения", "#e8e8e8");
    color("Кнопки окна", "closeHover", "Наведение на закрытие", "#e81123");
    color("Кнопки окна", "closeGlyph", "Значок закрытия при наведении", "#ffffff");
    surface("Поиск", "#ffffff", 12, 10, 2, true, "#1e1e1e", "#e8e8e8");
    color("Поиск", "placeholder", "Цвет подсказки", "#8c8c8c");
    number("Поиск", "height", "Высота поля поиска, px", 34, 24, 44);
    font("Подсказка поиска");
    result.last().group = text("Поиск");
    result.last().label = text("Шрифт подсказки поиска");
    number("Поиск", "maximumWidth", "Предпочтительная ширина, px", 460, 160, 800);
    color("Поиск", "selection", "Выделение текста", "#cfe4ff");
    color("Поиск", "selectionText", "Текст выделения", "#282828");
    color("Поиск", "clearGlyph", "Значок очистки", "#505050");
    color("Поиск", "clearHover", "Выделение крестика очистки поля поиска", "#e4e4e4");
    add("Поиск", "clearHoverEnabled", "Выделять крестик при наведении",
        SettingsAppearanceKind::Toggle, true);
    color("Поиск", "clearPressed", "Крестик: фон при нажатии", "#d0d0d0");
    number("Поиск", "clearRadius", "Крестик: скругление выделения, px", 6, 0, 20);
    number("Поиск", "clearPaddingX", "Крестик: горизонтальные отступы выделения, px", 0, 0, 6);
    number("Поиск", "clearPaddingY", "Крестик: вертикальные отступы выделения, px", 0, 0, 6);
    add("Поиск", "clearBorderEnabled", "Крестик: показывать рамку", SettingsAppearanceKind::Toggle,
        false);
    color("Поиск", "clearBorder", "Крестик: цвет рамки", "#dcd5e7");
    number("Поиск", "clearBorderWidth", "Крестик: толщина рамки, px", 1, 0, 3);
    add("Поиск", "clearShadowEnabled", "Крестик: показывать тень", SettingsAppearanceKind::Toggle,
        false);
    color("Поиск", "clearShadowColor", "Крестик: цвет тени", "#000000");
    number("Поиск", "clearShadowWidth", "Крестик: размер тени, px", 2, 0, 2);
    number("Поиск", "clearShadowIntensity", "Крестик: интенсивность тени, %", 15, 0, 100);
    number("Поиск", "clearGlyphSize", "Крестик: размер значка, px", 8, 4, 12);
    number("Поиск", "clearGlyphStroke", "Крестик: толщина значка, десятые px", 12, 5, 30);
    surface("Категории", "#00000000", 10, 0, 9, true, "#141414", "#c8c8c8");
    surface(results, "#fcfcfc", 15, 20, 16, true, "#323232", "#e8e8e8");
    add(results, "pathFont", "Шрифт пути к настройке", SettingsAppearanceKind::Font,
        defaultSegoeFont(14));
    color(results, "pathText", "Цвет пути к настройке", "#666666");
    add(results, "separatorEnabled", "Показывать разделители", SettingsAppearanceKind::Toggle,
        true);
    add(results, "separatorHideOnHighlight", "Скрывать разделители при выделении",
        SettingsAppearanceKind::Toggle, false);
    color(results, "separator", "Цвет разделителей", "#e8e8e8");
    number(results, "separatorWidth", "Толщина разделителей, px", 1, 0, 3);
    number(results, "separatorInset", "Отступ разделителей от краёв, px", 21, 1, 40);
    number(results, "textGap", "Расстояние между названием и путём, px", 6, 0, 32);
    number(results, "highlightInsetX", "Горизонтальный отступ выделения, px", 7, 0, 32);
    number(results, "highlightInsetY", "Вертикальный отступ выделения, px", 6, 0, 24);
    number(results, "highlightRadius", "Скругление выделения, px", 10, 0, 40);
    color(results, "selectedPathText", "Цвет пути при нажатии", "#828282");
    color(results, "selectedArrow", "Цвет стрелки при нажатии", "#a0a0a0");
    color(results, "arrow", "Цвет стрелок результатов", "#7d7d7d");
    number(results, "arrowSize", "Размер стрелок результатов, px", 8, 4, 16);
    number(results, "arrowStroke", "Толщина стрелок результатов, десятые px", 15, 5, 40);
    number(results, "arrowInset", "Отступ стрелок от правого края, px", 21, 0, 48);
    number(results, "arrowOffsetY", "Смещение стрелок по вертикали, px", 0, -24, 24);
    number(results, "minimumHeight", "Минимальная высота строки, px", 0, 0, 60);
    add(results, "emptyFrameEnabled", "Показывать поле с рамкой", SettingsAppearanceKind::Toggle,
        false);
    font(results, "emptyFont", "Шрифт надписи «Ничего не найдено»");
    color(results, "emptyText", "Цвет надписи «Ничего не найдено»", "#1e1e1e");
    color(results, "emptyBackground", "Фон поля без результатов", "#f6f5f8");
    color(results, "emptyBorder", "Цвет рамки поля без результатов", "#e8e8e8");
    number(results, "emptyBorderWidth", "Толщина рамки поля без результатов, px", 1, 0, 3);
    number(results, "emptyRadius", "Скругление поля без результатов, px", 10, 0, 40);
    number(results, "emptyPaddingX", "Горизонтальные отступы надписи, px", 20, 0, 32);
    number(results, "emptyPaddingY", "Вертикальные отступы надписи, px", 16, 0, 24);
    add(results, "scrollSmooth", "Плавная прокрутка колесом", SettingsAppearanceKind::Toggle, true);
    number(results, "scrollDuration", "Максимальная длительность прокрутки, мс", 200, 0, 1000);
    number(results, "scrollStep", "Расстояние за шаг колеса, px", 100, 10, 600);
    surface("Списки команд", "#00000000", 7, 12, 10);
    for (const auto* group : {"Категории", "Списки команд"}) {
        if (qstrcmp(group, "Категории") != 0)
            number(group, "minimumHeight", "Минимальная высота строки, px", 0, 0, 60);
        number(group, "spacing", "Расстояние между строками, px",
               qstrcmp(group, "Категории") == 0 ? 1 : 2, 0, 16);
    }
    surface("Карточки", "#fafafa", 14, 16, 10, false, "#1e1e1e", "#e4e4e4");
    add("Карточки", "groupTitleFont", "Шрифт заголовка группы", SettingsAppearanceKind::Font,
        defaultSegoeFont(16, QFont::DemiBold));
    color("Карточки", "groupTitleText", "Цвет заголовка группы", "#323232");
    number("Карточки", "groupTitleInset", "Горизонтальный отступ заголовка, px", 0, 0, 48);
    number("Карточки", "groupTitleTop", "Отступ над заголовком, px", 20, 0, 40);
    number("Карточки", "groupTitleBottom", "Расстояние от заголовка до карточки, px", 16, 0, 40);
    add("Карточки", "descriptionFont", "Шрифт пояснений разделов", SettingsAppearanceKind::Font,
        defaultSegoeFont(13));
    color("Карточки", "descriptionText", "Цвет пояснений разделов", "#616161");
    number("Карточки", "descriptionInset", "Дополнительный отступ пояснения сбоку, px", 0, 0, 48);
    number("Карточки", "descriptionGap", "Расстояние между названием и пояснением, px", 11, 0, 24);
    number("Карточки", "rowSpacing", "Расстояние между строками, px", 20, 0, 40);
    add("Карточки", "separatorEnabled", "Показывать разделители строк",
        SettingsAppearanceKind::Toggle, true);
    color("Карточки", "separator", "Цвет разделителей", "#e8e8e8");
    number("Карточки", "separatorWidth", "Толщина разделителей, px", 1, 0, 3);
    number("Карточки", "separatorInset", "Отступ разделителей от краёв, px", 16, 1, 40);
    font("Заголовки карточек");
    color("Заголовки карточек", "text", "Цвет текста", "#323232");
    hover("Заголовки карточек");
    color("Заголовки карточек", "background", "Фон", "#00000000");
    color("Заголовки карточек", "hover", "Фон при наведении", "#f2f2f2");
    color("Заголовки карточек", "focus", "Фон при фокусе с клавиатуры", "#eeeeee");
    color("Заголовки карточек", "disabled", "Фон отключённого элемента", "#f6f5f8");
    color("Заголовки карточек", "disabledText", "Текст отключённого элемента", "#1e1e1e");
    number("Заголовки карточек", "paddingX", "Горизонтальные отступы, px", 20, 0, 32);
    number("Заголовки карточек", "paddingY", "Вертикальные отступы, px", 17, 0, 24);
    color("Заголовки карточек", "arrow", "Цвет стрелки раскрытия", "#7d7d7d");
    number("Заголовки карточек", "arrowSize", "Размер стрелки, px", 8, 4, 16);
    number("Заголовки карточек", "arrowStroke", "Толщина стрелки, десятые px", 15, 5, 40);
    color("Путь настроек", "background", "Фон панели", "#00000000");
    number("Путь настроек", "height", "Высота панели, px", 42, 24, 128);
    color("Путь настроек", "arrow", "Цвет стрелок", "#666666");
    number("Путь настроек", "arrowSize", "Размер стрелок, px", 8, 4, 32);
    number("Путь настроек", "arrowStroke", "Толщина стрелок, десятые px", 14, 5, 40);
    for (const auto& state :
         {qMakePair("current", "Текущий раздел"), qMakePair("previous", "Предыдущие разделы"),
          qMakePair("hovered", "Другой раздел под курсором")}) {
        const QByteArray fontKey = QByteArray(state.first) + "Font";
        const QByteArray colorKey = QByteArray(state.first) + "Text";
        const QByteArray fontLabel = (text(state.second) + text(": шрифт")).toUtf8();
        const QByteArray colorLabel = (text(state.second) + text(": цвет текста")).toUtf8();
        add("Путь настроек", fontKey.constData(), fontLabel.constData(),
            SettingsAppearanceKind::Font, defaultSegoeFont(18, QFont::DemiBold));
        color("Путь настроек", colorKey.constData(), colorLabel.constData(),
              qstrcmp(state.first, "previous") == 0 ? "#666666" : "#1e1e1e");
    }
    font("Названия параметров");
    color("Названия параметров", "text", "Цвет названий", "#1e1e1e");
    font("Пояснения");
    color("Пояснения", "text", "Цвет пояснений и примечаний", "#1e1e1e");
    number("Пояснения", "spacing", "Расстояние вокруг пояснений, px", 0, 0, 16);
    number("Значок предупреждения", "size", "Диаметр значка, px", 16, 8, 28);
    color("Значок предупреждения", "background", "Цвет круга", "#246bd1");
    color("Значок предупреждения", "mark", "Цвет восклицательного знака", "#ffffff");
    number("Карточки", "resetSpacing", "Отступ перед карточкой сброса, px", 10, 0, 48);
    surface("Кнопки", "#eeeeee", 10, 10, 6, true, "#1e1e1e", "#efefef");
    number("Кнопки", "minimumHeight", "Минимальная высота, px", 0, 0, 60);
    number("Кнопки", "swatchRadius", "Радиус миниатюры цвета, px", 7, 0, 10);
    number("Кнопки", "swatchGap", "От левого края до миниатюры, px", 9, 2, 24);
    number("Кнопки", "swatchDividerGap", "От миниатюры до разделителя, px", 8, 2, 24);
    number("Кнопки", "swatchTextGap", "От разделителя до решётки с HEX-кодом, px", 8, 2, 24);
    number("Кнопки", "swatchRightGap", "От HEX-кода до правого края, px", 10, 2, 24);
    number("Кнопки", "swatchHexGap", "Расстояние между решёткой и HEX-кодом, px", 2, 0, 16);
    number("Кнопки", "swatchOffsetY", "Смещение миниатюры по вертикали, px", 0, -12, 12);
    add("Кнопки", "swatchBorderEnabled", "Показывать рамку миниатюры",
        SettingsAppearanceKind::Toggle, true);
    color("Кнопки", "swatchBorder", "Цвет рамки миниатюры", "#c7c7c7");
    number("Кнопки", "swatchBorderWidth", "Толщина рамки миниатюры, px", 1, 0, 3);
    constexpr auto picker = "Быстрый выбор цвета";
    color(picker, "background", "Фон меню", "#fcfcfc");
    add(picker, "borderEnabled", "Показывать рамку", SettingsAppearanceKind::Toggle, false);
    color(picker, "border", "Цвет рамки", "#d9d9d9");
    number(picker, "borderWidth", "Толщина рамки, px", 1, 0, 3);
    number(picker, "radius", "Скругление меню, px", 12, 0, 30);
    add(picker, "shadowEnabled", "Показывать тень меню", SettingsAppearanceKind::Toggle, true);
    color(picker, "shadowColor", "Цвет тени меню", "#000000");
    number(picker, "shadowWidth", "Ширина тени меню, px", 6, 0, 24);
    number(picker, "shadowIntensity", "Интенсивность тени меню, %", 6, 0, 100);
    number(picker, "padding", "Минимальные внутренние отступы меню, px", 16, 4, 48);
    number(picker, "columnSpacing", "Минимальное расстояние между колонками, px", 14, 4, 48);
    number(picker, "rowSpacing", "Расстояние между строками, px", 6, 2, 18);
    number(picker, "inputWidth", "Ширина полей HEX и RGB, px", 86, 48, 240);
    number(picker, "inputHeight", "Высота полей HEX и RGB, px (0 — автоматически)", 0, 0, 80);
    number(picker, "labelSpacing", "Расстояние от подписи до поля, px", 10, 4, 32);
    number(picker, "anchorGap", "Расстояние от кнопки до меню, px", 0, 0, 24);
    number(picker, "buttonSpacing", "Минимальное расстояние от шкалы до кнопки, px", 16, 0, 48);
    number(picker, "fieldWidth", "Ширина цветового поля, px", 224, 120, 400);
    number(picker, "fieldHeight", "Минимальная высота цветового поля, px", 174, 100, 360);
    number(picker, "fieldRadius", "Скругление цветового поля, px", 10, 0, 20);
    number(picker, "fieldInsetX", "Дополнительный горизонтальный отступ поля, px", 0, 0, 32);
    number(picker, "fieldInsetY", "Дополнительный вертикальный отступ поля, px", 0, 0, 32);
    add(picker, "fieldBorderEnabled", "Показывать рамку поля", SettingsAppearanceKind::Toggle,
        true);
    color(picker, "fieldBorder", "Цвет рамки поля", "#d9d9d9");
    number(picker, "fieldBorderWidth", "Толщина рамки поля, px", 1, 0, 4);
    add(picker, "fieldShadowEnabled", "Показывать тень поля", SettingsAppearanceKind::Toggle,
        false);
    color(picker, "fieldShadow", "Цвет тени поля", "#000000");
    number(picker, "fieldShadowWidth", "Ширина тени поля, px", 5, 0, 24);
    number(picker, "fieldShadowIntensity", "Интенсивность тени поля, %", 20, 0, 100);
    color(picker, "marker", "Цвет обводки маркера", "#ffffff");
    number(picker, "markerSize", "Диаметр маркера, px", 22, 10, 36);
    add(picker, "markerUsesColor", "Заливать маркер выбранным цветом",
        SettingsAppearanceKind::Toggle, true);
    color(picker, "markerFill", "Фиксированный цвет заливки маркера", "#ffffff");
    add(picker, "markerBorderEnabled", "Показывать обводку маркера", SettingsAppearanceKind::Toggle,
        true);
    number(picker, "markerStroke", "Толщина обводки маркера, px", 2, 0, 4);
    add(picker, "markerOutlineEnabled", "Показывать внешний контур маркера",
        SettingsAppearanceKind::Toggle, true);
    color(picker, "markerOutline", "Цвет внешнего контура маркера", "#80000000");
    number(picker, "markerOutlineWidth", "Толщина внешнего контура маркера, px", 1, 0, 2);
    add(picker, "markerShadowEnabled", "Показывать тень маркера", SettingsAppearanceKind::Toggle,
        false);
    color(picker, "markerShadow", "Цвет тени маркера", "#000000");
    number(picker, "markerShadowWidth", "Ширина тени маркера, px", 4, 0, 12);
    number(picker, "markerShadowIntensity", "Интенсивность тени маркера, %", 20, 0, 100);
    number(picker, "trackHeight", "Толщина полосы оттенка, px", 10, 2, 20);
    number(picker, "trackRadius", "Скругление шкалы, px", 5, 0, 20);
    number(picker, "trackSpacing", "Минимальное расстояние от поля до шкалы, px", 16, 0, 48);
    number(picker, "trackInsetX", "Дополнительный горизонтальный отступ шкалы, px", 2, 0, 32);
    add(picker, "trackBorderEnabled", "Показывать рамку шкалы", SettingsAppearanceKind::Toggle,
        false);
    color(picker, "trackBorder", "Цвет рамки шкалы", "#c7c7c7");
    number(picker, "trackBorderWidth", "Толщина рамки шкалы, px", 1, 0, 4);
    add(picker, "trackShadowEnabled", "Показывать тень шкалы", SettingsAppearanceKind::Toggle,
        false);
    color(picker, "trackShadow", "Цвет тени шкалы", "#000000");
    number(picker, "trackShadowWidth", "Ширина тени шкалы, px", 5, 0, 16);
    number(picker, "trackShadowIntensity", "Интенсивность тени шкалы, %", 7, 0, 100);
    number(picker, "thumbSize", "Диаметр бегунка шкалы, px", 22, 10, 40);
    add(picker, "thumbUsesColor", "Заливать бегунок выбранным оттенком",
        SettingsAppearanceKind::Toggle, true);
    color(picker, "thumb", "Фиксированный цвет заливки бегунка", "#292929");
    add(picker, "thumbBorderEnabled", "Показывать обводку бегунка", SettingsAppearanceKind::Toggle,
        true);
    color(picker, "thumbBorder", "Цвет обводки бегунка", "#ffffff");
    number(picker, "thumbBorderWidth", "Толщина обводки бегунка, px", 2, 0, 4);
    add(picker, "thumbOutlineEnabled", "Показывать внешний контур бегунка",
        SettingsAppearanceKind::Toggle, true);
    color(picker, "thumbOutline", "Цвет внешнего контура бегунка", "#80000000");
    number(picker, "thumbOutlineWidth", "Толщина внешнего контура бегунка, px", 1, 0, 2);
    add(picker, "thumbShadowEnabled", "Показывать тень бегунка", SettingsAppearanceKind::Toggle,
        false);
    color(picker, "thumbShadow", "Цвет тени бегунка", "#000000");
    number(picker, "thumbShadowWidth", "Ширина тени бегунка, px", 4, 0, 12);
    number(picker, "thumbShadowIntensity", "Интенсивность тени бегунка, %", 20, 0, 100);
    for (const auto* group : {"Флажки", "Выбор варианта"}) {
        const bool radio = qstrcmp(group, "Выбор варианта") == 0;
        surface(group, "#ffffff", radio ? 15 : 5, 0, 5, true, "#1e1e1e",
                radio ? "#dcdcdc" : "#dcd5e7");
        number(group, "size", "Размер индикатора, px", radio ? 22 : 17, 12, 32);
        number(group, "spacing", "Расстояние до подписи, px", 9, 2, 24);
        color(group, "checked", "Фон включённого индикатора", "#3882ec");
        color(group, "glyph", "Цвет отметки", "#ffffff");
    }
    add("Выбор варианта", "checkedBorderEnabled", "Показывать рамку выбранного варианта",
        SettingsAppearanceKind::Toggle, false);
    add("Выбор варианта", "checkedShadowEnabled", "Показывать тень выбранного варианта",
        SettingsAppearanceKind::Toggle, false);
    font("Свитчи");
    color("Свитчи", "text", "Цвет подписи", "#1e1e1e");
    color("Свитчи", "disabledText", "Отключённая подпись", "#777777");
    hover("Свитчи");
    color("Свитчи", "background", "Дорожка: выключено", "#c8c8c8");
    color("Свитчи", "checked", "Дорожка: включено", "#5b83ff");
    color("Свитчи", "hover", "Дорожка: выключено при наведении", "#b6b6b6");
    color("Свитчи", "checkedHover", "Дорожка: включено при наведении", "#456dff");
    color("Свитчи", "disabled", "Отключённая дорожка", "#dedede");
    color("Свитчи", "thumb", "Цвет бегунка", "#ffffff");
    color("Свитчи", "disabledThumb", "Отключённый бегунок", "#f5f5f5");
    color("Свитчи", "focus", "Рамка фокуса с клавиатуры", "#6a45d0");
    color("Свитчи", "border", "Цвет рамки", "#a0a0a0");
    number("Свитчи", "borderWidth", "Толщина рамки, px", 1, 0, 3);
    frame("Свитчи");
    number("Свитчи", "width", "Ширина дорожки, px", 36, 24, 80);
    number("Свитчи", "height", "Высота дорожки, px", 20, 14, 40);
    number("Свитчи", "radius", "Скругление дорожки, px", 10, 0, 40);
    number("Свитчи", "thumbSize", "Размер бегунка, px", 14, 8, 36);
    number("Свитчи", "thumbRadius", "Скругление бегунка, px", 7, 0, 30);
    number("Свитчи", "thumbInset", "Отступ бегунка, px", 3, 0, 10);
    number("Свитчи", "spacing", "Расстояние до подписи, px", 9, 2, 32);
    number("Свитчи", "paddingX", "Горизонтальные отступы, px", 3, 3, 32);
    number("Свитчи", "paddingY", "Вертикальные отступы, px", 5, 3, 24);
    surface("Поля", "#ffffff", 10, 6, 4, true, "#1e1e1e", "#e4e4e4");
    color("Поля", "placeholder", "Цвет подсказок", "#1e1e1e");
    font("Подсказки полей");
    result.last().label = text("Шрифт подсказок полей");
    color("Поля", "selection", "Выделение текста", "#9c82ec");
    color("Поля", "selectionText", "Текст выделения", "#1e1e1e");
    surface("Выпадающие списки", "#ffffff", 12, 10, 6, true, "#1e1e1e", "#e8e8e8");
    color("Выпадающие списки", "glyph", "Цвет стрелки", "#a0a0a0");
    number("Выпадающие списки", "arrowSize", "Размер стрелки, px", 16, 6, 24);
    surface("Раскрытые списки", "#fcfcfc", 10, 6, 6, true, "#1e1e1e", "#e8e8e8");
    number("Раскрытые списки", "panelPadding", "Отступ пунктов от рамки, px", 4, 0, 24);
    number("Раскрытые списки", "itemRadius", "Скругление выделения пункта, px", 8, 0, 40);
    color("Раскрытые списки", "glyph", "Цвет отметки текущего варианта", "#424242");
    number("Раскрытые списки", "checkSize", "Размер отметки, px", 14, 6, 28);
    number("Раскрытые списки", "checkGap", "Отступ от отметки до текста, px", 8, 0, 24);
    number("Раскрытые списки", "checkStroke", "Толщина отметки, десятые px", 15, 5, 40);
    surface("Внутренние вкладки", "#f5f2fa", 0, 12, 8);
    color("Внутренние вкладки", "indicator", "Цвет индикатора выбора", "#3882ec");
    number("Внутренние вкладки", "indicatorWidth", "Толщина индикатора, px", 2, 0, 6);
    for (const auto* group :
         {"Вертикальная прокрутка", "Горизонтальная прокрутка", "Прокрутка раскрытых списков"}) {
        hover(group);
        color(group, "background", "Дорожка",
              qstrcmp(group, "Прокрутка раскрытых списков") == 0 ? "#00000000" : "#f5f5f5");
        color(group, "handle", "Ползунок", "#e1e1e1");
        color(group, "hover", "Ползунок при наведении", "#dadada");
        color(group, "arrow", "Цвет стрелок", "#8c8c8c");
        number(group, "extent", "Ширина области прокрутки, px", 14, 8, 32);
        number(group, "width", "Толщина ползунка, px", 4, 1, 24);
        number(group, "hoverWidth", "Толщина ползунка при наведении, px", 8, 1, 24);
        number(group, "minimumLength", "Минимальная длина ползунка, px", 36, 12, 80);
        number(group, "arrowSize", "Размер стрелок, px", 5, 3, 16);
        number(group, "arrowStroke", "Толщина стрелок, десятые px", 12, 5, 30);
    }
    hover("Ползунок оттенка");
    color("Ползунок оттенка", "background", "Дорожка", "#e5dff0");
    color("Ползунок оттенка", "handle", "Ползунок", "#3882ec");
    color("Ползунок оттенка", "hover", "Ползунок при наведении", "#bfd7f9");
    number("Ползунок оттенка", "width", "Толщина дорожки, px", 5, 2, 12);
    number("Ползунок оттенка", "size", "Размер ползунка, px", 16, 10, 30);
    number("Ползунок оттенка", "radius", "Скругление, px", 8, 0, 16);
    color("Цветовое поле", "border", "Рамка цветового поля", "#3e3a49");
    frame("Цветовое поле");
    color("Цветовое поле", "marker", "Маркер выбранного цвета", "#ffffff");
    number("Цветовое поле", "markerSize", "Размер маркера, px", 10, 6, 24);
    number("Цветовое поле", "minimumHeight", "Минимальная высота, px", 120, 80, 280);
    color("Палитра", "border", "Рамки ячеек", "#d7d1e3");
    color("Палитра", "selected", "Рамка выбранной ячейки", "#3882ec");
    number("Палитра", "borderWidth", "Толщина рамки, px", 1, 0, 3);
    frame("Палитра");
    number("Палитра", "selectedWidth", "Толщина выбранной рамки, px", 3, 1, 5);
    number("Палитра", "radius", "Скругление ячеек, px", 5, 0, 20);
    number("Палитра", "size", "Размер ячейки, px", 28, 20, 60);
    number("Палитра", "spacing", "Расстояние между ячейками, px", 6, 0, 20);
    // Группы и образцы сохраняют фон и отступы, но не имеют обрамления.
    color("Контейнеры образцов", "background", "Фон", "#00000000");
    color("Контейнеры образцов", "text", "Цвет текста", "#1e1e1e");
    number("Контейнеры образцов", "paddingX", "Горизонтальные отступы, px", 12, 0, 32);
    number("Контейнеры образцов", "paddingY", "Вертикальные отступы, px", 12, 0, 24);
    font("Контейнеры образцов");
    number("Контейнеры образцов", "minimumHeight", "Минимальная высота образца, px", 96, 48, 240);
    surface("Отчёт", "#ffffff", 7, 7, 7);
    color("Отчёт", "selection", "Выделение текста", "#9c82ec");
    color("Отчёт", "selectionText", "Текст выделения", "#1e1e1e");
    surface("Меню полей", "#f5f5f5", 9, 18, 7);
    color("Меню полей", "separator", "Разделители", "#cdcdcd");
    number("Меню полей", "itemRadius", "Скругление пунктов, px", 6, 0, 40);
    font("Неактивные пункты меню");
    color("Неактивные пункты меню", "text", "Цвет неактивных пунктов", "#1e1e1e");
    // Не показываем параметры состояний, которых у элемента нет. Цвет и шрифт
    // подписи карточки принадлежат её заголовку, а цвет подсказки — полю.
    // Скругление общего выделения следует единственной рамке карточки.
    result.removeIf([](const auto& item) {
        const QString group = item.group, field = item.key.section(QLatin1Char('.'), 1);
        if (group == QStringLiteral("Результаты поиска") &&
            (field == QStringLiteral("disabled") || field == QStringLiteral("disabledText")))
            return true;
        if (group == QStringLiteral("Карточки") &&
            (field == QStringLiteral("font") || field == QStringLiteral("text")))
            return true;
        if (group == QStringLiteral("Стрелка возврата") &&
            (field == QStringLiteral("font") || field == QStringLiteral("selected") ||
             field == QStringLiteral("selectedText")))
            return true;
        if ((group == QStringLiteral("Поиск") || group == QStringLiteral("Поля") ||
             group == QStringLiteral("Отчёт")) &&
            (field == QStringLiteral("selected") || field == QStringLiteral("selectedText")))
            return true;
        if ((group == QStringLiteral("Флажки") || group == QStringLiteral("Выбор варианта")) &&
            (field == QStringLiteral("selected") || field == QStringLiteral("selectedText")))
            return true;
        return group == QStringLiteral("Меню полей") &&
               (field == QStringLiteral("hover") || field == QStringLiteral("focus") ||
                field == QStringLiteral("disabledText"));
    });
    // Переносим только представление. Ключи значений и отчётов остаются прежними.
    const QHash<QString, QString> sections{
        {text("Названия параметров"), text("Карточки")},
        {text("Пояснения"), text("Карточки")},
        {text("Значок предупреждения"), text("Карточки")},
        {text("Подсказки полей"), text("Поля")},
        {text("Неактивные пункты меню"), text("Меню полей")},
    };
    for (auto& item : result) {
        item.group = sections.value(item.group, item.group);
        if (item.group == QStringLiteral("Прокрутка раскрытых списков")) {
            item.group = QStringLiteral("Раскрытые списки");
            if (item.key.endsWith(QStringLiteral(".hoverEnabled")))
                item.label = text("Выделять полосу при наведении");
        }
        if (item.key == QStringLiteral("Результаты поиска.font"))
            item.label = text("Шрифт названия настройки");
        if (item.key == QStringLiteral("Результаты поиска.selectedText")) {
            item.label = text("Цвет названия при нажатии");
            item.initial = QColor("#434343");
        }
        if (item.key == QStringLiteral("Результаты поиска.hover"))
            item.initial = QColor("#f2f2f2");
        if (item.key == QStringLiteral("Результаты поиска.selected"))
            item.initial = QColor("#eeeeee");
        if (item.key == QStringLiteral("Поиск.hoverEnabled"))
            item.initial = false;
        if (item.key == QStringLiteral("Выбор варианта.borderWidth"))
            item.initial = 2;
        if (item.key == QStringLiteral("Выбор варианта.hover"))
            item.initial = QColor("#dcdcdc");
        if (item.key == QStringLiteral("Выбор варианта.borderEnabled"))
            item.label = text("Показывать рамку невыбранного варианта");
        if (item.key == QStringLiteral("Выбор варианта.shadowEnabled"))
            item.label = text("Показывать тень невыбранного варианта");
        if (item.key == QStringLiteral("Кнопки.borderEnabled"))
            item.initial = false;
        if (item.key == QStringLiteral("Кнопки.disabled"))
            item.initial = QColor("#f5f5f5");
        if (item.key == QStringLiteral("Кнопки.hover"))
            item.initial = QColor("#e6e6e6");
        if (item.key == QStringLiteral("Выпадающие списки.hover") ||
            item.key == QStringLiteral("Выпадающие списки.selected"))
            item.initial = QColor("#f2f2f2");
        if (item.key == QStringLiteral("Раскрытые списки.hover") ||
            item.key == QStringLiteral("Раскрытые списки.selected"))
            item.initial = QColor("#f0f0f0");
        if (item.key == QStringLiteral("Раскрытые списки.disabled"))
            item.initial = QColor("#fcfcfc");
        if (item.key == QStringLiteral("Раскрытые списки.shadowEnabled"))
            item.initial = true;
        if (item.key == QStringLiteral("Раскрытые списки.shadowWidth"))
            item.initial = 6;
        if (item.key == QStringLiteral("Раскрытые списки.shadowIntensity"))
            item.initial = 5;
        if (item.key == QStringLiteral("Поля.hover"))
            item.initial = QColor("#f2f2f2");
        if (item.key == QStringLiteral("Категории.borderEnabled") ||
            item.key == QStringLiteral("Стрелка возврата.borderEnabled"))
            item.initial = false;
        if (item.key == QStringLiteral("Стрелка возврата.hover"))
            item.initial = QColor("#e8e8e8");
        if (item.key == QStringLiteral("Свитчи.borderEnabled"))
            item.initial = false;
        if (item.key == QStringLiteral("Категории.hover") ||
            item.key == QStringLiteral("Категории.selected"))
            item.initial = QColor("#ededed");
        if (item.key == QStringLiteral("Поиск.borderEnabled"))
            item.initial = false;
        if (item.key == QStringLiteral("Поиск.hover"))
            item.initial = QColor("#d4e6ff");
        if (item.key == QStringLiteral("Поиск.shadowEnabled"))
            item.initial = true;
        if (item.key == QStringLiteral("Поиск.shadowWidth"))
            item.initial = 3;
        if (item.key == QStringLiteral("Поиск.shadowIntensity"))
            item.initial = 3;
        if (item.key == QStringLiteral("Стрелка возврата.text"))
            item.label = text("Цвет стрелки");
        if (item.group == text("Стрелка возврата") &&
            (item.key.endsWith(QStringLiteral(".paddingX")) ||
             item.key.endsWith(QStringLiteral(".paddingY"))))
            item.maximum = 12;
    }
    return result;
}

const SettingsAppearanceParameter* definition(const QString& key) {
    const auto& list = settingsAppearanceParameters();
    static const auto indices = [] {
        QHash<QString, qsizetype> result;
        const auto& parameters = settingsAppearanceParameters();
        for (qsizetype i = 0; i < parameters.size(); ++i)
            result.insert(parameters.at(i).key, i);
        return result;
    }();
    const auto found = indices.constFind(key);
    return found == indices.cend() ? nullptr : &list.at(found.value());
}

QString rgba(const QColor& color) {
    return QStringLiteral("rgba(%1,%2,%3,%4)")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue())
        .arg(color.alpha());
}
QString c(const QString& group, const char* key) {
    return rgba(settingsAppearanceColor(group + QLatin1Char('.') + QLatin1String(key)));
}
int n(const QString& group, const char* key) {
    if (qstrcmp(key, "borderWidth") == 0)
        return settingsAppearanceBorderWidth(group);
    return settingsAppearanceNumber(group + QLatin1Char('.') + QLatin1String(key));
}
QString rule(const QString& selector, const QString& group) {
    const auto stateSelector = [&](const char* state) {
        QStringList parts;
        for (const auto& part : selector.split(QLatin1Char(',')))
            parts.append(part.trimmed() + QLatin1Char(':') + QLatin1String(state));
        return parts.join(QLatin1Char(','));
    };
    const bool framed = definition(group + QStringLiteral(".border"));
    const QString border =
        framed
            ? QStringLiteral("%1px solid %2").arg(n(group, "borderWidth")).arg(c(group, "border"))
            : QStringLiteral("none");
    QString result = QStringLiteral("%1 { background: %2; color: %3; border: %4; "
                                    "border-radius: %5px; padding: %6px %7px; outline: none; }")
                         .arg(selector, c(group, "background"), c(group, "text"))
                         .arg(border)
                         .arg(n(group, "radius"))
                         .arg(n(group, "paddingY"))
                         .arg(n(group, "paddingX"));
    for (const auto& state : {qMakePair("hover", "hover"), qMakePair("checked", "selected"),
                              qMakePair("disabled", "disabled")})
        if (definition(group + QLatin1Char('.') + QLatin1String(state.second)))
            result += QStringLiteral("%1 { background: %2; }")
                          .arg(stateSelector(state.first),
                               c(group, qstrcmp(state.first, "hover") == 0 &&
                                                !settingsAppearanceHoverEnabled(group)
                                            ? "background"
                                            : state.second));
    if (definition(group + QStringLiteral(".disabledText")))
        result += QStringLiteral("%1 { color: %2; }")
                      .arg(stateSelector("disabled"), c(group, "disabledText"));
    if (definition(group + QStringLiteral(".selectedText")))
        result += QStringLiteral("%1 { color: %2; }")
                      .arg(stateSelector("checked"), c(group, "selectedText"));
    if (framed) {
        QStringList owned;
        for (auto part : selector.split(QLatin1Char(','))) {
            part = part.trimmed();
            const auto subcontrol = part.indexOf(QStringLiteral("::"));
            if (subcontrol >= 0)
                part.insert(subcontrol, QStringLiteral("[settingsOwnBorder=\"true\"]"));
            else
                part += QStringLiteral("[settingsOwnBorder=\"true\"]");
            owned.append(part);
        }
        result +=
            QStringLiteral("%1 { border-color: transparent; }").arg(owned.join(QLatin1Char(',')));
    }
    return result;
}
bool isPreview(const QWidget* widget, const QWidget* root) {
    for (auto* ancestor = widget; ancestor && ancestor != root; ancestor = ancestor->parentWidget())
        if (ancestor->property("notexSettingsPreview").toBool())
            return true;
    return false;
}

bool isFirstSettingsGroupTitle(const QWidget* heading) {
    auto* page = heading->parentWidget();
    while (page && !page->property("settingsPageContent").toBool())
        page = page->parentWidget();
    if (!page)
        return false;
    for (auto* layout = page->layout(); layout && layout->count() > 0;) {
        auto* first = layout->itemAt(0);
        if (const auto* widget = first->widget()) {
            if (widget == heading)
                return true;
            if (widget->property("settingsCardSurface").toBool())
                return false;
            layout = widget->layout();
        } else {
            layout = first->layout();
        }
    }
    return false;
}

RoundedScrollBarAppearance settingsScrollBarAppearance(const QString& group) {
    RoundedScrollBarAppearance result;
    result.track = settingsAppearanceColor(group + QStringLiteral(".background"));
    result.handle = settingsAppearanceColor(group + QStringLiteral(".handle"));
    result.hoveredHandle = settingsAppearanceColor(group + QStringLiteral(".hover"));
    result.arrow = settingsAppearanceColor(group + QStringLiteral(".arrow"));
    result.extent = settingsAppearanceNumber(group + QStringLiteral(".extent"));
    result.idleThickness = settingsAppearanceNumber(group + QStringLiteral(".width"));
    result.hoveredThickness = settingsAppearanceNumber(group + QStringLiteral(".hoverWidth"));
    result.minimumLength = settingsAppearanceNumber(group + QStringLiteral(".minimumLength"));
    result.arrowSize = settingsAppearanceNumber(group + QStringLiteral(".arrowSize"));
    result.arrowStroke = settingsAppearanceNumber(group + QStringLiteral(".arrowStroke"));
    result.hoverEnabled = settingsAppearanceHoverEnabled(group);
    result.settingsAnimations = true;
    result.endArrowInBar = group == QStringLiteral("Прокрутка раскрытых списков");
    if (result.endArrowInBar) {
        result.cornerArrows = true;
        const auto popup = QStringLiteral("Раскрытые списки.");
        result.frameShadow = settingsAppearanceToggle(popup + "shadowEnabled")
                                 ? settingsAppearanceNumber(popup + "shadowWidth")
                                 : 0;
        result.frameBorder = settingsAppearanceBorderWidth(QStringLiteral("Раскрытые списки"));
        result.frameRadius = settingsAppearanceNumber(popup + "radius");
        const qreal insideRadius = qMax(0, result.frameRadius - result.frameBorder);
        result.extent = qMax(result.extent, qCeil(insideRadius * 2 * (1 - std::sqrt(.5)) +
                                                  result.arrowSize + result.arrowStroke / 10.0));
    }
    return result;
}

void installSettingsScrollBars(QAbstractScrollArea* area) {
    installRoundedScrollBars(*area, !area->property("settingsComboPopupView").toBool());
    area->verticalScrollBar()->setObjectName(area->property("settingsComboPopupView").toBool()
                                                 ? QStringLiteral("settingsPopupScrollBar")
                                                 : QStringLiteral("settingsVerticalScrollBar"));
    const bool popup = area->property("settingsComboPopupView").toBool();
    area->horizontalScrollBar()->setObjectName(
        popup ? QStringLiteral("settingsPopupHorizontalScrollBar")
              : QStringLiteral("settingsHorizontalScrollBar"));
    auto horizontal =
        settingsScrollBarAppearance(popup ? QStringLiteral("Прокрутка раскрытых списков")
                                          : QStringLiteral("Горизонтальная прокрутка"));
    horizontal.cornerArrows = false;
    setRoundedScrollBarsAppearance(
        *area,
        settingsScrollBarAppearance(area->property("settingsComboPopupView").toBool()
                                        ? QStringLiteral("Прокрутка раскрытых списков")
                                        : QStringLiteral("Вертикальная прокрутка")),
        horizontal);
}

// Делегат сохраняет модель и управление Qt, включая перестановку команд.
// Индикаторы списка рисуются тем же кодом, что и обычные флажки.
class SettingsListDelegate final : public QStyledItemDelegate {
  public:
    explicit SettingsListDelegate(QAbstractItemView* view)
        : QStyledItemDelegate(view), view_(view) {}
    void paint(QPainter* painter, const QStyleOptionViewItem& source,
               const QModelIndex& index) const override {
        QStyleOptionViewItem option(source);
        initStyleOption(&option, index);
        option.state &= ~QStyle::State_HasFocus;
        const bool check = option.features.testFlag(QStyleOptionViewItem::HasCheckIndicator);
        const bool checked = option.checkState != Qt::Unchecked;
        option.checkState = Qt::Unchecked;
        const QWidget* widget = option.widget;
        auto* style = widget ? widget->style() : QApplication::style();
        const QString group = view_->property("settingsSurfaceRole").toString();
        if (!settingsAppearanceHoverEnabled(group)) {
            option.state &= ~QStyle::State_MouseOver;
            if (group == QStringLiteral("Раскрытые списки") &&
                view_->property("settingsPointerSelection").toBool())
                option.state &= ~(QStyle::State_Selected | QStyle::State_HasFocus);
        }
        const int extent = settingsAppearanceToggle(group + QStringLiteral(".shadowEnabled"))
                               ? n(group, "shadowWidth")
                               : 0;
        const bool popup = group == QStringLiteral("Раскрытые списки");
        const int marginY = popup ? 0 : qMax(extent, n(group, "spacing"));
        const auto area = QRectF(option.rect).adjusted(extent, marginY, -extent, -marginY);
        const int radius = n(group, "radius");
        const auto origin = widget ? widget->mapTo(widget->window(), QPoint()) : QPoint();
        if (!group.isEmpty() && !popup)
            drawSettingsAppearanceShadow(*painter, area, radius, group);
        style->drawControl(QStyle::CE_ItemViewItem, &option, painter, widget);
        if (!group.isEmpty())
            paintRoundedBorder(*painter, area, radius, settingsAppearanceBorderWidth(group),
                               settingsAppearanceColor(group + QStringLiteral(".border")), origin);
        if (check) {
            const auto bounds =
                style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, widget);
            drawSettingsChoice(*painter, bounds, false, checked,
                               option.state.testFlag(QStyle::State_Enabled),
                               option.state.testFlag(QStyle::State_MouseOver));
        }
    }

  protected:
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override {
        QStyledItemDelegate::initStyleOption(option, index);
        option->font = view_->font();
        option->fontMetrics = QFontMetrics(option->font);
    }

  private:
    QAbstractItemView* const view_;
};

class AppearanceObserver final : public QObject {
  public:
    explicit AppearanceObserver(QWidget* root) : QObject(root), root_(root) {
        qApp->installEventFilter(this);
    }
    ~AppearanceObserver() override { qApp->removeEventFilter(this); }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::MouseMove || event->type() == QEvent::KeyPress ||
            event->type() == QEvent::Show) {
            auto* view = qobject_cast<QAbstractItemView*>(watched);
            if (auto* combo = qobject_cast<QComboBox*>(watched))
                view = combo->view();
            if (!view) {
                if (auto* widget = qobject_cast<QWidget*>(watched)) {
                    auto* parentView = qobject_cast<QAbstractItemView*>(widget->parentWidget());
                    if (parentView && parentView->viewport() == widget)
                        view = parentView;
                }
            }
            if (view && view->property("settingsSurfaceRole").toString() ==
                            QStringLiteral("Раскрытые списки")) {
                const bool pointer = event->type() == QEvent::MouseMove;
                if (view->property("settingsPointerSelection").toBool() != pointer) {
                    view->setProperty("settingsPointerSelection", pointer);
                    view->viewport()->update();
                }
            }
        }
        const auto appearanceChanged = [&] {
            if (watched == qApp && event->type() == applicationThemeChangeEvent())
                return true;
            if (watched != qApp || event->type() != QEvent::DynamicPropertyChange)
                return false;
            const auto name = static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName();
            return isSettingsAppearanceProperty(name) ||
                   name ==
                       appearanceColorSettingId(AppearanceColorRole::SettingsBackground).toUtf8() ||
                   name == appearanceColorSettingId(AppearanceColorRole::SettingsTitleBarBackground)
                               .toUtf8();
        };
        if (appearanceChanged() ||
            ((event->type() == QEvent::ApplicationFontChange ||
              event->type() == QEvent::ApplicationPaletteChange ||
              event->type() == QEvent::FontChange || event->type() == QEvent::PaletteChange) &&
             watched == root_->window())) {
            dirty_ = true;
            schedule();
        } else if (watched == root_ && event->type() == QEvent::Show && dirty_)
            schedule();
        return false;
    }

  private:
    void schedule() {
        if (pending_ || !root_->isVisible())
            return;
        pending_ = true;
        QTimer::singleShot(0, this, [this] {
            pending_ = false;
            if (root_->isVisible() && dirty_) {
                dirty_ = false;
                applySettingsAppearance(root_);
            }
        });
    }
    QWidget* root_;
    bool pending_ = false;
    bool dirty_ = false;
};
} // namespace

const QList<SettingsAppearanceParameter>& settingsAppearanceParameters() {
    static const auto parameters = makeParameters();
    return parameters;
}
QString settingsAppearanceFontColorKey(const QString& fontKey) {
    if (fontKey == QStringLiteral("Подсказка поиска.font"))
        return QStringLiteral("Поиск.placeholder");
    if (fontKey == QStringLiteral("Подсказки полей.font"))
        return QStringLiteral("Поля.placeholder");
    if (fontKey.endsWith(QStringLiteral("Font")))
        return fontKey.chopped(4) + QStringLiteral("Text");
    return fontKey.section(QLatin1Char('.'), 0, 0) + QStringLiteral(".text");
}
QString settingsAppearanceEditorKey(const SettingsAppearanceParameter& parameter) {
    if (parameter.kind == SettingsAppearanceKind::Color) {
        static const auto fontKeys = [] {
            QHash<QString, QString> result;
            for (const auto& candidate : settingsAppearanceParameters())
                if (candidate.kind == SettingsAppearanceKind::Font)
                    result.insert(settingsAppearanceFontColorKey(candidate.key), candidate.key);
            return result;
        }();
        return fontKeys.value(parameter.key, parameter.key);
    }
    return parameter.key;
}
namespace {
QColor darkSettingsColor(const SettingsAppearanceParameter& item) {
    const auto group = item.key.section(QLatin1Char('.'), 0, 0);
    const auto name = item.key.section(QLatin1Char('.'), -1).toLower();
    const auto light = item.initial.value<QColor>();
    if (light.alpha() == 0 || name.contains(QStringLiteral("shadow")) ||
        name == QStringLiteral("closeglyph") || name.startsWith(QStringLiteral("marker")) ||
        name == QStringLiteral("thumboutline") || name == QStringLiteral("thumbborder")) {
        return light;
    }
    if (name == QStringLiteral("closehover"))
        return QColor(184, 28, 48);
    if (group == QStringLiteral("Значок предупреждения"))
        return name == QStringLiteral("background") ? darkPalette::selection : darkPalette::text;
    if (name == QStringLiteral("indicator") ||
        (group == QStringLiteral("Палитра") && name == QStringLiteral("selected")) ||
        (group == QStringLiteral("Свитчи") && name == QStringLiteral("focus")))
        return darkPalette::accent;
    if (name == QStringLiteral("thumb"))
        return darkPalette::text;
    if (name == QStringLiteral("disabledthumb"))
        return darkPalette::disabledText;
    if (group == QStringLiteral("Свитчи") && name == QStringLiteral("disabled"))
        return darkPalette::hover;
    if (name == QStringLiteral("selectedpathtext"))
        return darkPalette::secondaryText;
    if (name == QStringLiteral("handle"))
        return darkPalette::border;
    if (name == QStringLiteral("hover") &&
        (group.contains(QStringLiteral("прокрутка"), Qt::CaseInsensitive) ||
         group.startsWith(QStringLiteral("Прокрутка")) ||
         group == QStringLiteral("Ползунок оттенка")))
        return darkPalette::secondaryText;
    if (name == QStringLiteral("checkedhover"))
        return QColor(96, 96, 96);
    if (name.contains(QStringLiteral("focus")))
        return darkPalette::selection;
    if (name == QStringLiteral("selection") || name == QStringLiteral("selected") ||
        name == QStringLiteral("checked") || name == QStringLiteral("ontrack"))
        return darkPalette::selection;
    if (name.contains(QStringLiteral("hover")) || name.contains(QStringLiteral("pressed"))) {
        if (name.contains(QStringLiteral("text")) || name.contains(QStringLiteral("glyph")) ||
            name.contains(QStringLiteral("arrow")))
            return darkPalette::text;
        return darkPalette::hover;
    }
    if (name.contains(QStringLiteral("disabled"))) {
        if (name.contains(QStringLiteral("text")) || name.contains(QStringLiteral("glyph")))
            return darkPalette::disabledText;
        return darkPalette::panel;
    }
    if (name.contains(QStringLiteral("border")) || name.contains(QStringLiteral("separator")) ||
        name.endsWith(QStringLiteral("track")))
        return darkPalette::border;
    if (name.contains(QStringLiteral("placeholder")) || name.contains(QStringLiteral("pathtext")))
        return darkPalette::secondaryText;
    if (name.contains(QStringLiteral("text")) || name.contains(QStringLiteral("arrow")) ||
        name.contains(QStringLiteral("glyph")))
        return darkPalette::text;
    return darkPalette::control;
}

QByteArray settingsColorKey(const QString& key) {
    return QByteArray(kProperty) + '.' + key.toUtf8();
}

QVariant appearanceValue(const QApplication& application, const QString& key,
                         const ApplicationTheme theme) {
    if (key == QStringLiteral("Подсказки полей.text"))
        return appearanceValue(application, QStringLiteral("Поля.placeholder"), theme);
    if (key == QStringLiteral("Общие.pageBackground"))
        return appearanceColor(application, AppearanceColorRole::SettingsBackground, theme);
    if (key == QStringLiteral("Общие.headerBackground"))
        return appearanceColor(application, AppearanceColorRole::SettingsTitleBarBackground, theme);
    const auto* item = definition(key);
    if (!item)
        return {};
    const auto light = application.property(kProperty).toMap().value(key, item->initial);
    if (item->kind == SettingsAppearanceKind::Color && theme == ApplicationTheme::Dark) {
        return themeColor(application, settingsColorKey(key), light.value<QColor>(),
                          darkSettingsColor(*item), theme);
    }
    return light;
}
} // namespace

QVariant settingsAppearanceValue(const QApplication& application, const QString& key) {
    return appearanceValue(application, key, applicationTheme());
}

QColor settingsAppearanceColor(const QString& key) {
    return settingsAppearanceValue(*qApp, key).value<QColor>();
}
int settingsAppearanceNumber(const QString& key) {
    return settingsAppearanceValue(*qApp, key).toInt();
}
bool settingsAppearanceToggle(const QString& key) {
    return settingsAppearanceValue(*qApp, key).toBool();
}
bool settingsAppearanceHoverEnabled(const QString& group) {
    const auto key = group + QStringLiteral(".hoverEnabled");
    return !definition(key) || settingsAppearanceToggle(key);
}
int settingsAppearanceBorderWidth(const QString& group) {
    return settingsAppearanceToggle(group + QStringLiteral(".borderEnabled"))
               ? settingsAppearanceNumber(group + QStringLiteral(".borderWidth"))
               : 0;
}
void drawSettingsAppearanceShadow(QPainter& painter, const QRectF& bounds, qreal radius,
                                  const QString& group) {
    if (!settingsAppearanceToggle(group + QStringLiteral(".shadowEnabled")))
        return;
    const int extent = settingsAppearanceNumber(group + QStringLiteral(".shadowWidth"));
    const int intensity = settingsAppearanceNumber(group + QStringLiteral(".shadowIntensity"));
    if (extent <= 0 || intensity <= 0)
        return;
    const auto* widget = dynamic_cast<const QWidget*>(painter.device());
    paintRoundedShadow(painter, bounds, radius, extent, intensity,
                       settingsAppearanceColor(group + QStringLiteral(".shadowColor")),
                       widget ? widget->mapTo(widget->window(), QPoint()) : QPoint());
}
QFont settingsAppearanceFont(const QString& group) {
    const QVariant value = settingsAppearanceValue(*qApp, group + QStringLiteral(".font"));
    if (value.metaType().id() == QMetaType::QFont)
        return toLogicalPixelFont(value.value<QFont>());
    return defaultSegoeFont(14);
}
void setSettingsAppearanceValue(QApplication& application, const QString& key,
                                const QVariant& value) {
    if (key == QStringLiteral("Подсказки полей.text")) {
        setSettingsAppearanceValue(application, QStringLiteral("Поля.placeholder"), value);
        return;
    }
    const auto* item = definition(key);
    if (!item)
        return;
    if (key == QStringLiteral("Общие.pageBackground") ||
        key == QStringLiteral("Общие.headerBackground")) {
        setAppearanceColor(application,
                           key.endsWith(QStringLiteral("pageBackground"))
                               ? AppearanceColorRole::SettingsBackground
                               : AppearanceColorRole::SettingsTitleBarBackground,
                           value.value<QColor>());
        return;
    }
    QVariant normalized = value;
    if (item->kind == SettingsAppearanceKind::Number)
        normalized = std::clamp(value.toInt(), item->minimum, item->maximum);
    else if (item->kind == SettingsAppearanceKind::Toggle)
        normalized = value.toBool();
    else if (item->kind == SettingsAppearanceKind::Color) {
        if (!value.canConvert<QColor>() || !value.value<QColor>().isValid())
            return;
        normalized = value.value<QColor>();
        if (applicationTheme() == ApplicationTheme::Dark) {
            setThemeColor(application, settingsColorKey(key), normalized.value<QColor>(),
                          darkSettingsColor(*item), kProperty);
            return;
        }
    } else if (item->kind == SettingsAppearanceKind::Font &&
               value.metaType().id() != QMetaType::QFont && value != item->initial)
        return;
    auto overrides = application.property(kProperty).toMap();
    if (normalized == item->initial)
        overrides.remove(key);
    else
        overrides.insert(key, normalized);
    const QString nameSpace = item->key.section(QLatin1Char('.'), 0, 0);
    if (nameSpace == QStringLiteral("Вертикальная прокрутка") ||
        nameSpace == QStringLiteral("Горизонтальная прокрутка") ||
        nameSpace == QStringLiteral("Прокрутка раскрытых списков")) {
        const auto number = [&](const char* suffix) {
            const QString field = nameSpace + QLatin1Char('.') + QLatin1String(suffix);
            return overrides.value(field, definition(field)->initial).toInt();
        };
        const int minimumExtent =
            qMax(qMax(number("width"), number("hoverWidth")),
                 number("arrowSize") + qCeil(number("arrowStroke") / 10.0) + 4);
        const int extent = qMax(number("extent"), minimumExtent);
        const QString extentKey = nameSpace + QStringLiteral(".extent");
        if (extent == definition(extentKey)->initial.toInt())
            overrides.remove(extentKey);
        else
            overrides.insert(extentKey, extent);
    }
    if (overrides != application.property(kProperty).toMap())
        application.setProperty(kProperty, overrides);
}
void resetSettingsAppearance(QApplication& application, const QString& group) {
    auto values = application.property(kProperty).toMap();
    for (const auto& item : settingsAppearanceParameters()) {
        // Ключи прокрутки сохранены для отчётов; в UI они входят в общую группу списка.
        if (!group.isEmpty() && item.group != group &&
            !item.key.startsWith(group + QLatin1Char('.')))
            continue;
        if (item.key == QStringLiteral("Общие.pageBackground") ||
            item.key == QStringLiteral("Общие.headerBackground")) {
            const auto role = item.key.endsWith(QStringLiteral("pageBackground"))
                                  ? AppearanceColorRole::SettingsBackground
                                  : AppearanceColorRole::SettingsTitleBarBackground;
            setAppearanceColor(application, role, defaultAppearanceColor(role, applicationTheme()));
        } else if (item.kind == SettingsAppearanceKind::Color &&
                   applicationTheme() == ApplicationTheme::Dark) {
            setThemeColor(application, settingsColorKey(item.key), QColor(),
                          darkSettingsColor(item), kProperty);
        } else {
            values.remove(item.key);
        }
    }
    if (group == QStringLiteral("Подсказки полей")) {
        const auto key = QStringLiteral("Поля.placeholder");
        if (applicationTheme() == ApplicationTheme::Dark) {
            setThemeColor(application, settingsColorKey(key), QColor(), QColor(), kProperty);
        } else {
            values.remove(key);
        }
    }
    application.setProperty(kProperty, values);
}
QVariantMap settingsAppearanceValues(const QApplication& application,
                                     const ApplicationTheme theme) {
    QVariantMap values;
    for (const auto& item : settingsAppearanceParameters())
        if (!item.key.startsWith(QStringLiteral("Общие.page")) &&
            item.key != QStringLiteral("Общие.headerBackground"))
            values.insert(item.key, appearanceValue(application, item.key, theme));
    return values;
}
bool isSettingsAppearanceProperty(const QByteArray& name) { return name == kProperty; }

QColor settingsContentBackground() {
    QImage sample(1, 1, QImage::Format_ARGB32_Premultiplied);
    sample.fill(appearanceColor(*qApp, AppearanceColorRole::SettingsBackground));
    QPainter painter(&sample);
    painter.fillRect(sample.rect(),
                     settingsAppearanceColor(QStringLiteral("Общие.contentBackground")));
    painter.end();
    const auto color = sample.pixelColor(0, 0);
    return color.alpha() == 255 ? color : QColor{};
}
void setSettingsTextRole(QWidget* widget, const QString& role) {
    widget->setProperty("settingsTextRole", role);
}

void installSettingsAppearance(QWidget* root) {
    applySettingsAppearance(root);
    if (!root->findChild<QObject*>(QStringLiteral("settingsAppearanceObserver"),
                                   Qt::FindDirectChildrenOnly)) {
        auto* observer = new AppearanceObserver(root);
        observer->setObjectName(QStringLiteral("settingsAppearanceObserver"));
    }
}

// QSS — производное от значений темы. Общий кэш не удерживает виджеты страницы.
static const QHash<QString, QString>& settingsStyleSheets() {
    static QHash<QString, QString> cached;
    static QVariantMap source;
    static QColor pageBackground;
    static QColor headerBackground;
    static ApplicationTheme theme = ApplicationTheme::Light;
    static QVariantMap darkColors;
    const auto values = qApp->property(kProperty).toMap();
    const auto currentTheme = applicationTheme();
    const auto currentDarkColors =
        currentTheme == ApplicationTheme::Dark ? darkThemeColorChanges(*qApp) : QVariantMap{};
    const auto pageColor = appearanceColor(*qApp, AppearanceColorRole::SettingsBackground);
    const auto headerColor =
        appearanceColor(*qApp, AppearanceColorRole::SettingsTitleBarBackground);
    if (!cached.isEmpty() && source == values && pageBackground == pageColor &&
        headerBackground == headerColor && theme == currentTheme && darkColors == currentDarkColors)
        return cached;
    QHash<QString, QString> sheets;
    const auto add = [&](const char* selector, const char* group) {
        sheets[QString::fromUtf8(group)] +=
            rule(QString::fromLatin1(selector), QString::fromUtf8(group));
    };
    sheets[QStringLiteral("Путь настроек")] =
        QStringLiteral("#settingsBreadcrumbs { background: %1; border: none; }")
            .arg(c(QStringLiteral("Путь настроек"), "background"));
    add("QPushButton, QToolButton", "Кнопки");
    sheets[QStringLiteral("Кнопки")] +=
        QStringLiteral("QPushButton, QToolButton { min-height: %1px; }")
            .arg(n(QStringLiteral("Кнопки"), "minimumHeight"));
    sheets[QStringLiteral("Кнопки шрифтов")] =
        rule(QStringLiteral("QPushButton[settingsFontButton=\"true\"]"), QStringLiteral("Кнопки")) +
        QStringLiteral("QPushButton[settingsFontButton=\"true\"] { min-height: %1px; }")
            .arg(n(QStringLiteral("Кнопки"), "minimumHeight"));
    add("QLineEdit, QSpinBox, QDoubleSpinBox", "Поля");
    sheets[QStringLiteral("Поля")] += QStringLiteral(
        "QAbstractSpinBox QLineEdit { border: none; padding: 0; background: transparent; }");
    sheets[QStringLiteral("Поля")] +=
        QStringLiteral("QLineEdit, QSpinBox, QDoubleSpinBox { selection-background-color: %1; "
                       "selection-color: %2; }")
            .arg(c(QStringLiteral("Поля"), "selection"),
                 c(QStringLiteral("Поля"), "selectionText"));
    add("QComboBox", "Выпадающие списки");
    sheets[QStringLiteral("Выпадающие списки")] += QStringLiteral(
        "QComboBox { combobox-popup: 0; } "
        "QComboBox QLineEdit { border: none; padding: 0; background: transparent; }");
    sheets[QStringLiteral("Выпадающие списки")] +=
        QStringLiteral(
            "QComboBox QLineEdit { selection-background-color: %1; selection-color: %2; }")
            .arg(c(QStringLiteral("Поля"), "selection"),
                 c(QStringLiteral("Поля"), "selectionText"));
    sheets[QStringLiteral("Выпадающие списки")] +=
        QStringLiteral("QComboBox:on { background: %1; color: %2; }")
            .arg(c(QStringLiteral("Выпадающие списки"), "selected"),
                 c(QStringLiteral("Выпадающие списки"), "selectedText"));
    add("QAbstractItemView", "Раскрытые списки");
    add("QAbstractItemView::item", "Раскрытые списки");
    sheets[QStringLiteral("Раскрытые списки")] +=
        QStringLiteral("QAbstractItemView { selection-background-color: %1; selection-color: %2; } "
                       "QAbstractItemView::item:selected { background: %1; color: %2; }")
            .arg(c(QStringLiteral("Раскрытые списки"), "selected"),
                 c(QStringLiteral("Раскрытые списки"), "selectedText"));
    sheets[QStringLiteral("Выпадающие списки")] +=
        QStringLiteral("QComboBox::drop-down { border: none; width: %1px; } "
                       "QComboBox::down-arrow { image: url(:/icons/settings-down.svg); "
                       "width: %2px; height: %2px; } "
                       "QComboBox::down-arrow:on { image: url(:/icons/settings-up.svg); }")
            .arg(n(QStringLiteral("Выпадающие списки"), "arrowSize") + 9)
            .arg(n(QStringLiteral("Выпадающие списки"), "arrowSize"));
    const auto commands = QStringLiteral("Списки команд");
    const auto commandItem = QStringLiteral("QListWidget[settingsCommandList=\"true\"]::item");
    const int commandShadow = settingsAppearanceToggle(commands + QStringLiteral(".shadowEnabled"))
                                  ? n(commands, "shadowWidth")
                                  : 0;
    sheets[commands] += rule(commandItem, commands) +
                        QStringLiteral("%1 { margin: %2px %3px; min-height: %4px; } %1:selected { "
                                       "background: %5; color: %6; }")
                            .arg(commandItem)
                            .arg(qMax(commandShadow, n(commands, "spacing")))
                            .arg(commandShadow)
                            .arg(n(commands, "minimumHeight"))
                            .arg(c(commands, "selected"), c(commands, "selectedText"));
    add("QFrame[settingsCardSurface=\"true\"]", "Карточки");
    sheets[QStringLiteral("Карточки")] +=
        QStringLiteral("QFrame[settingsCardSurface=\"true\"] { padding: 0; } ");
    sheets[QStringLiteral("Заголовки карточек")] =
        QStringLiteral("QPushButton[settingsSectionHeading=\"true\"] { background: transparent; "
                       "border: none; padding: 0; outline: none; }");
    for (const auto& entry :
         {qMakePair(QStringLiteral("QCheckBox"), QStringLiteral("Флажки")),
          qMakePair(QStringLiteral("QRadioButton"), QStringLiteral("Выбор варианта"))}) {
        sheets[entry.second] +=
            QStringLiteral(
                "%1 { color: %2; spacing: %3px; padding: %4px %5px; } %1:disabled { color: %6; } "
                "%1::indicator { width: %7px; height: %7px; background: %8; border: %9px solid "
                "%10; border-radius: %11px; } %1::indicator:checked { background: %12; image: "
                "url(%13); } %1::indicator:hover { border-color: %14; } %1::indicator:disabled { "
                "background: %15; }")
                .arg(entry.first, c(entry.second, "text"))
                .arg(n(entry.second, "spacing"))
                .arg(n(entry.second, "paddingY"))
                .arg(n(entry.second, "paddingX"))
                .arg(c(entry.second, "disabledText"))
                .arg(n(entry.second, "size"))
                .arg(c(entry.second, "background"))
                .arg(n(entry.second, "borderWidth"))
                .arg(c(entry.second, "border"))
                .arg(n(entry.second, "radius"))
                .arg(c(entry.second, "checked"))
                .arg(entry.second == QStringLiteral("Флажки")
                         ? QStringLiteral(":/icons/settings-check.svg")
                         : QStringLiteral(":/icons/settings-check.svg"))
                .arg(c(entry.second, "border"), c(entry.second, "disabled"));
    }
    const QString listIndicator =
        QStringLiteral(
            "QListWidget::indicator { width: %1px; height: %1px; background: %2; border: %3px "
            "solid %4; border-radius: %5px; } QListWidget::indicator:checked { background: "
            "%6; image: url(:/icons/settings-check.svg); }")
            .arg(n(QStringLiteral("Флажки"), "size"))
            .arg(c(QStringLiteral("Флажки"), "background"))
            .arg(n(QStringLiteral("Флажки"), "borderWidth"))
            .arg(c(QStringLiteral("Флажки"), "border"))
            .arg(n(QStringLiteral("Флажки"), "radius"))
            .arg(c(QStringLiteral("Флажки"), "checked"));
    for (const auto& group : {QStringLiteral("Категории"), QStringLiteral("Результаты поиска"),
                              QStringLiteral("Списки команд")})
        sheets[group] +=
            QStringLiteral(
                "QListWidget { border: none; background: transparent; outline: none; }") +
            listIndicator;
    add("QGroupBox, QFrame[settingsPreviewContainer=\"true\"]", "Контейнеры образцов");
    sheets[QStringLiteral("Контейнеры образцов")] +=
        QStringLiteral("QGroupBox, QFrame[settingsPreviewContainer=\"true\"] { padding: 0; }");
    sheets[QStringLiteral("Контейнеры образцов")] +=
        QStringLiteral("QGroupBox { margin-top: 18px; } QGroupBox::title { subcontrol-origin: "
                       "margin; left: 12px; padding: 0 4px; }");
    add("QTabBar::tab", "Внутренние вкладки");
    sheets[QStringLiteral("Внутренние вкладки")] +=
        QStringLiteral(
            "QTabBar::tab:selected { background: %1; color: %2; border-bottom: %3px solid %4; }")
            .arg(c(QStringLiteral("Внутренние вкладки"), "selected"),
                 c(QStringLiteral("Внутренние вкладки"), "selectedText"))
            .arg(n(QStringLiteral("Внутренние вкладки"), "indicatorWidth"))
            .arg(c(QStringLiteral("Внутренние вкладки"), "indicator"));
    const auto slider = QStringLiteral("Ползунок оттенка");
    const int size = n(slider, "size"), track = n(slider, "width");
    sheets[slider] +=
        QStringLiteral(
            "QSlider::groove:horizontal { height: %1px; background: %2; border-radius: %3px; "
            "} QSlider::handle:horizontal { background: %4; width: %5px; margin: -%6px 0; "
            "border-radius: %7px; } QSlider::handle:horizontal:hover { background: %8; }")
            .arg(track)
            .arg(c(slider, "background"))
            .arg(track / 2)
            .arg(c(slider, "handle"))
            .arg(size)
            .arg(qMax(0, (size - track) / 2))
            .arg(n(slider, "radius"))
            .arg(c(slider, settingsAppearanceHoverEnabled(slider) ? "hover" : "handle"));
    add("QTextEdit", "Отчёт");
    sheets[QStringLiteral("Отчёт")] +=
        QStringLiteral("QTextEdit { selection-background-color: %1; selection-color: %2; }")
            .arg(c(QStringLiteral("Отчёт"), "selection"),
                 c(QStringLiteral("Отчёт"), "selectionText"));
    add("#settingsSearchEdit", "Поиск");
    sheets[QStringLiteral("Поиск")] +=
        QStringLiteral("#settingsSearchEdit { placeholder-text-color: transparent; } "
                       "#settingsSearchEdit QToolButton { background: transparent; border: none; "
                       "padding: 0; min-height: 0; }");
    sheets[QStringLiteral("Свитчи")] =
        QStringLiteral("QCheckBox[settingsSwitch=\"true\"] { background: transparent; border: "
                       "none; padding: 0; }");
    sheets[QStringLiteral("Поиск")] +=
        QStringLiteral(
            "#settingsSearchEdit { selection-background-color: %1; selection-color: %2; }")
            .arg(c(QStringLiteral("Поиск"), "selection"),
                 c(QStringLiteral("Поиск"), "selectionText"));
    // Контекстные меню рисует общий собственный стиль NoteX. QSS не должен
    // перехватывать его скругления, тень и отдельный шрифт неактивных пунктов.
    for (const auto& group : {QStringLiteral("Названия параметров"), QStringLiteral("Пояснения")})
        sheets[group] += QStringLiteral("QLabel[settingsTextRole=\"%1\"] { color: %2; }")
                             .arg(group, c(group, "text"));
    sheets[QStringLiteral("Пояснения")] +=
        QStringLiteral("QLabel[settingsTextRole=\"Пояснения\"] { padding: %1px 0; }")
            .arg(n(QStringLiteral("Пояснения"), "spacing"));
    source = values;
    theme = currentTheme;
    darkColors = currentDarkColors;
    pageBackground = pageColor;
    headerBackground = headerColor;
    cached = std::move(sheets);
    return cached;
}

void applySettingsPageStyleSheet(QWidget* page) {
    const auto& sheets = settingsStyleSheets();
    const QString shellSheet = sheets.value(QStringLiteral("Карточки")) +
                               sheets.value(QStringLiteral("Заголовки карточек")) +
                               sheets.value(QStringLiteral("Кнопки шрифтов"));
    if (page->styleSheet() != shellSheet)
        page->setStyleSheet(shellSheet);
}

void applySettingsAppearance(QWidget* root) {
    if (root->property("settingsApplyingAppearance").toBool())
        return;
    root->setProperty("settingsApplyingAppearance", true);
    const bool header = root->objectName() == QStringLiteral("settingsTitleControls");
    const auto& sheets = settingsStyleSheets();
    const bool sharedShell = root->objectName() == QStringLiteral("settingsPage");
    // Одинаковые заголовки и поверхности разбирают короткий QSS один раз.
    // Поля и другие редакторы сохраняют отдельные стили: изменение их параметров
    // не переполировывает всё дерево, включая скрытые категории.
    if (sharedShell)
        applySettingsPageStyleSheet(root);
    QSet<QWidget*> popupWidgets;
    const auto combos = root->findChildren<QComboBox*>();
    for (auto* combo : combos) {
        if (!combo->isVisibleTo(root))
            continue;
        prepareSettingsComboPopup(combo);
        auto* popup = combo->view();
        installSettingsScrollBars(popup);
        const auto name = combo->objectName();
        const auto profile =
            name == QLatin1String("fontFamilyComboBox")    ? QStringLiteral("fontFamilyList")
            : name == QLatin1String("fontStyleComboBox")   ? QStringLiteral("fontStyleList")
            : name == QLatin1String("fontHintingComboBox") ? QStringLiteral("fontHintingList")
            : name.startsWith(QLatin1String("animationEasing_"))
                ? QStringLiteral("animationEasingLists")
            : name == QLatin1String("messageKindComboBox") ||
                    name == QLatin1String("messageButtonComboBox") ||
                    name == QLatin1String("contextMenuKindComboBox")
                ? name
                : QStringLiteral("comboLists");
        installSmoothScroll(*popup, profile);
        popupWidgets.insert(popup);
        for (auto* child : popup->findChildren<QWidget*>())
            popupWidgets.insert(child);
    }
    auto scrollAreas = root->findChildren<QAbstractScrollArea*>();
    if (auto* area = qobject_cast<QAbstractScrollArea*>(root))
        scrollAreas.prepend(area);
    for (auto* area : scrollAreas)
        if ((area == root || area->isVisibleTo(root)) && !isPreview(area, root))
            installSettingsScrollBars(area);
    auto widgets = root->findChildren<QWidget*>();
    widgets.prepend(root);
    QList<QWidget*> styledWidgets;
    QHash<QString, QFont> fonts;
    QHash<QString, QColor> textColors;
    for (auto* widget : widgets) {
        const bool breadcrumb =
            widget->objectName().startsWith(QStringLiteral("settingsBreadcrumb"));
        if ((widget != root && !widget->isVisibleTo(root) && !popupWidgets.contains(widget) &&
             !breadcrumb) ||
            widget->property("settingsInlineColorHex").toBool() ||
            widget->property("settingsDependencyWarning").toBool() || isPreview(widget, root) ||
            qobject_cast<QMenu*>(widget))
            continue;
        styledWidgets.append(widget);
        if (widget->metaObject() == &QWidget::staticMetaObject || qobject_cast<QLabel*>(widget) ||
            qobject_cast<QStackedWidget*>(widget) || qobject_cast<QScrollArea*>(widget))
            widget->setAutoFillBackground(false);
        if (auto* scroll = qobject_cast<QScrollArea*>(widget)) {
            scroll->viewport()->setAutoFillBackground(false);
            if (scroll->widget())
                scroll->widget()->setAutoFillBackground(false);
        }
        if (auto* tabs = qobject_cast<QTabWidget*>(widget)) {
            const QString pane = QStringLiteral("QTabWidget::pane { border: none; }");
            if (tabs->styleSheet() != pane)
                tabs->setStyleSheet(pane);
        }
        QString role = widget->property("settingsTextRole").toString();
        if (dynamic_cast<SettingsComboBox*>(widget) || dynamic_cast<SettingsSpinBox*>(widget) ||
            dynamic_cast<SettingsDoubleSpinBox*>(widget) ||
            dynamic_cast<SettingsLineEdit*>(widget) || dynamic_cast<SettingsTabBar*>(widget) ||
            qobject_cast<QAbstractItemView*>(widget))
            widget->setProperty("settingsOwnBorder", true);
        if (role.isEmpty()) {
            if (widget->objectName() == QStringLiteral("settingsHeading"))
                role = QStringLiteral("Заголовок");
            else if (widget->property("settingsPaletteIndex").isValid())
                role = QStringLiteral("Палитра");
            else if (widget->property("settingsCard").toBool())
                role = QStringLiteral("Карточки");
            else if (widget->property("settingsPreviewContainer").toBool())
                role = QStringLiteral("Контейнеры образцов");
            else if (widget->objectName() == QStringLiteral("settingsSearchEdit"))
                role = QStringLiteral("Поиск");
            else if (widget->objectName() == QStringLiteral("settingsCategoryList"))
                role = QStringLiteral("Категории");
            else if (widget->objectName() == QStringLiteral("settingsSearchResults"))
                role = QStringLiteral("Результаты поиска");
            else if (widget->objectName() == QStringLiteral("settingsBreadcrumbs"))
                role = QStringLiteral("Путь настроек");
            else if (widget->objectName() == QStringLiteral("settingsRightStack"))
                role = QStringLiteral("Содержимое");
            else if (widget->property("settingsCommandList").toBool())
                role = QStringLiteral("Списки команд");
            else if (widget->property("settingsSectionHeading").toBool())
                role = QStringLiteral("Заголовки карточек");
            else if (widget->objectName() == QStringLiteral("settingsBackButton"))
                role = QStringLiteral("Стрелка возврата");
            else if (qobject_cast<QPushButton*>(widget) || qobject_cast<QToolButton*>(widget))
                role = QStringLiteral("Кнопки");
            else if (dynamic_cast<SettingsSwitch*>(widget))
                role = QStringLiteral("Свитчи");
            else if (qobject_cast<QCheckBox*>(widget))
                role = QStringLiteral("Флажки");
            else if (qobject_cast<QRadioButton*>(widget))
                role = QStringLiteral("Выбор варианта");
            else if (qobject_cast<QComboBox*>(widget))
                role = QStringLiteral("Выпадающие списки");
            else if (qobject_cast<QAbstractItemView*>(widget))
                role = QStringLiteral("Раскрытые списки");
            else if (qobject_cast<QLineEdit*>(widget) &&
                     qobject_cast<QComboBox*>(widget->parentWidget()))
                role = QStringLiteral("Выпадающие списки");
            else if (qobject_cast<QLineEdit*>(widget) || qobject_cast<QAbstractSpinBox*>(widget))
                role = QStringLiteral("Поля");
            else if (qobject_cast<QTextEdit*>(widget))
                role = QStringLiteral("Отчёт");
            else if (qobject_cast<QTabBar*>(widget))
                role = QStringLiteral("Внутренние вкладки");
            else if (auto* scroll = qobject_cast<QScrollBar*>(widget))
                role = scroll->orientation() == Qt::Vertical
                           ? (scroll->objectName() == QStringLiteral("settingsPopupScrollBar")
                                  ? QStringLiteral("Прокрутка раскрытых списков")
                                  : QStringLiteral("Вертикальная прокрутка"))
                           : (scroll->objectName() ==
                                      QStringLiteral("settingsPopupHorizontalScrollBar")
                                  ? QStringLiteral("Прокрутка раскрытых списков")
                                  : QStringLiteral("Горизонтальная прокрутка"));
            else if (qobject_cast<QSlider*>(widget))
                role = QStringLiteral("Ползунок оттенка");
            else if (qobject_cast<QGroupBox*>(widget))
                role = QStringLiteral("Контейнеры образцов");
            else if (qobject_cast<QMenu*>(widget))
                continue;
            else
                role = QStringLiteral("Названия параметров");
        }
        const bool groupTitle = widget->objectName() == QStringLiteral("settingsCardGroupTitle");
        if (!breadcrumb) {
            const auto fontKey = groupTitle ? QStringLiteral("Карточки.groupTitleFont") : role;
            auto it = fonts.constFind(fontKey);
            if (it == fonts.cend()) {
                const auto font =
                    groupTitle
                        ? toLogicalPixelFont(settingsAppearanceValue(*qApp, fontKey).value<QFont>())
                        : settingsAppearanceFont(role);
                it = fonts.insert(fontKey, font);
            }
            if (widget->font() != it.value())
                widget->setFont(it.value());
        }
        if (dynamic_cast<SettingsCheckBox*>(widget) || dynamic_cast<SettingsSwitch*>(widget) ||
            dynamic_cast<SettingsRadioButton*>(widget))
            widget->setMinimumHeight(widget->heightForWidth(widget->width()));
        if (auto* view = qobject_cast<QAbstractItemView*>(widget))
            if (!view->property("settingsAppearanceDelegate").toBool()) {
                view->setItemDelegate(new SettingsListDelegate(view));
                view->setProperty("settingsAppearanceDelegate", true);
            }
        widget->setProperty("settingsSurfaceRole", role);
        if (auto* label = qobject_cast<QLabel*>(widget)) {
            label->setWordWrap(!header);
            label->setProperty("settingsTextRole", role);
        }
        const bool embeddedField =
            qobject_cast<QAbstractSpinBox*>(widget->parentWidget()) ||
            qobject_cast<QLineEdit*>(widget->parentWidget()) ||
            (qobject_cast<QLineEdit*>(widget) && qobject_cast<QComboBox*>(widget->parentWidget()));
        const auto ownSheet =
            widget->property("settingsComboPopupView").toBool() ? QString{} : sheets.value(role);
        const bool ownsSurface =
            qobject_cast<QLabel*>(widget) || qobject_cast<QAbstractButton*>(widget) ||
            qobject_cast<QLineEdit*>(widget) || qobject_cast<QAbstractSpinBox*>(widget) ||
            qobject_cast<QComboBox*>(widget) || qobject_cast<QAbstractItemView*>(widget) ||
            qobject_cast<QTextEdit*>(widget) || qobject_cast<QTabBar*>(widget) ||
            qobject_cast<QScrollBar*>(widget) || qobject_cast<QSlider*>(widget) ||
            qobject_cast<QGroupBox*>(widget) || widget->property("settingsCard").toBool() ||
            widget->property("settingsCardSurface").toBool() ||
            widget->property("settingsPreviewContainer").toBool() ||
            widget->objectName() == QStringLiteral("settingsBreadcrumbs") ||
            widget->objectName() == QStringLiteral("settingsRightStack");
        const bool sharesShell =
            sharedShell && (widget->property("settingsCardSurface").toBool() ||
                            widget->property("settingsSectionHeading").toBool() ||
                            widget->property("settingsFontButton").toBool());
        if (ownsSurface && !sharesShell && !qobject_cast<SettingsCard*>(widget) && !embeddedField &&
            !ownSheet.isEmpty() && widget->styleSheet() != ownSheet)
            widget->setStyleSheet(ownSheet);
        if (header && widget->objectName() == QStringLiteral("settingsHeading"))
            widget->setMinimumWidth(
                widget->fontMetrics().horizontalAdvance(QStringLiteral("Настройки")) + 4);
        const auto textKey =
            groupTitle ? QStringLiteral("Карточки.groupTitleText") : role + QStringLiteral(".text");
        if (definition(textKey)) {
            QPalette palette = widget->palette();
            auto color = textColors.constFind(textKey);
            if (color == textColors.cend())
                color = textColors.insert(textKey, settingsAppearanceColor(textKey));
            const QColor foreground = color.value();
            for (const auto colorRole :
                 {QPalette::WindowText, QPalette::ButtonText, QPalette::Text})
                palette.setColor(colorRole, foreground);
            if (widget->palette() != palette)
                widget->setPalette(palette);
        }
        if (groupTitle) {
            const auto group = QStringLiteral("Карточки");
            const int inset = n(group, "groupTitleInset");
            int top = n(group, "groupTitleTop");
            // Учитываем зазор под путём, чтобы общий отступ до первой группы был на 4 px меньше.
            if (isFirstSettingsGroupTitle(widget))
                top = qMax(0, top - kSettingsPathContentGap - 4);
            widget->setContentsMargins(inset, top, inset, n(group, "groupTitleBottom"));
        }
        if (auto* picker = dynamic_cast<SettingsColorButton*>(widget))
            picker->refreshAppearance();
        else if (widget->property("notexSelectedColor").isValid())
            widget->update();
        if (auto* form = widget->property("settingsCardTitle").isValid()
                             ? widget->findChild<QFormLayout*>(QStringLiteral("settingsCardForm"))
                             : nullptr) {
            const auto group = QStringLiteral("Карточки");
            alignSettingsForm(*form);
            const int separatorSpace =
                settingsAppearanceToggle(group + QStringLiteral(".separatorEnabled"))
                    ? n(group, "separatorWidth") + 2
                    : 0;
            form->setVerticalSpacing(qMax(n(group, "rowSpacing"), separatorSpace));
            widget->update();
        }
        if (auto* form = qobject_cast<QFormLayout*>(widget->layout()))
            alignSettingsForm(*form);
        if (auto* field = qobject_cast<QLineEdit*>(widget)) {
            QPalette palette = field->palette();
            palette.setColor(QPalette::PlaceholderText,
                             settingsAppearanceColor(
                                 (widget->objectName() == QStringLiteral("settingsSearchEdit")
                                      ? QStringLiteral("Поиск")
                                      : QStringLiteral("Поля")) +
                                 QStringLiteral(".placeholder")));
            if (dynamic_cast<SettingsLineEdit*>(field))
                palette.setColor(QPalette::PlaceholderText, Qt::transparent);
            if (field->palette() != palette)
                field->setPalette(palette);
        }
        if (widget->property("settingsCard").toBool() ||
            widget->property("settingsPreviewContainer").toBool()) {
            const auto group = widget->property("settingsCard").toBool()
                                   ? QStringLiteral("Карточки")
                                   : QStringLiteral("Контейнеры образцов");
            if (widget->property("settingsPreviewContainer").toBool())
                widget->setMinimumHeight(n(group, "minimumHeight"));
            if (qobject_cast<SettingsSection*>(widget)) {
                // Кнопка занимает всю внутреннюю поверхность карточки; отступы
                // текста учитываются ею, чтобы фон доходил до единственной рамки.
                widget->layout()->setContentsMargins(0, 0, 0, 0);
                const int logical = settingsAppearanceBorderWidth(group);
                const qreal dpr = widget->devicePixelRatioF();
                const int border = logical > 0 ? qCeil(qMax(1, qRound(logical * dpr)) / dpr) : 0;
                widget->setContentsMargins(border, border, border, border);
            } else if (auto* layout = widget->layout()) {
                const int horizontal = n(group, "paddingX");
                const int vertical = n(group, "paddingY");
                // При наследовании QSS рамка войдёт в поля только после полировки Qt.
                QMargins frame;
                if (widget->property("settingsCardSurface").toBool()) {
                    widget->ensurePolished();
                    frame = widget->contentsMargins();
                }
                layout->setContentsMargins(
                    qMax(0, horizontal - frame.left()), qMax(0, vertical - frame.top()),
                    qMax(0, horizontal - frame.right()), qMax(0, vertical - frame.bottom()));
            }
        }
        // Индикаторы и строки списка рисуют тень отдельно от текста. Вложенный
        // редактор spin box и кнопка очистки принадлежат поверхности своего поля.
        const bool paintedShadow = qobject_cast<QAbstractItemView*>(widget) ||
                                   qobject_cast<QCheckBox*>(widget) ||
                                   qobject_cast<QRadioButton*>(widget) ||
                                   widget->objectName() == QStringLiteral("settingsBackButton") ||
                                   widget->objectName() == QStringLiteral("settingsSearchEdit");
        if (!paintedShadow && !embeddedField && !widget->property("settingsCardSurface").toBool() &&
            definition(role + QStringLiteral(".shadowEnabled"))) {
            if (settingsAppearanceToggle(role + QStringLiteral(".shadowEnabled")) &&
                n(role, "shadowWidth") > 0 && n(role, "shadowIntensity") > 0) {
                auto* effect = qobject_cast<QGraphicsDropShadowEffect*>(widget->graphicsEffect());
                if (!effect) {
                    effect = new QGraphicsDropShadowEffect(widget);
                    widget->setGraphicsEffect(effect);
                }
                QColor shadow = settingsAppearanceColor(role + QStringLiteral(".shadowColor"));
                shadow.setAlphaF(shadow.alphaF() * n(role, "shadowIntensity") / 100.0);
                effect->setColor(shadow);
                // Параметры эффекта Qt заданы в физических пикселях.
                effect->setBlurRadius(n(role, "shadowWidth") * 2 * widget->devicePixelRatioF());
                effect->setOffset(0, 1);
            } else if (qobject_cast<QGraphicsDropShadowEffect*>(widget->graphicsEffect()))
                widget->setGraphicsEffect(nullptr);
        }
    }
    if (!header && root->objectName() == QStringLiteral("settingsPage")) {
        auto* layout = qobject_cast<QVBoxLayout*>(root->layout());
        if (layout) {
            layout->setContentsMargins(n(QStringLiteral("Общие"), "marginX"), 0, 0, 0);
            layout->setSpacing(n(QStringLiteral("Общие"), "cardSpacing"));
        }
        for (auto* item : root->findChildren<QLayout*>())
            if (item->objectName() == QStringLiteral("settingsCardsLayout"))
                item->setSpacing(n(QStringLiteral("Общие"), "cardSpacing"));
    }
    if (header) {
        if (auto* search = root->findChild<QLineEdit*>(QStringLiteral("settingsSearchEdit"))) {
            search->setFixedHeight(n(QStringLiteral("Поиск"), "height"));
            search->setMaximumWidth(n(QStringLiteral("Поиск"), "maximumWidth"));
            const qreal dpr = search->devicePixelRatioF();
            QPixmap clear(qCeil(16 * dpr), qCeil(16 * dpr));
            clear.setDevicePixelRatio(dpr);
            clear.fill(Qt::transparent);
            QPainter painter(&clear);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(settingsAppearanceColor(QStringLiteral("Поиск.clearGlyph")),
                                n(QStringLiteral("Поиск"), "clearGlyphStroke") / 10.0,
                                Qt::SolidLine, Qt::RoundCap));
            const qreal half = n(QStringLiteral("Поиск"), "clearGlyphSize") / 2.0;
            painter.drawLine(QPointF(8 - half, 8 - half), QPointF(8 + half, 8 + half));
            painter.drawLine(QPointF(8 - half, 8 + half), QPointF(8 + half, 8 - half));
            painter.end();
            for (auto* button : search->findChildren<QToolButton*>()) {
                installSettingsSearchClearAppearance(button);
                button->setIcon(QIcon(clear));
            }
        }
    }
    // Qt сохраняет старую палитру скрытого styled-виджета до следующего polish.
    // Источник текста страницы должен обновиться и при возврате к документу.
    QPalette rootPalette = root->palette();
    const QColor rootText = settingsAppearanceColor(QStringLiteral("Названия параметров.text"));
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        rootPalette.setColor(role, rootText);
    rootPalette.setColor(QPalette::Highlight,
                         settingsAppearanceColor(QStringLiteral("Поля.selection")));
    rootPalette.setColor(QPalette::HighlightedText,
                         settingsAppearanceColor(QStringLiteral("Поля.selectionText")));
    if (root->palette() != rootPalette)
        root->setPalette(rootPalette);
    // Шрифт и QSS меняют size hints. Пересчитываем их до следующего кадра,
    // чтобы крупные подписи не сохраняли прежнюю ширину навигации.
    for (auto* widget : styledWidgets) {
        if (auto* surface = dynamic_cast<SettingsPageSurface*>(widget)) {
            // У этих оболочек тот же фон, что у основной области SettingsPage.
            // Локальная заливка сохраняет прозрачность карточек и разрешает Qt
            // переносить содержимое вместо перерисовки предков на каждом кадре.
            surface->setContentBackground(settingsContentBackground());
        }
        if (auto* card = qobject_cast<SettingsCard*>(widget))
            card->refreshSurface();
        if (auto* view = qobject_cast<QAbstractItemView*>(widget))
            view->doItemsLayout();
        widget->updateGeometry();
    }
    for (auto* combo : combos)
        if (combo->isVisibleTo(root))
            prepareSettingsComboPopup(combo);
    const auto layouts = root->findChildren<QLayout*>();
    if (!layouts.isEmpty()) {
        const QSet<QWidget*> styled(styledWidgets.cbegin(), styledWidgets.cend());
        for (auto* layout : layouts)
            if (styled.contains(layout->parentWidget()))
                layout->invalidate();
    }
    if (root->layout()) {
        root->layout()->invalidate();
        if (root->isVisible())
            root->layout()->activate();
    }
    root->setProperty("settingsApplyingAppearance", false);
    root->update();
}

namespace {
SettingsPushButton* createAppearanceChoiceButton(QWidget* parent,
                                                 const SettingsAppearanceParameter& parameter) {
    auto* colorButton =
        parameter.kind == SettingsAppearanceKind::Color ? new SettingsColorButton(parent) : nullptr;
    auto* button = colorButton ? colorButton : new SettingsPushButton(parent);
    const auto refresh = [button, parameter] {
        if (parameter.kind == SettingsAppearanceKind::Color) {
            setSettingsColorButton(button, settingsAppearanceColor(parameter.key));
        } else {
            const auto font =
                toLogicalPixelFont(settingsAppearanceValue(*qApp, parameter.key).value<QFont>());
            button->setText(text("%1 · %2 px").arg(font.family()).arg(font.pixelSize()));
        }
    };
    refresh();
    watchSettings(parent, refresh);
    QObject::connect(button, &QPushButton::clicked, button, [button, colorButton, parameter] {
        if (colorButton)
            colorButton->choose(parameter.label, settingsAppearanceColor(parameter.key),
                                [parameter](const QColor& color) {
                                    setSettingsAppearanceValue(*qApp, parameter.key, color);
                                });
        else {
            const auto colorKey = settingsAppearanceFontColorKey(parameter.key);
            editSettingsFont(button, parameter.label,
                             settingsAppearanceValue(*qApp, parameter.key).value<QFont>(),
                             settingsAppearanceColor(colorKey),
                             [parameter, colorKey](const QFont& font, const QColor& color) {
                                 setSettingsAppearanceValue(*qApp, parameter.key, font);
                                 setSettingsAppearanceValue(*qApp, colorKey, color);
                             });
        }
    });
    button->setObjectName(QStringLiteral("settingsThemeParameter_") + parameter.key);
    button->setAccessibleName(parameter.label);
    button->setAccessibleDescription(
        text("Меню настроек → %1. Изменения действуют во всех окнах текущего запуска.")
            .arg(parameter.group));
    return button;
}

QString appearanceSectionDescription(const QString& group) {
    const std::pair<const char*, const char*> descriptions[] = {
        {"Общие", "Шрифт заголовка, фон страницы и расстояния между её областями."},
        {"Стрелка возврата", "Вид кнопки, которая возвращает из настроек к документу."},
        {"Кнопки окна", "Цвета кнопок сворачивания, разворачивания и закрытия в настройках."},
        {"Поиск", "Размер, фон и рамка поля поиска, а также значок очистки."},
        {"Подсказка поиска", "Шрифт и цвет текста внутри пустого поля поиска."},
        {"Категории", "Оформление списка разделов слева и его подсветки."},
        {"Результаты поиска", "Шрифт, выделение, разделители и прокрутка найденных параметров."},
        {"Списки команд", "Вид строк в списках, где меняются видимость и порядок команд."},
        {"Карточки",
         "Поверхность, отступы, названия параметров, пояснения и значки предупреждений."},
        {"Заголовки карточек", "Текст, отступы, стрелки и подсветка переходов в подразделы."},
        {"Путь настроек", "Панель с цепочкой открытых разделов и стрелками между ними."},
        {"Кнопки", "Шрифт, фон, рамки и размеры кнопок, включая миниатюры цвета."},
        {"Быстрый выбор цвета", "Оформление всплывающего меню, цветового поля и ползунка оттенка."},
        {"Флажки", "Размер, цвет и вид квадратных отметок."},
        {"Выбор варианта", "Оформление круглых отметок для выбора одного варианта."},
        {"Свитчи", "Цвет и размеры дорожки и бегунка для включения и выключения функций."},
        {"Поля", "Внешний вид текстовых и числовых полей, подсказок и выделения текста."},
        {"Выпадающие списки", "Внешний вид закрытого списка и его стрелки."},
        {"Раскрытые списки", "Поверхность, тень, пункты меню выбора и настройки его прокрутки."},
        {"Внутренние вкладки", "Подписи, фон и индикатор выбора вкладок внутри подразделов."},
        {"Вертикальная прокрутка", "Размеры и цвета вертикальной полосы прокрутки настроек."},
        {"Горизонтальная прокрутка", "Размеры и цвета горизонтальной полосы прокрутки настроек."},
        {"Ползунок оттенка", "Внешний вид дорожки и бегунка в редакторе цвета."},
        {"Цветовое поле", "Вид поля выбора насыщенности и яркости и его маркера."},
        {"Палитра", "Размеры ячеек сохранённых цветов, их рамки и отступы."},
        {"Контейнеры образцов", "Фон, подписи и размеры областей предварительного просмотра."},
        {"Отчёт", "Шрифт, фон и выделение текста в списке изменений."},
        {"Меню полей", "Оформление контекстных меню полей и их неактивных пунктов."},
    };
    for (const auto& [title, description] : descriptions)
        if (group == text(title))
            return text(description);
    return {};
}

QString parameterCardTitle(const SettingsAppearanceParameter& parameter) {
    if (parameter.key.startsWith(QStringLiteral("Прокрутка раскрытых списков.")))
        return text("Прокрутка");
    const auto role = parameter.key.section(QLatin1Char('.'), 0, 0);
    if (role == text("Названия параметров") || role == text("Пояснения") ||
        role == text("Значок предупреждения") || role == text("Неактивные пункты меню") ||
        role == text("Подсказки полей"))
        return role;
    if (parameter.key == QStringLiteral("Поля.placeholder"))
        return text("Подсказки полей");
    QString field = parameter.key.section(QLatin1Char('.'), 1);
    QString prefix;
    if (field.startsWith(QStringLiteral("clear"))) {
        prefix = text("Крестик очистки: ");
        field = field.mid(5);
        field[0] = field.at(0).toLower();
    }
    if (field.startsWith(QStringLiteral("shadow")) ||
        field == QStringLiteral("checkedShadowEnabled"))
        return prefix + text("Тень");
    if (parameter.group == text("Карточки")) {
        if (field.startsWith(QStringLiteral("groupTitle")))
            return text("Заголовок группы");
        if (field.startsWith(QStringLiteral("separator")))
            return text("Разделители строк");
        if (field.startsWith(QStringLiteral("description")))
            return text("Пояснения разделов");
    }
    if (parameter.group == text("Кнопки") && field.startsWith(QStringLiteral("swatch")))
        return text("Миниатюра цвета");
    if (parameter.group == text("Быстрый выбор цвета")) {
        if (field.startsWith(QStringLiteral("fieldBorder")))
            return text("Рамка цветового поля");
        if (field.startsWith(QStringLiteral("fieldShadow")))
            return text("Тень цветового поля");
        if (field.startsWith(QStringLiteral("field")))
            return text("Цветовое поле");
        if (field.startsWith(QStringLiteral("marker")))
            return text("Маркер цветового поля");
        if (field.startsWith(QStringLiteral("trackBorder")))
            return text("Рамка шкалы");
        if (field.startsWith(QStringLiteral("trackShadow")))
            return text("Тень шкалы");
        if (field.startsWith(QStringLiteral("track")))
            return text("Шкала оттенка");
        if (field.startsWith(QStringLiteral("thumb")))
            return text("Бегунок шкалы");
    }
    if (parameter.group == text("Результаты поиска")) {
        if (field.startsWith(QStringLiteral("scroll")))
            return text("Прокрутка");
        if (field.startsWith(QStringLiteral("empty")))
            return text("Ничего не найдено");
        if (field.startsWith(QStringLiteral("separator")))
            return text("Разделители");
        if (field.startsWith(QStringLiteral("highlight")) || field == QStringLiteral("hover") ||
            field == QStringLiteral("hoverEnabled") || field == QStringLiteral("selected") ||
            field == QStringLiteral("selectedText") ||
            field == QStringLiteral("selectedPathText") || field == QStringLiteral("selectedArrow"))
            return text("Выделение");
    }
    if (parameter.group == text("Раскрытые списки")) {
        if (field == QStringLiteral("itemRadius") || field == QStringLiteral("hover") ||
            field == QStringLiteral("hoverEnabled") || field == QStringLiteral("selected") ||
            field == QStringLiteral("selectedText"))
            return text("Выделение пунктов");
        if (field.startsWith(QStringLiteral("check")) || field == QStringLiteral("glyph"))
            return text("Отметка текущего варианта");
    }
    if (field.startsWith(QStringLiteral("border")) || field == QStringLiteral("radius") ||
        field == QStringLiteral("checkedBorderEnabled") ||
        (parameter.group == text("Свитчи") && field == QStringLiteral("focus")))
        return prefix + text("Рамка и скругление");
    if (parameter.kind == SettingsAppearanceKind::Font || field == QStringLiteral("text") ||
        field.endsWith(QStringLiteral("Text")) || field == QStringLiteral("placeholder") ||
        field == QStringLiteral("selection")) {
        if (parameter.group == text("Стрелка возврата"))
            return text("Стрелка");
        return prefix + text("Текст");
    }
    if (field.startsWith(QStringLiteral("arrow")) || field.startsWith(QStringLiteral("glyph")) ||
        field == QStringLiteral("stroke") || field == QStringLiteral("disabledGlyph") ||
        field.startsWith(QStringLiteral("marker")))
        return prefix + text("Значки и стрелки");
    if (parameter.kind == SettingsAppearanceKind::Color ||
        parameter.kind == SettingsAppearanceKind::Toggle)
        return prefix + text("Цвета и состояния");
    return prefix + text("Размеры и отступы");
}
} // namespace

namespace {
QString dependencyWarning(const QString& key) {
    const auto group = key.section(QLatin1Char('.'), 0, 0) + QLatin1Char('.');
    const auto field = key.section(QLatin1Char('.'), 1);
    if (group == QStringLiteral("Выбор варианта.") &&
        (field == QStringLiteral("borderEnabled") || field == QStringLiteral("shadowEnabled")))
        return {};
    const struct {
        const char* toggle;
        const char* dependentField;
        const char* message;
    } warnings[] = {
        {"borderEnabled", "border", "Цвет и толщина рамки видны только при включённой рамке."},
        {"shadowEnabled", "shadowColor", "Параметры тени действуют, когда включён показ тени."},
        {"hoverEnabled", "hover", "Цвет виден, когда включено выделение при наведении."},
        {"clearBorderEnabled", "clearBorder",
         "Цвет и толщина рамки крестика видны только при включённой рамке."},
        {"clearShadowEnabled", "clearShadowColor",
         "Параметры тени крестика действуют, когда включён показ тени."},
        {"clearHoverEnabled", "clearHover", "Цвет виден, когда включено выделение крестика."},
    };
    for (const auto& warning : warnings)
        if (field == QLatin1String(warning.toggle) &&
            definition(group + QLatin1String(warning.dependentField)))
            return text(warning.message);
    return {};
}
} // namespace

QWidget* createSettingsAppearancePage(QWidget* parent) {
    auto* page = new QWidget(parent);
    page->setObjectName(QStringLiteral("settingsAppearanceCustomization"));
    auto* layout = new QVBoxLayout(page);
    layout->setObjectName(QStringLiteral("settingsCardsLayout"));
    layout->setContentsMargins(0, 0, 0, 0);
    QSet<QString> groups;
    for (const auto& entry : settingsAppearanceParameters()) {
        const QString group = entry.group;
        if (groups.contains(group))
            continue;
        groups.insert(group);
        auto* section = new SettingsSection(group, QStringLiteral("settingsTheme_") + group, page);
        section->setDescription(appearanceSectionDescription(group));
        section->setContentFactory([section, group] {
            auto* content = new QWidget(section);
            content->setProperty("settingsCoalesceRefresh", true);
            auto* cards = new QVBoxLayout(content);
            cards->setContentsMargins(0, 0, 0, 0);
            QHash<QString, QFormLayout*> forms;
            QHash<QFormLayout*, int> toggleRows;
            QHash<QWidget*, QToolButton*> warnings;
            auto* reset = new SettingsPushButton(text("Сбросить эту группу"), content);
            reset->setObjectName(QStringLiteral("settingsThemeReset_") + group);
            QObject::connect(reset, &QPushButton::clicked, reset,
                             [group] { resetSettingsAppearance(*qApp, group); });
            QList<SettingsAppearanceParameter> parameters;
            for (const auto& parameter : settingsAppearanceParameters()) {
                if (parameter.group == group &&
                    settingsAppearanceEditorKey(parameter) == parameter.key)
                    parameters.append(parameter);
            }
            for (const auto& parameter : parameters) {
                const auto cardTitle = parameterCardTitle(parameter);
                auto* form = forms.value(cardTitle);
                if (!form) {
                    form = addSettingsCard(cards, cardTitle,
                                           QStringLiteral("settingsThemeCard_") + group +
                                               QLatin1Char('_') + cardTitle);
                    forms.insert(cardTitle, form);
                }
                QWidget* control = nullptr;
                if (parameter.kind == SettingsAppearanceKind::Color ||
                    parameter.kind == SettingsAppearanceKind::Font) {
                    control = createAppearanceChoiceButton(content, parameter);
                } else if (parameter.kind == SettingsAppearanceKind::Number) {
                    auto* spin = new SettingsSpinBox(content);
                    spin->setRange(parameter.minimum, parameter.maximum);
                    spin->setValue(settingsAppearanceValue(*qApp, parameter.key).toInt());
                    QObject::connect(spin, &QSpinBox::valueChanged, spin, [parameter](int value) {
                        setSettingsAppearanceValue(*qApp, parameter.key, value);
                    });
                    watchSettings(content, [spin, parameter] {
                        const QSignalBlocker blocker(spin);
                        spin->setValue(settingsAppearanceValue(*qApp, parameter.key).toInt());
                    });
                    control = spin;
                } else {
                    auto* check = new SettingsSwitch(content);
                    check->setChecked(settingsAppearanceValue(*qApp, parameter.key).toBool());
                    QObject::connect(check, &QCheckBox::toggled, check, [parameter](bool value) {
                        setSettingsAppearanceValue(*qApp, parameter.key, value);
                    });
                    watchSettings(content, [check, parameter] {
                        const QSignalBlocker blocker(check);
                        check->setChecked(settingsAppearanceValue(*qApp, parameter.key).toBool());
                    });
                    control = check;
                }
                control->setObjectName(QStringLiteral("settingsThemeParameter_") + parameter.key);
                control->setAccessibleName(parameter.label);
                control->setAccessibleDescription(
                    text("Меню настроек → %1. Изменения действуют во всех окнах текущего запуска.")
                        .arg(parameter.group));
                if (auto* toggle = dynamic_cast<SettingsSwitch*>(control)) {
                    form->insertRow(toggleRows[form]++, parameter.label, toggle);
                    const auto warning = dependencyWarning(parameter.key);
                    if (!warning.isEmpty())
                        warnings.insert(toggle, installSettingsSwitchWarning(
                                                    *toggle, *form->labelForField(toggle), warning,
                                                    [key = parameter.key] {
                                                        return !settingsAppearanceToggle(key);
                                                    }));
                } else
                    form->addRow(parameter.label, control);
            }
            // Перестановка строк должна менять и порядок перехода клавишей Tab.
            QWidget* previous = nullptr;
            for (int index = 0; index < cards->count(); ++index) {
                auto* form = cards->itemAt(index)->widget()->findChild<QFormLayout*>();
                for (int row = 0; row < form->rowCount(); ++row) {
                    auto* item = form->itemAt(row, QFormLayout::FieldRole);
                    if (!item)
                        item = form->itemAt(row, QFormLayout::SpanningRole);
                    auto* control = item->widget();
                    for (auto* next : {control, static_cast<QWidget*>(warnings.value(control))}) {
                        if (!next || next->focusPolicy() == Qt::NoFocus)
                            continue;
                        if (previous)
                            QWidget::setTabOrder(previous, next);
                        previous = next;
                    }
                }
            }
            addSettingsResetCard(cards, text("Параметры этой группы"), reset);
            if (previous)
                QWidget::setTabOrder(previous, reset);
            return content;
        });
        layout->addWidget(section);
    }
    auto* reset = new SettingsPushButton(text("Сбросить всё оформление меню настроек"), page);
    reset->setObjectName(QStringLiteral("settingsThemeResetAll"));
    QObject::connect(reset, &QPushButton::clicked, reset, [] { resetSettingsAppearance(*qApp); });
    addSettingsResetCard(layout, text("Оформление меню настроек"), reset);
    return page;
}
} // namespace notex::ui
