#pragma once

#include <QColor>

namespace notex::ui {

// Все независимо настраиваемые цвета панели заголовка хранятся одним снимком.
struct TitleBarColorScheme final {
    QColor panelBackground{228, 228, 228};
    QColor activeTabBackground{244, 244, 245};
    QColor inactiveTabBackground{228, 228, 228};
    QColor inactiveTabHighlight{210, 210, 210};
    QColor tabSeparator{190, 190, 190};
    QColor activeTabText{35, 35, 35};
    QColor inactiveTabText{40, 40, 40};
    QColor activeTabCloseGlyph{30, 30, 30};
    QColor inactiveTabCloseGlyph{30, 30, 30};
    QColor activeTabCloseHighlight{210, 210, 210};
    QColor inactiveTabCloseHighlight{185, 185, 185};
    QColor tabMenuArrow{30, 30, 30};
    QColor tabMenuHighlight{210, 210, 210};
    QColor scrollArrow{40, 40, 40};
    QColor scrollArrowHighlight{210, 210, 210};
    QColor newTabGlyph{30, 30, 30};
    QColor newTabHighlight{210, 210, 210};
    QColor windowButtonGlyph{30, 30, 30};
    QColor windowButtonHighlight{212, 212, 212};
    QColor closeWindowButtonHighlight{232, 17, 35};
    QColor closeWindowButtonHighlightedGlyph{255, 255, 255};
};

struct TitleBarColorField final {
    const char* key;
    const char* label;
    QColor TitleBarColorScheme::* value;
};

inline constexpr TitleBarColorField kTitleBarColorFields[] = {
    {"panelBackground", "Основная панель", &TitleBarColorScheme::panelBackground},
    {"activeTabBackground", "Активная вкладка", &TitleBarColorScheme::activeTabBackground},
    {"inactiveTabBackground", "Неактивные вкладки", &TitleBarColorScheme::inactiveTabBackground},
    {"inactiveTabHighlight", "Выделение неактивной вкладки",
     &TitleBarColorScheme::inactiveTabHighlight},
    {"tabSeparator", "Разделители вкладок", &TitleBarColorScheme::tabSeparator},
    {"activeTabCloseGlyph", "Крестик активной вкладки", &TitleBarColorScheme::activeTabCloseGlyph},
    {"inactiveTabCloseGlyph", "Крестики неактивных вкладок",
     &TitleBarColorScheme::inactiveTabCloseGlyph},
    {"activeTabCloseHighlight", "Выделение крестика активной вкладки",
     &TitleBarColorScheme::activeTabCloseHighlight},
    {"inactiveTabCloseHighlight", "Выделение крестиков неактивных вкладок",
     &TitleBarColorScheme::inactiveTabCloseHighlight},
    {"tabMenuArrow", "Стрелка меню команд", &TitleBarColorScheme::tabMenuArrow},
    {"tabMenuHighlight", "Выделение стрелки меню команд", &TitleBarColorScheme::tabMenuHighlight},
    {"scrollArrow", "Стрелки прокрутки вкладок", &TitleBarColorScheme::scrollArrow},
    {"scrollArrowHighlight", "Выделение стрелок прокрутки",
     &TitleBarColorScheme::scrollArrowHighlight},
    {"newTabGlyph", "Символ создания вкладки", &TitleBarColorScheme::newTabGlyph},
    {"newTabHighlight", "Выделение символа создания вкладки",
     &TitleBarColorScheme::newTabHighlight},
    {"windowButtonGlyph", "Цвет значков кнопок окна", &TitleBarColorScheme::windowButtonGlyph},
    {"windowButtonHighlight", "Выделение кнопок свернуть и развернуть",
     &TitleBarColorScheme::windowButtonHighlight},
    {"closeWindowButtonHighlight", "Выделение кнопки закрытия окна",
     &TitleBarColorScheme::closeWindowButtonHighlight},
    {"closeWindowButtonHighlightedGlyph", "Значок на выделенной кнопке закрытия",
     &TitleBarColorScheme::closeWindowButtonHighlightedGlyph},
    {"activeTabText", "Текст активной вкладки", &TitleBarColorScheme::activeTabText},
    {"inactiveTabText", "Текст неактивных вкладок", &TitleBarColorScheme::inactiveTabText},
};

[[nodiscard]] inline TitleBarColorScheme defaultTitleBarColorScheme() { return {}; }

// Совместимые функции возвращают исходные цвета до применения пользовательской схемы.
[[nodiscard]] inline QColor titleBarBackgroundColor() {
    return defaultTitleBarColorScheme().panelBackground;
}

[[nodiscard]] inline QColor titleBarHoverColor() {
    return defaultTitleBarColorScheme().scrollArrowHighlight;
}

[[nodiscard]] inline QColor titleBarNavigationGlyphColor() {
    return defaultTitleBarColorScheme().tabMenuArrow;
}

} // namespace notex::ui
