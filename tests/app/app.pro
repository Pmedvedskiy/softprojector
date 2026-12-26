# Tests that need the whole program: the real main window, the picture the
# projector gets, saving and opening a schedule file, and the Settings dialog.
# The source list comes from src/softProjector.pro, so it cannot fall behind.
#
# Build out of source (tests/build is git-ignored):
#   mkdir -p tests/build/app && cd tests/build/app
#   ~/Qt/6.8.3/gcc_64/bin/qmake6 ../../app/app.pro && make -j8
#   QT_QPA_PLATFORM=offscreen ./tst_app

TARGET = tst_app
QT += core gui widgets network sql qml quick printsupport multimedia multimediawidgets testlib
CONFIG += console testcase
CONFIG -= app_bundle

SP = $$PWD/../../src
INCLUDEPATH += $$SP $$SP/headers

APP_SOURCES = $$fromfile($$SP/softProjector.pro, SOURCES)
APP_SOURCES -= sources/main.cpp   # the test includes it, for the database tables
for(f, APP_SOURCES): SOURCES += $$SP/$$f
APP_HEADERS = $$fromfile($$SP/softProjector.pro, HEADERS)
for(f, APP_HEADERS): HEADERS += $$SP/$$f
APP_FORMS = $$fromfile($$SP/softProjector.pro, FORMS)
for(f, APP_FORMS): FORMS += $$SP/$$f
RESOURCES += $$SP/softprojector.qrc

SOURCES += tst_app.cpp
