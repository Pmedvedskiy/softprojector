// The full screen display window covers its monitor, but the picture inside must
// not (LESSONS.md says why): it stays one pixel smaller on every side, and the
// border around it is black, so no frame shows on the projector.
// Also here: the choice of what draws the display, and the display log.

#include <QtTest>
#include <QQuickWindow>
#include <QScreen>

#include "displaydrawing.hpp"
#include "displaylog.hpp"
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

// The colors on the four edges of the monitor, a sample every few pixels.
QSet<COLORREF> borderColors(const QRect &monitor)
{
    QSet<COLORREF> colors;
    HDC dc = GetDC(nullptr);
    for (int x = monitor.left(); x <= monitor.right(); x += 50)
        colors << GetPixel(dc, x, monitor.top()) << GetPixel(dc, x, monitor.bottom());
    for (int y = monitor.top(); y <= monitor.bottom(); y += 50)
        colors << GetPixel(dc, monitor.left(), y) << GetPixel(dc, monitor.right(), y);
    ReleaseDC(nullptr, dc);
    return colors;
}

} // namespace
#endif

class DisplayBorderTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void drawingChoice();
    void backgroundIsBlack();
    void logTellsWhatHappened();
    void aChoiceThatCannotDrawIsTakenBack();
    void pictureStaysInsideTheMonitor();

private:
    void check(ProjectorDisplayScreen *screen, const char *action);

    QTemporaryDir dir;
};

void DisplayBorderTest::initTestCase()
{
    QVERIFY(dir.isValid());
    // Keeps the settings of the person running the test out of it, where
    // settings are files. On Windows they are in the registry.
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dir.path());

    // Neither the build runner nor the offscreen platform has a usable OpenGL,
    // and the border does not depend on it.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
}

void DisplayBorderTest::cleanupTestCase()
{
    QSettings("SoftProjector", "SoftProjector").remove("displayDrawing");
}

void DisplayBorderTest::drawingChoice()
{
    QSettings("SoftProjector", "SoftProjector").remove("displayDrawing");
    QCOMPARE(DisplayDrawing::choice(), QString("standard"));
#ifdef Q_OS_WIN
    QCOMPARE(DisplayDrawing::graphicsApi(), QSGRendererInterface::Direct3D11);
#endif

    DisplayDrawing::setChoice("opengl");
    QCOMPARE(DisplayDrawing::graphicsApi(), QSGRendererInterface::OpenGL);
    DisplayDrawing::setChoice("software");
    QCOMPARE(DisplayDrawing::graphicsApi(), QSGRendererInterface::Software);

    DisplayDrawing::setChoice("a choice of some later version");
    QCOMPARE(DisplayDrawing::choice(), QString("standard"));
}

// Shown until the first picture is drawn: any other color is a flash.
void DisplayBorderTest::backgroundIsBlack()
{
    ProjectorDisplayScreen *screen = new ProjectorDisplayScreen; // see below
    screen->resize(64, 48);
    QCOMPARE(screen->grab().toImage().pixelColor(32, 24), QColor(Qt::black));
}

void DisplayBorderTest::logTellsWhatHappened()
{
    DisplayLog::write("before start");
    DisplayLog::start(dir.path());

    ProjectorDisplayScreen *screen = new ProjectorDisplayScreen; // see below
    screen->setObjectName("display 1");
    screen->resize(64, 48);
    const auto log = [this] {
        QFile file(dir.filePath("display-log.txt"));
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    };
    for (int time = 1; time <= 2; ++time) {
        screen->show();
        QTRY_COMPARE(log().count("display 1: first picture, drawn with no graphics card"), time);
        screen->hide();
        QCOMPARE(log().count("display 1: opening"), time);
        QCOMPARE(log().count("display 1: closed"), time);
    }
    QVERIFY(log().contains("screen: " + QGuiApplication::primaryScreen()->name()));
    QVERIFY(!log().contains("before start"));
#ifdef Q_OS_WIN
    qInfo().noquote() << "The log on this PC:\n" + log();
    QVERIFY(log().contains("graphics card: "));
#endif
}

void DisplayBorderTest::aChoiceThatCannotDrawIsTakenBack()
{
    ProjectorDisplayScreen *screen = new ProjectorDisplayScreen; // see below
    screen->show();
    QVERIFY(QTest::qWaitForWindowExposed(screen));
    QQuickView *view = nullptr;
    const QWindowList windows = QGuiApplication::allWindows();
    for (QWindow *window : windows) {
        if (window->parent() && window->parent() == screen->windowHandle())
            view = qobject_cast<QQuickView *>(window);
    }
    QVERIFY(view);

    DisplayDrawing::setChoice("opengl");
    int notes = 0;
    QTimer closer;
    connect(&closer, &QTimer::timeout, this, [&notes] {
        if (QWidget *note = QApplication::activeModalWidget()) {
            ++notes;
            note->close();
        }
    });
    closer.start(20);
    emit view->sceneGraphError(QQuickWindow::ContextNotAvailable, "no OpenGL here");
    emit view->sceneGraphError(QQuickWindow::ContextNotAvailable, "no OpenGL here");
    QTRY_COMPARE(DisplayDrawing::choice(), QString("standard"));
    QTRY_COMPARE(notes, 1);
    QVERIFY(screen->isHidden());

    // The next choice stays, also when the old one fails once more.
    DisplayDrawing::setChoice("software");
    emit view->sceneGraphError(QQuickWindow::ContextNotAvailable, "no OpenGL here");
    QTest::qWait(50);
    QCOMPARE(DisplayDrawing::choice(), QString("software"));
    QCOMPARE(notes, 1);
}

void DisplayBorderTest::pictureStaysInsideTheMonitor()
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

    // With a scale factor the native size need not be a whole number of Qt
    // pixels. The size is that of the picture, without the border.
    if (qFuzzyCompare(screen->devicePixelRatio(), qreal(1))) {
        QSize size = QGuiApplication::primaryScreen()->size();
#ifdef Q_OS_WIN
        size -= QSize(2, 2);
#endif
        QTRY_COMPARE(screen->size(), size);
    }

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
    QTRY_COMPARE(windowRect(hwnd), monitor);
    QTRY_COMPARE(clientRect(hwnd), monitor.adjusted(1, 1, -1, -1));
    // The border as it is seen, active and not.
    QTRY_COMPARE(borderColors(monitor), QSet<COLORREF>{RGB(0, 0, 0)});
    SendMessageW(hwnd, WM_NCACTIVATE, FALSE, 0);
    QTest::qWait(50);
    QCOMPARE(borderColors(monitor), QSet<COLORREF>{RGB(0, 0, 0)});
#endif
}

QTEST_MAIN(DisplayBorderTest)
#include "tst_displayborder.moc"
