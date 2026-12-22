// Tests that run the whole program headless, against a new database in a
// temporary folder.

#include <QtTest>
#include <QtSql>
#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTemporaryDir>

#include <cstring>
#include <memory>
#include <new>

// main.cpp creates the database tables; take them from there.
#define main softprojector_main
#include "sources/main.cpp"
#undef main

#include "biblesettingwidget.hpp"
#include "imagegenerator.hpp"

namespace {

void run(const QString &sql)
{
    QSqlQuery q;
    QVERIFY2(q.exec(sql), qPrintable(q.lastError().text()));
}

} // namespace

class AppTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void backgroundIsNotCovered_data();
    void backgroundIsNotCovered();
    void colorBehindVersesStaysWithVerses();

private:
    QTemporaryDir dir;
};

void AppTest::initTestCase()
{
    QVERIFY(dir.isValid());
    QVERIFY(::connect(dir.path() + QDir::separator()));
}

void AppTest::init()
{
    for (const QString &table : {"BibleVersions", "BibleBooks", "BibleVerse", "Settings"})
        run("DELETE FROM " + table);
}

// The picture of the text is laid over the background, so its empty parts must
// be see-through. The generator is built in memory full of ones, as leftover
// memory can be, where every on/off value that is not set reads as "on".
void AppTest::backgroundIsNotCovered_data()
{
    QTest::addColumn<QString>("kind");
    QTest::newRow("song") << "song";
    QTest::newRow("verse") << "verse";
    QTest::newRow("announcement") << "announcement";
}

void AppTest::backgroundIsNotCovered()
{
    QFETCH(QString, kind);

    alignas(ImageGenerator) unsigned char memory[sizeof(ImageGenerator)];
    std::memset(memory, 1, sizeof memory);
    ImageGenerator *generator = new (memory) ImageGenerator;
    generator->setScreenSize(QSize(320, 240));

    QPixmap picture;
    if (kind == "song") {
        Stanza stanza = Stanza();
        stanza.stanza = "Amazing grace";
        SongSettings settings;
        picture = generator->generateSongImage(stanza, settings);
    } else if (kind == "verse") {
        Verse verse;
        verse.primary_text = "In the beginning";
        BibleSettings settings;
        picture = generator->generateBibleImage(verse, settings);
    } else {
        AnnounceSlide slide = AnnounceSlide();
        slide.text = "Welcome";
        TextSettings settings;
        picture = generator->generateAnnounceImage(slide, settings);
    }
    generator->~ImageGenerator();

    QCOMPARE(picture.toImage().pixelColor(0, 0).alpha(), 0);
}

// A color switched on behind the verses must not cover the next song.
void AppTest::colorBehindVersesStaysWithVerses()
{
    ImageGenerator generator;
    generator.setScreenSize(QSize(320, 240));

    BibleSettings bible;
    bible.bibleAddBKColorToText = true;
    bible.bibleTextGenBKColor = Qt::blue;
    Verse verse;
    verse.primary_text = "In the beginning";
    QCOMPARE(generator.generateBibleImage(verse, bible).toImage().pixelColor(0, 0), QColor(Qt::blue));

    SongSettings song;
    Stanza stanza = Stanza();
    stanza.stanza = "Amazing grace";
    QCOMPARE(generator.generateSongImage(stanza, song).toImage().pixelColor(0, 0).alpha(), 0);
}

QTEST_MAIN(AppTest)
#include "tst_app.moc"
