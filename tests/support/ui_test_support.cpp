#include "support/ui_test_support.h"

#include <QElapsedTimer>
#include <QScreen>
#include <QWindow>
#include <QtTest>

#ifdef Q_OS_WIN
#include <windowsx.h>
#endif

namespace notex::test {

bool verifyExpectedDevicePixelRatio() {
    if (!qEnvironmentVariableIsSet("NOTEX_EXPECTED_DPR"))
        return true;
    bool valid = false;
    const qreal expected = qEnvironmentVariable("NOTEX_EXPECTED_DPR").toDouble(&valid);
    if (!valid || !(expected > 0)) {
        qWarning("NOTEX_EXPECTED_DPR must be a positive number");
        return false;
    }
    for (QScreen* screen : QGuiApplication::screens()) {
        QWindow probe;
        probe.setScreen(screen);
        probe.create();
        const qreal actual = probe.devicePixelRatio();
        qInfo() << "TEXT_GEOMETRY_DPR" << screen->name() << "expected" << expected << "actual"
                << actual;
        if (qAbs(actual - expected) > 0.01)
            return false;
    }
    return !QGuiApplication::screens().isEmpty();
}

bool waitForClipboardIdle(const int timeoutMs) {
#ifdef Q_OS_WIN
    QElapsedTimer elapsed, quiet;
    elapsed.start();
    quiet.start();
    while (elapsed.elapsed() < timeoutMs) {
        const bool available = OpenClipboard(nullptr) != FALSE;
        if (available)
            CloseClipboard();
        else
            quiet.restart();
        // Служба истории начинает чтение не сразу после изменения буфера.
        // Нужен непрерывный спокойный интервал, а не единственная успешная проба.
        if (available && quiet.elapsed() >= 300)
            return true;
        QTest::qWait(10);
    }
    return false;
#else
    Q_UNUSED(timeoutMs)
    return true;
#endif
}

QPoint pointInsideTab(QTabBar* tabBar, const int index) {
    int firstX = -1;
    int lastX = -1;
    const int y = tabBar->height() / 2;
    for (int x = 0; x < tabBar->width(); ++x) {
        if (tabBar->tabAt(QPoint(x, y)) == index) {
            firstX = firstX < 0 ? x : firstX;
            lastX = x;
        }
    }
    return firstX >= 0 ? QPoint((firstX + lastX) / 2, y) : QPoint();
}

void dragTab(QTabBar* tabBar, const int from, const int to) {
    const QPoint start = pointInsideTab(tabBar, from);
    const QPoint finish = pointInsideTab(tabBar, to);
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(tabBar, (start + finish) / 2, 50);
    QTest::mouseMove(tabBar, finish, 50);
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, finish);
    QCoreApplication::processEvents();
}

#ifdef Q_OS_WIN
LPARAM screenPointParameter(const QPoint& screenPoint) {
    return MAKELPARAM(static_cast<short>(screenPoint.x()), static_cast<short>(screenPoint.y()));
}

LRESULT nativeHitTest(notex::ui::MainWindow& window, const QPoint& screenPoint) {
    const HWND handle = reinterpret_cast<HWND>(window.winId());
    return SendMessageW(handle, WM_NCHITTEST, 0, screenPointParameter(screenPoint));
}

void clickNativeSystemButton(notex::ui::MainWindow& window, QWidget* button) {
    const HWND handle = reinterpret_cast<HWND>(window.winId());
    const QPoint screenPoint = button->mapToGlobal(button->rect().center());
    const LRESULT hit = nativeHitTest(window, screenPoint);
    POINT clientPoint{screenPoint.x(), screenPoint.y()};
    QVERIFY(ScreenToClient(handle, &clientPoint) != FALSE);
    const LPARAM clientParameter =
        MAKELPARAM(static_cast<short>(clientPoint.x), static_cast<short>(clientPoint.y));
    if (hit == HTCLIENT) {
        SendMessageW(handle, WM_LBUTTONDOWN, MK_LBUTTON, clientParameter);
    } else {
        SendMessageW(handle, WM_NCLBUTTONDOWN, static_cast<WPARAM>(hit),
                     screenPointParameter(screenPoint));
    }
    SendMessageW(handle, WM_LBUTTONUP, 0, clientParameter);
}

bool isResizeHit(const LRESULT hit) {
    return hit == HTLEFT || hit == HTRIGHT || hit == HTTOP || hit == HTBOTTOM || hit == HTTOPLEFT ||
           hit == HTTOPRIGHT || hit == HTBOTTOMLEFT || hit == HTBOTTOMRIGHT;
}
#endif

int contrastingPixelCount(const QImage& image, const QColor& background) {
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor color = image.pixelColor(x, y);
            if (color.alpha() < 64) {
                continue;
            }
            const int distance = qAbs(color.red() - background.red()) +
                                 qAbs(color.green() - background.green()) +
                                 qAbs(color.blue() - background.blue());
            count += distance >= 120 ? 1 : 0;
        }
    }
    return count;
}

QRect contrastingPixelBounds(const QImage& image, const QColor& background,
                             const int minimumDistance) {
    QRect bounds;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor color = image.pixelColor(x, y);
            const int distance =
                qAbs(color.red() - background.red()) + qAbs(color.green() - background.green()) +
                qAbs(color.blue() - background.blue()) + qAbs(color.alpha() - background.alpha());
            if (distance >= minimumDistance) {
                bounds |= QRect(x, y, 1, 1);
            }
        }
    }
    return bounds;
}

QPointF contrastingPixelCentroid(const QImage& image, const QColor& background) {
    QPointF sum;
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor color = image.pixelColor(x, y);
            const int distance =
                qAbs(color.red() - background.red()) + qAbs(color.green() - background.green()) +
                qAbs(color.blue() - background.blue()) + qAbs(color.alpha() - background.alpha());
            if (distance >= 120) {
                sum += QPointF(x + 0.5, y + 0.5);
                ++count;
            }
        }
    }
    return count > 0 ? sum / count : QPointF(-1.0, -1.0);
}

bool usesGrayscaleTextAntialiasing(const QFont& font) {
    const int styleStrategy = static_cast<int>(font.styleStrategy());
    return (styleStrategy & static_cast<int>(QFont::PreferAntialias)) != 0 &&
           (styleStrategy & static_cast<int>(QFont::NoSubpixelAntialias)) != 0 &&
           (styleStrategy & static_cast<int>(QFont::NoAntialias)) == 0;
}

} // namespace notex::test
