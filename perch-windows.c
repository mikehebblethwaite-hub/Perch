/* Copyright (c) 2026 Mike J Hebblethwaite. See LICENSE.md. Mike J Hebblethwaite's file; Claude Opus 5.5 assisted, 1 Dec 2026. */
/* perch-windows: an EDGE tool for Perch's look (1 Dec 2026: the look decided in Papa). It only fetches, from the
 * window manager, the windows on a display in the order they are stacked, BOTTOM FIRST, and where each one is. It decides
 * nothing about what covers what: Papa does (perch-stack.papa).
 *
 * Out, one fact a line:
 *   S w h                       the screen's size
 *   W x y w h|'title'           a window that can be seen: mapped, not minimised, on the desktop shown (or on all desktops).
 *                               Its title quoted as perch-words quotes (so Papa can match an app's words to its window).
 * Which windows: the window manager's own stacking list (_NET_CLIENT_LIST_STACKING); none (no window manager, as on a
 * bare Xvfb) -> the root's children, bottom first as X keeps them. A box reaching left of or above the screen is cut at
 * the screen's edge (a place on the screen is a count from its start, 0).
 *
 * Build: cc -O2 -o perch-windows perch-windows.c -lX11      Run: perch-windows [-d :2]
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Display *d;
static Window root;

static unsigned char *prop(Window w, const char *name, Atom type, unsigned long *n)
{
    Atom a = XInternAtom(d, name, True), got; int fmt; unsigned long after; unsigned char *v = NULL; *n = 0;
    if (a == None) return NULL;
    if (XGetWindowProperty(d, w, a, 0, 1 << 16, False, type, &got, &fmt, n, &after, &v) != Success || !v || !*n) { if (v) XFree(v); *n = 0; return NULL; }
    return v;
}
static long card(Window w, const char *name, long none)
{
    unsigned long n; unsigned char *v = prop(w, name, XA_CARDINAL, &n);
    long r = v ? ((long *)v)[0] : none; if (v) XFree(v); return r;
}
static int hidden(Window w)
{
    unsigned long n; unsigned char *v = prop(w, "_NET_WM_STATE", XA_ATOM, &n);
    Atom h = XInternAtom(d, "_NET_WM_STATE_HIDDEN", True); int r = 0;
    for (unsigned long k = 0; v && k < n; k++) if (((Atom *)v)[k] == h) r = 1;
    if (v) XFree(v); return r;
}
static void q(const char *t)             /* the same quoting as perch-words (and perch-look's q) */
{
    size_t n = t ? strlen(t) : 0;
    while (n && (t[n - 1] == ' ' || t[n - 1] == '\t' || t[n - 1] == '\n' || t[n - 1] == '\r' || t[n - 1] == '\f' || t[n - 1] == '\v')) n--;
    putchar('\'');
    for (size_t k = 0; k < n; k++) {
        unsigned char c = (unsigned char)t[k];
        if (c == '\\' || c == '\'') { putchar('\\'); putchar(c); } else if (c == '\n') fputs("\\n", stdout); else if (c < ' ') putchar('?'); else putchar(c);
    }
    putchar('\'');
}
static void one(Window w, long desk)
{
    XWindowAttributes at;
    if (!XGetWindowAttributes(d, w, &at) || at.map_state != IsViewable) return;
    if (hidden(w)) return;
    long wd = card(w, "_NET_WM_DESKTOP", -1);
    if (desk >= 0 && wd >= 0 && wd != 0xFFFFFFFF && wd != desk) return;      /* on another desktop (0xFFFFFFFF: on all of them) */
    int x, y; Window ch; XTranslateCoordinates(d, w, root, 0, 0, &x, &y, &ch);
    int ww = at.width, wh = at.height;
    if (ww < 8 || wh < 8) return;
    /* the window manager's frame round it (title bar, borders) covers what is under it too: _NET_FRAME_EXTENTS left, right,
       top, bottom, as the window manager gives them */
    { unsigned long fn; unsigned char *fe = prop(w, "_NET_FRAME_EXTENTS", XA_CARDINAL, &fn);
      if (fe && fn >= 4) { long *e = (long *)fe; x -= (int)e[0]; y -= (int)e[2]; ww += (int)(e[0] + e[1]); wh += (int)(e[2] + e[3]); }
      if (fe) XFree(fe); }
    if (x < 0) { ww += x; x = 0; } if (y < 0) { wh += y; y = 0; } if (ww < 1 || wh < 1) return;
    unsigned long n; unsigned char *t = prop(w, "_NET_WM_NAME", XInternAtom(d, "UTF8_STRING", False), &n);
    char *name = NULL; if (!t) { XFetchName(d, w, &name); }
    printf("W %d %d %d %d|", x, y, ww, wh); q(t ? (char *)t : (name ? name : "")); putchar('\n');
    if (t) XFree(t); if (name) XFree(name);
}
int main(int argc, char **argv)
{
    const char *disp = NULL;
    for (int k = 1; k + 1 < argc; k++) if (!strcmp(argv[k], "-d")) disp = argv[k + 1];
    if (!(d = XOpenDisplay(disp))) { puts("! no display"); return 1; }
    root = DefaultRootWindow(d);
    printf("S %d %d\n", DisplayWidth(d, DefaultScreen(d)), DisplayHeight(d, DefaultScreen(d)));
    long desk = card(root, "_NET_CURRENT_DESKTOP", -1);
    unsigned long n; unsigned char *v = prop(root, "_NET_CLIENT_LIST_STACKING", XA_WINDOW, &n);
    if (v) { for (unsigned long k = 0; k < n; k++) one(((Window *)v)[k], desk); XFree(v); }
    else {
        Window r, p, *c = NULL; unsigned int nc = 0;
        if (XQueryTree(d, root, &r, &p, &c, &nc)) { for (unsigned int k = 0; k < nc; k++) one(c[k], -1); if (c) XFree(c); }
    }
    XCloseDisplay(d);
    return 0;
}
