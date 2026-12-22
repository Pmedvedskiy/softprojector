// The full screen display window keeps a thin window border (see
// ProjectorDisplayScreen::showEvent). This rule puts that border outside the
// monitor, so the picture fills the screen and the border is not seen.

#ifndef DISPLAYBORDER_HPP
#define DISPLAYBORDER_HPP

#include <QRect>

// `monitor` grown by `border` on every side when `requested` is meant to cover
// it: exactly, already grown, or a few pixels off, because Qt rounds when it
// converts a size at a scale such as 1.5. Anything else is returned unchanged.
inline QRect withBorderOutside(const QRect &requested, const QRect &monitor, int border)
{
    const int slack = border + 3;
    if(requested.isEmpty() || monitor.isEmpty()
            || qAbs(requested.left() - monitor.left()) > slack
            || qAbs(requested.top() - monitor.top()) > slack
            || qAbs(requested.right() - monitor.right()) > slack
            || qAbs(requested.bottom() - monitor.bottom()) > slack)
        return requested;
    return monitor.adjusted(-border, -border, border, border);
}

#endif // DISPLAYBORDER_HPP
