# Tests for the border of the full screen display window: it must lie one pixel
# outside the monitor, so that the picture still fills the whole screen.
# The rule runs everywhere; the checks of the native window compile only on
# Windows and run in .github/workflows/windows-installer.yml.
#
# Build out of source (tests/build is git-ignored):
#   mkdir -p tests/build/displayborder && cd tests/build/displayborder
#   ~/Qt/6.8.3/gcc_64/bin/qmake6 ../../displayborder/displayborder.pro && make
#   QT_QPA_PLATFORM=offscreen ./tst_displayborder

TARGET = tst_displayborder
include(../common.pri)
QT += qml quick multimedia
INCLUDEPATH += $$SP   # for ../3rdparty/headers/qmediaplaylist.h

HEADERS += \
    $$SP/headers/projectordisplayscreen.hpp \
    $$SP/headers/displayborder.hpp \
    $$SP/headers/imagegenerator.hpp \
    $$SP/headers/spimageprovider.hpp \
    $$SP/headers/displaysetting.hpp \
    $$SP/headers/announcement.hpp \
    $$SP/headers/videoinfo.hpp

SOURCES += \
    tst_displayborder.cpp \
    $$SP/sources/projectordisplayscreen.cpp \
    $$SP/sources/imagegenerator.cpp \
    $$SP/sources/spimageprovider.cpp \
    $$SP/sources/displaysetting.cpp \
    $$SP/sources/announcement.cpp \
    $$SP/sources/videoinfo.cpp

FORMS += $$SP/ui/projectordisplayscreen.ui
RESOURCES += $$SP/softprojector.qrc

win32 {
    QT += gui-private
    LIBS += -luser32
    DESTDIR = $$OUT_PWD   # one known place for the workflow
}
