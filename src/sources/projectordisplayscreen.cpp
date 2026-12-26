/***************************************************************************
//
//    softProjector - an open source media projection software
//    Copyright (C) 2017  Vladislav Kobzar
//
//    This program is free software: you can redistribute it and/or modify
//    it under the terms of the GNU General Public License as published by
//    the Free Software Foundation version 3 of the License.
//
//    This program is distributed in the hope that it will be useful,
//    but WITHOUT ANY WARRANTY; without even the implied warranty of
//    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//    GNU General Public License for more details.
//
//    You should have received a copy of the GNU General Public License
//    along with this program.  If not, see <http://www.gnu.org/licenses/>.
//
***************************************************************************/

#include "../3rdparty/headers/qmediaplaylist.h"
#include "../headers/projectordisplayscreen.hpp"
#include "../headers/displaydrawing.hpp"
#include "../headers/displaylog.hpp"
#include "ui_projectordisplayscreen.h"
#include <QMessageBox>
#ifdef Q_OS_WIN
#include <qpa/qplatformwindow_p.h>
#include <qt_windows.h>
#endif


ProjectorDisplayScreen::ProjectorDisplayScreen(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::ProjectorDisplayScreen)
{
    ui->setupUi(this);
    dispView = new QQuickView;
    imProvider = new SpImageProvider;
    dispView->engine()->addImageProvider(QLatin1String("improvider"),imProvider);
    QWidget *w = QWidget::createWindowContainer(dispView,this);
    dispView->setSource(QUrl("qrc:/qml/qml/DisplayArea.qml"));
    ui->verticalLayout->addWidget(w);

    // Until the first picture is drawn the window shows its own background,
    // which is white or light gray by default: a flash on the projector.
    QPalette black = palette();
    black.setColor(QPalette::Window, Qt::black);
    setPalette(black);
    dispView->setColor(Qt::black);
    dispView->installEventFilter(this);

    // Without this Qt ends the program when it cannot draw. Queued, because the
    // message box must not open in the middle of drawing.
    connect(dispView, &QQuickWindow::sceneGraphError, this, &ProjectorDisplayScreen::cannotDraw, Qt::QueuedConnection);

    // Create Display object for retriaving signals back from the display screen
    QObject *dispObj = dispView->rootObject();
    connect(dispObj,SIGNAL(exitClicked()),this,SLOT(exitSlideClicked()));
    connect(dispObj,SIGNAL(nextClicked()),this,SLOT(nextSlideClicked()));
    connect(dispObj,SIGNAL(prevClicked()),this,SLOT(prevSlideClicked()));

    // Connect Media Player objects
    connect(dispObj,SIGNAL(positionChanged(int)),this,SLOT(videoPositionChanged(int)));
    connect(dispObj,SIGNAL(durationChanged(int)),this,SLOT(videoDurationChanged(int)));
    connect(dispObj,SIGNAL(playbackStateChanged(int)),this,SLOT(videoPlaybackStateChanged(int)));
    connect(dispObj,SIGNAL(playbackStopped()),this,SLOT(playbackStopped()));

    backImSwitch1 = backImSwitch2 = textImSwitch1 = textImSwitch2 = false;
    back1to2 = text1to2 = isNewBack = true;
    m_color.setRgb(0,0,0,0);// = QColor(QColor::black());
}

ProjectorDisplayScreen::~ProjectorDisplayScreen()
{
    delete dispView;
    delete ui;
}

void ProjectorDisplayScreen::resetImGenSize()
{
    imGen.setScreenSize(this->size());
}

void ProjectorDisplayScreen::setBackPixmap(QPixmap p, int fillMode)
{
    // fill mode -->>  0 = Strech, 1 = keep aspect, 2 = keep aspect by expanding

    if(back.cacheKey() == p.cacheKey())
    {
        isNewBack = false;
        return;
    }
    back = p;
    isNewBack = true;

    switch(fillMode)
    {
    case 0:
        p = p.scaled(imGen.getScreenSize(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        break;
    case 1:
        p = p.scaled(imGen.getScreenSize(),Qt::KeepAspectRatio,Qt::SmoothTransformation);
        break;
    case 2:
        p = p.scaled(imGen.getScreenSize(),Qt::KeepAspectRatioByExpanding,Qt::SmoothTransformation);
        break;
    default:
        // Do No Scaling/resizing
        break;
    }

    imProvider->setPixMap(p);
    back1to2 = (!back1to2);

    QObject *item1 = dispView->rootObject()->findChild<QObject*>("backImage1");
    QObject *item2 = dispView->rootObject()->findChild<QObject*>("backImage2");
    if(item1 && item2)
    {
        if(back1to2)
        {
            backImSwitch2 = (!backImSwitch2);
            if(backImSwitch2)
                item2->setProperty("source","image://improvider/imB2a");
            else
                item2->setProperty("source","image://improvider/imB2b");

            if(p.height()<imGen.height())
                item2->setProperty("y",(imGen.height()-p.height())/2);
            else
                item2->setProperty("y",0);
            if(p.width()<imGen.width())
                item2->setProperty("x",(imGen.width()-p.width())/2);
            else
                item2->setProperty("x",0);
        }
        else
        {
            backImSwitch1 = (!backImSwitch1);
            if(backImSwitch1)
                item1->setProperty("source","image://improvider/imB1a");
            else
                item1->setProperty("source","image://improvider/imB1b");
            if(p.height()<imGen.height())
                item1->setProperty("y",(imGen.height()-p.height())/2);
            else
                item1->setProperty("y",0);
            if(p.width()<imGen.width())
                item1->setProperty("x",(imGen.width()-p.width())/2);
            else
                item1->setProperty("x",0);
        }
    }
}

void ProjectorDisplayScreen::setBackPixmap(QPixmap p, QColor c)
{
    if(backType == 0)
        setBackPixmap(imGen.generateColorImage(c),0);
    else if(backType == 1)
        setBackPixmap(p,0);
    else if(backType ==2)
        setBackPixmap(imGen.generateEmptyImage(),0);
}

void ProjectorDisplayScreen::setTextPixmap(QPixmap p)
{
    imProvider->setPixMap(p);
    text1to2 = (!text1to2);

    QObject *item1 = dispView->rootObject()->findChild<QObject*>("textImage1");
    QObject *item2 = dispView->rootObject()->findChild<QObject*>("textImage2");
    if(item1 && item2)
    {
        if(text1to2)
        {
            textImSwitch2 = (!textImSwitch2);
            if(textImSwitch2)
                item2->setProperty("source","image://improvider/imT2a");
            else
                item2->setProperty("source","image://improvider/imT2b");
        }
        else
        {
            textImSwitch1 = (!textImSwitch1);
            if(textImSwitch1)
                item1->setProperty("source","image://improvider/imT1a");
            else
                item1->setProperty("source","image://improvider/imT1b");
        }
    }
}

void ProjectorDisplayScreen::setBackVideo(QString path)
{
    QObject *item = dispView->rootObject()->findChild<QObject*>("player");
    QObject *item2 = dispView->rootObject()->findChild<QObject*>("vidOut");

    setVideoSource(item,path);
    item->setProperty("volume",0.0);
    item->setProperty("loops",QMediaPlaylist::Loop);
    item2->setProperty("fillMode",Qt::IgnoreAspectRatio);
}

void ProjectorDisplayScreen::setVideoSource(QObject* playerObject, QUrl path)
{
//#if  (defined(Q_OS_UNIX))
//    // Prefix "file://" to the file name only for Unix like systems.
//    path = "file://" + path;
//#endif
//    playerObject->setProperty("source",path);
    playerObject->setProperty("source",path.toString());
}

void ProjectorDisplayScreen::updateScreen()
{
    QObject *root = dispView->rootObject();
    QMetaObject::invokeMethod(root,"stopTransitions");
    //    QString tranType = "seq";

    // if background is a video, play video, else stop it.
    if(backType == B_VIDEO)
    {
        QMetaObject::invokeMethod(root,"playVideo");
    }
    else
    {
        QMetaObject::invokeMethod(root,"stopVideo");
    }

    if(text1to2 && back1to2)
    {
        if(isNewBack)
            QMetaObject::invokeMethod(root,"transitionBack1to2",Q_ARG(QVariant,tranType));
        QMetaObject::invokeMethod(root,"transitionText1to2",Q_ARG(QVariant,tranType));
    }
    else if(text1to2 && (!back1to2))
    {
        if(isNewBack)
            QMetaObject::invokeMethod(root,"transitionBack2to1",Q_ARG(QVariant,tranType));
        QMetaObject::invokeMethod(root,"transitionText1to2",Q_ARG(QVariant,tranType));
    }
    else if((!text1to2) && back1to2)
    {
        if(isNewBack)
            QMetaObject::invokeMethod(root,"transitionBack1to2",Q_ARG(QVariant,tranType));
        QMetaObject::invokeMethod(root,"transitionText2to1",Q_ARG(QVariant,tranType));
    }
    else
    {
        if(isNewBack)
            QMetaObject::invokeMethod(root,"transitionBack2to1",Q_ARG(QVariant,tranType));
        QMetaObject::invokeMethod(root,"transitionText2to1",Q_ARG(QVariant,tranType));
    }
}

void ProjectorDisplayScreen::exitSlideClicked()
{
    emit exitSlide();
}

void ProjectorDisplayScreen::nextSlideClicked()
{
    emit nextSlide();
}

void ProjectorDisplayScreen::prevSlideClicked()
{
    emit prevSlide();
}

void ProjectorDisplayScreen::videoPositionChanged(int position)
{
    emit videoPositionChanged((qint64)position);
}

void ProjectorDisplayScreen::videoDurationChanged(int duration)
{
    emit videoDurationChanged((qint64)duration);
}

void ProjectorDisplayScreen::videoPlaybackStateChanged(int state)
{
    emit videoPlaybackStateChanged((QMediaPlayer::PlaybackState)state);
}

void ProjectorDisplayScreen::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    log("opening");
    // Only the first picture is logged. It is drawn on another thread.
    connect(dispView, &QQuickWindow::frameSwapped, this, &ProjectorDisplayScreen::frameShown,
            Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection | Qt::UniqueConnection));
#ifdef Q_OS_WIN
    // Keep a WS_BORDER style on the full screen display window. The window is
    // as large as its monitor, so the picture inside the border is one pixel
    // smaller on every side and never covers the monitor: with every version
    // where it did, the main monitor of the church PC went black for a moment
    // (LESSONS.md, "the picture must not cover the whole monitor").
    // nativeEvent() paints the border black, so it is not seen.
    // Set at every show, because the native window can be a new one.
    QWindow *w = windowHandle();
    auto *ww = w ? w->nativeInterface<QNativeInterface::Private::QWindowsWindow>() : nullptr;
    if(!ww)
        return;
    ww->setHasBorderInFullScreen(true);
    if(!isFullScreen())
        return;

    // After setWindowFlags() on an open display Qt still counts the window as
    // full screen, but has given it the style of a normal window with a title
    // bar. Put back the style Qt uses for full screen.
    const HWND hwnd = reinterpret_cast<HWND>(w->winId());
    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if((style & WS_CAPTION) != WS_BORDER)
        SetWindowLongPtrW(hwnd, GWL_STYLE, (style & (WS_VISIBLE | WS_SYSMENU))
                          | WS_POPUP | WS_BORDER | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);

    // Qt made the window full screen before this event, without the border.
    // SWP_FRAMECHANGED makes Windows take the border out of the picture area.
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    if(GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi))
        SetWindowPos(hwnd, nullptr, mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#endif
}

bool ProjectorDisplayScreen::eventFilter(QObject *watched, QEvent *event)
{
    // The first time the picture window opens, Windows shows it white until the
    // graphics card is ready to draw, about a tenth of a second. Fill it black
    // before that starts. Once is enough: later it opens with its last picture.
    if(watched == dispView && event->type() == QEvent::Expose && dispView->isExposed())
    {
        dispView->removeEventFilter(this);
#ifdef Q_OS_WIN
        const HWND hwnd = reinterpret_cast<HWND>(dispView->winId());
        RECT all = {};
        GetClientRect(hwnd, &all);
        if(HDC dc = GetDC(hwnd))
        {
            FillRect(dc, &all, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            ReleaseDC(hwnd, dc);
            GdiFlush();
        }
#endif
    }
    return QWidget::eventFilter(watched, event);
}

void ProjectorDisplayScreen::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    log("closed");
}

void ProjectorDisplayScreen::frameShown()
{
    log("first picture, drawn with "
        + DisplayDrawing::apiName(dispView->rendererInterface()->graphicsApi()));
}

// A choice in Settings that this PC cannot do must not stay for the next start.
void ProjectorDisplayScreen::cannotDraw(QQuickWindow::SceneGraphError, const QString &error)
{
    log("cannot draw: " + error);
    hide(); // it may be on top of the message, and it shows nothing

    // Qt reports it again at every try. By then another choice may be saved.
    static bool told = false;
    if(told)
        return;
    told = true;
    DisplayDrawing::setChoice(DisplayDrawing::choices().first());
    QMessageBox::warning(nullptr, "SoftProjector",
                         tr("The display cannot be drawn on this computer. It is set back to Standard "
                            "in Settings. Re-launch SoftProjector."));
}

void ProjectorDisplayScreen::log(const QString &what)
{
    DisplayLog::write(objectName() + ": " + what);
}

#ifdef Q_OS_WIN
// Fill everything outside the picture area, which is only the border, black.
static void paintBorderBlack(HWND hwnd)
{
    RECT window = {}, picture = {};
    POINT origin = {};
    GetWindowRect(hwnd, &window);
    GetClientRect(hwnd, &picture);
    ClientToScreen(hwnd, &origin);
    OffsetRect(&picture, origin.x - window.left, origin.y - window.top);
    OffsetRect(&window, -window.left, -window.top);
    if(HDC dc = GetWindowDC(hwnd))
    {
        ExcludeClipRect(dc, picture.left, picture.top, picture.right, picture.bottom);
        FillRect(dc, &window, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        ReleaseDC(hwnd, dc);
    }
}

// Whether the rectangle is meant to cover the monitor: exactly, with the border
// outside it, or a few pixels off, because Qt rounds a size at a scale such as 1.5.
static bool isAboutTheMonitor(const WINDOWPOS &pos, const RECT &monitor)
{
    const int slack = 4;
    return qAbs(pos.x - monitor.left) <= slack && qAbs(pos.y - monitor.top) <= slack
            && qAbs(pos.x + pos.cx - monitor.right) <= slack
            && qAbs(pos.y + pos.cy - monitor.bottom) <= slack;
}

bool ProjectorDisplayScreen::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    const MSG *msg = static_cast<const MSG *>(message);
    // A border without a caption: only the full screen window has that.
    const bool bordered = (GetWindowLongPtrW(msg->hwnd, GWL_STYLE) & WS_CAPTION) == WS_BORDER;
    switch(msg->message)
    {
    case WM_NCPAINT:
        if(!bordered)
            break;
        paintBorderBlack(msg->hwnd);
        *result = 0;
        return true;
    case WM_NCACTIVATE:
        if(!bordered)
            break;
        // -1 tells Windows not to paint its own gray border over ours.
        *result = DefWindowProcW(msg->hwnd, WM_NCACTIVATE, msg->wParam, -1);
        return true;
    case WM_WINDOWPOSCHANGING:
    {
        // setGeometry() on an open display, as when Settings moves it to another
        // monitor, asks for the picture to cover the monitor and puts the border
        // around it. Keep the window itself exactly as large as the monitor.
        auto *pos = reinterpret_cast<WINDOWPOS *>(msg->lParam);
        if(!bordered || (pos->flags & (SWP_NOMOVE | SWP_NOSIZE)))
            break;
        const RECT asked = { pos->x, pos->y, pos->x + pos->cx, pos->y + pos->cy };
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        if(GetMonitorInfoW(MonitorFromRect(&asked, MONITOR_DEFAULTTONEAREST), &mi)
                && isAboutTheMonitor(*pos, mi.rcMonitor))
        {
            pos->x = mi.rcMonitor.left;
            pos->y = mi.rcMonitor.top;
            pos->cx = mi.rcMonitor.right - mi.rcMonitor.left;
            pos->cy = mi.rcMonitor.bottom - mi.rcMonitor.top;
        }
        break;
    }
    case WM_WINDOWPOSCHANGED:
    {
        const auto *pos = reinterpret_cast<const WINDOWPOS *>(msg->lParam);
        log(QString("window at %1,%2 size %3x%4%5%6")
            .arg(pos->x).arg(pos->y).arg(pos->cx).arg(pos->cy)
            .arg(pos->flags & SWP_SHOWWINDOW ? " shown" : "",
                 pos->flags & SWP_HIDEWINDOW ? " hidden" : ""));
        break;
    }
    case WM_DISPLAYCHANGE:
        log("Windows reports a changed screen mode");
        break;
    default:
        break;
    }
    return QWidget::nativeEvent(eventType, message, result); // Qt handles the message too
}
#endif

void ProjectorDisplayScreen::keyReleaseEvent(QKeyEvent *event)
{
    // Will get called when a key is released
    int key = event->key();
    if(key == Qt::Key_Left)
        emit prevSlide();
    else if(key == Qt::Key_Up)
        emit prevSlide();
    else if(key == Qt::Key_PageUp)
        emit prevSlide();
    else if(key == Qt::Key_Back)
        emit prevSlide();
    else if(key == Qt::Key_Right)
        emit nextSlide();
    else if(key == Qt::Key_Down)
        emit nextSlide();
    else if(key == Qt::Key_PageDown)
        emit nextSlide();
    else if(key == Qt::Key_Forward)
        emit nextSlide();
    else if(key == Qt::Key_Enter)
        emit nextSlide();
    else if(key == Qt::Key_Return)
        emit nextSlide();
    else if(key == Qt::Key_Escape)
        emit exitSlide();
    else
        QWidget::keyReleaseEvent(event);
}

void ProjectorDisplayScreen::renderNotText()
{
    setTextPixmap(imGen.generateEmptyImage());
    updateScreen();
}

void ProjectorDisplayScreen::renderPassiveText(QPixmap &back, bool useBack)
{
    setTextPixmap(imGen.generateEmptyImage());
    if(useBack)
    {
        backType = B_PICTURE;
        setBackPixmap(back,0);
    }
    else
    {
        backType = B_NONE;
        setBackPixmap(imGen.generateColorImage(m_color),0);
    }

    updateScreen();
}

void ProjectorDisplayScreen::renderBibleText(Verse bVerse, BibleSettings &bSets)
{
    // TODO: This is temporary until database is fixed
    if(bSets.useFading)
    {
        tranType = TR_FADE;
    }
    else
    {
        tranType = TR_NONE;
    }

    if(bSets.useBackground)
    {
        setBackPixmap(bSets.backgroundPix,0);
        backType = B_PICTURE;
    }
    else
    {
        setBackPixmap(imGen.generateColorImage(m_color),0);
        backType = B_NONE;
    }

    //tranType = bSets.transitionType;
    //backType = bSets.backgroundType;
    setTextPixmap(imGen.generateBibleImage(bVerse,bSets));
    //setBackPixmap(bSets.backgroundPix,bSets.backgroundColor);
    //if(backType ==2)
    //{
    //    setVideoSource(bSets.backgroundVideoPath);
    //}

    updateScreen();
}

void ProjectorDisplayScreen::renderSongText(Stanza stanza, SongSettings &sSets)
{
    // TODO: This is temporary until database is fixed
    if(sSets.useFading)
    {
        tranType = TR_FADE;
    }
    else
    {
        tranType = TR_NONE;
    }

    if(sSets.useBackground)
    {
        setBackPixmap(sSets.backgroundPix,0);
        backType = B_PICTURE;
    }
    else
    {
        setBackPixmap(imGen.generateColorImage(m_color),0);
        backType = B_NONE;
    }

    setTextPixmap(imGen.generateSongImage(stanza,sSets));
    //if(sSets.backgroundType == 1)
    //    setBackPixmap(sSets.backgroundPix,0);
    //else
    //    setBackPixmap(imGen.generateColorImage(m_color),0);
    //tranType = sSets.transitionType;
    updateScreen();
}

void ProjectorDisplayScreen::renderAnnounceText(AnnounceSlide announce, TextSettings &aSets)
{
    // TODO: This is temporary until database is fixed
    if(aSets.useFading)
    {
        tranType = TR_FADE;
    }
    else
    {
        tranType = TR_NONE;
    }

    if(aSets.useBackground)
    {
        setBackPixmap(aSets.backgroundPix,0);
        backType = B_PICTURE;
    }
    else
    {
        setBackPixmap(imGen.generateColorImage(m_color),0);
        backType = B_NONE;
    }

    setTextPixmap(imGen.generateAnnounceImage(announce,aSets));
    //if(aSets.transitionType == 1)
    //    setBackPixmap(aSets.backgroundPix,0);
    //else
    //    setBackPixmap(imGen.generateColorImage(m_color),0);
    //tranType = aSets.transitionType;
    updateScreen();
}

void ProjectorDisplayScreen::renderSlideShow(QPixmap slide, SlideShowSettings &ssSets)
{
    tranType = TR_FADE;

    bool expand;
    if(slide.width()<imGen.width() && slide.height()<imGen.height())
        expand = ssSets.expandSmall;
    else
        expand = true;

    setTextPixmap(imGen.generateEmptyImage());
    if(expand)
        setBackPixmap(slide,ssSets.fitType +1);
    else
        setBackPixmap(slide,3);
    updateScreen();

}

void ProjectorDisplayScreen::renderVideo(VideoInfo videoDetails)
{
    backType = B_VIDEO;
    setTextPixmap(imGen.generateEmptyImage());
    setBackPixmap(imGen.generateColorImage(m_color),0);
    QObject *root = dispView->rootObject();
    QObject *item = root->findChild<QObject*>("player");
    QObject *item2 = root->findChild<QObject*>("vidOut");

    setVideoSource(item,videoDetails.filePath);

    item->setProperty("volume",1.0);
    item->setProperty("loops",QMediaPlaylist::CurrentItemOnce);
    item2->setProperty("fillMode",Qt::KeepAspectRatio);

    updateScreen();
}

void ProjectorDisplayScreen::playVideo()
{
    QObject *root = dispView->rootObject();
    QMetaObject::invokeMethod(root,"playVideo");
}

void ProjectorDisplayScreen::pauseVideo()
{
    QObject *root = dispView->rootObject();
    QMetaObject::invokeMethod(root,"pauseVideo");
}

void ProjectorDisplayScreen::stopVideo()
{
    QObject *root = dispView->rootObject();
    QMetaObject::invokeMethod(root,"stopVideo");
}

void ProjectorDisplayScreen::playbackStopped()
{
    emit videoStopped();
}

void ProjectorDisplayScreen::setVideoVolume(int level)
{
    float vol = 1.0*level/100;
    QObject *root = dispView->rootObject();
    QMetaObject::invokeMethod(root,"setVideoVolume",Q_ARG(QVariant,vol));
}

void ProjectorDisplayScreen::setVideoMuted(bool muted)
{
    QObject *root = dispView->rootObject();
    QMetaObject::invokeMethod(root,"setVideoVolume",Q_ARG(QVariant,(!muted)));
}

void ProjectorDisplayScreen::setVideoPosition(qint64 position)
{
    QObject *root = dispView->rootObject();
    QMetaObject::invokeMethod(root,"setVideoPosition",Q_ARG(QVariant,position));
}

void ProjectorDisplayScreen::positionControls(DisplayControlsSettings &dSettings)
{
    //mySettings = dSettings;

    // set icon size
    int buttonSize(dSettings.buttonSize);
    if(buttonSize == 0)
        buttonSize = 16;
    else if(buttonSize == 1)
        buttonSize = 24;
    else if(buttonSize == 2)
        buttonSize = 32;
    else if(buttonSize == 3)
        buttonSize = 48;
    else if(buttonSize == 4)
        buttonSize = 64;
    else if(buttonSize == 5)
        buttonSize = 96;
    else
        buttonSize = 48;


    // calculate button position
    int y(this->height()), x(this->width()), margin(20);

    // calculate y position
    if(dSettings.alignmentV==0)//top
        y = margin;
    else if(dSettings.alignmentV==1)//middle
        y = (y-buttonSize)/2;
    else if(dSettings.alignmentV==2)//buttom
        y = y-buttonSize-margin;
    else
        y = y-buttonSize-margin;

    // calculate x position
    int xt((buttonSize*3)+20); //total width of the button group
    if(dSettings.alignmentH==0)
        x = margin;
    else if(dSettings.alignmentH==1)
        x = (x-xt)/2;
    else if (dSettings.alignmentH==2)
        x = x-xt-margin;
    else
        x = (x-xt)/2;

    QObject *root = dispView->rootObject();
    QMetaObject::invokeMethod(root,"positionControls",Q_ARG(QVariant,x),Q_ARG(QVariant,y),Q_ARG(QVariant,buttonSize),Q_ARG(QVariant,dSettings.opacity));

}

void ProjectorDisplayScreen::setControlsVisible(bool visible)
{
    QObject *root = dispView->rootObject();
    QMetaObject::invokeMethod(root,"setControlsVisible",Q_ARG(QVariant,visible));
}
