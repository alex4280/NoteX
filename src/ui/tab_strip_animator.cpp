#include "ui/tab_strip_animator.h"

#include "ui/animation_settings.h"
#include "ui/document_tab_bar.h"
#include "ui/title_bar_metrics.h"

#include <QApplication>
#include <QLayout>
#include <QLinearGradient>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QRegion>
#include <QVariantAnimation>
#include <QVector>

#include <algorithm>
#include <utility>

namespace notex::ui {

namespace {

constexpr qreal kInitialRemovalProgress = 0.04;
// Три максимальные ширины по 220 px покрывают также автоматический сдвиг Qt у края полосы.
// Поэтому входящие в видимую область вкладки уже есть в обоих снимках без обхода всей модели.
constexpr int kTabTransitionOverscanWidth = 660;

enum class TransitionKind {
    Insertion,
    Removal,
};

struct SurvivorMotionCounts {
    int left = 0;
    int rightToLeft = 0;
    int leftToRight = 0;
};

struct TabVisual {
    int index = -1;
    quintptr id = 0;
    QRectF rect;
    qreal opacity = 1.0;
    qreal separatorOpacity = 0.0;
    QPainterPath shadowExclusion{};
};

struct StripSnapshot {
    bool valid = false;
    bool interrupted = false;
    QVector<TabVisual> tabs;
    QRectF plusRect;
    QPixmap stripPixmap;
    QPainterPath shadowExclusion;
    QRect viewportRect;
    QRect scrollRect;
    QRect scrollButtonsRect;
    QRect leftEdgeGuardRect;
    QRect coverRect;
    int separatorWidth = 0;
    int edgeFadeInset = 0;
    bool leftEdgeFadeVisible = false;
    bool rightEdgeFadeVisible = false;
};

[[nodiscard]] qreal smoothProgress(const qreal progress) {
    const qreal bounded = std::clamp(progress, 0.0, 1.0);
    return bounded * bounded * (3.0 - 2.0 * bounded);
}

[[nodiscard]] QRectF interpolatedRect(const QRectF& start, const QRectF& finish,
                                      const qreal progress) {
    const auto interpolate = [progress](const qreal from, const qreal to) {
        return from + (to - from) * progress;
    };
    return {interpolate(start.x(), finish.x()), interpolate(start.y(), finish.y()),
            interpolate(start.width(), finish.width()),
            interpolate(start.height(), finish.height())};
}

[[nodiscard]] QRect physicalRect(const QRectF& rect, const qreal scale) {
    const int left = qRound(rect.left() * scale);
    const int top = qRound(rect.top() * scale);
    return {left, top, qRound((rect.left() + rect.width()) * scale) - left,
            qRound((rect.top() + rect.height()) * scale) - top};
}

void drawTabEdgeFades(QPainter& painter, const QRect& viewport, const QColor& background,
                      const int inset, const bool drawLeft, const bool drawRight) {
    if (!viewport.isValid()) {
        return;
    }
    const int availableWidth = std::max(0, viewport.width() - inset * 2);
    const int fadeWidth = std::min(kTabEdgeFadeWidth, availableWidth / 2);
    if (fadeWidth <= 0) {
        return;
    }

    QColor transparent = background;
    transparent.setAlpha(0);
    const QRect leftFade(viewport.left() + inset, viewport.top(), fadeWidth, viewport.height());
    const QRect rightFade(viewport.right() - inset - fadeWidth + 1, viewport.top(), fadeWidth,
                          viewport.height());
    QLinearGradient leftGradient(QPointF(leftFade.left(), leftFade.center().y()),
                                 QPointF(leftFade.right(), leftFade.center().y()));
    leftGradient.setColorAt(0.0, background);
    leftGradient.setColorAt(1.0, transparent);
    QLinearGradient rightGradient(QPointF(rightFade.left(), rightFade.center().y()),
                                  QPointF(rightFade.right(), rightFade.center().y()));
    rightGradient.setColorAt(0.0, transparent);
    rightGradient.setColorAt(1.0, background);
    if (drawLeft) {
        painter.fillRect(QRect(viewport.left(), viewport.top(), inset, viewport.height()),
                         background);
        painter.fillRect(leftFade, leftGradient);
    }
    if (drawRight) {
        painter.fillRect(rightFade, rightGradient);
        painter.fillRect(
            QRect(viewport.right() - inset + 1, viewport.top(), inset, viewport.height()),
            background);
    }
}

[[nodiscard]] QPainterPath clippedShadowExclusion(const QPainterPath& outline,
                                                  const QRectF& bounds) {
    if (outline.isEmpty() || !bounds.intersects(outline.boundingRect())) {
        return {};
    }
    if (bounds.contains(outline.boundingRect())) {
        return outline;
    }
    QPainterPath clip;
    clip.addRect(bounds);
    return outline.intersected(clip);
}

void drawTabVisual(QPainter& painter, const StripSnapshot& snapshot, const TabVisual& visual,
                   const QRectF& target, const qreal opacity, const bool includeSeparator = true,
                   QPainterPath* shadowExclusion = nullptr) {
    if (snapshot.stripPixmap.isNull() || target.width() <= 0.0 || target.height() <= 0.0 ||
        opacity <= 0.0) {
        return;
    }
    const qreal scale = snapshot.stripPixmap.devicePixelRatio();
    const bool includesSeparatorPixels = includeSeparator && visual.index >= 0 &&
                                         visual.separatorOpacity > 0.0 &&
                                         snapshot.separatorWidth > 0;
    QRectF sourceBounds = visual.rect;
    QRectF targetBounds = target;
    if (includesSeparatorPixels) {
        sourceBounds.setLeft(sourceBounds.left() - snapshot.separatorWidth / 2.0);
        targetBounds.setLeft(targetBounds.left() - snapshot.separatorWidth / 2.0);
    }
    const QRect fullSource = physicalRect(sourceBounds, scale);
    QRect source = visual.index >= 0
                       ? fullSource.intersected(physicalRect(snapshot.viewportRect, scale))
                       : fullSource;
    if (!includeSeparator && visual.index >= 0) {
        const qreal separatorLeft = visual.rect.left() - snapshot.separatorWidth / 2.0;
        source.setLeft(
            std::max(source.left(), qCeil((separatorLeft + snapshot.separatorWidth) * scale)));
        // Сглаженный край следующей линии может попасть в последний дробный пиксель
        // левой вкладки. Он тоже переносится только вместе с самой линией.
        source.setRight(std::min(source.right(),
                                 qFloor((visual.rect.left() + visual.rect.width()) * scale) - 1));
    }
    if (source.isEmpty()) {
        return;
    }
    const QRect destination = physicalRect(targetBounds, scale);
    painter.save();
    painter.setOpacity(std::clamp(opacity, 0.0, 1.0));
    // Переносим готовые пиксели без повторного сглаживания и растяжения букв. Общий
    // снимок заголовка сохраняет также дробную DPI-фазу вложенных виджетов Qt.
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.setClipRect(QRectF(destination.x() / scale, destination.y() / scale,
                               destination.width() / scale, destination.height() / scale),
                        Qt::IntersectClip);
    const QPoint movement = destination.topLeft() - fullSource.topLeft();
    painter.drawPixmap(QPointF(source.topLeft() + movement) / scale, snapshot.stripPixmap, source);
    if (shadowExclusion && !visual.shadowExclusion.isEmpty()) {
        // Вырез следует за теми же физическими пикселями, что подсветка на снимке.
        const QRectF sourceRect(QPointF(source.topLeft()) / scale, QSizeF(source.size()) / scale);
        const auto outline = clippedShadowExclusion(visual.shadowExclusion, sourceRect);
        const auto movedOutline = outline.translated(QPointF(movement) / scale);
        *shadowExclusion = shadowExclusion->united(movedOutline.intersected(painter.clipPath()));
    }
    painter.restore();
}

[[nodiscard]] const TabVisual* findVisual(const QVector<TabVisual>& visuals, const quintptr id) {
    const auto iterator = std::find_if(visuals.cbegin(), visuals.cend(),
                                       [id](const TabVisual& visual) { return visual.id == id; });
    return iterator == visuals.cend() ? nullptr : &*iterator;
}

class TabStripTransitionOverlay final : public QWidget {
  public:
    TabStripTransitionOverlay(StripSnapshot before, QWidget* parent)
        : QWidget(parent), before_(std::move(before)), shadowExclusion_(before_.shadowExclusion) {
        setObjectName(QStringLiteral("tabTransitionOverlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        // Маска оставляет кнопки окна снаружи; внутри панели Qt не перерисовывает
        // живые вкладки и крестики под единственным непрозрачным изображением.
        setAttribute(Qt::WA_OpaquePaintEvent);
        setMask(before_.coverRect);
        const QColor backgroundColor = parent->palette().color(QPalette::Window);
        QPalette overlayPalette = palette();
        overlayPalette.setColor(QPalette::Window, backgroundColor);
        setPalette(overlayPalette);
        setProperty("transitionBackgroundColor", backgroundColor);
        setProperty("transitionProgress", 0.0);
    }

    void start(StripSnapshot after, const TransitionKind kind, const int changedIndex) {
        after_ = std::move(after);
        kind_ = kind;
        changedIndex_ = changedIndex;
        removalHasRightToLeftMotion_ = hasRightToLeftRemovalMotion();
        removalHasLeftToRightMotion_ =
            !removalHasRightToLeftMotion_ && hasLeftToRightRemovalMotion();
        navigationLayoutChanged_ = before_.scrollRect != after_.scrollRect;
        started_ = true;
        setMask(before_.coverRect.united(after_.coverRect));

        setProperty("transitionKind", kind_ == TransitionKind::Insertion
                                          ? QStringLiteral("insertion")
                                          : QStringLiteral("removal"));
        setProperty("beforePlusX", before_.plusRect.x());
        setProperty("afterPlusX", after_.plusRect.x());
        setProperty("animatedPlusX", before_.plusRect.x());
        setProperty("survivorMotionCount", survivorMotionCount());
        const SurvivorMotionCounts motionCounts = survivorMotionCounts();
        setProperty("animatedLeftTabCount", motionCounts.left);
        setProperty("animatedRightToLeftTabCount", motionCounts.rightToLeft);
        setProperty("animatedLeftToRightTabCount", motionCounts.leftToRight);
        setProperty("unmatchedAfterTabCount", unmatchedAfterTabCount());
        setProperty("changedTabVisible", changedTabIsVisible());
        setProperty("changedTabPixmapAvailable", changedTabPixmapAvailable());
        setProperty("transitionStartedSynchronously", true);
        setProperty("capturedBeforeTabCount", before_.tabs.size());
        setProperty("capturedAfterTabCount", after_.tabs.size());
        setProperty("captureOverscanWidth", kTabTransitionOverscanWidth);
        setProperty("usesSingleStripPixmapPerState", true);
        setProperty("holdsUnusedFullTitleBarPixmap", false);
        setProperty("survivorBaseOpacity", 1.0);
        setProperty("survivorVisualLayerCount", 1);
        setProperty("persistentControlsUseFullOpacity", true);
        setProperty("persistentControlLayerCount", 1);
        setProperty("navigationDividerLayerCount", 0);
        setProperty("tabEdgeFadeLayerCount", 2);
        setProperty("tabEdgeFadeWidth", kTabEdgeFadeWidth);
        setProperty("tabEdgeFadeInset", after_.edgeFadeInset);
        setProperty("leftTabEdgeFadeVisible", after_.leftEdgeFadeVisible);
        setProperty("rightTabEdgeFadeVisible", after_.rightEdgeFadeVisible);
        setProperty("usesFinalTabViewport", tabViewportRect() == after_.viewportRect);
        setProperty("navigationLayoutChanged", navigationLayoutChanged_);
        setProperty("persistentControlsFixed", navigationLayoutChanged_);
        setProperty("insertedContentWaitsForGeometry", false);
        setProperty("insertedVisualLayerCount", 1);
        setProperty("resumesVisibleGeometry", before_.interrupted);
        if (!before_.tabs.isEmpty()) {
            setProperty("beforeTrailingTabRight", before_.tabs.constLast().rect.right());
        }
        setProperty("insertedEntersFromRight", after_.scrollRect.isValid());

        const bool inserting = kind_ == TransitionKind::Insertion;
        const auto role = inserting ? AnimationRole::TabInsertion : AnimationRole::TabRemoval;
        const int duration = animationDuration(*qApp, role);
        setProperty("transitionDuration", duration);
        const qreal initialProgress = inserting ? 0.0 : kInitialRemovalProgress;
        animation_ = new QVariantAnimation(this);
        configureAnimation(*animation_, role);
        animation_->setStartValue(initialProgress);
        animation_->setEndValue(1.0);
        connect(animation_, &QVariantAnimation::valueChanged, this,
                [this](const QVariant& value) { setTransitionProgress(value.toReal()); });
        connect(animation_, &QVariantAnimation::finished, this, &QWidget::deleteLater);
        setTransitionProgress(initialProgress);
        animation_->start();
    }

    [[nodiscard]] StripSnapshot currentSnapshot() {
        if (!started_) {
            return before_;
        }
        StripSnapshot result = after_;
        result.interrupted = true;
        result.viewportRect = tabViewportRect();
        result.plusRect = plusTargetRect();
        for (TabVisual& visual : result.tabs) {
            const TabVisual* beforeVisual = findVisual(before_.tabs, visual.id);
            visual.separatorOpacity = survivorSeparatorOpacity(beforeVisual, visual);
            if (kind_ == TransitionKind::Insertion && visual.index == changedIndex_) {
                visual.rect = insertedRevealRect(visual);
                visual.opacity = insertedContentOpacity();
            } else if (beforeVisual) {
                if (shouldAnimateSurvivor(*beforeVisual, visual)) {
                    visual.rect =
                        interpolatedRect(beforeVisual->rect, visual.rect, geometryProgress());
                    visual.opacity = survivorOpacity(*beforeVisual);
                }
            }
        }
        // Только один снимок фактически показанного кадра; геометрия хранится в той же
        // системе координат. Следующее создание продолжает незавершённое движение.
        result.stripPixmap = grab();
        result.shadowExclusion = shadowExclusion_;
        for (auto& visual : result.tabs) {
            visual.shadowExclusion = clippedShadowExclusion(result.shadowExclusion, visual.rect);
        }
        return result;
    }

    [[nodiscard]] bool isPrepared() const noexcept { return !started_; }

    [[nodiscard]] const QPainterPath& shadowExclusion() const { return shadowExclusion_; }

    [[nodiscard]] bool isOverflowingInsertionActive() const noexcept {
        if (!started_) {
            return before_.scrollRect.isValid();
        }
        return kind_ == TransitionKind::Insertion && after_.scrollRect.isValid() && animation_ &&
               animation_->state() != QAbstractAnimation::Stopped;
    }

    void retire() {
        hide();
        setObjectName(QStringLiteral("retiredTabTransitionOverlay"));
        if (animation_) {
            animation_->stop();
        }
        before_ = {};
        after_ = {};
        deleteLater();
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);

        if (!started_) {
            // Покрытие показано ещё до изменения модели и раскладки: конечная позиция
            // новой вкладки не может мелькнуть во время подготовки снимка.
            painter.drawPixmap(QPoint(), before_.stripPixmap);
            drawTabEdgeFades(painter, before_.viewportRect, palette().color(QPalette::Window),
                             before_.edgeFadeInset, before_.leftEdgeFadeVisible,
                             before_.rightEdgeFadeVisible);
            return;
        }

        const QRect coverRect = before_.coverRect.united(after_.coverRect);
        // Таблица стилей родителя не обязана передавать свою роль Window временному слою.
        // Общий цвет исключает вспышку системного фона во время создания и закрытия вкладки.
        painter.fillRect(coverRect, palette().color(QPalette::Window));

        // Вкладки не рисуются в старой области после изменения переполнения: стрелки и кнопка
        // новой вкладки всегда остаются поверх чистого фона.
        const QRegion tabRegion(tabViewportRect());

        shadowExclusion_ = {};
        painter.save();
        painter.setClipRegion(tabRegion);
        drawTabs(painter);
        painter.restore();

        painter.fillRect(before_.leftEdgeGuardRect.united(after_.leftEdgeGuardRect),
                         palette().color(QPalette::Window));
        drawPlusButton(painter);
        drawScrollButtons(painter);
        drawTabEdgeFades(painter, tabEdgeFadeViewportRect(), palette().color(QPalette::Window),
                         after_.edgeFadeInset, after_.leftEdgeFadeVisible,
                         after_.rightEdgeFadeVisible);
    }

  private:
    [[nodiscard]] QRect tabViewportRect() const {
        // Без стрелок правая граница панели сжимается вместе со знаком «+». Конечная
        // ширина QTabBar уже меньше, но едущая влево крайняя вкладка ещё занимает старую.
        if (kind_ == TransitionKind::Removal && !before_.scrollRect.isValid() &&
            !after_.scrollRect.isValid()) {
            return before_.viewportRect.united(after_.viewportRect);
        }
        return after_.viewportRect;
    }

    [[nodiscard]] QRect tabEdgeFadeViewportRect() const {
        QRect result = tabViewportRect();
        if (!before_.scrollRect.isValid() && !after_.scrollRect.isValid()) {
            result.setRight(qRound(plusTargetRect().left()) - 1);
        }
        return result;
    }

    void setTransitionProgress(const qreal progress) {
        progress_ = progress;
        setProperty("transitionProgress", progress_);
        setProperty("animatedPlusX", qRound(plusTargetRect().x()));
        if (kind_ == TransitionKind::Insertion) {
            for (const TabVisual& visual : after_.tabs) {
                if (visual.index != changedIndex_) {
                    continue;
                }
                const QRectF reveal = insertedRevealRect(visual);
                setProperty("insertedRevealLeft", qRound(reveal.left()));
                setProperty("insertedRevealRight", qRound(reveal.left() + reveal.width()));
                setProperty("insertedGeometryProgress", insertionGeometryProgress());
                setProperty("insertedContentOpacity", insertedContentOpacity());
                break;
            }
        }
        update();
    }

    void drawTabs(QPainter& painter) {
        for (const TabVisual& afterVisual : after_.tabs) {
            const TabVisual* beforeVisual = findVisual(before_.tabs, afterVisual.id);
            if (kind_ == TransitionKind::Insertion && afterVisual.index == changedIndex_) {
                drawInsertedTab(painter, afterVisual);
                continue;
            }

            if (!beforeVisual || !shouldAnimateSurvivor(*beforeVisual, afterVisual)) {
                drawSurvivor(painter, beforeVisual, afterVisual, afterVisual.rect, 1.0);
                continue;
            }
            const QRectF target = interpolatedRect(survivorStartRect(*beforeVisual),
                                                   afterVisual.rect, geometryProgress());
            // Как в браузерных панелях вкладок, каждый элемент имеет один визуальный слой:
            // меняется только его геометрия. Два наложенных снимка осветляли текст и крестики
            // именно в момент первого появления стрелок прокрутки.
            // У уходящей за край вкладки финальный снимок уже обрезан. Дополняем только
            // недостающий участок исходным снимком, без пересечения двух изображений.
            // Остальные буквы сохраняют конечную DPI-фазу и не дрожат при остановке.
            const bool useBefore = geometryProgress() < 1.0 &&
                                   beforeVisual->rect.intersected(before_.viewportRect).width() >
                                       afterVisual.rect.intersected(after_.viewportRect).width();
            if (useBefore) {
                drawMissingSurvivorPixels(painter, *beforeVisual, afterVisual, target);
            }
            drawSurvivor(painter, beforeVisual, afterVisual, target,
                         survivorOpacity(*beforeVisual));
        }

        for (const TabVisual& beforeVisual : before_.tabs) {
            if (kind_ == TransitionKind::Removal && beforeVisual.index == changedIndex_) {
                drawRemovedTab(painter, beforeVisual);
            }
        }
    }

    [[nodiscard]] qreal survivorSeparatorOpacity(const TabVisual* beforeVisual,
                                                 const TabVisual& afterVisual) const {
        if (kind_ != TransitionKind::Removal || !beforeVisual) {
            return afterVisual.separatorOpacity;
        }
        return beforeVisual->separatorOpacity +
               (afterVisual.separatorOpacity - beforeVisual->separatorOpacity) * progress_;
    }

    void drawSurvivor(QPainter& painter, const TabVisual* beforeVisual,
                      const TabVisual& afterVisual, const QRectF& target, const qreal opacity) {
        const bool removing = kind_ == TransitionKind::Removal;
        drawTabVisual(painter, after_, afterVisual, target, opacity, !removing, &shadowExclusion_);
        if (!removing) {
            return;
        }
        // Полоска разделителя исключена из основного переноса пикселей. Рисуем её ровно
        // один раз из того же снимка, в той же позиции и с тем же ходом закрытия. Поэтому
        // исчезающая линия не остаётся в финальном снимке ещё на отдельные 120 мс.
        const qreal lineOpacity = survivorSeparatorOpacity(beforeVisual, afterVisual);
        if (lineOpacity <= 0.0) {
            return;
        }
        const qreal afterLineLeft = afterVisual.rect.left() - after_.separatorWidth / 2.0;
        const bool afterLineCaptured =
            afterLineLeft >= after_.viewportRect.left() &&
            afterLineLeft + after_.separatorWidth <= after_.viewportRect.right() + 1.0;
        const bool useAfter =
            afterVisual.separatorOpacity > 0.0 &&
            (afterLineCaptured || !beforeVisual || beforeVisual->separatorOpacity <= 0.0);
        const StripSnapshot& snapshot = useAfter ? after_ : before_;
        TabVisual line = useAfter ? afterVisual : *beforeVisual;
        const qreal sourceOpacity = line.separatorOpacity;
        // Захватываем оба сглаженных края целиком и переносим их на то же целое число
        // физических пикселей, что и содержимое вкладки. Ширина линии больше не зависит
        // от округления её очередной позиции при дробном масштабе экрана.
        const qreal scale = snapshot.stripPixmap.devicePixelRatio();
        const qreal separatorLeft = line.rect.left() - snapshot.separatorWidth / 2.0;
        const int sourceLeft = qFloor(separatorLeft * scale);
        const int sourceRight = qCeil((separatorLeft + snapshot.separatorWidth) * scale);
        const int movement = qRound(target.left() * scale) - qRound(line.rect.left() * scale);
        line.rect.setLeft(sourceLeft / scale);
        line.rect.setWidth((sourceRight - sourceLeft) / scale);
        line.index = -1;
        const QRectF destination((sourceLeft + movement) / scale, target.top(), line.rect.width(),
                                 target.height());
        drawTabVisual(painter, snapshot, line, destination, lineOpacity / sourceOpacity);
    }

    void drawMissingSurvivorPixels(QPainter& painter, const TabVisual& beforeVisual,
                                   const TabVisual& afterVisual, const QRectF& target) {
        const qreal scale = after_.stripPixmap.devicePixelRatio();
        const QRect finalRect = physicalRect(afterVisual.rect, scale);
        const QRect targetRect = physicalRect(target, scale);
        const QRect available = finalRect.intersected(physicalRect(after_.viewportRect, scale))
                                    .translated(targetRect.topLeft() - finalRect.topLeft());
        const QRegion missing = QRegion(targetRect).subtracted(QRegion(available));
        for (const QRect& part : missing) {
            painter.save();
            painter.setClipRect(QRectF(part.x() / scale, part.y() / scale, part.width() / scale,
                                       part.height() / scale),
                                Qt::IntersectClip);
            drawTabVisual(painter, before_, beforeVisual, target, 1.0,
                          kind_ != TransitionKind::Removal, &shadowExclusion_);
            painter.restore();
        }
    }

    void drawInsertedTab(QPainter& painter, const TabVisual& visual) {
        // Фон, подпись и крестик входят в один снимок и всегда занимают один слот.
        // При переполнении этот слот въезжает справа из-за неподвижного ограждения.
        drawTabVisual(painter, after_, visual, insertedRevealRect(visual), insertedContentOpacity(),
                      true, &shadowExclusion_);
    }

    [[nodiscard]] QRectF insertedRevealRect(const TabVisual& visual) const {
        qreal startLeft = visual.rect.left();
        for (const TabVisual& afterVisual : after_.tabs) {
            if (afterVisual.index != changedIndex_ - 1) {
                continue;
            }
            if (const TabVisual* beforeVisual = findVisual(before_.tabs, afterVisual.id)) {
                startLeft = beforeVisual->rect.right();
            }
            break;
        }
        const bool overflow = after_.scrollRect.isValid();
        if (overflow) {
            startLeft = std::max(startLeft, after_.viewportRect.right() + 1.0);
        }
        const QRectF startRect(startLeft, visual.rect.top(), overflow ? visual.rect.width() : 0.0,
                               visual.rect.height());
        return interpolatedRect(startRect, visual.rect, insertionGeometryProgress());
    }

    [[nodiscard]] QRectF survivorStartRect(const TabVisual& visual) const { return visual.rect; }

    [[nodiscard]] qreal survivorOpacity(const TabVisual& visual) const {
        return visual.opacity + (1.0 - visual.opacity) * geometryProgress();
    }

    [[nodiscard]] qreal geometryProgress() const {
        return kind_ == TransitionKind::Insertion ? insertionGeometryProgress() : progress_;
    }

    [[nodiscard]] qreal insertionGeometryProgress() const { return smoothProgress(progress_); }

    [[nodiscard]] qreal insertedContentOpacity() const {
        return after_.scrollRect.isValid() ? 1.0 : smoothProgress(progress_);
    }

    void drawRemovedTab(QPainter& painter, const TabVisual& visual) {
        const qreal width = visual.rect.width() * (1.0 - progress_);
        const qreal left = removalHasLeftToRightMotion_
                               ? visual.rect.x() + visual.rect.width() - width
                               : visual.rect.x();
        const QRectF reveal(left, visual.rect.top(), width, visual.rect.height());
        painter.save();
        painter.setClipRect(reveal, Qt::IntersectClip);
        drawTabVisual(painter, before_, visual, visual.rect, 1.0 - progress_, true,
                      &shadowExclusion_);
        painter.restore();
    }

    void drawPlusButton(QPainter& painter) const {
        // Иконка одинакова в обоих снимках. Единственный непрозрачный финальный снимок
        // исключает осветление, а при появлении навигации сразу занимает безопасное место.
        const TabVisual plusVisual{-1, 0, after_.plusRect};
        drawTabVisual(painter, after_, plusVisual, plusTargetRect(), 1.0);
    }

    void drawScrollButtons(QPainter& painter) const {
        if (after_.scrollButtonsRect.isValid()) {
            const TabVisual scrollVisual{-1, 0, after_.scrollButtonsRect};
            drawTabVisual(painter, after_, scrollVisual, after_.scrollButtonsRect, 1.0);
        }
    }

    [[nodiscard]] QRectF plusTargetRect() const {
        return navigationLayoutChanged_
                   ? QRectF(after_.plusRect)
                   : interpolatedRect(before_.plusRect, after_.plusRect, geometryProgress());
    }

    [[nodiscard]] int survivorMotionCount() const {
        int result = 0;
        for (const TabVisual& afterVisual : after_.tabs) {
            const TabVisual* beforeVisual = findVisual(before_.tabs, afterVisual.id);
            if (beforeVisual && beforeVisual->rect != afterVisual.rect) {
                ++result;
            }
        }
        return result;
    }

    [[nodiscard]] bool shouldAnimateSurvivor(const TabVisual& beforeVisual,
                                             const TabVisual& afterVisual) const {
        if (kind_ == TransitionKind::Insertion) {
            return true;
        }
        if (beforeVisual.index > changedIndex_ &&
            afterVisual.rect.left() < beforeVisual.rect.left()) {
            return true;
        }
        // У крайнего правого положения Qt сохраняет правый край полосы и
        // перемещает вкладки слева направо. Если обычного сдвига справа налево
        // нет, анимируем фактическую геометрию вместо мгновенной подмены кадра.
        return !removalHasRightToLeftMotion_ && beforeVisual.index < changedIndex_ &&
               afterVisual.rect.left() > beforeVisual.rect.left();
    }

    [[nodiscard]] bool hasLeftToRightRemovalMotion() const {
        if (kind_ != TransitionKind::Removal) {
            return false;
        }
        for (const TabVisual& afterVisual : after_.tabs) {
            const TabVisual* beforeVisual = findVisual(before_.tabs, afterVisual.id);
            if (!beforeVisual) {
                continue;
            }
            if (beforeVisual->index < changedIndex_ &&
                afterVisual.rect.left() > beforeVisual->rect.left()) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool hasRightToLeftRemovalMotion() const {
        if (kind_ != TransitionKind::Removal) {
            return false;
        }
        for (const TabVisual& afterVisual : after_.tabs) {
            const TabVisual* beforeVisual = findVisual(before_.tabs, afterVisual.id);
            if (!beforeVisual) {
                continue;
            }
            if (beforeVisual->index > changedIndex_ &&
                afterVisual.rect.left() < beforeVisual->rect.left()) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] SurvivorMotionCounts survivorMotionCounts() const {
        SurvivorMotionCounts result;
        if (kind_ != TransitionKind::Removal) {
            return result;
        }
        for (const TabVisual& beforeVisual : before_.tabs) {
            const TabVisual* afterVisual = findVisual(after_.tabs, beforeVisual.id);
            if (!afterVisual) {
                continue;
            }
            if (!shouldAnimateSurvivor(beforeVisual, *afterVisual)) {
                continue;
            }
            if (beforeVisual.index < changedIndex_) {
                ++result.left;
            }
            if (afterVisual->rect.left() < beforeVisual.rect.left()) {
                ++result.rightToLeft;
            } else if (afterVisual->rect.left() > beforeVisual.rect.left()) {
                ++result.leftToRight;
            }
        }
        return result;
    }

    [[nodiscard]] bool changedTabIsVisible() const {
        const QVector<TabVisual>& visuals =
            kind_ == TransitionKind::Insertion ? after_.tabs : before_.tabs;
        const QRect viewport =
            kind_ == TransitionKind::Insertion ? after_.viewportRect : before_.viewportRect;
        const QRect scrollRect =
            kind_ == TransitionKind::Insertion ? after_.scrollRect : before_.scrollRect;
        for (const TabVisual& visual : visuals) {
            if (visual.index != changedIndex_) {
                continue;
            }
            QRegion visibleRegion(visual.rect.toAlignedRect().intersected(viewport));
            if (scrollRect.isValid()) {
                visibleRegion -= scrollRect;
            }
            return !visibleRegion.isEmpty();
        }
        return false;
    }

    [[nodiscard]] int unmatchedAfterTabCount() const {
        int result = 0;
        for (const TabVisual& visual : after_.tabs) {
            if (findVisual(before_.tabs, visual.id)) {
                continue;
            }
            // Из-за сдвига полосы крайняя вкладка может войти только в дальнюю часть overscan.
            // Для непрерывности важны лишь новые элементы, которые действительно видны.
            QRegion visibleRegion(visual.rect.toAlignedRect().intersected(after_.viewportRect));
            if (after_.scrollRect.isValid()) {
                visibleRegion -= after_.scrollRect;
            }
            if (!visibleRegion.isEmpty()) {
                ++result;
            }
        }
        return result;
    }

    [[nodiscard]] bool changedTabPixmapAvailable() const {
        const StripSnapshot& snapshot = kind_ == TransitionKind::Insertion ? after_ : before_;
        for (const TabVisual& visual : snapshot.tabs) {
            if (visual.index == changedIndex_) {
                QRegion visibleRegion(
                    visual.rect.toAlignedRect().intersected(snapshot.viewportRect));
                if (snapshot.scrollRect.isValid()) {
                    visibleRegion -= snapshot.scrollRect;
                }
                return !snapshot.stripPixmap.isNull() && !visibleRegion.isEmpty();
            }
        }
        return false;
    }

    StripSnapshot before_;
    StripSnapshot after_;
    QPainterPath shadowExclusion_;
    QVariantAnimation* animation_ = nullptr;
    TransitionKind kind_ = TransitionKind::Insertion;
    int changedIndex_ = -1;
    qreal progress_ = 0.0;
    bool started_ = false;
    bool removalHasRightToLeftMotion_ = false;
    bool removalHasLeftToRightMotion_ = false;
    bool navigationLayoutChanged_ = false;
};

} // namespace

class TabStripAnimator::Impl final {
  public:
    Impl(QWidget* titleBar, DocumentTabBar* tabBar, QPushButton* newTabButton, QWidget* dragArea)
        : titleBar_(titleBar), tabBar_(tabBar), newTabButton_(newTabButton), dragArea_(dragArea) {}

    void prepare() {
        StripSnapshot snapshot = overlay_ ? overlay_->currentSnapshot() : capture();
        cancel();
        if (snapshot.valid) {
            auto* overlay = new TabStripTransitionOverlay(std::move(snapshot), titleBar_);
            overlay_ = overlay;
            overlay->setGeometry(titleBar_->rect());
            overlay->show();
            overlay->raise();
            tabBar_->raiseFixedPinnedLayer();
        }
    }

    [[nodiscard]] bool isOverflowingInsertionActive() const noexcept {
        return overlay_ && overlay_->isOverflowingInsertionActive();
    }

    [[nodiscard]] QPainterPath tabShadowExclusion() const {
        const QPoint origin = tabBar_->mapTo(titleBar_, QPoint());
        if (!overlay_) {
            return tabBar_->activeTabShadowExclusion().translated(origin);
        }

        // Закреплённые вкладки рисуются отдельным слоем поверх снимка.
        auto outline = overlay_->shadowExclusion();
        const QRect pinnedBounds = tabBar_->fixedPinnedTabsArea().translated(origin);
        if (outline.boundingRect().intersects(pinnedBounds)) {
            QPainterPath pinnedArea;
            pinnedArea.addRect(pinnedBounds);
            outline = outline.subtracted(pinnedArea);
        }
        if (tabBar_->isTabPinned(tabBar_->currentIndex())) {
            outline = outline.united(tabBar_->activeTabShadowExclusion().translated(origin));
        }
        return outline;
    }

    void animateInsertion(const int insertedIndex) {
        beginTransition(TransitionKind::Insertion, insertedIndex);
    }

    void animateRemoval(const int removedIndex) {
        beginTransition(TransitionKind::Removal, removedIndex);
    }

    void cancel() {
        if (!overlay_) {
            return;
        }
        TabStripTransitionOverlay* overlay = overlay_.data();
        overlay_.clear();
        // Снимки освобождаются сразу, но сам QWidget может ещё использоваться обработчиком
        // текущего события. Его безопасно удалит Qt в следующем цикле событий.
        overlay->retire();
    }

  private:
    void beginTransition(const TransitionKind kind, const int changedIndex) {
        const auto role = kind == TransitionKind::Insertion ? AnimationRole::TabInsertion
                                                            : AnimationRole::TabRemoval;
        if (animationDuration(*qApp, role) == 0) {
            tabBar_->finishSeparatorFade();
            cancel();
            return;
        }
        if (!overlay_ || !overlay_->isPrepared() || !titleBar_->isVisible()) {
            if (kind == TransitionKind::Removal) {
                tabBar_->finishSeparatorFade();
            }
            cancel();
            return;
        }

        TabStripTransitionOverlay* overlay = overlay_.data();
        stabilizeLayout();
        // Цели учитывают окончательный выбор вкладки. В переходе прозрачностью линий
        // управляет общая анимация, без отдельного затухания после удаления снимка.
        tabBar_->finishSeparatorFade();
        StripSnapshot after = capture();
        if (!after.valid || overlay_ != overlay) {
            if (overlay_ == overlay) {
                overlay_.clear();
                overlay->retire();
            }
            return;
        }
        overlay->start(std::move(after), kind, changedIndex);
        overlay->raise();
        tabBar_->raiseFixedPinnedLayer();
    }

    void stabilizeLayout() const {
        if (titleBar_->layout()) {
            titleBar_->layout()->activate();
        }
        // Новый крестик должен попасть в синхронный снимок вкладки, а не
        // появляться только после отложенного пересчёта Qt.
        tabBar_->refreshTabButtonVisibility();
        tabBar_->update();
        newTabButton_->update();
    }

    [[nodiscard]] StripSnapshot capture() const {
        StripSnapshot result;
        if (!titleBar_->isVisible() || titleBar_->size().isEmpty() || tabBar_->size().isEmpty()) {
            return result;
        }

        const QPoint tabOrigin = tabBar_->mapTo(titleBar_, QPoint());
        result.separatorWidth = tabBar_->property("notexInactiveTabSeparatorWidth").toInt();
        result.edgeFadeInset = tabBar_->property("notexTabEdgeFadeInset").toInt();
        result.leftEdgeFadeVisible =
            tabBar_->property("notexLeftTabEdgeFadeVisible").toBool();
        result.rightEdgeFadeVisible =
            tabBar_->property("notexRightTabEdgeFadeVisible").toBool();
        const QRect tabBarRect(tabOrigin, tabBar_->size());
        result.viewportRect = tabBarRect;
        // Общая координатная сетка сохраняет дробную DPI-фазу вложенных виджетов.
        // Рисуем только нужные поверхности: полный grab заголовка повторно готовит
        // его дочерние виджеты и кнопки окна при каждом быстром создании вкладки.
        const qreal scale = titleBar_->devicePixelRatioF();
        result.stripPixmap = QPixmap(titleBar_->size() * scale);
        result.stripPixmap.setDevicePixelRatio(scale);
        result.stripPixmap.fill(titleBar_->palette().color(QPalette::Window));
        {
            QVector<QPair<QWidget*, QPoint>> pinnedButtonPositions;
            pinnedButtonPositions.reserve(tabBar_->pinnedTabCount());
            for (int index = 0; index < tabBar_->pinnedTabCount(); ++index) {
                QWidget* button = tabBar_->tabButton(index, QTabBar::RightSide);
                if (!button) {
                    continue;
                }
                pinnedButtonPositions.append({button, button->pos()});
                button->move(-button->width(), button->y());
            }
            QPainter painter(&result.stripPixmap);
            tabBar_->setEdgeFadesSuppressed(true);
            tabBar_->render(&painter, tabOrigin);
            tabBar_->setEdgeFadesSuppressed(false);
            newTabButton_->render(&painter, newTabButton_->pos());
            for (const auto& [button, position] : pinnedButtonPositions) {
                button->move(position);
            }
        }

        result.leftEdgeGuardRect = tabBar_->leftEdgeGuardArea().translated(tabOrigin);
        result.scrollRect = tabBar_->navigationArea().translated(tabOrigin);
        result.scrollButtonsRect = tabBar_->navigationButtonsArea().translated(tabOrigin);
        if (result.scrollRect.isValid()) {
            result.viewportRect.setRight(result.scrollRect.left() - 1);
        }

        const QRect localScrollRect = tabBar_->navigationArea();
        QRect localCaptureBand = tabBar_->rect();
        if (localScrollRect.isValid()) {
            localCaptureBand.setRight(localScrollRect.left() - 1);
        }
        localCaptureBand.adjust(-kTabTransitionOverscanWidth, 0, kTabTransitionOverscanWidth, 0);

        int firstCapturedIndex = tabBar_->pinnedTabCount();
        int upperIndex = tabBar_->count();
        while (firstCapturedIndex < upperIndex) {
            const int middleIndex = firstCapturedIndex + (upperIndex - firstCapturedIndex) / 2;
            if (tabBar_->tabRect(middleIndex).right() < localCaptureBand.left()) {
                firstCapturedIndex = middleIndex + 1;
            } else {
                upperIndex = middleIndex;
            }
        }

        result.tabs.reserve(std::min(tabBar_->count() - firstCapturedIndex, 16));
        for (int index = firstCapturedIndex; index < tabBar_->count(); ++index) {
            const QRect localRect = tabBar_->tabRect(index);
            if (localRect.left() > localCaptureBand.right()) {
                break;
            }
            QWidget* closeButton = tabBar_->tabButton(index, QTabBar::RightSide);
            const quintptr stableId = closeButton ? reinterpret_cast<quintptr>(closeButton)
                                                  : static_cast<quintptr>(index + 1);
            TabVisual visual{index, stableId, localRect.translated(tabOrigin), 1.0,
                             tabBar_->separatorOpacity(index - 1)};
            if (index == tabBar_->currentIndex()) {
                const auto outline = tabBar_->activeTabShadowExclusion().translated(tabOrigin);
                visual.shadowExclusion =
                    clippedShadowExclusion(outline, visual.rect.intersected(result.viewportRect));
                result.shadowExclusion = visual.shadowExclusion;
            }
            result.tabs.append(std::move(visual));
        }

        result.plusRect = newTabButton_->geometry();
        result.coverRect =
            QRect(tabBarRect.left(), 0, dragArea_->geometry().right() - tabBarRect.left() + 1,
                  titleBar_->height());
        if (!result.coverRect.isValid()) {
            return {};
        }
        result.valid = !result.stripPixmap.isNull();
        return result;
    }

    QWidget* titleBar_ = nullptr;
    DocumentTabBar* tabBar_ = nullptr;
    QPushButton* newTabButton_ = nullptr;
    QWidget* dragArea_ = nullptr;
    QPointer<TabStripTransitionOverlay> overlay_;
};

TabStripAnimator::TabStripAnimator(QWidget* titleBar, DocumentTabBar* tabBar,
                                   QPushButton* newTabButton, QWidget* dragArea, QObject* parent)
    : QObject(parent), impl_(std::make_unique<Impl>(titleBar, tabBar, newTabButton, dragArea)) {}

TabStripAnimator::~TabStripAnimator() = default;

void TabStripAnimator::prepare() { impl_->prepare(); }

void TabStripAnimator::animateInsertion(const int insertedIndex) {
    impl_->animateInsertion(insertedIndex);
}

void TabStripAnimator::animateRemoval(const int removedIndex) {
    impl_->animateRemoval(removedIndex);
}

void TabStripAnimator::cancel() { impl_->cancel(); }

bool TabStripAnimator::isOverflowingInsertionActive() const noexcept {
    return impl_->isOverflowingInsertionActive();
}

QPainterPath TabStripAnimator::tabShadowExclusion() const { return impl_->tabShadowExclusion(); }

} // namespace notex::ui
