// Only send XTest events to the private, tagged Xvfb running nested niri.
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XTest.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Sample the composed image during motion. Allow a few pixels for
// fractional scaling at each edge of the 96-pixel-wide test character.
static int drag(Display *d, int step, int red) {
  int narrowest = 320, widest = 0, end = 0;
  XFlush(d);
  usleep(90000);
  int steps = 160 / step;
  // Keep checking every image while the final motion reaches a slow renderer.
  for (int i = 0; i < 3 * steps + 240; ++i) {
    if (i % 3 == 0 && i / 3 < steps) {
      XTestFakeMotionEvent(d, DefaultScreen(d), 80 + (1 + i / 3) * step, 120, 0);
      XFlush(d);
    }
    usleep(8000);
    XImage *im = XGetImage(d, DefaultRootWindow(d), 0, 70, 320, 101, AllPlanes, ZPixmap);
    if (!im)
      return 7;
    for (int y = 0; y <= 100; y += 50) {
      int width = 0;
      for (int x = 0; x < 320; x++) {
        unsigned long pixel = XGetPixel(im, x, y);
        int r = (pixel >> 16) & 255, g = (pixel >> 8) & 255;
        if (red ? r > g + 80 : g > r + 80) {
          ++width;
          if (y == 50)
            end = x + 1;
        }
      }
      if (width < narrowest)
        narrowest = width;
      if (width > widest)
        widest = width;
    }
    XDestroyImage(im);
    if (i >= 3 * steps + 23 && abs(end - 288) <= 3)
      break;
  }
  printf("Drag step=%d visible width=%d..%d final right edge=%d\n",
         step, narrowest, widest, end);
  return narrowest >= 93 && widest <= 99 && abs(end - 288) <= 3 ? 0 : 8;
}

// The only mapped window on the tagged Xvfb at this point is nested niri.
static int resize_host(Display *d) {
  Window root, parent, *children;
  unsigned count;
  if (!XQueryTree(d, DefaultRootWindow(d), &root, &parent, &children, &count))
    return 9;
  int result = 9;
  for (unsigned i = 0; i < count; ++i) {
    XWindowAttributes attr;
    if (!XGetWindowAttributes(d, children[i], &attr) || attr.map_state != IsViewable)
      continue;
    XMoveResizeWindow(d, children[i], 0, 0, 3840, 2160);
    result = 0;
    break;
  }
  XFree(children);
  return result;
}

int main(int argc, char **argv) {
  const char *token = getenv("GE_TEST_TOKEN");
  int mark = argc == 2 && !strcmp(argv[1], "mark");
  int resize = argc == 2 && !strcmp(argv[1], "resize");
  int menu = argc == 4 && !strcmp(argv[3], "menu");
  int sample = argc == 4 && !strcmp(argv[3], "sample");
  int gap = argc == 4 && !strcmp(argv[3], "gap");
  int handle = argc == 4 && !strcmp(argv[3], "handle");
  int hover = menu || gap || (argc == 4 && !strcmp(argv[3], "hover"));
  int notch = argc == 4 && !strcmp(argv[3], "notch");
  int slow = handle || (argc == 4 && !strcmp(argv[3], "slow"));
  int step = argc == 4 && !strcmp(argv[3], "fast") ? 32 : slow ? 8 : 0;
  if ((!mark && !resize && !sample && !hover && !notch && !step && argc != 3) || !token || !getenv("DISPLAY") || !getenv("GE_TEST_DISPLAY") ||
      strcmp(getenv("DISPLAY"), getenv("GE_TEST_DISPLAY")))
    return 1;
  int result = 0;
  Display *d = XOpenDisplay(NULL);
  if (!d)
    return 2;
  if (mark) {
    XInternAtom(d, token, False);
  } else {
    if (XInternAtom(d, token, True) == None)
      return 3;
    if (resize) {
      result = resize_host(d);
      XCloseDisplay(d);
      return result;
    }
    int x = atoi(argv[1]);
    if (x != 80 && (x != 240 || step))
      return 4;
    int y = menu ? 208 : notch ? 92 : gap ? 48 : handle ? 24 : 120;
    if (notch)
      x += 32;
    // The plugin reports its input mask before niri has necessarily
    // composited the first buffer. Only wait at the start of a gesture.
    for (int attempt = 0; ; ++attempt) {
      XImage *im = XGetImage(d, DefaultRootWindow(d), x, y, 1, 1, AllPlanes,
                             ZPixmap);
      if (!im)
        return 5;
      unsigned long pixel = XGetPixel(im, 0, 0);
      XDestroyImage(im);
      int r = (pixel >> 16) & 255, g = (pixel >> 8) & 255;
      const char *color = !(pixel & 0xffffff) ? "black" :
                          r > g + 80 ? "red" : g > r + 80 ? "green" : "background";
      if (!strcmp(argv[2], color) ||
          (sample && !strcmp(argv[2], "covered") &&
           (!strcmp(color, "background") || !strcmp(color, "black"))))
        break;
      if (attempt == 60) {
        fprintf(stderr, "Expected %s at %d,%d, got #%06lx\n", argv[2], x, y, pixel);
        return 6;
      }
      usleep(50000);
    }
    if (sample) {
      XCloseDisplay(d);
      return 0;
    }
    XTestFakeMotionEvent(d, DefaultScreen(d), x, y, 0);
    XFlush(d);
    // Stay on the handle beyond the original leave deadline before pressing.
    usleep(handle ? 350000 : 150000);
    if (!hover) {
      XTestFakeButtonEvent(d, 1, True, 0);
      if (step)
        result = drag(d, step, !strcmp(argv[2], "red"));
      XTestFakeButtonEvent(d, 1, False, 50);
    }
  }
  XSync(d, False);
  XCloseDisplay(d);
  return result;
}
