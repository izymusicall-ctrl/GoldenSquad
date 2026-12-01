#include "linuxos.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <limits.h>
#include <stdint.h>

static unsigned long *read_cardinals(Display *display, const char *name,
                                     long length, unsigned long *count) {
  const Atom property = XInternAtom(display, name, True);
  if (property == None) {
    return NULL;
  }

  Atom type;
  int format;
  unsigned long remaining;
  unsigned char *data = NULL;
  const int status = XGetWindowProperty(
      display, DefaultRootWindow(display), property, 0, length, False,
      XA_CARDINAL, &type, &format, count, &remaining, &data);
  if (status != Success || type != XA_CARDINAL || format != 32) {
    if (data != NULL) {
      XFree(data);
    }
    return NULL;
  }
  return (unsigned long *)data;
}

bool linux_get_work_area(LinuxWorkArea *area) {
  Display *display = XOpenDisplay(NULL);
  if (display == NULL) {
    return false;
  }

  unsigned long count = 0;
  unsigned long desktop = 0;
  unsigned long *current =
      read_cardinals(display, "_NET_CURRENT_DESKTOP", 1, &count);
  if (current != NULL) {
    if (count == 1) {
      desktop = current[0];
    }
    XFree(current);
  }

  bool found = false;
  if (desktop < UINT32_MAX / 4 && desktop < LONG_MAX / 4) {
    const unsigned long index = desktop * 4;
    unsigned long *work_areas =
        read_cardinals(display, "_NET_WORKAREA", (long)(index + 4), &count);
    if (work_areas != NULL) {
      if (count >= index + 4) {
        const unsigned long *entry = work_areas + index;
        if (entry[0] <= INT_MAX && entry[1] <= INT_MAX && entry[2] > 0 &&
            entry[2] <= INT_MAX && entry[3] > 0 && entry[3] <= INT_MAX) {
          *area = (LinuxWorkArea){(int)entry[0], (int)entry[1], (int)entry[2],
                                  (int)entry[3]};
          found = true;
        }
      }
      XFree(work_areas);
    }
  }

  XCloseDisplay(display);
  return found;
}
