#define _GNU_SOURCE
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XTest.h>
#include <X11/extensions/shape.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static void paint(Display *d, Window w, GC gc, int fg) {
  XWindowAttributes a;
  XGetWindowAttributes(d, w, &a);
  XSetForeground(d, gc, fg ? 0 : 0xff1d304a);
  XFillRectangle(d, w, gc, 0, 0, a.width, a.height);
  if (fg) {
    XSetForeground(d, gc, 0xffff3333);
    XFillRectangle(d, w, gc, 320, 240, 160, 96);
  }
  XFlush(d);
}
int main(int argc, char **argv) {
  setbuf(stdout, NULL);
  if (!getenv("PROBE_TOKEN"))
    return 1;
  if (argc > 1 && !strcmp(argv[1], "mark")) {
    Display *d = XOpenDisplay(NULL);
    if (!d)
      return 1;
    XInternAtom(d, getenv("PROBE_TOKEN"), False);
    XCloseDisplay(d);
    return 0;
  }
  if (!getenv("OUTER_DISPLAY") || !getenv("OUTER_AUTH"))
    return 1;
  int click = argc > 1 && !strcmp(argv[1], "click");
  if (click) {
    if (!getenv("XDG_RUNTIME_DIR") ||
        strncmp(getenv("OUTER_AUTH"), getenv("XDG_RUNTIME_DIR"),
                strlen(getenv("XDG_RUNTIME_DIR"))) ||
        !strstr(getenv("OUTER_AUTH"), "/outer.auth"))
      return 9;
    setenv("XAUTHORITY", getenv("OUTER_AUTH"), 1);
    Display *o = XOpenDisplay(getenv("OUTER_DISPLAY"));
    if (!o)
      return 7;
    // Only send events to the isolated Xvfb instance tagged by the launcher.
    if (XInternAtom(o, getenv("PROBE_TOKEN"), True) == None)
      return 7;
    Window root = DefaultRootWindow(o), rt, pt, *c;
    unsigned int count;
    int x = 0, y = 0, ok = 0;
    XQueryTree(o, root, &rt, &pt, &c, &count);
    for (unsigned j = 0; j < count; j++) {
      XWindowAttributes a;
      char *name = NULL;
      if (!XGetWindowAttributes(o, c[j], &a) || a.map_state != IsViewable)
        continue;
      XFetchName(o, c[j], &name);
      printf("Xvfb child %s %d,%d %dx%d\n", name ? name : "", a.x, a.y, a.width,
             a.height);
      if (name && strcasestr(name, "niri")) {
        x = a.x;
        y = a.y;
        ok = 1;
      }
      XFree(name);
    }
    XFree(c);
    if (!ok)
      return 2;
    int spots[][2] = {{400, 288}, {64, 76}, {640, 461}, {410, 290}};
    for (int i = 0; i < 4; i++) {
      int px = x + spots[i][0], py = y + spots[i][1];
      XTestFakeMotionEvent(o, DefaultScreen(o), px, py, 0);
      XFlush(o);
      usleep(165000);
      XImage *im = XGetImage(o, root, px, py, 1, 1, AllPlanes, ZPixmap);
      printf("click %d,%d on %lx\n", px, py, XGetPixel(im, 0, 0));
      XDestroyImage(im);
      XTestFakeButtonEvent(o, 1, True, 0);
      XTestFakeButtonEvent(o, 1, False, 50);
      XFlush(o);
      usleep(120000);
    }
    XCloseDisplay(o);
    return 0;
  }
  int fg = argc > 1 && !strcmp(argv[1], "gogh");
  Display *d = XOpenDisplay(NULL);
  if (!d)
    return 3;
  Window root = DefaultRootWindow(d);
  XVisualInfo v;
  if (!XMatchVisualInfo(d, DefaultScreen(d), 32, TrueColor, &v))
    return 4;
  Colormap cmap = XCreateColormap(d, root, v.visual, AllocNone);
  XSetWindowAttributes attr = {.colormap = cmap,
                               .background_pixel = 0,
                               .border_pixel = 0,
                               .event_mask = ExposureMask | ButtonPressMask |
                                             StructureNotifyMask |
                                             EnterWindowMask | LeaveWindowMask};
  Window w = XCreateWindow(
      d, root, 0, 0, 900, 670, 0, v.depth, InputOutput, v.visual,
      CWColormap | CWBackPixel | CWBorderPixel | CWEventMask, &attr);
  XClassHint cls = {fg ? "steam_app_3213850" : "TestBackground",
                    fg ? "steam_app_3213850" : "TestBackground"};
  XSetClassHint(d, w, &cls);
  XStoreName(d, w, fg ? "gogh" : "TestBackground");
  GC gc = XCreateGC(d, w, 0, NULL);
  long hints[] = {2, 0, 0, 0, 0};
  Atom motif = XInternAtom(d, "_MOTIF_WM_HINTS", 0);
  XChangeProperty(d, w, motif, motif, 32, PropModeReplace,
                  (unsigned char *)hints, 5);
  XMapWindow(d, w);
  XFlush(d);
  for (int i = 0; i < 360; i++) {
    if (fg && i == 18) {
      long val = 0x01010101;
      XChangeProperty(d, w, XInternAtom(d, "_NET_WM_WINDOW_OPACITY", 0),
                      XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&val,
                      1);
      XRectangle r = {320, 240, 160, 96};
      XShapeCombineRectangles(d, w, ShapeInput, 0, 0, &r, 1, ShapeSet,
                              Unsorted);
    }
    while (XPending(d)) {
      XEvent e;
      XNextEvent(d, &e);
      if (e.type == ButtonPress)
        printf("button %s %d,%d\n", cls.res_class, e.xbutton.x, e.xbutton.y);
      if (e.type == EnterNotify || e.type == LeaveNotify)
        printf("%s %s %d,%d\n", e.type == EnterNotify ? "enter" : "leave",
               cls.res_class, e.xcrossing.x, e.xcrossing.y);
      if (e.type == ConfigureNotify)
        printf("resize %dx%d\n", e.xconfigure.width, e.xconfigure.height);
    }
    paint(d, w, gc, fg);
    usleep(20000);
  }
  return 0;
}
