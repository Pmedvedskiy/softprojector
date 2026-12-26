// Tests for the button that cycles the operator's Bible translation. The open
// verse is kept by verse id, because chapter and verse numbers differ between
// translations: Psalm 23 in KJV is Psalm 22 in RST, with the same ids.

#include <QtTest>
#include <QtSql>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>

#include <algorithm>

#include "biblewidget.hpp"
#include "settings.hpp"

namespace {

struct FixtureBook { int bible; int id; const char *name; int chapters; };
struct FixtureVerse { int bible; int book; int chapter; int verse; const char *id; };

const FixtureBook books[] = {
    { 1, 1, "Genesis", 50 }, { 1, 19, "Psalms", 150 }, { 1, 66, "Revelation", 22 },
    { 2, 1, "Бытие", 50 },   { 2, 19, "Псалтирь", 150 },
    { 3, 1, "Genesis", 50 }, { 3, 19, "Psalms", 150 },
};

const FixtureVerse verses[] = {
    { 1, 1, 1, 1, "B001C001V001" },
    { 1, 1, 1, 2, "B001C001V002" },
    { 1, 1, 1, 3, "B001C001V003" },
    { 1, 1, 2, 1, "B001C002V0010" },   // two rows of verse 1: one merged list row
    { 1, 1, 2, 1, "B001C002V001" },
    { 1, 19, 22, 1, "B019C022V001" },
    { 1, 19, 23, 1, "B019C023V001" },
    { 1, 19, 23, 2, "B019C023V002" },
    { 1, 19, 23, 3, "B019C023V003" },
    { 1, 19, 23, 4, "B019C023V004" },
    { 1, 66, 1, 1, "B066C001V001" },

    { 2, 1, 1, 1, "B001C001V001" },
    { 2, 1, 1, 2, "B001C001V002" },
    { 2, 1, 1, 3, "B001C001V003" },
    { 2, 1, 2, 1, "B001C002V001" },
    { 2, 19, 21, 1, "B019C022V001" },
    { 2, 19, 22, 1, "B019C023V001" },
    { 2, 19, 22, 2, "B019C023V002" },
    { 2, 19, 22, 3, "B019C023V003" },  // no B019C023V004

    { 3, 1, 1, 1, "B001C001V001" },
    { 3, 1, 1, 2, "B001C001V002" },
    { 3, 1, 1, 3, "B001C001V003" },
    { 3, 19, 23, 1, "B019C023V001" },
    { 3, 19, 23, 2, "B019C023V002" },
    { 3, 19, 23, 3, "B019C023V003" },
    { 3, 19, 23, 4, "B019C023V004" },
};

void addVersion(int id, const QString &name, const QString &abbreviation)
{
    QSqlQuery q;
    q.prepare("INSERT INTO BibleVersions (id, bible_name, abbreviation) VALUES (?, ?, ?)");
    q.addBindValue(id);
    q.addBindValue(name);
    q.addBindValue(abbreviation);
    QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
}

void addRussian()
{
    addVersion(2, "Русский Синодальный Перевод", "RST");
}

void run(const QString &sql)
{
    QSqlQuery q;
    QVERIFY2(q.exec(sql), qPrintable(q.lastError().text()));
}

QListWidget *list(BibleWidget &w, const char *name) { return w.findChild<QListWidget *>(name); }
QListWidget *verseList(BibleWidget &w) { return list(w, "chapter_preview_list"); }
QLineEdit *filter(BibleWidget &w) { return w.findChild<QLineEdit *>("lineEditBook"); }
QPushButton *button(BibleWidget &w) { return w.findChild<QPushButton *>("btnOperatorBible"); }

void load(BibleWidget &w, const QString &primary = "1", const QString &op = "same")
{
    BibleVersionSettings sets;
    sets.primaryBible = primary;
    sets.operatorBible = op;
    w.setSettings(sets);
}

void open(BibleWidget &w, const QString &book, int chapter, int firstRow, int lastRow)
{
    const QList<QListWidgetItem *> found = list(w, "listBook")->findItems(book, Qt::MatchExactly);
    QCOMPARE(found.count(), 1);
    list(w, "listBook")->setCurrentItem(found.first());
    list(w, "listChapterNum")->setCurrentRow(chapter - 1);
    QListWidget *v = verseList(w);
    QVERIFY(lastRow < v->count());
    v->setCurrentRow(firstRow);
    v->selectionModel()->select(QItemSelection(v->model()->index(firstRow, 0),
                                               v->model()->index(lastRow, 0)),
                                QItemSelectionModel::ClearAndSelect);
}

QString where(BibleWidget &w)
{
    const QListWidgetItem *book = list(w, "listBook")->currentItem();
    const QListWidgetItem *chapter = list(w, "listChapterNum")->currentItem();
    return (book ? book->text() : QString("no book")) + " "
         + (chapter ? chapter->text() : QString("no chapter"));
}

QList<int> selectedRows(BibleWidget &w)
{
    QList<int> rows;
    for (const QModelIndex &i : verseList(w)->selectionModel()->selectedIndexes())
        rows << i.row();
    std::sort(rows.begin(), rows.end());
    return rows;
}

} // namespace

class TranslationTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void buttonShowsTheShortName();
    void clicksWrapRoundAndTellTheId();
    void verseIsKeptAcrossChapterNumbers();
    void settingsRouteReloadsSameBookNames();
    void severalVersesStaySelected();
    void partOfTheSelectionIsMissing();
    void nextIdOfTheSelectionIsUsed();
    void nearestVerseWhenMissing();
    void firstBookWhenTheChapterIsMissing();
    void noOpenVerseStartsAtFirstBook();
    void oneBible();
    void noBibleDisablesTheButton();
    void addedBibleNeedsNoRestart();
    void nothingIsProjected();
    void filterIsCleared();
    void searchResultsAreEmptied();
    void searchInTheBookWithoutABook();
    void missingHistoryEntryIsNotProjected();
    void focusStaysInTheVerseList();
    void openingAnotherVerseForgetsTheMissingEntry();
    void focusLeavesTheHiddenSearchResults();
    void ampersandInTheShortName();
    void languageChangeKeepsTheButton();
    void choiceSurvivesARestart();
};

void TranslationTest::initTestCase()
{
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(":memory:");
    QVERIFY2(db.open(), qPrintable(db.lastError().text()));
}

void TranslationTest::init()
{
    for (const char *table : { "BibleVersions", "BibleBooks", "BibleVerse", "Settings" })
        run(QString("DROP TABLE IF EXISTS %1").arg(table));

    // The CREATE TABLE text of src/sources/main.cpp
    run("CREATE TABLE 'BibleBooks' ('bible_id' INTEGER, 'id' INTEGER, 'book_name' "
        "TEXT, 'chapter_count' INTEGER DEFAULT 0)");
    run("CREATE TABLE 'BibleVerse' ('verse_id' TEXT, 'bible_id' TEXT, 'book' TEXT, "
        "'chapter' INTEGER, 'verse' INTEGER, 'verse_text' TEXT)");
    run("CREATE TABLE 'BibleVersions' ('id' INTEGER PRIMARY KEY  AUTOINCREMENT  NOT NULL, "
        "'bible_name' TEXT, 'abbreviation' TEXT, 'information' TEXT, 'right_to_left' INTEGER DEFAULT 0)");
    run("CREATE TABLE 'Settings' ('type' TEXT, 'sets' TEXT)");

    addVersion(1, "King James Version", "KJV");
    addRussian();
    addVersion(3, "New King James Version", "");

    QSqlQuery q;
    for (const FixtureBook &b : books) {
        q.prepare("INSERT INTO BibleBooks VALUES (?, ?, ?, ?)");
        q.addBindValue(b.bible);
        q.addBindValue(b.id);
        q.addBindValue(QString::fromUtf8(b.name));
        q.addBindValue(b.chapters);
        QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
    }
    for (const FixtureVerse &v : verses) {
        QString text = QString("%1 %2").arg(v.bible).arg(v.id);
        if (v.bible == 1 && text.endsWith("B001C001V001"))
            text += " God";                              // for the search test
        q.prepare("INSERT INTO BibleVerse VALUES (?, ?, ?, ?, ?, ?)");
        q.addBindValue(QString(v.id));
        q.addBindValue(QString::number(v.bible));
        q.addBindValue(QString::number(v.book));
        q.addBindValue(v.chapter);
        q.addBindValue(v.verse);
        q.addBindValue(text);
        QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
    }
}

void TranslationTest::buttonShowsTheShortName()
{
    BibleWidget w; load(w);
    QCOMPARE(button(w)->text(), QString("KJV"));
    QVERIFY(button(w)->toolTip().contains("King James Version"));
    button(w)->click();
    QCOMPARE(button(w)->text(), QString("RST"));
    button(w)->click();                                  // no abbreviation
    QVERIFY(button(w)->text().startsWith("New King"));
    QVERIFY(button(w)->text().length() <= 10);
    QVERIFY(button(w)->toolTip().contains("New King James Version"));
}

void TranslationTest::clicksWrapRoundAndTellTheId()
{
    BibleWidget w; load(w);
    QSignalSpy spy(&w, &BibleWidget::operatorBibleChanged);
    for (int i = 0; i < 3; ++i)
        button(w)->click();
    QCOMPARE(spy.count(), 3);
    QCOMPARE(spy.at(0).at(0).toString(), QString("2"));
    QCOMPARE(spy.at(1).at(0).toString(), QString("3"));
    QCOMPARE(spy.at(2).at(0).toString(), QString("1"));
}

void TranslationTest::verseIsKeptAcrossChapterNumbers()
{
    BibleWidget w; load(w); open(w, "Psalms", 23, 1, 1);
    button(w)->click();
    QCOMPARE(where(w), QString("Псалтирь 22"));
    QCOMPARE(selectedRows(w), QList<int>{1});
    QCOMPARE(verseList(w)->item(1)->text(), QString("2. 2 B019C023V002"));
    button(w)->click();
    QCOMPARE(where(w), QString("Psalms 23"));
}

void TranslationTest::settingsRouteReloadsSameBookNames()
{
    // Bibles 1 and 3 name their books alike, so a cache keyed on book name and
    // chapter would keep showing the old text. Only chapter 1 can show it:
    // selecting a book loads its first chapter, which replaces any other cache.
    {
        BibleWidget w; load(w); open(w, "Genesis", 1, 1, 1);
        load(w, "1", "3");
        QCOMPARE(verseList(w)->item(1)->text(), QString("2. 3 B001C001V002"));
    }
    BibleWidget w; load(w); open(w, "Psalms", 23, 1, 1);
    load(w, "1", "3");
    QCOMPARE(where(w), QString("Psalms 23"));
    QCOMPARE(selectedRows(w), QList<int>{1});
    QCOMPARE(verseList(w)->item(1)->text(), QString("2. 3 B019C023V002"));
    QCOMPARE(button(w)->text().left(8), QString("New King"));
}

void TranslationTest::severalVersesStaySelected()
{
    BibleWidget w; load(w); open(w, "Psalms", 23, 1, 2);
    button(w)->click();
    QCOMPARE(where(w), QString("Псалтирь 22"));
    QCOMPARE(selectedRows(w), (QList<int>{1, 2}));
}

void TranslationTest::partOfTheSelectionIsMissing()
{
    BibleWidget w; load(w); open(w, "Psalms", 23, 2, 3);
    button(w)->click();
    QCOMPARE(selectedRows(w), QList<int>{2});
}

void TranslationTest::nextIdOfTheSelectionIsUsed()
{
    BibleWidget w; load(w); open(w, "Genesis", 2, 0, 0);
    button(w)->click();
    QCOMPARE(where(w), QString("Бытие 2"));
    QCOMPARE(selectedRows(w), QList<int>{0});
}

void TranslationTest::nearestVerseWhenMissing()
{
    BibleWidget w; load(w); open(w, "Psalms", 23, 3, 3);
    button(w)->click();
    QCOMPARE(where(w), QString("Псалтирь 22"));
    QCOMPARE(selectedRows(w), QList<int>{2});
    button(w)->click();                                  // has verse 4: the place is not lost
    QCOMPARE(where(w), QString("Psalms 23"));
    QCOMPARE(selectedRows(w), QList<int>{3});
}

void TranslationTest::firstBookWhenTheChapterIsMissing()
{
    BibleWidget w; load(w); open(w, "Revelation", 1, 0, 0);
    button(w)->click();
    QCOMPARE(where(w), QString("Бытие 1"));
    QCOMPARE(selectedRows(w), QList<int>{0});
    button(w)->click();                                  // Bible 3 lacks it too
    button(w)->click();
    QCOMPARE(where(w), QString("Revelation 1"));
}

void TranslationTest::noOpenVerseStartsAtFirstBook()
{
    {
        BibleWidget w; load(w);
        filter(w)->setText("zzz");
        QCOMPARE(list(w, "listBook")->count(), 0);
        button(w)->click();
        QCOMPARE(where(w), QString("Бытие 1"));
    }
    {
        BibleWidget w; load(w); open(w, "Psalms", 23, 1, 1);
        verseList(w)->clearSelection();
        button(w)->click();
        QCOMPARE(where(w), QString("Псалтирь 22"));
        QCOMPARE(selectedRows(w), QList<int>{1});
    }
}

void TranslationTest::oneBible()
{
    run("DELETE FROM BibleVersions WHERE id > 1");
    BibleWidget w; load(w); open(w, "Psalms", 23, 1, 1);
    QSignalSpy spy(&w, &BibleWidget::operatorBibleChanged);
    button(w)->click();
    QCOMPARE(spy.count(), 0);
    QCOMPARE(button(w)->text(), QString("KJV"));
    QCOMPARE(selectedRows(w), QList<int>{1});
}

void TranslationTest::noBibleDisablesTheButton()
{
    for (const char *table : { "BibleVersions", "BibleBooks", "BibleVerse" })
        run(QString("DELETE FROM %1").arg(table));
    BibleWidget w;
    QSignalSpy spy(&w, &BibleWidget::operatorBibleChanged);
    for (const char *primary : { "none", "" }) {         // "" is left after deleting every Bible
        load(w, primary);
        QVERIFY(!button(w)->isEnabled());
        QVERIFY(QMetaObject::invokeMethod(&w, "on_btnOperatorBible_clicked"));
    }
    QCOMPARE(spy.count(), 0);
}

void TranslationTest::addedBibleNeedsNoRestart()
{
    run("DELETE FROM BibleVersions WHERE id > 1");
    BibleWidget w; load(w);
    addRussian();
    button(w)->click();
    QCOMPARE(button(w)->text(), QString("RST"));
}

void TranslationTest::nothingIsProjected()
{
    BibleWidget w; load(w); open(w, "Psalms", 23, 1, 1);
    w.sendToProjector(false);
    const QStringList shown = w.bible.currentIdList;
    QVERIFY(!shown.isEmpty());
    QSignalSpy spy(&w, &BibleWidget::goLive);
    button(w)->click();
    QCOMPARE(spy.count(), 0);
    QCOMPARE(w.bible.currentIdList, shown);
}

void TranslationTest::filterIsCleared()
{
    BibleWidget w; load(w);
    filter(w)->setText("Psalm");
    open(w, "Psalms", 23, 1, 1);
    button(w)->click();
    QCOMPARE(filter(w)->text(), QString());
    QCOMPARE(list(w, "listBook")->count(), 2);
    QCOMPARE(where(w), QString("Псалтирь 22"));
    QCOMPARE(selectedRows(w), QList<int>{1});
}

void TranslationTest::searchInTheBookWithoutABook()
{
    BibleWidget w; load(w);
    w.findChild<QLineEdit *>("lineEditBook")->setText("zzz");
    w.findChild<QLineEdit *>("search_ef")->setText("God");
    for (int range : { 1, 2 }) {
        w.findChild<QComboBox *>("comboBoxSearchRange")->setCurrentIndex(range);
        w.findChild<QPushButton *>("search_button")->click();
        QCOMPARE(list(w, "search_results_list")->count(), 1);
        w.findChild<QLineEdit *>("lineEditBook")->setText("zzz");
    }
    // The widget is deleted here with the results open. Two searches while it
    // was not on screen used to add their layout twice and crash.
}

void TranslationTest::searchResultsAreEmptied()
{
    BibleWidget w; load(w);
    w.findChild<QLineEdit *>("search_ef")->setText("God");
    w.findChild<QPushButton *>("search_button")->click();
    QCOMPARE(list(w, "search_results_list")->count(), 1);
    button(w)->click();
    QCOMPARE(list(w, "search_results_list")->count(), 0);
    QVERIFY(w.findChild<QPushButton *>("hide_result_button")->isHidden());
}

void TranslationTest::missingHistoryEntryIsNotProjected()
{
    BibleWidget w; load(w, "1", "2"); open(w, "Псалтирь", 22, 1, 1);
    QSignalSpy spy(&w, &BibleWidget::goLive);
    BibleHistory b;
    b.verseIds = "B066C001V001";                         // Revelation, not in RST
    w.addToHistory(b);
    QVERIFY(!w.setSelectedHistory(b));
    const QModelIndex entry = list(w, "history_listWidget")->model()->index(0, 0);
    QVERIFY(QMetaObject::invokeMethod(&w, "on_history_listWidget_doubleClicked",
                                      Q_ARG(QModelIndex, entry)));
    QCOMPARE(where(w), QString("Псалтирь 22"));
    QCOMPARE(selectedRows(w), QList<int>{});
    w.bible.currentIdList = QStringList{"live"};
    w.findChild<QPushButton *>("btnLive")->click();      // not the verse opened before
    QCOMPARE(spy.count(), 0);
    QCOMPARE(w.bible.currentIdList, QStringList{"live"}); // the live panel's ids stay

    button(w)->click();                                  // Bible 3 lacks it too
    button(w)->click();                                  // KJV has it
    QCOMPARE(where(w), QString("Revelation 1"));
    QCOMPARE(selectedRows(w), QList<int>{0});
    button(w)->click();
    open(w, "Псалтирь", 22, 1, 1);

    b.verseIds = "B019C023V001,B019C023V002";
    QVERIFY(w.setSelectedHistory(b));
    QCOMPARE(selectedRows(w), (QList<int>{0, 1}));
}

void TranslationTest::focusStaysInTheVerseList()
{
    BibleWidget w; load(w);
    w.resize(900, 600);
    w.show();
    w.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&w));
    verseList(w)->setFocus();
    open(w, "Psalms", 23, 0, 0);
    QTest::mouseClick(button(w), Qt::LeftButton);
    QCOMPARE(button(w)->text(), QString("RST"));
    QTest::keyClick(verseList(w), Qt::Key_Down);
    QCOMPARE(QApplication::focusWidget(), verseList(w));
    QCOMPARE(selectedRows(w), QList<int>{1});
}

void TranslationTest::openingAnotherVerseForgetsTheMissingEntry()
{
    run("DELETE FROM BibleVersions WHERE id = 3");
    BibleWidget w; load(w, "1", "2"); open(w, "Псалтирь", 22, 1, 1);
    QSignalSpy spy(&w, &BibleWidget::goLive);
    BibleHistory b;
    b.verseIds = "B066C001V001";                         // Revelation, not in RST
    QVERIFY(!w.setSelectedHistory(b));

    // A search result for the very verse that was open before
    w.findChild<QLineEdit *>("search_ef")->setText("B019C023V002");
    w.findChild<QPushButton *>("search_button")->click();
    QVERIFY(QMetaObject::invokeMethod(&w, "on_search_results_list_doubleClicked",
            Q_ARG(QModelIndex, list(w, "search_results_list")->model()->index(0, 0))));
    QCOMPARE(selectedRows(w), QList<int>{1});
    QCOMPARE(spy.count(), 1);

    // Emptying the verse field selects nothing, which is no reason to go back
    w.findChild<QLineEdit *>("verse_ef")->clear();
    button(w)->click();                                  // KJV, which has Revelation
    QCOMPARE(where(w), QString("Psalms 23"));
}

void TranslationTest::focusLeavesTheHiddenSearchResults()
{
    BibleWidget w; load(w);
    for (const char *id : { "B019C023V001", "B019C022V001" }) {
        BibleHistory b;
        b.verseIds = id;
        w.addToHistory(b);
    }
    w.resize(900, 600);
    w.show();
    w.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&w));
    w.findChild<QLineEdit *>("search_ef")->setText("God");
    w.findChild<QPushButton *>("search_button")->click();
    list(w, "search_results_list")->setFocus();
    list(w, "search_results_list")->setCurrentRow(0);
    QTest::mouseClick(button(w), Qt::LeftButton);
    QCOMPARE(QApplication::focusWidget(), verseList(w));
    QCOMPARE(list(w, "history_listWidget")->currentRow(), -1);
    QTest::keyClick(verseList(w), Qt::Key_Down);
    QCOMPARE(where(w), QString("Бытие 1"));
    QCOMPARE(selectedRows(w), QList<int>{1});

    // The Hide button itself
    w.findChild<QLineEdit *>("search_ef")->setText("B019C023V002");
    w.findChild<QPushButton *>("search_button")->click();
    QPushButton *hide = w.findChild<QPushButton *>("hide_result_button");
    hide->setFocus();
    hide->click();
    QCOMPARE(QApplication::focusWidget(), verseList(w));
    QCOMPARE(list(w, "history_listWidget")->currentRow(), -1);
}

void TranslationTest::ampersandInTheShortName()
{
    run("UPDATE BibleVersions SET abbreviation = 'A&B' WHERE id = 1");
    BibleWidget w; load(w);
    QCOMPARE(button(w)->text(), QString("A&&B"));
}

void TranslationTest::languageChangeKeepsTheButton()
{
    BibleWidget w; load(w);
    button(w)->setText("x");
    button(w)->setToolTip("x");
    QEvent change(QEvent::LanguageChange);
    QApplication::sendEvent(&w, &change);
    QCOMPARE(button(w)->text(), QString("KJV"));
    QVERIFY(button(w)->toolTip().contains("King James Version"));
}

void TranslationTest::choiceSurvivesARestart()
{
    Settings s;
    s.saveNewSettings();
    s.bibleSets.primaryBible = "1";

    s.bibleSets.setOperatorBible("2");
    s.saveSettings();
    Settings other;
    other.loadSettings();
    QCOMPARE(other.bibleSets.operatorBible, QString("2"));
    QCOMPARE(other.bibleSets.primaryBible, QString("1"));

    s.bibleSets.setOperatorBible("1");                   // the primary Bible itself
    s.saveSettings();
    Settings same;
    same.loadSettings();
    QCOMPARE(same.bibleSets.operatorBible, QString("same"));
    QCOMPARE(same.bibleSets.primaryBible, QString("1"));
}

QTEST_MAIN(TranslationTest)
#include "tst_translation.moc"
