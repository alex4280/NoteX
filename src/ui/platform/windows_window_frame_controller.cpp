#include "ui/window_frame_controller.h"

#include "ui/hover_delay.h"
#include "ui/title_bar.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QCursor>
#include <QDynamicPropertyChangeEvent>
#include <QEvent>
#include <QMainWindow>
#include <QMoveEvent>
#include <QPoint>
#include <QPointer>
#include <QResizeEvent>
#include <QScopedValueRollback>
#include <QScreen>
#include <QSize>
#include <QStatusBar>
#include <QWindow>

#include <algorithm>
#include <cmath>
#include <memory>
#include <type_traits>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <dwmapi.h>
#include <windows.h>
#include <windowsx.h>

namespace notex::ui {

namespace {

// Не объявлены в winuser.h: тема Windows отдельно рисует системный заголовок и рамку.
constexpr UINT kNcUahDrawCaption = 0x00AE;
constexpr UINT kNcUahDrawFrame = 0x00AF;

class WindowsWindowFrameController final : public WindowFrameController {
  public:
    WindowsWindowFrameController(QMainWindow* window, TitleBar* titleBar)
        : WindowFrameController(window), window_(window), titleBar_(titleBar) {
        setObjectName(QStringLiteral("windowsWindowFrameController"));
        window_->installEventFilter(this);
        if (QStatusBar* statusBar = window_->statusBar()) {
            const bool statusBarHidden = statusBar->isHidden();
            statusBar->show();
            layoutMinimumWithStatusBar_ = window_->minimumSizeHint();
            statusBar->hide();
            layoutMinimumWithoutStatusBar_ = window_->minimumSizeHint();
            if (!statusBarHidden) {
                statusBar->show();
            }
        } else {
            layoutMinimumWithStatusBar_ = window_->minimumSizeHint();
            layoutMinimumWithoutStatusBar_ = layoutMinimumWithStatusBar_;
        }
    }

    bool handleNativeEvent(const QByteArray& eventType, void* message, qintptr* result) override {
        if (eventType != QByteArrayLiteral("windows_generic_MSG") || !message || !result) {
            return false;
        }

        auto* nativeMessage = static_cast<MSG*>(message);
        switch (nativeMessage->message) {
        case WM_NCPAINT:
        case kNcUahDrawFrame:
            if (window_->property(kChangingWindowPresentationProperty).toBool() &&
                IsIconic(nativeMessage->hwnd) == FALSE) {
                // Временный стиль Qt не должен рисовать цветную системную оболочку.
                *result = 0;
                return true;
            }
            break;
        case kNcUahDrawCaption:
            if (IsIconic(nativeMessage->hwnd) == FALSE) {
                *result = 0;
                return true;
            }
            break;
        case WM_STYLECHANGING:
            if (window_->property(kChangingWindowPresentationProperty).toBool()) {
                // F12 может создать новый HWND до его первого показа.
                updatePresentationRegion(nativeMessage->hwnd);
                updateSystemFrameRendering(nativeMessage->hwnd);
            }
            if (static_cast<LONG>(nativeMessage->wParam) == GWL_STYLE &&
                window_->property(kRestoringNormalWindowGeometryProperty).toBool()) {
                // Qt возвращает стиль, сохранённый до F11, вместе с WS_VISIBLE/WS_MAXIMIZE.
                // Промежуточная обычная геометрия должна остаться скрытой и не развёрнутой.
                auto* changing = reinterpret_cast<STYLESTRUCT*>(nativeMessage->lParam);
                if (changing) {
                    changing->styleNew &= ~(DWORD(WS_VISIBLE) | DWORD(WS_MAXIMIZE));
                }
                *result = 0;
                return true;
            }
            break;
        case WM_NCACTIVATE:
            if (IsIconic(nativeMessage->hwnd) == FALSE) {
                if (window_->property(kChangingWindowPresentationProperty).toBool()) {
                    *result = TRUE;
                    return true;
                }
                // Системное состояние активной рамки нужно DWM для границы и тени.
                // -1 запрещает DefWindowProc перерисовывать заголовок.
                *result =
                    DefWindowProcW(nativeMessage->hwnd, WM_NCACTIVATE, nativeMessage->wParam, -1);
                return true;
            }
            break;
        case WM_SYSCOMMAND:
            if (window_->isFullScreen()) {
                const WPARAM command = nativeMessage->wParam & 0xfff0;
                if (command == SC_MOVE || command == SC_SIZE || command == SC_MAXIMIZE ||
                    (command == SC_RESTORE && IsIconic(nativeMessage->hwnd) == FALSE)) {
                    *result = 0;
                    return true;
                }
            }
            break;
        case WM_ACTIVATE:
            if (LOWORD(nativeMessage->wParam) == WA_INACTIVE) {
                if (titleBar_) {
                    titleBar_->setNativeHoveredArea(WindowFrameArea::Client);
                }
                cancelSystemButtonPress();
            } else if (!systemShadowInitialized_) {
                updateSystemShadow();
            }
            break;
        case WM_SHOWWINDOW:
            if (nativeMessage->wParam != FALSE && !systemShadowInitialized_) {
                updateSystemShadow();
            }
            break;
        case WM_DWMCOMPOSITIONCHANGED:
            updateSystemShadow();
            break;
        case WM_ENTERSIZEMOVE:
            interactiveResizeActive_ = true;
            emit interactiveResizeChanged(true);
            break;
        case WM_MOVING:
            if (interactiveResizeActive_ && (GetKeyState(VK_LBUTTON) & 0x8000)) {
                emit windowDragMoved(QCursor::pos());
                if (!window_->isVisible() && GetCapture() == nativeMessage->hwnd) {
                    ReleaseCapture();
                }
            }
            break;
        case WM_EXITSIZEMOVE:
            interactiveResizeActive_ = false;
            moving_ = false;
            emit interactiveResizeChanged(false);
            break;
        case WM_WINDOWPOSCHANGED:
            updatePresentationRegion(nativeMessage->hwnd);
            return synchronizeWindowGeometry(nativeMessage, result);
        case WM_NCCALCSIZE:
            return handleNonClientSize(nativeMessage, result);
        case WM_GETMINMAXINFO:
            return handleMinimumMaximumInfo(nativeMessage, result);
        case WM_NCHITTEST:
            *result = hitTest(nativeMessage);
            return true;
        case WM_NCMOUSEMOVE:
            if (titleBar_) {
                titleBar_->setNativeHoveredArea(areaFromNativeHit(nativeMessage->wParam));
            }
            trackNonClientMouseLeave(nativeMessage->hwnd);
            if (nativeMessage->wParam == HTMINBUTTON || nativeMessage->wParam == HTCLOSE) {
                // DefWindowProc показывает собственную подсказку поверх QToolTip.
                // Для этих двух кнопок наведение оформляет NoteX; HTMAXBUTTON по-прежнему
                // передаётся Windows, чтобы сохранить меню размещения окна (Snap Layouts).
                *result = 0;
                return true;
            }
            break;
        case WM_NCMOUSEHOVER:
            // Windows запускает свою подсказку также после неподвижного наведения.
            // WM_NCMOUSEMOVE недостаточно: центр нативной кнопки получает это событие позже.
            if (nativeMessage->wParam == HTMINBUTTON || nativeMessage->wParam == HTCLOSE) {
                *result = 0;
                return true;
            }
            break;
        case WM_NCMOUSELEAVE:
            if (titleBar_) {
                titleBar_->setNativeHoveredArea(WindowFrameArea::Client);
            }
            clearHoverIfPointerOutside();
            break;
        case WM_NCLBUTTONDOWN:
            emit interfacePointerPressed();
            return beginSystemButtonPress(nativeMessage, result);
        case WM_MOUSEMOVE:
            trackClientMouseLeave(nativeMessage->hwnd);
            // Для клиентских кнопок сохраняем общую подсветку и QToolTip без системного hit-кода.
            if (titleBar_ && pressedArea_ == WindowFrameArea::Client) {
                const POINT clientPoint{GET_X_LPARAM(nativeMessage->lParam),
                                        GET_Y_LPARAM(nativeMessage->lParam)};
                titleBar_->setNativeHoveredArea(areaAtClientPoint(clientPoint));
            }
            return updateSystemButtonPress(nativeMessage, result);
        case WM_MOUSELEAVE:
            clearHoverIfPointerOutside();
            break;
        case WM_LBUTTONUP:
            return finishSystemButtonPress(nativeMessage, result);
        case WM_CAPTURECHANGED:
            cancelSystemButtonPress();
            break;
        case WM_DESTROY:
            if (titleBar_) {
                titleBar_->setNativeHoveredArea(WindowFrameArea::Client);
            }
            cancelSystemButtonPress();
            break;
        default:
            break;
        }
        return false;
    }

    void minimizeWindow() override { sendSystemCommand(SC_MINIMIZE); }

    void toggleMaximizedWindow() override {
        if (window_->isFullScreen()) {
            return;
        }
        sendSystemCommand(IsZoomed(nativeHandle()) != FALSE ? SC_RESTORE : SC_MAXIMIZE);
    }

    void closeWindow() override { sendSystemCommand(SC_CLOSE); }

    QRect normalWindowGeometry() const override {
        if (!window_->isMaximized()) {
            return window_->normalGeometry();
        }
        const HWND handle = nativeHandle();
        WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
        MONITORINFO monitor{sizeof(MONITORINFO)};
        const QScreen* screen = window_->screen();
        if (!screen || GetWindowPlacement(handle, &placement) == FALSE ||
            GetMonitorInfoW(MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST), &monitor) ==
                FALSE) {
            return window_->normalGeometry();
        }
        RECT bounds = placement.rcNormalPosition;
        // WINDOWPLACEMENT использует рабочую область; Qt — экранные координаты.
        if ((GetWindowLongPtrW(handle, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) == 0) {
            OffsetRect(&bounds, monitor.rcWork.left - monitor.rcMonitor.left,
                       monitor.rcWork.top - monitor.rcMonitor.top);
        }
        const QSize inset = invisibleFrameInset(handle);
        // У обычной Qt-панели нет верхнего отступа. Поля максимизированной рамки
        // здесь применять нельзя: Qt normalGeometry() иначе теряет верхнюю часть окна.
        const qreal dpr = window_->devicePixelRatioF();
        const QPoint origin = screen->geometry().topLeft();
        return QRect(
            origin + QPoint(qRound((bounds.left + inset.width() - monitor.rcMonitor.left) / dpr),
                            qRound((bounds.top - monitor.rcMonitor.top) / dpr)),
            QSize(qRound((bounds.right - bounds.left - 2 * inset.width()) / dpr),
                  qRound((bounds.bottom - bounds.top - inset.height()) / dpr)));
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == window_ && event->type() == QEvent::WinIdChange) {
            // При F12 Qt может заменить HWND; параметры DWM относятся к одному HWND.
            systemShadowInitialized_ = false;
            presentationRegionApplied_ = false;
        } else if (watched == window_ && event->type() == QEvent::DynamicPropertyChange &&
                   static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() ==
                       kChangingWindowPresentationProperty &&
                   window_->internalWinId() != 0) {
            if (window_->property(kChangingWindowPresentationProperty).toBool()) {
                updatePresentationRegion(nativeHandle());
            }
            updateSystemShadow();
            // Удаление контура должно попасть в композицию до смены геометрии Qt.
            DwmFlush();
        }
        return QObject::eventFilter(watched, event);
    }

  private:
    [[nodiscard]] HWND nativeHandle() const { return reinterpret_cast<HWND>(window_->winId()); }

    void clearHoverIfPointerOutside() const {
        if (!window_->rect().contains(window_->mapFromGlobal(QCursor::pos()))) {
            // При выходе через нативную рамку Qt может не послать Leave дочерним виджетам.
            if (titleBar_) {
                titleBar_->setNativeHoveredArea(WindowFrameArea::Client);
            }
            HoverDelay::clearForWindow(window_);
        }
    }

    void updateSystemFrameRendering(HWND handle) const {
        const BOOL disableTransitions =
            window_->property(kChangingWindowPresentationProperty).toBool() ? TRUE : FALSE;
        // DWM рисует оболочку независимо от WM_NCPAINT. Отключаем её только на переход,
        // затем возвращаем обычное поведение стиля окна, включая системную тень.
        const DWMNCRENDERINGPOLICY policy =
            disableTransitions ? DWMNCRP_DISABLED : DWMNCRP_USEWINDOWSTYLE;
        DwmSetWindowAttribute(handle, DWMWA_TRANSITIONS_FORCEDISABLED, &disableTransitions,
                              sizeof(disableTransitions));
        DwmSetWindowAttribute(handle, DWMWA_NCRENDERING_POLICY, &policy, sizeof(policy));
    }

    void updatePresentationRegion(HWND handle) {
        if (updatingPresentationRegion_) {
            return;
        }
        QScopedValueRollback<bool> guard(updatingPresentationRegion_, true);
        if (!window_->property(kChangingWindowPresentationProperty).toBool()) {
            if (presentationRegionApplied_ && SetWindowRgn(handle, nullptr, TRUE) != 0) {
                presentationRegionApplied_ = false;
            }
            return;
        }
        // Без DWM невидимые поля WS_THICKFRAME становятся классической цветной рамкой.
        // На время перехода видимой остаётся только клиентская область; WM_WINDOWPOSCHANGED
        // обновляет её после каждого размера. Обычная рамка и тень возвращаются в конце.
        RECT client{};
        RECT frame{};
        POINT origin{};
        if (!GetClientRect(handle, &client) || !GetWindowRect(handle, &frame) ||
            !ClientToScreen(handle, &origin)) {
            return;
        }
        OffsetRect(&client, origin.x - frame.left, origin.y - frame.top);
        using Region = std::unique_ptr<std::remove_pointer_t<HRGN>, decltype(&DeleteObject)>;
        Region region(CreateRectRgnIndirect(&client), &DeleteObject);
        if (region && SetWindowRgn(handle, region.get(), TRUE) != 0) {
            region.release(); // После SetWindowRgn областью владеет Windows.
            presentationRegionApplied_ = true;
        }
    }

    void updateSystemShadow() {
        const HWND handle = nativeHandle();
        updateSystemFrameRendering(handle);
        const MARGINS frameMargins{0, 0, 0, 0};
        const HRESULT frameResult = DwmExtendFrameIntoClientArea(handle, &frameMargins);
        if (SUCCEEDED(frameResult)) {
            SetWindowPos(handle, nullptr, 0, 0, 0, 0,
                         SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE |
                             SWP_NOZORDER);
        }
        // Временную область снимаем также при ошибке обновления рамки DWM.
        updatePresentationRegion(handle);
        systemShadowInitialized_ = SUCCEEDED(frameResult);
        window_->setProperty("notexSystemShadowEnabled", systemShadowInitialized_);
    }

    bool synchronizeWindowGeometry(const MSG* message, qintptr* result) {
        if (synchronizingWindowGeometry_) {
            return false;
        }
        if (!interactiveResizeActive_) {
            // Windows может изменить размер и вне цикла перетаскивания. Если оставить
            // событие Qt в очереди, DWM успеет показать окно со старым размером буфера.
            // Создание окна, смена рамки и переходы между режимами остаются за Qt.
            const auto* position = reinterpret_cast<const WINDOWPOS*>(message->lParam);
            constexpr UINT skip =
                SWP_NOSIZE | SWP_NOREDRAW | SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_HIDEWINDOW;
            if (!position || (position->flags & skip) || !window_->isVisible() ||
                window_->isMinimized() || window_->isMaximized() || window_->isFullScreen() ||
                IsIconic(message->hwnd) || IsZoomed(message->hwnd) ||
                window_->property(kChangingWindowPresentationProperty).toBool()) {
                return false;
            }
        }

        QScopedValueRollback<bool> guard(synchronizingWindowGeometry_, true);
        // DefWindowProc синхронно передаёт Qt новую нативную геометрию. Прямые события в QWindow
        // затем обновляют QWidget-раскладку и backing store до показа очередного размера окна.
        const LRESULT defaultResult =
            DefWindowProcW(message->hwnd, message->message, message->wParam, message->lParam);

        if (QWindow* windowHandle = window_->windowHandle()) {
            const QPoint oldPosition = window_->geometry().topLeft();
            const QPoint newPosition = windowHandle->position();
            if (newPosition != oldPosition) {
                QMoveEvent moveEvent(newPosition, oldPosition);
                QCoreApplication::sendEvent(windowHandle, &moveEvent);
            }

            const QSize oldSize = window_->size();
            const QSize newSize = windowHandle->size();
            if (newSize != oldSize) {
                QResizeEvent resizeEvent(newSize, oldSize);
                QCoreApplication::sendEvent(windowHandle, &resizeEvent);
            }
        }

        *result = static_cast<qintptr>(defaultResult);
        return true;
    }

    bool handleNonClientSize(const MSG* message, qintptr* result) const {
        RECT* clientRect = nullptr;
        if (message->wParam != FALSE) {
            auto* parameters = reinterpret_cast<NCCALCSIZE_PARAMS*>(message->lParam);
            clientRect = &parameters->rgrc[0];
        } else {
            clientRect = reinterpret_cast<RECT*>(message->lParam);
        }

        if (!clientRect) {
            *result = 0;
            return true;
        }

        if (window_->isFullScreen()) {
            *result = 0;
            return true;
        }
        if (IsZoomed(message->hwnd) != FALSE) {
            MONITORINFO monitorInfo{sizeof(MONITORINFO)};
            const HMONITOR monitor = MonitorFromWindow(message->hwnd, MONITOR_DEFAULTTONEAREST);
            if (GetMonitorInfoW(monitor, &monitorInfo) != FALSE) {
                *clientRect = monitorInfo.rcWork;
            }
        } else {
            // Слева, справа и снизу системная невидимая рамка остаётся за пределами содержимого.
            // Сверху содержимое доходит до края, но системная зона захвата остаётся широкой.
            const QSize inset = invisibleFrameInset(message->hwnd);
            clientRect->left += inset.width();
            clientRect->right -= inset.width();
            clientRect->bottom -= inset.height();
        }

        *result = 0;
        return true;
    }

    bool handleMinimumMaximumInfo(const MSG* message, qintptr* result) const {
        auto* limits = reinterpret_cast<MINMAXINFO*>(message->lParam);
        MONITORINFO monitorInfo{sizeof(MONITORINFO)};
        const HMONITOR monitor = MonitorFromWindow(message->hwnd, MONITOR_DEFAULTTONEAREST);
        if (!limits || GetMonitorInfoW(monitor, &monitorInfo) == FALSE) {
            return false;
        }

        const RECT& monitorRect = monitorInfo.rcMonitor;
        const RECT& workRect = window_->isFullScreen() ? monitorInfo.rcMonitor : monitorInfo.rcWork;
        limits->ptMaxPosition.x = workRect.left - monitorRect.left;
        limits->ptMaxPosition.y = workRect.top - monitorRect.top;
        limits->ptMaxSize.x = workRect.right - workRect.left;
        limits->ptMaxSize.y = workRect.bottom - workRect.top;

        // Полный minimumSizeHint() может зависеть от раскладки большого документа, поэтому
        // два базовых минимума сохраняются до его загрузки. Текущая панель заголовка лёгкая и
        // продолжает учитываться динамически.
        const QStatusBar* statusBar = window_->statusBar();
        const QSize& layoutMinimum = statusBar && !statusBar->isHidden()
                                         ? layoutMinimumWithStatusBar_
                                         : layoutMinimumWithoutStatusBar_;
        QSize minimumSize = window_->minimumSize().expandedTo(layoutMinimum);
        if (titleBar_) {
            minimumSize.setWidth(
                std::max(minimumSize.width(), titleBar_->minimumSizeHint().width()));
        }
        const qreal scale = window_->devicePixelRatioF();
        const QSize inset = window_->isFullScreen() ? QSize() : invisibleFrameInset(message->hwnd);
        const LONG minimumWidth =
            static_cast<LONG>(std::ceil(static_cast<qreal>(minimumSize.width()) * scale)) +
            2 * inset.width();
        const LONG minimumHeight =
            static_cast<LONG>(std::ceil(static_cast<qreal>(minimumSize.height()) * scale)) +
            inset.height();
        limits->ptMinTrackSize.x = std::max(limits->ptMinTrackSize.x, minimumWidth);
        limits->ptMinTrackSize.y = std::max(limits->ptMinTrackSize.y, minimumHeight);
        *result = 0;
        return true;
    }

    [[nodiscard]] LRESULT hitTest(const MSG* message) const {
        if (window_->isFullScreen()) {
            return HTCLIENT;
        }
        const POINT screenPoint{GET_X_LPARAM(message->lParam), GET_Y_LPARAM(message->lParam)};
        if (IsZoomed(message->hwnd) == FALSE && !window_->isFullScreen()) {
            if (const LRESULT resizeArea = resizeHitTest(message->hwnd, screenPoint);
                resizeArea != HTCLIENT) {
                return resizeArea;
            }
        }

        POINT clientPoint = screenPoint;
        if (ScreenToClient(message->hwnd, &clientPoint) == FALSE) {
            return HTCLIENT;
        }
        return nativeHitFromArea(areaAtClientPoint(clientPoint));
    }

    [[nodiscard]] WindowFrameArea areaAtClientPoint(const POINT& clientPoint) const {
        if (!titleBar_) {
            return WindowFrameArea::Client;
        }
        const qreal scale = window_->devicePixelRatioF();
        const QPoint windowPosition(qRound(static_cast<qreal>(clientPoint.x) / scale),
                                    qRound(static_cast<qreal>(clientPoint.y) / scale));
        return titleBar_->frameAreaAt(windowPosition);
    }

    [[nodiscard]] static QSize resizeBorder(HWND handle) {
        const UINT dpi = GetDpiForWindow(handle);
        return QSize(GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) +
                         GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi),
                     GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) +
                         GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi));
    }

    [[nodiscard]] static QSize invisibleFrameInset(HWND handle) {
        // Полный системный отступ совпадает с геометрией клиентской области Qt.
        // DWM оставляет однопиксельный видимый контур снаружи содержимого.
        return resizeBorder(handle);
    }

    [[nodiscard]] static LRESULT resizeHitTest(HWND handle, const POINT& point) {
        RECT windowRect{};
        if (GetWindowRect(handle, &windowRect) == FALSE) {
            return HTCLIENT;
        }

        const QSize border = resizeBorder(handle);
        const bool left = point.x >= windowRect.left && point.x < windowRect.left + border.width();
        const bool right =
            point.x < windowRect.right && point.x >= windowRect.right - border.width();
        const bool top = point.y >= windowRect.top && point.y < windowRect.top + border.height();
        const bool topCorner =
            point.y >= windowRect.top && point.y < windowRect.top + border.height();
        const bool bottom =
            point.y < windowRect.bottom && point.y >= windowRect.bottom - border.height();

        if (topCorner && left) {
            return HTTOPLEFT;
        }
        if (topCorner && right) {
            return HTTOPRIGHT;
        }
        if (bottom && left) {
            return HTBOTTOMLEFT;
        }
        if (bottom && right) {
            return HTBOTTOMRIGHT;
        }
        if (left) {
            return HTLEFT;
        }
        if (right) {
            return HTRIGHT;
        }
        if (top) {
            return HTTOP;
        }
        if (bottom) {
            return HTBOTTOM;
        }
        return HTCLIENT;
    }

    [[nodiscard]] static LRESULT nativeHitFromArea(const WindowFrameArea area) {
        switch (area) {
        case WindowFrameArea::Caption:
            return HTCAPTION;
        case WindowFrameArea::MinimizeButton:
        case WindowFrameArea::CloseButton:
            // Кнопки NoteX получают обычные события Qt и вызывают прежние SC_MINIMIZE/SC_CLOSE.
            // Системные hit-коды позволяют Windows запускать вторую подсказку вне нашего UI.
            return HTCLIENT;
        case WindowFrameArea::MaximizeButton:
            return HTMAXBUTTON;
        case WindowFrameArea::Client:
            return HTCLIENT;
        }
        return HTCLIENT;
    }

    [[nodiscard]] static WindowFrameArea areaFromNativeHit(const WPARAM nativeHit) {
        switch (nativeHit) {
        case HTMINBUTTON:
            return WindowFrameArea::MinimizeButton;
        case HTMAXBUTTON:
            return WindowFrameArea::MaximizeButton;
        case HTCLOSE:
            return WindowFrameArea::CloseButton;
        default:
            return WindowFrameArea::Client;
        }
    }

    static void trackClientMouseLeave(HWND handle) {
        TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT), TME_LEAVE, handle, HOVER_DEFAULT};
        TrackMouseEvent(&tracking);
    }

    static void trackNonClientMouseLeave(HWND handle) {
        TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT), TME_LEAVE | TME_NONCLIENT, handle,
                                 HOVER_DEFAULT};
        TrackMouseEvent(&tracking);
    }

    bool beginSystemButtonPress(const MSG* message, qintptr* result) {
        const WindowFrameArea area = areaFromNativeHit(message->wParam);
        if (!isSystemButton(area)) {
            return false;
        }

        pressedArea_ = area;
        if (titleBar_) {
            titleBar_->setNativeHoveredArea(area);
            titleBar_->setNativePressedArea(area);
        }
        SetCapture(message->hwnd);
        *result = 0;
        return true;
    }

    bool updateSystemButtonPress(const MSG* message, qintptr* result) {
        if (!isSystemButton(pressedArea_)) {
            return false;
        }

        const POINT clientPoint{GET_X_LPARAM(message->lParam), GET_Y_LPARAM(message->lParam)};
        const WindowFrameArea area = areaAtClientPoint(clientPoint);
        if (titleBar_) {
            titleBar_->setNativeHoveredArea(area == pressedArea_ ? pressedArea_
                                                                 : WindowFrameArea::Client);
            titleBar_->setNativePressedArea(area == pressedArea_ ? pressedArea_
                                                                 : WindowFrameArea::Client);
        }
        *result = 0;
        return true;
    }

    bool finishSystemButtonPress(const MSG* message, qintptr* result) {
        if (!isSystemButton(pressedArea_)) {
            return false;
        }

        const WindowFrameArea pressedArea = pressedArea_;
        const POINT clientPoint{GET_X_LPARAM(message->lParam), GET_Y_LPARAM(message->lParam)};
        const bool activate = areaAtClientPoint(clientPoint) == pressedArea;
        ReleaseCapture();
        cancelSystemButtonPress();
        if (activate) {
            PostMessageW(message->hwnd, WM_SYSCOMMAND,
                         systemCommandForArea(message->hwnd, pressedArea), 0);
        }
        *result = 0;
        return true;
    }

    void cancelSystemButtonPress() {
        pressedArea_ = WindowFrameArea::Client;
        if (titleBar_) {
            titleBar_->setNativeHoveredArea(WindowFrameArea::Client);
            titleBar_->setNativePressedArea(WindowFrameArea::Client);
        }
    }

    [[nodiscard]] static bool isSystemButton(const WindowFrameArea area) {
        return area == WindowFrameArea::MinimizeButton || area == WindowFrameArea::MaximizeButton ||
               area == WindowFrameArea::CloseButton;
    }

    [[nodiscard]] static WPARAM systemCommandForArea(HWND handle, const WindowFrameArea area) {
        switch (area) {
        case WindowFrameArea::MinimizeButton:
            return SC_MINIMIZE;
        case WindowFrameArea::MaximizeButton:
            return IsZoomed(handle) != FALSE ? SC_RESTORE : SC_MAXIMIZE;
        case WindowFrameArea::CloseButton:
            return SC_CLOSE;
        case WindowFrameArea::Client:
        case WindowFrameArea::Caption:
            return 0;
        }
        return 0;
    }

    void sendSystemCommand(const WPARAM command) const {
        SendMessageW(nativeHandle(), WM_SYSCOMMAND, command, 0);
    }

    QMainWindow* window_;
    QPointer<TitleBar> titleBar_;
    QSize layoutMinimumWithStatusBar_;
    QSize layoutMinimumWithoutStatusBar_;
    WindowFrameArea pressedArea_ = WindowFrameArea::Client;
    bool systemShadowInitialized_ = false;
    bool updatingPresentationRegion_ = false;
    bool presentationRegionApplied_ = false;
    bool interactiveResizeActive_ = false;
    bool synchronizingWindowGeometry_ = false;
};

} // namespace

bool isWindowBelowDrag(const QMainWindow& source, const QMainWindow& target,
                       const QPoint globalPosition) {
    const auto dragged = reinterpret_cast<HWND>(source.effectiveWinId());
    const auto destination = reinterpret_cast<HWND>(target.effectiveWinId());
    const QPoint local = target.mapFromGlobal(globalPosition) * target.devicePixelRatioF();
    POINT point{local.x(), local.y()};
    if (!ClientToScreen(destination, &point)) {
        return false;
    }
    // Учитываем и другие приложения, перекрывающие заголовок NoteX.
    for (HWND hwnd = GetTopWindow(nullptr); hwnd; hwnd = GetWindow(hwnd, GW_HWNDNEXT)) {
        if (hwnd == dragged || !IsWindowVisible(hwnd) || IsIconic(hwnd)) {
            continue;
        }
        RECT bounds{};
        if (!GetWindowRect(hwnd, &bounds) || !PtInRect(&bounds, point)) {
            continue;
        }
        DWORD cloaked = 0;
        DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
        if (!cloaked) {
            return hwnd == destination;
        }
    }
    return false;
}

WindowFrameController* createWindowFrameController(QMainWindow* window, TitleBar* titleBar) {
    return new WindowsWindowFrameController(window, titleBar);
}

} // namespace notex::ui
