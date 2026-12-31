#pragma once

#include <QString>

class QWidget;

namespace notex::ui {

struct FileDialogResult final {
    QString path; // Пустой путь без ошибки означает отмену.
    QString error;
};

// Системный выбор документа. Windows не использует скрытые QSettings QFileDialog.
[[nodiscard]] FileDialogResult chooseDocumentFile(QWidget* parent, const QString& suggestedPath,
                                                  bool save);

} // namespace notex::ui
