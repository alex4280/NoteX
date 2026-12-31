#include "ui/application_palette.h"

#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QPointer>
#include <QStyleHints>

namespace notex::ui {

namespace {

class ThemeState final : public QObject {
  public:
    explicit ThemeState(QApplication& application) : QObject(&application) {}
    ApplicationThemeMode mode = ApplicationThemeMode::System;
    ApplicationTheme theme = ApplicationTheme::Light;
};

QPointer<ThemeState> themeState;
constexpr auto kDarkColorsProperty = "notexDarkColorChanges";
constexpr auto kInterfaceTextProperty = "interface.textColor";

Qt::ColorScheme requestedColorScheme(const ApplicationThemeMode mode) {
#if defined(Q_OS_WIN)
    if (mode == ApplicationThemeMode::System)
        return Qt::ColorScheme::Unknown;
#endif
    return mode == ApplicationThemeMode::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light;
}

void refreshApplicationTheme(QApplication& application, const bool modeChanged) {
    const auto requested = requestedColorScheme(themeState->mode);
    const auto scheme =
        requested == Qt::ColorScheme::Unknown ? application.styleHints()->colorScheme() : requested;
    const auto theme =
        scheme == Qt::ColorScheme::Dark ? ApplicationTheme::Dark : ApplicationTheme::Light;
    if (!modeChanged && themeState->theme == theme)
        return;

    themeState->theme = theme;
    applyApplicationPalette(application);
    QEvent event(applicationThemeChangeEvent());
    QApplication::sendEvent(&application, &event);
}

const QColor kWindowTextColor(QStringLiteral("#000000"));
const QColor kDisabledTextColor(QStringLiteral("#707070"));
const QColor kWindowColor(QStringLiteral("#f2f2f2"));
const QColor kBaseColor(QStringLiteral("#f8f8f8"));
const QColor kAlternateBaseColor(QStringLiteral("#ededed"));
const QColor kLightColor(QStringLiteral("#ffffff"));
const QColor kMidlightColor(QStringLiteral("#b4b4b4"));
const QColor kMidColor(QStringLiteral("#a0a0a0"));
const QColor kDarkColor(QStringLiteral("#808080"));
const QColor kShadowColor(QStringLiteral("#000000"));
const QColor kHighlightColor(QStringLiteral("#0078d4"));
const QColor kDisabledHighlightColor(QStringLiteral("#d8d8d8"));
const QColor kHighlightedTextColor(QStringLiteral("#ffffff"));
const QColor kToolTipBaseColor(QStringLiteral("#f5f5f5"));
const QColor kLinkColor(QStringLiteral("#0067c0"));
const QColor kVisitedLinkColor(QStringLiteral("#5c2d91"));
const QColor kPlaceholderTextColor(QStringLiteral("#767676"));

void storeDarkColors(QObject& owner, const QVariantMap& changes) {
    if (owner.property(kDarkColorsProperty).toMap() != changes) {
        owner.setProperty(kDarkColorsProperty, changes);
    }
}

void setDarkColor(QVariantMap& changes, const QString& key, const QColor& color,
                  const QColor& fallback) {
    if (color.isValid() && color != fallback) {
        changes.insert(key, QVariantMap{{QStringLiteral("default"), fallback},
                                        {QStringLiteral("current"), color}});
    } else {
        changes.remove(key);
    }
}

QVariantMap resolveDarkValues(const QVariantMap& values, const QVariantMap& darkDefaults,
                              const QVariantMap& changes, const QString& prefix) {
    QVariantMap result = values;
    for (auto it = darkDefaults.cbegin(); it != darkDefaults.cend(); ++it) {
        const QString path = prefix + it.key();
        if (it->metaType().id() == QMetaType::QVariantMap) {
            result.insert(it.key(), resolveDarkValues(values.value(it.key()).toMap(), it->toMap(),
                                                      changes, path + QLatin1Char('.')));
        } else if (it->metaType().id() == QMetaType::QColor) {
            result.insert(it.key(),
                          changes.value(path).toMap().value(QStringLiteral("current"), *it));
        }
    }
    return result;
}

QVariantMap separateDarkValues(const QVariantMap& lightValues, const QVariantMap& darkValues,
                               const QVariantMap& defaults, QVariantMap& changes,
                               const QString& prefix) {
    QVariantMap common = darkValues;
    for (auto it = defaults.cbegin(); it != defaults.cend(); ++it) {
        const QString path = prefix + it.key();
        if (it->metaType().id() == QMetaType::QVariantMap) {
            common.insert(it.key(),
                          separateDarkValues(lightValues.value(it.key()).toMap(),
                                             darkValues.value(it.key()).toMap(), it->toMap(),
                                             changes, path + QLatin1Char('.')));
        } else if (it->metaType().id() == QMetaType::QColor) {
            setDarkColor(changes, path, darkValues.value(it.key()).value<QColor>(),
                         it->value<QColor>());
            if (const auto light = lightValues.constFind(it.key()); light != lightValues.cend()) {
                common.insert(it.key(), *light);
            } else {
                common.remove(it.key());
            }
        }
    }
    return common;
}

} // namespace

ApplicationTheme applicationTheme() {
    return themeState ? themeState->theme : ApplicationTheme::Light;
}

ApplicationThemeMode applicationThemeMode() {
    return themeState ? themeState->mode : ApplicationThemeMode::System;
}

QEvent::Type applicationThemeChangeEvent() {
    static const auto type = static_cast<QEvent::Type>(QEvent::registerEventType());
    return type;
}

void setApplicationThemeMode(QApplication& application, const ApplicationThemeMode mode) {
    if (themeState && themeState->mode == mode)
        return;

    auto* hints = application.styleHints();
    if (!themeState) {
        themeState = new ThemeState(application);
#if defined(Q_OS_WIN)
        // Qt сначала уведомляет о смене схемы, затем обновляет свою палитру.
        QObject::connect(
            hints, &QStyleHints::colorSchemeChanged, themeState,
            [&application] {
                if (applicationThemeMode() == ApplicationThemeMode::System)
                    refreshApplicationTheme(application, false);
            },
            Qt::QueuedConnection);
#endif
    }

    themeState->mode = mode;
    if (requestedColorScheme(mode) == Qt::ColorScheme::Unknown)
        hints->unsetColorScheme();
    refreshApplicationTheme(application, true);
}

QColor interfaceTextColor(const QApplication& application, const ApplicationTheme theme) {
    return themeColor(application, kInterfaceTextProperty, kWindowTextColor, darkPalette::text,
                      theme);
}

void setInterfaceTextColor(QApplication& application, const QColor& color) {
    setThemeColor(application, kInterfaceTextProperty, color, darkPalette::text);
}

QColor themeColor(const QObject& owner, const QByteArray& key, const QColor& light,
                  const QColor& dark, const ApplicationTheme theme) {
    if (theme == ApplicationTheme::Dark) {
        const auto color = darkThemeColorChanges(owner)
                               .value(QString::fromUtf8(key))
                               .toMap()
                               .value(QStringLiteral("current"))
                               .value<QColor>();
        return color.isValid() ? color : dark;
    }
    const auto color = owner.property(key.constData()).value<QColor>();
    return color.isValid() ? color : light;
}

void setThemeColor(QObject& owner, const QByteArray& key, const QColor& color,
                   const QColor& darkDefault, const QByteArray& changeProperty) {
    if (applicationTheme() == ApplicationTheme::Light) {
        owner.setProperty(key.constData(), color);
        return;
    }
    const auto previous = darkThemeColorChanges(owner);
    auto changes = previous;
    setDarkColor(changes, QString::fromUtf8(key), color, darkDefault);
    if (changes != previous) {
        storeDarkColors(owner, changes);
        QDynamicPropertyChangeEvent event(changeProperty.isEmpty() ? key : changeProperty);
        QApplication::sendEvent(&owner, &event);
    }
}

QVariantMap themeAppearanceValues(const QObject& owner, const QByteArray& property,
                                  const QVariantMap& darkDefaults, const ApplicationTheme theme) {
    const auto light = owner.property(property.constData()).toMap();
    return theme == ApplicationTheme::Dark
               ? resolveDarkValues(light, darkDefaults, darkThemeColorChanges(owner),
                                   QString::fromUtf8(property) + QLatin1Char('.'))
               : light;
}

void setThemeAppearanceValues(QObject& owner, const QByteArray& property, const QVariantMap& values,
                              const QVariantMap& darkDefaults) {
    const auto previous = owner.property(property.constData()).toMap();
    if (applicationTheme() == ApplicationTheme::Light) {
        if (values != previous) {
            owner.setProperty(property.constData(), values);
        }
        return;
    }
    const auto previousChanges = darkThemeColorChanges(owner);
    auto changes = previousChanges;
    const auto common = separateDarkValues(previous, values, darkDefaults, changes,
                                           QString::fromUtf8(property) + QLatin1Char('.'));
    storeDarkColors(owner, changes);
    if (common != previous) {
        owner.setProperty(property.constData(), common);
    } else if (changes != previousChanges) {
        QDynamicPropertyChangeEvent event(property);
        QApplication::sendEvent(&owner, &event);
    }
}

void restoreDarkThemeColors(QObject& owner, const QVariantMap& changes) {
    storeDarkColors(owner, changes);
}

QVariantMap darkThemeColorChanges(const QObject& owner) {
    return owner.property(kDarkColorsProperty).toMap();
}

void setPaletteTextColor(QPalette& palette, const QColor& color) {
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        for (const QPalette::ColorRole role :
             {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText}) {
            palette.setColor(group, role, color);
        }
    }
}

void applyApplicationPalette(QApplication& application) {
    const auto theme = applicationTheme();
    const bool dark = theme == ApplicationTheme::Dark;
    const auto requested =
        themeState ? requestedColorScheme(themeState->mode) : Qt::ColorScheme::Light;
    if (requested != Qt::ColorScheme::Unknown)
        application.styleHints()->setColorScheme(requested);

    QPalette palette;
    palette.setColor(QPalette::WindowText, kWindowTextColor);
    palette.setColor(QPalette::Button, kWindowColor);
    palette.setColor(QPalette::Light, kLightColor);
    palette.setColor(QPalette::Midlight, kMidlightColor);
    palette.setColor(QPalette::Dark, kDarkColor);
    palette.setColor(QPalette::Mid, kMidColor);
    palette.setColor(QPalette::Text, kWindowTextColor);
    palette.setColor(QPalette::BrightText, kHighlightedTextColor);
    palette.setColor(QPalette::ButtonText, kWindowTextColor);
    palette.setColor(QPalette::Base, kBaseColor);
    palette.setColor(QPalette::Window, kWindowColor);
    palette.setColor(QPalette::Shadow, kShadowColor);
    palette.setColor(QPalette::Highlight, kHighlightColor);
    palette.setColor(QPalette::HighlightedText, kHighlightedTextColor);
    palette.setColor(QPalette::Link, kLinkColor);
    palette.setColor(QPalette::LinkVisited, kVisitedLinkColor);
    palette.setColor(QPalette::AlternateBase, kAlternateBaseColor);
    palette.setColor(QPalette::ToolTipBase, kToolTipBaseColor);
    palette.setColor(QPalette::ToolTipText, kWindowTextColor);
    palette.setColor(QPalette::PlaceholderText, kPlaceholderTextColor);
    palette.setColor(QPalette::Accent, kHighlightColor);

    palette.setColor(QPalette::Disabled, QPalette::WindowText, kDisabledTextColor);
    palette.setColor(QPalette::Disabled, QPalette::Text, kDisabledTextColor);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, kDisabledTextColor);
    palette.setColor(QPalette::Disabled, QPalette::ToolTipText, kDisabledTextColor);
    palette.setColor(QPalette::Disabled, QPalette::PlaceholderText, kDisabledTextColor);
    palette.setColor(QPalette::Disabled, QPalette::Highlight, kDisabledHighlightColor);
    palette.setColor(QPalette::Disabled, QPalette::HighlightedText, kDisabledTextColor);
    palette.setColor(QPalette::Disabled, QPalette::Accent, kDisabledHighlightColor);

    if (dark) {
        palette.setColor(QPalette::Button, darkPalette::control);
        palette.setColor(QPalette::Window, darkPalette::panel);
        palette.setColor(QPalette::Base, darkPalette::editor);
        palette.setColor(QPalette::AlternateBase, darkPalette::panel);
        palette.setColor(QPalette::Light, darkPalette::border);
        palette.setColor(QPalette::Midlight, darkPalette::hover);
        palette.setColor(QPalette::Mid, darkPalette::control);
        palette.setColor(QPalette::Dark, darkPalette::editor);
        palette.setColor(QPalette::Highlight, darkPalette::selection);
        palette.setColor(QPalette::HighlightedText, darkPalette::text);
        palette.setColor(QPalette::Accent, darkPalette::accent);
        palette.setColor(QPalette::Link, darkPalette::accent);
        palette.setColor(QPalette::LinkVisited, darkPalette::secondaryText);
        palette.setColor(QPalette::ToolTipBase, darkPalette::control);
        palette.setColor(QPalette::PlaceholderText, darkPalette::secondaryText);
        for (const auto role :
             {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText,
              QPalette::PlaceholderText, QPalette::HighlightedText}) {
            palette.setColor(QPalette::Disabled, role, darkPalette::disabledText);
        }
        palette.setColor(QPalette::Disabled, QPalette::Highlight, darkPalette::control);
        palette.setColor(QPalette::Disabled, QPalette::Accent, darkPalette::disabledText);
    }
    setPaletteTextColor(palette, interfaceTextColor(application, theme));
    application.setPalette(palette);
}

} // namespace notex::ui
