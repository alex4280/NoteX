#pragma once

#include "ui/settings_controls.h"

namespace notex::ui {

// Общая поверхность кнопки с двумя зонами: миниатюра и редактируемый RGB-код.
class SettingsColorButton final : public SettingsPushButton {
  public:
    explicit SettingsColorButton(QWidget* parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    void refreshAppearance();
    void refreshColor();
    void choose(const QString& title, const QColor& color,
                std::function<void(const QColor&)> apply);

  protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    QRect swatchRect() const;
    void layoutHex();
    void finishHex(bool apply);

    QLineEdit* hex_ = nullptr;
    QPointer<QWidget> popup_;
    std::function<void(const QColor&)> applyHex_;
    bool editOnClick_ = false;
};

} // namespace notex::ui
