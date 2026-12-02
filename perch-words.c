/* Copyright (c) 2026 Mike J Hebblethwaite. See LICENSE.md. Mike J Hebblethwaite's file; Claude Opus 5.5 assisted, 1 Dec 2026. */
/* perch-words: an EDGE tool for Perch's look (1 Dec 2026: the look decided in Papa). It only fetches: the words
 * the apps on a display give of themselves (their accessibility tree, AT-SPI), the same walk and the same line shapes as
 * perch-look 0.02. It decides nothing about what is in front: Papa does (perch-stack.papa). Not Python (Mike 25 Nov).
 *
 * Out, one fact a line, for Papa to read:
 *   F x y w h|W x,y wxh app 'title'      an app's window that says it is showing (its box first, as plain numbers)
 *   I x y w h|t x,y wxh 'text'           one of its lines (t, b, i, p, F as perch-look); box first, as plain numbers
 * A box reaching left of or above the screen is cut at the screen's edge for the plain numbers (a place on the screen is a
 * count from its start, 0); the perch line after | keeps the app's own numbers.
 *
 * Build: cc -O2 -o perch-words perch-words.c $(pkg-config --cflags --libs atspi-2)
 * Run:   DISPLAY=:2 perch-words [all]
 */
#include <atspi/atspi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ALL = 0;
static const char *BUTTON[] = { "push button", "toggle button", "check box", "radio button", "menu", "menu item", "check menu item",
    "radio menu item", "page tab", "combo box", "link", "spin button", "toggle switch", "list item", "tree item", "table column header", NULL };
static const char *PICTURE[] = { "image", "canvas", "drawing area", "video", "animation", "icon", NULL };
static const char *TEXTY[] = { "label", "static", "heading", "paragraph", "text", "status bar", "table cell", "caption", "terminal",
    "document text", "document frame", "entry", "password text", "editbar", "section", "article", "block quote", NULL };
static const char *TOGGLES[] = { "toggle button", "check box", "radio button", "check menu item", "radio menu item", "toggle switch", NULL };
static const char *KEEPGOING[] = { "menu", "combo box", "list item", "tree item", NULL };
static int in(const char *r, const char **set) { for (int k = 0; set[k]; k++) if (!strcmp(r, set[k])) return 1; return 0; }

typedef struct { int x, y, w, h, ok; } Box;
static Box ext(AtspiAccessible *a)
{
    Box b = { 0, 0, 0, 0, 0 }; GError *e = NULL;
    AtspiComponent *c = atspi_accessible_get_component_iface(a);
    if (!c) return b;
    AtspiRect *r = atspi_component_get_extents(c, ATSPI_COORD_TYPE_SCREEN, &e);
    if (r && !e && r->width > 0 && r->height > 0 && r->x > -100000) { b.x = r->x; b.y = r->y; b.w = r->width; b.h = r->height; b.ok = 1; }
    if (r) g_free(r); if (e) g_error_free(e); g_object_unref(c);
    return b;
}
static int inside(Box b, Box v) { return b.x < v.x + v.w && b.x + b.w > v.x && b.y < v.y + v.h && b.y + b.h > v.y; }

/* q(): the words quoted as perch-look does: trailing space off, \ and ' escaped, a line end as \n, other control letters ? */
static void q(FILE *o, const char *t)
{
    size_t n = t ? strlen(t) : 0;
    while (n && (t[n - 1] == ' ' || t[n - 1] == '\t' || t[n - 1] == '\n' || t[n - 1] == '\r' || t[n - 1] == '\f' || t[n - 1] == '\v')) n--;
    fputc('\'', o);
    for (size_t k = 0; k < n; k++) {
        unsigned char c = (unsigned char)t[k];
        if (c == '\\' || c == '\'') { fputc('\\', o); fputc(c, o); }
        else if (c == '\n') fputs("\\n", o);
        else if (c < ' ') fputc('?', o);
        else fputc(c, o);
    }
    fputc('\'', o);
}
static void role_word(FILE *o, const char *r) { for (; *r; r++) fputc(*r == ' ' ? '-' : *r, o); }
/* the plain numbers Papa reads: cut at the screen's left and top edge (a count starts at 0) */
static void plain(FILE *o, char kind, Box b)
{
    int x = b.x, y = b.y, w = b.w, h = b.h;
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (w < 1) w = 1; if (h < 1) h = 1;
    fprintf(o, "%c %d %d %d %d|", kind, x, y, w, h);
}
static void bx(FILE *o, Box b) { fprintf(o, "%d,%d %dx%d", b.x, b.y, b.w, b.h); }

/* the widget's text, one line per text line with its own box; only lines in view unless all */
typedef struct { Box b; char *t; } TL;
static int text_lines(AtspiAccessible *a, Box view, TL *out, int max)
{
    AtspiText *tx = atspi_accessible_get_text_iface(a);
    if (!tx) return -1;
    GError *e = NULL; int n = atspi_text_get_character_count(tx, &e);
    if (e) { g_error_free(e); g_object_unref(tx); return -1; }
    gchar *s = n ? atspi_text_get_text(tx, 0, n, &e) : g_strdup("");
    if (e) { g_error_free(e); g_object_unref(tx); return -1; }
    int got = 0; long off = 0; char *p = s;
    while (p && got < max) {
        char *nl = strchr(p, '\n'); size_t len = nl ? (size_t)(nl - p) : strlen(p);
        glong chars = g_utf8_strlen(p, len);
        int blank = 1; for (size_t k = 0; k < len; k++) if (p[k] != ' ' && p[k] != '\t' && p[k] != '\r') { blank = 0; break; }
        if (!blank) {
            Box b = { 0, 0, 0, 0, 0 }; GError *e2 = NULL;
            AtspiTextRange *r = NULL; AtspiRect *rc = atspi_text_get_range_extents(tx, off, off + chars, ATSPI_COORD_TYPE_SCREEN, &e2);
            (void)r;
            if (rc && !e2 && rc->width > 0 && rc->x > -100000) { b.x = rc->x; b.y = rc->y; b.w = rc->width; b.h = rc->height; b.ok = 1; }
            if (rc) g_free(rc); if (e2) g_error_free(e2);
            if (ALL || (b.ok && inside(b, view))) { out[got].b = b.ok ? b : view; out[got].t = g_strndup(p, len); got++; }
        }
        off += chars + 1; p = nl ? nl + 1 : NULL;
    }
    g_free(s); g_object_unref(tx);
    return got;
}

#define MAXTL 4000
static TL tl[MAXTL];
static void walk(FILE *o, AtspiAccessible *a, Box win, int depth)
{
    GError *e = NULL;
    gchar *role = atspi_accessible_get_role_name(a, &e); if (e) { g_error_free(e); return; }
    AtspiStateSet *ss = atspi_accessible_get_state_set(a);
    gchar *nm = atspi_accessible_get_name(a, &e); if (e) { g_error_free(e); e = NULL; nm = g_strdup(""); }
    g_strstrip(nm);
    if (depth && !(atspi_state_set_contains(ss, ATSPI_STATE_SHOWING) && atspi_state_set_contains(ss, ATSPI_STATE_VISIBLE))) goto done;   /* closed menus, hidden tabs */
    Box b = ext(a);
    if (b.ok && !inside(b, win) && !ALL) goto done;
    if (atspi_state_set_contains(ss, ATSPI_STATE_FOCUSED) && b.ok) { plain(o, 'I', b); fputs("F ", o); role_word(o, role); fputc(' ', o); q(o, nm); fputc(' ', o); bx(o, b); fputc('\n', o); }
    int leaf = 0;
    if (in(role, PICTURE) && b.ok && b.w >= 48 && b.h >= 48) { plain(o, 'I', b); fputs("p ", o); bx(o, b); fputc(' ', o); role_word(o, role); fputc(' ', o); q(o, nm); fputc('\n', o); leaf = 1; }
    else if (in(role, BUTTON) && b.ok) {
        const char *st = "";
        if (in(role, TOGGLES)) st = (atspi_state_set_contains(ss, ATSPI_STATE_CHECKED) || atspi_state_set_contains(ss, ATSPI_STATE_PRESSED) || atspi_state_set_contains(ss, ATSPI_STATE_SELECTED)) ? " on" : " off";
        GString *label = g_string_new(nm);
        if (!label->len && atspi_accessible_get_child_count(a, NULL) == 0) {
            int n = text_lines(a, b, tl, MAXTL);
            for (int k = 0; k < n; k++) { if (k) g_string_append_c(label, ' '); g_string_append(label, tl[k].t); g_free(tl[k].t); }
        }
        plain(o, 'I', b); fputs("b ", o); bx(o, b); fputc(' ', o); role_word(o, role); fputc(' ', o); q(o, label->str); fputs(st, o); fputc('\n', o);
        g_string_free(label, TRUE);
        leaf = !in(role, KEEPGOING);
    }
    else if (b.ok && atspi_state_set_contains(ss, ATSPI_STATE_EDITABLE)) {
        int n = text_lines(a, b, tl, MAXTL); if (n < 0) n = 0;
        if (atspi_state_set_contains(ss, ATSPI_STATE_SINGLE_LINE) || !strcmp(role, "entry") || !strcmp(role, "password text") || !strcmp(role, "spin button")) {
            GString *v = g_string_new("");
            if (!strcmp(role, "password text") && n) g_string_assign(v, "***");
            else for (int k = 0; k < n; k++) { if (k) g_string_append_c(v, ' '); g_string_append(v, tl[k].t); }
            plain(o, 'I', b); fputs("i ", o); bx(o, b); fputc(' ', o); role_word(o, role); fputc(' ', o); q(o, nm); fputc(' ', o); q(o, v->str); fputc('\n', o);
            g_string_free(v, TRUE);
        } else {
            plain(o, 'I', b); fputs("i ", o); bx(o, b); fputc(' ', o); role_word(o, role); fputc(' ', o); q(o, nm); fputs(" ''\n", o);
            for (int k = 0; k < n; k++) { plain(o, 'I', tl[k].b); fputs("t ", o); bx(o, tl[k].b); fputc(' ', o); q(o, tl[k].t); fputc('\n', o); }
        }
        for (int k = 0; k < n; k++) g_free(tl[k].t);
        leaf = 1;
    }
    else if (in(role, TEXTY) && b.ok) {
        int n = text_lines(a, b, tl, MAXTL);
        if (n > 0) { for (int k = 0; k < n; k++) { plain(o, 'I', tl[k].b); fputs("t ", o); bx(o, tl[k].b); fputc(' ', o); q(o, tl[k].t); fputc('\n', o); g_free(tl[k].t); } }
        else if (*nm) { plain(o, 'I', b); fputs("t ", o); bx(o, b); fputc(' ', o); q(o, nm); fputc('\n', o); }
        leaf = atspi_accessible_get_child_count(a, NULL) == 0 || n > 0;
    }
    if (!leaf && depth <= 60) {
        int nc = atspi_accessible_get_child_count(a, NULL);
        for (int k = 0; k < nc; k++) {
            AtspiAccessible *c = atspi_accessible_get_child_at_index(a, k, NULL);
            if (c) { walk(o, c, win, depth + 1); g_object_unref(c); }
        }
    }
done:
    g_free(role); g_free(nm); if (ss) g_object_unref(ss);
}

/* TERMINALS ARE NEVER ASKED (Mike's rule of 24 Nov 2026: a words look crashed xfce4-terminal, one process behind every
 * terminal window, and killed both Claude sessions). Which program an app is comes from the message bus (its process
 * number, asked of the bus itself, never of the app) and Linux (/proc/N/comm): the app is not spoken to at all. */
static int is_terminal(AtspiAccessible *app, char *comm, size_t n)
{
    GError *e = NULL; guint pid = atspi_accessible_get_process_id(app, &e);
    comm[0] = 0;
    if (e) { g_error_free(e); snprintf(comm, n, "?"); return 1; }          /* not known which program: not asked */
    char path[64]; snprintf(path, sizeof path, "/proc/%u/comm", pid);
    FILE *f = fopen(path, "r");
    if (!f) { snprintf(comm, n, "?"); return 1; }
    if (!fgets(comm, (int)n, f)) comm[0] = 0; fclose(f);
    comm[strcspn(comm, "\n")] = 0;
    static const char *names[] = { "konsole", "tilix", "guake", "tilda", "kitty", "alacritty", "sakura", "terminology", "wezterm", "foot", NULL };
    if (strstr(comm, "term")) return 1;                                      /* xfce4-terminal, gnome-terminal-, mate-terminal, xterm ... */
    for (int k = 0; names[k]; k++) if (!strcmp(comm, names[k])) return 1;
    return 0;
}

int main(int argc, char **argv)
{
    for (int k = 1; k < argc; k++) if (!strcmp(argv[k], "all")) ALL = 1;
    if (atspi_init() < 0) { puts("! no words: the accessibility bus does not answer"); return 0; }
    atspi_set_timeout(800, 3000);                    /* a hung app costs at most a few seconds, never the whole look */
    AtspiAccessible *desk = atspi_get_desktop(0);
    int napps = desk ? atspi_accessible_get_child_count(desk, NULL) : -1;
    if (napps < 0) { puts("! no words: the accessibility bus does not answer"); return 0; }
    if (napps == 0) { puts("! no words: no app on this display gives its words (they can only be read from the pixels)"); return 0; }
    for (int i = 0; i < napps; i++) {
        AtspiAccessible *app = atspi_accessible_get_child_at_index(desk, i, NULL);
        if (!app) continue;
        char comm[64];
        if (is_terminal(app, comm, sizeof comm)) { printf("! %s: a terminal (or a program not known): its words not asked (read by pixels)\n", comm); g_object_unref(app); continue; }
        gchar *an = atspi_accessible_get_name(app, NULL); if (!an) an = g_strdup("?");
        for (char *p = an; *p; p++) if (!g_ascii_isalnum(*p) && *p != '.' && *p != '_' && *p != '-') *p = '_';
        if (strlen(an) > 24) an[24] = 0;
        int nf = atspi_accessible_get_child_count(app, NULL);
        for (int j = 0; j < nf; j++) {
            AtspiAccessible *f = atspi_accessible_get_child_at_index(app, j, NULL);
            if (!f) continue;
            AtspiStateSet *ss = atspi_accessible_get_state_set(f);
            int showing = ss && atspi_state_set_contains(ss, ATSPI_STATE_SHOWING); if (ss) g_object_unref(ss);
            Box b = showing ? ext(f) : (Box){ 0, 0, 0, 0, 0 };
            if (b.ok) {
                gchar *t = atspi_accessible_get_name(f, NULL); if (!t) t = g_strdup(""); g_strstrip(t);
                plain(stdout, 'F', b); fputs("W ", stdout); bx(stdout, b); printf(" %s ", an); q(stdout, t); putchar('\n');
                walk(stdout, f, b, 0);
                g_free(t);
            }
            g_object_unref(f);
        }
        g_free(an); g_object_unref(app);
    }
    return 0;
}
