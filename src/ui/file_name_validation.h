#pragma once

#include <QString>

namespace notex::ui {

// Проверка одного имени без изменения введённого текста; пустая строка означает успех.
[[nodiscard]] QString fileNameValidationError(const QString& name);
// То же сравнение регистра, что используется моделью путей NoteX на этой платформе.
[[nodiscard]] bool sameFileName(const QString& first, const QString& second);

} // namespace notex::ui
