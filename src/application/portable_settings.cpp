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
#include "ui/settings_appearance.h"
#include "ui/settings_changes.h"
#include "ui/smooth_scroll.h"
#include "ui/status_bar_settings.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QFont>

namespace notex::application {
namespace {

bool persistedProperty(const QByteArray& name) {
    using namespace ui;
    if (isSettingsAppearanceProperty(name) || name == "notexSmoothScroll" ||
        name == "notexSettingsChangesAdditionalInstruction" || isAppearanceColorProperty(name) ||
        isCornerRadiusProperty(name) || isEditorShadowProperty(name) ||
        isFindPanelAppearanceProperty(name) || isNotificationAppearanceProperty(name) ||
        isToolTipAppearanceProperty(name) || name == kDocumentSettingsProperty ||
        name == kMenuVisibilityProperty || name == "notexAnimationsEnabled" ||
        name == "notexAnimationTiming" || name == "notexQtAnimationEffects" ||
        name == "notexContextMenuFont" || name == "notexContextMenuTextColor" ||
        name == "notexToolTipFont" || name == "notexToolTipTextColor" ||
        name == "notexInactiveContextMenuFont" || name == "notexInactiveContextMenuTextColor") {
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

bool integer(const QVariant& value, int minimum, int maximum) {
    return value.metaType().id() == QMetaType::Int && value.toInt() >= minimum &&
           value.toInt() <= maximum;
}

bool validColor(const QVariant& value) {
    return value.metaType().id() == QMetaType::QColor && value.value<QColor>().isValid();
}

bool validFont(const QVariant& value) {
    if (value.metaType().id() != QMetaType::QFont)
        return false;
    const auto font = value.value<QFont>();
    for (const auto tag : font.variableAxisTags())
        if (!qIsFinite(font.variableAxisValue(tag)))
            return false;
    return font.pixelSize() >= 1 && font.pixelSize() <= 512 && font.weight() >= 1 &&
           font.weight() <= 1000 && font.hintingPreference() <= QFont::PreferFullHinting &&
           font.style() <= QFont::StyleOblique && font.capitalization() <= QFont::Capitalize &&
           (font.resolveMask() & ~static_cast<uint>(QFont::AllPropertiesResolved)) == 0;
}

bool validDarkColors(const QVariant& value) {
    if (value.metaType().id() != QMetaType::QVariantMap)
        return false;
    for (const auto& pair : value.toMap()) {
        const auto change = pair.toMap();
        if (!validColor(change.value("current")) || !validColor(change.value("default")))
            return false;
    }
    return true;
}

enum class Group { Panel, Message, Animation, Scroll };

bool validNumber(Group group, const QString& key, const QVariant& value) {
    if (group == Group::Scroll)
        return key == "step" ? integer(value, 10, 600) : integer(value, 0, 1000);
    if (group == Group::Animation) {
        if (key == "easing") {
            const auto curve = value.toInt();
            return curve == QEasingCurve::Linear || curve == QEasingCurve::OutCubic ||
                   curve == QEasingCurve::InOutCubic || curve == QEasingCurve::InOutSine;
        }
        if (key == "tabScrollSpeed")
            return integer(value, 50, 5000);
        if (key == "cursorFlashTimeMs")
            return integer(value, 100, 5000);
        return integer(value, 0, key == "notificationVisibleMs" ? 60000 : 5000);
    }
    if (key == "borderWidth")
        return integer(value, 1, 6);
    if (key == "shadowWidth")
        return integer(value, 1, group == Group::Message ? 24 : 20);
    if (key == "radius")
        return integer(value, 0, 48);
    if (key == "blurRadius")
        return integer(value, 0, 30);
    return key.endsWith("Intensity") && integer(value, 0, 100);
}

// Вложенные группы используют типы существующих снимков UI. Отсутствующие ключи
// читаются штатными геттерами группы, неизвестные не применяются как свойства Qt.
bool validGroup(const QVariantMap& group, const QVariantMap& defaults, Group kind = Group::Panel) {
    for (auto it = group.cbegin(); it != group.cend(); ++it) {
        const auto& key = it.key();
        const auto expected = defaults.constFind(key);
        if (expected == defaults.cend())
            continue;
        if (it->metaType() != expected->metaType())
            return false;
        switch (it->metaType().id()) {
        case QMetaType::QVariantMap:
            if (!validGroup(it->toMap(), expected->toMap(), kind))
                return false;
            break;
        case QMetaType::QColor:
            if (!validColor(*it))
                return false;
            break;
        case QMetaType::QFont:
            if (!validFont(*it))
                return false;
            break;
        case QMetaType::Double:
            if (!qIsFinite(it->toDouble()) || it->toDouble() < 0 || it->toDouble() > 48)
                return false;
            break;
        case QMetaType::Int:
            if (!validNumber(kind, key, *it))
                return false;
            break;
        default:
            break;
        }
    }
    return true;
}

bool validProperty(const QByteArray& name, const QVariant& value, const QApplication& app) {
    using namespace ui;
    const auto type = value.metaType().id();
    if (isCornerRadiusProperty(name))
        return type == QMetaType::Double && value.toDouble() >= kMinimumCornerRadius &&
               value.toDouble() <= kMaximumCornerRadius;
    if (name == "notexAnimationsEnabled" || name.endsWith("Enabled") ||
        name == "notexSettingsChangesAdditionalInstruction")
        return type == QMetaType::Bool;
    if (name.endsWith("Font"))
        return validFont(value);
    if (name.endsWith("Intensity"))
        return integer(value, 0, 100);
    if (name == "notexFindPanelBorderWidth")
        return integer(value, 1, 6);
    if (name == "notexFindPanelFieldBorderWidth")
        return integer(value, 1, 4);
    if (name == "notexFindPanelFieldShadowWidth" || name == "notexEditorShadowWidth")
        return integer(value, 1, 12);
    if (name.endsWith("Width"))
        return integer(value, 1, 20);
    if (type != QMetaType::QVariantMap)
        return validColor(value) &&
               (name.endsWith("Color") || name.startsWith("notexContextMenuAppearance_"));
    const auto group = value.toMap();
    if (name == kDocumentSettingsProperty)
        return documentSettingsFromValues(group).has_value();
    if (name == kMenuVisibilityProperty)
        return validMenuVisibilityValues(group);
    if (isSettingsAppearanceProperty(name)) {
        for (const auto& param : settingsAppearanceParameters()) {
            const auto it = group.constFind(param.key);
            if (it == group.cend())
                continue;
            if (it->metaType() != param.initial.metaType())
                return false;
            if (param.kind == SettingsAppearanceKind::Number &&
                !integer(*it, param.minimum, param.maximum))
                return false;
            if (param.kind == SettingsAppearanceKind::Font && !validFont(*it))
                return false;
            if (param.kind == SettingsAppearanceKind::Color && !validColor(*it))
                return false;
        }
        return true;
    }
    if (name == "notexSmoothScroll")
        return validGroup(group, scrollSettingsValues(), Group::Scroll);
    if (name == "notexQtAnimationEffects")
        return validGroup(group, defaultQtAnimationEffects(app), Group::Animation);
    if (name == "notexAnimationTiming")
        return validGroup(group, defaultAnimationTiming(app), Group::Animation);
    if (name.startsWith("notexAnimation_"))
        return validGroup(group, {{"enabled", true}, {"durationMs", 0}, {"easing", 0}},
                          Group::Animation);
    if (isNotificationAppearanceProperty(name))
        return validGroup(group, notificationAppearanceValues(defaultNotificationAppearance()));
    if (isToolTipAppearanceProperty(name))
        return validGroup(group, toolTipAppearanceValues(defaultToolTipAppearance()));
    if (isMessageAppearanceProperty(name)) {
        for (int i = 0; i < static_cast<int>(MessageKind::Count); ++i) {
            const auto kind = static_cast<MessageKind>(i);
            if (name == "notexMessageAppearance." + messageKindSettingId(kind).toLatin1())
                return validGroup(group, messageAppearanceValues(messageAppearance(app, kind)),
                                  Group::Message);
        }
    }
    return false;
}

bool validWindow(const QVariantMap& window) {
    if (!integer(window.value("zoomPercent", 100), 10, 500) ||
        !validDarkColors(window.value("darkColors", QVariantMap{})) ||
        !validDarkColors(window.value("darkTitleColors", QVariantMap{})))
        return false;
    for (const auto key : {"editor", "tabs", "statusBar", "notifications", "window", "search",
                           "documentPanels", "titleBarColors", "hiddenCommandBarColors"}) {
        const auto stored = window.value(key, QVariantMap{});
        if (stored.metaType().id() != QMetaType::QVariantMap)
            return false;
        const auto group = stored.toMap();
        for (auto it = group.cbegin(); it != group.cend(); ++it) {
            if (it.key().endsWith("font", Qt::CaseInsensitive) ? !validFont(*it)
                : it.key().endsWith("Color") || QString::fromLatin1(key).endsWith("Colors")
                    ? !validColor(*it)
                    : it->metaType().id() != QMetaType::Bool)
                return false;
        }
    }
    return true;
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
            {QStringLiteral("theme"), static_cast<int>(ui::applicationThemeMode())},
            {QStringLiteral("textRasterization"),
             static_cast<int>(ui::textRasterization(application_))},
            {QStringLiteral("statusBarLayout"), ui::statusBarSettings(application_).values()},
            {QStringLiteral("darkColors"), ui::darkThemeColorChanges(application_)},
            {QStringLiteral("textColor"),
             ui::interfaceTextColor(application_, ui::ApplicationTheme::Light)}};
}

StorageResult PortableSettings::load() {
    using namespace ui;
    loaded_ = false;
    const auto loaded = storage_.load();
    if (!loaded.succeeded()) {
        return loaded;
    }
    const auto shared = loaded.values.value(QStringLiteral("application")).toMap();
    const auto propertiesValue = shared.value(QStringLiteral("properties"), QVariantMap{});
    const auto damaged = [&] {
        return StorageResult{
            {},
            QCoreApplication::translate("PortableSettings",
                                        "Недопустимое значение в настройках NoteX:\n%1\n\n"
                                        "Исходный файл сохранён без изменений.")
                .arg(QDir::toNativeSeparators(storage_.settingsFilePath()))};
    };
    installContextMenuStyle(application_);
    initializeSettingsChangeTracking(application_);
    const auto status = shared.value("statusBarLayout", QVariantMap{});
    const auto layout = statusBarSettingsFromValues(status.toMap());
    const auto mode = shared.value("theme", 0);
    const auto rasterization = shared.value("textRasterization", 0);
    const auto colors = shared.value("customColors", QVariantList{});
    const auto dark = shared.value("darkColors", QVariantMap{});
    const auto window = loaded.values.value("window").toMap();
    if (propertiesValue.metaType().id() != QMetaType::QVariantMap ||
        status.metaType().id() != QMetaType::QVariantMap || !layout ||
        !integer(mode, 0, static_cast<int>(ApplicationThemeMode::Dark)) ||
        !integer(rasterization, 0, static_cast<int>(TextRasterization::FreeTypeLcd)) ||
        (shared.contains("font") && !validFont(shared.value("font"))) ||
        (shared.contains("textColor") && !validColor(shared.value("textColor"))) ||
        colors.metaType().id() != QMetaType::QVariantList || colors.toList().size() > 16 ||
        !validDarkColors(dark) || !validWindow(window))
        return damaged();
    for (const auto& color : colors.toList())
        if (!validColor(color))
            return damaged();

    QVariantMap properties = propertiesValue.toMap();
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
    for (auto it = properties.cbegin(); it != properties.cend(); ++it) {
        const auto name = it.key().toLatin1();
        if (persistedProperty(name) && !validProperty(name, *it, application_))
            return damaged();
    }

    // До установки первого пользовательского значения зафиксирован заводской
    // снимок. Светлые свойства и тёмные переопределения не зависят от темы ОС.
    windowValues_ = window;
    savedValues_ = loaded.values;
    if (shared.contains("font")) {
        const auto font = shared.value("font").value<QFont>();
        if (font != application_.font() || font.resolveMask() != application_.font().resolveMask())
            application_.setFont(font);
    }
    restoreCustomColors(colors.toList());
    setStatusBarSettings(application_, *layout);
    restoreDarkThemeColors(application_, dark.toMap());
    application_.setProperty("interface.textColor", shared.value("textColor"));
    setApplicationThemeMode(application_, static_cast<ApplicationThemeMode>(mode.toInt()));
    applyApplicationPalette(application_);
    setTextRasterization(application_, static_cast<TextRasterization>(rasterization.toInt()));
    for (auto it = properties.cbegin(); it != properties.cend(); ++it) {
        const auto name = it.key().toLatin1();
        if (persistedProperty(name))
            application_.setProperty(name.constData(), *it);
    }
    if (properties.contains("notexToolTipFont"))
        setToolTipFont(application_, toolTipFont(application_));
    if (properties.contains("notexContextMenuFont"))
        setContextMenuFont(application_, contextMenuFont(application_));
    if (properties.contains("notexAnimationTiming"))
        setAnimationTiming(application_, animationTiming(application_));
    if (properties.contains("notexQtAnimationEffects"))
        setQtAnimationEffects(application_, qtAnimationEffects(application_));
    if (properties.contains("notexAnimationsEnabled"))
        applyAnimationEnvironment(application_);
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
        savedValues_ = values;
    }
    loaded_ = true;
    return {};
}

void PortableSettings::restoreWindow(ui::MainWindow& window) const {
    window.restoreSettings(windowValues_);
}

StorageResult PortableSettings::saveWindow(const ui::MainWindow& window) {
    auto values = savedValues_;
    values.insert(QStringLiteral("application"), applicationValues());
    values.insert(QStringLiteral("window"), window.persistentSettingsValues());
    return save(values);
}

QStringList PortableSettings::recentDocuments() const {
    return savedValues_.value(QStringLiteral("recentDocuments")).toStringList();
}

StorageResult PortableSettings::saveRecentDocuments(const QStringList& paths) {
    // Остальные настройки должны остаться такими, как при последнем принятом закрытии окна.
    // При ошибке записи повторим попытку вместе со следующим сохранением настроек.
    savedValues_.insert(QStringLiteral("recentDocuments"), paths);
    return save(savedValues_);
}

StorageResult PortableSettings::save(QVariantMap values) {
    if (!loaded_)
        return {{},
                QCoreApplication::translate("PortableSettings",
                                            "Исходные настройки не были прочитаны.")};
    const auto result = storage_.save(values);
    if (result.succeeded())
        savedValues_ = values;
    return result;
}

} // namespace notex::application
