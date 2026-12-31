#include "ui/document_printing.h"

#include "ui/application_palette.h"
#include "ui/in_app_message_dialog.h"
#include "ui/platform/printer_settings.h"
#include "ui/rounded_scroll_bar.h"
#include "ui/settings_controls.h"
#include "ui/theme_icon.h"

#include <QApplication>
#include <QBoxLayout>
#include <QDesktopServices>
#include <QEventLoopLocker>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPrinter>
#include <QPrinterInfo>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QThreadPool>
#include <QTimer>
#include <QWheelEvent>

#include <array>
#include <memory>

namespace notex::ui {
namespace {

class Sheet final : public QWidget {
  public:
    explicit Sheet(const PrintJob& job) : job_(job) { setObjectName(QStringLiteral("printSheet")); }
    int index = 0;

  protected:
    void paintEvent(QPaintEvent*) override {
        if (index >= job_.pages.size())
            return;
        QPainter painter(this);
        painter.fillRect(rect(), Qt::white);
        const auto paper = job_.layout.fullRect(QPageLayout::Millimeter);
        const auto content = job_.layout.paintRect(QPageLayout::Millimeter);
        const auto sx = width() / paper.width();
        const auto sy = height() / paper.height();
        job_.drawPage(painter, index,
                      QRectF(content.x() * sx, content.y() * sy, content.width() * sx,
                             content.height() * sy));
    }

  private:
    const PrintJob& job_;
};

class PrintPanel final : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(PrintPanel)
  public:
    PrintPanel(InAppMessageDialog& dialog, const std::optional<QStringList>& printers, PrintJob job)
        : dialog_(dialog), job_(std::move(job)), sheet_(new Sheet(job_)) {
        setObjectName(QStringLiteral("printPanel"));
        columns_ = new QBoxLayout(QBoxLayout::LeftToRight, this);
        columns_->setContentsMargins(0, 0, 0, 0);
        columns_->setSpacing(24);
        fields_ = new QVBoxLayout;
        fields_->setSpacing(8);
        columns_->addLayout(fields_, 4);
        const auto configure = [&](QWidget* control, const QString& name, const QString& label) {
            control->setObjectName(name);
            control->setAccessibleName(label);
            control->setMinimumHeight(qMax(36, fontMetrics().height() + 18));
            control->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            if (auto* combo = qobject_cast<QComboBox*>(control))
                combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        };
        const auto field = [&](QWidget* control, const QString& name, const QString& label) {
            auto* box = new QVBoxLayout;
            box->setSpacing(4);
            auto* caption = new QLabel(label, this);
            caption->setBuddy(control);
            box->addWidget(caption);
            configure(control, name, label);
            box->addWidget(control);
            return box;
        };
        const bool dark = applicationTheme() == ApplicationTheme::Dark;
        const auto buttonStyle =
            QStringLiteral(
                "QPushButton { background: %1; color: %2; border: 1px solid transparent; "
                "border-radius: 7px; padding: 2px 6px; }"
                "QPushButton:disabled {color: %3;} QPushButton:hover:enabled {background: %4;} "
                "QPushButton:focus {border-color: %5;} QPushButton:pressed {background: %5;}")
                .arg(dark ? QStringLiteral("#404040") : QStringLiteral("#e7e7e7"),
                     dark ? QStringLiteral("#ececec") : QStringLiteral("#242424"),
                     dark ? QStringLiteral("#858585") : QStringLiteral("#999999"),
                     dark ? QStringLiteral("#525252") : QStringLiteral("#d7d7d7"),
                     dark ? QStringLiteral("#9277d9") : QStringLiteral("#ab92ed"));
        printer_ = new SettingsComboBox(this);
        auto* printerField = new QVBoxLayout;
        printerField->setSpacing(4);
        auto* row = new QHBoxLayout;
        auto* printerLabel = new QLabel(tr("Принтер"), this);
        printerLabel->setBuddy(printer_);
        row->addWidget(printerLabel);
        row->addStretch();
        printerField->addLayout(row);
        configure(printer_, QStringLiteral("printPrinter"), printerLabel->text());
        printerField->addWidget(printer_);
        fields_->addLayout(printerField);
        const auto settings = printerSettingsUrl();
        if (settings.isValid()) {
            auto* add = new QPushButton(tr("Добавить принтер"), this);
            add->setObjectName(QStringLiteral("printAddPrinter"));
            add->setStyleSheet(buttonStyle);
            add->setAutoDefault(false);
            row->addWidget(add);
            connect(add, &QPushButton::clicked, this, [this, settings] {
                if (!QDesktopServices::openUrl(settings)) {
                    feedback_->setText(tr("Не удалось открыть настройки принтеров."));
                    feedback_->show();
                    return;
                }
                refreshOnReturn_ = true;
            });
            connect(qApp, &QGuiApplication::applicationStateChanged, this,
                    [this](Qt::ApplicationState state) {
                        if (state == Qt::ApplicationActive && refreshOnReturn_) {
                            refreshOnReturn_ = false;
                            refreshPrinters(std::nullopt, true);
                        }
                    });
        }
        setFocusProxy(printer_);
        allow_ = new SettingsSwitch(tr("Разрешить приложению изменять параметры печати"), this);
        allow_->setObjectName(QStringLiteral("printAllowChanges"));
        allow_->setChecked(true);
        // До первого прохода layout высота переноса иначе считается по стартовой ширине QWidget.
        allow_->resize(allow_->sizeHint());
        fields_->addWidget(allow_);
        options_ = new QWidget(this);
        auto* setup = new QVBoxLayout(options_);
        setup->setContentsMargins(0, 0, 0, 0);
        setup->setSpacing(10);
        auto* paperRow = new QHBoxLayout;
        paperRow->setSpacing(10);
        paper_ = new SettingsComboBox(options_);
        paperRow->addLayout(field(paper_, QStringLiteral("printPaper"), tr("Размер бумаги")), 3);
        orientation_ = new SettingsComboBox(options_);
        orientation_->addItems({tr("Книжная"), tr("Альбомная")});
        paperRow->addLayout(
            field(orientation_, QStringLiteral("printOrientation"), tr("Ориентация")), 2);
        setup->addLayout(paperRow);
        auto* unitsRow = new QHBoxLayout;
        units_ = new SettingsComboBox(options_);
        units_->addItems({tr("Сантиметры"), tr("Дюймы"), tr("% от ширины листа")});
        configure(units_, QStringLiteral("printMarginUnits"), tr("Единицы измерения полей"));
        auto* label = new QLabel(tr("Поля"), options_);
        label->setBuddy(units_);
        unitsRow->addWidget(label, 1);
        unitsRow->addWidget(units_, 2);
        setup->addLayout(unitsRow);
        auto* margins = new QHBoxLayout;
        margins->setSpacing(8);
        const QStringList labels{tr("Слева"), tr("Справа"), tr("Сверху"), tr("Снизу")};
        for (int i = 0; i < 4; ++i) {
            auto* edit = new QLineEdit(QStringLiteral("1"), options_);
            edit->setMaxLength(9);
            edit->setAlignment(Qt::AlignCenter);
            margins->addLayout(field(edit, QStringLiteral("printMargin%1").arg(i), labels[i]), 1);
            margins_[i] = edit;
            connect(edit, &QLineEdit::textChanged, this, [this, i](QString text) {
                bool ok = false;
                const double amount =
                    text.replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
                values_[i] =
                    ok && qIsFinite(amount) && amount >= 0 && amount <= 100000 ? amount : -1;
                schedule();
            });
        }
        setup->addLayout(margins);
        fields_->addWidget(options_);
        defaults_ = new QLabel(this);
        defaults_->setTextFormat(Qt::PlainText);
        defaults_->setWordWrap(true);
        defaults_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        defaults_->hide();
        fields_->addWidget(defaults_);
        connect(allow_, &QCheckBox::toggled, this, [this](bool enabled) {
            options_->setVisible(enabled);
            defaults_->setVisible(!enabled);
            schedule();
        });
        connect(units_, &QComboBox::currentIndexChanged, this, [this](int unit) {
            const double factor = millimeters(unit_) / millimeters(unit);
            unit_ = unit;
            for (int i = 0; i < 4; ++i) {
                if (values_[i] < 0)
                    continue;
                values_[i] *= factor;
                const QSignalBlocker blocker(margins_[i]);
                margins_[i]->setText(QString::number(values_[i], 'g', 5)
                                         .replace(QLatin1Char('.'), QLatin1Char(',')));
            }
            schedule();
        });
        header_ = new QLineEdit(this);
        footer_ = new QLineEdit(this);
        auto* captions = new QHBoxLayout;
        captions->setSpacing(10);
        captions->addLayout(field(header_, QStringLiteral("printHeader"), tr("Верхний колонтитул")),
                            1);
        captions->addLayout(field(footer_, QStringLiteral("printFooter"), tr("Нижний колонтитул")),
                            1);
        fields_->addLayout(captions);
        header_->setPlaceholderText(tr("Например, &f"));
        footer_->setPlaceholderText(tr("Страница &p"));
        auto* hint = new QLabel(tr("&f — имя файла, &p — номер страницы"), this);
        hint->setTextFormat(Qt::PlainText);
        hint->setWordWrap(true);
        hint->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        fields_->addWidget(hint);
        fields_->addStretch();

        preview_ = new QVBoxLayout;
        columns_->addLayout(preview_, 5);
        preview_->setSpacing(10);
        auto* controls = new QHBoxLayout;
        controls->setSpacing(6);
        preview_->addLayout(controls);
        auto button = [&](const QString& text, const QString& description, const QString& name) {
            auto* b = new QPushButton(text, this);
            b->setObjectName(name);
            b->setAccessibleName(description);
            b->setToolTip(description);
            b->setAutoDefault(false);
            b->setMinimumSize(32, 32);
            auto buttonFont = font();
            if (text.size() == 1)
                buttonFont.setPixelSize(qMax(18, fontMetrics().height() + 2));
            b->setFont(buttonFont);
            b->setStyleSheet(buttonStyle);
            controls->addWidget(b);
            return b;
        };
        previous_ =
            button(QStringLiteral("‹"), tr("Предыдущая страница"), QStringLiteral("printPrevious"));
        page_ = new QLabel(this);
        page_->setAlignment(Qt::AlignCenter);
        controls->addWidget(page_);
        next_ = button(QStringLiteral("›"), tr("Следующая страница"), QStringLiteral("printNext"));
        controls->addStretch();
        smaller_ = button(QStringLiteral("−"), tr("Уменьшить"), QStringLiteral("printZoomOut"));
        percent_ = new QLabel(this);
        percent_->setObjectName(QStringLiteral("printZoomPercent"));
        percent_->setAlignment(Qt::AlignCenter);
        percent_->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("300 %")));
        controls->addWidget(percent_);
        larger_ = button(QStringLiteral("+"), tr("Увеличить"), QStringLiteral("printZoomIn"));
        auto* fit = button({}, tr("Сбросить масштаб предварительного просмотра"),
                           QStringLiteral("printFit"));
        fit->setIcon(sharedThemeIcon(themeIconResource(QStringLiteral("full-screen.svg"))));
        fit->setIconSize(QSize(24, 24));
        fit->setFixedSize(32, 32);
        scroll_ = new QScrollArea(this);
        scroll_->setFocusPolicy(Qt::NoFocus);
        scroll_->setFrameShape(QFrame::NoFrame);
        scroll_->setAlignment(Qt::AlignCenter);
        scroll_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
        scroll_->setMinimumHeight(138);
        installRoundedScrollBars(*scroll_);
        scroll_->setWidget(sheet_);
        sheet_->setAutoFillBackground(false);
        scroll_->viewport()->setAutoFillBackground(false);
        scroll_->viewport()->installEventFilter(this);
        sheet_->installEventFilter(this);
        dialog_.installEventFilter(this);
        preview_->addWidget(scroll_, 1);
        auto* selection = new QHBoxLayout;
        mode_ = new SettingsComboBox(this);
        mode_->addItems({tr("Все страницы"), tr("Выбранные страницы"), tr("Текущая страница")});
        configure(mode_, QStringLiteral("printPageMode"), tr("Печатать страницы"));
        selection->addWidget(mode_, 3);
        range_ = new QLineEdit(this);
        range_->setPlaceholderText(tr("Например, 1, 3–5"));
        configure(range_, QStringLiteral("printRange"), tr("Номера страниц"));
        range_->setMaxLength(1024);
        range_->hide();
        selection->addWidget(range_, 2);
        preview_->addLayout(selection);
        feedback_ = new QLabel(this);
        feedback_->setWordWrap(true);
        feedback_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        feedback_->hide();
        preview_->addWidget(feedback_);
        connect(mode_, &QComboBox::currentIndexChanged, this, [this](int mode) {
            range_->setVisible(mode == 1);
            updateSelection();
        });
        connect(range_, &QLineEdit::textChanged, this, [this] { updateSelection(); });

        connect(previous_, &QPushButton::clicked, this, [this] { showPage(sheet_->index - 1); });
        connect(next_, &QPushButton::clicked, this, [this] { showPage(sheet_->index + 1); });
        connect(larger_, &QPushButton::clicked, this, [this] { zoomBy(1); });
        connect(smaller_, &QPushButton::clicked, this, [this] { zoomBy(-1); });
        connect(fit, &QPushButton::clicked, this, [this] {
            zoom_ = 0;
            wheelDelta_ = 0;
            resizeSheet();
        });
        connect(printer_, &QComboBox::currentIndexChanged, this, [this] { loadPaper(); });
        connect(paper_, &QComboBox::currentIndexChanged, this, [this] { schedule(); });
        connect(orientation_, &QComboBox::currentIndexChanged, this, [this] { schedule(); });
        for (auto* caption : {header_, footer_})
            connect(caption, &QLineEdit::textChanged, this, [this] {
                if (job_.pages.isEmpty() || header_->text().isEmpty() != job_.header.isEmpty() ||
                    footer_->text().isEmpty() != job_.footer.isEmpty()) {
                    schedule();
                } else {
                    job_.header = header_->text();
                    job_.footer = footer_->text();
                    sheet_->update();
                }
            });
        delay_.setSingleShot(true);
        connect(&delay_, &QTimer::timeout, this, [this] { prepare(); });
        refreshPrinters(printers);
    }

    int heightForWidth(int width) const override {
        const bool stacked = stackColumns(width);
        const int fieldsWidth = stacked ? width : (width - columns_->spacing()) * 4 / 9;
        const int fieldsHeight =
            qMax(fields_->minimumSize().height(), fields_->heightForWidth(fieldsWidth));
        const int previewHeight =
            preview_->minimumSize().height() + previewExtent() - scroll_->minimumHeight();
        return stacked ? fieldsHeight + columns_->spacing() + previewHeight
                       : qMax(fieldsHeight, previewHeight);
    }
    ~PrintPanel() override { cancelPreview(); }

    PrintJob takeJob() { return std::move(job_); }

  protected:
    void resizeEvent(QResizeEvent* event) override {
        const bool stacked = stackColumns(width());
        columns_->setDirection(stacked ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        const int stretch = stacked ? 0 : 4;
        if (columns_->stretch(0) != stretch)
            columns_->setStretch(0, stretch);
        QWidget::resizeEvent(event);
    }
    bool eventFilter(QObject* object, QEvent* event) override {
        if (object == &dialog_ && event->type() == QEvent::Resize)
            scroll_->setMaximumHeight(dialog_.height() < 400 ? previewExtent() : QWIDGETSIZE_MAX);
        if ((object == scroll_->viewport() || object == sheet_) && event->type() == QEvent::Wheel) {
            auto* wheel = static_cast<QWheelEvent*>(event);
            if (wheel->modifiers() == Qt::ControlModifier && !job_.pages.isEmpty()) {
                wheelDelta_ += wheel->angleDelta().y();
                const int steps = wheelDelta_ / 120;
                wheelDelta_ %= 120;
                if (steps)
                    zoomBy(steps);
                wheel->accept();
                return true;
            }
            wheelDelta_ = 0;
        }
        if (object == scroll_->viewport() && event->type() == QEvent::Paint) {
            auto* area = scroll_->viewport();
            QPainter painter(area);
            painter.fillRect(area->rect(), applicationTheme() == ApplicationTheme::Dark
                                               ? darkPalette::titleBar
                                               : QColor(225, 225, 225));
            if (job_.pages.isEmpty()) {
                painter.setPen(palette().color(QPalette::WindowText));
                painter.drawText(area->rect().adjusted(12, 12, -12, -12),
                                 Qt::AlignCenter | Qt::TextWordWrap,
                                 error_.isEmpty() ? tr("Подготовка страниц…") : error_);
            }
            return true;
        }
        if (event->type() == QEvent::Resize && object == scroll_->viewport() && !zoom_)
            resizeSheet();
        return QWidget::eventFilter(object, event);
    }

  private:
    bool stackColumns(int width) const {
        return width < qMax(720, fields_->minimumSize().width() + columns_->spacing() +
                                     preview_->minimumSize().width());
    }

    int previewExtent() const { return qBound(138, dialog_.height() - 112, 270); }

    // Драйвер может ждать удалённый принтер. В рабочем потоке нет доступа к виджетам.
    template <class Work, class Apply> void queryPrinter(Work work, Apply apply) {
        QThreadPool::globalInstance()->start(
            [panel = QPointer<PrintPanel>(this), work = std::move(work), apply,
             lock = std::make_shared<QEventLoopLocker>()]() mutable {
                auto result = work();
                QMetaObject::invokeMethod(
                    qApp,
                    [panel, apply, result = std::move(result), lock]() mutable {
                        if (panel)
                            apply(*panel, std::move(result));
                    },
                    Qt::QueuedConnection);
            });
    }

    void refreshPrinters(const std::optional<QStringList>& printers, bool selectAdded = false) {
        const auto request = ++printerRequest_;
        loading_ = true;
        schedule();
        queryPrinter(
            [printers] {
                const auto names = printers ? *printers : QPrinterInfo::availablePrinterNames();
                return std::make_pair(names, names.isEmpty() ? QString{}
                                                             : QPrinterInfo::defaultPrinterName());
            },
            [request, selectAdded](PrintPanel& panel, const auto& result) {
                if (request == panel.printerRequest_)
                    panel.setPrinters(result.first, result.second, selectAdded);
            });
    }
    void setPrinters(const QStringList& names, const QString& defaultName, bool selectAdded) {
        QString selected = printer_->currentText();
        if (selectAdded) {
            for (const auto& name : names)
                if (printer_->findText(name) < 0) {
                    selected = name;
                    break;
                }
        }
        const QSignalBlocker blocker(printer_);
        printer_->clear();
        printer_->addItems(names);
        printer_->setCurrentText(names.contains(selected) ? selected : defaultName);
        job_.layout = QPageLayout();
        loadPaper();
    }

    void loadPaper() {
        const bool available = printer_->currentIndex() >= 0;
        printer_->setEnabled(available);
        printer_->setToolTip(printer_->currentText());
        const auto request = ++printerRequest_;
        if (!available) {
            setPaper({}, {});
            return;
        }
        // При заполнении списка refreshPrinters уже сбросил предпросмотр.
        if (!loading_) {
            loading_ = true;
            schedule();
        }
        queryPrinter(
            [name = printer_->currentText()] {
                const auto info = QPrinterInfo::printerInfo(name);
                return std::make_pair(info.supportedPageSizes(), info.defaultPageSize());
            },
            [request](PrintPanel& panel, auto result) {
                if (request == panel.printerRequest_)
                    panel.setPaper(std::move(result.first), result.second);
            });
    }
    void setPaper(QList<QPageSize> sizes, const QPageSize& defaultSize) {
        const QSignalBlocker blocker(paper_);
        loading_ = false;
        auto preferred = QPageSize(QPageSize::A4);
        if (paper_->currentIndex() >= 0)
            preferred = sizes_.at(paper_->currentIndex());
        sizes_ = std::move(sizes);
        if (sizes_.isEmpty() && defaultSize.isValid())
            sizes_ << defaultSize;
        paper_->clear();
        QStringList labels;
        int match = -1;
        int fallback = 0;
        for (const auto& size : std::as_const(sizes_)) {
            const auto mm = size.size(QPageSize::Millimeter);
            if (size.isEquivalentTo(preferred))
                match = int(labels.size());
            if (size.isEquivalentTo(defaultSize))
                fallback = int(labels.size());
            labels.append(tr("%1 · %2 × %3 мм")
                              .arg(size.name())
                              .arg(mm.width(), 0, 'g', 4)
                              .arg(mm.height(), 0, 'g', 4));
        }
        paper_->addItems(labels);
        paper_->setCurrentIndex(match >= 0 ? match : fallback);
        schedule(0);
    }
    double millimeters(int unit) const {
        if (unit == 0)
            return 10;
        if (unit == 1)
            return 25.4;
        const auto paper = sizes_.value(paper_->currentIndex()).size(QPageSize::Millimeter);
        const double width = orientation_->currentIndex() ? paper.height() : paper.width();
        return width > 0 ? width / 100 : 1;
    }

    QMarginsF requestedMargins() const {
        const double scale = millimeters(unit_);
        return {values_[0] * scale, values_[2] * scale, values_[1] * scale, values_[3] * scale};
    }

    void updateSelection() {
        job_.selection.reset();
        if (mode_->currentIndex() == 1) {
            QString text = range_->text();
            text.replace(QChar(0x2013), QLatin1Char('-')).replace(QChar(0x2014), QLatin1Char('-'));
            job_.selection = QPageRanges::fromString(text);
        } else if (mode_->currentIndex() == 2) {
            job_.selection.emplace().addPage(sheet_->index + 1);
        }
        QString message;
        if (!job_.pages.isEmpty()) {
            if (!job_.validSelection())
                message = tr("Укажите номера от 1 до %1 через запятую или диапазон.")
                              .arg(job_.pages.size());
            else if (!job_.usePrinterDefaults &&
                     job_.layout.margins(QPageLayout::Millimeter) != requestedMargins())
                message = tr("Поля увеличены до минимума, поддерживаемого принтером.");
        }
        feedback_->setText(message);
        feedback_->setVisible(!message.isEmpty());
        dialog_.setFormAcceptEnabled(job_.validSelection());
    }

    void cancelPreview() {
        if (previewCancelled_)
            previewCancelled_->store(true, std::memory_order_relaxed);
    }

    void schedule(int delay = 100) {
        cancelPreview();
        ++generation_;
        job_.pages.clear();
        dialog_.setFormAcceptEnabled(false);
        feedback_->hide();
        defaults_->clear();
        paper_->setToolTip(paper_->currentText());
        sheet_->hide();
        page_->setText(QStringLiteral("…"));
        smaller_->setEnabled(false);
        larger_->setEnabled(false);
        previous_->setEnabled(false);
        next_->setEnabled(false);
        error_.clear();
        paper_->setEnabled(!loading_);
        units_->setEnabled(!loading_);
        scroll_->viewport()->update();
        if (loading_) {
            delay_.stop();
            return;
        }
        if (printer_->currentIndex() < 0) {
            error_ = tr("Нет доступных принтеров.");
        } else if (allow_->isChecked()) {
            if (paper_->currentIndex() < 0)
                error_ = tr("Выберите другой принтер.");
            for (double value : values_)
                if (value < 0)
                    error_ = tr("Введите для каждого поля число не меньше нуля.");
        }
        delay_.start(delay);
    }
    void prepare() {
        if (loading_ || !error_.isEmpty() || busy_)
            return;
        busy_ = true;
        previewCancelled_ = std::make_shared<std::atomic_bool>(false);
        const bool defaults = !allow_->isChecked();
        if (job_.printer != printer_->currentText() || defaults != job_.usePrinterDefaults)
            job_.layout = QPageLayout();
        job_.usePrinterDefaults = defaults;
        job_.printer = printer_->currentText();
        job_.header = header_->text();
        job_.footer = footer_->text();
        const auto size = sizes_.value(paper_->currentIndex());
        const auto orientation =
            orientation_->currentIndex() ? QPageLayout::Landscape : QPageLayout::Portrait;
        queryPrinter(
            [job = job_, size, orientation, margins = requestedMargins(),
             cancelled = previewCancelled_]() mutable {
                if (cancelled->load(std::memory_order_relaxed))
                    return std::move(job);
                if (!job.layout.isValid() ||
                    (!job.usePrinterDefaults &&
                     (job.layout.pageSize() != size || job.layout.orientation() != orientation))) {
                    job.layout = QPageLayout();
                    if (const auto info = QPrinterInfo::printerInfo(job.printer); !info.isNull()) {
                        QPrinter printer(info, QPrinter::HighResolution);
                        if (job.usePrinterDefaults ||
                            ((printer.pageLayout().pageSize() == size ||
                              printer.setPageSize(size)) &&
                             (printer.pageLayout().orientation() == orientation ||
                              printer.setPageOrientation(orientation))))
                            job.layout = printer.pageLayout();
                    }
                }
                if (job.layout.isValid() && (job.usePrinterDefaults || job.applyMargins(margins)))
                    job.paginate(cancelled.get());
                return std::move(job);
            },
            [generation = generation_](PrintPanel& panel, PrintJob job) {
                panel.busy_ = false;
                panel.previewCancelled_.reset();
                if (generation != panel.generation_) {
                    if (!panel.loading_ && !panel.delay_.isActive())
                        panel.delay_.start(0);
                    return;
                }
                panel.job_ = std::move(job);
                panel.prepared();
            });
    }
    void prepared() {
        if (job_.pages.isEmpty())
            error_ =
                job_.layout.isValid()
                    ? tr("Недостаточно места для текста. Уменьшите поля или выберите другой "
                         "формат.")
                    : tr("Не удалось подготовить страницу. Выберите другой формат или принтер.");
        if (job_.usePrinterDefaults && job_.layout.isValid()) {
            const auto m = job_.layout.margins(QPageLayout::Millimeter);
            defaults_->setText(tr("Параметры принтера\n%1 · %2\nПоля в мм: слева %3, справа %4, "
                                  "сверху %5, снизу %6")
                                   .arg(job_.layout.pageSize().name(),
                                        job_.layout.orientation() == QPageLayout::Portrait
                                            ? tr("Книжная")
                                            : tr("Альбомная"))
                                   .arg(m.left(), 0, 'g', 4)
                                   .arg(m.right(), 0, 'g', 4)
                                   .arg(m.top(), 0, 'g', 4)
                                   .arg(m.bottom(), 0, 'g', 4));
        }
        showPage(sheet_->index);
    }
    void showPage(int index) {
        const int total = int(job_.pages.size());
        sheet_->index = qBound(0, index, qMax(0, total - 1));
        page_->setText(total ? tr("%1 из %2").arg(sheet_->index + 1).arg(total)
                             : QStringLiteral("…"));
        previous_->setEnabled(sheet_->index > 0);
        next_->setEnabled(sheet_->index + 1 < total);
        sheet_->setVisible(total > 0);
        updateSelection();
        scroll_->verticalScrollBar()->setValue(0);
        if (total) {
            resizeSheet();
            sheet_->update();
        } else {
            scroll_->viewport()->update();
        }
    }
    void zoomBy(int steps) {
        if (job_.pages.isEmpty())
            return;
        const int next = qBound(10, currentZoom_ + steps * 10, 300);
        if (next == currentZoom_ || (steps < 0 && currentZoom_ < 10))
            return;
        zoom_ = next;
        resizeSheet();
    }
    void resizeSheet() {
        if (job_.pages.isEmpty())
            return;
        const QSizeF natural = job_.layout.fullRect(QPageLayout::Point).size() * (96.0 / 72);
        const auto available = scroll_->maximumViewportSize() - QSize(24, 24);
        const double fit =
            qMin(available.width() / natural.width(), available.height() / natural.height());
        currentZoom_ = zoom_ ? zoom_ : qBound(0, qFloor(10 * fit) * 10, 300);
        // Очень крупный формат может не поместиться даже при минимальном ручном масштабе.
        percent_->setText(currentZoom_ ? tr("%1%").arg(currentZoom_) : tr("<10%"));
        smaller_->setEnabled(currentZoom_ > 10);
        larger_->setEnabled(currentZoom_ < 300);
        sheet_->resize((natural * (currentZoom_ ? currentZoom_ / 100.0 : fit)).toSize());
        scroll_->viewport()->update();
    }
    InAppMessageDialog& dialog_;
    PrintJob job_;
    Sheet* sheet_;
    QBoxLayout* columns_;
    QVBoxLayout *fields_, *preview_;
    QComboBox *printer_, *paper_, *orientation_;
    QLineEdit *header_, *footer_;
    QPushButton *previous_, *next_, *smaller_, *larger_;
    QLabel *page_, *percent_;
    QScrollArea* scroll_;
    QList<QPageSize> sizes_;
    QTimer delay_;
    int generation_ = 0;
    bool busy_ = false;
    std::shared_ptr<std::atomic_bool> previewCancelled_;
    int printerRequest_ = 0;
    bool loading_ = false;
    bool refreshOnReturn_ = false;
    SettingsSwitch* allow_;
    QWidget* options_;
    QComboBox *units_, *mode_;
    QLineEdit* range_;
    QLabel *feedback_, *defaults_;
    std::array<QLineEdit*, 4> margins_{};
    std::array<double, 4> values_{1, 1, 1, 1};
    int unit_ = 0;
    QString error_;
    int zoom_ = 0;
    int currentZoom_ = 0;
    int wheelDelta_ = 0;
};
} // namespace

std::optional<PrintJob> configurePrint(InAppMessageDialog& dialog, const QString& title,
                                       const QString& summary,
                                       const std::optional<QStringList>& printers, PrintJob job) {
    QPointer<PrintPanel> panel = new PrintPanel(dialog, printers, std::move(job));
    const bool accepted = dialog.execForm(title, summary, *panel,
                                          QCoreApplication::translate("PrintPanel", "Печатать"));
    std::optional<PrintJob> result;
    if (accepted && panel)
        result = panel->takeJob();
    delete panel.data();
    return result;
}
} // namespace notex::ui
