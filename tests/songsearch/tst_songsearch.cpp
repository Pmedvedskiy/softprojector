// Song search tests. QRegularExpression's \w, \W and \b are ASCII-only unless
// UseUnicodePropertiesOption is set, which broke whole-word and multi-word
// searches in Cyrillic songs. These tests pin the search box and the title
// filter for the Russian text the church uses.

#include <QtTest>
#include <QtSql>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>

#include "song.hpp"
#include "songwidget.hpp"

namespace {

struct FixtureSong { const char *title; const char *text; };

const FixtureSong fixtureSongs[] = {
    { "Божий свет", "Куплет 1\nБог есть свет\nи нет в Нём тьмы" },
    { "Светлый день", "Куплет 1\nСветлый день настал\nслава Богу" },
    { "Слава", "Куплет 1\nСлава Тебе, Бог\nмой свет" },
    { "Amazing Grace", "Verse 1\nAmazing grace how sweet" },
};

} // namespace

class SongSearchTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void searchBox_data();
    void searchBox();

    void filterOfTwoWords();
};

void SongSearchTest::initTestCase()
{
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(":memory:");
    QVERIFY2(db.open(), qPrintable(db.lastError().text()));

    // Same tables as src/sources/main.cpp creates.
    QSqlQuery q;
    QVERIFY2(q.exec("CREATE TABLE 'Songbooks' ('id' INTEGER PRIMARY KEY  AUTOINCREMENT  NOT NULL , 'name' TEXT, 'info' TEXT)"),
             qPrintable(q.lastError().text()));
    QVERIFY2(q.exec("CREATE TABLE 'Songs' ('id' INTEGER PRIMARY KEY  AUTOINCREMENT  NOT NULL , "
                    "'songbook_id' INTEGER, 'number' INTEGER, 'title' TEXT, 'category' INTEGER DEFAULT 0, "
                    "'tune' TEXT, 'words' TEXT, 'music' TEXT, 'song_text' TEXT, 'notes' TEXT, "
                    "'use_private' BOOL, 'alignment_v' INTEGER, 'alignment_h' INTEGER, 'color' INTEGER, 'font' TEXT, "
                    "'info_color' INTEGER, 'info_font' TEXT, 'ending_color' INTEGER, 'ending_font' TEXT, "
                    "'use_background' BOOL, 'background_name' TEXT, 'background' BLOB, 'count' INTEGER DEFAULT 0, 'date' TEXT)"),
             qPrintable(q.lastError().text()));
    QVERIFY2(q.exec("INSERT INTO Songbooks (id, name, info) VALUES (1, 'Book', '')"),
             qPrintable(q.lastError().text()));

    int number = 0;
    for (const FixtureSong &s : fixtureSongs) {
        q.prepare("INSERT INTO Songs (songbook_id, number, title, song_text) VALUES (1, ?, ?, ?)");
        q.addBindValue(++number);
        q.addBindValue(QString::fromUtf8(s.title));
        q.addBindValue(QString::fromUtf8(s.text));
        QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
    }
}

void SongSearchTest::searchBox_data()
{
    // Indexes follow comboBoxSearchType in songwidget.ui.
    QTest::addColumn<int>("type");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QStringList>("titles");
    QTest::newRow("phrase") << 0 << "Бог мой" << QStringList{"Слава"};
    QTest::newRow("phrase does not skip words") << 0 << "Бог свет" << QStringList{};
    QTest::newRow("whole word, not inside a longer one") << 1 << "свет" << QStringList{"Божий свет", "Слава"};
    QTest::newRow("line begins") << 2 << "слава тебе" << QStringList{"Слава"};
    QTest::newRow("any word") << 3 << "день тьмы" << QStringList{"Божий свет", "Светлый день"};
    QTest::newRow("all words") << 4 << "Бог свет" << QStringList{"Божий свет", "Слава"};
    QTest::newRow("latin whole word") << 1 << "grace" << QStringList{"Amazing Grace"};
}

void SongSearchTest::searchBox()
{
    QFETCH(int, type);
    QFETCH(QString, text);
    QFETCH(QStringList, titles);

    SongWidget widget;
    QComboBox *searchType = widget.findChild<QComboBox *>("comboBoxSearchType");
    QLineEdit *searchBox = widget.findChild<QLineEdit *>("lineEditSearch");
    QPushButton *searchButton = widget.findChild<QPushButton *>("pushButtonSearch");
    QVERIFY(searchType && searchBox && searchButton);

    searchType->setCurrentIndex(type);
    searchBox->setText(text);
    searchButton->click();

    QStringList found;
    for (const Song &song : widget.songs_model->song_list)
        found << song.title;
    QCOMPARE(found, titles);
}

void SongSearchTest::filterOfTwoWords()
{
    SongsModel model;
    QList<Song> songs;
    for (const QString &title : QStringList{"Бог есть свет", "Бог, свет мой", "Слава"}) {
        Song s(songs.count() + 1, 1, "1", "Book");
        s.title = title;
        songs << s;
    }
    model.setSongs(songs);
    SongProxyModel proxy;
    proxy.setSongbookFilter("ALL");
    proxy.setCategoryFilter(-1);
    proxy.setFilterString("бог свет", false, false);
    proxy.setSourceModel(&model);
    QCOMPARE(proxy.rowCount(), 1);
    QCOMPARE(proxy.index(0, 2).data().toString(), QString("Бог, свет мой"));
}

QTEST_MAIN(SongSearchTest)
#include "tst_songsearch.moc"
