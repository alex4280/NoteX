#include "ui/hover_delay.h"

#include "ui/animation_settings.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCursor>
#include <QEnterEvent>
#include <QHoverEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainterPath>
#include <QWidget>

#include <utility>

namespace notex::ui {

bool pointerHighlightContains(const QWidget* widget, const QPointF& position) {
    if (!widget) {
        return false;
    }

    QRectF highlightRect(widget->rect());
    const QVariant explicitRect = widget->property("notexPointerHighlightRect");
    const qreal extent = widget->property("notexPointerHighlightExtent").toReal();
    if (explicitRect.isValid()) {
        highlightRect = explicitRect.toRectF();
    } else if (extent > 0.0) {
        highlightRect.setSize(QSizeF(extent, extent));
        highlightRect.moveCenter(QRectF(widget->rect()).center());
    } else {
        const qreal inset = widget->property("notexPointerHighlightInset").toReal();
        highlightRect.adjust(inset, inset, -inset, -inset);
    }
    if (!highlightRect.contains(position)) {
        return false;
    }

    const qreal radius = widget->property("notexPointerHighlightRadius").toReal();
    if (radius <= 0.0) {
        return true;
    }
    QPainterPath highlightPath;
    highlightPath.addRoundedRect(highlightRect, radius, radius);
    return highlightPath.contains(position);
}

HoverDelay::HoverDelay(QWidget* owner, std::function<void(Target)> changed,
                       const bool customPainting)
    : QObject(owner), owner_(owner), timer_(this), changed_(std::move(changed)) {
    initializeAnimationSettings(*qApp);
    owner->setProperty("notexHoverDelayMs",
                       animationTiming(*qApp).value(QStringLiteral("hoverDelayMs")));
    owner->setProperty("notexDelayedHover", false);
    if (customPainting) {
        owner->setProperty("notexCustomHoverDelay", true);
    }
    owner->installEventFilter(this);
    if (QWidget* topLevel = owner->window(); topLevel != owner) {
        // При выходе курсора за край и системных действиях Qt не обязан посылать Leave
        // каждому ребёнку. Наблюдение за окном сбрасывает устаревшую подсветку.
        topLevel->installEventFilter(this);
    }
    timer_.setObjectName(QStringLiteral("hoverDelayTimer"));
    timer_.setSingleShot(true);
    timer_.setTimerType(Qt::PreciseTimer);
    timer_.setInterval(animationTiming(*qApp).value(QStringLiteral("hoverDelayMs")).toInt());
    connect(&timer_, &QTimer::timeout, this, [this] {
        active_ = requested_;
        parent()->setProperty("notexDelayedHover", active_ != 0);
        changed_(active_);
    });
}

void HoverDelay::setTarget(const Target target) {
    if (!target && !requested_)
        return;
    Target enabledTarget = target;
    if (const auto* owner = qobject_cast<const QWidget*>(parent()); owner && !owner->isEnabled()) {
        enabledTarget = 0;
    }
    if (requested_ == enabledTarget) {
        return;
    }
    timer_.stop();
    requested_ = enabledTarget;
    const bool wasActive = active_ != 0;
    active_ = 0;
    parent()->setProperty("notexDelayedHover", false);
    if (wasActive) {
        changed_(0);
    }
    if (enabledTarget != 0) {
        const int delay = animationsEnabled(*qApp)
                              ? animationTiming(*qApp).value(QStringLiteral("hoverDelayMs")).toInt()
                              : 0;
        owner_->setProperty("notexHoverDelayMs", delay);
        if (delay == 0) {
            active_ = requested_;
            parent()->setProperty("notexDelayedHover", true);
            changed_(active_);
        } else {
            timer_.start(delay);
        }
    }
}

void HoverDelay::clearForWindow(QWidget* window) {
    if (!window) {
        return;
    }
    for (QObject* object : window->findChildren<QObject*>()) {
        auto* delay = dynamic_cast<HoverDelay*>(object);
        if (delay && delay->owner_->window() == window) {
            delay->setTarget(0);
        }
    }
}

bool HoverDelay::eventFilter(QObject* watched, QEvent* event) {
    if (!requested_)
        return false;
    const bool ownerEvent = watched == owner_;
    const bool topLevelEvent = watched == owner_->window();
    // Всплывающее меню тоже может вызвать Leave окна, пока курсор ещё над кнопкой.
    const bool pointerLeftWindow =
        topLevelEvent && event->type() == QEvent::Leave &&
        !owner_->window()->rect().contains(owner_->window()->mapFromGlobal(QCursor::pos()));
    if ((ownerEvent && event->type() == QEvent::Hide) || pointerLeftWindow ||
        event->type() == QEvent::WindowDeactivate ||
        (ownerEvent && event->type() == QEvent::EnabledChange && !owner_->isEnabled())) {
        setTarget(0);
    }

    if (topLevelEvent && (event->type() == QEvent::Move || event->type() == QEvent::Resize ||
                          event->type() == QEvent::WindowStateChange)) {
        // После перемещения или разворачивания курсор остаётся на месте, а элементы — нет.
        // Сначала убираем старую цель, затем после новой раскладки заново проверяем указатель.
        const bool hadPointerTarget = requested_ != 0 || active_ != 0;
        setTarget(0);
        if (hadPointerTarget && owner_->isVisible() && owner_->window()->isVisible()) {
            schedulePointerReconciliation();
        }
    }
    return false;
}

void HoverDelay::schedulePointerReconciliation() {
    if (pointerReconciliationPending_) {
        return;
    }
    pointerReconciliationPending_ = true;
    QTimer::singleShot(0, this, [this] {
        pointerReconciliationPending_ = false;
        reconcilePointerPosition();
    });
}

void HoverDelay::reconcilePointerPosition() {
    QWidget* topLevel = owner_->window();
    const QPoint globalPosition = QCursor::pos();
    QWidget* pointerWidget = QApplication::widgetAt(globalPosition);
    const bool pointerBelongsToOwner =
        pointerWidget && (pointerWidget == owner_ || owner_->isAncestorOf(pointerWidget));
    const QPoint localPosition = owner_->mapFromGlobal(globalPosition);
    if (!owner_->isVisible() || !owner_->isEnabled() || !topLevel->isActiveWindow() ||
        !pointerBelongsToOwner || !pointerHighlightContains(owner_, QPointF(localPosition))) {
        setTarget(0);
        return;
    }

    // Повторно передаём только события положения без кнопок. Это позволяет составным элементам
    // (вкладкам, меню и метрикам статус-бара) определить точную цель в новой геометрии.
    const QPointF local(localPosition);
    const QPointF global(globalPosition);
    QEnterEvent enterEvent(local, local, global);
    QApplication::sendEvent(owner_, &enterEvent);
    QMouseEvent mouseMoveEvent(QEvent::MouseMove, local, global, Qt::NoButton, Qt::NoButton,
                               QApplication::keyboardModifiers());
    QApplication::sendEvent(owner_, &mouseMoveEvent);
    QHoverEvent hoverMoveEvent(QEvent::HoverMove, local, global, local);
    QApplication::sendEvent(owner_, &hoverMoveEvent);

    // Пользовательская обработка может учитывать более узкую область, поэтому это лишь
    // страховка от элемента, который не обрабатывает события перемещения самостоятельно.
    if (!pointerHighlightContains(owner_, local)) {
        setTarget(0);
    }
}

namespace {

class HoverTracker final : public QObject {
  public:
    explicit HoverTracker(QWidget* widget)
        : QObject(widget), widget_(widget),
          delay_(widget, [this](const HoverDelay::Target target) { refresh(target != 0); }, false) {
        setObjectName(QStringLiteral("notexHoverTracker"));
    }

    void request(const HoverDelay::Target target) {
        if (target != delay_.target()) {
            refresh(false);
        }
        delay_.setTarget(target);
    }

  private:
    void refresh(const bool ready) {
        widget_->setProperty("notexDelayedHover", ready);
        if (qobject_cast<QAbstractButton*>(widget_)) {
            // Таблицы стилей команд используют ту же отложенную видимость.
            widget_->style()->unpolish(widget_);
            widget_->style()->polish(widget_);
        }
        widget_->update();
    }

    QWidget* widget_;
    HoverDelay delay_;
};

class HoverEventFilter final : public QObject {
  public:
    explicit HoverEventFilter(QApplication& application) : QObject(&application) {
        setObjectName(QStringLiteral("notexHoverEventFilter"));
        application.installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        switch (event->type()) {
        case QEvent::Enter:
        case QEvent::HoverMove:
        case QEvent::MouseMove:
        case QEvent::Leave:
        case QEvent::Hide:
        case QEvent::KeyPress:
            break;
        default:
            return false;
        }
        auto* widget = qobject_cast<QWidget*>(watched);
        if (!widget || widget->property("notexCustomHoverDelay").toBool()) {
            return false;
        }
        auto* tracker = static_cast<HoverTracker*>(widget->findChild<QObject*>(
            QStringLiteral("notexHoverTracker"), Qt::FindDirectChildrenOnly));
        if (event->type() == QEvent::Leave || event->type() == QEvent::Hide ||
            event->type() == QEvent::KeyPress) {
            if (event->type() == QEvent::KeyPress) {
                widget->setProperty("notexMenuPointerSelection", false);
            }
            if (tracker) {
                tracker->request(0);
            }
            return false;
        }
        QPoint position;
        if (event->type() == QEvent::Enter) {
            position = static_cast<QEnterEvent*>(event)->position().toPoint();
        } else if (event->type() == QEvent::HoverMove) {
            position = static_cast<QHoverEvent*>(event)->position().toPoint();
        } else {
            position = static_cast<QMouseEvent*>(event)->position().toPoint();
        }
        const bool pointerInHighlight = pointerHighlightContains(widget, position);
        HoverDelay::Target target = pointerInHighlight ? 1 : 0;
        if (auto* menu = qobject_cast<QMenu*>(widget)) {
            target = reinterpret_cast<quintptr>(menu->actionAt(position));
            widget->setProperty("notexMenuPointerSelection", true);
        } else if (auto* spinBox = qobject_cast<QAbstractSpinBox*>(widget)) {
            QStyleOptionSpinBox option;
            option.initFrom(spinBox);
            option.frame = spinBox->hasFrame();
            option.buttonSymbols = spinBox->buttonSymbols();
            target = static_cast<quintptr>(widget->style()->hitTestComplexControl(
                QStyle::CC_SpinBox, &option, position, spinBox));
        } else if (auto* view = qobject_cast<QAbstractItemView*>(widget->parentWidget());
                   view && view->viewport() == widget) {
            const QModelIndex index = view->indexAt(position);
            target = index.isValid() ? (static_cast<quintptr>(index.row() + 1) << 16U) |
                                           static_cast<quintptr>(index.column() + 1)
                                     : 0;
        }
        if (!tracker && target != 0) {
            tracker = new HoverTracker(widget);
        }
        if (tracker) {
            tracker->request(target);
        }
        return false;
    }
};

} // namespace

void installHoverDelay(QApplication& application) {
    if (!application.findChild<QObject*>(QStringLiteral("notexHoverEventFilter"),
                                         Qt::FindDirectChildrenOnly)) {
        new HoverEventFilter(application);
    }
}

bool hoverHighlightReady(const QWidget* widget) {
    if (!widget || widget->property("notexCustomHoverDelay").toBool()) {
        return true;
    }
    if (const auto* view = qobject_cast<const QAbstractItemView*>(widget)) {
        widget = view->viewport();
    }
    return widget->property("notexDelayedHover").toBool();
}

bool menuPointerHighlightReady(const QWidget* widget) {
    return !widget->property("notexMenuPointerSelection").toBool() || hoverHighlightReady(widget);
}

} // namespace notex::ui
