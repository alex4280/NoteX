#pragma once

#include <QWidget>

namespace notex::ui {

enum class DocumentSettingsSection { All, Formatting, TabsAndWindows, Editor, WebSearch };

// Встраиваемая страница использует те же живые настройки, что и отдельное окно.
QWidget* createDocumentSettingsPage(DocumentSettingsSection section, QWidget* parent);

// Настройки новых документов, ввода Tab и внешнего открытия файлов.
class DocumentSettingsPage final : public QWidget {
    Q_OBJECT
  public:
    explicit DocumentSettingsPage(QWidget* parent = nullptr);
};

} // namespace notex::ui
