#include "../headers/displaydrawing.hpp"

#include <QSettings>

namespace {
const char key[] = "displayDrawing";
}

QStringList DisplayDrawing::choices()
{
    return {"standard", "opengl", "software"};
}

QString DisplayDrawing::choice()
{
    const QString saved = QSettings("SoftProjector", "SoftProjector").value(key).toString();
    return choices().contains(saved) ? saved : choices().first();
}

void DisplayDrawing::setChoice(const QString &name)
{
    QSettings("SoftProjector", "SoftProjector").setValue(key, name);
}

QSGRendererInterface::GraphicsApi DisplayDrawing::graphicsApi()
{
    const QString name = choice();
    if(name == "software")
        return QSGRendererInterface::Software;
#ifdef Q_OS_WIN
    if(name != "opengl")
        return QSGRendererInterface::Direct3D11;
#endif
    return QSGRendererInterface::OpenGL;
}

QString DisplayDrawing::apiName(QSGRendererInterface::GraphicsApi api)
{
    switch(api)
    {
    case QSGRendererInterface::Direct3D11: return "Direct3D";
    case QSGRendererInterface::OpenGL:     return "OpenGL";
    case QSGRendererInterface::Software:   return "no graphics card";
    default:                               return QString("graphics API %1").arg(int(api));
    }
}
