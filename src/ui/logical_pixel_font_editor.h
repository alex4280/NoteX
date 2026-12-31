#pragma once

#include <QColor>
#include <QFont>
#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QWidget;

namespace notex::ui {
class SettingsColorButton;

// Выбирает семейство, начертание, размер, хинтинг и цвет текста с локальным образцом.
class LogicalPixelFontEditor final : public QWidget {
    Q_OBJECT

  public:
    // Если цвет настраивается отдельным полем, редактор меняет только шрифт.
    explicit LogicalPixelFontEditor(const QFont& initialFont, QWidget* parent = nullptr,
                                    bool editColor = true);

    [[nodiscard]] QFont currentFont() const;
    void setCurrentFont(const QFont& font);

    [[nodiscard]] QColor currentColor() const;
    void setCurrentColor(const QColor& color);

  signals:
    // Изменения пользователя применяются сразу; setCurrentFont/setCurrentColor только обновляют UI.
    void appearanceChanged(const QFont& font, const QColor& color);

  private:
    void populateFamilies();
    void repopulateStyles(const QString& preferredStyle);
    void updateSelectedFont();
    void updatePreview();

    QFont selectedFont_;
    QColor selectedColor_;
    SettingsColorButton* colorButton_ = nullptr;
    QComboBox* familyComboBox_ = nullptr;
    QComboBox* styleComboBox_ = nullptr;
    QComboBox* hintingComboBox_ = nullptr;
    QSpinBox* pixelSizeSpinBox_ = nullptr;
    QLabel* previewLabel_ = nullptr;
    bool updatingControls_ = false;
};

} // namespace notex::ui
