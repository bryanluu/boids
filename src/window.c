#include <X11/Xlib.h>
#include <X11/extensions/shape.h>
#include "window.h"

/*
    Our own window, filling the one the screensaver gave us.

    The screensaver stops and starts us in the same window, for example after
    someone cancels the password box. With the nouveau driver at least, drawing
    where an earlier program did can leave us waiting forever for the display.
    A window of our own is always new.
 */
static Display* display;
static Window inside;

/*
    Open our window. Returns zero if it failed
 */
unsigned long openInside(unsigned long parent)
{
    XWindowAttributes at;
    display = XOpenDisplay(NULL);
    if (!display || !XGetWindowAttributes(display, parent, &at))
        return 0;
    XSelectInput(display, parent, StructureNotifyMask);
    XSetWindowAttributes black = {.background_pixel = 0}; // until the first frame, rather than what was there before
    inside = XCreateWindow(display, parent, 0, 0, at.width, at.height, 0, CopyFromParent, InputOutput, CopyFromParent, CWBackPixel, &black);
    XLowerWindow(display, inside); // stay below a password box
    // let the mouse through, so the screensaver notices it
    XShapeCombineRectangles(display, inside, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted);
    XMapWindow(display, inside);
    XSync(display, False);
    return inside;
}

/*
    Keep filling the screensaver's window if it changes size
 */
void followParent(void)
{
    while (display && XPending(display))
    {
        XEvent event;
        XNextEvent(display, &event);
        if (event.type == ConfigureNotify)
        {
            XResizeWindow(display, inside, event.xconfigure.width, event.xconfigure.height);
            XFlush(display);
        }
    }
}
