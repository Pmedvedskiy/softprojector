# Lessons

## 2026-05-30 — Build needs Qt 6.4+, not Ubuntu 22.04's apt Qt 6.2
**Rule:** Build with Qt 6.4+ (currently using 6.8.3 from `aqt` installed at `~/Qt/6.8.3/gcc_64`). Don't try Ubuntu 22.04's `qt6-base-dev` (6.2.4).
**Why:** Upstream commit `2c8f9a9 "Migrage few text parsing items"` added `using namespace Qt::StringLiterals;` and `"..."_L1` literals in `src/sources/managedatadialog.cpp`. Both require Qt 6.4. Qt 6.2 fails with `'StringLiterals' is not a namespace-name` and `unable to find string literal operator 'operator""_L1'`.
**How to apply:** When setting up a build env (or telling someone else how to), use `aqt install-qt linux desktop 6.8.3 linux_gcc_64 -O ~/Qt -m qtmultimedia`. Invoke as `~/Qt/6.8.3/gcc_64/bin/qmake6` and run with `LD_LIBRARY_PATH=~/Qt/6.8.3/gcc_64/lib QT_PLUGIN_PATH=~/Qt/6.8.3/gcc_64/plugins`.

## 2026-05-30 — Vendored `qmediaplaylist.h` needs a sibling `qmediaenumdebug.h`
**Rule:** `3rdparty/headers/qmediaplaylist.h` includes `qmediaenumdebug.h`, which Qt removed in 6.5+. A vendored copy lives next to it in `3rdparty/headers/qmediaenumdebug.h`; the include is the quoted form `"qmediaenumdebug.h"`.
**Why:** `qmediaenumdebug.h` was a Qt private QtMultimedia header dropped when `QMediaPlaylist` was removed in Qt 6. The vendored `QMediaPlaylist` still expands `Q_MEDIA_ENUM_DEBUG` against its own enums. Nothing in the project actually streams those enums to qDebug, so the macro could also be made a no-op — but keeping the original definition keeps the vendored Qt code unchanged in spirit.
**How to apply:** If `qmediaplaylist.h` ever gets resynced from upstream Qt, re-vendor `qmediaenumdebug.h` from a Qt ≤6.4 source tree and keep the include quoted.

## 2026-05-30 — Qt5→Qt6 multimedia migration is incomplete in the media widgets
**Rule:** `MediaWidget`, `MediaControl`, `ProjectorDisplayScreen` still wire up Qt5-era `QMediaPlayer` signals/slots (`stateChanged`, `volumeChanged`, `error(Error)`, `setVolume`, `setMuted`, `videoAvailableChanged`). Connects fail silently at runtime.
**Why:** In Qt 6 `QMediaPlayer` lost volume/muting (moved to `QAudioOutput`), renamed `stateChanged → playbackStateChanged(PlaybackState)`, renamed `error → errorChanged(Error,QString)`, removed `videoAvailableChanged`. The upstream Qt6 migration PR landed the type changes but not all the connect call sites.
**How to apply:** Don't rely on the in-app media player working until these are migrated. If asked to fix media playback, the broken connect calls are visible at startup in stderr — fix them at the `connect(...)` call sites in `mediawidget.cpp`, `mediacontrol.cpp`, `projectordisplayscreen.cpp`. Check whether upstream has fixed them first to avoid merge conflicts.

## 2026-05-30 — Don't commit design/spec docs, only commit features
**Rule:** Do not `git commit` brainstorming design specs or planning docs. Commit only actual feature/code changes.
**Why:** User stopped a commit of a design spec saying "just commit features." Specs can live on disk as working notes but stay out of git history.
**How to apply:** When a workflow (e.g. the brainstorming skill) says to commit a design doc, skip the commit step. Write the spec file if useful, then go straight to implementing and commit only the code.

## 2026-09-01 - `gh` resolves to the upstream repo here; always pass `-R`
**Rule:** In this checkout, run every `gh` command with `-R pmedvedskiy/softprojector` (or rely on `git config remote.origin.gh-resolved base`, set on 2026-09-01; the installed gh predates `gh repo set-default`), and test-compile Windows-only code with `gh workflow run windows-installer.yml --ref pmedvedskiy/customizations -f version=<ver>-rc1` before pushing a `v*` tag.
**Why:** With both `origin` and `upstream` remotes present, `gh` prefers `upstream`, so `gh release list` / `gh run list` silently showed SoftProjector/softprojector (no v2.2.1 release, only upstream Linux runs) and looked like the fork's release was missing. Separately, `#ifdef Q_OS_WIN` code cannot be compiled from WSL2, and a broken tag build would need a re-tag; the manual dispatch with a branch ref works even though the workflow is not on `master`.
**How to apply:** Any time you query releases, runs, or trigger workflows for this fork; any time a change touches Windows-only code before cutting a release tag.

## 2026-09-01 - Qt 6 containers no longer tolerate bad indexes; test with an empty database
**Rule:** Any `removeAt()` / `at()` / `remove()` whose index comes from a combo box or `indexOf()` must be range-checked (an empty combo reports `currentIndex() == -1`). Before shipping, exercise the app against a freshly created `spData.sqlite` (no bibles, no songs, no themes), not just the populated one in `src/unix_build/bin`.
**Why:** Upstream code relied on Qt 5's `QList::removeAt()` silently ignoring out-of-range indexes. Qt 6 erases unchecked in release builds, so Settings crashed on a fresh install (`BibleSettingWidget::updateSecondaryBibleMenu`, fixed in 9265cb8 / v2.2.3). The church PC never showed it because it has bibles installed.
**How to apply:** When touching or reviewing code migrated from Qt 5, grep for `removeAt(`, `.at(`, `[` with combo-box or `indexOf` indexes. To reproduce GUI crashes from WSL2 without click automation: copy the binary alone into an empty dir (fresh DB), run under `gdb -batch` with `-platform offscreen`, break in `SoftProjector::positionDisplayWindow` to grab `this` (store it in a variable NOT named `$sp` / `$pc` / `$fp`, those are gdb registers), break on `QApplication::exec`, then `call ((SoftProjector*)$var)->on_actionSettings_triggered()`; a crash gives a backtrace, a timeout means the dialog opened. Build with `CONFIG+=force_debug_info` and `make -B` (make does not rebuild on flag changes) for line numbers; add `-fsanitize=address` for memory errors.

## 2026-10-06 - QRegularExpression needs UseUnicodePropertiesOption for non-Latin text
**Rule:** Every `QRegularExpression` that uses `\w`, `\W` or `\b` on user or verse text must set `QRegularExpression::UseUnicodePropertiesOption` (combined with `CaseInsensitiveOption` where that is used).
**Why:** Upstream's Qt 5 to 6 migration (commit b405594) swapped `QRegExp` for `QRegularExpression`, whose word classes are ASCII-only by default. The shared `clean()` in `src/sources/song.cpp` wiped Cyrillic search text to an empty string, so Bible search answered "Please enter search text" for Russian input, and word-boundary searches never matched. Fixed on 2026-10-06 in `clean()`, the Bible widget, `Bible::searchBible` and the result highlighter. The two song-search regexes in `songwidget.cpp` (whole-word and all-words) and the song filter in `song.cpp` were fixed on 2026-12-21 and are pinned by `tests/songsearch/`.
**How to apply:** When adding or touching any regex over text, add the option. Regression tests live in `tests/search/` (build and run steps in the `.pro` header); run them after touching search code.

## 2026-10-06 - Upstream's Qt 6 migration commits broke behaviour silently; run the test projects after every sync
**Rule:** After merging upstream, build and run every project under `tests/` (search, songsearch, translation, layout, wheelguard, displayborder, app) before trusting the app, and treat any upstream commit titled "migrate" or "Migrage" as suspect.
**Why:** Two upstream migration commits changed semantics without changing behaviour visibly in English: b405594 made the search regexes ASCII-only (see the entry above), and 2c8f9a9 replaced the hex decode in `Settings::textToByt` with `text.toUtf8()`, so no saved splitter layout (including the Bible column widths added in May) was ever restored. The user reported both as "search doesn't work" and "layout doesn't save".
**How to apply:** The test projects pin both behaviours. Build steps are in each `.pro` header; `tests/common.pri` holds the shared source list.

## 2026-10-06 - Testing wheel propagation needs a spontaneous event sent through notify()
**Rule:** In a QtTest that checks whether a wheel event reaches a parent (for example a scroll area), build the `QWheelEvent`, call `QSpontaneKeyEvent::setSpontaneous(&event)` from `<QtTest/qtestspontaneevent.h>`, and dispatch it with `qApp->notify(target, &event)`, never `QApplication::sendEvent`.
**Why:** `QApplication::notify` only walks the parent chain for spontaneous wheel events, and `sendEvent()` clears the spontaneous flag before dispatching. The WheelGuard scroll test failed twice for that reason while the guard itself was correct; a probe logging which widgets received the event showed it.
**How to apply:** Any test around `WheelGuard`, scroll areas, or other event filters that rely on an ignored event propagating. Production code can simply `event->ignore(); return true;` in the filter.

## 2026-10-06 - Display window: the picture must not cover the whole monitor (rewritten 2026-12-22)
**Rule:** The full screen display window is exactly as large as its monitor and keeps a WS_BORDER inside it, so the picture is 1 px smaller on every side. `ProjectorDisplayScreen::nativeEvent` paints that border black, because a visible frame is not wanted. Never let the picture cover the whole monitor again, and keep Direct3D as the standard on Windows.
**Why:** What the church PC showed: 2.2.1 (Direct3D, no border) went black; 2.2.3 (Direct3D, border inside the monitor) did not; 2.3.0 rc2 (OpenGL, no border) and rc7 (OpenGL, border 1 px outside the monitor) did. A picture that covers the monitor is the one thing all three bad versions share, and it is Microsoft's condition for giving the monitor to the window directly. rc6 and rc7 kept the border but lost what made it work. This version is not proven at church yet.
**How to apply:** `tests/displayborder/` pins the rectangles and the black border, but its Windows half runs only in the `Windows Installer` workflow, so dispatch that after touching this code. In Qt 6.8.3 `QWidget::showEvent` comes after the native window is already full screen, and setting the flag then only changes the style, so `showEvent` has to ask for the monitor rectangle once more. `setWindowFlags()` on a display that has been shown keeps the native window and gives it a title bar while Qt still counts it as full screen, so `showEvent` also puts the full screen style back. If the blackout returns, Settings > General > "Draw the display with" and `C:\ProgramData\SoftProjector\display-log.txt` tell the causes apart. When a fix works on a PC you cannot reach, list everything that differs from the version that worked before "improving" it.

## 2026-10-06 - "Right-most panel" means the live chapter panel of the main window, not the Bible tab
**Rule:** When the user talks about the panel that shows the presented chapter or verse, that is `listShow` (header `labelShow`, radio `rbMultiVerse`) at the far right of the main window in `src/ui/softprojector.ui`. The Bible tab's `chapter_preview_list` is the browsing list and stays on what the operator is reading, which can be a different chapter.
**Why:** The first version of the verse-list zoom (2026-10-06, f788eaf) put the A-/A+ buttons on the Bible tab's preview list. The user corrected it with a screenshot: they browse Luke 3 on the left while Mark 4 stays presented on the right, and the zoom belongs to the presented panel.
**How to apply:** Any feature described as "where the current projected verse is", "the presented chapter", or "the right-most panel". The main window's `listShow` is shared by songs, announcements and pictures, so changes to it affect those too.

## 2026-10-13 - Custom painting must honour the device pixel ratio; never go through a logical-size QPixmap
**Rule:** When a delegate or widget paints by hand, draw straight onto the painter it was given (or size any intermediate QPixmap by `devicePixelRatioF()` and set the pixmap's ratio). Never render into `QPixmap(rect.size())` and blit it.
**Why:** `HighlighterDelegate::drawDisplay` (search results in the Bible and song tabs) rendered the text into a 1x pixmap and scaled it onto the view, so on the church PC (Windows display scaling) and under the app's own UI scale setting (`QT_SCALE_FACTOR` in main.cpp) the results looked blurry while every other list was sharp. Reported 2026-10-13 as "the search results look low resolution", fixed by drawing the QTextDocument directly.
**How to apply:** Any new delegate, overlay or off-screen rendering. This app runs with a device pixel ratio above 1 whenever the UI scale setting is not 1.0, even on an ordinary monitor, so test painting code at `dpr = 2`: `tests/search` has a reference-render comparison to copy.

## 2026-10-13 - A green installer build can still be missing the VC++ runtime; compare the artifact size
**Rule:** After any change to `.github/workflows/windows-installer.yml`, check the rc artifact size against the previous rc (about 48 MB with the VS 2026 runtime, 52 MB with the VS 2022 one, about 29 MB without) and read the "List packaged files" step, which prints every bundled file with its size, before handing the installer out. The workflow now fails if `vc_redist.x64.exe` is missing after windeployqt.
**Why:** Commit 03ffdf6 replaced the msvc-dev-cmd action with a `vcvars64.bat` call inside the build step. That action had exported the MSVC variables to every later step; the call only sets them for its own step, so windeployqt (a later step) could not find the runtime, and `packaging/windows/softprojector.iss` runs vc_redist with `skipifdoesntexist`, so rc3 of 2.3.0 built green and 23 MB too small. Fixed by writing VCINSTALLDIR and VCToolsRedistDir to GITHUB_ENV from the build step and adding the existence check. A second size drop (52 to 48 MB) was the runner image: in the week of 2026-10-13 `windows-latest` became `windows-2025-vs2026`, so builds now use MSVC 14.51 and bundle the 18.7 MB VS 2026 redistributable instead of the 25 MB VS 2022 one; the manifest step was added to tell such cases apart from missing files.
**How to apply:** Any workflow edit that moves, removes or reorders steps around the MSVC environment, and any new file the installer picks up with a skip-if-missing flag: add a hard check in the workflow rather than trusting the green tick.

## 2026-12-21 - A Qt test that dies early on a Windows runner prints nothing
**Rule:** Run Qt programs in a workflow with `QT_FORCE_STDERR_LOGGING=1` and echo `%errorlevel%` after them.
**Why:** The first run of `tests/displayborder` in the `Windows Installer` workflow failed with exit code 1 and no output at all, because without a console Qt sends its messages to the debugger only. With the variable set, the next run showed a real fault.
**How to apply:** Any new workflow step that starts a Qt program.

## 2026-12-21 - Push to the fork over ssh
**Rule:** Push with `git push git@github.com:pmedvedskiy/softprojector.git <branch>`.
**Why:** `origin` is an https address with no credential helper on this PC, so `git push origin` fails with "could not read Username", while GitHub is set up here over ssh.
**How to apply:** Any push from a session, until the user changes the address of `origin`.

## 2026-12-21 - Bind text in every SQL statement, and set every on/off value in the constructor
**Rule:** Text the user typed goes into a query with `prepare()` and `addBindValue()`, never with `arg()` or `+`. Every `bool` member gets its value in the constructor.
**Why:** `saveSchedule` put the song title into the SQL text, so "I'll Fly Away" broke the statement and the song was missing from the saved file, with no message because nothing checks `exec()`. `ImageGenerator` left three on/off values unset, so leftover memory could paint black over every background picture. Neither shows in a test with plain titles and clean memory.
**How to apply:** Any new query or member. `tests/app` runs the whole program: put a title with an apostrophe in its fixtures, and build the object in memory full of ones to catch an unset value.

## 2026-12-22 - A drop event in a test needs a drag-enter event first
**Rule:** To test a drop, send a `QDragEnterEvent` with `QApplication::sendEvent` before the `QDropEvent`, and check that a new test fails for the reason you expect before trusting it as proof of a fault.
**Why:** `QApplication::notify` only passes a drop to the widget that accepted the drag, so a drop sent alone is thrown away without a word. The media file test in `tests/app` failed on the old code for that reason, which looked like the apostrophe fault it was meant to show, and went on failing after the fix.
**How to apply:** Any test of `dropEvent` (media library, pictures). Rerun a corrected test against the old code (`git show HEAD:<file>`) to see the real failure.

## 2026-12-22 - A main window that really closes in a test makes every later dialog fail
**Rule:** In `tests/app`, only call `window.close()` where the window must stay open. When it closes, every later dialog in the same run returns at once without opening, so run each failing test alone before trusting it (`./tst_app "name:row"`).
**Why:** `closeEvent` calls `QCoreApplication::exit(0)`, and without a running main loop Qt stays in its quitting state, where `QDialog::exec()` returns immediately. One real failure ("close program" did not ask) turned later dialog tests red for the wrong reason.
**How to apply:** Any test that closes `SoftProjector`, and any run where many dialog tests report 0 messages after a first failure.

## 2026-12-22 - Translations: edit the .ts file, the installer build makes the .qm
**Rule:** Put a new `tr()` text into all five `src/translations/softpro_*.ts` files with its translation. The installer workflow runs `lrelease` on them; the `.qm` files in the repository are older and are only used when someone copies them by hand.
**Why:** The workflow used to copy the `.qm` files from the repository, which nobody had rebuilt since before the fork, so every message added since showed in English on a Russian screen. An empty finished translation is safe: Qt shows the English text.
**How to apply:** Any new or changed user-visible text. `messagesAreTranslated` in `tests/app` builds the files the same way and checks the schedule messages; add new ones to its list.

## 2026-12-22 - Windows shows a new Qt Quick window white until its first picture
**Rule:** Keep the black fill in `ProjectorDisplayScreen::eventFilter` and the black palette; `QQuickView::setColor` alone does not stop the flash.
**Why:** Measured on a Windows runner by reading the middle pixel every millisecond: the rc7 window was white for about 130 ms at 10 of 10 first openings with OpenGL and 4 of 10 with Direct3D, the filled one at 0 of 20.
**How to apply:** Any new window with a graphics surface that people in the room can see. Measure again after a Qt update: `tests/displayborder` draws in software and cannot show this flash.

## 2026-12-25 - Enter in a box is `returnPressed`, never a shortcut on a button
**Rule:** Connect `returnPressed` of the box that Enter belongs to; do not give a button the shortcut "Return" in a `.ui` file. Before trusting a report about a key, press it in `tests/app` with the window active, in Return, keypad Enter and with the shortcut's delay (`animateClick`, 100 ms) in mind.
**Why:** The Search buttons of the Bible and Songs tabs had that shortcut. It took the main Enter key from the whole window, the live panel too, but not the Enter of the number pad. Its text is also translated ("Zurück", "Вернуться"), which is no key, so in other languages Enter fell through to the main window and moved the live slide. The check of 2026-12-22 saw only that second half.
**How to apply:** Any new key in this program. The other shortcuts in the `.ui` files are translatable too (German has "Löschen" for Del and "Ctrl-O"): mark a new one `notr="true"`.
