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

#include "../headers/biblewidget.hpp"
#include "ui_biblewidget.h"
#include "../headers/song.hpp"
//#include <time.h>

//double diffclock(clock_t clock1,clock_t clock2)
//{
//        double diffticks=clock1-clock2;
//        double diffms=(diffticks*1000)/CLOCKS_PER_SEC;
//        return diffms;
//}

BibleWidget::BibleWidget(QWidget *parent) :
    QWidget(parent), ui(new Ui::BibleWidget)
{
    ui->setupUi(this);
    on_hide_result_button_clicked();

    chapter_validator = new QIntValidator(1, 1, ui->chapter_ef);
    verse_validator = new QIntValidator(1, 1, ui->verse_ef);

    ui->chapter_ef->setValidator( chapter_validator );
    ui->verse_ef->setValidator( verse_validator );

    highlight = new HighlighterDelegate(ui->search_results_list);
    ui->search_results_list->setItemDelegate(highlight);

    connect(ui->search_ef, &QLineEdit::returnPressed, this, &BibleWidget::on_search_button_clicked);

    // Default column proportions: Book | Chapter | Verse
    // Used only when no persisted splitter state exists yet.
    ui->columns_splitter->setSizes(QList<int>() << 220 << 60 << 600);
    ui->columns_splitter->setStretchFactor(0, 0);
    ui->columns_splitter->setStretchFactor(1, 0);
    ui->columns_splitter->setStretchFactor(2, 1);
}

BibleWidget::~BibleWidget()
{
    delete chapter_validator;
    delete verse_validator;
    delete ui;
}

void BibleWidget::changeEvent(QEvent *e)
{
    QWidget::changeEvent(e);
    switch (e->type()) {
    case QEvent::LanguageChange:
        ui->retranslateUi(this);
        updateOperatorBibleButton();
        break;
    default:
        break;
    }
}

void BibleWidget::setSettings(BibleVersionSettings &sets)
{
    QString initial_bible = mySettings.operatorBible;
    mySettings = sets;
    loadBibles(initial_bible);
}

void BibleWidget::loadBibles(QString initialId)
{
    // if operator bible = "same", then set it to primary bible
    if(mySettings.operatorBible == "same")
        mySettings.operatorBible = mySettings.primaryBible;

    // make sure that program does not drop if no bible is present
    if(mySettings.operatorBible == "none")
        ui->btnLive->setEnabled(false);
    else
        ui->btnLive->setEnabled(true);

    // Check if operator bible is different that what has been loaded already
    // If it is different, then reload the bible list and open the same verse again
    if(initialId!=mySettings.operatorBible)
    {
        const QList<QStringList> candidates = openVerseCandidates();

        // The search results and the filter hold book names of the old translation
        ui->search_results_list->clear();
        search_results.clear();
        if(!ui->hide_result_button->isHidden())
            on_hide_result_button_clicked();
        {
            // Without the blocker the filter would jump to the first book
            QSignalBlocker blocker(ui->lineEditBook);
            ui->lineEditBook->clear();
        }

        bible.setBiblesId(mySettings.operatorBible);
        bible.loadOperatorBible();

        // Two translations can share book names, so the cached chapter must go
        currentBook.clear();

        ui->listBook->clear();
        ui->listBook->addItems(bible.getBooks());

        int opened(0);
        while(opened<candidates.count() && !openVerses(candidates.at(opened)))
            ++opened;
        if(opened == candidates.count())
            ui->listBook->setCurrentRow(0);

        // Not the verse that was open: look for that one again at the next switch
        if(opened > 0)
            missing_ids = candidates.first();
    }

    updateOperatorBibleButton();
}

QList<QStringList> BibleWidget::openVerseCandidates()
{
    // What to look for in another translation, best first: the ids of the open
    // verses, then those of the other verses of the chapter, nearest first.
    // A verse that was not found and still is the last one opened comes first.
    QList<QStringList> candidates;
    if(!missing_ids.isEmpty())
        candidates << missing_ids;
    const int count = ui->chapter_preview_list->count();
    if(count == 0 || count != bible.previewIdList.count())
        return candidates;

    QStringList openIds;
    int first(-1);
    for(int i(0); i<count; ++i)
    {
        if(ui->chapter_preview_list->item(i)->isSelected())
        {
            if(first == -1)
                first = i;
            openIds << bible.previewIdList.at(i);
        }
    }
    if(first == -1)
    {
        first = qMax(0, ui->chapter_preview_list->currentRow());
        openIds << bible.previewIdList.at(first);
    }
    const int last = first + openIds.count() - 1; // the list selects contiguous rows only
    candidates << openIds;

    for(int distance(1); distance<count; ++distance)
    {
        if(first-distance >= 0)
            candidates << QStringList(bible.previewIdList.at(first-distance));
        if(first+distance > last && first+distance < count)
            candidates << QStringList(bible.previewIdList.at(first+distance));
    }
    return candidates;
}

bool BibleWidget::openVerses(const QStringList &ids)
{
    // Opens and selects the verses with these ids in the operator's Bible.
    // Returns false and changes nothing when it has none of them.

    // The id of a merged verse is several ids joined with commas
    const QStringList verse_ids = ids.join(",").split(",", Qt::SkipEmptyParts);

    const QStringList all_books = bible.getBooks();
    int book_row(-1), chapter(0);
    foreach (const QString &id, verse_ids)
    {
        int row(-1);
        if(bible.getVerseRef(id,row,chapter)
                && chapter >= 1 && chapter <= bible.books.at(row).chapterCount)
        {
            book_row = row;
            break;
        }
    }
    if(book_row == -1)
        return false;

    showBooks(all_books);
    ui->listBook->setCurrentRow(book_row);
    ui->listChapterNum->setCurrentRow(chapter-1);

    // Find the rows by id: the row is not always the verse number minus one
    int first(-1), last(-1);
    const int count = qMin(ui->chapter_preview_list->count(), int(bible.previewIdList.count()));
    for(int i(0); i<count; ++i)
    {
        foreach (const QString &id, bible.previewIdList.at(i).split(","))
        {
            if(verse_ids.contains(id))
            {
                if(first == -1)
                    first = i;
                last = i;
                break;
            }
        }
    }
    if(first == -1)
        return false;

    // Set the current row first, because its handlers reset the selection
    ui->chapter_preview_list->setCurrentRow(first);
    QAbstractItemModel *rows = ui->chapter_preview_list->model();
    ui->chapter_preview_list->selectionModel()->select(
                QItemSelection(rows->index(first,0), rows->index(last,0)),
                QItemSelectionModel::ClearAndSelect);
    return true;
}

void BibleWidget::showBooks(const QStringList &books)
{
    // Filling the list closes the open chapter and loads another one, so leave
    // it alone when it holds these books already. The number of books is not
    // enough: "3 John" would keep the one book left from "Mark".
    QStringList shown;
    for(int i(0); i<ui->listBook->count(); ++i)
        shown << ui->listBook->item(i)->text();
    if(shown == books)
        return;
    ui->listBook->clear();
    ui->listBook->addItems(books);
}

void BibleWidget::updateOperatorBibleButton()
{
    QSqlQuery sq;
    sq.prepare("SELECT bible_name, abbreviation FROM BibleVersions WHERE id = ?");
    sq.addBindValue(mySettings.operatorBible);
    if(sq.exec() && sq.first())
    {
        const QString name = sq.value(0).toString().trimmed();
        QString text = sq.value(1).toString().trimmed();
        if(text.isEmpty())
            text = name;
        if(text.length() > 10) // keep the button small
            text = text.left(9) + QChar(0x2026);
        text.replace("&", "&&"); // a single one would mark a shortcut
        ui->btnOperatorBible->setText(text);
        ui->btnOperatorBible->setToolTip(tr("Operator Bible: %1 (click for the next one)").arg(name));
        ui->btnOperatorBible->setEnabled(true);
    }
    else
    {
        ui->btnOperatorBible->setText("-");
        ui->btnOperatorBible->setToolTip("");
        ui->btnOperatorBible->setEnabled(false);
    }
}

void BibleWidget::on_btnOperatorBible_clicked()
{
    // Same query as the Bible lists in the settings, so the order is the same.
    // It is read at every click because Bibles can be added and removed.
    QStringList ids;
    QSqlQuery sq;
    sq.exec("SELECT bible_name, id FROM BibleVersions");
    while(sq.next())
        ids << sq.value(1).toString();
    if(ids.isEmpty())
        return;

    const QString old_id = mySettings.operatorBible;
    const QString new_id = ids.at((ids.indexOf(old_id) + 1) % ids.count());
    if(new_id == old_id)
        return;

    mySettings.operatorBible = new_id;
    loadBibles(old_id);
    emit operatorBibleChanged(new_id);
}

void BibleWidget::on_listBook_currentTextChanged(QString currentText)
{
    int s = ui->listBook->currentRow();
    if( s != -1 )
    {
        int max_chapter = bible.books.at(bible.getCurrentBookRow(currentText)).chapterCount;
        ui->listChapterNum->clear();
        for(int i=0; i<max_chapter; ++i)
            ui->listChapterNum->addItem(QString::number(i+1));
        chapter_validator->setTop(max_chapter);
        if( ui->listChapterNum->currentRow() != 0 )
            ui->listChapterNum->setCurrentRow(0);
    }
    else
    {
        // No bible book selected
        chapter_validator->setTop(1);
        ui->listChapterNum->clear();
    }
}

void BibleWidget::on_listChapterNum_currentTextChanged(QString currentText)
{
    int s = ui->listChapterNum->currentRow();
    if( s != -1 )
    {
        // This optimization is required in order for the bible filter entry field to work fast:
        if( currentBook != getCurrentBook() || currentChapter != currentText.toInt() )
        {
            currentBook = getCurrentBook();
            currentChapter = currentText.toInt();
            currentChapterList = bible.getChapter(bible.books.at(bible.getCurrentBookRow(currentBook)).bookId.toInt(), currentChapter);
        }

        ui->chapter_preview_list->clear();
        ui->chapter_preview_list->addItems(currentChapterList);
        ui->chapter_ef->setText(currentText);
        verse_validator->setTop(ui->chapter_preview_list->count());
        ui->chapter_preview_list->setCurrentRow(0);
    }
    else
    {
        ui->chapter_preview_list->clear();
    }
}

QString BibleWidget::getCurrentBook()
{
    return ui->listBook->currentItem()->text();
}

int BibleWidget::getCurrentChapter()
{
    return ui->listChapterNum->currentItem()->text().toInt();
}

/*
bool BibleWidget::eventFilter(QObject *object, QEvent *event)
{
    if (object == ui->spinVerse && event->type() == QEvent::KeyPress)
    {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::KeyDown) {
            qDebug() << "DOWN KEY";
            // Special tab handling
            return true;
        } else
            return false;
    }
    return false;
}
*/

void BibleWidget::on_chapter_preview_list_currentRowChanged(int currentRow)
{
    if(currentRow >= 0)
        missing_ids.clear(); // another verse was opened since
    ui->verse_ef->setText(QString::number(currentRow+1));
}

void BibleWidget::on_chapter_preview_list_doubleClicked(QModelIndex index)
{
    // Called when a chapter or verse is double clicked
    sendToProjector(true);
}

void BibleWidget::sendToProjector(bool add_to_history)
{
    QItemSelection selectedItems = ui->chapter_preview_list->selectionModel()->selection();
    if(selectedItems.count())
    {
        // Only with a selection: the live panel looks up its rows in this list
        bible.currentIdList = bible.previewIdList;
        // Get the caption string to show above the show list (right-most list)
        QString cap = QString("%1 %2").arg(ui->listBook->currentItem()->text()).arg(ui->listChapterNum->currentItem()->text());
        emit goLive(bible.verseList, cap,selectedItems);
        if (add_to_history)
            addToHistory();
    }
}

void BibleWidget::on_lineEditBook_textChanged(QString text)
{
    // Called when the bible book filter field is modified.
    QStringList all_books = bible.getBooks();

    // Remove trailing spaces:
    text = text.trimmed();

    int chapter = 0;
    int verse = 0;

    // Check whether the user entered a search string that include book, chapter,
    // and verse. For example: "1King 3 13"
    QStringList search_words = text.split(" ");

    // Allows the user to use more than one space as a seperator:
    search_words.removeAll("");

    if( search_words.count() > 1 )
    {
        bool ok;
        int num1 = search_words.last().toInt(&ok);
        if( ok )
        {
            chapter = num1;
            search_words.removeLast();
            if( search_words.count() > 1 )
            {
                bool ok2;
                int num2 = search_words.last().toInt(&ok2);
                if( ok2 )
                {
                    search_words.removeLast();
                    chapter = num2;
                    verse = num1;
                }
            }
            text = search_words.join(" ");
        }
    }

    // Now search all books to find the matching book:
    if( text.isEmpty() )
    {
        // Show all bible books
        showBooks(all_books);
    }
    else
    {
        // Show only the bible books that match the filter
        QStringList filtered_books;
        if( text.at(0).isDigit() )
        {
            // First character of filter text is a number. Special search, where the
            // first character must be the first character of the first word of the book;
            // while the rest of the filter must be the beginning of the second book word.
            QString num_str(text.at(0));
            QString name_str = text.remove(0, 1);
            // Allow for space inbetween num_str and name_str e.g. "1 Peter"
            name_str = name_str.trimmed();
            for(int i=0; i<all_books.count(); i++)
            {
                QString book = all_books.at(i);
                QStringList book_words = book.split(" ");

                if( ! book_words.at(0).startsWith(num_str) )
                    continue;
                if( !book_words.at(1).startsWith(name_str, Qt::CaseInsensitive) )
                    continue;

                filtered_books.append(book);
            }
        }
        else
            filtered_books = all_books.filter(text, Qt::CaseInsensitive);

        showBooks(filtered_books);
    }

    if( ui->listBook->count() > 0 )
        // Select the first row. This will take a longer time only if it will cause
        // a new chapter to be loaded into the preview
        ui->listBook->setCurrentRow(0);

    if( chapter != 0 && chapter <= ui->listChapterNum->count() )
    {
        if( ui->listChapterNum->currentRow() != (chapter-1) )
            ui->listChapterNum->setCurrentRow(chapter-1);
        if( verse != 0 && verse <= ui->chapter_preview_list->count() )
            ui->chapter_preview_list->setCurrentRow(verse-1);
    }
}

void BibleWidget::on_btnLive_clicked()
{
    sendToProjector(true);
}

void BibleWidget::on_verse_ef_textChanged(QString new_string)
{
    int value = new_string.toInt();
    ui->chapter_preview_list->setCurrentRow(value-1);
}

void BibleWidget::on_chapter_ef_textChanged(QString new_string)
{
    int value = new_string.toInt();
    ui->listChapterNum->setCurrentRow(value-1);
}

void BibleWidget::on_search_button_clicked()
{
    QString search_text = ui->search_ef->text();
    search_text = clean(search_text); // remove all none alphanumeric charecters

    // Make sure that there is some text to do a search for, if none, then return
    if(search_text.count()<1)
    {
        ui->search_ef->clear();
        ui->search_ef->setPlaceholderText(tr("Please enter search text"));
        return;
    }

    emit setWaitCursor();
    int type = ui->comboBoxSearchType->currentIndex();
    int range = ui->comboBoxSearchRange->currentIndex();
    if(!isChapterOpen())
        range = 0; // no book or chapter is open to search in

    QRegularExpression rx, rxh;
    rx.setPatternOptions(QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    search_text.replace(" ","\\W*");
    if(type == 0)
    {
        // Search text phrase
        rx.setPattern(search_text);
        rxh.setPattern(search_text);
    }
    else if(type == 1)
    {
        // Search whole word exsact phrase only
        rx.setPattern("\\b"+search_text+"\\b");
        rxh.setPattern("\\b"+search_text+"\\b");
    }
    else if(type == 2)
    {
        // Search begining of every line
        rx.setPattern("^"+search_text);
        rxh.setPattern(search_text);
    }
    else if(type == 3 || type == 4)
    {
        // Search for any of the search words
        search_text.replace("\\W*","|");
        rx.setPattern("\\b("+search_text+")\\b");
        rxh.setPattern("\\b("+search_text+")\\b");
    }

    highlight->highlighter->setHighlightText(rxh.pattern()); // set highlighting rule

    if(range == 0) // Search entire Bible
        search_results = bible.searchBible((type == 4),rx);
    else if(range == 1) // Search current book only
        search_results = bible.searchBible((type == 4),rx,
                                           bible.books.at(bible.getCurrentBookRow(ui->listBook->currentItem()->text())).bookId.toInt());
    else if (range == 2) // Search current chapter only
        search_results = bible.searchBible((type == 4),rx,
                                           bible.books.at(bible.getCurrentBookRow(ui->listBook->currentItem()->text())).bookId.toInt(),
                                           ui->listChapterNum->currentItem()->text().toInt());

    ui->search_results_list->clear();

    if (!search_results.isEmpty()) // If have results, then show them
    {
        if(ui->result_label->isHidden())
        {
            ui->lineEditBook->clear();
            hidden_splitter_state = ui->results_splitter->saveState();
            ui->result_label->show();
            ui->result_count_label->show();
            ui->search_results_list->show();
            ui->hide_result_button->show();
            ui->search_layout->addItem(ui->results_layout);
            ui->results_splitter->restoreState(shown_splitter_state);
        }
        QStringList verse_list;
        int count = search_results.count();

        ui->result_count_label->setText(tr("Total\nresutls:\n%1").arg(count));

        for(int i(0);i<count;i++)
            verse_list.append(search_results.at(i).verse_text);
        ui->search_results_list->addItems(verse_list);
    }
    else // If no relust, notify the user and hide result list
        ui->result_count_label->setText(tr("No search\nresults."));

    emit setArrowCursor();
}

void BibleWidget::on_hide_result_button_clicked()
{
    // Hiding the results would hand their focus to the history list, which
    // opens an entry when it gets the focus. Ask the window, because the
    // settings dialog may be the active one.
    QWidget *focused = window()->focusWidget();
    if(focused && (focused == ui->search_results_list || focused == ui->hide_result_button))
        ui->chapter_preview_list->setFocus();

    shown_splitter_state = ui->results_splitter->saveState();
    ui->result_label->hide();
    ui->result_count_label->hide();
    ui->search_results_list->hide();
    ui->hide_result_button->hide();
    ui->search_layout->removeItem(ui->results_layout);
    ui->results_splitter->restoreState(hidden_splitter_state);
}

void BibleWidget::on_search_results_list_currentRowChanged(int currentRow)
{
    if (currentRow >=0)
    {
        QStringList all_books = bible.getBooks();

        showBooks(all_books);

        int row = all_books.indexOf(search_results.at(currentRow).book);
        ui->listBook->setCurrentRow(row);

        ui->chapter_ef->setText(search_results.at(currentRow).chapter);
        ui->verse_ef->setText(search_results.at(currentRow).verse);
    }
}

void BibleWidget::on_search_results_list_doubleClicked(QModelIndex index)
{
    on_search_results_list_currentRowChanged(index.row());
    on_btnLive_clicked();
}

void BibleWidget::addToHistory()
{
    BibleHistory b = getCurrentVerse();
    history_items.append(b);
    ui->history_listWidget->addItem(b.captionLong);
    // Scroll to latest history item
    ui->history_listWidget->scrollToBottom();
}

void BibleWidget::addToHistory(BibleHistory &b)
{
    history_items.append(b);
    ui->history_listWidget->addItem(b.captionLong);
}

void BibleWidget::clearHistory()
{
    ui->history_listWidget->clear();
    history_items.clear();
}

void BibleWidget::on_history_listWidget_currentRowChanged(int currentRow)
{
    if (currentRow >= 0)
    {
        BibleHistory bh = history_items.at(currentRow);
        setSelectedHistory(bh);
    }
}

bool BibleWidget::setSelectedHistory(BibleHistory &b)
{
    // Returns false when the operator's Bible does not have the verses. Then
    // nothing stays selected, or Go Live would project the verse opened before.
    const QStringList ids = b.verseIds.split(",");
    if(openVerses(ids))
        return true;
    ui->chapter_preview_list->setCurrentRow(-1);
    ui->verse_ef->clear(); // so that entering the same verse again selects it
    missing_ids = ids;
    return false;
}

void BibleWidget::on_history_listWidget_doubleClicked(QModelIndex index)
{
    if(index.row() < 0 || index.row() >= history_items.count())
        return;
    BibleHistory bh = history_items.at(index.row());
    if(setSelectedHistory(bh))
        sendToProjector(false);
}

QByteArray BibleWidget::getHiddenSplitterState()
{
    if(ui->hide_result_button->isHidden())
        hidden_splitter_state = ui->results_splitter->saveState();
    return hidden_splitter_state;
}

QByteArray BibleWidget::getShownSplitterState()
{
    if(!ui->hide_result_button->isHidden())
        shown_splitter_state = ui->results_splitter->saveState();
    return shown_splitter_state;
}

void BibleWidget::setHiddenSplitterState(QByteArray& state)
{
    hidden_splitter_state = state;
    ui->results_splitter->restoreState(hidden_splitter_state);
}

void BibleWidget::setShownSplitterState(QByteArray& state)
{
    shown_splitter_state = state;
}

QByteArray BibleWidget::getColumnsSplitterState()
{
    return ui->columns_splitter->saveState();
}

void BibleWidget::setColumnsSplitterState(QByteArray& state)
{
    if(!state.isEmpty())
        ui->columns_splitter->restoreState(state);
}

BibleHistory BibleWidget::getCurrentVerse()
{
    BibleHistory b;
    QString selected_ids;

    QString book = ui->listBook->currentItem()->text();
    QString chapter = ui->chapter_ef->text();

    int first_selected(-1),last_selected(-1);
    for(int i(0);i<ui->chapter_preview_list->count();++i)
    {
        if(ui->chapter_preview_list->item(i)->isSelected())
        {
            if(first_selected == -1)
                first_selected = i;
            last_selected = i;
            selected_ids += bible.previewIdList.at(i) + ",";
        }
    }
    selected_ids.chop(1);

    QString verse_text = ui->chapter_preview_list->item(first_selected)->text().trimmed();
    b.verseIds = selected_ids;

    if(first_selected==last_selected)
    {
        b.caption = book + " " + chapter + ":" + QString::number(first_selected+1);
        b.captionLong = book + " " + chapter + ":" + verse_text;
    }
    else
    {   // Create multi verse caption for display
        int f(first_selected+1), l(last_selected+1),j(0);
        QString v=verse_text,p=".";
        while(v.at(j)!=p.at(0))
            ++j;
        v = v.remove(0,j);

        b.caption = book + " " + chapter + ":" + QString::number(f) + "-" + QString::number(l);
        b.captionLong = book + " " + chapter + ":" + QString::number(f) + "-" + QString::number(l) + v + "...";
    }

    return b;
}

bool BibleWidget::isVerseSelected()
{
    if(ui->chapter_preview_list->selectedItems().count() >= 1)
        return true;
    else
        return false;
}

bool BibleWidget::isChapterOpen()
{
    return ui->listBook->currentItem() && ui->listChapterNum->currentItem();
}

void BibleWidget::setBibleBookActive()
{
    ui->lineEditBook->setFocus();
    ui->lineEditBook->selectAll();
}

void BibleWidget::setBibleSearchActive()
{
    ui->search_ef->setFocus();
    ui->search_ef->selectAll();
}
