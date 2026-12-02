/* Copyright (c) 2026 Mike J Hebblethwaite. See LICENSE.md. Mike J Hebblethwaite's file; Claude Opus 5.5 assisted, 1 Dec 2026. */
/* perch-pixels: an EDGE tool for Perch's look (1 Dec 2026: the look decided in Papa). It only reads: the screen's pixels,
 * one window's box at a time, through Tesseract, as perch_read did (grey, trimmed to its ink, read larger, light words on
 * a dark ground turned round, words under 55 sure left out, words joined into lines). Which of those lines are really that
 * window's (and not a window in front, seen through its box) is not decided here: Papa does (perch-stack.papa).
 *
 * In:  perch-windows' lines (S, then W bottom first), on stdin.
 * Out: X j x y w h|X x,y wxh 'title'        window j (its place in the stack, from 1 at the bottom), before its lines
 *      R j x y w h|R x,y wxh 'text'         a line read from the pixels inside window j's box (may hold mistakes)
 *
 * Build: cc -O2 -o perch-pixels perch-pixels.c -lX11      Run: perch-windows -d :2 | perch-pixels -d :2
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>

static XImage *img;
static int SW, SH;

static unsigned char grey(int x, int y)
{
    unsigned long p = XGetPixel(img, x, y);
    int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
    return (unsigned char)((r * 299 + g * 587 + b * 114) / 1000);
}
static void q(FILE *o, const char *t)
{
    putc('\'', o);
    for (; *t; t++) { if (*t == '\\' || *t == '\'') putc('\\', o); putc(*t, o); }
    putc('\'', o);
}

typedef struct { int key[3], x0, y0, x1, y1, used; char text[2048]; } Line;
#define MAXL 4000
static Line L[MAXL];
static int cmp(const void *a, const void *b) { const Line *p = a, *r = b; return p->y0 != r->y0 ? p->y0 - r->y0 : p->x0 - r->x0; }

static void readbox(int j, int x, int y, int w, int h, const char *tmp)
{
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
    if (x + w > SW) w = SW - x; if (y + h > SH) h = SH - y;
    if (w < 8 || h < 8) return;
    /* the background: the commonest grey; the ink: what differs from it by more than 48 */
    long hist[256] = { 0 };
    for (int yy = y; yy < y + h; yy++) for (int xx = x; xx < x + w; xx++) hist[grey(xx, yy)]++;
    int bg = 0; for (int v = 1; v < 256; v++) if (hist[v] > hist[bg]) bg = v;
    int ix0 = w, iy0 = h, ix1 = -1, iy1 = -1;
    for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++) {
        int v = grey(x + xx, y + yy); if (abs(v - bg) > 48) { if (xx < ix0) ix0 = xx; if (xx > ix1) ix1 = xx; if (yy < iy0) iy0 = yy; if (yy > iy1) iy1 = yy; }
    }
    if (ix1 < 0) return;                                           /* nothing but background */
    ix0 = ix0 > 6 ? ix0 - 6 : 0; iy0 = iy0 > 4 ? iy0 - 4 : 0; ix1 = ix1 + 7 < w ? ix1 + 7 : w; iy1 = iy1 + 5 < h ? iy1 + 5 : h;
    int cx = x + ix0, cy = y + iy0, cw = ix1 - ix0, ch = iy1 - iy0;
    int k = ch < 24 ? 3 : 2;                                       /* small screen text is read larger */
    long sum = 0; for (int yy = 0; yy < ch; yy++) for (int xx = 0; xx < cw; xx++) sum += grey(cx + xx, cy + yy);
    int dark = sum / ((long)cw * ch) < 128;                        /* light words on a dark ground: turned round */
    int ow = cw * k + 32, oh = ch * k + 32;
    FILE *f = fopen(tmp, "wb"); if (!f) return;
    fprintf(f, "P5\n%d %d\n255\n", ow, oh);
    unsigned char *row = malloc(ow);
    for (int oy = 0; oy < oh; oy++) {
        for (int ox = 0; ox < ow; ox++) {
            int sx = ox - 16, sy = oy - 16; unsigned char v = 255;
            if (sx >= 0 && sy >= 0 && sx < cw * k && sy < ch * k) {        /* read larger: each pixel shared out by bilinear steps */
                int px = sx / k, py = sy / k, fx = sx % k, fy = sy % k;
                int px2 = px + 1 < cw ? px + 1 : px, py2 = py + 1 < ch ? py + 1 : py;
                int a = grey(cx + px, cy + py), b = grey(cx + px2, cy + py), c = grey(cx + px, cy + py2), d = grey(cx + px2, cy + py2);
                int top = a * (k - fx) + b * fx, bot = c * (k - fx) + d * fx;
                int g = (top * (k - fy) + bot * fy) / (k * k);
                v = (unsigned char)(dark ? 255 - g : g);
            }
            row[ox] = v;
        }
        fwrite(row, 1, ow, f);
    }
    free(row); fclose(f);
    char cmd[4200]; snprintf(cmd, sizeof cmd, "tesseract '%s' - --psm %s -l eng tsv 2>/dev/null", tmp, (long)cw * ch > 120000 ? "11" : "6");
    FILE *t = popen(cmd, "r"); if (!t) return;
    char ln[8192]; int n = 0, first = 1;
    while (fgets(ln, sizeof ln, t)) {
        if (first) { first = 0; continue; }
        char *c[12] = { 0 }; int m = 0; char *p = ln;
        for (; m < 12; m++) { c[m] = p; char *tab = strchr(p, '\t'); if (!tab) { m++; break; } *tab = 0; p = tab + 1; }
        if (m < 12 || !c[11]) continue;
        c[11][strcspn(c[11], "\r\n")] = 0;
        char *word = c[11]; while (*word == ' ') word++;
        if (!*word || atof(c[10]) < 55) continue;
        int key[3] = { atoi(c[2]), atoi(c[3]), atoi(c[4]) };
        int bx = (atoi(c[6]) - 16) / k + cx, by = (atoi(c[7]) - 16) / k + cy, bw = atoi(c[8]) / k, bh = atoi(c[9]) / k;
        int i; for (i = 0; i < n; i++) if (!memcmp(L[i].key, key, sizeof key)) break;
        if (i == n) { if (n == MAXL) continue; memcpy(L[n].key, key, sizeof key); L[n].x0 = bx; L[n].y0 = by; L[n].x1 = bx + bw; L[n].y1 = by + bh; L[n].text[0] = 0; n++; }
        Line *l = &L[i];
        if (bx < l->x0) l->x0 = bx; if (by < l->y0) l->y0 = by; if (bx + bw > l->x1) l->x1 = bx + bw; if (by + bh > l->y1) l->y1 = by + bh;
        size_t have = strlen(l->text);
        if (have + strlen(word) + 2 < sizeof l->text) { if (have) strcat(l->text, " "); strcat(l->text, word); }
    }
    pclose(t); unlink(tmp);
    qsort(L, n, sizeof L[0], cmp);
    for (int i = 0; i < n; i++) {
        int al = 0; for (char *p = L[i].text; *p && p[1]; p++) if (isalnum((unsigned char)p[0]) && isalnum((unsigned char)p[1])) { al = 1; break; }
        if (strlen(L[i].text) < 2 || !al) continue;
        int lx = L[i].x0 < 0 ? 0 : L[i].x0, ly = L[i].y0 < 0 ? 0 : L[i].y0, lw = L[i].x1 - lx, lh = L[i].y1 - ly;
        if (lw < 1) lw = 1; if (lh < 1) lh = 1;
        printf("R %d %d %d %d %d|R %d,%d %dx%d ", j, lx, ly, lw, lh, lx, ly, lw, lh); q(stdout, L[i].text); putchar('\n');
    }
}

int main(int argc, char **argv)
{
    const char *disp = NULL;
    for (int k = 1; k + 1 < argc; k++) if (!strcmp(argv[k], "-d")) disp = argv[k + 1];
    Display *d = XOpenDisplay(disp); if (!d) { puts("! no display"); return 1; }
    Window root = DefaultRootWindow(d);
    SW = DisplayWidth(d, DefaultScreen(d)); SH = DisplayHeight(d, DefaultScreen(d));
    img = XGetImage(d, root, 0, 0, SW, SH, AllPlanes, ZPixmap);
    if (!img) { puts("! the screen's pixels could not be read"); return 1; }
    char tmp[512]; snprintf(tmp, sizeof tmp, "%s/perch-pixels-%d.pgm", getenv("XDG_RUNTIME_DIR") ? getenv("XDG_RUNTIME_DIR") : "/tmp", (int)getpid());
    char ln[8192]; int j = 0;
    while (fgets(ln, sizeof ln, stdin)) {
        if (ln[0] != 'W') continue;
        int x, y, w, h; char *bar = strchr(ln, '|');
        if (!bar || sscanf(ln + 1, "%d %d %d %d", &x, &y, &w, &h) != 4) continue;
        j++;
        bar[strcspn(bar, "\n")] = 0;
        printf("X %d %d %d %d %d|X %d,%d %dx%d %s\n", j, x, y, w, h, x, y, w, h, bar + 1);
        fflush(stdout);
        readbox(j, x, y, w, h, tmp);
        fflush(stdout);
    }
    XDestroyImage(img); XCloseDisplay(d);
    return 0;
}
