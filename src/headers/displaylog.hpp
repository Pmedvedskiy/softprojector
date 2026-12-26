#ifndef DISPLAYLOG_HPP
#define DISPLAYLOG_HPP

#include <QString>

// A short text file, display-log.txt, next to the database. It tells what the
// graphics card and the screens are and when the display window opened, closed
// and drew, so a fault that only one PC has can be looked at afterwards.
// Nothing is written before start(). Use it from the main thread only.
namespace DisplayLog {

void start(const QString &folder);
void write(const QString &line);

} // namespace DisplayLog

#endif // DISPLAYLOG_HPP
