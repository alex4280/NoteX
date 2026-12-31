#include "ui/logical_pixel_font.h"

#include <QApplication>
#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QFontInfo>
#include <QStandardPaths>
#include <QStringConverter>
#include <QWidget>
#include <QtEndian>

#include <algorithm>

namespace notex::ui {

namespace {

constexpr qreal kLogicalPixelsPerPoint = 96.0 / 72.0;
const auto kSegoeVariable = QStringLiteral("Segoe UI Variable");
const auto kSegoe = QStringLiteral("Segoe UI");

using SetTextRasterization = void (*)(int);

SetTextRasterization platformTextRasterization() {
#ifdef Q_OS_WIN
    return reinterpret_cast<SetTextRasterization>(
        QGuiApplication::platformFunction(QByteArrayLiteral("notexSetTextRasterization")));
#else
    return nullptr;
#endif
}

} // namespace

QString completeFontFamilyName(const QString& family, const QByteArray& nameTable) {
    if (family.size() != 31 || nameTable.size() < 6)
        return family;
    const auto read = [&](qsizetype offset) {
        return qFromBigEndian<quint16>(nameTable.constData() + offset);
    };
    const int count = read(2), strings = read(4);
    if (6 + count * 12 > nameTable.size())
        return family;
    for (int index = 0; index < count; ++index) {
        const int record = 6 + index * 12;
        const int platform = read(record), name = read(record + 6);
        if ((platform != 0 && platform != 3) || name != 1)
            continue;
        const int length = read(record + 8), offset = strings + read(record + 10);
        if (length % 2 != 0 || offset < 6 + count * 12 || offset + length > nameTable.size())
            continue;
        QStringDecoder decoder(QStringDecoder::Utf16BE);
        const QString candidate = decoder(QByteArrayView(nameTable).sliced(offset, length));
        if (!decoder.hasError() && candidate.size() > family.size() &&
            candidate.startsWith(family, Qt::CaseInsensitive))
            return candidate;
    }
    return family;
}

int roundedLogicalPixelSize(const qreal pixelSize) noexcept {
    return std::max(1, qRound(pixelSize));
}

int logicalPixelSizeFromPoints(const qreal pointSize) noexcept {
    return roundedLogicalPixelSize(pointSize * kLogicalPixelsPerPoint);
}

void configureApplicationTextRasterization() {
#ifdef Q_OS_WIN
    if (qEnvironmentVariableIsEmpty("NOTEX_QT_TEXT_CONTRAST")) {
        // Сборка Qt из tools/windows/qt сохраняет полутона серых масок при хинтинге.
        // Обычная сборка Qt игнорирует эту переменную.
        qputenv("NOTEX_QT_TEXT_CONTRAST", QByteArrayLiteral("3"));
    }
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        // FreeType выбирает файлы шрифтов и рассчитывает метрики для всех режимов.
        qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("windows:fontengine=freetype"));
    }
#endif
}

bool supportsTextRasterization() { return platformTextRasterization() != nullptr; }

TextRasterization textRasterization(const QApplication& application) {
    return static_cast<TextRasterization>(application.property("notexQtTextRasterization").toInt());
}

void setTextRasterization(QApplication& application, const TextRasterization mode) {
    if (mode == textRasterization(application))
        return;
    if (const auto setMode = platformTextRasterization()) {
        setMode(static_cast<int>(mode));
        for (auto* widget : QApplication::allWidgets()) {
            if (widget->isVisible())
                widget->update();
        }
    }
}

void registerApplicationFonts() {
#ifdef Q_OS_WIN
    if (!QFontDatabase::hasFamily(kSegoeVariable)) {
        const QDir systemFonts(QStandardPaths::writableLocation(QStandardPaths::FontsLocation));
        const QString path = systemFonts.filePath(QStringLiteral("SegUIVar.ttf"));
        if (QFileInfo::exists(path))
            QFontDatabase::addApplicationFont(path);
    }
#endif
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/GolosText.ttf"));
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Inter.ttf"));
#ifdef Q_OS_WIN
    // В Windows с FreeType полужирное начертание может быть отдельным семейством.
    // Дадим Qt зарегистрировать его в Segoe UI до первого подбора по весу.
    // Иначе Qt ищет псевдонимы, перечисляя все установленные семейства.
    const auto semibold = QStringLiteral("Segoe UI Semibold");
    if (!QFontDatabase::hasFamily(kSegoeVariable) && QFontDatabase::hasFamily(kSegoe) &&
        QFontDatabase::hasFamily(semibold)) {
        // Сначала обычные начертания, иначе Qt считает семейство уже заполненным.
        (void)QFontDatabase::styles(kSegoe);
        for (const auto& family :
             {QStringLiteral("Segoe UI Black"), QStringLiteral("Segoe UI Light"), semibold,
              QStringLiteral("Segoe UI Semilight")}) {
            if (QFontDatabase::hasFamily(family))
                (void)QFontDatabase::styles(family);
        }
    }
#endif
}

QFont toLogicalPixelFont(QFont font) {
    if (font.pixelSize() <= 0 && font.pointSizeF() > 0.0) {
        font.setPixelSize(logicalPixelSizeFromPoints(font.pointSizeF()));
    }
    int styleStrategy = static_cast<int>(font.styleStrategy());
    styleStrategy &= ~static_cast<int>(QFont::NoAntialias);
    styleStrategy |=
        static_cast<int>(QFont::PreferAntialias) | static_cast<int>(QFont::NoSubpixelAntialias);
    font.setStyleStrategy(static_cast<QFont::StyleStrategy>(styleStrategy));
    return font;
}

QFont defaultSegoeFont(const int pixelSize, const QFont::Weight weight,
                       const SegoeOpticalSize opticalSize) {
    const bool variable = QFontDatabase::hasFamily(kSegoeVariable);
    QString family = kSegoeVariable;
    if (!variable) {
        family = QFontDatabase::hasFamily(kSegoe)
                     ? kSegoe
                     : QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
    }
    QFont font(family);
    font.setPixelSize(pixelSize);
    font.setStyle(QFont::StyleNormal);
    font.setWeight(weight);
    font.setOverline(false);
    font.setCapitalization(QFont::MixedCase);
    font.setStretch(QFont::Unstretched);
    font.setLetterSpacing(QFont::PercentageSpacing, 100.0);
    font.setWordSpacing(0.0);
    font.setHintingPreference(QFont::PreferVerticalHinting);
    if (variable) {
        const bool display = opticalSize == SegoeOpticalSize::Display;
        // Qt объединяет оптические варианты в одном семействе.
        font.setVariableAxis(QFont::Tag("opsz"), display ? 36.0F : 10.5F);
        font.setVariableAxis(QFont::Tag("wght"), static_cast<float>(weight));
        if (weight == QFont::Normal)
            font.setStyleName(display ? QStringLiteral("Regular Display")
                                      : QStringLiteral("Regular"));
        else if (weight == QFont::DemiBold)
            font.setStyleName(display ? QStringLiteral("Semibold Display")
                                      : QStringLiteral("Semibold Text"));
    } else {
        // Явное начертание не даёт виджетам унаследовать его от шрифта окна.
        font.setStyleName(QFontInfo(font).styleName());
    }
    return toLogicalPixelFont(font);
}

void applyLogicalPixelApplicationFont(QApplication& application) {
    QFont font = toLogicalPixelFont(application.font());
    font.setHintingPreference(QFont::PreferVerticalHinting);
    application.setFont(font);
    setTextRasterization(application, TextRasterization::FreeTypeGray);
}

} // namespace notex::ui
