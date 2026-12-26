#ifndef DISPLAYDRAWING_HPP
#define DISPLAYDRAWING_HPP

#include <QSGRendererInterface>
#include <QString>
#include <QStringList>

// What draws the picture of the display window. The choice is made in Settings
// and read once at startup, before the first window exists. It is kept in
// QSettings, like the UI scale, because the database is not open that early.
namespace DisplayDrawing {

QStringList choices();                // in the order Settings shows them, standard first
QString choice();                     // the saved one, or the standard
void setChoice(const QString &name);

QSGRendererInterface::GraphicsApi graphicsApi(); // for the saved choice
QString apiName(QSGRendererInterface::GraphicsApi api); // for the display log

} // namespace DisplayDrawing

#endif // DISPLAYDRAWING_HPP
