#pragma once

#include <QObject>
#include <QRect>
#include <QWindow>
#include <QtGlobal>

class QByteArray;
class QMainWindow;

namespace notex::ui {

class TitleBar;

// Скрытый этап восстановления; сохранённый нативный стиль не должен показывать окно.
inline constexpr char kRestoringNormalWindowGeometryProperty[] =
    "notexRestoringNormalWindowGeometry";

// Только синхронный переход F11/F12; обычная системная рамка рисуется вне этого этапа.
inline constexpr char kChangingWindowPresentationProperty[] = "notexChangingWindowPresentation";

// Семантические зоны Qt-панели, которые платформенный слой переводит в системные роли.
enum class WindowFrameArea {
    Client,
    Caption,
    MinimizeButton,
    MaximizeButton,
    CloseButton,
};

// Небольшой платформенный контракт управления окном; внешний вид остаётся в Qt.
class WindowFrameController : public QObject {
    Q_OBJECT

  public:
    explicit WindowFrameController(QObject* parent) : QObject(parent) {}
    ~WindowFrameController() override = default;

    virtual bool handleNativeEvent(const QByteArray& eventType, void* message, qintptr* result) = 0;
    virtual void minimizeWindow() = 0;
    virtual void toggleMaximizedWindow() = 0;
    virtual void closeWindow() = 0;
    // Клиентская геометрия обычного окна, независимо от текущих полей развёрнутой рамки.
    [[nodiscard]] virtual QRect normalWindowGeometry() const = 0;
    // Часть клиентской области, отданная видимой рамке справа от содержимого.
    [[nodiscard]] virtual int rightFrameInset() const noexcept { return 0; }
    void startWindowMove(QWindow& handle) { moving_ = handle.startSystemMove(); }

  signals:
    // Платформенный слой сообщает о нажатии в нативной части оболочки окна, где Qt-события
    // мыши до MainWindow не доходят.
    void interfacePointerPressed();
    void interactiveResizeChanged(bool active);
    void windowDragMoved(QPoint globalPosition);

  protected:
    bool moving_ = false;
};

// При проверке видимости пропускаем само перетаскиваемое окно.
[[nodiscard]] bool isWindowBelowDrag(const QMainWindow& source, const QMainWindow& target,
                                     QPoint globalPosition);

// CMake подключает ровно одну платформенную реализацию этой функции.
[[nodiscard]] WindowFrameController* createWindowFrameController(QMainWindow* window,
                                                                 TitleBar* titleBar);

} // namespace notex::ui
