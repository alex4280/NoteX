#include "ui/file_name_validation.h"

#include <QCoreApplication>

namespace notex::ui {
namespace {
QString text(const char* value) { return QCoreApplication::translate("FileNameValidation", value); }
} // namespace

QString fileNameValidationError(const QString& name) {
    if (name.trimmed().isEmpty()) {
        return text("Введите название файла.");
    }
    if (name == QStringLiteral(".") || name == QStringLiteral("..") ||
        name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\'))) {
        return text("Введите только название файла без пути к другой папке.");
    }
    if (name.contains(QChar::Null)) {
        return text("Название содержит невидимый служебный символ. Введите название заново.");
    }
#ifdef Q_OS_WIN
    // Правила Win32: learn.microsoft.com/windows/win32/fileio/naming-a-file.
    for (const QChar character : name) {
        if (character.unicode() < 32 || QStringLiteral("<>:\"|?*").contains(character)) {
            return text(
                "Название не должно содержать символы < > : \" / \\ | ? * и невидимые служебные "
                "символы.");
        }
    }
    if (name.endsWith(QLatin1Char('.')) || name.endsWith(QLatin1Char(' '))) {
        return text("Название не должно заканчиваться точкой или пробелом.");
    }
    const QString base = name.section(QLatin1Char('.'), 0, 0).toUpper();
    const bool numberedDevice =
        base.size() == 4 &&
        (base.startsWith(QStringLiteral("COM")) || base.startsWith(QStringLiteral("LPT"))) &&
        QStringLiteral("123456789¹²³").contains(base.at(3));
    if (numberedDevice || base == QStringLiteral("CON") || base == QStringLiteral("PRN") ||
        base == QStringLiteral("AUX") || base == QStringLiteral("NUL")) {
        return text("Это название зарезервировано Windows. Выберите другое.");
    }
#endif
    return {};
}

bool sameFileName(const QString& first, const QString& second) {
#ifdef Q_OS_WIN
    return first.compare(second, Qt::CaseInsensitive) == 0;
#else
    return first == second;
#endif
}

} // namespace notex::ui
