#include "ui/platform/file_dialog.h"

#include <QCoreApplication>
#include <QFileDialog>

namespace notex::ui {

FileDialogResult chooseDocumentFile(QWidget* parent, const QString& suggestedPath,
                                    const bool save) {
    const QString title =
        QCoreApplication::translate("MainWindow", save ? "Сохранить как" : "Открыть");
    const QString filter =
        save ? QCoreApplication::translate("MainWindow", "Текстовые файлы (*.txt);;Все файлы (*)")
             : QCoreApplication::translate("MainWindow", "Все файлы (*);;Текстовые файлы (*.txt)");
    return {save ? QFileDialog::getSaveFileName(parent, title, suggestedPath, filter)
                 : QFileDialog::getOpenFileName(parent, title, {}, filter),
            {}};
}

} // namespace notex::ui
