#include "ui/command_bar.h"

#include "ui/appearance_color_settings.h"
#include "ui/command_bar_metrics.h"
#include "ui/context_menu_style.h"
#include "ui/hover_delay.h"
#include "ui/menu_visibility_settings.h"
#include "ui/theme_icon.h"
#include "ui/title_bar_metrics.h"

#include <QAction>
#include <QApplication>
#include <QBrush>
#include <QCoreApplication>
#include <QEvent>
#include <QIcon>
#include <QKeySequence>
#include <QMenu>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QRadialGradient>
#include <QResource>
#include <QSizePolicy>
#include <QTimer>
#include <QToolButton>
#include <QVariant>
#include <QWidget>

#include <algorithm>

void initializeNoteXIcons() {
    static bool initialized = false;
    if (!initialized) {
        Q_INIT_RESOURCE(notex_icons);
        initialized = true;
    }
}

namespace {

constexpr int kCommandBarHeight = 40;
constexpr int kCommandButtonExtent = 32;
constexpr int kCommandIconExtent = 20;
constexpr int kCommandHighlightInset = 1;
constexpr int kOverflowRightMargin = 5 - kCommandHighlightInset;
constexpr int kCommandContentLeftPadding = 4;
constexpr int kCommandVerticalMargin = 4;
constexpr int kGroupSeparatorSlotWidth = 7;
constexpr int kGroupSeparatorLineWidth = 2;
constexpr int kGroupSeparatorHeight = 12;
constexpr int kCornerShadowAlpha = 30;

class CommandGroupSeparatorLine final : public QWidget {
  public:
    explicit CommandGroupSeparatorLine(QWidget* parent) : QWidget(parent) {
        setAttribute(Qt::WA_TranslucentBackground);
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(
            notex::ui::appearanceColor(*qApp, notex::ui::AppearanceColorRole::CommandBarSeparator));
        const qreal radius = static_cast<qreal>(width()) / 2.0;
        painter.drawRoundedRect(QRectF(rect()), radius, radius);
    }
};

void paintCornerShadow(QPainter& painter, const QPainterPath& cornerArea, const QPointF& center,
                       const qreal radius) {
    QRadialGradient shadowGradient(center, radius);
    shadowGradient.setColorAt(0.68, QColor(0, 0, 0, 0));
    shadowGradient.setColorAt(0.86, QColor(0, 0, 0, 11));
    shadowGradient.setColorAt(1.0, QColor(0, 0, 0, kCornerShadowAlpha));
    painter.fillPath(cornerArea, QBrush(shadowGradient));
}

} // namespace

namespace notex::ui {

CommandBar::CommandBar(QWidget* parent) : QToolBar(parent) {
    initializeNoteXIcons();
    setObjectName(QStringLiteral("applicationCommandBar"));
    setProperty("notexTopCornerRadius", kCommandBarTopCornerRadius);
    setProperty("notexCommandBarHeight", kCommandBarHeight);
    setProperty("notexTopPadding", kCommandVerticalMargin);
    setProperty("notexBottomPadding", kCommandVerticalMargin);
    setProperty("notexIconSize", kCommandIconExtent);
    setProperty("notexCommandButtonExtent", kCommandButtonExtent);
    setProperty("notexCommandOverflowRightMargin", kOverflowRightMargin);
    setProperty("notexCommandHighlightInset", kCommandHighlightInset);
    setProperty("notexContentLeftPadding", kCommandContentLeftPadding);
    setProperty("notexDualThemeIcons", true);
    setAccessibleName(tr("Панель команд"));
    setFixedHeight(kCommandBarHeight);
    setIconSize(QSize(kCommandIconExtent, kCommandIconExtent));
    setMovable(false);
    setFloatable(false);
    setToolButtonStyle(Qt::ToolButtonIconOnly);
    setContextMenuPolicy(Qt::NoContextMenu);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    QPalette commandBarPalette = palette();
    commandBarPalette.setColor(QPalette::Midlight,
                               appearanceColor(*qApp, AppearanceColorRole::CommandBarHighlight));
    setPalette(commandBarPalette);
    setProperty("notexHighlightColor",
                appearanceColor(*qApp, AppearanceColorRole::CommandBarHighlight));
    applyCornerRadiusSettings(*qApp);
    applyAppearanceSettings(*qApp);
    // Симметричный padding центрирует кнопки по высоте. Нулевая служебная ячейка добавляет
    // только штатный spacing 2 px слева и не связывает горизонтальный отступ с вертикальным.
    auto* leadingSpacing = new QWidget(this);
    leadingSpacing->setObjectName(QStringLiteral("commandLeadingSpacing"));
    leadingSpacing->setProperty("notexCommandLeadingSpacing", true);
    leadingSpacing->setFixedSize(0, kCommandButtonExtent);
    leadingSpacing->setFocusPolicy(Qt::NoFocus);
    leadingSpacing->setAttribute(Qt::WA_TransparentForMouseEvents);
    addWidget(leadingSpacing)->setObjectName(QStringLiteral("commandLeadingSpacingAction"));
    // Панель всегда полностью закрашивает себя в paintEvent().
    setAttribute(Qt::WA_OpaquePaintEvent);
}

bool CommandBar::event(QEvent* event) {
    const bool handled = QToolBar::event(event);
    if (event->type() == QEvent::Polish || event->type() == QEvent::StyleChange) {
        // Qt может сбросить этот признак при применении таблицы стилей.
        setAttribute(Qt::WA_OpaquePaintEvent);
    }
    switch (event->type()) {
    case QEvent::LayoutRequest:
    case QEvent::Polish:
    case QEvent::Resize:
    case QEvent::Show:
    case QEvent::StyleChange:
        centerExtensionButton();
        scheduleGroupSeparatorVisibilityUpdate();
        break;
    default:
        break;
    }
    return handled;
}

QToolButton* CommandBar::addCommand(QAction* action, const QString& iconFileName,
                                    const QString& buttonObjectName,
                                    const CornerRadiusRole cornerRadiusRole) {
    if (!action) {
        return nullptr;
    }

    const QString iconResource = themeIconResource(iconFileName);
    action->setIcon(sharedThemeIcon(iconResource));
    QString toolTip = action->text();
    const QList<QKeySequence> shortcuts = action->shortcuts();
    if (!shortcuts.isEmpty() && !shortcuts.constFirst().isEmpty()) {
        toolTip +=
            QStringLiteral(" (%1)").arg(shortcuts.constFirst().toString(QKeySequence::NativeText));
    }
    action->setToolTip(toolTip);
    action->setProperty("notexCommandIconFileName", iconFileName);
    action->setProperty("notexCommandButtonName", buttonObjectName);
    action->setProperty("notexCommandCornerRadiusRole", static_cast<int>(cornerRadiusRole));
    if (!commandOrder_.contains(action)) {
        commandOrder_.append(action);
    }
    QAction* before = nullptr;
    const auto visibleActions = actions();
    for (int i = commandOrder_.indexOf(action) + 1; i < commandOrder_.size(); ++i) {
        if (visibleActions.contains(commandOrder_.at(i))) {
            before = commandOrder_.at(i);
            break;
        }
    }
    insertAction(before, action);
    setFixedHeight(kCommandBarHeight);

    auto* button = qobject_cast<QToolButton*>(widgetForAction(action));
    if (!button) {
        return nullptr;
    }
    button->setObjectName(buttonObjectName);
    button->setProperty("notexCommandButton", true);
    button->setProperty("notexSvgResource", iconResource);
    button->setProperty("notexCornerRadiusRole", static_cast<int>(cornerRadiusRole));
    button->setProperty("notexPointerHighlightInset", kCommandHighlightInset);
    button->setProperty("notexPointerHighlightRadius", cornerRadius(*qApp, cornerRadiusRole));
    button->setFixedSize(kCommandButtonExtent, kCommandButtonExtent);
    button->setIconSize(QSize(kCommandIconExtent, kCommandIconExtent));
    // Кнопка доступна по Tab, но щелчок мышью не оставляет постоянную рамку после ухода курсора.
    button->setFocusPolicy(Qt::TabFocus);
    button->setAccessibleName(action->text());
    button->setAccessibleDescription(toolTip);
    button->setToolTip(toolTip);
    button->installEventFilter(this);
    updateStyleSheet();
    return button;
}

void CommandBar::refreshCommandIcons() {
    // Здесь есть и команды, скрытые с панели, но доступные из меню.
    for (auto* action : commandOrder_) {
        const QString fileName = action->property("notexCommandIconFileName").toString();
        if (fileName.isEmpty())
            continue;
        const QString resource = themeIconResource(fileName);
        action->setIcon(sharedThemeIcon(resource));
        if (auto* button = widgetForAction(action))
            button->setProperty("notexSvgResource", resource);
    }
}

void CommandBar::addGroupSeparator() {
    QAction* separator = addSeparator();
    commandOrder_.append(separator);
    configureGroupSeparator(separator);
}

void CommandBar::configureGroupSeparator(QAction* separator) {
    setFixedHeight(kCommandBarHeight);
    if (QWidget* separatorWidget = widgetForAction(separator)) {
        separatorWidget->setProperty("notexCommandGroupSeparator", true);
        separatorWidget->setFixedSize(kGroupSeparatorSlotWidth, kCommandButtonExtent);

        auto* separatorLine = new CommandGroupSeparatorLine(separatorWidget);
        separatorLine->setProperty("notexCommandGroupSeparatorLine", true);
        separatorLine->setProperty(
            "notexDividerColor", appearanceColor(*qApp, AppearanceColorRole::CommandBarSeparator));
        separatorLine->setProperty("notexDividerCornerRadius", kGroupSeparatorLineWidth / 2);
        separatorLine->setFixedSize(kGroupSeparatorLineWidth, kGroupSeparatorHeight);
        separatorLine->move((kGroupSeparatorSlotWidth - kGroupSeparatorLineWidth) / 2,
                            (kCommandButtonExtent - kGroupSeparatorHeight) / 2);
        separatorLine->setAttribute(Qt::WA_TransparentForMouseEvents);
    }
}

void CommandBar::setCommandVisible(QAction* action, bool visible) {
    if (!action || !commandOrder_.contains(action) || action->isSeparator()) {
        return;
    }
    if (actions().contains(action) == visible) {
        return;
    }
    if (visible && !actions().contains(action)) {
        addCommand(action, action->property("notexCommandIconFileName").toString(),
                   action->property("notexCommandButtonName").toString(),
                   static_cast<CornerRadiusRole>(
                       action->property("notexCommandCornerRadiusRole").toInt()));
    } else if (!visible && actions().contains(action)) {
        removeAction(action);
    }
    updateGroupSeparatorVisibility();
}

void CommandBar::setCommandOrder(const QStringList& order) {
    if (!validMenuFunctionOrder(MenuSurface::CommandBar, order)) {
        return;
    }
    QList<QAction*> reordered;
    QList<QAction*> separators;
    for (auto* action : commandOrder_) {
        if (action->isSeparator()) {
            separators.append(action);
        }
    }
    for (const auto& name : order) {
        if (name == kMenuSeparatorId) {
            if (separators.isEmpty()) {
                return;
            }
            reordered.append(separators.takeFirst());
        } else {
            const auto found =
                std::find_if(commandOrder_.cbegin(), commandOrder_.cend(),
                             [&name](QAction* action) { return action->objectName() == name; });
            if (found == commandOrder_.cend()) {
                return;
            }
            reordered.append(*found);
        }
    }
    if (reordered == commandOrder_) {
        return;
    }
    const auto displayed = actions();
    for (auto* action : commandOrder_) {
        removeAction(action);
    }
    commandOrder_ = reordered;
    for (auto* action : commandOrder_) {
        if (action->isSeparator()) {
            addAction(action);
            configureGroupSeparator(action);
        } else if (displayed.contains(action)) {
            addCommand(action, action->property("notexCommandIconFileName").toString(),
                       action->property("notexCommandButtonName").toString(),
                       static_cast<CornerRadiusRole>(
                           action->property("notexCommandCornerRadiusRole").toInt()));
        }
    }
    updateGroupSeparatorVisibility();
}

void CommandBar::updateGroupSeparatorVisibility() {
    // Оставляем одну границу только между непустыми группами. Пустые группы не занимают место.
    QAction* pendingSeparator = nullptr;
    bool hasCommand = false;
    const auto visibleActions = actions();
    for (QAction* command : commandOrder_) {
        if (command->isSeparator()) {
            command->setVisible(false);
            pendingSeparator = command;
        } else if (visibleActions.contains(command)) {
            if (hasCommand && pendingSeparator) {
                pendingSeparator->setVisible(true);
            }
            hasCommand = true;
            pendingSeparator = nullptr;
        }
    }
    scheduleGroupSeparatorVisibilityUpdate();
}

void CommandBar::applyCornerRadiusSettings(const QApplication& application) {
    setProperty("notexTopCornerRadius", cornerRadius(application, CornerRadiusRole::CommandBar));
    for (QToolButton* button : findChildren<QToolButton*>()) {
        const QVariant roleProperty = button->property("notexCornerRadiusRole");
        const int roleValue = roleProperty.toInt();
        if (!roleProperty.isValid() || !isValidCornerRadiusRole(roleValue)) {
            continue;
        }
        const qreal radius = cornerRadius(application, static_cast<CornerRadiusRole>(roleValue));
        button->setProperty("notexPointerHighlightRadius", radius);
        button->update();
    }
    updateStyleSheet();
    centerExtensionButton();
    update();
}

void CommandBar::applyAppearanceSettings(const QApplication& application) {
    QPalette updated = palette();
    updated.setColor(QPalette::Midlight,
                     appearanceColor(application, AppearanceColorRole::CommandBarHighlight));
    setPalette(updated);
    setProperty("notexHighlightColor",
                appearanceColor(application, AppearanceColorRole::CommandBarHighlight));
    const QColor separatorColor =
        appearanceColor(application, AppearanceColorRole::CommandBarSeparator);
    for (QWidget* separatorLine : findChildren<QWidget*>()) {
        if (separatorLine->property("notexCommandGroupSeparatorLine").toBool()) {
            separatorLine->setProperty("notexDividerColor", separatorColor);
            separatorLine->update();
        }
    }
    updateStyleSheet();
    update();
}

QSize CommandBar::sizeHint() const {
    QSize result = QToolBar::sizeHint();
    result.setHeight(kCommandBarHeight);
    return result;
}

QSize CommandBar::minimumSizeHint() const {
    return QSize(kCommandButtonExtent + 16, kCommandBarHeight);
}

bool CommandBar::eventFilter(QObject* watched, QEvent* event) {
    auto* button = qobject_cast<QToolButton*>(watched);
    if (button && button->objectName() == QStringLiteral("qt_toolbar_ext_button") &&
        event->type() == QEvent::Paint) {
        // Служебную кнопку Qt нельзя заменить подклассом. Рисуем её здесь, сохраняя меню и ввод.
        QPainter painter(button);
        painter.fillRect(button->rect(),
                         appearanceColor(*qApp, AppearanceColorRole::CommandBarBackground));
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF bounds = QRectF(button->rect())
                                  .adjusted(kCommandHighlightInset, kCommandHighlightInset,
                                            -kCommandHighlightInset, -kCommandHighlightInset);
        if (button->property("notexDelayedHover").toBool() || button->isDown() ||
            button->hasFocus()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(appearanceColor(*qApp, AppearanceColorRole::CommandOverflowHighlight));
            const qreal radius =
                cornerRadius(*qApp, CornerRadiusRole::CommandOverflowButtonHighlight);
            painter.drawRoundedRect(bounds, radius, radius);
        }
        painter.setPen(QPen(appearanceColor(*qApp, AppearanceColorRole::CommandOverflowArrow),
                            kTitleBarNavigationGlyphStrokeWidth, Qt::SolidLine, Qt::RoundCap,
                            Qt::RoundJoin));
        const QPointF center = bounds.center();
        const QPointF points[] = {
            {center.x() - kTitleBarNavigationArrowLongHalfExtent,
             center.y() - kTitleBarNavigationArrowShortHalfExtent},
            {center.x(), center.y() + kTitleBarNavigationArrowShortHalfExtent},
            {center.x() + kTitleBarNavigationArrowLongHalfExtent,
             center.y() - kTitleBarNavigationArrowShortHalfExtent}};
        painter.drawPolyline(points, 3);
        return true;
    }
    if (button && (event->type() == QEvent::Show || event->type() == QEvent::Hide)) {
        scheduleGroupSeparatorVisibilityUpdate();
    }
    if (button && button->property("notexCanceledPointerRelease").toBool()) {
        return false;
    }
    const bool pointerButtonEvent = event->type() == QEvent::MouseButtonPress ||
                                    event->type() == QEvent::MouseButtonRelease ||
                                    event->type() == QEvent::MouseButtonDblClick;
    if (button && pointerButtonEvent &&
        !pointerHighlightContains(button, static_cast<QMouseEvent*>(event)->position())) {
        const auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (event->type() == QEvent::MouseButtonRelease && button->isDown()) {
            button->setProperty("notexCanceledPointerRelease", true);
            QMouseEvent canceledRelease(QEvent::MouseButtonRelease, QPointF(-1.0, -1.0),
                                        mouseEvent->globalPosition(), mouseEvent->button(),
                                        mouseEvent->buttons(), mouseEvent->modifiers());
            QCoreApplication::sendEvent(button, &canceledRelease);
            button->setProperty("notexCanceledPointerRelease", false);
        } else {
            button->setDown(false);
        }
        event->accept();
        return true;
    }
    return QToolBar::eventFilter(watched, event);
}

void CommandBar::centerExtensionButton() {
    auto* extensionButton = findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"),
                                                    Qt::FindDirectChildrenOnly);
    if (!extensionButton) {
        return;
    }
    extensionButton->setFixedSize(kCommandButtonExtent, kCommandButtonExtent);
    static const QIcon overflowArrow(QStringLiteral(":/icons/dropdown.svg"));
    if (extensionButton->icon().cacheKey() != overflowArrow.cacheKey()) {
        extensionButton->setIcon(overflowArrow);
    }
    if (extensionButton->iconSize() != QSize(20, 20)) {
        extensionButton->setIconSize(QSize(20, 20));
    }
    extensionButton->setProperty(
        "notexCornerRadiusRole",
        static_cast<int>(CornerRadiusRole::CommandOverflowButtonHighlight));
    extensionButton->setProperty("notexPointerHighlightInset", kCommandHighlightInset);
    extensionButton->setProperty(
        "notexPointerHighlightRadius",
        cornerRadius(*qApp, CornerRadiusRole::CommandOverflowButtonHighlight));
    if (!extensionButton->styleSheet().isEmpty()) {
        // Не даём безадресному стилю кнопки наследоваться меню и подменять общий рендерер.
        extensionButton->setStyleSheet(QString());
    }
    if (QMenu* menu = extensionButton->menu()) {
        setContextMenuCornerRadiusRoles(*menu, CornerRadiusRole::CommandOverflowMenu,
                                        CornerRadiusRole::CommandOverflowMenuItem);
    }
    extensionButton->installEventFilter(this);
    // Резерв в layout включает правый отступ; выделение отстоит от края панели ровно на 5 px.
    extensionButton->move(width() - extensionButton->width() - kOverflowRightMargin,
                          (height() - extensionButton->height()) / 2);
}

void CommandBar::scheduleGroupSeparatorVisibilityUpdate() {
    if (separatorVisibilityUpdatePending_) {
        return;
    }
    separatorVisibilityUpdatePending_ = true;
    // Qt сначала распределяет команды между панелью и меню переполнения.
    // Скрываем только линию: это не меняет раскладку и не вызывает колебаний на границе ширин.
    QTimer::singleShot(0, this, [this] {
        separatorVisibilityUpdatePending_ = false;
        const auto commands = actions();
        for (int index = 0; index < commands.size(); ++index) {
            if (!commands.at(index)->isSeparator()) {
                continue;
            }
            QWidget* separator = widgetForAction(commands.at(index));
            if (!separator) {
                continue;
            }
            bool hasVisibleCommand = false;
            for (int next = index + 1; next < commands.size() && !commands.at(next)->isSeparator();
                 ++next) {
                QWidget* command = widgetForAction(commands.at(next));
                if (qobject_cast<QToolButton*>(command) && command->isVisible()) {
                    hasVisibleCommand = true;
                    break;
                }
            }
            for (QWidget* line : separator->findChildren<QWidget*>()) {
                if (line->property("notexCommandGroupSeparatorLine").toBool()) {
                    line->setVisible(hasVisibleCommand);
                }
            }
        }
    });
}

void CommandBar::updateStyleSheet() {
    // Левый отступ панели сдвигает кнопки и разделители; симметричный отступ кнопок
    // сохраняет прежнее положение иконок внутри окна.
    QString styleSheet =
        QStringLiteral(
            "#applicationCommandBar {"
            "  background: %1; border: none; padding: 3px 3px 3px 2px; spacing: 2px;"
            "}"
            "#applicationCommandBar QToolButton {"
            "  background: transparent; border: 1px solid transparent; border-radius: 0px;"
            "  padding: 3px; margin: 0;"
            "}"
            "#applicationCommandBar QToolButton[notexDelayedHover=\"true\"] {"
            "  background: %2; border-color: %1;"
            "}"
            "#applicationCommandBar QToolButton:checked {"
            "  background: %2; border-color: %1;"
            "}"
            "#applicationCommandBar::separator { background: transparent; width: 7px; height: "
            "32px; }"
            "#applicationCommandBar QToolButton#qt_toolbar_ext_button {"
            "  background: transparent;"
            "}"
            "#applicationCommandBar QToolButton#qt_toolbar_ext_button[notexDelayedHover=\"true\"] {"
            "  background: %2;"
            "}")
            .arg(appearanceColor(*qApp, AppearanceColorRole::CommandBarBackground).name(),
                 appearanceColor(*qApp, AppearanceColorRole::CommandBarHighlight).name());

    for (QToolButton* button : findChildren<QToolButton*>()) {
        const QVariant roleProperty = button->property("notexCornerRadiusRole");
        const int roleValue = roleProperty.toInt();
        if (!roleProperty.isValid() || !isValidCornerRadiusRole(roleValue) ||
            button->objectName().isEmpty()) {
            continue;
        }
        const qreal radius = cornerRadius(*qApp, static_cast<CornerRadiusRole>(roleValue));
        styleSheet +=
            QStringLiteral("#applicationCommandBar QToolButton#%1 { border-radius: %2px; }")
                .arg(button->objectName(), QString::number(radius, 'f', 1));
    }
    if (this->styleSheet() != styleSheet)
        setStyleSheet(styleSheet);
}

void CommandBar::paintEvent(QPaintEvent* event) {
    // Панель полностью оформлена NoteX. Прямое заполнение исключает повторный проход системного
    // стиля QToolBar на каждом шаге изменения ширины, а дочерние кнопки рисуются самостоятельно.
    QPainter painter(this);
    painter.fillRect(event->rect(),
                     appearanceColor(*qApp, AppearanceColorRole::CommandBarBackground));

    const qreal radius = std::min(cornerRadius(*qApp, CornerRadiusRole::CommandBar),
                                  static_cast<qreal>(std::min(height(), width() / 2)));
    if (radius <= 0.0) {
        return;
    }
    const QColor titleBarColor = parentWidget() ? parentWidget()->palette().color(QPalette::Window)
                                                : palette().color(QPalette::Window);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto paintCorner = [&](qreal left, qreal arcLeft) {
        const QRectF bounds(left, 0, radius, radius);
        if (!event->region().intersects(bounds.toAlignedRect().adjusted(-1, -1, 1, 1)))
            return;
        QPainterPath cutout;
        cutout.addRect(bounds);
        QPainterPath arc;
        arc.addEllipse(QRectF(arcLeft, 0, radius * 2, radius * 2));
        painter.fillPath(cutout.subtracted(arc), titleBarColor);
        paintCornerShadow(painter, cutout.intersected(arc), QPointF(arcLeft + radius, radius),
                          radius);
    };
    paintCorner(0, 0);
    paintCorner(width() - radius, width() - 2 * radius);
}

} // namespace notex::ui
