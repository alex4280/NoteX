#include "ui/custom_color_palette.h"
#include <QApplication>
#include <QColor>
namespace notex::ui {
QVariantList customColorValues() {
    const auto stored = qApp->property("notexCustomColors").toList();
    QVariantList colors;
    for (int i = 0; i < 16; ++i) {
        const auto color = stored.value(i).value<QColor>();
        colors.append(color.isValid() ? color : QColor(Qt::white));
    }
    return colors;
}
void restoreCustomColors(const QVariantList& values) {
    QVariantList colors;
    for (int i = 0; i < 16; ++i) {
        const auto color = values.value(i).value<QColor>();
        colors.append(color.isValid() ? color : QColor(Qt::white));
    }
    qApp->setProperty("notexCustomColors", colors);
}
} // namespace notex::ui
