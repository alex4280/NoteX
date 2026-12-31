#include "application/portable_settings.h"

#include "ui/animation_settings.h"
#include "ui/appearance_color_settings.h"
#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/custom_color_palette.h"
#include "ui/document_settings.h"
#include "ui/editor_shadow_settings.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/logical_pixel_font.h"
#include "ui/main_window.h"
#include "ui/menu_visibility_settings.h"
#include "ui/message_appearance_settings.h"
#include "ui/notification_appearance_settings.h"
#include "ui/settings_changes.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QPalette>

namespace notex::application {
namespace {

bool persistedProperty(const QByteArray& name) {
    using namespace ui;
    if (isAppearanceColorProperty(name) || isCornerRadiusProperty(name) ||
        isEditorShadowProperty(name) || isFindPanelAppearanceProperty(name) ||
        isNotificationAppearanceProperty(name) || isToolTipAppearanceProperty(name) ||
        name == kDocumentSettingsProperty || name == kMenuVisibilityProperty ||
        name == "notexAnimationsEnabled" || name == "notexAnimationTiming" ||
        name == "notexQtAnimationEffects" || name == "notexContextMenuFont" ||
        name == "notexContextMenuTextColor" || name == "notexToolTipFont" ||
        name == "notexToolTipTextColor" || name == "notexInactiveContextMenuFont" ||
        name == "notexInactiveContextMenuTextColor") {
        return true;
    }
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
        if (name == QByteArray("notexAnimation_") +
                        animationSettingId(static_cast<AnimationRole>(i)).toLatin1()) {
            return true;
        }
    }
    for (int i = 0; i < static_cast<int>(MessageKind::Count); ++i) {
        if (name == QByteArray("notexMessageAppearance.") +
                        messageKindSettingId(static_cast<MessageKind>(i)).toLatin1()) {
            return true;
        }
    }
    for (int i = static_cast<int>(CornerRadiusRole::TabListMenu);
         i <= static_cast<int>(CornerRadiusRole::FindFilterMenu); ++i) {
        for (const char* field : {"background", "selection", "separator", "shadowEnabled",
                                  "shadowWidth", "shadowColor", "shadowIntensity"}) {
            if (name ==
                QByteArray("notexContextMenuAppearance_") + QByteArray::number(i) + '_' + field) {
                return true;
            }
        }
    }
    return false;
}

void textColor(QPalette& palette, const QColor& color) {
    for (auto role :
         {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText}) {
        palette.setColor(role, color);
    }
}

} // namespace

PortableSettings::PortableSettings(const PortableStorage& storage, QApplication& application)
    : storage_(storage), application_(application) {}

QVariantMap PortableSettings::applicationValues() const {
    QVariantMap properties;
    for (const QByteArray& name : application_.dynamicPropertyNames()) {
        if (persistedProperty(name)) {
            properties.insert(QString::fromLatin1(name), application_.property(name.constData()));
        }
    }
    return {{QStringLiteral("properties"), properties},
            {QStringLiteral("customColors"), ui::customColorValues()},
            {QStringLiteral("font"), application_.font()},
            {QStringLiteral("textColor"), application_.palette().color(QPalette::WindowText)}};
}

StorageResult PortableSettings::load() {
    using namespace ui;
    const auto loaded = storage_.load();
    if (!loaded.succeeded()) {
        return loaded;
    }
    const auto shared = loaded.values.value(QStringLiteral("application")).toMap();
    const auto propertiesValue = shared.value(QStringLiteral("properties"), QVariantMap{});
    if (propertiesValue.metaType().id() != QMetaType::QVariantMap) {
        return {{},
                QCoreApplication::translate("PortableSettings",
                                            "Повреждён формат общих настроек:\n%1\n\n"
                                            "Исходный файл сохранён без изменений.")
                    .arg(QDir::toNativeSeparators(storage_.settingsFilePath()))};
    }
    QVariantMap properties = propertiesValue.toMap();
    const auto documentsValue =
        properties.constFind(QString::fromLatin1(kDocumentSettingsProperty));
    if (documentsValue != properties.cend() &&
        (documentsValue->metaType().id() != QMetaType::QVariantMap ||
         !documentSettingsFromValues(documentsValue->toMap()))) {
        return {{},
                QCoreApplication::translate("PortableSettings",
                                            "Повреждены настройки документов и вкладок:\n%1\n\n"
                                            "Исходный файл сохранён без изменений. Исправьте "
                                            "файл настроек или восстановите его из копии.")
                    .arg(QDir::toNativeSeparators(storage_.settingsFilePath()))};
    }
    const auto menusValue = properties.constFind(QString::fromLatin1(kMenuVisibilityProperty));
    if (menusValue != properties.cend() && (menusValue->metaType().id() != QMetaType::QVariantMap ||
                                            !validMenuVisibilityValues(menusValue->toMap()))) {
        return {{},
                QCoreApplication::translate("PortableSettings",
                                            "Повреждены настройки отображения функций:\n%1\n\n"
                                            "Исходный файл сохранён без изменений. Исправьте "
                                            "файл настроек или восстановите его из копии.")
                    .arg(QDir::toNativeSeparators(storage_.settingsFilePath()))};
    }
    installContextMenuStyle(application_);
    initializeAnimationSettings(application_);
    initializeCornerRadiusSettings(application_);
    initializeSettingsChangeTracking(application_);
    // При первом запуске сохраняем прежнюю общую палитру Qt без изменения её источника.
    // В следующих запусках все 16 цветов заменяются переносимой палитрой до создания UI.
    const auto legacyPalette = customColorValues();
    restoreCustomColors(shared
                            .value(QStringLiteral("customColors"),
                                   loaded.values.isEmpty() ? legacyPalette : QVariantList{})
                            .toList());
    windowValues_ = loaded.values.value(QStringLiteral("window")).toMap();
    const bool migrate = !QFileInfo::exists(storage_.settingsFilePath()) &&
                         QFileInfo::exists(storage_.legacyMessagesFilePath());
    if (migrate) {
        const auto legacy = storage_.loadLegacyMessages();
        if (!legacy.succeeded()) {
            return legacy;
        }
        for (auto it = legacy.values.cbegin(); it != legacy.values.cend(); ++it) {
            properties.insert(QStringLiteral("notexMessageAppearance.") + it.key(), it.value());
        }
    }
    const QVariant font = shared.value(QStringLiteral("font"));
    if (font.metaType().id() == QMetaType::QFont) {
        application_.setFont(font.value<QFont>());
    }
    const QColor color = shared.value(QStringLiteral("textColor")).value<QColor>();
    if (color.isValid()) {
        auto palette = application_.palette();
        textColor(palette, color);
        application_.setPalette(palette);
    }
    for (auto it = properties.cbegin(); it != properties.cend(); ++it) {
        const auto name = it.key().toLatin1();
        if (persistedProperty(name)) {
            application_.setProperty(name.constData(), it.value());
        }
    }
    // Применяем ограничения существующих setters до создания окон и документов.
    const auto documents = documentSettings(application_);
    setDocumentSettings(application_, documents);
    for (int i = 0; i < static_cast<int>(AnimationRole::Count); ++i) {
        const auto role = static_cast<AnimationRole>(i);
        setAnimationSettings(application_, role, animationSettings(application_, role));
    }
    setAnimationTiming(application_, animationTiming(application_));
    setQtAnimationEffects(application_, qtAnimationEffects(application_));
    for (int i = 0; i < static_cast<int>(MessageKind::Count); ++i) {
        const auto kind = static_cast<MessageKind>(i);
        const auto name =
            QByteArray("notexMessageAppearance.") + messageKindSettingId(kind).toLatin1();
        if (application_.property(name.constData()).isValid()) {
            setMessageAppearance(application_, kind, messageAppearance(application_, kind));
        }
    }
    if (migrate) {
        const QVariantMap values{{QStringLiteral("application"), applicationValues()},
                                 {QStringLiteral("window"), windowValues_}};
        const auto saved = storage_.save(values);
        if (!saved.succeeded()) {
            return saved;
        }
        const auto verified = storage_.load();
        if (!verified.succeeded() || verified.values != values) {
            return {{},
                    QCoreApplication::translate(
                        "PortableSettings", "Не удалось проверить перенос прежних настроек. "
                                            "Исходный NoteX.messages.ini сохранён без изменений.")};
        }
    }
    return {};
}

void PortableSettings::restoreWindow(ui::MainWindow& window) const {
    window.restoreSettings(windowValues_);
}

StorageResult PortableSettings::saveWindow(const ui::MainWindow& window) {
    auto values = window.persistentSettingsValues();
    const auto saved = storage_.save(
        {{QStringLiteral("application"), applicationValues()}, {QStringLiteral("window"), values}});
    if (saved.succeeded()) {
        windowValues_ = values;
    }
    return saved;
}

} // namespace notex::application
