#include "ui/find_replace_dialog.h"

#include "ui/animation_settings.h"

#include "ui/context_menu_style.h"
#include "ui/corner_radius_settings.h"
#include "ui/editor_shadow_paint.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/input_panel_widgets.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QColor>
#include <QEasingCurve>
#include <QFontMetrics>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSizePolicy>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include <algorithm>

namespace notex::ui {

namespace {

constexpr int kFindFieldWidth = 206;
constexpr int kIconButtonExtent = 32;
constexpr int kPanelPadding = 6;
constexpr int kButtonSpacing = 6;

} // namespace

FindReplaceDialog::FindReplaceDialog(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("findReplacePanel"));
    setAccessibleName(tr("Поиск и замена"));
    setAutoFillBackground(false);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_NoSystemBackground);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setProperty("notexFindPanelCornerRadius", cornerRadius(*qApp, CornerRadiusRole::FindPanel));
    setProperty("notexFindPanelFadeOutDuration", animationDuration(*qApp, AnimationRole::FindHide));
    hide();

    disclosureButton_ = new FindPanelIconButton(
        FindPanelIconButton::Glyph::Disclosure, QStringLiteral("findPanelDisclosureButton"),
        tr("Показать параметры поиска и замены"), kIconButtonExtent, this);
    disclosureButton_->setCheckable(true);
    nextButton_ = new FindPanelIconButton(FindPanelIconButton::Glyph::Next,
                                          QStringLiteral("findNextArrowButton"), tr("Найти далее"),
                                          kIconButtonExtent, this);
    previousButton_ = new FindPanelIconButton(FindPanelIconButton::Glyph::Previous,
                                              QStringLiteral("findPreviousArrowButton"),
                                              tr("Найти ранее"), kIconButtonExtent, this);
    findAllButton_ = new FindPanelIconButton(FindPanelIconButton::Glyph::FindAll,
                                             QStringLiteral("findAllButton"), tr("Найти все"),
                                             kIconButtonExtent, this);
    closeButton_ = new FindPanelIconButton(FindPanelIconButton::Glyph::Close,
                                           QStringLiteral("findPanelCloseButton"),
                                           tr("Закрыть поиск и замену"), kIconButtonExtent, this);

    findEdit_ = new FindPanelLineEdit(tr("Найти"), this);
    findEdit_->setObjectName(QStringLiteral("findTextEdit"));
    findEdit_->setAccessibleName(tr("Найти"));
    findEdit_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    findEdit_->setFixedWidth(kFindFieldWidth);
    findEdit_->setProperty("notexInputCornerRadiusRole",
                           static_cast<int>(CornerRadiusRole::FindField));
    replaceEdit_ = new FindPanelLineEdit(tr("Заменить"), this);
    replaceEdit_->setObjectName(QStringLiteral("replaceTextEdit"));
    replaceEdit_->setAccessibleName(tr("Заменить"));
    replaceEdit_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    replaceEdit_->setFixedWidth(kFindFieldWidth);
    replaceEdit_->setProperty("notexInputCornerRadiusRole",
                              static_cast<int>(CornerRadiusRole::ReplaceField));
    filterMenu_ = new QMenu(this);
    filterMenu_->setObjectName(QStringLiteral("findFilterMenu"));
    filterMenu_->setProperty("notexSymmetricTextMargins", true);
    filterMenu_->setProperty("notexMenuUseCheckmarkIndicator", true);
    filterMenu_->setProperty("notexMenuAdaptiveCheckColumn", true);
    setContextMenuCornerRadiusRoles(*filterMenu_, CornerRadiusRole::FindFilterMenu,
                                    CornerRadiusRole::FindFilterMenuItem);
    cyclicAction_ = filterMenu_->addAction(tr("Циклический переход"));
    cyclicAction_->setObjectName(QStringLiteral("findCyclicAction"));
    cyclicAction_->setCheckable(true);
    caseAction_ = filterMenu_->addAction(tr("Учитывать регистр"));
    caseAction_->setObjectName(QStringLiteral("findCaseAction"));
    caseAction_->setCheckable(true);
    wholeWordAction_ = filterMenu_->addAction(tr("Только целые слова"));
    wholeWordAction_->setObjectName(QStringLiteral("findWholeWordAction"));
    wholeWordAction_->setCheckable(true);
    auto* regexAction = filterMenu_->addAction(tr("Регулярные выражения"));
    regexAction->setObjectName(QStringLiteral("findRegexAction"));
    regexAction->setCheckable(true);
    regexAction->setToolTip(tr("Поиск по регулярным выражениям пока недоступен"));
    regexAction->setEnabled(false);
    connect(filterMenu_, &QMenu::aboutToShow, this, [this] {
        const bool showChecks =
            cyclicAction_->isChecked() || caseAction_->isChecked() || wholeWordAction_->isChecked();
        filterMenu_->setProperty("notexMenuShowCheckColumn", showChecks);
        filterMenu_->updateGeometry();
    });

    auto* searchRow = new QHBoxLayout;
    searchRow->setSpacing(0);
    searchRow->addWidget(disclosureButton_);
    searchRow->addSpacing(kButtonSpacing);
    searchRow->addWidget(findEdit_);
    searchRow->addSpacing(kButtonSpacing);
    searchRow->addWidget(findAllButton_, 0, Qt::AlignVCenter);
    searchRow->addSpacing(kButtonSpacing);
    searchRow->addWidget(nextButton_, 0, Qt::AlignVCenter);
    searchRow->addSpacing(kButtonSpacing);
    searchRow->addWidget(previousButton_, 0, Qt::AlignVCenter);
    searchRow->addSpacing(kButtonSpacing);
    searchRow->addWidget(closeButton_, 0, Qt::AlignVCenter);
    replaceButton_ = new FindPanelIconButton(FindPanelIconButton::Glyph::Replace,
                                             QStringLiteral("replaceButton"), tr("Заменить"),
                                             kIconButtonExtent, this);
    replaceAllButton_ = new FindPanelIconButton(FindPanelIconButton::Glyph::ReplaceAll,
                                                QStringLiteral("replaceAllButton"),
                                                tr("Заменить всё"), kIconButtonExtent, this);
    filterButton_ = new FindPanelIconButton(FindPanelIconButton::Glyph::Filters,
                                            QStringLiteral("findFilterButton"),
                                            tr("Параметры поиска"), kIconButtonExtent, this);
    auto* replaceRow = new QHBoxLayout;
    replaceRow->setSpacing(0);
    replaceRow->addSpacing(disclosureButton_->width() + kButtonSpacing);
    replaceRow->addWidget(replaceEdit_);
    replaceRow->addSpacing(kButtonSpacing);
    replaceRow->addWidget(replaceButton_, 0, Qt::AlignVCenter);
    replaceRow->addSpacing(kButtonSpacing);
    replaceRow->addWidget(replaceAllButton_, 0, Qt::AlignVCenter);
    replaceRow->addSpacing(kButtonSpacing);
    replaceRow->addWidget(filterButton_, 0, Qt::AlignVCenter);
    replaceRow->addStretch();

    expandedContent_ = new QWidget(this);
    expandedContent_->setObjectName(QStringLiteral("findPanelExpandedContent"));
    auto* expandedLayout = new QVBoxLayout(expandedContent_);
    expandedLayout->setContentsMargins(0, kPanelPadding, 0, 0);
    expandedLayout->setSpacing(kPanelPadding);
    expandedLayout->addLayout(replaceRow);

    layout_ = new QVBoxLayout(this);
    layout_->setSpacing(0);
    layout_->addLayout(searchRow);
    layout_->addWidget(expandedContent_);
    QWidget::setTabOrder(disclosureButton_, findEdit_);
    QWidget::setTabOrder(findEdit_, findAllButton_);
    QWidget::setTabOrder(findAllButton_, nextButton_);
    QWidget::setTabOrder(nextButton_, previousButton_);
    QWidget::setTabOrder(previousButton_, closeButton_);
    QWidget::setTabOrder(closeButton_, replaceEdit_);
    QWidget::setTabOrder(replaceEdit_, replaceButton_);
    QWidget::setTabOrder(replaceButton_, replaceAllButton_);
    QWidget::setTabOrder(replaceAllButton_, filterButton_);

    opacityEffect_ = new QGraphicsOpacityEffect(this);
    opacityEffect_->setOpacity(1.0);
    setGraphicsEffect(opacityEffect_);
    fadeAnimation_ = new QPropertyAnimation(opacityEffect_, "opacity", this);
    fadeAnimation_->setObjectName(QStringLiteral("findPanelFadeAnimation"));
    configureAnimation(*fadeAnimation_, AnimationRole::FindHide);
    setProperty("notexFindPanelFadeInDuration", animationDuration(*qApp, AnimationRole::FindShow));
    connect(fadeAnimation_, &QPropertyAnimation::finished, this, [this] {
        if (opacityEffect_->opacity() <= 0.0) {
            hide();
        }
    });

    expansionAnimation_ = new QVariantAnimation(this);
    expansionAnimation_->setObjectName(QStringLiteral("findPanelExpansionAnimation"));
    configureAnimation(*expansionAnimation_, AnimationRole::FindExpand);
    connect(expansionAnimation_, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& value) { applyExpansionProgress(value.toReal()); });
    connect(expansionAnimation_, &QVariantAnimation::finished, this, [this] {
        if (expansionProgress_ <= 0.0) {
            expandedContent_->hide();
        }
    });

    connect(findEdit_, &QLineEdit::textChanged, this, [this] {
        updateButtons();
        emit searchParametersChanged();
    });
    connect(caseAction_, &QAction::toggled, this, &FindReplaceDialog::searchParametersChanged);
    connect(wholeWordAction_, &QAction::toggled, this, &FindReplaceDialog::searchParametersChanged);
    connect(nextButton_, &QAbstractButton::clicked, this, [this] {
        emit findRequested(findEdit_->text(), SearchDirection::Forward, caseAction_->isChecked(),
                           wholeWordAction_->isChecked());
    });
    connect(previousButton_, &QAbstractButton::clicked, this, [this] {
        emit findRequested(findEdit_->text(), SearchDirection::Backward, caseAction_->isChecked(),
                           wholeWordAction_->isChecked());
    });
    connect(findAllButton_, &QAbstractButton::clicked, this, [this] {
        emit findAllRequested(findEdit_->text(), caseAction_->isChecked(),
                              wholeWordAction_->isChecked());
    });
    connect(replaceButton_, &QAbstractButton::clicked, this, [this] {
        emit replaceRequested(findEdit_->text(), replaceEdit_->text(), caseAction_->isChecked(),
                              wholeWordAction_->isChecked());
    });
    connect(replaceAllButton_, &QAbstractButton::clicked, this, [this] {
        emit replaceAllRequested(findEdit_->text(), replaceEdit_->text(), caseAction_->isChecked(),
                                 wholeWordAction_->isChecked());
    });
    connect(filterButton_, &QAbstractButton::clicked, this, [this] {
        filterMenu_->popup(filterButton_->mapToGlobal(QPoint(0, filterButton_->height())));
    });
    connect(closeButton_, &QAbstractButton::clicked, this, &FindReplaceDialog::dismissAnimated);
    connect(disclosureButton_, &QAbstractButton::toggled, this, &FindReplaceDialog::setExpanded);
    connect(findEdit_, &QLineEdit::returnPressed, nextButton_, &QAbstractButton::click);

    updateButtons();
    setExpanded(false);
    refreshAppearance();
}

QRect FindReplaceDialog::panelRect() const noexcept {
    return rect().adjusted(shadowExtent_, shadowExtent_, -shadowExtent_, -shadowExtent_);
}

int FindReplaceDialog::expandedContentHeight() const {
    return kPanelPadding + std::max(kIconButtonExtent, replaceEdit_->minimumHeight());
}

QSize FindReplaceDialog::expandedPanelSize() const {
    return {panelRect().width(), 2 * kPanelPadding +
                                     std::max(kIconButtonExtent, findEdit_->minimumHeight()) +
                                     expandedContentHeight()};
}

bool FindReplaceDialog::cyclicSearchEnabled() const noexcept { return cyclicAction_->isChecked(); }

QVariantMap FindReplaceDialog::settingsValues() const {
    return {{QStringLiteral("cyclic"), cyclicAction_->isChecked()},
            {QStringLiteral("caseSensitive"), caseAction_->isChecked()},
            {QStringLiteral("wholeWords"), wholeWordAction_->isChecked()}};
}

void FindReplaceDialog::restoreSettings(const QVariantMap& values) {
    cyclicAction_->setChecked(
        values.value(QStringLiteral("cyclic"), cyclicAction_->isChecked()).toBool());
    caseAction_->setChecked(
        values.value(QStringLiteral("caseSensitive"), caseAction_->isChecked()).toBool());
    wholeWordAction_->setChecked(
        values.value(QStringLiteral("wholeWords"), wholeWordAction_->isChecked()).toBool());
}

FindReplaceDialog::DocumentState FindReplaceDialog::documentState() const {
    const bool dismissing = fadeAnimation_->state() == QAbstractAnimation::Running &&
                            fadeAnimation_->endValue().toReal() == 0.0;
    return {findEdit_->text(), replaceEdit_->text(), disclosureButton_->isChecked(),
            isVisible() && !dismissing};
}

void FindReplaceDialog::restoreDocumentState(const DocumentState& state) {
    if (!state.visible && isHidden() && fadeAnimation_->state() == QAbstractAnimation::Stopped &&
        expansionAnimation_->state() == QAbstractAnimation::Stopped &&
        disclosureButton_->isChecked() == state.expanded &&
        expansionProgress_ == (state.expanded ? 1.0 : 0.0) && findEdit_->text() == state.findText &&
        replaceEdit_->text() == state.replacement)
        return;
    fadeAnimation_->stop();
    expansionAnimation_->stop();
    hide();
    findEdit_->setText(state.findText);
    replaceEdit_->setText(state.replacement);
    if (disclosureButton_->isChecked() != state.expanded)
        disclosureButton_->setChecked(state.expanded);
    else
        setExpanded(state.expanded);
    opacityEffect_->setOpacity(1.0);
    if (state.visible) {
        show();
        raise();
    }
}

void FindReplaceDialog::showForFind(const QString& selectedText) {
    disclosureButton_->setChecked(false);
    showWithSelection(selectedText);
    findEdit_->selectAll();
    findEdit_->setFocus();
}

void FindReplaceDialog::showForReplace(const QString& selectedText) {
    disclosureButton_->setChecked(true);
    showWithSelection(selectedText);
    replaceEdit_->selectAll();
    replaceEdit_->setFocus();
}

void FindReplaceDialog::showWithSelection(const QString& selectedText) {
    const bool wasVisible = isVisible();
    fadeAnimation_->stop();
    if (!wasVisible) {
        opacityEffect_->setOpacity(0.0);
    }
    if (!selectedText.isEmpty() && !selectedText.contains(QLatin1Char('\n'))) {
        findEdit_->setText(selectedText);
    }
    adjustSize();
    show();
    raise();
    if (!wasVisible || opacityEffect_->opacity() < 1.0) {
        configureAnimation(*fadeAnimation_, AnimationRole::FindShow);
        fadeAnimation_->setStartValue(opacityEffect_->opacity());
        fadeAnimation_->setEndValue(1.0);
        fadeAnimation_->start();
    }
}

void FindReplaceDialog::setExpanded(const bool expanded) {
    disclosureButton_->setAccessibleName(expanded ? tr("Скрыть параметры поиска и замены")
                                                  : tr("Показать параметры поиска и замены"));
    disclosureButton_->setToolTip(disclosureButton_->accessibleName());
    expansionAnimation_->stop();
    if (expanded) {
        expandedContent_->show();
    }
    if (!isVisible()) {
        applyExpansionProgress(expanded ? 1.0 : 0.0);
        expandedContent_->setVisible(expanded);
        return;
    }
    expansionAnimation_->setStartValue(expansionProgress_);
    expansionAnimation_->setEndValue(expanded ? 1.0 : 0.0);
    configureAnimation(*expansionAnimation_,
                       expanded ? AnimationRole::FindExpand : AnimationRole::FindCollapse);
    expansionAnimation_->start();
}

void FindReplaceDialog::applyExpansionProgress(const qreal progress) {
    expansionProgress_ = std::clamp(progress, 0.0, 1.0);
    expandedContent_->setMaximumHeight(qRound(expandedContentHeight() * expansionProgress_));
    layout_->activate();
    adjustSize();
}

void FindReplaceDialog::dismissAnimated() {
    if (isHidden()) {
        return;
    }
    fadeAnimation_->stop();
    configureAnimation(*fadeAnimation_, AnimationRole::FindHide);
    fadeAnimation_->setStartValue(opacityEffect_->opacity());
    fadeAnimation_->setEndValue(0.0);
    fadeAnimation_->start();
}

void FindReplaceDialog::refreshAppearance() {
    shadowExtent_ = refreshInputPanelAppearance(*this, *layout_, {findEdit_, replaceEdit_});
    applyExpansionProgress(expansionProgress_);
    update();
    for (QAbstractButton* button :
         {disclosureButton_, findAllButton_, nextButton_, previousButton_, closeButton_,
          replaceButton_, replaceAllButton_, filterButton_}) {
        button->update();
    }
}

void FindReplaceDialog::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        dismissAnimated();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void FindReplaceDialog::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    paintInputPanel(painter, *this, panelRect(), shadowExtent_, {findEdit_, replaceEdit_});
}

void FindReplaceDialog::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    adjustSize();
}

void FindReplaceDialog::updateButtons() {
    const bool hasText = !findEdit_->text().isEmpty();
    nextButton_->setEnabled(hasText);
    previousButton_->setEnabled(hasText);
    findAllButton_->setEnabled(hasText);
    replaceButton_->setEnabled(hasText);
    replaceAllButton_->setEnabled(hasText);
}

} // namespace notex::ui
