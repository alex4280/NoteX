#pragma once

#include "ui/application_palette.h"
#include <QFont>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>

class QApplication;
class QByteArray;

namespace notex::ui {

// Устойчивые виды сообщений: настройки не зависят от перевода текста или имени файла.
enum class MessageKind {
    UnsavedChanges,
    RenameError,
    EncodingError,
    OpenError,
    SaveError,
    StartupError,
    NewWindowError,
    OpenFolderError,
    Count
};

struct MessageSurfaceAppearance final {
    QColor background{QStringLiteral("#f5f5f5")};
    bool borderEnabled = true;
    QColor borderColor{QStringLiteral("#d8d8d8")};
    int borderWidth = 1;
    int radius = 12;
    bool shadowEnabled = true;
    QColor shadowColor{Qt::black};
    int shadowWidth = 8;
    int shadowIntensity = 10;
};

struct MessageButtonAppearance final {
    MessageSurfaceAppearance surface;
    QColor hoverColor{QStringLiteral("#d7d7d7")};
};

struct MessageFontAppearance final {
    QFont font;
    QColor color{Qt::black};
};

struct MessageBackdropAppearance final {
    bool dimEnabled = true;
    QColor dimColor{Qt::white};
    int dimIntensity = 50;
    bool blurEnabled = false;
    int blurRadius = 8;
    QColor blurTintColor{Qt::white};
    int blurTintIntensity = 0;
};

// Единственный источник параметров — свойства QApplication; отрисовка читает их снимок.
struct MessageAppearance final {
    MessageSurfaceAppearance card;
    MessageFontAppearance title;
    MessageFontAppearance message;
    MessageFontAppearance buttonsFont;
    QMap<int, MessageButtonAppearance> buttons;
    MessageBackdropAppearance backdrop;
};

struct MessageButtonDefinition final {
    QString text;
    int result;
};

[[nodiscard]] QString messageKindName(MessageKind kind);
[[nodiscard]] QString messageKindSettingId(MessageKind kind);
[[nodiscard]] QList<MessageButtonDefinition> messageButtonDefinitions(MessageKind kind);
[[nodiscard]] MessageButtonAppearance
defaultMessageButtonAppearance(ApplicationTheme theme = applicationTheme());
[[nodiscard]] MessageAppearance defaultMessageAppearance(const QApplication& application);
[[nodiscard]] MessageAppearance messageAppearance(const QApplication& application, MessageKind kind,
                                                  ApplicationTheme theme = applicationTheme());
void setMessageAppearance(QApplication& application, MessageKind kind,
                          const MessageAppearance& appearance);
[[nodiscard]] bool isMessageAppearanceProperty(const QByteArray& name);
[[nodiscard]] QVariantMap messageAppearanceValues(const MessageAppearance& appearance);

// Только отличия от стандартного оформления, со стабильными ID сообщений и кнопок.
// JSON содержит default/current, цвета #AARRGGBB и размеры в логических px.
// Не читает и не записывает файлы; сохранение выполняет PortableSettings.
[[nodiscard]] QJsonObject messageAppearanceChanges(const QApplication& application);

} // namespace notex::ui
