#pragma once

#include "ui/application_palette.h"
#include <QFont>

class QApplication;
class QByteArray;

namespace notex::ui {

// Оформление общей панели поиска и замены для всех окон текущего запуска.
struct FindPanelAppearance final {
    QColor background{QStringLiteral("#f3f3f4")};
    QColor border{QStringLiteral("#b8b8b8")};
    QColor fieldBackground{QStringLiteral("#fafafa")};
    QColor fieldBorder{QStringLiteral("#b8b8b8")};
    QColor fieldFocusBorder{QStringLiteral("#8f75d9")};
    QColor buttonBackground{QStringLiteral("#dcdcdc")};
    QColor text{Qt::black};
    QColor placeholder{QStringLiteral("#858585")};
    QColor glyph{QStringLiteral("#2f2f2f")};
    QColor disabledGlyph{QStringLiteral("#858585")};
    QColor fieldSelection{QStringLiteral("#0078d4")};
    QFont fieldFont;
    QFont placeholderFont;
    bool borderEnabled = false;
    int borderWidth = 1;
    bool fieldBorderEnabled = true;
    int fieldBorderWidth = 1;
    bool shadowEnabled = true;
    int shadowWidth = 6;
    QColor shadowColor{Qt::black};
    int shadowIntensity = 35;
    bool fieldShadowEnabled = false;
    int fieldShadowWidth = 1;
    QColor fieldShadowColor{Qt::black};
    int fieldShadowIntensity = 20;
};

enum class FindPanelColorPart {
    Background,
    Border,
    FieldBackground,
    FieldBorder,
    ButtonBackground,
    Text,
    Placeholder,
    Glyph,
    Shadow,
    FieldShadow,
    FieldFocusBorder,
    DisabledGlyph,
    FieldSelection
};

[[nodiscard]] FindPanelAppearance findPanelAppearance(const QApplication& application,
                                                      ApplicationTheme theme = applicationTheme());
void setFindPanelColor(QApplication& application, FindPanelColorPart part, const QColor& color);
void setFindPanelShadowEnabled(QApplication& application, bool enabled);
void setFindPanelShadowWidth(QApplication& application, int width);
void setFindPanelShadowIntensity(QApplication& application, int intensity);
void setFindPanelBorderEnabled(QApplication& application, bool enabled);
void setFindPanelBorderWidth(QApplication& application, int width);
void setFindPanelFieldBorderEnabled(QApplication& application, bool enabled);
void setFindPanelFieldBorderWidth(QApplication& application, int width);
void setFindPanelFieldShadowEnabled(QApplication& application, bool enabled);
void setFindPanelFieldShadowWidth(QApplication& application, int width);
void setFindPanelFieldShadowIntensity(QApplication& application, int intensity);
void setFindPanelFieldFont(QApplication& application, const QFont& font);
void setFindPanelPlaceholderFont(QApplication& application, const QFont& font);
[[nodiscard]] bool isFindPanelAppearanceProperty(const QByteArray& propertyName);

} // namespace notex::ui
