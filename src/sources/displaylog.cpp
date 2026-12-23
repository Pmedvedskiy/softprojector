#include "../headers/displaylog.hpp"
#include "../headers/displaydrawing.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QSysInfo>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <dxgi1_6.h>
#endif

namespace {

const qint64 maxSize = 200 * 1024; // a few hundred services; then it starts anew
QString path;

QString describe(const QScreen *screen)
{
    const QRect g = screen->geometry();
    return QString("%1 %2 at %3,%4 size %5x%6 scale %7, %8 Hz%9")
            .arg(screen->name(), screen->model())
            .arg(g.x()).arg(g.y()).arg(g.width()).arg(g.height())
            .arg(screen->devicePixelRatio()).arg(screen->refreshRate(), 0, 'f', 2)
            .arg(screen == QGuiApplication::primaryScreen() ? ", main screen" : "");
}

void watch(QScreen *screen)
{
    const auto changed = [screen] { DisplayLog::write("screen changed: " + describe(screen)); };
    QObject::connect(screen, &QScreen::geometryChanged, qApp, changed);
    QObject::connect(screen, &QScreen::refreshRateChanged, qApp, changed);
}

#ifdef Q_OS_WIN
void writeGraphicsCards()
{
    IDXGIFactory1 *factory = nullptr;
    if(FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&factory))))
        return;
    IDXGIAdapter1 *card = nullptr;
    for(UINT i = 0; factory->EnumAdapters1(i, &card) == S_OK; ++i)
    {
        DXGI_ADAPTER_DESC1 desc = {};
        card->GetDesc1(&desc);
        LARGE_INTEGER v = {};
        card->CheckInterfaceSupport(__uuidof(IDXGIDevice), &v);
        DisplayLog::write(QString("graphics card: %1, driver %2.%3.%4.%5")
                          .arg(QString::fromWCharArray(desc.Description))
                          .arg(HIWORD(v.HighPart)).arg(LOWORD(v.HighPart))
                          .arg(HIWORD(v.LowPart)).arg(LOWORD(v.LowPart)));

        IDXGIOutput *output = nullptr;
        for(UINT n = 0; card->EnumOutputs(n, &output) == S_OK; ++n)
        {
            DXGI_OUTPUT_DESC where = {};
            output->GetDesc(&where);
            QString line = "  output " + QString::fromWCharArray(where.DeviceName);
            IDXGIOutput2 *output2 = nullptr;
            if(SUCCEEDED(output->QueryInterface(__uuidof(IDXGIOutput2), reinterpret_cast<void **>(&output2))))
            {
                line += output2->SupportsOverlays() ? ", overlays" : ", no overlays";
                output2->Release();
            }
            IDXGIOutput6 *output6 = nullptr;
            DXGI_OUTPUT_DESC1 color = {};
            if(SUCCEEDED(output->QueryInterface(__uuidof(IDXGIOutput6), reinterpret_cast<void **>(&output6))))
            {
                if(SUCCEEDED(output6->GetDesc1(&color)))
                    line += QString(", %1 bits%2").arg(color.BitsPerColor)
                            .arg(color.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020 ? ", HDR" : "");
                output6->Release();
            }
            DisplayLog::write(line);
            output->Release();
        }
        card->Release();
    }
    factory->Release();
}

// The two Windows settings people change against this kind of fault.
void writeWindowsSettings()
{
    const std::wstring exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).toStdWString();
    const HKEY roots[] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    for(HKEY root : roots)
    {
        wchar_t text[512] = {};
        DWORD size = sizeof(text);
        if(RegGetValueW(root, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers",
                        exe.c_str(), RRF_RT_REG_SZ, nullptr, text, &size) == ERROR_SUCCESS)
            DisplayLog::write("compatibility settings: " + QString::fromWCharArray(text));
    }
    DWORD mode = 0, size = sizeof(mode);
    if(RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", L"OverlayTestMode",
                    RRF_RT_REG_DWORD, nullptr, &mode, &size) == ERROR_SUCCESS)
        DisplayLog::write(QString("OverlayTestMode: %1").arg(mode));
}
#endif

} // namespace

void DisplayLog::start(const QString &folder)
{
    path = QDir(folder).filePath("display-log.txt");
    if(QFile(path).size() > maxSize)
        QFile::remove(path);

    write(QString("SoftProjector started, %1 %2, drawing set to %3")
          .arg(QSysInfo::prettyProductName(), QSysInfo::kernelVersion(), DisplayDrawing::choice()));
#ifdef Q_OS_WIN
    writeGraphicsCards();
    writeWindowsSettings();
#endif
    const QList<QScreen *> screens = QGuiApplication::screens();
    for(QScreen *screen : screens)
    {
        write("screen: " + describe(screen));
        watch(screen);
    }
    QObject::connect(qGuiApp, &QGuiApplication::screenAdded, qApp, [](QScreen *screen) {
        write("screen added: " + describe(screen));
        watch(screen);
    });
    QObject::connect(qGuiApp, &QGuiApplication::screenRemoved, qApp, [](QScreen *screen) {
        write("screen removed: " + screen->name());
    });
}

void DisplayLog::write(const QString &line)
{
    if(path.isEmpty())
        return;
    // Opened for every line, so the file is complete even after a crash.
    QFile file(path);
    if(file.open(QIODevice::Append | QIODevice::Text))
        file.write(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz  ").toUtf8()
                   + line.toUtf8() + '\n');
}
