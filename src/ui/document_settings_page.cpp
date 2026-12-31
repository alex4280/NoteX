#include "ui/document_settings_page.h"
#include "ui/settings_controls.h"

#include "ui/document_settings.h"
#include "ui/settings_appearance.h"

#include "ui/smooth_scroll.h"
#include <QApplication>
#include <QCheckBox>
#include <QDynamicPropertyChangeEvent>
#include <QLabel>
#include <QRadioButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <type_traits>

namespace notex::ui {
namespace {

// Общие поля можно показать целиком или разделить между категориями настроек.
class DocumentOptionsWidget final : public QWidget {
  public:
    DocumentOptionsWidget(DocumentSettingsSection section, QWidget* parent);
    ~DocumentOptionsWidget() override;

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    void refreshValues();

    QWidget* webSearchCustomOptions_ = nullptr;
    QLineEdit* webSearchTemplate_ = nullptr;
    QLabel* webSearchTemplateError_ = nullptr;
};

DocumentOptionsWidget::DocumentOptionsWidget(DocumentSettingsSection section, QWidget* parent)
    : QWidget(parent) {
    auto* content = this;
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setObjectName(QStringLiteral("settingsCardsLayout"));
    if (section != DocumentSettingsSection::All)
        contentLayout->setContentsMargins(0, 0, 0, 0);
    const auto check = [this, contentLayout](const QString& text, const QString& description,
                                             const char* name, const char* key,
                                             bool DocumentSettings::* member) {
        auto* button =
            addSettingsSwitchCard(contentLayout, text, description, QString::fromLatin1(name));
        button->setProperty("documentSettingKey", key);
        connect(button, &QCheckBox::toggled, this, [member](bool enabled) {
            auto settings = documentSettings(*qApp);
            settings.*member = enabled;
            setDocumentSettings(*qApp, settings);
        });
    };
    if (section == DocumentSettingsSection::Editor) {
        check(tr("Умное копирование"),
              tr("После включения NoteX будет обрезать начальные и конечные пробелы, "
                 "табуляции и пустые строки перед копированием выделенного текста в буфер обмена."),
              "smartCopyCheckBox", "smartCopy", &DocumentSettings::smartCopy);
    }
    if (section == DocumentSettingsSection::All ||
        section == DocumentSettingsSection::TabsAndWindows) {
        check(tr("Разрешать закрытие единственной вкладки"),
              tr("При закрытии единственной вкладки закроется её окно."),
              "allowClosingLastTabCheckBox", "allowClosingLastTab",
              &DocumentSettings::allowClosingLastTab);
        check(tr("Всегда открывать новое окно"),
              tr("При открытии из проводника NoteX откроет файл в новом окне."),
              "externalFilesInNewWindowCheckBox", "externalFilesInNewWindow",
              &DocumentSettings::externalFilesInNewWindow);
    }
    const auto choiceCard = [contentLayout](const QString& title, const QString& description) {
        // Поиск ведёт к вариантам и раскрывает карточку при переходе.
        auto* card = new SettingsCard(title, {}, contentLayout->parentWidget());
        card->alignContentToPixels();
        card->setProperty("settingsCardTitle", title);
        card->setDescription(description);
        auto* body = new QWidget(card);
        auto* choices = new QVBoxLayout(body);
        choices->setSpacing(2);
        card->setExpandableContent(body);
        contentLayout->addWidget(card);
        return choices;
    };
    const auto radio = [this](QVBoxLayout* layout, const QString& text, const char* key, int value,
                              auto member) {
        auto* button = new SettingsRadioButton(text);
        button->setObjectName(QString::fromLatin1(key) + QString::number(value) +
                              QStringLiteral("RadioButton"));
        button->setProperty("documentSettingKey", key);
        button->setProperty("documentSettingValue", value);
        layout->addWidget(button);
        connect(button, &QRadioButton::toggled, this, [member, value](bool enabled) {
            if (enabled) {
                auto settings = documentSettings(*qApp);
                settings.*member = static_cast<std::decay_t<decltype(settings.*member)>>(value);
                setDocumentSettings(*qApp, settings);
            }
        });
    };
    if (section == DocumentSettingsSection::WebSearch) {
        auto* choices = choiceCard(tr("Поисковая система по умолчанию"),
                                   tr("Используется для команды «Поиск в интернете» в редакторе."));
        const auto engineChoice = [&](const QString& text, WebSearchEngine engine) {
            radio(choices, text, "webSearchEngine", static_cast<int>(engine),
                  &DocumentSettings::webSearchEngine);
        };
        engineChoice(tr("Bing"), WebSearchEngine::Bing);
        engineChoice(tr("Google"), WebSearchEngine::Google);
        engineChoice(tr("DuckDuckGo"), WebSearchEngine::DuckDuckGo);
        engineChoice(tr("Своя поисковая система"), WebSearchEngine::Custom);

        webSearchCustomOptions_ = new QWidget;
        auto* options = new QVBoxLayout(webSearchCustomOptions_);
        options->setContentsMargins(0, 0, 0, 0);
        choices->addWidget(webSearchCustomOptions_);
        webSearchTemplate_ = new SettingsLineEdit(webSearchCustomOptions_);
        webSearchTemplate_->setObjectName(QStringLiteral("webSearchTemplateEdit"));
        webSearchTemplate_->setAccessibleName(tr("Адрес своей поисковой системы"));
        webSearchTemplate_->setAccessibleDescription(tr("Метка {0} обозначает выделенный текст."));
        webSearchTemplate_->setPlaceholderText(tr("https://www.example.com/search?q={0}"));
        options->addWidget(webSearchTemplate_);
        webSearchTemplateError_ =
            new QLabel(tr("Введите полный адрес с https:// или http:// и меткой {0}."),
                       webSearchCustomOptions_);
        webSearchTemplateError_->setTextFormat(Qt::PlainText);
        webSearchTemplateError_->setWordWrap(true);
        webSearchTemplateError_->setObjectName(QStringLiteral("webSearchTemplateError"));
        options->addWidget(webSearchTemplateError_);
        connect(webSearchTemplate_, &QLineEdit::textEdited, this, [](const QString& address) {
            auto settings = documentSettings(*qApp);
            settings.webSearchTemplate = address;
            setDocumentSettings(*qApp, settings);
        });
    }
    if (section == DocumentSettingsSection::All || section == DocumentSettingsSection::Formatting) {
        auto* endings = choiceCard(tr("Разрыв строки"), tr("Окончания строк в новых документах."));
        radio(endings, tr("Windows (CRLF)"), "newDocumentLineEnding",
              static_cast<int>(core::LineEnding::Crlf), &DocumentSettings::newDocumentLineEnding);
        radio(endings, tr("Macintosh (CR)"), "newDocumentLineEnding",
              static_cast<int>(core::LineEnding::Cr), &DocumentSettings::newDocumentLineEnding);
        radio(endings, tr("Unix (LF)"), "newDocumentLineEnding",
              static_cast<int>(core::LineEnding::Lf), &DocumentSettings::newDocumentLineEnding);
        auto* encoding =
            choiceCard(tr("Сохранять в кодировке"),
                       tr("Кодировка новых документов. Открытые файлы сохраняют свою кодировку."));
        radio(encoding, tr("UTF-8"), "newDocumentEncoding",
              static_cast<int>(core::TextEncoding::Utf8), &DocumentSettings::newDocumentEncoding);
        radio(encoding, tr("UTF-8 BOM"), "newDocumentEncoding",
              static_cast<int>(core::TextEncoding::Utf8Bom),
              &DocumentSettings::newDocumentEncoding);
        radio(encoding, tr("UTF-16 LE BOM"), "newDocumentEncoding",
              static_cast<int>(core::TextEncoding::Utf16LeBom),
              &DocumentSettings::newDocumentEncoding);
        radio(encoding, tr("UTF-16 BE BOM"), "newDocumentEncoding",
              static_cast<int>(core::TextEncoding::Utf16BeBom),
              &DocumentSettings::newDocumentEncoding);
        auto* fallback =
            choiceCard(tr("Кодировка по умолчанию"),
                       tr("Применяется, если кодировку открываемого файла не удалось распознать."));
        radio(fallback, tr("Автоматически определять кодировку (рекомендуется)"),
              "encodingFallback", static_cast<int>(core::EncodingFallback::Automatic),
              &DocumentSettings::encodingFallback);
        radio(fallback, tr("UTF-8"), "encodingFallback",
              static_cast<int>(core::EncodingFallback::Utf8), &DocumentSettings::encodingFallback);
        radio(fallback, tr("ANSI (кодировка Windows)"), "encodingFallback",
              static_cast<int>(core::EncodingFallback::Windows1251),
              &DocumentSettings::encodingFallback);
        auto* tabs = choiceCard(
            tr("Клавиша Tab"),
            tr("«По умолчанию» вставляет символ табуляции. Правка действует на следующие "
               "нажатия Tab."));
        radio(tabs, tr("По умолчанию (\\t)"), "tabSpaces", 0, &DocumentSettings::tabSpaces);
        radio(tabs, tr("2 пробела"), "tabSpaces", 2, &DocumentSettings::tabSpaces);
        radio(tabs, tr("4 пробела"), "tabSpaces", 4, &DocumentSettings::tabSpaces);
        radio(tabs, tr("8 пробелов"), "tabSpaces", 8, &DocumentSettings::tabSpaces);
    }
    if (section == DocumentSettingsSection::All)
        contentLayout->addStretch();
    refreshValues();
    qApp->installEventFilter(this);
}

DocumentOptionsWidget::~DocumentOptionsWidget() { qApp->removeEventFilter(this); }

bool DocumentOptionsWidget::eventFilter(QObject* watched, QEvent* event) {
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
        static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() ==
            kDocumentSettingsProperty) {
        refreshValues();
    }
    return QWidget::eventFilter(watched, event);
}

void DocumentOptionsWidget::refreshValues() {
    const auto values = documentSettingsValues(*qApp);
    for (auto* button : findChildren<QAbstractButton*>()) {
        const auto key = button->property("documentSettingKey").toString();
        if (key.isEmpty()) {
            continue;
        }
        const auto value = button->property("documentSettingValue");
        const QSignalBlocker blocker(button);
        button->setChecked(value.isValid() ? values.value(key).toInt() == value.toInt()
                                           : values.value(key).toBool());
    }
    if (webSearchTemplate_) {
        const auto address = values.value(QStringLiteral("webSearchTemplate")).toString();
        const auto engine = values.value(QStringLiteral("webSearchEngine")).toInt();
        if (webSearchTemplate_->text() != address) {
            webSearchTemplate_->setText(address);
        }
        webSearchTemplateError_->setVisible(!isValidWebSearchTemplate(address));
        const bool showCustomOptions = engine == static_cast<int>(WebSearchEngine::Custom);
        const bool revealing = showCustomOptions && webSearchCustomOptions_->isHidden();
        webSearchCustomOptions_->setVisible(showCustomOptions);
        if (revealing) {
            // Общее оформление страницы пропускает поля, пока они скрыты.
            applySettingsAppearance(webSearchCustomOptions_);
        }
    }
}

} // namespace

QWidget* createDocumentSettingsPage(DocumentSettingsSection section, QWidget* parent) {
    return new DocumentOptionsWidget(section, parent);
}

DocumentSettingsPage::DocumentSettingsPage(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("documentSettingsPage"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(createDocumentSettingsPage(DocumentSettingsSection::All, scroll));
    layout->addWidget(scroll);
    installSmoothScroll(*scroll, QStringLiteral("documentOptions"));
    resize(660, 600);
}

} // namespace notex::ui
