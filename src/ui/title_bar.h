#pragma once

#include "ui/application_palette.h"
#include "ui/title_bar_colors.h"
#include "ui/window_frame_controller.h"

#include <QPoint>
#include <QTimer>
#include <QVariantMap>
#include <QWidget>

class QApplication;
class QEvent;
class QMenu;
class QPaintEvent;
class QPainterPath;
class QPushButton;
class QToolButton;
class QLineEdit;

namespace notex::ui {

class DocumentTabBar;
class TabStripAnimator;

// Qt-панель заголовка рисует вкладки и сообщает платформе семантические зоны окна.
class TitleBar final : public QWidget {
    Q_OBJECT

  public:
    explicit TitleBar(QWidget* parent = nullptr);

    [[nodiscard]] DocumentTabBar* tabBar() const noexcept;
    [[nodiscard]] QMenu& commandMenu() const noexcept;
    [[nodiscard]] WindowFrameArea frameAreaAt(const QPoint& windowPosition) const;
    [[nodiscard]] int tabInsertionIndex(QPoint globalPosition) const;
    void setDocumentNavigationVisible(bool visible);
    [[nodiscard]] QLineEdit* settingsSearchEdit();
    void prepareTabTransition();
    void animateTabInsertion(int insertedIndex);
    void animateTabRemoval(int removedIndex);
    [[nodiscard]] bool isOverflowingInsertionActive() const noexcept;
    [[nodiscard]] QPainterPath tabShadowExclusion() const;
    [[nodiscard]] TitleBarColorScheme
    colorScheme(ApplicationTheme theme = applicationTheme()) const;
    void setColorScheme(const TitleBarColorScheme& colors);
    [[nodiscard]] const TitleBarColorScheme& displayedColorScheme() const noexcept;
    [[nodiscard]] TitleBarColorScheme hiddenCommandBarColorScheme() const;
    [[nodiscard]] QVariantMap
    hiddenCommandBarColors(ApplicationTheme theme = applicationTheme()) const;
    void setHiddenCommandBarColors(const QVariantMap& overrides);
    void restoreColors(const QVariantMap& light, const QVariantMap& hidden,
                       const QVariantMap& dark);
    void refreshColorScheme();
    void applyCornerRadiusSettings(const QApplication& application);
    void setNativeHoveredArea(WindowFrameArea area);
    void setNativePressedArea(WindowFrameArea area);

  signals:
    void newTabRequested();
    void minimizeRequested();
    void maximizeRestoreRequested();
    void closeRequested();
    void colorSchemeChanged(const TitleBarColorScheme& colors);
    void colorSettingsChanged();
    void settingsBackRequested();

  protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

  private:
    void scheduleNativeHoverSynchronization();
    void synchronizeNativeHoverWithCursor();
    void updateMaximizeButton();
    void updateWindowControls();
    void updateNativeButtonStyle(QPushButton* button, bool hovered);
    void updateStyleSheet();
    void applyColorScheme(const TitleBarColorScheme& colors);
    [[nodiscard]] QColor displayedBackgroundColor() const;
    void updateSurfaceColors();
    void positionSettingsControls();
    void scheduleSettingsLayout();

    TitleBarColorScheme displayedColorScheme_;
    QVariantMap hiddenCommandBarColors_;
    DocumentTabBar* tabBar_ = nullptr;
    TabStripAnimator* tabStripAnimator_ = nullptr;
    QTimer nativeToolTipTimer_;
    QWidget* dragArea_ = nullptr;
    QWidget* settingsHeader_ = nullptr;
    QWidget* newTabGap_ = nullptr;
    QLineEdit* settingsSearch_ = nullptr;
    QToolButton* tabMenuButton_ = nullptr;
    QMenu* commandMenu_ = nullptr;
    QPushButton* newTabButton_ = nullptr;
    QPushButton* minimizeButton_ = nullptr;
    QPushButton* maximizeButton_ = nullptr;
    QPushButton* closeButton_ = nullptr;
    WindowFrameArea nativeHoveredArea_ = WindowFrameArea::Client;
    WindowFrameArea nativePressedArea_ = WindowFrameArea::Client;
    bool maximizePresentationInitialized_ = false;
    bool maximizePresentation_ = false;
    bool nativeHoverSynchronizationPending_ = false;
    bool settingsLayoutPending_ = false;
};

} // namespace notex::ui
