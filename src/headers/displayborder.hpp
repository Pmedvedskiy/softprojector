// The full screen display window keeps a thin window border (see
// ProjectorDisplayScreen::showEvent). This rule puts that border outside the
// monitor, so the picture fills the screen and the border is not seen.

#ifndef DISPLAYBORDER_HPP
#define DISPLAYBORDER_HPP

#include <QRect>

// `requested`, grown by `border` on every side when it is exactly `monitor`.
// Anything else is returned unchanged, so growing twice is not possible.
inline QRect withBorderOutside(const QRect &requested, const QRect &monitor, int border)
{
    if(requested.isEmpty() || requested != monitor)
        return requested;
    return requested.adjusted(-border, -border, border, border);
}

#endif // DISPLAYBORDER_HPP
