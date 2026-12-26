# Tests for the song search box and the song title filter: the real SongWidget
# and SongProxyModel, run headless against an in-memory SQLite songbook.
#
# Build out of source (tests/build is git-ignored):
#   mkdir -p tests/build/songsearch && cd tests/build/songsearch
#   ~/Qt/6.8.3/gcc_64/bin/qmake6 ../../songsearch/songsearch.pro && make
#   QT_QPA_PLATFORM=offscreen ./tst_songsearch

TARGET = tst_songsearch
include(../common.pri)
QT += printsupport
SOURCES += tst_songsearch.cpp

# What SongWidget links against, on top of common.pri.
HEADERS += \
    $$SP/headers/songwidget.hpp \
    $$SP/headers/songcounter.hpp \
    $$SP/headers/editwidget.hpp \
    $$SP/headers/addsongbookdialog.hpp \
    $$SP/headers/printpreviewdialog.hpp \
    $$SP/headers/announcewidget.hpp \
    $$SP/headers/editannouncementdialog.hpp \
    $$SP/headers/announcement.hpp \
    $$SP/headers/schedule.hpp \
    $$SP/headers/slideshow.hpp \
    $$SP/headers/videoinfo.hpp

SOURCES += \
    $$SP/sources/songwidget.cpp \
    $$SP/sources/songcounter.cpp \
    $$SP/sources/editwidget.cpp \
    $$SP/sources/addsongbookdialog.cpp \
    $$SP/sources/printpreviewdialog.cpp \
    $$SP/sources/announcewidget.cpp \
    $$SP/sources/editannouncementdialog.cpp \
    $$SP/sources/announcement.cpp \
    $$SP/sources/schedule.cpp \
    $$SP/sources/slideshow.cpp \
    $$SP/sources/videoinfo.cpp

FORMS += \
    $$SP/ui/songwidget.ui \
    $$SP/ui/songcounter.ui \
    $$SP/ui/editwidget.ui \
    $$SP/ui/addsongbookdialog.ui \
    $$SP/ui/printpreviewdialog.ui \
    $$SP/ui/announcewidget.ui \
    $$SP/ui/editannouncementdialog.ui
