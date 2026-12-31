#pragma once

#include <QByteArray>
#include <QFont>

#include <QtGlobal>

class QApplication;

namespace notex::ui {

// Восстанавливает подпись из Unicode name ID 1, если Windows обрезала семейство
// до 31 символа. Идентификатор QFontDatabase и выбранный шрифт не меняются.
[[nodiscard]] QString completeFontFamilyName(const QString& family, const QByteArray& nameTable);

// Округляет экранный размер до ближайшего целого логического пикселя.
[[nodiscard]] int roundedLogicalPixelSize(qreal pixelSize) noexcept;

// Переводит типографские пункты в логические пиксели из расчёта 96 px на 72 pt.
[[nodiscard]] int logicalPixelSizeFromPoints(qreal pointSize) noexcept;

// Выбирает на Windows встроенный в Qt растеризатор, который соблюдает запрет цветных субпикселей.
// Вызывается до создания QApplication.
void configureApplicationTextRasterization();

enum class TextRasterization { FreeTypeGray = 0, DirectWriteGray = 1, FreeTypeLcd = 2 };

// Режимы доступны с подготовленным Qt 6.8.3. Переключение меняет только рисование.
[[nodiscard]] bool supportsTextRasterization();
[[nodiscard]] TextRasterization textRasterization(const QApplication& application);
void setTextRasterization(QApplication& application, TextRasterization mode);

// Регистрирует встроенные шрифты и доступный системный Segoe UI Variable.
// Вызывается сразу после создания QApplication.
void registerApplicationFonts();

// Переводит point-based размер в pixel-based и включает нейтральное серое сглаживание без
// цветных субпиксельных ореолов, сохраняя остальные параметры шрифта.
[[nodiscard]] QFont toLogicalPixelFont(QFont font);

enum class SegoeOpticalSize { Text, Display };

// Выбирает доступное семейство Segoe и сохраняет дробные интервалы между буквами.
[[nodiscard]] QFont defaultSegoeFont(int pixelSize, QFont::Weight weight = QFont::Normal,
                                     SegoeOpticalSize opticalSize = SegoeOpticalSize::Text);

// Настраивает исходный шрифт и сглаживание до создания виджетов NoteX.
void applyLogicalPixelApplicationFont(QApplication& application);

} // namespace notex::ui
