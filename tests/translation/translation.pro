# Tests for the button in the Bible tab that cycles the operator's translation:
# its label, the order of the Bibles, keeping the open verse by id, and saving
# the choice. Drives the real BibleWidget against an in-memory SQLite database.
#
# Build out of source (tests/build is git-ignored):
#   mkdir -p tests/build/translation && cd tests/build/translation
#   ~/Qt/6.8.3/gcc_64/bin/qmake6 ../../translation/translation.pro && make
#   QT_QPA_PLATFORM=offscreen ./tst_translation

TARGET = tst_translation
include(../common.pri)
SOURCES += tst_translation.cpp
