#include "ui/message_appearance_settings.h"

#include "ui/logical_pixel_font.h"
#include "ui/settings_changes.h"

#include <QApplication>
#include <QByteArray>
#include <QCoreApplication>
#include <QVariantMap>

#include <algorithm>
#include <array>

namespace notex::ui {
namespace {

constexpr std::array<const char*, static_cast<int>(MessageKind::Count)> kKeys{
    "unsavedChanges", "renameError",  "encodingError",  "openError",
    "saveError",      "startupError", "newWindowError", "openFolderError"};
constexpr char kPrefix[] = "notexMessageAppearance.";

QString text(const char* value) { return QCoreApplication::translate("MessageAppearance", value); }

QByteArray propertyName(const MessageKind kind) {
    const int index = static_cast<int>(kind);
    return index >= 0 && index < static_cast<int>(kKeys.size())
               ? QByteArray(kPrefix) + kKeys[static_cast<std::size_t>(index)]
               : QByteArray();
}

QColor color(const QVariantMap& values, const char* key, const QColor& fallback) {
    const QColor value = values.value(QString::fromLatin1(key)).value<QColor>();
    return value.isValid() ? value : fallback;
}

int number(const QVariantMap& values, const char* key, const int fallback, const int minimum,
           const int maximum) {
    bool valid = false;
    const int value = values.value(QString::fromLatin1(key)).toInt(&valid);
    return valid ? std::clamp(value, minimum, maximum) : fallback;
}

bool enabled(const QVariantMap& values, const char* key, const bool fallback) {
    const QVariant value = values.value(QString::fromLatin1(key));
    return value.isValid() ? value.toBool() : fallback;
}

QVariantMap surfaceValues(const MessageSurfaceAppearance& value) {
    return {{QStringLiteral("background"), value.background},
            {QStringLiteral("borderEnabled"), value.borderEnabled},
            {QStringLiteral("borderColor"), value.borderColor},
            {QStringLiteral("borderWidth"), value.borderWidth},
            {QStringLiteral("radius"), value.radius},
            {QStringLiteral("shadowEnabled"), value.shadowEnabled},
            {QStringLiteral("shadowColor"), value.shadowColor},
            {QStringLiteral("shadowWidth"), value.shadowWidth},
            {QStringLiteral("shadowIntensity"), value.shadowIntensity}};
}

MessageSurfaceAppearance surface(const QVariantMap& values, MessageSurfaceAppearance value) {
    value.background = color(values, "background", value.background);
    value.borderEnabled = enabled(values, "borderEnabled", value.borderEnabled);
    value.borderColor = color(values, "borderColor", value.borderColor);
    value.borderWidth = number(values, "borderWidth", value.borderWidth, 1, 6);
    value.radius = number(values, "radius", value.radius, 0, 48);
    value.shadowEnabled = enabled(values, "shadowEnabled", value.shadowEnabled);
    value.shadowColor = color(values, "shadowColor", value.shadowColor);
    value.shadowWidth = number(values, "shadowWidth", value.shadowWidth, 1, 24);
    value.shadowIntensity = number(values, "shadowIntensity", value.shadowIntensity, 0, 100);
    return value;
}

QVariantMap fontValues(const MessageFontAppearance& value) {
    return {{QStringLiteral("font"), toLogicalPixelFont(value.font)},
            {QStringLiteral("color"), value.color}};
}

MessageFontAppearance font(const QVariantMap& values, MessageFontAppearance value) {
    const QVariant stored = values.value(QStringLiteral("font"));
    if (stored.canConvert<QFont>()) {
        value.font = toLogicalPixelFont(stored.value<QFont>());
        value.font.setPixelSize(std::clamp(value.font.pixelSize(), 1, 512));
    }
    value.color = color(values, "color", value.color);
    return value;
}

QVariantMap values(const MessageAppearance& value) {
    QVariantMap buttons;
    for (auto it = value.buttons.cbegin(); it != value.buttons.cend(); ++it) {
        QVariantMap button = surfaceValues(it->surface);
        button.insert(QStringLiteral("hoverColor"), it->hoverColor);
        buttons.insert(QString::number(it.key()), button);
    }
    const auto& backdrop = value.backdrop;
    return {{QStringLiteral("card"), surfaceValues(value.card)},
            {QStringLiteral("title"), fontValues(value.title)},
            {QStringLiteral("message"), fontValues(value.message)},
            {QStringLiteral("buttonsFont"), fontValues(value.buttonsFont)},
            {QStringLiteral("buttons"), buttons},
            {QStringLiteral("backdrop"),
             QVariantMap{{QStringLiteral("dimEnabled"), backdrop.dimEnabled},
                         {QStringLiteral("dimColor"), backdrop.dimColor},
                         {QStringLiteral("dimIntensity"), backdrop.dimIntensity},
                         {QStringLiteral("blurEnabled"), backdrop.blurEnabled},
                         {QStringLiteral("blurRadius"), backdrop.blurRadius},
                         {QStringLiteral("blurTintColor"), backdrop.blurTintColor},
                         {QStringLiteral("blurTintIntensity"), backdrop.blurTintIntensity}}}};
}

MessageAppearance defaultsForFont(QFont interfaceFont, const ApplicationTheme theme) {
    MessageAppearance value;
    const int messageSize = std::max(14, toLogicalPixelFont(interfaceFont).pixelSize());
    value.message.font = defaultSegoeFont(messageSize, QFont::Normal, SegoeOpticalSize::Display);
    value.title.font =
        defaultSegoeFont(messageSize + 4, QFont::DemiBold, SegoeOpticalSize::Display);
    value.buttonsFont.font = value.message.font;
    if (theme == ApplicationTheme::Dark) {
        value.card.background = darkPalette::panel;
        value.card.borderColor = darkPalette::border;
        value.title.color = darkPalette::text;
        value.message.color = darkPalette::text;
        value.buttonsFont.color = darkPalette::text;
        value.backdrop.dimColor = Qt::black;
        value.backdrop.blurTintColor = Qt::black;
    }
    return value;
}

MessageAppearance appearance(const MessageKind kind, const QVariantMap& stored,
                             MessageAppearance value, const ApplicationTheme theme) {
    value.card = surface(stored.value(QStringLiteral("card")).toMap(), value.card);
    value.title = font(stored.value(QStringLiteral("title")).toMap(), value.title);
    value.message = font(stored.value(QStringLiteral("message")).toMap(), value.message);
    value.buttonsFont =
        font(stored.value(QStringLiteral("buttonsFont")).toMap(), value.buttonsFont);
    const QVariantMap buttons = stored.value(QStringLiteral("buttons")).toMap();
    for (const auto& definition : messageButtonDefinitions(kind)) {
        const QVariantMap button = buttons.value(QString::number(definition.result)).toMap();
        MessageButtonAppearance style = defaultMessageButtonAppearance(theme);
        style.surface = surface(button, style.surface);
        style.hoverColor = color(button, "hoverColor", style.hoverColor);
        value.buttons.insert(definition.result, style);
    }
    const QVariantMap backdrop = stored.value(QStringLiteral("backdrop")).toMap();
    auto& background = value.backdrop;
    background.dimEnabled = enabled(backdrop, "dimEnabled", background.dimEnabled);
    background.dimColor = color(backdrop, "dimColor", background.dimColor);
    background.dimIntensity = number(backdrop, "dimIntensity", background.dimIntensity, 0, 100);
    background.blurEnabled = enabled(backdrop, "blurEnabled", background.blurEnabled);
    background.blurRadius = number(backdrop, "blurRadius", background.blurRadius, 0, 30);
    background.blurTintColor = color(backdrop, "blurTintColor", background.blurTintColor);
    background.blurTintIntensity =
        number(backdrop, "blurTintIntensity", background.blurTintIntensity, 0, 100);
    return value;
}

} // namespace

QString messageKindSettingId(const MessageKind kind) {
    const int index = static_cast<int>(kind);
    return index >= 0 && index < static_cast<int>(kKeys.size())
               ? QString::fromLatin1(kKeys[static_cast<std::size_t>(index)])
               : QString();
}

QString messageKindName(const MessageKind kind) {
    switch (kind) {
    case MessageKind::UnsavedChanges:
        return text("Сохранить изменения в файле?");
    case MessageKind::RenameError:
        return text("Не удалось переименовать файл");
    case MessageKind::EncodingError:
        return text("Символ нельзя сохранить в Windows-1251");
    case MessageKind::OpenError:
        return text("Не удалось открыть файл");
    case MessageKind::SaveError:
        return text("Не удалось сохранить файл");
    case MessageKind::StartupError:
        return text("Ошибка запуска NoteX");
    case MessageKind::NewWindowError:
        return text("Не удалось открыть новое окно NoteX");
    case MessageKind::OpenFolderError:
        return text("Не удалось открыть папку");
    case MessageKind::Count:
        break;
    }
    return {};
}

QList<MessageButtonDefinition> messageButtonDefinitions(const MessageKind kind) {
    switch (kind) {
    case MessageKind::UnsavedChanges:
        return {{text("Сохранить"), 0}, {text("Не сохранять"), 1}, {text("Отмена"), 2}};
    case MessageKind::StartupError:
        return {{text("Закрыть"), 0}};
    default:
        return {{text("ОК"), 0}};
    }
}

MessageButtonAppearance defaultMessageButtonAppearance(const ApplicationTheme theme) {
    MessageButtonAppearance value;
    value.surface.background = QColor(QStringLiteral("#e4e4e4"));
    value.surface.borderEnabled = false;
    value.surface.shadowEnabled = false;
    value.surface.shadowWidth = 3;
    value.surface.shadowIntensity = 15;
    value.surface.radius = 9;
    if (theme == ApplicationTheme::Dark) {
        value.surface.background = darkPalette::control;
        value.surface.borderColor = darkPalette::border;
        value.hoverColor = darkPalette::hover;
    }
    return value;
}

MessageAppearance defaultMessageAppearance(const QApplication& application) {
    return defaultsForFont(application.font(), applicationTheme());
}

MessageAppearance messageAppearance(const QApplication& application, const MessageKind kind,
                                    const ApplicationTheme theme) {
    const QByteArray name = propertyName(kind);
    const auto darkDefaults = defaultsForFont(application.font(), ApplicationTheme::Dark);
    const auto darkValues = values(appearance(kind, {}, darkDefaults, ApplicationTheme::Dark));
    return appearance(kind, themeAppearanceValues(application, name, darkValues, theme),
                      defaultsForFont(application.font(), theme), theme);
}

void setMessageAppearance(QApplication& application, const MessageKind kind,
                          const MessageAppearance& value) {
    const QByteArray name = propertyName(kind);
    if (!name.isEmpty()) {
        const auto theme = applicationTheme();
        const auto darkDefaults = defaultsForFont(application.font(), ApplicationTheme::Dark);
        const auto darkValues = values(appearance(kind, {}, darkDefaults, ApplicationTheme::Dark));
        setThemeAppearanceValues(
            application, name,
            values(appearance(kind, values(value), defaultMessageAppearance(application), theme)),
            darkValues);
    }
}

bool isMessageAppearanceProperty(const QByteArray& name) { return name.startsWith(kPrefix); }

QVariantMap messageAppearanceValues(const MessageAppearance& appearance) {
    return values(appearance);
}

QJsonObject messageAppearanceChanges(const QApplication& application) {
    QJsonObject messages;
    for (int index = 0; index < static_cast<int>(MessageKind::Count); ++index) {
        const auto kind = static_cast<MessageKind>(index);
        const QJsonObject changes = settingsDifferences(
            values(appearance(
                kind, {},
                defaultsForFont(initialInterfaceFont(application), ApplicationTheme::Light),
                ApplicationTheme::Light)),
            values(messageAppearance(application, kind, ApplicationTheme::Light)));
        if (changes.isEmpty()) {
            continue;
        }
        QJsonObject buttonNames;
        for (const auto& button : messageButtonDefinitions(kind)) {
            buttonNames.insert(QString::number(button.result), button.text);
        }
        messages.insert(QString::fromLatin1(kKeys[static_cast<std::size_t>(index)]),
                        QJsonObject{{QStringLiteral("name"), messageKindName(kind)},
                                    {QStringLiteral("buttonNames"), buttonNames},
                                    {QStringLiteral("changes"), changes}});
    }
    return {{QStringLiteral("format"), QStringLiteral("NoteX.messageAppearanceChanges")},
            {QStringLiteral("version"), 1},
            {QStringLiteral("units"),
             QJsonObject{{QStringLiteral("length"), QStringLiteral("logical px")},
                         {QStringLiteral("colors"), QStringLiteral("#AARRGGBB")},
                         {QStringLiteral("intensity"), QStringLiteral("percent")},
                         {QStringLiteral("fontEnums"), QStringLiteral("Qt 6 QFont")}}},
            {QStringLiteral("messages"), messages}};
}

} // namespace notex::ui
