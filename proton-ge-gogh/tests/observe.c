#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/shape.h>
#include <stdio.h>
#include <unistd.h>
static int ignore(Display *d, XErrorEvent *e) { return 0; }
int main() {
  if (!getenv("GE_TEST_DISPLAY") || !getenv("DISPLAY") ||
      strcmp(getenv("GE_TEST_DISPLAY"), getenv("DISPLAY")))
    return 2;
  Display *d = XOpenDisplay(NULL);
  if (!d)
    return 1;
  XSetErrorHandler(ignore);
  Window root = DefaultRootWindow(d);
  XCompositeRedirectSubwindows(d, root, CompositeRedirectManual);
  XSetSelectionOwner(d, XInternAtom(d, "_NET_WM_CM_S0", False), root,
                     CurrentTime);
  XSync(d, False);
  setbuf(stdout, NULL);
  for (int i = 0; i < 2400; i++) {
    Window r, p, *ws;
    unsigned int n;
    if (!XQueryTree(d, root, &r, &p, &ws, &n))
      break;
    for (int j = 0; j < n; j++) {
      XWindowAttributes a;
      if (!XGetWindowAttributes(d, ws[j], &a) || a.map_state != IsViewable ||
          a.width != 320 || a.height != 240)
        continue;
      Pixmap px = XCompositeNameWindowPixmap(d, ws[j]);
      XImage *im = XGetImage(d, px, 0, 0, 320, 240, AllPlanes, ZPixmap);
      XFreePixmap(d, px);
      if (!im)
        continue;
      char *name = 0;
      XFetchName(d, ws[j], &name);
      int count = 0, ordering, center = 0, corner = 0;
      XRectangle *rects =
          XShapeGetRectangles(d, ws[j], ShapeInput, &count, &ordering);
      for (int k = 0; k < count; k++) {
        XRectangle b = rects[k];
        if (b.x <= 160 && b.x + b.width > 160 && b.y <= 120 &&
            b.y + b.height > 120)
          center = 1;
        if (b.x <= 8 && b.x + b.width > 8 && b.y <= 8 && b.y + b.height > 8)
          corner = 1;
      }
      printf("%lx [%s] depth=%d center=%08lx corner=%08lx input=%d,%d\n", ws[j],
             name ? name : "", a.depth, XGetPixel(im, 160, 120),
             XGetPixel(im, 8, 8), center, corner);
      XDestroyImage(im);
      XFree(name);
      XFree(rects);
    }
    XFree(ws);
    usleep(50000);
  }
}
