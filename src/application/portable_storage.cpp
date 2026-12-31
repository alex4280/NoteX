#include "application/portable_storage.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QSaveFile>
#include <QSettings>
#include <QTemporaryFile>

namespace notex::application {
namespace {

QString text(const char* value) { return QCoreApplication::translate("PortableStorage", value); }

StorageResult failure(const QString& path, const QString& detail) {
    return {{},
            text("Не удалось прочитать или сохранить служебные данные NoteX:\n%1\n\n%2\n\n"
                 "Перенесите всю папку NoteX в доступное для записи место или проверьте "
                 "права доступа и свободное место. Данные должны храниться рядом с программой.")
                .arg(QDir::toNativeSeparators(path), detail)};
}

bool redirected(const QFileInfo& info) {
    return info.isSymbolicLink()
#ifdef Q_OS_WIN
           || info.isJunction()
#endif
        ;
}

void configure(QSettings& settings) {
    settings.setFallbacksEnabled(false);
    settings.setAtomicSyncRequired(true);
}

constexpr int maximumSize = 4 * 1024 * 1024;
const QByteArray header("[General]\nformatVersion=2\n[Settings]\n");

// Qt 6.8 сохраняет оси и OpenType, но не маску наследуемых атрибутов QFont.
QVariant encodeValue(const QVariant& value) {
    if (value.metaType().id() == QMetaType::QFont) {
        const auto font = value.value<QFont>();
        return QVariantMap{{QStringLiteral("_notexFont"), font},
                           {QStringLiteral("resolveMask"), font.resolveMask()}};
    }
    if (value.metaType().id() == QMetaType::QVariantMap) {
        auto map = value.toMap();
        for (auto it = map.begin(); it != map.end(); ++it)
            it.value() = encodeValue(it.value());
        return map;
    }
    if (value.metaType().id() == QMetaType::QVariantList) {
        auto list = value.toList();
        for (auto& item : list)
            item = encodeValue(item);
        return list;
    }
    return value;
}

QVariant decodeValue(const QVariant& value, bool& valid, bool legacy) {
    if (value.metaType().id() == QMetaType::QVariantMap) {
        auto map = value.toMap();
        if (!legacy && map.contains(QStringLiteral("_notexFont"))) {
            const auto stored = map.value(QStringLiteral("_notexFont"));
            const auto mask = map.value(QStringLiteral("resolveMask"));
            valid = valid && stored.metaType().id() == QMetaType::QFont &&
                    mask.metaType().id() == QMetaType::UInt;
            auto font = stored.value<QFont>();
            font.setResolveMask(mask.toUInt());
            return font;
        }
        if (legacy && map.size() == 1 && map.contains(QStringLiteral("_notexFont"))) {
            QDataStream stream(map.value(QStringLiteral("_notexFont")).toByteArray());
            stream.setVersion(QDataStream::Qt_6_8);
            QVariant font;
            stream >> font;
            valid = valid && stream.status() == QDataStream::Ok && stream.atEnd() &&
                    font.metaType().id() == QMetaType::QFont;
            return font;
        }
        for (auto it = map.begin(); it != map.end(); ++it)
            it.value() = decodeValue(it.value(), valid, legacy);
        return map;
    }
    if (value.metaType().id() == QMetaType::QVariantList) {
        auto list = value.toList();
        for (auto& item : list)
            item = decodeValue(item, valid, legacy);
        return list;
    }
    return value;
}

} // namespace

PortableStorage::PortableStorage(QString applicationDirectory) {
    if (applicationDirectory.isEmpty()) {
        applicationDirectory = QCoreApplication::applicationDirPath();
    }
    const QFileInfo info(applicationDirectory);
    applicationDirectory_ = info.canonicalFilePath();
    if (applicationDirectory_.isEmpty()) {
        applicationDirectory_ = info.absoluteFilePath();
    }
}

QString PortableStorage::applicationDirectory() const { return applicationDirectory_; }
QString PortableStorage::dataDirectory() const {
    return QDir(applicationDirectory_).filePath(QStringLiteral("data"));
}
QString PortableStorage::updatesFilePath() const {
    return QDir(dataDirectory()).filePath(QStringLiteral("updates.ini"));
}

QString PortableStorage::settingsFilePath() const {
    return QDir(dataDirectory()).filePath(QStringLiteral("settings.ini"));
}
QString PortableStorage::legacyMessagesFilePath() const {
    return QDir(applicationDirectory_).filePath(QStringLiteral("NoteX.messages.ini"));
}
QString PortableStorage::instanceLockPath() const {
    return QDir(dataDirectory()).filePath(QStringLiteral("instance.lock"));
}
void PortableStorage::configureQtSettings() const {
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dataDirectory());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, dataDirectory());
#ifndef Q_OS_WIN
    // Конструктор Qt (Scope, organization) явно использует NativeFormat.
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dataDirectory());
    QSettings::setPath(QSettings::NativeFormat, QSettings::SystemScope, dataDirectory());
#endif
}
QString PortableStorage::serverName() const {
    QString identity = applicationDirectory_;
#ifdef Q_OS_WIN
    identity = identity.toCaseFolded();
#endif
    const auto hash = QCryptographicHash::hash(identity.toUtf8(), QCryptographicHash::Sha256);
    const QString name = QStringLiteral("NoteX.portable.") + QString::fromLatin1(hash.toHex());
#ifdef Q_OS_LINUX
    // Абстрактный сокет Linux не создаёт файл в /tmp и не ограничивает длину пути установки.
    return name;
#elif defined(Q_OS_UNIX)
    return QDir(dataDirectory()).filePath(QStringLiteral("instance.socket"));
#else
    return name; // Windows: именованный канал в памяти ОС.
#endif
}

StorageResult PortableStorage::prepare(bool checkSettingsFile) const {
    if (!QFileInfo(applicationDirectory_).isDir()) {
        return failure(applicationDirectory_, text("Папка программы не существует."));
    }
    for (const QString& path : {dataDirectory(), settingsFilePath(), instanceLockPath(),
                                QDir(dataDirectory()).filePath(QStringLiteral("QtProject.ini")),
                                QDir(dataDirectory()).filePath(QStringLiteral("QtProject.conf"))}) {
        if (redirected(QFileInfo(path))) {
            return failure(
                path, text("Служебный путь не должен быть ссылкой на другой каталог или файл."));
        }
    }
    if (!QDir().mkpath(dataDirectory())) {
        return failure(dataDirectory(), text("Не удалось создать папку data."));
    }
    QTemporaryFile probe(QDir(dataDirectory()).filePath(QStringLiteral(".write-test-XXXXXX")));
    if (!probe.open() || probe.write("NoteX") != 5 || !probe.flush()) {
        return failure(dataDirectory(), probe.errorString());
    }
    if (checkSettingsFile && QFileInfo::exists(settingsFilePath())) {
        QFile existing(settingsFilePath());
        if (!existing.open(QIODevice::ReadWrite)) {
            return failure(settingsFilePath(), existing.errorString());
        }
    }
    return {};
}

StorageResult PortableStorage::load() const {
    if (redirected(QFileInfo(dataDirectory())) || redirected(QFileInfo(settingsFilePath()))) {
        return failure(settingsFilePath(), text("Перенаправление служебного пути запрещено."));
    }
    const QFileInfo info(settingsFilePath());
    if (!info.exists()) {
        return {};
    }
    if (!info.isFile())
        return failure(settingsFilePath(), text("Ожидался обычный файл настроек."));
    QFile file(settingsFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return failure(settingsFilePath(), file.errorString());
    }
    const auto damaged = [&] {
        return failure(settingsFilePath(), text("Неизвестный или повреждённый формат настроек. "
                                                "Исходный файл сохранён без изменений."));
    };
    if (file.size() > maximumSize)
        return damaged();
    const auto bytes = file.read(maximumSize + 1);
    if (bytes.size() != file.size() || file.error() != QFileDevice::NoError)
        return damaged();
    bool valid = true;
    if (bytes.startsWith(header)) {
        const auto lines = bytes.sliced(header.size()).split('\n');
        if (lines.size() != 3 || !lines[2].isEmpty() || !lines[0].startsWith("values="))
            return damaged();
        const auto payload = lines[0].sliced(7);
        if (lines[1] !=
            "sha256=" + QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex())
            return damaged();
        QDataStream stream(
            QByteArray::fromBase64(payload, QByteArray::AbortOnBase64DecodingErrors));
        stream.setVersion(QDataStream::Qt_6_8);
        QVariantMap values;
        stream >> values;
        if (stream.status() != QDataStream::Ok || !stream.atEnd())
            return damaged();
        for (const auto& key : {QStringLiteral("application"), QStringLiteral("window")}) {
            if (values.value(key).metaType().id() != QMetaType::QVariantMap)
                return damaged();
        }
        const auto result = decodeValue(values, valid, false).toMap();
        return valid ? StorageResult{result, {}} : damaged();
    }
    // Версия 1 использовала вложенные @Variant и отдельный поток для шрифта.
    if (!bytes.contains("formatVersion=1") || bytes.contains('\0'))
        return damaged();
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    configure(settings);
    const QVariant version = settings.value(QStringLiteral("formatVersion"));
    const QVariant application = settings.value(QStringLiteral("Settings/application"));
    const QVariant window = settings.value(QStringLiteral("Settings/window"));
    if (settings.status() != QSettings::NoError || version.toString() != QStringLiteral("1") ||
        application.metaType().id() != QMetaType::QVariantMap ||
        window.metaType().id() != QMetaType::QVariantMap) {
        return damaged();
    }
    const QVariantMap values{{QStringLiteral("application"), decodeValue(application, valid, true)},
                             {QStringLiteral("window"), decodeValue(window, valid, true)}};
    return valid ? StorageResult{values, {}} : damaged();
}

StorageResult PortableStorage::save(const QVariantMap& values) const {
    const auto ready = prepare();
    if (!ready.succeeded()) {
        return ready;
    }
    if (QFileInfo::exists(settingsFilePath())) {
        const auto previous = load();
        if (!previous.succeeded())
            return previous;
        QFile original(settingsFilePath());
        if (!original.open(QIODevice::ReadOnly))
            return failure(settingsFilePath(), original.errorString());
        if (original.peek(header.size()) != header) {
            // QFile::copy никогда не заменяет существующую резервную копию.
            const auto backup = settingsFilePath() + QStringLiteral(".v1.bak");
            const QFileInfo info(backup);
            if (redirected(info) || (!info.exists() && !QFile::copy(settingsFilePath(), backup)))
                return failure(
                    backup,
                    text("Не удалось создать копию старых настроек. Исходный файл не изменён."));
            // Повторная попытка после прерванной миграции использует только точную копию.
            QFile copy(backup);
            if (!QFileInfo(backup).isFile() || !copy.open(QIODevice::ReadOnly) ||
                copy.size() != original.size() ||
                copy.read(maximumSize + 1) != original.read(maximumSize + 1) ||
                copy.error() != QFileDevice::NoError || original.error() != QFileDevice::NoError)
                return failure(
                    backup,
                    text("Резервная копия отличается от исходных настроек. Оба файла сохранены."));
        }
    }
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_8);
    auto groups = values;
    for (const auto& key : {QStringLiteral("application"), QStringLiteral("window")})
        if (!groups.contains(key))
            groups.insert(key, QVariantMap{});
    stream << encodeValue(groups).toMap();
    const auto payload = bytes.toBase64();
    const auto ini = header + "values=" + payload + "\nsha256=" +
                     QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex() + '\n';
    if (stream.status() != QDataStream::Ok || ini.size() > maximumSize)
        return failure(settingsFilePath(), text("Не удалось подготовить данные настроек."));
    QSaveFile file(settingsFilePath());
    if (!file.open(QIODevice::WriteOnly) || file.write(ini) != ini.size() || !file.commit())
        return failure(settingsFilePath(), file.errorString());
    return {};
}

StorageResult PortableStorage::loadLegacyMessages() const {
    const QString path = legacyMessagesFilePath();
    const QFileInfo info(path);
    if (redirected(info) || (info.exists() && (!info.isFile() || info.size() > maximumSize)))
        return failure(path, text("Не удалось проверить прежний файл настроек сообщений."));
    if (!info.exists()) {
        return {};
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return failure(path, file.errorString());
    }
    QSettings settings(path, QSettings::IniFormat);
    configure(settings);
    settings.beginGroup(QStringLiteral("Messages"));
    QVariantMap messages;
    for (const QString& key : settings.childKeys()) {
        const QVariant value = settings.value(key);
        if (value.metaType().id() != QMetaType::QVariantMap) {
            return failure(
                path,
                text("Повреждённый формат прежних настроек сообщений. Исходный файл не изменён."));
        }
        messages.insert(key, value);
    }
    if (settings.status() != QSettings::NoError) {
        return failure(path, text("Не удалось прочитать прежние настройки сообщений."));
    }
    return {messages, {}};
}

} // namespace notex::application
