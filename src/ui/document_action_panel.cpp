#include "ui/document_action_panel.h"

#include "ui/animation_settings.h"

#include "ui/input_panel_widgets.h"

#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QIntValidator>
#include <QKeyEvent>
#include <QLabel>
#include <QPropertyAnimation>
#include <QVBoxLayout>

#include <limits>

namespace notex::ui {

DocumentActionPanel::DocumentActionPanel(const Mode mode, QWidget* parent)
    : QWidget(parent), mode_(mode) {
    const bool line = mode == Mode::GoToLine;
    setObjectName(line ? QStringLiteral("goToLinePanel") : QStringLiteral("renameFilePanel"));
    setAccessibleName(line ? tr("Перейти к строке") : tr("Переименовать файл"));
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_NoSystemBackground);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    hide();

    input_ = new FindPanelLineEdit(line ? tr("Номер строки") : tr("Новое название файла"), this);
    input_->setObjectName(line ? QStringLiteral("goToLineEdit") : QStringLiteral("renameFileEdit"));
    input_->setAccessibleName(line ? tr("Номер строки") : tr("Новое название файла"));
    input_->setProperty("notexInputCornerRadiusRole",
                        static_cast<int>(CornerRadiusRole::FindField));
    input_->setFixedWidth(line ? 206 : 320);
    if (line) {
        input_->setValidator(new QIntValidator(1, std::numeric_limits<int>::max(), input_));
    }
    submitButton_ = new FindPanelIconButton(
        line ? FindPanelIconButton::Glyph::GoToLine : FindPanelIconButton::Glyph::Confirm,
        line ? QStringLiteral("goToLineSubmitButton") : QStringLiteral("renameFileSubmitButton"),
        line ? tr("Перейти") : tr("Переименовать"), 32, this);
    closeButton_ = new FindPanelIconButton(FindPanelIconButton::Glyph::Close,
                                           line ? QStringLiteral("goToLineCloseButton")
                                                : QStringLiteral("renameFileCloseButton"),
                                           tr("Закрыть панель"), 32, this);
    auto* row = new QHBoxLayout;
    row->setSpacing(6);
    row->addWidget(input_);
    row->addWidget(submitButton_);
    row->addWidget(closeButton_);
    layout_ = new QVBoxLayout(this);
    layout_->setSpacing(6);
    layout_->addLayout(row);
    errorLabel_ = new QLabel(this);
    errorLabel_->setObjectName(QStringLiteral("renameFileValidationError"));
    errorLabel_->setTextFormat(Qt::PlainText);
    errorLabel_->setWordWrap(true);
    errorLabel_->setFixedWidth(input_->width());
    errorLabel_->hide();
    layout_->addWidget(errorLabel_);
    setTabOrder(input_, submitButton_);
    setTabOrder(submitButton_, closeButton_);

    opacityEffect_ = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(opacityEffect_);
    fadeAnimation_ = new QPropertyAnimation(opacityEffect_, "opacity", this);
    fadeAnimation_->setEasingCurve(QEasingCurve::OutCubic);
    connect(fadeAnimation_, &QPropertyAnimation::finished, this, [this] {
        if (opacityEffect_->opacity() <= 0.0) {
            hide();
            emit dismissed();
        }
    });
    connect(input_, &QLineEdit::textChanged, this, [this](const QString& name) {
        if (mode_ == Mode::RenameFile) {
            emit fileNameChanged(name);
        }
        updateButton();
    });
    connect(input_, &QLineEdit::returnPressed, this, &DocumentActionPanel::submit);
    connect(submitButton_, &QAbstractButton::clicked, this, &DocumentActionPanel::submit);
    connect(closeButton_, &QAbstractButton::clicked, this, &DocumentActionPanel::dismissAnimated);
    refreshAppearance();
    updateButton();
}

void DocumentActionPanel::showForLine(const int currentLine, const int maximumLine) {
    setMaximumLine(maximumLine);
    input_->setText(QString::number(currentLine));
    showInput();
    input_->selectAll();
}

void DocumentActionPanel::showForFile(const QString& fileName) {
    input_->setText(fileName);
    showInput();
    // Последняя точка отделяет расширение; начальная точка скрытого файла — часть имени.
    const qsizetype dot = fileName.lastIndexOf(QLatin1Char('.'));
    input_->setSelection(0, static_cast<int>(dot > 0 ? dot : fileName.size()));
}

void DocumentActionPanel::setMaximumLine(const int maximumLine) {
    maximumLine_ = std::max(1, maximumLine);
    input_->setToolTip(tr("Номер строки от 1 до %1").arg(maximumLine_));
    updateButton();
}

void DocumentActionPanel::setAvailableWidth(const int width) {
    const int preferred = mode_ == Mode::GoToLine ? 206 : 320;
    const int margins = 2 * shadowExtent_ + 12;
    const int fieldWidth = std::max(30, std::min(preferred, width - margins - 64 - 12));
    if (input_->width() != fieldWidth) {
        input_->setFixedWidth(fieldWidth);
        errorLabel_->setFixedWidth(fieldWidth);
        updatePanelSize();
    }
}

void DocumentActionPanel::setValidationError(const QString& error) {
    if (errorLabel_->text() != error) {
        errorLabel_->setText(error);
        errorLabel_->setVisible(!error.isEmpty());
        input_->setAccessibleDescription(error);
        updatePanelSize();
    }
    updateButton();
}

QString DocumentActionPanel::fileName() const { return input_->text(); }

QString DocumentActionPanel::inputText() const { return input_->text(); }

bool DocumentActionPanel::isDismissing() const {
    return fadeAnimation_->state() == QAbstractAnimation::Running &&
           fadeAnimation_->endValue().toReal() == 0.0;
}

void DocumentActionPanel::restoreForLine(const QString& text, const int maximumLine,
                                         const bool visible) {
    fadeAnimation_->stop();
    hide();
    setMaximumLine(maximumLine);
    input_->setText(text);
    opacityEffect_->setOpacity(1.0);
    if (visible) {
        updatePanelSize();
        show();
        raise();
    }
}

void DocumentActionPanel::updatePanelSize() {
    // sizeHint вложенного layout не учитывает перенос QLabel при фиксированной ширине.
    // Закрепляем высоту для текущей ширины, чтобы ошибка не сжималась под полем.
    errorLabel_->setMinimumHeight(0);
    errorLabel_->setMaximumHeight(QWIDGETSIZE_MAX);
    if (!errorLabel_->text().isEmpty()) {
        errorLabel_->setFixedHeight(errorLabel_->heightForWidth(input_->width()));
    }
    layout_->invalidate();
    layout_->activate();
    adjustSize();
}

void DocumentActionPanel::showInput() {
    fadeAnimation_->stop();
    opacityEffect_->setOpacity(0.0);
    updatePanelSize();
    show();
    raise();
    input_->setFocus();
    configureAnimation(*fadeAnimation_, mode_ == Mode::GoToLine ? AnimationRole::GoToLineShow
                                                                : AnimationRole::RenameShow);
    fadeAnimation_->setStartValue(0.0);
    fadeAnimation_->setEndValue(1.0);
    fadeAnimation_->start();
}

void DocumentActionPanel::submit() {
    if (!isVisible() || !submitButton_->isEnabled()) {
        return;
    }
    if (mode_ == Mode::GoToLine) {
        emit lineRequested(input_->text().toInt());
    } else {
        emit renameRequested(input_->text());
    }
}

void DocumentActionPanel::dismissAnimated() {
    fadeAnimation_->stop();
    configureAnimation(*fadeAnimation_, mode_ == Mode::GoToLine ? AnimationRole::GoToLineHide
                                                                : AnimationRole::RenameHide);
    fadeAnimation_->setStartValue(opacityEffect_->opacity());
    fadeAnimation_->setEndValue(0.0);
    fadeAnimation_->start();
}

void DocumentActionPanel::updateButton() {
    bool valid = !input_->text().trimmed().isEmpty();
    if (mode_ == Mode::GoToLine) {
        bool number = false;
        const int line = input_->text().toInt(&number);
        valid = number && line >= 1 && line <= maximumLine_;
    } else {
        valid = valid && errorLabel_->text().isEmpty();
    }
    submitButton_->setEnabled(valid);
}

void DocumentActionPanel::refreshAppearance() {
    shadowExtent_ = refreshInputPanelAppearance(*this, *layout_, {input_});
    errorLabel_->setFont(findPanelAppearance(*qApp).fieldFont);
    errorLabel_->setStyleSheet(applicationTheme() == ApplicationTheme::Dark
                                   ? QStringLiteral("color: #ffaba2; background: transparent;")
                                   : QStringLiteral("color: #b42318; background: transparent;"));
    updatePanelSize();
    update();
    submitButton_->update();
    closeButton_->update();
}

QRect DocumentActionPanel::panelRect() const noexcept {
    return rect().adjusted(shadowExtent_, shadowExtent_, -shadowExtent_, -shadowExtent_);
}

void DocumentActionPanel::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    paintInputPanel(painter, *this, panelRect(), shadowExtent_, {input_});
}

void DocumentActionPanel::hideEvent(QHideEvent* event) {
    if (fadeAnimation_) {
        fadeAnimation_->stop();
    }
    QWidget::hideEvent(event);
}

void DocumentActionPanel::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        dismissAnimated();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

} // namespace notex::ui
