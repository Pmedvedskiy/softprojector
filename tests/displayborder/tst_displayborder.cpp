// The full screen display window keeps a border, which stops Windows from
// blanking the other monitor, but the border must lie outside the monitor:
// the picture fills the screen and no frame shows on the projector.

#include <QtTest>
#include <QQuickWindow>
#include <QScreen>

#include "displayborder.hpp"
#include "projectordisplayscreen.hpp"

#ifdef Q_OS_WIN
#include <qt_windows.h>

namespace {

QRect toQRect(const RECT &r)
{
    return QRect(r.left, r.top, r.right - r.left, r.bottom - r.top);
}

QRect monitorRect(HWND hwnd)
{
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    return toQRect(mi.rcMonitor);
}

QRect windowRect(HWND hwnd)
{
    RECT r = {};
    GetWindowRect(hwnd, &r);
    return toQRect(r);
}

// The client area, which holds the picture, in screen coordinates.
QRect clientRect(HWND hwnd)
{
    RECT r = {};
    POINT origin = {};
    GetClientRect(hwnd, &r);
    ClientToScreen(hwnd, &origin);
    return toQRect(r).translated(origin.x, origin.y);
}

} // namespace
#endif

class DisplayBorderTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void rule_data();
    void rule();
    void otherBorderWidths();
    void borderStaysOutsideTheMonitor();

private:
    void check(ProjectorDisplayScreen *screen, const char *action);
};

void DisplayBorderTest::initTestCase()
{
    // Neither the build runner nor the offscreen platform has a usable OpenGL,
    // and the border does not depend on it.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
}

void DisplayBorderTest::rule_data()
{
    QTest::addColumn<QRect>("requested");
    QTest::addColumn<QRect>("expected");
    const QRect tv(1920, 0, 1280, 720);                  // the monitor in every row
    QTest::newRow("exactly the monitor") << tv << QRect(1919, -1, 1282, 722);
    QTest::newRow("already enlarged") << QRect(1919, -1, 1282, 722) << QRect(1919, -1, 1282, 722);
    // Qt rounds when it converts a scaled size, up or down.
    QTest::newRow("rounded up, enlarged") << QRect(1919, -1, 1283, 722) << QRect(1919, -1, 1282, 722);
    QTest::newRow("rounded down, enlarged") << QRect(1919, -1, 1281, 721) << QRect(1919, -1, 1282, 722);
    QTest::newRow("rounded down") << QRect(1920, 0, 1279, 719) << QRect(1919, -1, 1282, 722);
    QTest::newRow("other size") << QRect(1920, 0, 800, 600) << QRect(1920, 0, 800, 600);
    QTest::newRow("same size elsewhere") << QRect(0, 0, 1280, 720) << QRect(0, 0, 1280, 720);
}

void DisplayBorderTest::rule()
{
    QFETCH(QRect, requested);
    QFETCH(QRect, expected);
    QCOMPARE(withBorderOutside(requested, QRect(1920, 0, 1280, 720), 1), expected);
}

void DisplayBorderTest::otherBorderWidths()
{
    const QRect tv(1920, 0, 1280, 720);
    QCOMPARE(withBorderOutside(tv, tv, 2), QRect(1918, -2, 1284, 724));
    // No monitor found: nothing to grow.
    QCOMPARE(withBorderOutside(QRect(), QRect(), 1), QRect());
}

void DisplayBorderTest::borderStaysOutsideTheMonitor()
{
    // Not deleted, only hidden at the end: this test is about the live window.
    ProjectorDisplayScreen *screen = new ProjectorDisplayScreen;
    const QRect monitor = QGuiApplication::primaryScreen()->geometry();

    // The order SoftProjector::positionDisplayWindow() uses.
    screen->setGeometry(monitor);
    screen->resetImGenSize();
    screen->showFullScreen();
    check(screen, "first show");
    if (QTest::currentTestFailed()) return;

    // showDisplayScreen(true) does this while the display is already open.
    screen->showFullScreen();
    check(screen, "shown again while open");
    if (QTest::currentTestFailed()) return;

    // Another display screen chosen in Settings moves the open window.
    screen->setGeometry(monitor.adjusted(100, 100, -200, -200));
    screen->setGeometry(monitor);
    check(screen, "moved while open");
    if (QTest::currentTestFailed()) return;

    screen->hide();
    screen->showFullScreen();
    check(screen, "hidden and shown");
    if (QTest::currentTestFailed()) return;

    // Changing "always on top" in Settings while the display is open makes Qt
    // give the window its title bar back.
    screen->setWindowFlags(Qt::WindowStaysOnTopHint);
    screen->setGeometry(monitor);
    screen->showFullScreen();
    check(screen, "always on top");
    if (QTest::currentTestFailed()) return;

    screen->hide();
}

void DisplayBorderTest::check(ProjectorDisplayScreen *screen, const char *action)
{
    QVERIFY2(QTest::qWaitForWindowExposed(screen), action);

    // The size resetImGenSize() hands to the image generator. With a scale
    // factor the native size need not be a whole number of Qt pixels.
    if (qFuzzyCompare(screen->devicePixelRatio(), qreal(1)))
        QTRY_COMPARE(screen->size(), QGuiApplication::primaryScreen()->size());

#ifdef Q_OS_WIN
    // Read anew every time: the native window may have been replaced.
    const HWND hwnd = reinterpret_cast<HWND>(screen->winId());
    const QRect monitor = monitorRect(hwnd);
    qInfo().nospace() << action << ": style 0x" << Qt::hex
                      << quint32(GetWindowLongPtrW(hwnd, GWL_STYLE)) << Qt::dec
                      << ", monitor " << monitor << ", window " << windowRect(hwnd)
                      << ", client " << clientRect(hwnd)
                      << ", isFullScreen " << screen->isFullScreen();
    QVERIFY2(!monitor.isEmpty(), action);
    QTRY_VERIFY2((GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_BORDER, action);
    QTRY_COMPARE(windowRect(hwnd), monitor.adjusted(-1, -1, 1, 1));
    QTRY_COMPARE(clientRect(hwnd), monitor);
#endif
}

QTEST_MAIN(DisplayBorderTest)
#include "tst_displayborder.moc"
