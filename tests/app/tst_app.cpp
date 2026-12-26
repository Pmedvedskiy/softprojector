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

// Answers every dialog that opens while it exists, and keeps the messages. Yes
// or Save is clicked where there is one, or No when the test asks for it. A file
// dialog gets the path.
class DialogAnswers : public QTimer
{
public:
    explicit DialogAnswers(const QString &filePath = QString(),
                           QMessageBox::StandardButton preferred = QMessageBox::Yes)
    {
        callOnTimeout(this, [this, filePath, preferred] {
            QWidget *dialog = QApplication::activeModalWidget();
            if (auto *box = qobject_cast<QMessageBox *>(dialog)) {
                messages << box->text();
                for (auto choice : {preferred, QMessageBox::Yes, QMessageBox::Save, QMessageBox::Ok}) {
                    if (QAbstractButton *button = box->button(choice)) {
                        button->click();
                        return;
                    }
                }
                box->reject();
            } else if (auto *other = qobject_cast<QDialog *>(dialog)) {
                auto *name = other->findChild<QLineEdit *>("fileNameEdit");
                if (name && !filePath.isEmpty()) {
                    name->setText(filePath);
                    other->accept();
                } else {
                    other->reject();
                }
            }
        });
        start(10);
    }

    QStringList messages;
};

namespace {

void run(const QString &sql)
{
    QSqlQuery q;
    QVERIFY2(q.exec(sql), qPrintable(q.lastError().text()));
}

void runInFile(const QString &path, const QString &sql)
{
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", "change");
        db.setDatabaseName(path);
        QVERIFY(db.open());
        QSqlQuery q(db);
        QVERIFY2(q.exec(sql), qPrintable(q.lastError().text()));
    }
    QSqlDatabase::removeDatabase("change");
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
    void boxBehindVersesFitsTheText_data();
    void boxBehindVersesFitsTheText();

    void scheduleKeepsEveryName();
    void clearedScheduleIsSavedEmpty();
    void failedSaveStaysUnsaved_data();
    void failedSaveStaysUnsaved();
    void saveThatStopsHalfwayChangesNothing();
    void saveIntoAnotherFileIsNotReportedAsSaved();
    void failedSaveAsKeepsTheOldFile();
    void failedOverwriteKeepsTheFile();
    void failedSaveStopsClosing_data();
    void failedSaveStopsClosing();
    void listWithoutFileIsSavedBeforeClosing();
    void emptyListIsNotAskedAbout();
    void failedOpenKeepsTheSchedule_data();
    void failedOpenKeepsTheSchedule();
    void saveAsAsksBeforeReplacing_data();
    void saveAsAsksBeforeReplacing();

    void songbookNameWithApostrophe();
    void mediaNameWithApostrophe();
    void removedMediaFileKeepsItsNamesake();

    void messagesAreTranslated_data();
    void messagesAreTranslated();

    void settingsReplaceADeletedBible();
    void manageDatabaseReplacesADeletedBible();
    void settingsShowTheDrawingChoice();

    void typedBookOpens_data();
    void typedBookOpens();
    void keysMoveTheLiveSlideOnlyFromItsPanel();
    void severalLiveVersesStayLive();
    void missingVerseHasNoCaption();
    void printWithoutABook();
    void missingScreenIsNotUsed();
    void settingsKeepAMissingScreen();
    void settingsKeepTheProjectorScreen();

private:
    static Song song(const QString &title);
    static void addSong(SoftProjector &window, const QString &title);
    static QStringList names(const QList<Schedule> &items);
    static QStringList namesInFile(const QString &path);
    static void dropFile(MediaWidget &media, const QString &path);
    static QStringList mediaLibrary();
    static void installBibles();
    static void useBible(SoftProjector &window, const QString &id);
    static QList<int> liveRows(const SoftProjector &window);
    bool onThreeScreens();

    QTemporaryDir dir;
};

Song AppTest::song(const QString &title)
{
    Song s;
    s.title = title;
    s.songText = "Verse 1\n" + title;
    return s;
}

void AppTest::addSong(SoftProjector &window, const QString &title)
{
    Song s = song(title);
    window.addToShcedule(s);
}

QStringList AppTest::names(const QList<Schedule> &items)
{
    QStringList all;
    for (const Schedule &item : items)
        all << item.stype + ": " + item.name;
    return all;
}

QStringList AppTest::namesInFile(const QString &path)
{
    SoftProjector window;
    window.openSchedule(path);
    return names(window.schedule);
}

// Drops a file on the media tab, as from a file manager.
void AppTest::dropFile(MediaWidget &media, const QString &path)
{
    QMimeData files;
    files.setUrls({QUrl::fromLocalFile(path)});
    QDragEnterEvent enter(QPoint(5, 5), Qt::CopyAction, &files, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&media, &enter); // a drop is only passed on after this
    QDropEvent drop(QPointF(5, 5), Qt::CopyAction, &files, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&media, &drop);
}

// The saved media library: path and name of every file.
QStringList AppTest::mediaLibrary()
{
    QStringList files;
    QSqlQuery q("SELECT long_path, short_path FROM Media");
    while (q.next())
        files << q.value(0).toString() + " " + q.value(1).toString();
    return files;
}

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

// The box behind a verse covers the text at its final size, not at the larger
// sizes that were tried first, wherever the text is aligned. Here the verses may
// use the lower half of the screen only, so the upper part keeps the plain color.
void AppTest::boxBehindVersesFitsTheText_data()
{
    QTest::addColumn<int>("alignment");
    QTest::newRow("top") << 0;
    QTest::newRow("middle") << 1;
    QTest::newRow("bottom") << 2;
}

void AppTest::boxBehindVersesFitsTheText()
{
    QFETCH(int, alignment);

    ImageGenerator generator;
    generator.setScreenSize(QSize(1280, 960));

    BibleSettings bible;
    bible.versions.primaryBible = "1";
    bible.versions.secondaryBible = "2";
    bible.bibleAddBKColorToText = true;
    bible.bibleTextGenBKColor = Qt::blue;
    bible.bibleTextRecBKColor = Qt::red;
    bible.textColor = Qt::white;
    bible.useShadow = false;
    bible.useBlurShadow = false;
    bible.screenUse = 50;
    bible.screenPosition = 1;
    bible.textAlignmentV = alignment;
    Verse verse;
    verse.primary_text = "Jesus wept."; // leaves most of its part of the screen free
    verse.primary_caption = "John 11:35";
    verse.secondary_text = QString("In the beginning was the Word. ").repeated(12);
    verse.secondary_caption = "John 1:1";

    const QImage picture = generator.generateBibleImage(verse, bible).toImage();
    QCOMPARE(picture.pixelColor(0, 300), QColor(Qt::blue));
    int rowsWithText = 0;
    for (int y = 0; y < picture.height(); ++y) {
        bool hasText = false;
        for (int x = 0; x < picture.width() && !hasText; ++x)
            hasText = picture.pixelColor(x, y) == QColor(Qt::white);
        if (!hasText)
            continue;
        ++rowsWithText;
        QVERIFY2(picture.pixelColor(0, y) == QColor(Qt::red), qPrintable(QString("row %1").arg(y)));
    }
    QVERIFY(rowsWithText > 50);

    // A second Bible without this verse leaves no empty strip behind
    verse.secondary_text.clear();
    verse.secondary_caption.clear();
    const QImage alone = generator.generateBibleImage(verse, bible).toImage();
    for (int y = 760; y < alone.height(); ++y) // below the margin of the first box
        QVERIFY2(alone.pixelColor(0, y) == QColor(Qt::blue), qPrintable(QString("row %1").arg(y)));
}

// A name with an apostrophe or a percent sign must come back from the file, both
// when the file is new and when an item is added to a file that exists.
void AppTest::scheduleKeepsEveryName()
{
    const QString path = dir.filePath("service.spsc");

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
        verse.captionLong = "John's Gospel 1:1. In the beginning";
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
    window.openSchedule(path);
    QCOMPARE(names(window.schedule), saved);
    QCOMPARE(window.schedule.at(0).song.title, QString("Amazing Grace"));
    QCOMPARE(window.schedule.at(1).song.title, QString("I'll Fly Away"));
    QCOMPARE(window.schedule.at(2).song.title, QString("100%3 '%1' Yours"));
    QCOMPARE(window.schedule.at(3).bible.verseIds, QString("B001C001V001"));
    QCOMPARE(window.schedule.at(3).bible.caption, QString("John's Gospel 1:1"));
    QCOMPARE(window.schedule.at(3).bible.captionLong, QString("John's Gospel 1:1. In the beginning"));
    QCOMPARE(window.schedule.at(4).slideshow.name, QString("Children's choir"));
    QCOMPARE(window.schedule.at(5).media.fileName, QString("Pastor's greeting.mp4"));
    QCOMPARE(window.schedule.at(6).song.title, QString("Jesus' Blood"));
    QCOMPARE(window.schedule.at(7).announce.title, QString("Women's meeting"));
}

// Clearing a saved schedule and saving it must empty the file too.
void AppTest::clearedScheduleIsSavedEmpty()
{
    const QString path = dir.filePath("cleared.spsc");
    SoftProjector window;
    window.schedule_file_path = path;
    addSong(window, "Amazing Grace");
    addSong(window, "Holy, Holy, Holy");
    window.saveSchedule(true);
    QCOMPARE(namesInFile(path).count(), 2);

    window.schedule.removeFirst();
    window.saveSchedule(false);
    QCOMPARE(namesInFile(path).count(), 1);
    QCOMPARE(namesInFile(path), names(window.schedule));

    window.on_actionScheduleClear_triggered();
    window.saveSchedule(false);
    QVERIFY(window.is_schedule_saved);
    QCOMPARE(namesInFile(path), QStringList());
}

// A save that did not work must say so and leave the schedule unsaved, and the
// next save must write everything.
void AppTest::failedSaveStaysUnsaved_data()
{
    QTest::addColumn<bool>("fileCanBeOpened");
    QTest::newRow("folder is gone") << false;
    QTest::newRow("file is read-only") << true;
}

void AppTest::failedSaveStaysUnsaved()
{
    QFETCH(bool, fileCanBeOpened);

    const QString folder = dir.filePath("stick");
    const QString path = folder + "/failed.spsc";
    QVERIFY(QDir().mkpath(folder));

    SoftProjector window;
    window.schedule_file_path = path;
    addSong(window, "Amazing Grace");
    window.saveSchedule(true);
    QVERIFY(window.is_schedule_saved);

    addSong(window, "Holy, Holy, Holy");
    if (fileCanBeOpened)
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner));
    else
        QVERIFY(QDir().rename(folder, folder + "-away"));

    DialogAnswers answers;
    window.on_actionSaveSchedule_triggered();
    QCOMPARE(answers.messages.count(), 1);
    QVERIFY(!window.is_schedule_saved);
    QVERIFY(window.windowTitle().contains('*'));

    if (fileCanBeOpened)
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner));
    else
        QVERIFY(QDir().rename(folder + "-away", folder));
    window.on_actionSaveSchedule_triggered();
    QCOMPARE(answers.messages.count(), 1);
    QVERIFY(window.is_schedule_saved);
    QCOMPARE(namesInFile(path), names(window.schedule));
}

// One item cannot be written. Then none of the new items may count as saved, or
// the next save would skip them.
void AppTest::saveThatStopsHalfwayChangesNothing()
{
    const QString path = dir.filePath("halfway.spsc");
    SoftProjector window;
    window.schedule_file_path = path;
    addSong(window, "Amazing Grace");
    window.saveSchedule(true);
    const QStringList inFile = namesInFile(path);

    VideoInfo video;
    video.fileName = "Greeting.mp4";
    addSong(window, "Holy, Holy, Holy");
    window.addToShcedule(video);
    runInFile(path, "ALTER TABLE media RENAME COLUMN path TO other");

    DialogAnswers answers;
    window.saveSchedule(false);
    QCOMPARE(answers.messages.count(), 1);
    QVERIFY(!window.is_schedule_saved);
    QCOMPARE(namesInFile(path), inFile);

    runInFile(path, "ALTER TABLE media RENAME COLUMN other TO path");
    window.saveSchedule(false);
    QVERIFY(window.is_schedule_saved);
    QCOMPARE(namesInFile(path), names(window.schedule));
}

// The file was replaced after it was opened, by a sync program for example, so
// the items are no longer in it. Saving must not say that all is well.
void AppTest::saveIntoAnotherFileIsNotReportedAsSaved()
{
    const QString path = dir.filePath("synced.spsc");
    SoftProjector window;
    window.schedule_file_path = path;
    addSong(window, "Amazing Grace");
    addSong(window, "Holy, Holy, Holy");
    window.saveSchedule(true);
    {
        SoftProjector other;
        other.schedule_file_path = path;
        other.saveSchedule(true);
    }

    DialogAnswers answers;
    window.saveSchedule(false);
    QCOMPARE(answers.messages.count(), 1);
    QVERIFY(!window.is_schedule_saved);
    window.saveSchedule(true); // Save As over it writes everything
    QCOMPARE(namesInFile(path), names(window.schedule));
}

// Save As to a place that cannot be written: the schedule still belongs to the
// file it came from, and saving there works.
void AppTest::failedSaveAsKeepsTheOldFile()
{
    const QString path = dir.filePath("kept.spsc");
    const QString locked = dir.filePath("locked");
    QVERIFY(QDir().mkpath(locked));
    QVERIFY(QFile::setPermissions(locked, QFile::ReadOwner | QFile::ExeOwner));

    SoftProjector window;
    window.schedule_file_path = path;
    addSong(window, "Amazing Grace");
    window.saveSchedule(true);
    addSong(window, "Holy, Holy, Holy");

    DialogAnswers answers(locked + "/new.spsc");
    window.on_actionSaveScheduleAs_triggered();
    QCOMPARE(answers.messages.count(), 1);
    QVERIFY(!window.is_schedule_saved);
    QCOMPARE(window.schedule_file_path, path);

    window.on_actionSaveSchedule_triggered();
    QVERIFY(window.is_schedule_saved);
    QCOMPARE(namesInFile(path), names(window.schedule));

    // Nothing has changed since, so a second failure must not claim otherwise
    window.on_actionSaveScheduleAs_triggered();
    QCOMPARE(answers.messages.count(), 2);
    QVERIFY(window.is_schedule_saved);
}

// Saving over another schedule fails: that schedule must still be there.
void AppTest::failedOverwriteKeepsTheFile()
{
    const QString path = dir.filePath("last week.spsc");
    SoftProjector window;
    window.schedule_file_path = path;
    addSong(window, "Amazing Grace");
    window.saveSchedule(true);
    const QStringList lastWeek = namesInFile(path);

    // The new file is written beside the old one, under a name that is free.
    // SQLite cannot write while a folder has the name of its journal file.
    QFile backup(path + ".new");
    QVERIFY(backup.open(QFile::WriteOnly));
    backup.write("mine");
    backup.close();
    const QString journal = path + ".new.new-journal";
    QVERIFY(QDir().mkdir(journal));
    addSong(window, "Holy, Holy, Holy");
    DialogAnswers answers;
    window.saveSchedule(true);
    QCOMPARE(answers.messages.count(), 1);
    QVERIFY(!window.is_schedule_saved);

    QCOMPARE(namesInFile(path), lastWeek);
    QVERIFY(QDir().rmdir(journal));
    window.saveSchedule(true);
    QCOMPARE(answers.messages.count(), 1);
    QCOMPARE(namesInFile(path), names(window.schedule));
    QCOMPARE(backup.size(), 4);
    QCOMPARE(QDir(dir.path()).entryList({"last week*"}), QStringList({"last week.spsc", "last week.spsc.new"}));
}

// "Do you want to save?" answered with yes, and nothing is saved: the save fails,
// or the list has no file yet and the file dialog is cancelled. The schedule must
// stay open instead of being thrown away.
void AppTest::failedSaveStopsClosing_data()
{
    QTest::addColumn<QString>("action");
    QTest::addColumn<bool>("hasFile");
    for (bool hasFile : {true, false}) {
        const char *file = hasFile ? "with a file" : "never saved";
        QTest::addRow("new schedule, %s", file) << "on_actionNewSchedule_triggered" << hasFile;
        QTest::addRow("open schedule, %s", file) << "on_actionOpenSchedule_triggered" << hasFile;
        QTest::addRow("close schedule, %s", file) << "on_actionCloseSchedule_triggered" << hasFile;
        QTest::addRow("close program, %s", file) << "close" << hasFile;
    }
}

void AppTest::failedSaveStopsClosing()
{
    QFETCH(QString, action);
    QFETCH(bool, hasFile);

    SoftProjector window;
    if (hasFile)
        window.schedule_file_path = dir.filePath("no such folder/service.spsc");
    addSong(window, "Amazing Grace");

    DialogAnswers answers;
    if (action == "close")
        QVERIFY(!window.close());
    else
        QVERIFY(QMetaObject::invokeMethod(&window, action.toLatin1().constData()));
    QCOMPARE(answers.messages.count(), hasFile ? 2 : 1); // the question, then the failure
    QCOMPARE(window.schedule.count(), 1);
    QVERIFY(!window.is_schedule_saved);
}

void AppTest::listWithoutFileIsSavedBeforeClosing()
{
    const QString path = dir.filePath("first save.spsc");
    SoftProjector window;
    addSong(window, "Amazing Grace");
    const QStringList list = names(window.schedule);

    DialogAnswers answers(path);
    window.on_actionCloseSchedule_triggered();
    QCOMPARE(answers.messages.count(), 1);
    QCOMPARE(window.schedule.count(), 0);
    QCOMPARE(namesInFile(path), list);
}

// Without a file and without items there is nothing to lose.
void AppTest::emptyListIsNotAskedAbout()
{
    SoftProjector window;
    DialogAnswers answers;
    window.on_actionCloseSchedule_triggered();
    addSong(window, "Amazing Grace");
    window.on_actionScheduleClear_triggered();
    window.on_actionCloseSchedule_triggered();
    QCOMPARE(answers.messages, QStringList());
}

// A file that cannot be opened as a schedule: the user is told, and the earlier
// list stays as it was, with its own file, saved or not.
void AppTest::failedOpenKeepsTheSchedule_data()
{
    QTest::addColumn<QString>("kind");
    QTest::addColumn<bool>("saved");
    for (const char *kind : {"another version", "no schedule in it", "songs are missing", "pictures are missing",
                             "not a schedule", "locked"}) {
        QTest::addRow("%s, list saved", kind) << kind << true;
        QTest::addRow("%s, list not saved", kind) << kind << false;
    }
}

void AppTest::failedOpenKeepsTheSchedule()
{
    QFETCH(QString, kind);
    QFETCH(bool, saved);

    const QString bad = dir.filePath("bad.spsc");
    QFile::remove(bad);
    if (kind == "another version") {
        runInFile(bad, "PRAGMA user_version = 3");
    } else if (kind == "no schedule in it") {
        runInFile(bad, "PRAGMA user_version = 2");
    } else if (kind == "songs are missing" || kind == "pictures are missing") {
        SoftProjector other;
        other.schedule_file_path = bad;
        SlideShow pictures;
        addSong(other, "Lost");
        other.addToShcedule(pictures);
        other.saveSchedule(true);
        runInFile(bad, kind == "songs are missing" ? "DROP TABLE song" : "DROP TABLE slideshow");
    } else {
        QFile file(bad);
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(QByteArray("Songs for Sunday\n").repeated(100));
        file.close();
        if (kind == "locked")
            QVERIFY(file.setPermissions(QFile::Permissions()));
    }

    const QString path = dir.filePath("earlier.spsc");
    SoftProjector window;
    window.schedule_file_path = path;
    addSong(window, "Amazing Grace");
    window.saveSchedule(true);
    window.updateWindowText(); // as the menu does after saving
    if (!saved)
        addSong(window, "Holy, Holy, Holy");
    const QStringList list = names(window.schedule);

    DialogAnswers answers(bad, QMessageBox::No); // do not save the list first
    window.on_actionOpenSchedule_triggered();
    QCOMPARE(answers.messages.count(), saved ? 1 : 2);
    QCOMPARE(names(window.schedule), list);
    QCOMPARE(window.schedule_file_path, path);
    QCOMPARE(window.is_schedule_saved, saved);
    QCOMPARE(window.windowTitle().contains('*'), !saved);
}

// The ending .spsc is added after the file dialog has closed, so the dialog has
// not asked about the file that is really going to be replaced.
void AppTest::saveAsAsksBeforeReplacing_data()
{
    QTest::addColumn<bool>("replace");
    QTest::newRow("no") << false;
    QTest::newRow("yes") << true;
}

void AppTest::saveAsAsksBeforeReplacing()
{
    QFETCH(bool, replace);

    const QString path = dir.filePath("Sunday 22.12.spsc");
    SoftProjector window;
    window.schedule_file_path = path;
    addSong(window, "Amazing Grace");
    window.saveSchedule(true);
    const QStringList before = namesInFile(path);

    SoftProjector other;
    addSong(other, "Holy, Holy, Holy");
    DialogAnswers answers(dir.filePath("Sunday 22.12"), replace ? QMessageBox::Yes : QMessageBox::No);
    other.on_actionSaveScheduleAs_triggered();
    QCOMPARE(answers.messages.count(), 1);
    QCOMPARE(other.is_schedule_saved, replace);
    QCOMPARE(other.schedule_file_path, replace ? path : QString());
    QCOMPARE(namesInFile(path), replace ? names(other.schedule) : before);
}

// A songbook name with an apostrophe must be found when a song is edited or added.
void AppTest::songbookNameWithApostrophe()
{
    run("INSERT INTO Songbooks (id, name) VALUES (7, 'Children''s Songs')");
    run("INSERT INTO Songs (id, songbook_id, number, title) VALUES (70, 7, 3, 'Jesus'' Blood')");

    QCOMPARE(SongDatabase().getSongbookIdStringFromName("Children's Songs"), QString("7"));

    EditWidget editor;
    Song toEdit = song("Jesus' Blood");
    toEdit.songbook_name = "Children's Songs";
    toEdit.number = 3;
    int found = 0;
    QVERIFY(QMetaObject::invokeMethod(&editor, "isInDatabase", Q_RETURN_ARG(int, found),
                                      Q_ARG(Song *, &toEdit)));
    QCOMPARE(found, 70);
}

// A media file with an apostrophe must stay in the library after a restart, and
// be gone after it is removed.
void AppTest::mediaNameWithApostrophe()
{
    const QString path = dir.filePath("Pastor's 100%2 greeting.mp4");

    MediaWidget media;
    dropFile(media, path);
    QCOMPARE(mediaLibrary(), QStringList(path + " Pastor's 100%2 greeting.mp4"));

    media.findChild<QListWidget *>("listWidgetMediaFiles")->setCurrentRow(0);
    media.removeFromLibrary();
    QCOMPARE(mediaLibrary(), QStringList());
}

// Two files with one name in different folders: only the chosen one goes, both
// for files that were just added and for those loaded at the start.
void AppTest::removedMediaFileKeepsItsNamesake()
{
    const QString first = dir.filePath("Christmas/Greeting.mp4");
    const QString second = dir.filePath("Easter/Greeting.mp4");
    const QString third = dir.filePath("New Year/Greeting.mp4");
    {
        MediaWidget media;
        dropFile(media, first);
        dropFile(media, second);
        dropFile(media, third);
        media.findChild<QListWidget *>("listWidgetMediaFiles")->setCurrentRow(1);
        media.removeFromLibrary();
        QCOMPARE(mediaLibrary(), QStringList({first + " Greeting.mp4", third + " Greeting.mp4"}));
    }

    MediaWidget media;
    QListWidget *list = media.findChild<QListWidget *>("listWidgetMediaFiles");
    QCOMPARE(list->count(), 2);
    list->setCurrentRow(0);
    media.removeFromLibrary();
    QCOMPARE(mediaLibrary(), QStringList(third + " Greeting.mp4"));
    list->setCurrentRow(0);
    media.removeFromLibrary();
    QCOMPARE(mediaLibrary(), QStringList());

    // Another copy of the program replaces the last file, and SQLite gives the
    // new one the same row number. It is not the file that is removed here.
    dropFile(media, first);
    dropFile(media, second);
    MediaWidget other;
    other.findChild<QListWidget *>("listWidgetMediaFiles")->setCurrentRow(1);
    other.removeFromLibrary();
    dropFile(other, dir.filePath("New.mp4"));
    list->setCurrentRow(1);
    media.removeFromLibrary();
    QCOMPARE(mediaLibrary(), QStringList({first + " Greeting.mp4", dir.filePath("New.mp4") + " New.mp4"}));
    run("DELETE FROM Media");
}

// The installer builds the .qm files from the .ts files with lrelease. Every
// message about saving and opening schedules must come out translated.
void AppTest::messagesAreTranslated_data()
{
    QTest::addColumn<QString>("language");
    for (const char *language : {"cs", "de", "hy", "ru", "ua"})
        QTest::newRow(language) << language;
}

void AppTest::messagesAreTranslated()
{
    QFETCH(QString, language);

    const QString qm = dir.filePath("softpro_" + language + ".qm");
    QCOMPARE(QProcess::execute(QLibraryInfo::path(QLibraryInfo::BinariesPath) + "/lrelease",
                               {"-silent", QFINDTESTDATA("../../src/translations/softpro_" + language + ".ts"),
                                "-qm", qm}), 0);
    QTranslator translator;
    QVERIFY(translator.load(qm));
    for (const char *message : {
             "Schedule not saved",
             "Do you want to save current schedule?",
             "The schedule could not be saved.\nPlease try again, or use a different file name or folder.",
             "The schedule could not be opened.\nThe file may be damaged, or it is not a schedule.",
             "%1 already exists.\nDo you want to replace it?"})
        QVERIFY2(!translator.translate("SoftProjector", message).isEmpty(), message);
    // The language menu shows this name
    QVERIFY(!translator.translate("Native language name", "English", "Do not change").isEmpty());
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

// The same after a Bible is deleted in Manage Database, without opening Settings.
void AppTest::manageDatabaseReplacesADeletedBible()
{
    SoftProjector window;
    BibleVersionSettings *screens[] = {&window.mySettings.bibleSets, &window.mySettings.bibleSets2,
                                       &window.mySettings.bibleSets3, &window.mySettings.bibleSets4};
    const auto manageDatabase = [&window] {
        window.manageDialog->reload_bible = true; // as deleting a Bible does
        DialogAnswers answers;
        window.on_actionManage_Database_triggered();
    };

    for (BibleVersionSettings *screen : screens) {
        screen->primaryBible = "4"; // deleted
        screen->secondaryBible = "4";
        screen->trinaryBible = "5";
    }
    manageDatabase();
    for (const BibleVersionSettings *screen : screens) {
        QCOMPARE(screen->primaryBible, QString("3"));
        QCOMPARE(screen->secondaryBible, QString("5")); // the third Bible moved up
        QCOMPARE(screen->trinaryBible, QString("none"));
    }
    QCOMPARE(window.theme.bible4.versions.primaryBible, QString("3"));

    for (BibleVersionSettings *screen : screens)
        screen->primaryBible = "5"; // still there
    manageDatabase();
    for (const BibleVersionSettings *screen : screens)
        QCOMPARE(screen->primaryBible, QString("5"));

    run("DELETE FROM BibleVersions");
    manageDatabase();
    for (const BibleVersionSettings *screen : screens)
        QCOMPARE(screen->primaryBible, QString("none"));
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

// Two small Bibles, 7 in English and 8 in Russian. Every chapter has 8 verses,
// but Bible 8 has no Mark 4:8.
void AppTest::installBibles()
{
    QVERIFY(QSqlDatabase::database().transaction());
    run("DELETE FROM BibleVersions");
    run("DELETE FROM BibleBooks");
    run("DELETE FROM BibleVerse");
    run("INSERT INTO BibleVersions (id, bible_name, abbreviation) VALUES (7, 'King James', 'KJV'), (8, 'Synodal', 'RST')");

    const struct { int bible; int id; const char *name; int chapters; } books[] = {
        {7, 1, "Genesis", 2}, {7, 41, "Mark", 4}, {7, 60, "1 Peter", 1}, {7, 61, "2 Peter", 1}, {7, 64, "3 John", 1},
        {8, 1, "Бытие", 2}, {8, 41, "От Марка", 4},
    };
    for (const auto &book : books) {
        run(QString("INSERT INTO BibleBooks (bible_id, id, book_name, chapter_count) VALUES (%1, %2, '%3', %4)")
                .arg(book.bible).arg(book.id).arg(book.name).arg(book.chapters));
        for (int chapter = 1; chapter <= book.chapters; ++chapter) {
            for (int verse = 1; verse <= 8; ++verse) {
                const QString id = QString::asprintf("B%03dC%03dV%03d", book.id, chapter, verse);
                if (book.bible == 8 && id == "B041C004V008")
                    continue;
                run(QString("INSERT INTO BibleVerse (verse_id, bible_id, book, chapter, verse, verse_text) "
                            "VALUES ('%1', %2, %3, %4, %5, 'Text of %1')")
                        .arg(id).arg(book.bible).arg(book.id).arg(chapter).arg(verse));
            }
        }
    }
    QVERIFY(QSqlDatabase::database().commit());
}

void AppTest::useBible(SoftProjector &window, const QString &id)
{
    window.mySettings.bibleSets = BibleVersionSettings();
    window.mySettings.bibleSets.primaryBible = id;
    window.bibleWidget->setSettings(window.mySettings.bibleSets);
}

// The rows that are marked in the live panel.
QList<int> AppTest::liveRows(const SoftProjector &window)
{
    const auto *live = window.findChild<QListWidget *>("listShow");
    QList<int> rows;
    for (int i = 0; i < live->count(); ++i) {
        if (live->item(i)->isSelected())
            rows << i;
    }
    return rows;
}

// Runs the current test once more in a program of its own that has three
// screens. Returns true there.
bool AppTest::onThreeScreens()
{
    if (QGuiApplication::screens().count() == 3)
        return true;

    QJsonArray screens;
    for (int i = 0; i < 3; ++i) {
        screens << QJsonObject{{"name", QString("screen %1").arg(i)}, {"x", i * 800}, {"y", 0},
                               {"width", 800}, {"height", 600}, {"logicalDpi", 96}, {"logicalBaseDpi", 96}, {"dpr", 1}};
    }
    QFile config(dir.filePath("screens.json"));
    if (!config.open(QIODevice::WriteOnly))
        qFatal("cannot write the screens");
    config.write(QJsonDocument(QJsonObject{{"screens", screens}}).toJson());
    config.close();

    QProcess program;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert("QT_QPA_PLATFORM", "offscreen:configfile=" + config.fileName());
    program.setProcessEnvironment(environment);
    program.setProcessChannelMode(QProcess::MergedChannels);
    program.start(QCoreApplication::applicationFilePath(), {QTest::currentTestFunction()});
    const bool ended = program.waitForFinished(60000);
    const QByteArray output = program.readAll();
    [&] {
        QVERIFY2(ended && program.exitStatus() == QProcess::NormalExit && program.exitCode() == 0, output.constData());
        QVERIFY2(output.contains("3 passed"), output.constData()); // with initTestCase and cleanupTestCase
    }();
    return false;
}

// Whatever was typed before, the book in the box is the one that opens and that
// Go Live shows.
void AppTest::typedBookOpens_data()
{
    QTest::addColumn<QString>("bible");
    QTest::addColumn<QString>("before");
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("live");
    QTest::newRow("another book") << "7" << "Mark 4 5" << "3 John 1 4" << "3 John 1";
    QTest::newRow("another number") << "7" << "1 Peter 1 3" << "2 Peter 1 4" << "2 Peter 1";
    QTest::newRow("Russian") << "8" << "От Марка 4 5" << "Бытие 1 4" << "Бытие 1";
    QTest::newRow("the same book") << "7" << "Mark 4 5" << "Mark 2 4" << "Mark 2";
}

void AppTest::typedBookOpens()
{
    QFETCH(QString, bible);
    QFETCH(QString, before);
    QFETCH(QString, typed);
    QFETCH(QString, live);

    installBibles();
    SoftProjector window;
    useBible(window, bible);
    auto *box = window.findChild<QLineEdit *>("lineEditBook");
    box->setText(before);
    box->setText(typed);
    window.bibleWidget->findChild<QPushButton *>("btnLive")->click();
    QCOMPARE(window.findChild<QLabel *>("labelShow")->text(), live);
    QCOMPARE(liveRows(window), QList<int>{3});

    box->clear(); // shows every book again
    QCOMPARE(window.findChild<QListWidget *>("listBook")->count(), bible == "7" ? 5 : 2);
}

// Enter and the arrow keys move the live slide only from the live panel. In the
// search box Enter searches, in every language of the program.
void AppTest::keysMoveTheLiveSlideOnlyFromItsPanel()
{
    installBibles();
    SoftProjector window;
    useBible(window, "7");
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto *live = window.findChild<QListWidget *>("listShow");
    window.findChild<QLineEdit *>("lineEditBook")->setText("Mark 4 1");
    window.bibleWidget->findChild<QPushButton *>("btnLive")->click();
    QSignalSpy searches(window.bibleWidget, &BibleWidget::setWaitCursor);
    window.findChild<QLineEdit *>("search_ef")->setText("Text");

    for (const char *name : {"search_ef", "lineEditBook", "chapter_ef", "verse_ef", "listBook", "listChapterNum",
                             "chapter_preview_list", "listWidgetSchedule", "listShow"}) {
        for (Qt::Key key : {Qt::Key_Return, Qt::Key_Enter, Qt::Key_Right, Qt::Key_Left}) {
            const QByteArray where = name + QByteArray(" ") + QKeySequence(key).toString().toLatin1();
            live->setCurrentRow(3);
            searches.clear();
            auto *focused = window.findChild<QWidget *>(name);
            focused->setFocus();
            QTest::keyClick(focused, key);

            const bool enter = key == Qt::Key_Return || key == Qt::Key_Enter;
            const int row = focused != live ? 3 : key == Qt::Key_Left ? 2 : 4;
            QVERIFY2(live->currentRow() == row, where + " moved to row " + QByteArray::number(live->currentRow()));
            QVERIFY2(searches.count() == (enter && name == QByteArray("search_ef") ? 1 : 0), where);
        }
    }

    // A click on Multi Verse leaves the keys with the live panel
    live->setFocus();
    QTest::mouseClick(window.findChild<QRadioButton *>("rbMultiVerse"), Qt::LeftButton);
    QVERIFY(live->hasFocus());

    // Page Up and Page Down work from everywhere
    window.findChild<QWidget *>("search_ef")->setFocus();
    live->setCurrentRow(3);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_PageDown);
    QCOMPARE(live->currentRow(), 4);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_PageUp);
    QCOMPARE(live->currentRow(), 3);

    // The same with the Songs tab in front
    window.findChild<QTabWidget *>("projectTab")->setCurrentWidget(window.songWidget);
    for (Qt::Key key : {Qt::Key_Return, Qt::Key_Enter}) {
        live->setCurrentRow(3);
        live->setFocus();
        QTest::keyClick(live, key);
        QCOMPARE(live->currentRow(), 4);

        auto *box = window.findChild<QLineEdit *>("lineEditSearch");
        box->setPlaceholderText("");
        box->setFocus();
        QTest::keyClick(box, key);
        QCOMPARE(live->currentRow(), 4);
        QVERIFY(!box->placeholderText().isEmpty()); // the search asks for text
    }
}

// Several live verses stay live while the next passage is looked up.
void AppTest::severalLiveVersesStayLive()
{
    installBibles();
    SoftProjector window;
    useBible(window, "7");
    auto *box = window.findChild<QLineEdit *>("lineEditBook");
    box->setText("Mark 4 3");
    auto *verses = window.findChild<QListWidget *>("chapter_preview_list");
    verses->selectionModel()->select(QItemSelection(verses->model()->index(2, 0), verses->model()->index(4, 0)),
                                     QItemSelectionModel::ClearAndSelect);
    window.bibleWidget->findChild<QPushButton *>("btnLive")->click();
    QCOMPARE(liveRows(window), (QList<int>{2, 3, 4}));

    box->setText("Genesis 2 1");
    QCOMPARE(liveRows(window), (QList<int>{2, 3, 4}));
    window.on_actionClear_triggered();
    window.on_actionShow_triggered();
    QCOMPARE(liveRows(window), (QList<int>{2, 3, 4}));
    window.nextSlide();
    QCOMPARE(liveRows(window), QList<int>{5});
}

// A verse that a Bible does not have leaves no caption either.
void AppTest::missingVerseHasNoCaption()
{
    installBibles();
    Bible bible;
    QString verse, caption, id = "8";
    bible.getVerseAndCaption(verse, caption, "B041C004V008", id, true);
    QCOMPARE(verse + caption, QString());
    bible.getVerseAndCaption(verse, caption, "B099C001V001,B099C001V002", id, true);
    QCOMPARE(verse + caption, QString());

    bible.getVerseAndCaption(verse, caption, "B041C004V007,B041C004V008", id, true);
    QCOMPARE(caption, QString("От Марка 4:7 (RST)"));
    bible.getVerseAndCaption(verse, caption, "B041C004V007", id, true);
    QCOMPARE(caption, QString("От Марка 4:7 (RST)"));

    // and no box in the picture
    ImageGenerator generator;
    generator.setScreenSize(QSize(320, 240));
    BibleSettings settings;
    settings.bibleAddBKColorToText = true;
    settings.versions.primaryBible = "8";
    settings.bibleTextGenBKColor = Qt::blue; // the whole picture
    settings.bibleTextRecBKColor = Qt::red; // the box
    const QImage picture = generator.generateBibleImage(Verse(), settings).toImage();
    for (int y = 0; y < picture.height(); ++y)
        QCOMPARE(picture.pixelColor(0, y), QColor(Qt::blue));
}

// Printing with a book box that matches no book does nothing.
void AppTest::printWithoutABook()
{
    installBibles();
    SoftProjector window;
    useBible(window, "7");
    window.findChild<QLineEdit *>("lineEditBook")->setText("no such book");
    DialogAnswers answers;
    window.on_actionPrint_triggered();
}

// A saved screen that is switched off must not stop the start. Display 1 moves
// to the last screen there is, the others stay off.
void AppTest::missingScreenIsNotUsed()
{
    if (!onThreeScreens())
        return;
    const QList<QScreen *> screens = QGuiApplication::screens();
    {
        SoftProjector window;
        window.mySettings.general.displayScreen = 3;
        window.mySettings.general.displayScreen2 = 4;
        window.mySettings.general.displayScreen3 = 1;
        window.mySettings.general.displayScreen4 = 3;
    } // saves the settings
    SoftProjector window;
    QCOMPARE(window.mySettings.general.displayScreen, 3); // kept for when it is back
    QCOMPARE(window.pds1->geometry(), screens.at(2)->geometry());
    QVERIFY(!window.hasDisplayScreen2);
    QVERIFY(window.hasDisplayScreen3);
    QCOMPARE(window.pds3->geometry(), screens.at(1)->geometry());
    QVERIFY(!window.hasDisplayScreen4);

    // Display 1 comes first when it has to move to the screen of another one
    window.mySettings.general.displayScreen3 = 2;
    window.positionDisplayWindow();
    QCOMPARE(window.pds1->geometry(), screens.at(2)->geometry());
    QVERIFY(!window.hasDisplayScreen3);

    // Nothing changes while every screen is there
    window.mySettings.general.displayScreen = 1;
    window.mySettings.general.displayScreen2 = 2;
    window.mySettings.general.displayScreen3 = -1;
    window.positionDisplayWindow();
    QCOMPARE(window.pds1->geometry(), screens.at(1)->geometry());
    QVERIFY(window.hasDisplayScreen2);
    QCOMPARE(window.pds2->geometry(), screens.at(2)->geometry());
    QVERIFY(!window.hasDisplayScreen3);
}

// OK in Settings while a screen is off keeps the saved screens, except where
// the operator picked another one.
void AppTest::settingsKeepAMissingScreen()
{
    if (!onThreeScreens())
        return;
    GeneralSettings saved;
    saved.displayScreen = 3;
    saved.displayScreen2 = 1;
    saved.displayScreen3 = 4;
    GeneralSettingWidget widget;
    widget.setSettings(saved);
    auto *first = widget.findChild<QComboBox *>("comboBoxDisplayScreen");
    QCOMPARE(first->currentIndex(), 2); // where the display is now
    QCOMPARE(widget.getSettings().displayScreen, 3);
    QCOMPARE(widget.getSettings().displayScreen2, 1);
    QCOMPARE(widget.getSettings().displayScreen3, 4);
    QCOMPARE(widget.getSettings().displayScreen4, -1);

    first->setCurrentIndex(0);
    QCOMPARE(widget.getSettings().displayScreen, 0); // Apply
    QCOMPARE(widget.getSettings().displayScreen3, 4);
    first->setCurrentIndex(2);
    QCOMPARE(widget.getSettings().displayScreen, 2);

    // After a pick the boxes count: a display that they show as None is off,
    // and not still on a screen that is there
    saved.displayScreen = 3;
    saved.displayScreen2 = 2; // display 1 is there now
    saved.displayScreen3 = 1; // needs four screens in Settings
    saved.displayScreen4 = 4;
    widget.setSettings(saved);
    QCOMPARE(widget.getSettings().displayScreen2, 2);
    QCOMPARE(widget.getSettings().displayScreen3, 1);
    first->setCurrentIndex(0);
    QCOMPARE(widget.getSettings().displayScreen, 0);
    QCOMPARE(widget.getSettings().displayScreen2, -1);
    QCOMPARE(widget.getSettings().displayScreen3, -1);
    QCOMPARE(widget.getSettings().displayScreen4, 4); // still missing

    widget.findChild<QPushButton *>("pushButtonDefault")->click();
    QCOMPARE(widget.getSettings().displayScreen, 0);
    QCOMPARE(widget.getSettings().displayScreen2, -1);
    QCOMPARE(widget.getSettings().displayScreen3, -1);
}

// The same with one screen left, as when the projector is off.
void AppTest::settingsKeepTheProjectorScreen()
{
    GeneralSettings saved;
    saved.displayScreen = 1;
    saved.displayScreen2 = 2;
    GeneralSettingWidget widget;
    widget.setSettings(saved);
    QCOMPARE(widget.getSettings().displayScreen, 1);
    QCOMPARE(widget.getSettings().displayScreen2, 2);
}

QTEST_MAIN(AppTest)
#include "tst_app.moc"
