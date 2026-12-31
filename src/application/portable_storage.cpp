#include "application/portable_storage.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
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

QVariant encodeValue(const QVariant& value) {
    if (value.metaType().id() == QMetaType::QFont) {
        // Вложенные QVariant QSettings сериализует старой версией QDataStream.
        // Отдельная версия сохраняет OpenType features и оси вариативных шрифтов Qt 6.8.
        QByteArray bytes;
        QDataStream stream(&bytes, QIODevice::WriteOnly);
        stream.setVersion(QDataStream::Qt_6_8);
        stream << value;
        return QVariantMap{{QStringLiteral("_notexFont"), bytes}};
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

QVariant decodeValue(const QVariant& value, bool& valid) {
    if (value.metaType().id() == QMetaType::QVariantMap) {
        auto map = value.toMap();
        if (map.size() == 1 && map.contains(QStringLiteral("_notexFont"))) {
            QDataStream stream(map.value(QStringLiteral("_notexFont")).toByteArray());
            stream.setVersion(QDataStream::Qt_6_8);
            QVariant font;
            stream >> font;
            valid = valid && stream.status() == QDataStream::Ok && stream.atEnd() &&
                    font.metaType().id() == QMetaType::QFont;
            return font;
        }
        for (auto it = map.begin(); it != map.end(); ++it)
            it.value() = decodeValue(it.value(), valid);
        return map;
    }
    if (value.metaType().id() == QMetaType::QVariantList) {
        auto list = value.toList();
        for (auto& item : list)
            item = decodeValue(item, valid);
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
    if (!QFileInfo::exists(settingsFilePath())) {
        return {};
    }
    QFile file(settingsFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return failure(settingsFilePath(), file.errorString());
    }
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    configure(settings);
    const QVariant version = settings.value(QStringLiteral("formatVersion"));
    const QVariant application = settings.value(QStringLiteral("Settings/application"));
    const QVariant window = settings.value(QStringLiteral("Settings/window"));
    if (settings.status() != QSettings::NoError || version.toInt() != 1 ||
        application.metaType().id() != QMetaType::QVariantMap ||
        window.metaType().id() != QMetaType::QVariantMap) {
        return failure(settingsFilePath(), text("Неизвестный или повреждённый формат настроек. "
                                                "Исходный файл сохранён без изменений."));
    }
    bool valid = true;
    const QVariantMap values{{QStringLiteral("application"), decodeValue(application, valid)},
                             {QStringLiteral("window"), decodeValue(window, valid)}};
    if (!valid)
        return failure(settingsFilePath(),
                       text("Повреждены данные шрифта. Исходный файл сохранён без изменений."));
    return {values, {}};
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
    }
    // Новый объект не остаётся с отложенной записью после ошибки: sync проверяется здесь.
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    configure(settings);
    settings.setValue(QStringLiteral("formatVersion"), 1);
    settings.setValue(QStringLiteral("Settings/application"),
                      encodeValue(values.value(QStringLiteral("application"), QVariantMap{})));
    settings.setValue(QStringLiteral("Settings/window"),
                      encodeValue(values.value(QStringLiteral("window"), QVariantMap{})));
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        return failure(settingsFilePath(), text("Не удалось завершить атомарную запись настроек."));
    }
    return {};
}

StorageResult PortableStorage::loadLegacyMessages() const {
    const QString path = legacyMessagesFilePath();
    if (!QFileInfo::exists(path)) {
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
