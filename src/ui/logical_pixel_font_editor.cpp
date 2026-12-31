#include "ui/logical_pixel_font_editor.h"

#include "ui/logical_pixel_font.h"

#include "ui/settings_color_button.h"
#include "ui/settings_controls.h"
#include <QApplication>
#include <QComboBox>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRawFont>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

namespace notex::ui {

namespace {

constexpr int kMinimumFontPixelSize = 1;
constexpr int kMaximumFontPixelSize = 512;
constexpr int kFallbackFontPixelSize = 12;
constexpr int kActualFamilyRole = Qt::UserRole;
constexpr int kOpticalVariantRole = Qt::UserRole + 1;
constexpr int kActualStyleRole = Qt::UserRole;
constexpr int kStyleWeightRole = Qt::UserRole + 1;
constexpr char kSegoeVariableFamily[] = "Segoe UI Variable";

enum class SegoeOpticalVariant {
    None,
    Display,
    Small,
    Text,
};

struct SegoeOpticalFamily {
    SegoeOpticalVariant variant;
    const char* suffix;
    float opticalSize;
};

struct SegoeWeightStyle {
    const char* name;
    int weight;
};

constexpr std::array<SegoeOpticalFamily, 3> kSegoeOpticalFamilies{{
    {SegoeOpticalVariant::Display, "Display", 36.0F},
    {SegoeOpticalVariant::Small, "Small", 8.0F},
    {SegoeOpticalVariant::Text, "Text", 10.5F},
}};

constexpr std::array<SegoeWeightStyle, 5> kSegoeWeightStyles{{
    {"Light", 300},
    {"Semilight", 350},
    {"Regular", 400},
    {"Semibold", 600},
    {"Bold", 700},
}};

[[nodiscard]] QStringView familyWithoutFoundry(const QString& family) {
    const auto suffix = family.lastIndexOf(QStringLiteral(" ["));
    return suffix >= 0 && family.endsWith(QLatin1Char(']')) ? QStringView(family).left(suffix)
                                                            : QStringView(family);
}

[[nodiscard]] bool isCombinedSegoeVariableFamily(const QString& family) {
    return familyWithoutFoundry(family).compare(QLatin1String(kSegoeVariableFamily),
                                                Qt::CaseInsensitive) == 0;
}

[[nodiscard]] QString visibleSegoeFamilyName(const SegoeOpticalVariant variant) {
    for (const SegoeOpticalFamily& opticalFamily : kSegoeOpticalFamilies) {
        if (opticalFamily.variant == variant) {
            return QStringLiteral("%1 %2").arg(QLatin1String(kSegoeVariableFamily),
                                               QLatin1String(opticalFamily.suffix));
        }
    }
    return QLatin1String(kSegoeVariableFamily);
}

[[nodiscard]] QString opticalSuffix(const SegoeOpticalVariant variant) {
    for (const SegoeOpticalFamily& opticalFamily : kSegoeOpticalFamilies) {
        if (opticalFamily.variant == variant) {
            return QLatin1String(opticalFamily.suffix);
        }
    }
    return {};
}

[[nodiscard]] float opticalSize(const SegoeOpticalVariant variant) {
    for (const SegoeOpticalFamily& opticalFamily : kSegoeOpticalFamilies) {
        if (opticalFamily.variant == variant) {
            return opticalFamily.opticalSize;
        }
    }
    return 10.5F;
}

[[nodiscard]] SegoeOpticalVariant opticalVariantFromFamilyName(const QString& family) {
    for (const SegoeOpticalFamily& opticalFamily : kSegoeOpticalFamilies) {
        if (familyWithoutFoundry(family).compare(visibleSegoeFamilyName(opticalFamily.variant),
                                                 Qt::CaseInsensitive) == 0) {
            return opticalFamily.variant;
        }
    }
    return SegoeOpticalVariant::None;
}

[[nodiscard]] SegoeOpticalVariant opticalVariantFromFont(const QFont& font) {
    const QString family = font.family();
    const SegoeOpticalVariant familyVariant = opticalVariantFromFamilyName(family);
    if (familyVariant != SegoeOpticalVariant::None) {
        return familyVariant;
    }
    if (!isCombinedSegoeVariableFamily(family)) {
        return SegoeOpticalVariant::None;
    }

    if (font.isVariableAxisSet(QFont::Tag("opsz"))) {
        const float selectedOpticalSize = font.variableAxisValue(QFont::Tag("opsz"));
        const auto closest = std::min_element(
            kSegoeOpticalFamilies.cbegin(), kSegoeOpticalFamilies.cend(),
            [selectedOpticalSize](const SegoeOpticalFamily& left, const SegoeOpticalFamily& right) {
                return qAbs(left.opticalSize - selectedOpticalSize) <
                       qAbs(right.opticalSize - selectedOpticalSize);
            });
        return closest->variant;
    }

    const QString style =
        font.styleName().isEmpty() ? QFontDatabase::styleString(font) : font.styleName();
    for (const SegoeOpticalFamily& opticalFamily : kSegoeOpticalFamilies) {
        if (style.contains(QLatin1String(opticalFamily.suffix), Qt::CaseInsensitive)) {
            return opticalFamily.variant;
        }
    }

    // Text является стандартным именованным экземпляром Segoe UI Variable с opsz=10.5.
    return SegoeOpticalVariant::Text;
}

[[nodiscard]] int selectedSegoeWeight(const QFont& font) {
    if (font.isVariableAxisSet(QFont::Tag("wght"))) {
        return qRound(font.variableAxisValue(QFont::Tag("wght")));
    }
    return font.weight();
}

[[nodiscard]] QString visibleSegoeStyleName(const QFont& font) {
    const QString style =
        font.styleName().isEmpty() ? QFontDatabase::styleString(font) : font.styleName();
    for (const SegoeWeightStyle& weightStyle : kSegoeWeightStyles) {
        const QString visibleStyle = QLatin1String(weightStyle.name);
        if (style.compare(visibleStyle, Qt::CaseInsensitive) == 0 ||
            style.startsWith(visibleStyle + QLatin1Char(' '), Qt::CaseInsensitive)) {
            return visibleStyle;
        }
    }

    const int selectedWeight = selectedSegoeWeight(font);
    const auto closest = std::min_element(
        kSegoeWeightStyles.cbegin(), kSegoeWeightStyles.cend(),
        [selectedWeight](const SegoeWeightStyle& left, const SegoeWeightStyle& right) {
            return qAbs(left.weight - selectedWeight) < qAbs(right.weight - selectedWeight);
        });
    return QLatin1String(closest->name);
}

[[nodiscard]] QString actualSegoeStyleName(const QString& visibleStyle,
                                           const SegoeOpticalVariant variant) {
    if (variant == SegoeOpticalVariant::Text &&
        visibleStyle.compare(QStringLiteral("Regular"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Regular");
    }
    return QStringLiteral("%1 %2").arg(visibleStyle, opticalSuffix(variant));
}

int usablePixelSize(const QFont& font) {
    if (font.pixelSize() > 0) {
        return font.pixelSize();
    }
    const int applicationPixelSize = QApplication::font().pixelSize();
    return applicationPixelSize > 0 ? applicationPixelSize : kFallbackFontPixelSize;
}

} // namespace

LogicalPixelFontEditor::LogicalPixelFontEditor(const QFont& initialFont, QWidget* parent,
                                               bool editColor)
    : QWidget(parent), selectedFont_(initialFont) {
    setObjectName(QStringLiteral("logicalPixelFontDialog"));

    familyComboBox_ = new SettingsComboBox(this);
    familyComboBox_->setObjectName(QStringLiteral("fontFamilyComboBox"));
    familyComboBox_->setEditable(true);
    familyComboBox_->setInsertPolicy(QComboBox::NoInsert);
    familyComboBox_->setMaxVisibleItems(20);
    populateFamilies();

    styleComboBox_ = new SettingsComboBox(this);
    styleComboBox_->setObjectName(QStringLiteral("fontStyleComboBox"));

    hintingComboBox_ = new SettingsComboBox(this);
    hintingComboBox_->setObjectName(QStringLiteral("fontHintingComboBox"));
    hintingComboBox_->addItem(tr("Системный (по умолчанию)"),
                              static_cast<int>(QFont::PreferDefaultHinting));
    hintingComboBox_->setItemData(hintingComboBox_->count() - 1,
                                  tr("Уровень хинтинга выбирают Windows и Qt для текущего шрифта."),
                                  Qt::ToolTipRole);
    hintingComboBox_->addItem(tr("Выключен"), static_cast<int>(QFont::PreferNoHinting));
    hintingComboBox_->setItemData(
        hintingComboBox_->count() - 1,
        tr("Контуры не привязываются к пиксельной сетке и масштабируются равномерно."),
        Qt::ToolTipRole);
    hintingComboBox_->addItem(tr("Только по вертикали"),
                              static_cast<int>(QFont::PreferVerticalHinting));
    hintingComboBox_->setItemData(
        hintingComboBox_->count() - 1,
        tr("Высота и базовая линия выравниваются по пикселям, ширина остаётся свободной."),
        Qt::ToolTipRole);
    hintingComboBox_->addItem(tr("Полный"), static_cast<int>(QFont::PreferFullHinting));
    hintingComboBox_->setItemData(
        hintingComboBox_->count() - 1,
        tr("Контуры привязываются к пикселям и по вертикали, и по горизонтали."), Qt::ToolTipRole);

    pixelSizeSpinBox_ = new SettingsSpinBox(this);
    pixelSizeSpinBox_->setObjectName(QStringLiteral("fontPixelSizeSpinBox"));
    pixelSizeSpinBox_->setRange(kMinimumFontPixelSize, kMaximumFontPixelSize);
    pixelSizeSpinBox_->setSuffix(tr(" px"));
    pixelSizeSpinBox_->setAccelerated(true);

    selectedColor_ = palette().color(QPalette::WindowText);
    if (editColor) {
        colorButton_ = new SettingsColorButton(this);
        colorButton_->setObjectName(QStringLiteral("fontColorButton"));
        colorButton_->setAccessibleName(tr("Выбрать цвет шрифта"));
        connect(colorButton_, &QPushButton::clicked, this, [this] {
            colorButton_->choose(tr("Цвет шрифта"), selectedColor_, [this](const QColor& color) {
                setCurrentColor(color);
                emit appearanceChanged(selectedFont_, selectedColor_);
            });
        });
    }

    auto* rootLayout = new QVBoxLayout(this);
    auto* formLayout = addSettingsCard(rootLayout, {});
    formLayout->addRow(tr("&Семейство:"), familyComboBox_);
    formLayout->addRow(tr("&Начертание:"), styleComboBox_);
    formLayout->addRow(tr("&Размер:"), pixelSizeSpinBox_);
    formLayout->addRow(tr("&Хинтинг:"), hintingComboBox_);
    if (colorButton_)
        formLayout->addRow(tr("&Цвет шрифта:"), colorButton_);

    previewLabel_ = new QLabel(tr("NoteX — AaБб 0123456789"), this);
    previewLabel_->setObjectName(QStringLiteral("fontPreviewLabel"));
    previewLabel_->setProperty("notexSettingsPreview", true);
    previewLabel_->setAlignment(Qt::AlignCenter);
    previewLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    previewLabel_->setWordWrap(true);
    auto* previewForm =
        addSettingsCard(rootLayout, tr("Образец"), QStringLiteral("fontPreviewCard"));
    // Сохраняем прежнюю высоту видимой поверхности образца вместе с отступами карточки.
    auto* previewCard = previewForm->parentWidget();
    previewCard->setMinimumHeight(96);
    previewCard->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    previewForm->addRow(previewLabel_);
    rootLayout->addStretch();

    connect(familyComboBox_, &QComboBox::currentIndexChanged, this, [this](const int) {
        if (updatingControls_) {
            return;
        }
        const QString preferredStyle = styleComboBox_->currentText();
        repopulateStyles(preferredStyle);
        updateSelectedFont();
    });
    connect(familyComboBox_->lineEdit(), &QLineEdit::editingFinished, this, [this] {
        const int matchingIndex =
            familyComboBox_->findText(familyComboBox_->currentText(), Qt::MatchFixedString);
        if (matchingIndex >= 0) {
            familyComboBox_->setCurrentIndex(matchingIndex);
        } else if (familyComboBox_->currentIndex() >= 0) {
            familyComboBox_->setEditText(
                familyComboBox_->itemText(familyComboBox_->currentIndex()));
        }
    });
    connect(styleComboBox_, &QComboBox::currentIndexChanged, this,
            [this](const int) { updateSelectedFont(); });
    connect(pixelSizeSpinBox_, &QSpinBox::valueChanged, this,
            [this](const int) { updateSelectedFont(); });
    connect(hintingComboBox_, &QComboBox::currentIndexChanged, this,
            [this](const int) { updateSelectedFont(); });

    setCurrentFont(initialFont);
    for (auto* label : findChildren<QLabel*>())
        label->setWordWrap(true);
}

QFont LogicalPixelFontEditor::currentFont() const { return selectedFont_; }

void LogicalPixelFontEditor::setCurrentFont(const QFont& font) {
    selectedFont_ = toLogicalPixelFont(font);
    selectedFont_.setPixelSize(usablePixelSize(font));

    updatingControls_ = true;
    const SegoeOpticalVariant opticalVariant = opticalVariantFromFont(selectedFont_);
    const QString selectedFamily = selectedFont_.family();
    int familyIndex = -1;
    for (int index = 0; index < familyComboBox_->count(); ++index) {
        const auto rowVariant = static_cast<SegoeOpticalVariant>(
            familyComboBox_->itemData(index, kOpticalVariantRole).toInt());
        const QString rowFamily = familyComboBox_->itemData(index, kActualFamilyRole).toString();
        const bool sameFamily = rowVariant == SegoeOpticalVariant::None
                                    ? rowFamily.compare(selectedFamily, Qt::CaseInsensitive) == 0
                                    : rowVariant == opticalVariant;
        if (sameFamily) {
            familyIndex = index;
            break;
        }
    }
    if (familyIndex < 0) {
        const QString resolvedFamily = QFontInfo(selectedFont_).family();
        for (int index = 0; index < familyComboBox_->count(); ++index) {
            if (familyComboBox_->itemData(index, kActualFamilyRole)
                    .toString()
                    .compare(resolvedFamily, Qt::CaseInsensitive) == 0) {
                familyIndex = index;
                break;
            }
        }
    }
    familyComboBox_->setCurrentIndex(std::max(0, familyIndex));
    const SegoeOpticalVariant selectedOpticalVariant =
        static_cast<SegoeOpticalVariant>(familyComboBox_->currentData(kOpticalVariantRole).toInt());
    repopulateStyles(selectedOpticalVariant == SegoeOpticalVariant::None
                         ? (selectedFont_.styleName().isEmpty()
                                ? QFontDatabase::styleString(selectedFont_)
                                : selectedFont_.styleName())
                         : visibleSegoeStyleName(selectedFont_));
    pixelSizeSpinBox_->setValue(selectedFont_.pixelSize());
    const int hintingIndex =
        hintingComboBox_->findData(static_cast<int>(selectedFont_.hintingPreference()));
    hintingComboBox_->setCurrentIndex(std::max(0, hintingIndex));
    updatingControls_ = false;
    {
        const QSignalBlocker blocker(this);
        updateSelectedFont();
    }
}

QColor LogicalPixelFontEditor::currentColor() const { return selectedColor_; }

void LogicalPixelFontEditor::setCurrentColor(const QColor& color) {
    if (!color.isValid()) {
        return;
    }
    selectedColor_ = color;
    updatePreview();
}

void LogicalPixelFontEditor::populateFamilies() {
    familyComboBox_->clear();
    const QStringList families = QFontDatabase::families();
    const bool hasCombinedSegoeVariableFamily =
        QFontDatabase::hasFamily(QLatin1String(kSegoeVariableFamily));
    QSet<QString> shownCaptions;
    const auto addFamily = [&](const QString& caption, const QString& family,
                               const SegoeOpticalVariant variant) {
        const QString key = caption.toCaseFolded();
        if (shownCaptions.contains(key))
            return;
        shownCaptions.insert(key);
        familyComboBox_->addItem(caption, family);
        familyComboBox_->setItemData(familyComboBox_->count() - 1, static_cast<int>(variant),
                                     kOpticalVariantRole);
    };
    for (const QString& family : families) {
        if (isCombinedSegoeVariableFamily(family)) {
            // DirectWrite сообщает Qt одно typographic-семейство. Показываем его WWS-варианты
            // так же, как системный диалог Windows, и сохраняем выбранный вариант через opsz.
            for (const SegoeOpticalFamily& opticalFamily : kSegoeOpticalFamilies) {
                const QString visibleFamily = visibleSegoeFamilyName(opticalFamily.variant);
                addFamily(visibleFamily, QLatin1String(kSegoeVariableFamily),
                          opticalFamily.variant);
            }
            continue;
        }
        const SegoeOpticalVariant variant = opticalVariantFromFamilyName(family);
        if (variant != SegoeOpticalVariant::None) {
            if (!hasCombinedSegoeVariableFamily)
                addFamily(visibleSegoeFamilyName(variant), family, SegoeOpticalVariant::None);
            continue;
        }

        // Только имена предельной длины требуют чтения таблицы шрифта.
        // Остальные семейства, как и раньше, не загружаются при создании списка.
        const QString caption =
            family.size() == 31 ? completeFontFamilyName(
                                      family, QRawFont::fromFont(QFont(family)).fontTable("name"))
                                : family;
        addFamily(caption, family, SegoeOpticalVariant::None);
        // Названия, как и остальные списки настроек, рисуются шрифтом интерфейса.
        // FontRole заставляет Qt измерять и загружать ВСЕ системные шрифты ещё до
        // установки делегата оформления. Выбранный шрифт загружается только для образца.
    }
}

void LogicalPixelFontEditor::repopulateStyles(const QString& preferredStyle) {
    const bool wasUpdatingControls = updatingControls_;
    updatingControls_ = true;

    const QString family = familyComboBox_->currentData(kActualFamilyRole).toString();
    const SegoeOpticalVariant opticalVariant =
        static_cast<SegoeOpticalVariant>(familyComboBox_->currentData(kOpticalVariantRole).toInt());
    styleComboBox_->clear();
    if (opticalVariant != SegoeOpticalVariant::None) {
        for (const SegoeWeightStyle& weightStyle : kSegoeWeightStyles) {
            const QString visibleStyle = QLatin1String(weightStyle.name);
            styleComboBox_->addItem(visibleStyle,
                                    actualSegoeStyleName(visibleStyle, opticalVariant));
            styleComboBox_->setItemData(styleComboBox_->count() - 1, weightStyle.weight,
                                        kStyleWeightRole);
        }
    } else {
        const QStringList styles = QFontDatabase::styles(family);
        for (const QString& style : styles) {
            styleComboBox_->addItem(style, style);
        }
    }

    int preferredIndex = opticalVariant == SegoeOpticalVariant::None
                             ? styleComboBox_->findData(preferredStyle)
                             : styleComboBox_->findText(preferredStyle, Qt::MatchFixedString);
    if (preferredIndex < 0) {
        const int selectedWeight = opticalVariant == SegoeOpticalVariant::None
                                       ? selectedFont_.weight()
                                       : selectedSegoeWeight(selectedFont_);
        const bool selectedItalic = selectedFont_.italic();
        for (int index = 0; index < styleComboBox_->count(); ++index) {
            const QString style = styleComboBox_->itemData(index, kActualStyleRole).toString();
            const int weight = opticalVariant == SegoeOpticalVariant::None
                                   ? QFontDatabase::weight(family, style)
                                   : styleComboBox_->itemData(index, kStyleWeightRole).toInt();
            const bool italic = opticalVariant == SegoeOpticalVariant::None
                                    ? QFontDatabase::italic(family, style)
                                    : false;
            if (weight == selectedWeight && italic == selectedItalic) {
                preferredIndex = index;
                break;
            }
        }
    }
    styleComboBox_->setCurrentIndex(std::max(0, preferredIndex));
    updatingControls_ = wasUpdatingControls;
}

void LogicalPixelFontEditor::updateSelectedFont() {
    if (updatingControls_) {
        return;
    }

    const QString previousFamily = selectedFont_.family();
    const QString family = familyComboBox_->currentData(kActualFamilyRole).toString();
    const SegoeOpticalVariant opticalVariant =
        static_cast<SegoeOpticalVariant>(familyComboBox_->currentData(kOpticalVariantRole).toInt());
    const QString style = styleComboBox_->currentData(kActualStyleRole).toString();
    selectedFont_.setFamilies({family});
    selectedFont_.setStyleName(style);
    if (opticalVariant != SegoeOpticalVariant::None) {
        const int weight = styleComboBox_->currentData(kStyleWeightRole).toInt();
        selectedFont_.setVariableAxis(QFont::Tag("opsz"), opticalSize(opticalVariant));
        selectedFont_.setVariableAxis(QFont::Tag("wght"), static_cast<float>(weight));
        selectedFont_.setStyle(QFont::StyleNormal);
        selectedFont_.setWeight(static_cast<QFont::Weight>(weight));
        selectedFont_.setItalic(false);
    } else {
        if (isCombinedSegoeVariableFamily(previousFamily) ||
            opticalVariantFromFamilyName(previousFamily) != SegoeOpticalVariant::None) {
            selectedFont_.unsetVariableAxis(QFont::Tag("opsz"));
            selectedFont_.unsetVariableAxis(QFont::Tag("wght"));
        }
        if (!style.isEmpty()) {
            selectedFont_.setWeight(
                static_cast<QFont::Weight>(QFontDatabase::weight(family, style)));
            selectedFont_.setItalic(QFontDatabase::italic(family, style));
        }
    }
    selectedFont_.setPixelSize(pixelSizeSpinBox_->value());
    selectedFont_.setHintingPreference(
        static_cast<QFont::HintingPreference>(hintingComboBox_->currentData().toInt()));
    updatePreview();
    emit appearanceChanged(selectedFont_, selectedColor_);
}

void LogicalPixelFontEditor::updatePreview() {
    previewLabel_->setFont(selectedFont_);
    const auto rules = QStringLiteral("color: rgba(%1,%2,%3,%4);")
                           .arg(selectedColor_.red())
                           .arg(selectedColor_.green())
                           .arg(selectedColor_.blue())
                           .arg(selectedColor_.alpha());
    if (previewLabel_->styleSheet() != rules)
        previewLabel_->setStyleSheet(rules);
    previewLabel_->ensurePolished();
    QPalette previewPalette = previewLabel_->palette();
    previewPalette.setColor(QPalette::WindowText, selectedColor_);
    previewLabel_->setPalette(previewPalette);

    if (colorButton_)
        setSettingsColorButton(colorButton_, selectedColor_);
}

} // namespace notex::ui
