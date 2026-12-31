#include "ui/message_appearance_page.h"

#include "ui/in_app_message_dialog.h"
#include "ui/logical_pixel_font.h"
#include "ui/logical_pixel_font_editor.h"
#include "ui/settings_changes.h"

#include "ui/settings_appearance.h"
#include "ui/settings_color_button.h"
#include "ui/settings_controls.h"
#include "ui/smooth_scroll.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDynamicPropertyChangeEvent>
#include <QFormLayout>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

namespace notex::ui {
namespace {

QString text(const char* value) {
    return QCoreApplication::translate("MessageAppearancePage", value);
}

} // namespace

MessageAppearancePage::MessageAppearancePage(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("messageAppearanceDialog"));
    setWindowTitle(text("Сообщения приложения"));

    auto* layout = new QVBoxLayout(this);
    auto* selection = new QFormLayout;
    messageCombo_ = new SettingsComboBox(this);
    messageCombo_->setObjectName(QStringLiteral("messageKindComboBox"));
    for (int index = 0; index < static_cast<int>(MessageKind::Count); ++index) {
        messageCombo_->addItem(messageKindName(static_cast<MessageKind>(index)), index);
    }
    selection->addRow(text("Сообщение:"), messageCombo_);
    alignSettingsForm(*selection);
    layout->addLayout(selection);
    tabs_ = new SettingsTabWidget(this);
    tabs_->setObjectName(QStringLiteral("messageAppearanceTabs"));
    installSmoothTabScroll(*tabs_->tabBar(), QStringLiteral("messageAppearanceTabs"));
    layout->addWidget(tabs_, 1);
    const auto page = [this](const QString& title) {
        auto* content = new QWidget(tabs_);
        auto* cards = new QVBoxLayout(content);
        cards->setAlignment(Qt::AlignTop);
        auto* scroll = new QScrollArea(tabs_);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setWidget(content);
        installSmoothScroll(*scroll, QStringLiteral("messageAppearancePage.") + title);
        tabs_->addTab(scroll, title);
        return cards;
    };
    addSurface(page(text("Карточка")), false);
    auto* fonts = addSettingsCard(page(text("Шрифты")), {});
    addFont(fonts, text("Заголовок"), QStringLiteral("messageTitleFontButton"),
            &MessageAppearance::title);
    addFont(fonts, text("Сообщение и поле ввода"), QStringLiteral("messageTextFontButton"),
            &MessageAppearance::message);
    addFont(fonts, text("Надписи на кнопках"), QStringLiteral("messageButtonsFontButton"),
            &MessageAppearance::buttonsFont);
    auto* buttons = page(text("Кнопки"));
    buttonCombo_ = new SettingsComboBox(this);
    buttonCombo_->setObjectName(QStringLiteral("messageButtonComboBox"));
    buttonCombo_->setAccessibleName(text("Кнопка:"));
    addSettingsCard(buttons, {})->addRow(text("Кнопка:"), buttonCombo_);
    addSurface(buttons, true);
    addColor(
        addSettingsCard(buttons, text("Наведение")), text("Цвет при наведении"),
        QStringLiteral("messageButtonHoverColorButton"),
        [this](const auto& value) { return value.buttons.value(selectedButton()).hoverColor; },
        [this](auto& value, const QColor& color) {
            value.buttons[selectedButton()].hoverColor = color;
        });
    auto* backdropCards = page(text("Фон окна"));
    backdropPage_ = backdropCards->parentWidget();
    auto* explanation = new QLabel(
        text("Эффекты меняют фон вокруг сообщения. Карточка и её кнопки остаются чёткими. "
             "У ошибки связи при запуске ещё нет фонового окна."),
        this);
    explanation->setWordWrap(true);
    setSettingsTextRole(explanation, QStringLiteral("Пояснения"));
    backdropCards->addWidget(explanation);
    auto* backdrop = addSettingsCard(backdropCards, text("Затемнение"));
    addCheck(
        backdrop, text("Включить затемнение"), QStringLiteral("messageDimEnabledCheckBox"),
        [](const auto& value) { return value.backdrop.dimEnabled; },
        [](auto& value, const bool enabled) { value.backdrop.dimEnabled = enabled; });
    addColor(
        backdrop, text("Цвет затемнения"), QStringLiteral("messageDimColorButton"),
        [](const auto& value) { return value.backdrop.dimColor; },
        [](auto& value, const QColor& color) { value.backdrop.dimColor = color; });
    addNumber(
        backdrop, text("Интенсивность затемнения"), QStringLiteral("messageDimIntensitySpinBox"),
        100, text(" %"), [](const auto& value) { return value.backdrop.dimIntensity; },
        [](auto& value, const int number) { value.backdrop.dimIntensity = number; });
    backdrop = addSettingsCard(backdropCards, text("Размытие"));
    addCheck(
        backdrop, text("Включить размытие"), QStringLiteral("messageBlurEnabledCheckBox"),
        [](const auto& value) { return value.backdrop.blurEnabled; },
        [](auto& value, const bool enabled) { value.backdrop.blurEnabled = enabled; });
    addNumber(
        backdrop, text("Сила размытия"), QStringLiteral("messageBlurRadiusSpinBox"), 30,
        text(" px"), [](const auto& value) { return value.backdrop.blurRadius; },
        [](auto& value, const int number) { value.backdrop.blurRadius = number; });
    addColor(
        backdrop, text("Оттенок размытого фона"), QStringLiteral("messageBlurTintColorButton"),
        [](const auto& value) { return value.backdrop.blurTintColor; },
        [](auto& value, const QColor& color) { value.backdrop.blurTintColor = color; });
    addNumber(
        backdrop, text("Интенсивность оттенка"), QStringLiteral("messageBlurTintIntensitySpinBox"),
        100, text(" %"), [](const auto& value) { return value.backdrop.blurTintIntensity; },
        [](auto& value, const int number) { value.backdrop.blurTintIntensity = number; });
    status_ =
        new QLabel(text("Изменения применяются сразу и действуют только в текущем запуске "
                        "NoteX. После закрытия программы восстанавливаются исходные значения."),
                   this);
    status_->setObjectName(QStringLiteral("messageAppearanceStatus"));
    status_->setWordWrap(true);
    setSettingsTextRole(status_, QStringLiteral("Пояснения"));
    layout->addWidget(status_);
    auto* changes = new SettingsPushButton(text("Посмотреть список изменений"), this);
    changes->setObjectName(QStringLiteral("messageChangesButton"));
    connect(changes, &QPushButton::clicked, this, &MessageAppearancePage::showChanges);
    auto* actions = addSettingsColumnCard(layout, {});
    actions->addWidget(changes);
    auto* preview = new SettingsPushButton(text("Показать образец"), this);
    preview->setObjectName(QStringLiteral("messagePreviewButton"));
    connect(preview, &QPushButton::clicked, this, &MessageAppearancePage::showPreview);
    actions->addWidget(preview);
    auto* reset = new SettingsPushButton(text("Сбросить это сообщение"), this);
    reset->setObjectName(QStringLiteral("messageResetButton"));
    connect(reset, &QPushButton::clicked, this,
            [this] { change([](auto& value) { value = defaultMessageAppearance(*qApp); }); });
    addSettingsResetCard(layout, text("Оформление выбранного сообщения"), reset);
    connect(messageCombo_, &QComboBox::currentIndexChanged, this, [this] { reload(); });
    connect(buttonCombo_, &QComboBox::currentIndexChanged, this, [this] { refreshControls(); });
    qApp->installEventFilter(this);
    reload();
}

MessageKind MessageAppearancePage::selectedKind() const {
    return static_cast<MessageKind>(messageCombo_->currentData().toInt());
}
int MessageAppearancePage::selectedButton() const { return buttonCombo_->currentData().toInt(); }

void MessageAppearancePage::change(const std::function<void(MessageAppearance&)>& setter) {
    auto value = messageAppearance(*qApp, selectedKind());
    setter(value);
    setMessageAppearance(*qApp, selectedKind(), value);
}

void MessageAppearancePage::showChanges() { showSettingsChanges(this); }

void MessageAppearancePage::reload() {
    const QSignalBlocker blocker(buttonCombo_);
    buttonCombo_->clear();
    for (const auto& button : messageButtonDefinitions(selectedKind())) {
        buttonCombo_->addItem(button.text, button.result);
    }
    backdropPage_->setEnabled(selectedKind() != MessageKind::StartupError);
    refreshControls();
}

void MessageAppearancePage::refreshControls() {
    const auto value = messageAppearance(*qApp, selectedKind());
    for (const auto& refresh : refreshers_) {
        refresh(value);
    }
}

bool MessageAppearancePage::eventFilter(QObject* watched, QEvent* event) {
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
        isMessageAppearanceProperty(
            static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName())) {
        refreshControls();
    }
    return QWidget::eventFilter(watched, event);
}

void MessageAppearancePage::addColor(QFormLayout* form, const QString& label, const QString& name,
                                     GetterColor getter, SetterColor setter) {
    auto* button = new SettingsColorButton(this);
    button->setObjectName(name);
    button->setAccessibleName(text("Выбрать цвет: %1").arg(label));
    refreshers_.append(
        [button, getter](const auto& value) { setSettingsColorButton(button, getter(value)); });
    connect(button, &QPushButton::clicked, this, [this, button, getter, setter, label] {
        const auto kind = selectedKind();
        const int selected = selectedButton();
        button->choose(label, getter(messageAppearance(*qApp, kind)),
                       [this, kind, selected, setter](const QColor& color) {
                           // Выбор сообщения и кнопки не меняется, пока открыт его встроенный
                           // редактор.
                           if (selectedKind() != kind || selectedButton() != selected)
                               return;
                           change([&](auto& value) { setter(value, color); });
                       });
    });
    form->addRow(label + QStringLiteral(":"), button);
}

void MessageAppearancePage::addCheck(QFormLayout* form, const QString& label, const QString& name,
                                     std::function<bool(const MessageAppearance&)> getter,
                                     std::function<void(MessageAppearance&, bool)> setter) {
    auto* check = new SettingsSwitch(label, this);
    check->setObjectName(name);
    refreshers_.append([check, getter](const auto& value) {
        const QSignalBlocker guard(check);
        check->setChecked(getter(value));
    });
    connect(check, &QCheckBox::toggled, this, [this, setter](const bool enabled) {
        change([&](auto& value) { setter(value, enabled); });
    });
    form->addRow(check);
}

void MessageAppearancePage::addNumber(QFormLayout* form, const QString& label, const QString& name,
                                      const int maximum, const QString& suffix,
                                      std::function<int(const MessageAppearance&)> getter,
                                      std::function<void(MessageAppearance&, int)> setter) {
    auto* spin = new SettingsSpinBox(this);
    spin->setObjectName(name);
    spin->setRange(name.endsWith(QStringLiteral("WidthSpinBox")) ? 1 : 0, maximum);
    spin->setSuffix(suffix);
    spin->setAccessibleName(label);
    refreshers_.append([spin, getter](const auto& value) {
        const QSignalBlocker guard(spin);
        spin->setValue(getter(value));
    });
    connect(spin, &QSpinBox::valueChanged, this, [this, setter](const int number) {
        change([&](auto& value) { setter(value, number); });
    });
    form->addRow(label + QStringLiteral(":"), spin);
}

void MessageAppearancePage::addFont(QFormLayout* form, const QString& label, const QString& name,
                                    MessageFontAppearance MessageAppearance::* member) {
    auto* button = new SettingsColorButton(this);
    button->setObjectName(name);
    button->setAccessibleName(label);
    refreshers_.append([button, member](const auto& value) {
        const auto& appearance = value.*member;
        button->setText(
            text("%1, %2 px").arg(appearance.font.family()).arg(appearance.font.pixelSize()));
    });
    connect(button, &QPushButton::clicked, this, [this, button, member, label] {
        const auto kind = selectedKind();
        const auto current = messageAppearance(*qApp, kind).*member;
        editSettingsFont(button, text("Шрифт: %1").arg(label), current.font, current.color,
                         [kind, member](const QFont& font, const QColor& color) {
                             auto value = messageAppearance(*qApp, kind);
                             value.*member = {font, color};
                             setMessageAppearance(*qApp, kind, value);
                         });
    });
    form->addRow(label + QStringLiteral(":"), button);
}

void MessageAppearancePage::addSurface(QVBoxLayout* layout, const bool button) {
    const QString prefix = button ? QStringLiteral("messageButton") : QStringLiteral("messageCard");
    const auto get = [this, button](const MessageAppearance& value) -> MessageSurfaceAppearance {
        return button ? value.buttons.value(selectedButton()).surface : value.card;
    };
    const auto edit = [this, button](MessageAppearance& value) -> MessageSurfaceAppearance& {
        return button ? value.buttons[selectedButton()].surface : value.card;
    };
    auto* form = addSettingsCard(layout, {});
    addColor(
        form, text("Цвет фона"), prefix + QStringLiteral("BackgroundColorButton"),
        [get](const auto& value) { return get(value).background; },
        [edit](auto& value, const QColor& color) { edit(value).background = color; });
    form = addSettingsCard(layout, text("Рамка и скругление"));
    addCheck(
        form, text("Показывать рамку"), prefix + QStringLiteral("BorderEnabledCheckBox"),
        [get](const auto& value) { return get(value).borderEnabled; },
        [edit](auto& value, const bool enabled) { edit(value).borderEnabled = enabled; });
    addColor(
        form, text("Цвет рамки"), prefix + QStringLiteral("BorderColorButton"),
        [get](const auto& value) { return get(value).borderColor; },
        [edit](auto& value, const QColor& color) { edit(value).borderColor = color; });
    addNumber(
        form, text("Толщина рамки"), prefix + QStringLiteral("BorderWidthSpinBox"), 6, text(" px"),
        [get](const auto& value) { return get(value).borderWidth; },
        [edit](auto& value, const int number) { edit(value).borderWidth = number; });
    addNumber(
        form, text("Скругление"), prefix + QStringLiteral("RadiusSpinBox"), 48, text(" px"),
        [get](const auto& value) { return get(value).radius; },
        [edit](auto& value, const int number) { edit(value).radius = number; });
    form = addSettingsCard(layout, text("Тень"));
    addCheck(
        form, text("Показывать тень"), prefix + QStringLiteral("ShadowEnabledCheckBox"),
        [get](const auto& value) { return get(value).shadowEnabled; },
        [edit](auto& value, const bool enabled) { edit(value).shadowEnabled = enabled; });
    addColor(
        form, text("Цвет тени"), prefix + QStringLiteral("ShadowColorButton"),
        [get](const auto& value) { return get(value).shadowColor; },
        [edit](auto& value, const QColor& color) { edit(value).shadowColor = color; });
    addNumber(
        form, text("Ширина тени"), prefix + QStringLiteral("ShadowWidthSpinBox"), 24, text(" px"),
        [get](const auto& value) { return get(value).shadowWidth; },
        [edit](auto& value, const int number) { edit(value).shadowWidth = number; });
    addNumber(
        form, text("Интенсивность тени"), prefix + QStringLiteral("ShadowIntensitySpinBox"), 100,
        text(" %"), [get](const auto& value) { return get(value).shadowIntensity; },
        [edit](auto& value, const int number) { edit(value).shadowIntensity = number; });
}

void MessageAppearancePage::showPreview() {
    InAppMessageDialog preview(window());
    preview.setObjectName(QStringLiteral("messageAppearancePreview"));
    const MessageKind kind = selectedKind();
    preview.setKind(kind);
    switch (kind) {
    case MessageKind::UnsavedChanges:
        (void)preview.exec(
            text("Несохранённые изменения"), text("Сохранить изменения в файле «Заметка.txt»?"),
            {{text("Сохранить"), 0}, {text("Не сохранять"), 1}, {text("Отмена"), 2}}, 0, 2);
        return;
    case MessageKind::StartupError:
        (void)preview.exec(text("Ошибка запуска NoteX"),
                           text("Не удалось запустить NoteX или передать команду уже открытому "
                                "приложению. Повторите запуск. Если ошибка повторяется, закройте "
                                "открытые окна NoteX обычным способом и запустите его снова."),
                           {{text("Закрыть"), 0}}, 0, 0);
        return;
    default:
        break;
    }
    QString message;
    if (kind == MessageKind::EncodingError) {
        message = text("Символ в позиции 5 нельзя сохранить в Windows-1251. Выберите UTF-8 или "
                       "удалите этот символ.");
    } else {
        message = text("Это образец сообщения. Файлы и открытые документы не изменяются.");
    }
    (void)preview.exec(messageKindName(kind), message, {{text("ОК"), 0}}, 0, 0);
}

} // namespace notex::ui
