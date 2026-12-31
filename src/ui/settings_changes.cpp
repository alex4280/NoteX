#include "ui/settings_changes.h"
#include "ui/document_settings.h"

#include "ui/animation_settings.h"

#include "ui/appearance_color_settings.h"
#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/editor_shadow_settings.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/logical_pixel_font.h"
#include "ui/main_window.h"
#include "ui/menu_visibility_settings.h"
#include "ui/message_appearance_settings.h"
#include "ui/notification_appearance_settings.h"

#include "ui/settings_appearance.h"
#include "ui/settings_controls.h"
#include "ui/smooth_scroll.h"
#include "ui/status_bar_settings.h"
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

namespace notex::ui {
namespace {

constexpr char kDefaultsProperty[] = "notexSettingsChangeDefaults";
constexpr char kAdditionalInstructionProperty[] = "notexSettingsChangesAdditionalInstruction";

bool additionalInstructionEnabled(const QApplication& application) {
    const auto value = application.property(kAdditionalInstructionProperty);
    return !value.isValid() || value.toBool();
}

QJsonObject fontDescription(const QFont& font) {
    QJsonObject axes;
    for (const auto tag : font.variableAxisTags()) {
        axes.insert(QString::fromLatin1(tag.toString()),
                    static_cast<double>(font.variableAxisValue(tag)));
    }
    QJsonObject features;
    for (const auto tag : font.featureTags()) {
        features.insert(QString::fromLatin1(tag.toString()),
                        static_cast<qint64>(font.featureValue(tag)));
    }
    return {{QStringLiteral("families"), QJsonArray::fromStringList(font.families())},
            {QStringLiteral("styleName"), font.styleName()},
            {QStringLiteral("pixelSize"), font.pixelSize()},
            {QStringLiteral("weight"), font.weight()},
            {QStringLiteral("style"), font.style()},
            {QStringLiteral("overline"), font.overline()},
            {QStringLiteral("hintingPreference"), font.hintingPreference()},
            {QStringLiteral("styleHint"), font.styleHint()},
            {QStringLiteral("styleStrategy"), font.styleStrategy()},
            {QStringLiteral("capitalization"), font.capitalization()},
            {QStringLiteral("stretch"), font.stretch()},
            {QStringLiteral("fixedPitch"), font.fixedPitch()},
            {QStringLiteral("kerning"), font.kerning()},
            {QStringLiteral("letterSpacingType"), font.letterSpacingType()},
            {QStringLiteral("letterSpacing"), font.letterSpacing()},
            {QStringLiteral("wordSpacing"), font.wordSpacing()},
            {QStringLiteral("variableAxes"), axes},
            {QStringLiteral("features"), features}};
}

QJsonValue jsonValue(const QVariant& value) {
    if (value.metaType().id() == qMetaTypeId<QColor>()) {
        return value.value<QColor>().name(QColor::HexArgb);
    }
    if (value.metaType().id() == qMetaTypeId<QFont>()) {
        return fontDescription(value.value<QFont>());
    }
    if (value.metaType().id() == QMetaType::QVariantMap) {
        QJsonObject result;
        const QVariantMap map = value.toMap();
        for (auto it = map.cbegin(); it != map.cend(); ++it) {
            result.insert(it.key(), jsonValue(it.value()));
        }
        return result;
    }
    return QJsonValue::fromVariant(value);
}

void collectChanges(const QJsonValue& defaults, const QJsonValue& current, const QString& path,
                    QJsonObject& changes) {
    if (defaults == current) {
        return;
    }
    if (defaults.isObject() || current.isObject()) {
        const QJsonObject before = defaults.toObject();
        const QJsonObject after = current.toObject();
        QStringList keys = before.keys();
        for (const auto& key : after.keys()) {
            if (!keys.contains(key)) {
                keys.append(key);
            }
        }
        keys.sort();
        for (const auto& key : keys) {
            collectChanges(before.value(key), after.value(key),
                           path.isEmpty() ? key : path + QLatin1Char('.') + key, changes);
        }
        return;
    }
    // null обозначает, например, добавленную или удалённую ось вариативного шрифта.
    changes.insert(path,
                   QJsonObject{{QStringLiteral("default"),
                                defaults.isUndefined() ? QJsonValue(QJsonValue::Null) : defaults},
                               {QStringLiteral("current"),
                                current.isUndefined() ? QJsonValue(QJsonValue::Null) : current}});
}

QVariantMap applicationValues(const QApplication& application) {
    constexpr auto theme = ApplicationTheme::Light;
    QVariantMap colors;
    for (int index = 0; index < static_cast<int>(AppearanceColorRole::Count); ++index) {
        const auto role = static_cast<AppearanceColorRole>(index);
        colors.insert(appearanceColorSettingId(role), appearanceColor(application, role, theme));
    }
    QVariantMap radii;
    for (int index = 0; index < static_cast<int>(CornerRadiusRole::Count); ++index) {
        const auto role = static_cast<CornerRadiusRole>(index);
        radii.insert(cornerRadiusSettingId(role), cornerRadius(application, role));
    }
    QVariantMap menus;
    // Роли внешних меню расположены перед ролями их пунктов в CornerRadiusRole.
    for (int index = static_cast<int>(CornerRadiusRole::TabListMenu);
         index <= static_cast<int>(CornerRadiusRole::FindFilterMenu); ++index) {
        const auto role = static_cast<CornerRadiusRole>(index);
        const auto menu = contextMenuAppearance(application, role, theme);
        menus.insert(cornerRadiusSettingId(role),
                     QVariantMap{{QStringLiteral("background"), menu.background},
                                 {QStringLiteral("selection"), menu.selection},
                                 {QStringLiteral("separator"), menu.separator},
                                 {QStringLiteral("shadowEnabled"), menu.shadowEnabled},
                                 {QStringLiteral("shadowWidth"), menu.shadowWidth},
                                 {QStringLiteral("shadowColor"), menu.shadowColor},
                                 {QStringLiteral("shadowIntensity"), menu.shadowIntensity}});
    }
    const auto shadow = editorShadowSettings(application, theme);
    const auto find = findPanelAppearance(application, theme);
    return {
        {QStringLiteral("documents"), documentSettingsValues(application)},
        {QStringLiteral("menuVisibility"), menuVisibilityValues(application)},
        {QStringLiteral("statusBarLayout"), statusBarSettings(application).values()},
        {QStringLiteral("animations"), animationSettingsValues(application)},
        {QStringLiteral("interface"),
         QVariantMap{{QStringLiteral("font"), toLogicalPixelFont(application.font())},
                     {QStringLiteral("textRasterization"),
                      static_cast<int>(textRasterization(application))},
                     {QStringLiteral("textColor"), interfaceTextColor(application, theme)}}},
        {QStringLiteral("notificationAppearance"),
         notificationAppearanceValues(notificationAppearance(application, theme))},
        {QStringLiteral("toolTipAppearance"),
         toolTipAppearanceValues(toolTipAppearance(application, theme))},
        {QStringLiteral("contextMenuText"),
         QVariantMap{{QStringLiteral("font"), contextMenuFont(application)},
                     {QStringLiteral("color"), contextMenuTextColor(application, theme)}}},
        {QStringLiteral("inactiveContextMenuText"),
         QVariantMap{{QStringLiteral("font"), inactiveContextMenuFont(application)},
                     {QStringLiteral("color"), inactiveContextMenuTextColor(application, theme)}}},
        {QStringLiteral("toolTips"),
         QVariantMap{{QStringLiteral("font"), toolTipFont(application)},
                     {QStringLiteral("textColor"), toolTipTextColor(application, theme)}}},
        {QStringLiteral("colors"), colors},
        {QStringLiteral("settingsAppearance"), settingsAppearanceValues(application, theme)},
        {QStringLiteral("scrolling"), scrollSettingsValues()},
        {QStringLiteral("settingsChanges"),
         QVariantMap{
             {QStringLiteral("additionalInstruction"), additionalInstructionEnabled(application)}}},
        {QStringLiteral("cornerRadii"), radii},
        {QStringLiteral("menus"), menus},
        {QStringLiteral("editorShadow"),
         QVariantMap{{QStringLiteral("enabled"), shadow.enabled},
                     {QStringLiteral("width"), shadow.width},
                     {QStringLiteral("color"), shadow.color},
                     {QStringLiteral("intensity"), shadow.intensity}}},
        {QStringLiteral("findPanel"),
         QVariantMap{{QStringLiteral("background"), find.background},
                     {QStringLiteral("border"), find.border},
                     {QStringLiteral("fieldBackground"), find.fieldBackground},
                     {QStringLiteral("fieldBorder"), find.fieldBorder},
                     {QStringLiteral("fieldFocusBorder"), find.fieldFocusBorder},
                     {QStringLiteral("buttonBackground"), find.buttonBackground},
                     {QStringLiteral("text"), find.text},
                     {QStringLiteral("placeholder"), find.placeholder},
                     {QStringLiteral("glyph"), find.glyph},
                     {QStringLiteral("disabledGlyph"), find.disabledGlyph},
                     {QStringLiteral("fieldSelection"), find.fieldSelection},
                     {QStringLiteral("fieldFont"), find.fieldFont},
                     {QStringLiteral("placeholderFont"), find.placeholderFont},
                     {QStringLiteral("borderEnabled"), find.borderEnabled},
                     {QStringLiteral("borderWidth"), find.borderWidth},
                     {QStringLiteral("fieldBorderEnabled"), find.fieldBorderEnabled},
                     {QStringLiteral("fieldBorderWidth"), find.fieldBorderWidth},
                     {QStringLiteral("shadowEnabled"), find.shadowEnabled},
                     {QStringLiteral("shadowWidth"), find.shadowWidth},
                     {QStringLiteral("shadowColor"), find.shadowColor},
                     {QStringLiteral("shadowIntensity"), find.shadowIntensity},
                     {QStringLiteral("fieldShadowEnabled"), find.fieldShadowEnabled},
                     {QStringLiteral("fieldShadowWidth"), find.fieldShadowWidth},
                     {QStringLiteral("fieldShadowColor"), find.fieldShadowColor},
                     {QStringLiteral("fieldShadowIntensity"), find.fieldShadowIntensity}}}};
}

void appendDarkColorChanges(QJsonObject& changes, const QVariantMap& colors) {
    for (auto it = colors.cbegin(); it != colors.cend(); ++it) {
        changes.insert(QStringLiteral("darkColors.") + it.key(), jsonValue(*it));
    }
}

QString text(const char* value) { return QCoreApplication::translate("SettingsChanges", value); }

} // namespace

void initializeSettingsChangeTracking(QApplication& application, const MainWindow* window) {
    QVariantMap defaults = application.property(kDefaultsProperty).toMap();
    const bool needApplication = !defaults.contains(QStringLiteral("application"));
    const bool needWindow = window && !defaults.contains(QStringLiteral("window"));
    if (needApplication)
        defaults.insert(QStringLiteral("application"), applicationValues(application));
    if (needWindow)
        defaults.insert(QStringLiteral("window"), window->settingsValues(ApplicationTheme::Light));
    if (needApplication || needWindow)
        application.setProperty(kDefaultsProperty, defaults);
}

QFont initialInterfaceFont(const QApplication& application) {
    const QVariant initial = application.property(kDefaultsProperty)
                                 .toMap()
                                 .value(QStringLiteral("application"))
                                 .toMap()
                                 .value(QStringLiteral("interface"))
                                 .toMap()
                                 .value(QStringLiteral("font"));
    return initial.canConvert<QFont>() ? initial.value<QFont>()
                                       : toLogicalPixelFont(application.font());
}

QJsonObject settingsDifferences(const QVariantMap& defaults, const QVariantMap& current) {
    QJsonObject changes;
    collectChanges(jsonValue(defaults), jsonValue(current), {}, changes);
    return changes;
}

QJsonObject settingsChanges(const QApplication& application) {
    const QVariantMap defaults = application.property(kDefaultsProperty).toMap();
    const QVariantMap current = applicationValues(application);
    QJsonObject shared = settingsDifferences(
        defaults.value(QStringLiteral("application"), current).toMap(), current);
    const auto mode = applicationThemeMode();
    if (mode != ApplicationThemeMode::System) {
        const auto currentTheme =
            mode == ApplicationThemeMode::Dark ? QStringLiteral("dark") : QStringLiteral("light");
        shared.insert(QStringLiteral("theme"),
                      QJsonObject{{QStringLiteral("default"), QStringLiteral("system")},
                                  {QStringLiteral("current"), currentTheme}});
    }
    appendDarkColorChanges(shared, darkThemeColorChanges(application));
    QJsonArray windows;
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        const auto* window = qobject_cast<MainWindow*>(widget);
        if (!window) {
            continue;
        }
        QJsonObject changes = settingsDifferences(defaults.value(QStringLiteral("window")).toMap(),
                                                  window->settingsValues(ApplicationTheme::Light));
        appendDarkColorChanges(changes, window->darkColorChanges());
        if (!changes.isEmpty()) {
            windows.append(QJsonObject{{QStringLiteral("title"), window->windowTitle()},
                                       {QStringLiteral("changes"), changes}});
        }
    }
    const QJsonObject messages = messageAppearanceChanges(application);
    return {{QStringLiteral("format"), QStringLiteral("NoteX.settingsChanges")},
            {QStringLiteral("version"), 1},
            {QStringLiteral("units"), messages.value(QStringLiteral("units"))},
            {QStringLiteral("application"), shared},
            {QStringLiteral("windows"), windows},
            {QStringLiteral("messages"), messages.value(QStringLiteral("messages"))}};
}

QWidget* createSettingsChangesPage(QWidget* parent, const QString& heading) {
    auto* page = new QWidget(parent);
    page->setObjectName(QStringLiteral("settingsChangesPage"));
    auto* layout = new QVBoxLayout(page);
    if (!heading.isEmpty()) {
        page->setProperty("settingsCardTitle", heading);
        auto* label = new QLabel(heading, page);
        setSettingsTextRole(label, QStringLiteral("Заголовки карточек"));
        layout->addWidget(label);
    }
    auto* explanation =
        new QLabel(text("Отличия от исходных настроек всех открытых окон и сообщений."), page);
    explanation->setWordWrap(true);
    layout->addWidget(explanation);
    auto* instruction = new SettingsSwitch(text("Добавить инструкцию для переноса настроек"), page);
    instruction->setObjectName(QStringLiteral("settingsChangesAdditionalInstructionCheckBox"));
    instruction->setChecked(additionalInstructionEnabled(*qApp));
    layout->addWidget(instruction);
    auto* view = new SettingsTextEdit(page);
    view->setObjectName(QStringLiteral("settingsChangesText"));
    view->setAccessibleName(text("Список изменений всех настроек NoteX"));
    view->setReadOnly(true);
    view->setAcceptRichText(false);
    view->setLineWrapMode(QTextEdit::WidgetWidth);
    installSmoothScroll(*view, QStringLiteral("settingsChanges"));
    view->setFont(settingsAppearanceFont(QStringLiteral("Отчёт")));
    if (!heading.isEmpty())
        view->setMinimumHeight(view->sizeHint().height());
    layout->addWidget(view, 1);
    auto* empty = new QLabel(text("Изменений пока нет."), page);
    empty->setObjectName(QStringLiteral("settingsChangesEmpty"));
    empty->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    empty->setWordWrap(true);
    layout->addWidget(empty, 1);
    auto* copied = new QLabel(text("Список скопирован."), page);
    copied->setObjectName(QStringLiteral("settingsChangesCopied"));
    copied->hide();
    layout->addWidget(copied);
    auto* copy = new SettingsPushButton(text("Копировать список"), page);
    copy->setObjectName(QStringLiteral("settingsChangesCopyButton"));
    layout->addWidget(copy);
    auto* feedback = new QTimer(page);
    feedback->setSingleShot(true);
    QObject::connect(feedback, &QTimer::timeout, copied, &QWidget::hide);
    QObject::connect(copy, &QPushButton::clicked, page, [view, copied, feedback] {
        QApplication::clipboard()->setText(view->toPlainText());
        copied->show();
        feedback->start(2200);
    });
    const auto refresh = [view, instruction, empty, copy, copied] {
        const bool enabled = additionalInstructionEnabled(*qApp);
        const QSignalBlocker blocker(instruction);
        instruction->setChecked(enabled);
        const auto changes = settingsChanges(*qApp);
        const bool hasChanges =
            !changes.value(QStringLiteral("application")).toObject().isEmpty() ||
            !changes.value(QStringLiteral("messages")).toObject().isEmpty() ||
            !changes.value(QStringLiteral("windows")).toArray().isEmpty();
        empty->setVisible(!hasChanges);
        view->setVisible(hasChanges);
        copy->setEnabled(hasChanges);
        if (!hasChanges) {
            copied->hide();
            view->clear();
            return;
        }
        const QString prefix =
            enabled ? text("Сделай перечисленные значения current исходными настройками "
                           "NoteX. Если один параметр в windows имеет разные значения "
                           "current, сначала уточни нужное значение этого параметра. "
                           "Не выбирай значение по порядку или названию окон.\n\n")
                    : QString();
        const auto report =
            prefix + QString::fromUtf8(QJsonDocument(changes).toJson(QJsonDocument::Indented));
        if (view->toPlainText() != report)
            view->setPlainText(report);
    };
    QObject::connect(instruction, &QCheckBox::toggled, page, [](bool enabled) {
        qApp->setProperty(kAdditionalInstructionProperty, enabled);
    });
    refresh();
    watchSettings(page, [page, refresh] {
        if (page->isVisibleTo(page->window()))
            refresh();
    });
    return page;
}
void showSettingsChanges(QWidget* parent) { showEmbeddedSettingsChanges(parent); }

} // namespace notex::ui
