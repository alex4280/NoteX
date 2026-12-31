#pragma once
#include <QVariantList>
namespace notex::ui {
// Общая палитра текущего процесса. Не обращается к Qt native settings и диску.
[[nodiscard]] QVariantList customColorValues();
void restoreCustomColors(const QVariantList& values);
} // namespace notex::ui
