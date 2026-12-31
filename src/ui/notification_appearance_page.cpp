#include "ui/notification_appearance_page.h"

#include "ui/corner_radius_settings.h"
#include "ui/main_window.h"
#include "ui/settings_changes.h"
#include "ui/transient_notification.h"

#include "ui/context_menu_style.h"
#include "ui/settings_appearance.h"
#include "ui/settings_color_button.h"
#include "ui/settings_controls.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QDynamicPropertyChangeEvent>
#include <QFormLayout>
#include <QLabel>
#include <QMoveEvent>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>

namespace notex::ui {

NotificationAppearancePage::NotificationAppearancePage(QAction* fontAction, QWidget* parent,
                                                       PopupAppearanceTarget target)
    : QWidget(parent), target_(target),
      prefix_(target == PopupAppearanceTarget::ToolTips ? QStringLiteral("toolTip")
                                                        : QStringLiteral("notification")) {
    const bool toolTips = target_ == PopupAppearanceTarget::ToolTips;
    setObjectName(prefix_ + QStringLiteral("AppearanceDialog"));
    setWindowTitle(toolTips ? tr("Всплывающие подсказки") : tr("Уведомления приложения"));

    auto* layout = new QVBoxLayout(this);
    auto* font = new SettingsPushButton(tr("Шрифт и цвет текста…"), this);
    font->setObjectName(prefix_ + QStringLiteral("AppearanceFontButton"));
    font->setEnabled(fontAction != nullptr);
    connect(font, &QPushButton::clicked, this, [this, fontAction] {
        fontAction->trigger();
        updatePreview();
    });
    addSettingsCard(layout, {})->addRow(font);
    addSurface(layout);
    auto* explanation = new QLabel(
        toolTips ? tr("Оформление, шрифт и цвет текста общие для всех всплывающих подсказок. "
                      "Настройки действуют только в текущем запуске NoteX.")
                 : tr("Оформление общее для всех уведомлений. Шрифт и цвет текста "
                      "относятся к текущему окну. Настройки действуют только в текущем запуске "
                      "NoteX."),
        this);
    explanation->setWordWrap(true);
    setSettingsTextRole(explanation, QStringLiteral("Пояснения"));
    layout->addWidget(explanation);
    auto* changes = new SettingsPushButton(tr("Посмотреть список изменений"), this);
    changes->setObjectName(prefix_ + QStringLiteral("ChangesButton"));
    connect(changes, &QPushButton::clicked, this, [this] { showSettingsChanges(this); });
    layout->addWidget(changes);
    preview_ = new SettingsSurfaceSample(this);
    preview_->setObjectName(prefix_ + QStringLiteral("AppearancePreview"));
    auto* previewContainer = new SettingsFrame(this);
    previewContainer->setProperty("settingsPreviewContainer", true);
    auto* previewLayout = new QVBoxLayout(previewContainer);
    previewLayout->addWidget(preview_);
    layout->addWidget(previewContainer);
    auto* preview = new SettingsPushButton(tr("Показать образец"), this);
    preview->setObjectName(prefix_ + QStringLiteral("PreviewButton"));
    connect(preview, &QPushButton::clicked, this, [this] {
        updatePreview();
        preview_->show();
    });
    layout->addWidget(preview);
    watchSettings(this, [this] { refresh(); });
    refresh();
}

void NotificationAppearancePage::addColor(
    QFormLayout* form, const QString& title, const QString& id,
    std::function<QColor(const NotificationAppearance&)> getter,
    std::function<void(NotificationAppearance&, const QColor&)> setter) {
    auto* button = new SettingsColorButton(this);
    button->setObjectName(id);
    form->addRow(title, button);
    refreshers_.push_back(
        [button, getter](const auto& value) { setSettingsColorButton(button, getter(value)); });
    connect(button, &QPushButton::clicked, this, [this, button, title, getter, setter] {
        button->choose(title, getter(currentAppearance()), [this, setter](const QColor& color) {
            change([&](auto& value) { setter(value, color); });
        });
    });
}

void NotificationAppearancePage::addSurface(QVBoxLayout* layout) {
    const auto surface = [](auto& value) -> auto& { return value.panel; };
    const QString prefix = prefix_ + QStringLiteral("Panel");
    auto* form = addSettingsCard(layout, {});
    addColor(
        form, tr("Цвет фона"), prefix + QStringLiteral("BackgroundColorButton"),
        [surface](const auto& value) { return surface(value).background; },
        [surface](auto& value, const QColor& color) { surface(value).background = color; });
    const auto check = [&](const QString& title, const QString& suffix,
                           bool NotificationSurfaceAppearance::* member) {
        auto* field = new SettingsSwitch(this);
        field->setObjectName(prefix + suffix);
        form->addRow(title, field);
        refreshers_.push_back([field, surface, member](const auto& value) {
            const QSignalBlocker blocker(field);
            field->setChecked(surface(value).*member);
        });
        connect(field, &QCheckBox::toggled, this, [this, surface, member](const bool enabled) {
            change([&](auto& value) { surface(value).*member = enabled; });
        });
    };
    const auto number = [&](const QString& title, const QString& suffix, const int low,
                            const int high, int NotificationSurfaceAppearance::* member) {
        auto* field = new SettingsSpinBox(this);
        field->setObjectName(prefix + suffix);
        field->setRange(low, high);
        form->addRow(title, field);
        refreshers_.push_back([field, surface, member](const auto& value) {
            const QSignalBlocker blocker(field);
            field->setValue(surface(value).*member);
        });
        connect(field, &QSpinBox::valueChanged, this, [this, surface, member](const int selected) {
            change([&](auto& value) { surface(value).*member = selected; });
        });
    };
    form = addSettingsCard(layout, tr("Рамка и скругление"));
    check(tr("Включить рамку"), QStringLiteral("BorderEnabledCheckBox"),
          &NotificationSurfaceAppearance::borderEnabled);
    addColor(
        form, tr("Цвет рамки"), prefix + QStringLiteral("BorderColorButton"),
        [surface](const auto& value) { return surface(value).borderColor; },
        [surface](auto& value, const QColor& color) { surface(value).borderColor = color; });
    number(tr("Толщина рамки, px"), QStringLiteral("BorderWidthSpinBox"), 1, 6,
           &NotificationSurfaceAppearance::borderWidth);
    auto* radius = new SettingsDoubleSpinBox(this);
    radius->setObjectName(prefix + QStringLiteral("RadiusSpinBox"));
    radius->setRange(0, 48);
    radius->setSingleStep(0.5);
    form->addRow(tr("Скругление, px"), radius);
    refreshers_.push_back([radius, surface](const auto& value) {
        const QSignalBlocker blocker(radius);
        radius->setValue(surface(value).radius);
    });
    connect(radius, &QDoubleSpinBox::valueChanged, this, [this, surface](const double selected) {
        change([&](auto& value) { surface(value).radius = selected; });
    });
    form = addSettingsCard(layout, tr("Тень"));
    check(tr("Включить тень"), QStringLiteral("ShadowEnabledCheckBox"),
          &NotificationSurfaceAppearance::shadowEnabled);
    addColor(
        form, tr("Цвет тени"), prefix + QStringLiteral("ShadowColorButton"),
        [surface](const auto& value) { return surface(value).shadowColor; },
        [surface](auto& value, const QColor& color) { surface(value).shadowColor = color; });
    number(tr("Размер тени, px"), QStringLiteral("ShadowWidthSpinBox"), 1, 20,
           &NotificationSurfaceAppearance::shadowWidth);
    number(tr("Интенсивность тени, %"), QStringLiteral("ShadowIntensitySpinBox"), 0, 100,
           &NotificationSurfaceAppearance::shadowIntensity);
}

void NotificationAppearancePage::change(
    const std::function<void(NotificationAppearance&)>& setter) {
    auto value = currentAppearance();
    setter(value);
    if (target_ == PopupAppearanceTarget::ToolTips) {
        setToolTipAppearance(*qApp, value);
    } else {
        setNotificationAppearance(*qApp, value);
    }
}

NotificationAppearance NotificationAppearancePage::currentAppearance() const {
    return target_ == PopupAppearanceTarget::ToolTips ? toolTipAppearance(*qApp)
                                                      : notificationAppearance(*qApp);
}

void NotificationAppearancePage::refresh() {
    const auto value = currentAppearance();
    for (const auto& refresh : refreshers_) {
        refresh(value);
    }
    if (preview_) {
        updatePreview();
    }
}

void NotificationAppearancePage::updatePreview() {
    if (!preview_)
        return;
    QFont font = QApplication::font();
    QColor color = palette().color(QPalette::WindowText);
    if (target_ == PopupAppearanceTarget::ToolTips) {
        font = toolTipFont(*qApp);
        color = toolTipTextColor(*qApp);
    } else {
        for (QWidget* ancestor = parentWidget(); ancestor; ancestor = ancestor->parentWidget()) {
            if (auto* window = qobject_cast<MainWindow*>(ancestor)) {
                const auto values =
                    window->settingsValues().value(QStringLiteral("notifications")).toMap();
                font = values.value(QStringLiteral("font")).value<QFont>();
                color = values.value(QStringLiteral("textColor")).value<QColor>();
                break;
            }
        }
    }
    preview_->setAppearance(currentAppearance().panel, font, color,
                            target_ == PopupAppearanceTarget::ToolTips
                                ? tr("Это образец всплывающей подсказки")
                                : tr("Это образец уведомления"));
}

void NotificationAppearancePage::moveEvent(QMoveEvent* event) {
    QWidget::moveEvent(event);
    if (preview_) {
        updatePreview();
    }
}

void NotificationAppearancePage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (preview_) {
        updatePreview();
    }
}

bool NotificationAppearancePage::eventFilter(QObject* watched, QEvent* event) {
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange) {
        const QByteArray name = static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName();
        if ((target_ == PopupAppearanceTarget::ToolTips && isToolTipAppearanceProperty(name)) ||
            (target_ == PopupAppearanceTarget::Notifications &&
             (isNotificationAppearanceProperty(name) || isCornerRadiusProperty(name)))) {
            refresh();
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace notex::ui
