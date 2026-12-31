#pragma once

#include <QObject>

#include <memory>

class QPainterPath;
class QPushButton;
class QWidget;

namespace notex::ui {

class DocumentTabBar;

// Анимирует визуальные переходы полосы вкладок, не изменяя модель QTabBar.
class TabStripAnimator final : public QObject {
  public:
    TabStripAnimator(QWidget* titleBar, DocumentTabBar* tabBar, QPushButton* newTabButton,
                     QWidget* dragArea, QObject* parent = nullptr);
    ~TabStripAnimator() override;

    void prepare();
    void animateInsertion(int insertedIndex);
    void animateRemoval(int removedIndex);
    void cancel();
    // Блокировка пользовательского создания связана с самой анимацией, а не с таймером.
    [[nodiscard]] bool isOverflowingInsertionActive() const noexcept;
    [[nodiscard]] QPainterPath tabShadowExclusion() const;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace notex::ui
