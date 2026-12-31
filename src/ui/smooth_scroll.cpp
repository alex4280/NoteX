#include "ui/smooth_scroll.h"

#include "ui/animation_settings.h"
#include "ui/rounded_scroll_bar.h"
#include "ui/settings_appearance.h"

#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QCoreApplication>
#include <QDynamicPropertyChangeEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QPointingDevice>
#include <QScrollBar>
#include <QTabBar>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QWheelEvent>
#include <algorithm>
#include <utility>

namespace notex::ui {
namespace {
constexpr char kValues[] = "notexSmoothScroll";
constexpr char kController[] = "notexSmoothScrollController";
constexpr char kTabController[] = "notexSmoothTabScrollController";

QString axisKey(Qt::Orientation direction) {
    return direction == Qt::Vertical ? QStringLiteral("vertical") : QStringLiteral("horizontal");
}
QString resultKey(const char* field) {
    return QStringLiteral("Результаты поиска.") + QLatin1String(field);
}
QVariantMap values(ScrollSettings settings) {
    return {{QStringLiteral("enabled"), settings.enabled},
            {QStringLiteral("durationMs"), settings.durationMs},
            {QStringLiteral("step"), settings.step}};
}

// Один фильтр для изменений настроек. Обходит только действительно движущиеся области.
class ActiveScrolls final : public QObject {
  public:
    explicit ActiveScrolls(QObject* parent) : QObject(parent) { qApp->installEventFilter(this); }
    QList<QPointer<SmoothScrollAnimation>> animations;

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == qApp && event->type() == QEvent::DynamicPropertyChange &&
            !animations.isEmpty()) {
            const auto name = static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName();
            if (name == kValues || name == "notexAnimationsEnabled" ||
                isSettingsAppearanceProperty(name)) {
                const auto active = animations;
                for (const auto& animation : active)
                    if (animation)
                        animation->finish();
            }
        }
        return false;
    }
};
ActiveScrolls* activeScrolls(bool create = true) {
    static QPointer<ActiveScrolls> instance;
    if (!instance && create)
        instance = new ActiveScrolls(qApp);
    return instance;
}

class AreaScroll final : public QObject {
  public:
    AreaScroll(QAbstractScrollArea& area, QString profile)
        : QObject(&area), area_(area), profile_(std::move(profile)) {
        setObjectName(QString::fromLatin1(kController));
        area_.setProperty("notexScrollProfile", profile_);
        area_.installEventFilter(this);
        area_.viewport()->installEventFilter(this);
        if (area_.cornerWidget())
            area_.cornerWidget()->installEventFilter(this);
        if (auto* view = qobject_cast<QAbstractItemView*>(&area_)) {
            view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
            view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
            connect(view->model(), &QAbstractItemModel::modelAboutToBeReset, this,
                    [this] { stop(); });
            connect(view->model(), &QAbstractItemModel::rowsAboutToBeRemoved, this,
                    [this] { stop(); });
        }
        if (auto* editor = qobject_cast<QTextEdit*>(&area_))
            connect(editor, &QTextEdit::textChanged, this, [this] { stop(); });
        for (auto* bar : {area_.horizontalScrollBar(), area_.verticalScrollBar()}) {
            bar->installEventFilter(this);
            connect(bar, &QScrollBar::sliderPressed, this, [this] { stop(); });
            connect(bar, &QScrollBar::rangeChanged, this, [this, bar](int minimum, int maximum) {
                auto* movement = animationFor(bar->orientation());
                if (!movement || movement->state() != QAbstractAnimation::Running)
                    return;
                // QTextEdit уточняет высоту документа лениво, в том числе после масштаба.
                // Допустимая цель сохраняется; при сужении диапазона ограничиваем её краем.
                const qreal target = movement->endValue().toReal();
                if (target < minimum || target > maximum)
                    movement->moveBy(0, scrollSettings(profile_, bar->orientation()), bar->value(),
                                     minimum, maximum);
            });
            connect(bar, &QScrollBar::valueChanged, this, [this, bar] {
                if (!writing_)
                    if (auto* animation = animationFor(bar->orientation()))
                        animation->stop();
            });
            connect(bar, &QScrollBar::actionTriggered, this, [this, bar](int action) {
                const int delta = bar->sliderPosition() - bar->value();
                if (!pointerAction_ || bar->isSliderDown() ||
                    action == QAbstractSlider::SliderMove) {
                    stop();
                    return;
                }
                bar->setSliderPosition(bar->value());
                animation(bar->orientation())
                    ->moveBy(delta, scrollSettings(profile_, bar->orientation()), bar->value(),
                             bar->minimum(), bar->maximum());
            });
        }
        // Сохраняем имя и доступность существующей анимации результатов поиска.
        if (profile_ == QLatin1String("searchResults"))
            animation(Qt::Vertical)
                ->setObjectName(QStringLiteral("settingsResultsScrollAnimation"));
    }
    void finish() {
        for (auto* item : animations_)
            if (item)
                item->finish();
    }
    const QString& profile() const noexcept { return profile_; }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        switch (event->type()) {
        case QEvent::Wheel:
            return wheel(watched, static_cast<QWheelEvent*>(event));
        case QEvent::KeyPress:
        case QEvent::Hide:
            stop();
            break;
        case QEvent::MouseButtonPress:
            stop();
            pointerAction_ = qobject_cast<QScrollBar*>(watched) || watched == area_.cornerWidget();
            break;
        case QEvent::MouseButtonRelease:
        case QEvent::UngrabMouse:
            pointerAction_ = false;
            break;
        default:
            break;
        }
        return false;
    }

  private:
    SmoothScrollAnimation* animationFor(Qt::Orientation direction) const {
        return animations_[direction == Qt::Vertical ? 1 : 0];
    }
    SmoothScrollAnimation* animation(Qt::Orientation direction) {
        auto*& item = animations_[direction == Qt::Vertical ? 1 : 0];
        if (!item) {
            auto* bar =
                direction == Qt::Vertical ? area_.verticalScrollBar() : area_.horizontalScrollBar();
            item = new SmoothScrollAnimation(direction, this, [this, bar](int value) {
                writing_ = true;
                bar->setValue(value);
                writing_ = false;
            });
        }
        return item;
    }
    void stop() {
        pointerAction_ = false;
        for (auto* item : animations_)
            if (item)
                item->stop();
    }
    bool wheel(QObject* watched, QWheelEvent* event) {
        if (event->modifiers() & ~Qt::ShiftModifier) {
            stop();
            return false; // В частности, Ctrl+колесо масштабирует документ.
        }
        const bool pixels = !event->pixelDelta().isNull();
        const QPoint delta = pixels ? event->pixelDelta() : event->angleDelta();
        auto* source = qobject_cast<QScrollBar*>(watched);
        auto* horizontal = area_.horizontalScrollBar();
        auto* vertical = area_.verticalScrollBar();
        bool handled = false;
        const auto apply = [&](QScrollBar* bar, int component) {
            if (!component || bar->maximum() <= bar->minimum())
                return;
            auto* movement = animationFor(bar->orientation());
            const bool running = movement && movement->state() == QAbstractAnimation::Running;
            const qreal previous = running ? movement->endValue().toReal() : bar->value();
            if ((!running && ((component > 0 && previous <= bar->minimum()) ||
                              (component < 0 && previous >= bar->maximum()))))
                return; // У края колесо может получить внешняя область прокрутки.
            const auto settings = scrollSettings(profile_, bar->orientation());
            if (!movement)
                movement = animation(bar->orientation());
            movement->moveBy(pixels ? -component : -component / 120.0 * settings.step, settings,
                             bar->value(), bar->minimum(), bar->maximum(), pixels);
            handled = true;
        };
        if (source || event->modifiers().testFlag(Qt::ShiftModifier)) {
            auto* bar = source ? source : horizontal;
            apply(bar, delta.y() ? delta.y() : delta.x());
        } else {
            apply(horizontal, delta.x());
            apply(vertical, delta.y());
            if (!handled && vertical->maximum() == vertical->minimum())
                apply(horizontal, delta.y());
        }
        if (handled)
            event->accept();
        else if (area_.window()->windowType() != Qt::Popup) {
            // У края вложенной области Qt может остановить доставку на её полосе.
            // Передаём исходный ввод ближайшей внешней области ровно один раз.
            for (auto* parent = area_.parentWidget(); parent; parent = parent->parentWidget()) {
                auto* outer = qobject_cast<QAbstractScrollArea*>(parent);
                if (!outer)
                    continue;
                const auto point =
                    outer->viewport()->mapFromGlobal(event->globalPosition().toPoint());
                QWheelEvent forwarded(point, event->globalPosition(), event->pixelDelta(),
                                      event->angleDelta(), event->buttons(), event->modifiers(),
                                      event->phase(), event->inverted(), event->source(),
                                      event->pointingDevice());
                forwarded.setAccepted(false);
                QCoreApplication::sendEvent(outer->viewport(), &forwarded);
                if (forwarded.isAccepted()) {
                    event->accept();
                    return true;
                }
                break;
            }
        }
        return handled;
    }
    QAbstractScrollArea& area_;
    QString profile_;
    SmoothScrollAnimation* animations_[2]{};
    bool writing_ = false;
    bool pointerAction_ = false;
};

// QTabBar не предоставляет полосу: двигаем штатную раскладку пиксельными событиями Qt.
class TabScroll final : public QObject {
  public:
    TabScroll(QTabBar& tabs, QString profile, std::function<void(int)> scrollPixels)
        : QObject(&tabs), tabs_(tabs), profile_(std::move(profile)),
          scrollPixels_(std::move(scrollPixels)) {
        setObjectName(QString::fromLatin1(kTabController));
        tabs_.setProperty("notexScrollProfile", profile_);
        tabs_.installEventFilter(this);
        connect(&tabs_, &QTabBar::currentChanged, this, [this] { stop(); });
        for (auto* button : tabs_.findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly))
            if (button->objectName().startsWith(QLatin1String("Scroll")))
                buttons_.append(button);
        if (!scrollPixels_) {
            device_ = new QPointingDevice(
                QStringLiteral("NoteX tab scroll"), 0, QInputDevice::DeviceType::TouchPad,
                QPointingDevice::PointerType::Finger,
                QInputDevice::Capability::Position | QInputDevice::Capability::PixelScroll, 1, 0,
                QString(), QPointingDeviceUniqueId(), this);
            for (const auto& button : buttons_)
                button->installEventFilter(this);
            repeat_.setSingleShot(true);
            connect(&repeat_, &QTimer::timeout, this, [this] {
                if (held_ && held_->isEnabled()) {
                    move(held_->arrowType() == Qt::RightArrow ? -120 : 120, false);
                    repeat_.start(60);
                } else
                    releaseButton();
            });
        }
    }
    void stop() {
        if (animation_)
            animation_->stop();
        releaseButton();
    }
    bool isForwarding() const noexcept { return forwarding_; }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (forwarding_)
            return false;
        if (event->type() == QEvent::Wheel) {
            auto* wheel = static_cast<QWheelEvent*>(event);
            if (wheel->modifiers() & ~Qt::ShiftModifier) {
                stop();
                return false;
            }
            const bool pixels = !wheel->pixelDelta().isNull();
            const QPoint delta = pixels ? wheel->pixelDelta() : wheel->angleDelta();
            if (move(delta.x() ? delta.x() : delta.y(), pixels)) {
                wheel->accept();
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonPress) {
            stop();
            if (watched != &tabs_ && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
                held_ = qobject_cast<QToolButton*>(watched);
                if (held_ && held_->isEnabled()) {
                    held_->grabMouse();
                    held_->setDown(true);
                    move(held_->arrowType() == Qt::RightArrow ? -120 : 120, false);
                    repeat_.start(350);
                    return true;
                }
            }
        } else if (event->type() == QEvent::MouseButtonRelease && held_) {
            releaseButton();
            return true;
        } else if (event->type() == QEvent::Hide || event->type() == QEvent::Resize ||
                   event->type() == QEvent::KeyPress ||
                   (event->type() == QEvent::UngrabMouse && held_)) {
            stop();
        }
        return false;
    }

  private:
    void releaseButton() {
        const auto button = held_;
        held_ = nullptr;
        repeat_.stop();
        if (button) {
            button->setDown(false);
            if (QWidget::mouseGrabber() == button)
                button->releaseMouse();
        }
    }
    bool move(int delta, bool pixels) {
        if (!delta || tabs_.count() < 1)
            return false;
        int available = tabs_.width();
        for (const auto& button : buttons_)
            if (button && button->isVisible())
                available -= button->width();
        const QRect first = tabs_.tabRect(0);
        const QRect last = tabs_.tabRect(tabs_.count() - 1);
        const int maximum = qMax(0, first.united(last).width() - available);
        if (!maximum)
            return false;
        const bool rtl = tabs_.isRightToLeft();
        const int current = rtl ? first.right() + 1 - tabs_.width() : -first.left();
        if (!animation_)
            animation_ = new SmoothScrollAnimation(Qt::Horizontal, this, [this, rtl](int value) {
                const int position = tabs_.count()
                                         ? (rtl ? tabs_.tabRect(0).right() + 1 - tabs_.width()
                                                : -tabs_.tabRect(0).left())
                                         : 0;
                const int distance = (position - value) * (rtl ? -1 : 1);
                if (scrollPixels_) {
                    scrollPixels_(distance);
                } else {
                    forwarding_ = true;
                    const QPointF point = tabs_.rect().center();
                    QWheelEvent wheel(point, tabs_.mapToGlobal(point.toPoint()),
                                      QPoint(distance, 0), QPoint(distance, 0), Qt::NoButton,
                                      Qt::NoModifier, Qt::ScrollUpdate, false,
                                      Qt::MouseEventSynthesizedByApplication, device_);
                    QCoreApplication::sendEvent(&tabs_, &wheel);
                    forwarding_ = false;
                }
            });
        const auto settings = scrollSettings(profile_, Qt::Horizontal);
        animation_->moveBy(pixels ? -delta : -delta / 120.0 * settings.step, settings, current, 0,
                           maximum, pixels);
        return true;
    }
    QTabBar& tabs_;
    QString profile_;
    std::function<void(int)> scrollPixels_;
    SmoothScrollAnimation* animation_ = nullptr;
    QPointingDevice* device_ = nullptr;
    QList<QPointer<QToolButton>> buttons_;
    QPointer<QToolButton> held_;
    QTimer repeat_;
    bool forwarding_ = false;
};
} // namespace

SmoothScrollAnimation::SmoothScrollAnimation(Qt::Orientation direction, QObject* parent,
                                             std::function<void(int)> writePosition)
    : QVariantAnimation(parent), writePosition_(std::move(writePosition)) {
    setObjectName(direction == Qt::Vertical ? QStringLiteral("smoothVerticalScrollAnimation")
                                            : QStringLiteral("smoothHorizontalScrollAnimation"));
    connect(this, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        if (state() == Running)
            writePosition_(qRound(value.toReal()));
    });
    connect(this, &QVariantAnimation::stateChanged, this, [this](State next, State) {
        if (next == Running)
            activeScrolls()->animations.append(this);
        else if (auto* active = activeScrolls(false))
            active->animations.removeAll(this);
    });
}
SmoothScrollAnimation::~SmoothScrollAnimation() {
    stop();
    if (auto* active = activeScrolls(false))
        active->animations.removeAll(this);
}
void SmoothScrollAnimation::finish() {
    if (state() != Running)
        return;
    const int target = qRound(endValue().toReal());
    stop();
    writePosition_(target);
}
void SmoothScrollAnimation::moveBy(qreal distance, const ScrollSettings& settings, int position,
                                   int minimum, int maximum, bool pixelInput) {
    const bool running = state() == Running;
    const qreal current = running ? currentValue().toReal() : position;
    const qreal previousTarget = running ? endValue().toReal() : current;
    // Шаги складываются с ожидаемой позицией, включая разворот. Тачпад уже задаёт
    // готовое смещение, поэтому не получает ни накопления, ни второй анимации.
    const qreal target =
        qBound(qreal(minimum), (pixelInput ? current : previousTarget) + distance, qreal(maximum));
    if (pixelInput || !animationsEnabled(*qApp) || !settings.enabled || !settings.durationMs) {
        stop();
        writePosition_(qRound(target));
        return;
    }
    if (running && qAbs(target - previousTarget) < 0.01)
        return;
    // При перенаправлении сохраняем мгновенную скорость прежней кривой.
    qreal speed = 0;
    if (running) {
        const qreal progress = qreal(currentTime()) / duration();
        const qreal low = qMax(0.0, progress - 0.001);
        const qreal high = qMin(1.0, progress + 0.001);
        const auto curve = easingCurve();
        speed = (previousTarget - startValue().toReal()) *
                (curve.valueForProgress(high) - curve.valueForProgress(low)) /
                ((high - low) * duration());
    }
    const qreal remaining = target - current;
    // Модель результатов поиска: короткий ход длится до 200 мс, большой — до 100 мс.
    // Пользовательский максимум масштабирует оба предела. Близкую цель достигаем
    // быстрее, чтобы частые события не создавали нарастающую задержку.
    qreal milliseconds =
        settings.durationMs * std::clamp(1.0 - (qAbs(remaining) - 120.0) / 720.0, 0.5, 1.0);
    if (qAbs(speed) > 0.00001 && remaining / speed > 0)
        milliseconds = qMin(milliseconds, 2.5 * remaining / speed);
    stop();
    if (qAbs(remaining) < 0.01 || milliseconds < 10) {
        writePosition_(qRound(target));
    } else {
        const int durationMs = qMax(1, qRound(milliseconds));
        const qreal slope = std::clamp(speed * durationMs / remaining, -1000.0, 1000.0);
        QEasingCurve curve(QEasingCurve::BezierSpline);
        curve.addCubicBezierSegment(QPointF(0.42, 0.42 * slope), QPointF(0.58, 1), QPointF(1, 1));
        setEasingCurve(curve);
        setDuration(durationMs);
        setStartValue(current);
        setEndValue(target);
        start();
    }
}

ScrollSettings scrollSettings(const QString& profile, Qt::Orientation direction) {
    if (profile == QLatin1String("searchResults") && direction == Qt::Vertical)
        return {settingsAppearanceToggle(resultKey("scrollSmooth")),
                settingsAppearanceNumber(resultKey("scrollDuration")),
                settingsAppearanceNumber(resultKey("scrollStep"))};
    const auto map =
        qApp->property(kValues).toMap().value(profile).toMap().value(axisKey(direction)).toMap();
    return {map.value(QStringLiteral("enabled"), true).toBool(),
            map.value(QStringLiteral("durationMs"), 200).toInt(),
            map.value(QStringLiteral("step"), 100).toInt()};
}
void setScrollSettings(const QString& profile, Qt::Orientation direction, ScrollSettings settings) {
    settings.durationMs = std::clamp(settings.durationMs, 0, 1000);
    settings.step = std::clamp(settings.step, 10, 600);
    if (profile == QLatin1String("searchResults") && direction == Qt::Vertical) {
        setSettingsAppearanceValue(*qApp, resultKey("scrollSmooth"), settings.enabled);
        setSettingsAppearanceValue(*qApp, resultKey("scrollDuration"), settings.durationMs);
        setSettingsAppearanceValue(*qApp, resultKey("scrollStep"), settings.step);
        return;
    }
    auto all = qApp->property(kValues).toMap();
    auto axes = all.value(profile).toMap();
    const bool defaults = settings.enabled && settings.durationMs == 200 && settings.step == 100;
    if (defaults)
        axes.remove(axisKey(direction));
    else
        axes.insert(axisKey(direction), values(settings));
    if (axes.isEmpty())
        all.remove(profile);
    else
        all.insert(profile, axes);
    qApp->setProperty(kValues, all.isEmpty() ? QVariant() : all);
}
void resetScrollSettings() {
    qApp->setProperty(kValues, QVariant());
    setScrollSettings(QStringLiteral("searchResults"), Qt::Vertical, {});
}
QVariantMap scrollSettingsValues() {
    QVariantMap result;
    for (const auto& profile : scrollProfiles()) {
        // Результаты поиска уже входят в settingsAppearance и имеют единственный источник истины.
        if (profile.id == QLatin1String("searchResults"))
            continue;
        QVariantMap axes;
        for (const auto direction : {Qt::Vertical, Qt::Horizontal})
            if (profile.directions.testFlag(direction))
                axes.insert(axisKey(direction), values(scrollSettings(profile.id, direction)));
        result.insert(profile.id, axes);
    }
    return result;
}
QString scrollSectionProfile(const QString& sectionName) {
    if (sectionName.startsWith(QLatin1String("scrollProfile_")))
        return QStringLiteral("scrollSettings");
    return QStringLiteral("section.") + sectionName;
}
void installSmoothScroll(QAbstractScrollArea& area, const QString& profile) {
    installRoundedScrollBars(area);
    if (auto* old = area.findChild<QObject*>(QString::fromLatin1(kController),
                                             Qt::FindDirectChildrenOnly)) {
        if (static_cast<AreaScroll*>(old)->profile() == profile)
            return;
        delete old;
    }
    new AreaScroll(area, profile);
}
void finishSmoothScroll(QAbstractScrollArea& area) {
    if (auto* item =
            area.findChild<QObject*>(QString::fromLatin1(kController), Qt::FindDirectChildrenOnly))
        static_cast<AreaScroll*>(item)->finish();
}
void installSmoothTabScroll(QTabBar& tabs, const QString& profile,
                            std::function<void(int)> scrollPixels) {
    if (!tabs.findChild<QObject*>(QString::fromLatin1(kTabController), Qt::FindDirectChildrenOnly))
        new TabScroll(tabs, profile, std::move(scrollPixels));
}
void stopSmoothTabScroll(QTabBar& tabs) {
    if (auto* item = tabs.findChild<QObject*>(QString::fromLatin1(kTabController),
                                              Qt::FindDirectChildrenOnly))
        static_cast<TabScroll*>(item)->stop();
}
bool isSmoothTabScrollEvent(const QTabBar& tabs) {
    const auto* item =
        tabs.findChild<QObject*>(QString::fromLatin1(kTabController), Qt::FindDirectChildrenOnly);
    return item && static_cast<const TabScroll*>(item)->isForwarding();
}

} // namespace notex::ui
