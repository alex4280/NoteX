#pragma once

#include "ui/hover_delay.h"
#include "ui/title_bar_colors.h"

#include <QColor>
#include <QElapsedTimer>
#include <QFont>
#include <QHash>
#include <QIcon>
#include <QPoint>
#include <QPointer>
#include <QTabBar>

#include <optional>

class QContextMenuEvent;
class QApplication;
class QEvent;
class QHideEvent;
class QMenu;
class QMouseEvent;
class QMoveEvent;
class QPainter;
class QPainterPath;
class QPaintEvent;
class QPixmap;
class QPointingDevice;
class QResizeEvent;
class QShowEvent;
class QToolButton;
class QVariantAnimation;

namespace notex::ui {

class TabBarStyle;
class FixedPinnedTabOverlay;

// Вкладки документов поддерживают закрепление, среднюю кнопку и безопасный порядок.
class DocumentTabBar final : public QTabBar {
    Q_OBJECT

  public:
    explicit DocumentTabBar(QWidget* parent = nullptr);
    ~DocumentTabBar() override;

    [[nodiscard]] bool isTabPinned(int index) const;
    [[nodiscard]] int pinnedTabCount() const;
    [[nodiscard]] QRect tabDisplayRect(int index) const;
    [[nodiscard]] QPainterPath activeTabShadowExclusion() const;
    [[nodiscard]] QRect fixedPinnedTabsArea() const;
    [[nodiscard]] QRect leftEdgeGuardArea() const;
    [[nodiscard]] QRect navigationButtonsArea() const;
    [[nodiscard]] QRect navigationArea() const;
    [[nodiscard]] QFont activeTabLabelFont() const;
    [[nodiscard]] QColor activeTabLabelColor() const;
    [[nodiscard]] QFont inactiveTabLabelFont() const;
    [[nodiscard]] QColor inactiveTabLabelColor() const;
    [[nodiscard]] const TitleBarColorScheme& titleBarColorScheme() const noexcept;
    // Совместимый общий доступ возвращает оформление активной вкладки.
    [[nodiscard]] QFont tabLabelFont() const;
    [[nodiscard]] QPixmap tabContentPixmap(int index) const;
    [[nodiscard]] int tabVisualOffset(int index) const;
    [[nodiscard]] qreal separatorOpacity(int leftIndex) const;
    [[nodiscard]] bool separatorFollowsLeftTab(int leftIndex) const;
    [[nodiscard]] bool separatorIsMoving(int leftIndex) const;
    void refreshTabButtonVisibility();
    void refreshClosePolicy();
    // Пересчитывает окончательный выбор и фиксирует линии перед снимком перехода.
    void finishSeparatorFade();
    // Перемещение вкладок под неподвижным курсором не считается новым наведением.
    [[nodiscard]] bool acceptsPointerHover();
    // Визуальные шрифты меняются отдельно от layout-шрифта, поэтому геометрия вкладок стабильна.
    void setActiveTabLabelFont(const QFont& font);
    void setActiveTabLabelColor(const QColor& color);
    void setInactiveTabLabelFont(const QFont& font);
    void setInactiveTabLabelColor(const QColor& color);
    // Обновляет все поверхности, стрелки, разделители и крестики вкладок одним проходом.
    void setTitleBarColorScheme(const TitleBarColorScheme& colors);
    void applyCornerRadiusSettings(const QApplication& application);
    // Совместимый общий вызов меняет оба визуальных шрифта.
    void setTabLabelFont(const QFont& font);
    void setTabText(int index, const QString& text);
    void setTabIcon(int index, const QIcon& icon);
    void setTabPinned(int index, bool pinned);
    // Временно скрывает краевые градиенты при подготовке снимка общей анимации.
    void setEdgeFadesSuppressed(bool suppressed);
    void raiseFixedPinnedLayer();
    void stopSmoothScroll();
    void resumeTabDrag();
    // Пиксельное колесо сохраняет раскладку Qt, закреплённые вкладки и позиции крестиков.
    void scrollByPixels(int distance);

  signals:
    void interactionStarted();
    void detachRequested(int index, QPoint globalPosition, QPoint grabOffset);
    void smoothScrollStarted();
    void smoothScrollPositionChanged(int position);
    void smoothScrollFinished();
    void togglePinRequested(int index);
    void closeOthersRequested(int index);
    void closeRightRequested(int index);
    void contextMenuAboutToShow(QMenu* menu);

  protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize tabSizeHint(int index) const override;
    void changeEvent(QEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void tabInserted(int index) override;
    void tabLayoutChange() override;
    void tabRemoved(int index) override;

  private:
    friend class FixedPinnedTabOverlay;

    void advanceDraggedTabForAutoScroll();
    [[nodiscard]] int releaseAlignmentDistance() const;
    void beginDragAutoScroll(int direction);
    void beginSmoothScroll(QToolButton* button);
    void enforcePinnedBoundary(int from, int to);
    void ensureScrollButtonsCached() const;
    void invalidateSizeHintCache() noexcept;
    void finishTabReorderAnimation();
    void finishSmoothScroll();
    [[nodiscard]] int fixedPinnedCloseButtonAt(const QPoint& position) const;
    [[nodiscard]] QRect fixedPinnedCloseButtonRect(int index) const;
    [[nodiscard]] int fixedPinnedTabAt(const QPoint& position) const;
    [[nodiscard]] int fixedPinnedTabsWidth() const;
    void forwardAdjustedTabDragMove(const QPoint& position, Qt::KeyboardModifiers modifiers,
                                    const QPointingDevice* device);
    void handleVisualTabMoved(int from, int to);
    void hideMovableTabProxy();
    void keepScrollButtonsAboveTabs();
    void paintFixedPinnedCloseButton(QPainter& painter, int index,
                                     const QRect& navigationRect) const;
    void paintFixedPinnedCloseButtons(QPainter& painter) const;
    void performSmoothScrollFrame();
    void paintFixedPinnedTabs(QPainter& painter);
    void reorderFixedPinnedTab(const QPoint& position);
    [[nodiscard]] quint32 tabVisualId(int index) const;
    void scheduleTabButtonSynchronization();
    void startTabReorderAnimation();
    [[nodiscard]] QToolButton* scrollButtonForPixelDirection(int direction) const;
    [[nodiscard]] quint64 separatorKey(int leftIndex) const;
    [[nodiscard]] bool separatorShouldBeVisible(int leftIndex) const;
    void setNavigationHoverActive(bool active);
    void setCloseButtonVisualsSuppressed(bool suppressed);
    void setTabDragActive(bool active);
    void setTabDragDirection(int direction);
    void stopDragAutoScroll();
    void synchronizeFixedPinnedTabButtons();
    void synchronizeTabButtons(int horizontalDistance);
    void updateDragAutoScroll(const QPoint& position);
    void updateCloseButtonActiveStates();
    void requestTabClose(int index);
    void updateEdgeFadeGeometry();
    void updateFixedPinnedLayerGeometry();
    void updateSeparatorFadeTargets();
    void updateSeparatorFadeFrame(qreal progress);
    void updateTabReorderAnimationFrame();
    [[nodiscard]] int tabIndexAtHighlight(const QPoint& position) const;
    void updatePointerHoveredTab(const QPoint& position);
    void applyPointerHoveredTab(int index);
    void updateOverflowMinimumWidth();

    TabBarStyle* tabBarStyle_ = nullptr;
    FixedPinnedTabOverlay* fixedPinnedOverlay_ = nullptr;
    QWidget* leftEdgeFade_ = nullptr;
    QWidget* rightEdgeFade_ = nullptr;
    TitleBarColorScheme titleBarColorScheme_ = defaultTitleBarColorScheme();
    QFont activeTabLabelFont_;
    QFont inactiveTabLabelFont_;
    QColor activeTabLabelColor_;
    QColor inactiveTabLabelColor_;
    HoverDelay pointerHoverDelay_;
    QVariantAnimation* smoothScrollAnimation_ = nullptr;
    QVariantAnimation* separatorFadeAnimation_ = nullptr;
    QVariantAnimation* tabReorderAnimation_ = nullptr;
    QPointingDevice* pixelScrollDevice_ = nullptr;
    QToolButton* smoothScrollButton_ = nullptr;
    QElapsedTimer smoothScrollClock_;
    QElapsedTimer tabReorderClock_;
    qreal smoothScrollPixelRemainder_ = 0.0;
    qint64 smoothScrollLastFrameNanoseconds_ = 0;
    qint64 tabReorderLastFrameNanoseconds_ = 0;
    int smoothScrollPixelDirection_ = 0;
    int releasePixelsRemaining_ = 0;
    int fixedPinnedCloseHoveredIndex_ = -1;
    int fixedPinnedClosePressedIndex_ = -1;
    int pressedTabIndex_ = -1;
    int pointerHoveredTabIndex_ = -1;
    int fixedPinnedDragOffset_ = 0;
    int tabDragDirection_ = 0;
    int dragAutoScrollDirection_ = 0;
    int dragAutoScrollVisualOffset_ = 0;
    int tabDragGrabOffset_ = 0;
    qreal activeTabHighlightRadius_ = 12.0;
    qreal inactiveTabHighlightRadius_ = 12.0;
    qreal activeTabCloseHighlightRadius_ = 6.0;
    qreal inactiveTabCloseHighlightRadius_ = 6.0;
    quint32 closeButtonSuppressionGeneration_ = 0;
    quint32 draggedTabVisualId_ = 0;
    quint32 nextTabVisualId_ = 1;
    QPoint tabDragLastPosition_;
    QPoint tabDragStartPosition_;
    QRect fixedPinnedClosePressedRect_;
    std::optional<QPoint> hoverBlockedAtGlobalPosition_;
    bool smoothScrollActive_ = false;
    bool smoothScrollButtonHeld_ = false;
    bool smoothScrollHasMoved_ = false;
    bool navigationHoverActive_ = false;
    bool tabDragActive_ = false;
    bool closeButtonVisualsSuppressed_ = false;
    bool edgeFadesSuppressed_ = false;
    bool fixedPinnedPress_ = false;
    bool correctingMove_ = false;
    bool tabButtonSynchronizationPending_ = false;
    mutable bool scrollButtonCacheComplete_ = false;
    mutable QList<QPointer<QToolButton>> scrollButtons_;
    mutable QSize cachedSizeHint_;
    mutable bool sizeHintCacheValid_ = false;
    mutable int sizeHintRebuildCount_ = 0;

    struct SeparatorFadeState {
        int rightIndex = -1;
        qreal opacity = 0.0;
        qreal startOpacity = 0.0;
        qreal targetOpacity = 0.0;
    };
    struct SeparatorMotionState {
        bool followsLeftTab = false;
    };
    struct TabMotionState {
        qreal offset = 0.0;
        qreal pixelsPerMillisecond = 0.0;
    };
    QHash<quint64, SeparatorFadeState> separatorFadeStates_;
    QHash<quint64, SeparatorMotionState> separatorMotionStates_;
    QHash<quint32, TabMotionState> tabMotionStates_;
};

} // namespace notex::ui
