#pragma once

#include "ui/message_appearance_settings.h"

#include <QWidget>
#include <functional>

class QComboBox;
class QFormLayout;
class QLabel;
class QTabWidget;
class QVBoxLayout;

namespace notex::ui {

// Редактирует выбранное сообщение и отдельную кнопку; образец не выполняет файловые действия.
class MessageAppearancePage final : public QWidget {
    Q_OBJECT
  public:
    explicit MessageAppearancePage(QWidget* parent = nullptr);

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    using GetterColor = std::function<QColor(const MessageAppearance&)>;
    using SetterColor = std::function<void(MessageAppearance&, const QColor&)>;
    [[nodiscard]] MessageKind selectedKind() const;
    [[nodiscard]] int selectedButton() const;
    void change(const std::function<void(MessageAppearance&)>& setter);
    void reload();
    void refreshControls();
    void showPreview();
    void showChanges();
    void addSurface(QVBoxLayout* layout, bool button);
    void addColor(QFormLayout* form, const QString& label, const QString& name, GetterColor getter,
                  SetterColor setter);
    void addCheck(QFormLayout* form, const QString& label, const QString& name,
                  std::function<bool(const MessageAppearance&)> getter,
                  std::function<void(MessageAppearance&, bool)> setter);
    void addNumber(QFormLayout* form, const QString& label, const QString& name, int maximum,
                   const QString& suffix, std::function<int(const MessageAppearance&)> getter,
                   std::function<void(MessageAppearance&, int)> setter);
    void addFont(QFormLayout* form, const QString& label, const QString& name,
                 MessageFontAppearance MessageAppearance::* member);

    QComboBox* messageCombo_ = nullptr;
    QComboBox* buttonCombo_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QWidget* backdropPage_ = nullptr;
    QLabel* status_ = nullptr;
    QList<std::function<void(const MessageAppearance&)>> refreshers_;
};

} // namespace notex::ui
