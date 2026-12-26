// Tests that run the whole program headless, against a new database in a
// temporary folder.

#include <QtTest>
#include <QtSql>
#include <QTemporaryDir>

#include <cstring>
#include <new>

// main.cpp creates the database tables; take them from there.
#define main softprojector_main
#include "sources/main.cpp"
#undef main

#include "biblesettingwidget.hpp"
#include "generalsettingwidget.hpp"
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

    void backgroundIsNotCovered_data();
    void backgroundIsNotCovered();
    void colorBehindVersesStaysWithVerses();

    void scheduleKeepsEveryName();

    void settingsReplaceADeletedBible();
    void settingsShowTheDrawingChoice();

private:
    QTemporaryDir dir;
};

void AppTest::initTestCase()
{
    QVERIFY(dir.isValid());
    QVERIFY(::connect(dir.path() + QDir::separator()));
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

// A name with an apostrophe or a percent sign must come back from the file, both
// when the file is new and when an item is added to a file that exists.
void AppTest::scheduleKeepsEveryName()
{
    const QString path = dir.filePath("service.spsc");
    const auto song = [](const QString &title) {
        Song s;
        s.title = title;
        s.songText = "Verse 1\n" + title;
        return s;
    };
    const auto names = [](const QList<Schedule> &items) {
        QStringList all;
        for (const Schedule &item : items)
            all << item.stype + ": " + item.name;
        return all;
    };

    QStringList saved;
    {
        SoftProjector window;
        window.schedule_file_path = path;

        Song first = song("Amazing Grace");
        Song second = song("I'll Fly Away");
        Song third = song("100%3 '%1' Yours");
        BibleHistory verse;
        verse.verseIds = "B001C001V001";
        verse.caption = "John's Gospel 1:1";
        SlideShow pictures;
        pictures.name = "Children's choir";
        VideoInfo video;
        video.fileName = "Pastor's greeting.mp4";
        window.addToShcedule(first);
        window.addToShcedule(second);
        window.addToShcedule(third);
        window.addToShcedule(verse);
        window.addToShcedule(pictures);
        window.addToShcedule(video);
        window.saveSchedule(true);

        Song later = song("Jesus' Blood");
        Announcement note;
        note.title = "Women's meeting";
        window.addToShcedule(later);
        window.addToShcedule(note);
        window.saveSchedule(false);

        saved = names(window.schedule);
        QCOMPARE(saved.count(), 8);
    }

    SoftProjector window;
    window.schedule_file_path = path;
    window.openSchedule();
    QCOMPARE(names(window.schedule), saved);
    QCOMPARE(window.schedule.at(0).song.title, QString("Amazing Grace"));
    QCOMPARE(window.schedule.at(1).song.title, QString("I'll Fly Away"));
    QCOMPARE(window.schedule.at(2).song.title, QString("100%3 '%1' Yours"));
    QCOMPARE(window.schedule.at(3).bible.verseIds, QString("B001C001V001"));
    QCOMPARE(window.schedule.at(4).slideshow.name, QString("Children's choir"));
    QCOMPARE(window.schedule.at(5).media.fileName, QString("Pastor's greeting.mp4"));
    QCOMPARE(window.schedule.at(6).song.title, QString("Jesus' Blood"));
    QCOMPARE(window.schedule.at(7).announce.title, QString("Women's meeting"));
}

// OK in Settings must not leave a screen without a Bible because the one it
// used was deleted. The first installed Bible takes its place.
void AppTest::settingsReplaceADeletedBible()
{
    run("INSERT INTO BibleVersions (id, bible_name) VALUES (3, 'King James')");
    run("INSERT INTO BibleVersions (id, bible_name) VALUES (5, 'Synodal')");

    BibleVersionSettings screens[4];
    for (BibleVersionSettings &screen : screens)
        screen.primaryBible = "4"; // deleted
    BibleSettingWidget settings;
    settings.setBibleVersions(screens[0], screens[1], screens[2], screens[3]);
    settings.getBibleVersions(screens[0], screens[1], screens[2], screens[3]);
    for (const BibleVersionSettings &screen : screens)
        QCOMPARE(screen.primaryBible, QString("3"));

    for (BibleVersionSettings &screen : screens)
        screen.primaryBible = "5"; // still there
    settings.setBibleVersions(screens[0], screens[1], screens[2], screens[3]);
    settings.getBibleVersions(screens[0], screens[1], screens[2], screens[3]);
    for (const BibleVersionSettings &screen : screens)
        QCOMPARE(screen.primaryBible, QString("5"));
}

// The items in Settings are matched to the choices by their place in the list.
void AppTest::settingsShowTheDrawingChoice()
{
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dir.path());
    GeneralSettingWidget widget;
    QComboBox *box = widget.findChild<QComboBox *>("comboBoxDisplayDrawing");
    QVERIFY(box);
    QCOMPARE(box->count(), int(DisplayDrawing::choices().size()));
    QCOMPARE(box->itemText(1), QString("OpenGL"));

    widget.setSettings(GeneralSettings());
    QCOMPARE(box->currentIndex(), 0);

    // A click saves the choice and says that it needs a restart.
    QTimer::singleShot(0, [] { if (QWidget *note = QApplication::activeModalWidget()) note->close(); });
    emit box->activated(2);
    QCOMPARE(DisplayDrawing::choice(), QString("software"));
    widget.setSettings(GeneralSettings());
    QCOMPARE(box->currentIndex(), 2);
}

QTEST_MAIN(AppTest)
#include "tst_app.moc"
