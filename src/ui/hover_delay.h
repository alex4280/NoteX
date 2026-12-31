#pragma once

#include <QObject>
#include <QStyleOption>
#include <QTimer>

#include <functional>
#include <type_traits>

class QApplication;
class QPointF;
class QWidget;

namespace notex::ui {

// Одна отложенная подсветка: смена цели сразу убирает старую и ждёт заданное время.
// Таймер работает только во время ожидания; нажатия и навигация не задерживаются.
class HoverDelay final : public QObject {
  public:
    using Target = quintptr;
    HoverDelay(QWidget* owner, std::function<void(Target)> changed, bool customPainting = true);
    void setTarget(Target target);
    void setHovered(bool hovered) { setTarget(hovered ? 1 : 0); }
    // Сбрасывает подсветку элементов этого окна, включая ожидание таймера.
    static void clearForWindow(QWidget* window);
    [[nodiscard]] Target target() const noexcept { return requested_; }
    [[nodiscard]] Target activeTarget() const noexcept { return active_; }
    [[nodiscard]] bool active() const noexcept { return active_ != 0; }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    void schedulePointerReconciliation();
    void reconcilePointerPosition();

    QWidget* owner_ = nullptr;
    QTimer timer_;
    std::function<void(Target)> changed_;
    Target requested_ = 0;
    Target active_ = 0;
    bool pointerReconciliationPending_ = false;
};

void installHoverDelay(QApplication& application);
// Проверяет указатель по той же скруглённой области, которая задана свойствами
// notexPointerHighlightInset/Extent/Radius для отрисовки элемента.
[[nodiscard]] bool pointerHighlightContains(const QWidget* widget, const QPointF& position);
[[nodiscard]] bool hoverHighlightReady(const QWidget* widget);
[[nodiscard]] bool menuPointerHighlightReady(const QWidget* widget);

namespace detail {
template <typename Option, typename Draw>
bool paintWithoutHover(const QStyleOption* option, const Draw& draw) {
    if (const auto* typed = qstyleoption_cast<const Option*>(option)) {
        Option copy(*typed);
        copy.state &= ~QStyle::State_MouseOver;
        if constexpr (std::is_base_of_v<QStyleOptionComplex, Option>) {
            copy.activeSubControls = QStyle::SC_None;
        }
        draw(&copy);
        return true;
    }
    return false;
}
} // namespace detail

// Сохраняет полный тип опции Qt, чтобы задержать только наведение у стандартных контролов.
template <typename Draw>
void paintWithDelayedHover(const QStyleOption* option, const QWidget* widget, const Draw& draw) {
    if (!option || !option->state.testFlag(QStyle::State_MouseOver) ||
        hoverHighlightReady(widget)) {
        draw(option);
        return;
    }
    const bool painted = detail::paintWithoutHover<QStyleOptionButton>(option, draw) ||
                         detail::paintWithoutHover<QStyleOptionToolButton>(option, draw) ||
                         detail::paintWithoutHover<QStyleOptionSlider>(option, draw) ||
                         detail::paintWithoutHover<QStyleOptionSpinBox>(option, draw) ||
                         detail::paintWithoutHover<QStyleOptionComboBox>(option, draw) ||
                         detail::paintWithoutHover<QStyleOptionGroupBox>(option, draw) ||
                         detail::paintWithoutHover<QStyleOptionViewItem>(option, draw) ||
                         detail::paintWithoutHover<QStyleOptionHeader>(option, draw) ||
                         detail::paintWithoutHover<QStyleOptionFrame>(option, draw) ||
                         detail::paintWithoutHover<QStyleOptionFocusRect>(option, draw);
    if (!painted) {
        draw(option);
    }
}

} // namespace notex::ui
