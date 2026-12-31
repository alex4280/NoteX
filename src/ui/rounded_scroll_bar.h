#pragma once

#include <QColor>
#include <QString>

class QAbstractScrollArea;

namespace notex::ui {

// Производное оформление общей прокрутки; значения настроек остаются у QApplication.
struct RoundedScrollBarAppearance final {
    QColor track;
    QColor handle;
    QColor hoveredHandle;
    QColor arrow;
    int extent = 14;
    int idleThickness = 4;
    int hoveredThickness = 8;
    int minimumLength = 36;
    int arrowSize = 5;
    int arrowStroke = 12; // Десятые логического пикселя.
    bool hoverEnabled = true;
    bool endArrowInBar = false;
    bool settingsAnimations = false;
    // Стрелки меню привязаны к видимым углам его внутренней поверхности.
    bool cornerArrows = false;
    int frameShadow = 0;
    int frameBorder = 0;
    int frameRadius = 0;
};

[[nodiscard]] RoundedScrollBarAppearance editorScrollBarAppearance();
void setRoundedScrollBarsAppearance(QAbstractScrollArea& area,
                                    const RoundedScrollBarAppearance& vertical,
                                    const RoundedScrollBarAppearance& horizontal);

// Общая прокрутка редактора и карточек: оформление NoteX, стандартные диапазоны и ввод Qt.
[[nodiscard]] QString roundedScrollBarStyleSheet();
void installRoundedScrollBars(QAbstractScrollArea& area, bool withCorner = true);
void refreshRoundedScrollBars(QAbstractScrollArea& area);

} // namespace notex::ui
