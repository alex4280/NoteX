#pragma once

namespace notex::ui {

// Общая высота сохраняет одинаковую геометрию заголовка, вкладок и системных кнопок.
inline constexpr int kTitleBarHeight = 40;
inline constexpr int kSettingsTitleBarHeight = 48;

// Стрелки навигации и знак создания вкладки используют единое квадратное выделение.
inline constexpr int kTitleBarNavigationHighlightExtent = 28;
inline constexpr int kTitleBarNavigationHighlightMargin =
    (kTitleBarHeight - kTitleBarNavigationHighlightExtent) / 2;
inline constexpr int kTitleBarNavigationButtonWidth = 30;
inline constexpr int kTitleBarNavigationHighlightHorizontalMargin =
    (kTitleBarNavigationButtonWidth - kTitleBarNavigationHighlightExtent) / 2;
inline constexpr int kTitleBarNewTabButtonWidth = kTitleBarNavigationButtonWidth;
inline constexpr int kTitleBarNewTabButtonGap = 2;
inline constexpr int kTitleBarNavigationHighlightRadius = 10;
inline constexpr double kTitleBarNavigationGlyphStrokeWidth = 1.4;
inline constexpr double kTitleBarNavigationArrowLongHalfExtent = 4.0;
inline constexpr double kTitleBarNavigationArrowShortHalfExtent = 2.0;
inline constexpr int kTabEdgeFadeWidth = 2;
inline constexpr int kTabEdgeFadeNeighborGap = 1;
inline constexpr int kTitleBarTabMenuButtonWidth = kTitleBarNavigationHighlightMargin +
                                                   kTitleBarNavigationHighlightExtent +
                                                   kTabEdgeFadeNeighborGap;
inline constexpr double kTitleBarTabMenuVisualCenterX = kTitleBarHeight / 2.0;

} // namespace notex::ui
