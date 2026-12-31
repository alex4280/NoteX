#pragma once

#include "ui/corner_radius_settings.h"

#include <QList>
#include <QString>
#include <QToolBar>

class QAction;
class QApplication;
class QEvent;
class QPaintEvent;
class QToolButton;

namespace notex::ui {

// Компактная панель SVG-команд с клавиатурной доступностью и штатным переполнением Qt.
class CommandBar final : public QToolBar {
    Q_OBJECT

  public:
    explicit CommandBar(QWidget* parent = nullptr);

    QToolButton* addCommand(QAction* action, const QString& iconFileName,
                            const QString& buttonObjectName, CornerRadiusRole cornerRadiusRole);
    void addGroupSeparator();
    void refreshCommandIcons();
    void setCommandVisible(QAction* action, bool visible);
    void setCommandOrder(const QStringList& order);
    void applyCornerRadiusSettings(const QApplication& application);
    void applyAppearanceSettings(const QApplication& application);

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

  protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

  private:
    void centerExtensionButton();
    void scheduleGroupSeparatorVisibilityUpdate();
    void updateStyleSheet();
    void configureGroupSeparator(QAction* separator);
    void updateGroupSeparatorVisibility();
    // Порядок сохраняется и для убранных с панели команд, чтобы восстановить их на прежнем месте.
    QList<QAction*> commandOrder_;
    bool separatorVisibilityUpdatePending_ = false;
};

} // namespace notex::ui
