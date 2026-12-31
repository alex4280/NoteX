#pragma once

#include "ui/main_window.h"

#include <QApplication>
#include <QFont>
#include <QImage>
#include <QPaintEvent>
#include <QRegion>
#include <QTabBar>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// Общие измерения растрового результата и вспомогательные действия UI-тестов.
namespace notex::test {

// При NOTEX_EXPECTED_DPR проверяет реальный DPR окон на всех экранах до запуска набора.
[[nodiscard]] bool verifyExpectedDevicePixelRatio();
QPoint pointInsideTab(QTabBar* tabBar, int index);
void dragTab(QTabBar* tabBar, int from, int to);
// Перед проверяемой командой дожидается освобождения буфера от службы Windows.
// Команда и проверка её результата по-прежнему выполняются один раз.
[[nodiscard]] bool waitForClipboardIdle(int timeoutMs = 3000);
#ifdef Q_OS_WIN
LPARAM screenPointParameter(const QPoint& screenPoint);
LRESULT nativeHitTest(notex::ui::MainWindow& window, const QPoint& screenPoint);
void clickNativeSystemButton(notex::ui::MainWindow& window, QWidget* button);
bool isResizeHit(LRESULT hit);
#endif
int contrastingPixelCount(const QImage& image, const QColor& background);
QRect contrastingPixelBounds(const QImage& image, const QColor& background,
                             int minimumDistance = 120);
QPointF contrastingPixelCentroid(const QImage& image, const QColor& background);

class ApplicationFontRestorer final {
  public:
    ApplicationFontRestorer() : font_(QApplication::font()) {}
    ~ApplicationFontRestorer() { QApplication::setFont(font_); }

  private:
    QFont font_;
};

class PaintRegionRecorder final : public QObject {
  public:
    void clear() {
        paintedRegion_ = {};
        paintCount_ = 0;
        paintedArea_ = 0;
    }

    [[nodiscard]] int paintCount() const noexcept { return paintCount_; }
    [[nodiscard]] const QRegion& paintedRegion() const noexcept { return paintedRegion_; }
    [[nodiscard]] qint64 paintedArea() const noexcept { return paintedArea_; }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        Q_UNUSED(watched)
        if (event->type() == QEvent::Paint) {
            const auto region = static_cast<QPaintEvent*>(event)->region();
            paintedRegion_ |= region;
            for (const auto& rect : region)
                paintedArea_ += qint64(rect.width()) * rect.height();
            ++paintCount_;
        }
        return false;
    }

  private:
    QRegion paintedRegion_;
    int paintCount_ = 0;
    qint64 paintedArea_ = 0;
};

bool usesGrayscaleTextAntialiasing(const QFont& font);

} // namespace notex::test
