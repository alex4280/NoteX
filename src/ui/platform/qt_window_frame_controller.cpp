#include "ui/window_frame_controller.h"

#include "ui/title_bar.h"

#include <QApplication>
#include <QByteArray>
#include <QCursor>
#include <QEvent>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPointer>
#include <QWidget>
#include <QWindow>

namespace notex::ui {

namespace {

constexpr int kResizeBorder = 6;

class QtWindowFrameController final : public WindowFrameController {
  public:
    QtWindowFrameController(QMainWindow* window, TitleBar* titleBar)
        : WindowFrameController(window), window_(window), titleBar_(titleBar) {
        setObjectName(QStringLiteral("qtWindowFrameController"));
        window_->setWindowFlag(Qt::FramelessWindowHint, true);
        qApp->installEventFilter(this);
    }

    ~QtWindowFrameController() override { qApp->removeEventFilter(this); }

    bool handleNativeEvent(const QByteArray&, void*, qintptr*) override { return false; }

    void minimizeWindow() override { window_->showMinimized(); }

    void toggleMaximizedWindow() override {
        if (window_->isFullScreen()) {
            return;
        }
        if (window_->isMaximized()) {
            window_->showNormal();
        } else {
            window_->showMaximized();
        }
    }

    void closeWindow() override { window_->close(); }

    QRect normalWindowGeometry() const override { return window_->normalGeometry(); }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        auto* widget = qobject_cast<QWidget*>(watched);
        if (!titleBar_ || !widget || widget->window() != window_) {
            return QObject::eventFilter(watched, event);
        }

        if (watched == window_ && event->type() == QEvent::Move && moving_ &&
            QApplication::mouseButtons().testFlag(Qt::LeftButton)) {
            emit windowDragMoved(QCursor::pos());
            if (!window_->isVisible()) {
                return true;
            }
        }
        if (event->type() == QEvent::MouseMove) {
            return handleMouseMove(widget, static_cast<QMouseEvent*>(event));
        }
        if (event->type() == QEvent::MouseButtonPress) {
            moving_ = false;
            return handleMousePress(static_cast<QMouseEvent*>(event));
        }
        if (event->type() == QEvent::MouseButtonRelease) {
            dragPending_ = false;
            moving_ = false;
        } else if (event->type() == QEvent::MouseButtonDblClick) {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            if (mouseEvent->button() == Qt::LeftButton &&
                frameArea(mouseEvent->globalPosition().toPoint()) == WindowFrameArea::Caption) {
                toggleMaximizedWindow();
                mouseEvent->accept();
                return true;
            }
        } else if (event->type() == QEvent::Leave && cursorWidget_ == widget) {
            cursorWidget_->unsetCursor();
            cursorWidget_.clear();
        }

        return QObject::eventFilter(watched, event);
    }

  private:
    bool handleMouseMove(QWidget* widget, QMouseEvent* event) {
        if (window_->isFullScreen()) {
            dragPending_ = false;
            updateResizeCursor(widget, {});
            return false;
        }
        if (event->buttons() == Qt::NoButton) {
            updateResizeCursor(widget, resizeEdgesAt(event->globalPosition().toPoint()));
            return false;
        }
        if (dragPending_ && event->buttons().testFlag(Qt::LeftButton) &&
            (event->globalPosition().toPoint() - dragStartPosition_).manhattanLength() >=
                QApplication::startDragDistance()) {
            dragPending_ = false;
            if (window_->windowHandle()) {
                startWindowMove(*window_->windowHandle());
            }
            event->accept();
            return true;
        }
        return false;
    }

    bool handleMousePress(QMouseEvent* event) {
        if (window_->isFullScreen()) {
            dragPending_ = false;
            return false;
        }
        if (event->button() != Qt::LeftButton || !window_->windowHandle()) {
            return false;
        }

        const QPoint globalPosition = event->globalPosition().toPoint();
        const Qt::Edges edges = resizeEdgesAt(globalPosition);
        if (edges != Qt::Edges{}) {
            window_->windowHandle()->startSystemResize(edges);
            event->accept();
            return true;
        }
        if (frameArea(globalPosition) == WindowFrameArea::Caption) {
            dragStartPosition_ = globalPosition;
            dragPending_ = true;
        }
        return false;
    }

    [[nodiscard]] WindowFrameArea frameArea(const QPoint& globalPosition) const {
        return titleBar_->frameAreaAt(window_->mapFromGlobal(globalPosition));
    }

    [[nodiscard]] Qt::Edges resizeEdgesAt(const QPoint& globalPosition) const {
        if (window_->isMaximized() || window_->isFullScreen()) {
            return {};
        }

        const QPoint local = window_->mapFromGlobal(globalPosition);
        Qt::Edges edges;
        if (local.x() >= 0 && local.x() < kResizeBorder) {
            edges |= Qt::LeftEdge;
        } else if (local.x() <= window_->width() && local.x() > window_->width() - kResizeBorder) {
            edges |= Qt::RightEdge;
        }
        if (local.y() >= 0 && local.y() < kResizeBorder) {
            edges |= Qt::TopEdge;
        } else if (local.y() <= window_->height() &&
                   local.y() > window_->height() - kResizeBorder) {
            edges |= Qt::BottomEdge;
        }
        return edges;
    }

    void updateResizeCursor(QWidget* widget, const Qt::Edges edges) {
        Qt::CursorShape cursor = Qt::ArrowCursor;
        if (edges == (Qt::TopEdge | Qt::LeftEdge) || edges == (Qt::BottomEdge | Qt::RightEdge)) {
            cursor = Qt::SizeFDiagCursor;
        } else if (edges == (Qt::TopEdge | Qt::RightEdge) ||
                   edges == (Qt::BottomEdge | Qt::LeftEdge)) {
            cursor = Qt::SizeBDiagCursor;
        } else if (edges.testFlag(Qt::LeftEdge) || edges.testFlag(Qt::RightEdge)) {
            cursor = Qt::SizeHorCursor;
        } else if (edges.testFlag(Qt::TopEdge) || edges.testFlag(Qt::BottomEdge)) {
            cursor = Qt::SizeVerCursor;
        }

        if (cursorWidget_ && cursorWidget_ != widget) {
            cursorWidget_->unsetCursor();
        }
        if (edges == Qt::Edges{}) {
            widget->unsetCursor();
            cursorWidget_.clear();
        } else {
            widget->setCursor(cursor);
            cursorWidget_ = widget;
        }
    }

    QMainWindow* window_;
    QPointer<TitleBar> titleBar_;
    QPointer<QWidget> cursorWidget_;
    QPoint dragStartPosition_;
    bool dragPending_ = false;
};

} // namespace

bool isWindowBelowDrag(const QMainWindow& source, const QMainWindow& target,
                       const QPoint globalPosition) {
    // Если оконный менеджер показывает только перетаскиваемое окно,
    // используем порядок активации окон NoteX в координаторе.
    auto* top = QApplication::topLevelAt(globalPosition);
    return top == &source || top == &target;
}

WindowFrameController* createWindowFrameController(QMainWindow* window, TitleBar* titleBar) {
    return new QtWindowFrameController(window, titleBar);
}

} // namespace notex::ui
