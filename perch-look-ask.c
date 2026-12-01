/* Copyright (c) 2026 Mike J Hebblethwaite. See LICENSE.md. Mike J Hebblethwaite's file; Claude Opus 5.5 assisted, 1 Dec 2026. */
/* perch-look-ask: the Perch Look app (1 Dec 2026). The rule: a look at a person's screen goes to a bot only when the person
 * says yes, each time. One small window asks; only on Yes does Perch look (perch-look-papa: Papa
 * decides what is in front; terminals are never asked, Mike's rule of 24 Nov) and save the words for Claude in
 * ~/perch-looks (latest.txt and one file per look). No: nothing is looked at. The window is gone before the look, so it is
 * never in it. Not Python (Mike 25 Nov).
 *
 * Build: cc -O2 -o perch-look-ask perch-look-ask.c $(pkg-config --cflags --libs gtk+-3.0)
 */
#include <gtk/gtk.h>
#include <glib/gstdio.h>
#include <time.h>

static GtkWidget *win;
static char here[4096];

static const char *CSS =
    "window { background: #1c1f24; }"
    "label { color: #e8e6e1; font-family: 'DejaVu Sans'; }"
    "label.head { font-size: 15pt; font-weight: bold; }"
    "label.small { color: #9aa0a6; font-size: 10pt; }"
    "button { font-family: 'DejaVu Sans'; font-size: 12pt; padding: 8px 22px; border-radius: 8px; border: none;"
    "  background-image: none; box-shadow: none; text-shadow: none; }"
    "button.no { background: #3a3f47; color: #e8e6e1; }"
    "button.yes { background: #3c6e3c; color: #ffffff; }"
    "button.no:hover { background: #474d57; } button.yes:hover { background: #478447; }";

static void say(const char *head, const char *body)
{
    gchar *argv[] = { "notify-send", "-a", "Perch Look", (gchar *)head, (gchar *)body, NULL };
    g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL);
}

static gboolean look(gpointer unused)
{
    (void)unused;
    gchar *dir = g_build_filename(g_get_home_dir(), "perch-looks", NULL);
    g_mkdir_with_parents(dir, 0700);
    gchar *tool = g_build_filename(here, "perch-look-papa", NULL);
    const char *disp = g_getenv("DISPLAY"); if (!disp || !*disp) disp = ":0";   /* the display it was opened on */
    gchar *argv[] = { tool, "-d", (gchar *)disp, NULL };
    gchar *out = NULL, *err = NULL; gint status = 0; GError *e = NULL;
    gboolean ran = g_spawn_sync(NULL, argv, NULL, 0, NULL, NULL, &out, &err, &status, &e);
    if (!ran || !g_spawn_check_wait_status(status, NULL)) {
        say("Perch Look: not saved", e ? e->message : (out && *out ? out : (err ? err : "the look did not finish")));
    } else {
        char stamp[32]; time_t t = time(NULL); strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", localtime(&t));
        char fname[48]; strftime(fname, sizeof fname, "look-%Y%m%d-%H%M%S.txt", localtime(&t));
        gchar *body = g_strdup_printf("! Perch Look, %s (Yes was pressed)\n%s", stamp, out ? out : "");
        gchar *one = g_build_filename(dir, fname, NULL), *latest = g_build_filename(dir, "latest.txt", NULL);
        g_file_set_contents(one, body, -1, NULL); g_file_set_contents(latest, body, -1, NULL);
        g_chmod(one, 0600); g_chmod(latest, 0600);
        int lines = 0; for (const char *p = out; p && *p; p++) if (*p == '\n') lines++;
        gchar *msg = g_strdup_printf("Saved for Claude: %d lines. Tell Claude \"look\".", lines);
        say("Perch Look: saved", msg);
        g_free(msg); g_free(one); g_free(latest); g_free(body);
    }
    if (e) g_error_free(e);
    g_free(out); g_free(err); g_free(tool); g_free(dir);
    gtk_main_quit();
    return G_SOURCE_REMOVE;
}

static void yes(GtkWidget *b, gpointer u) { (void)b; (void)u; gtk_widget_hide(win); g_timeout_add(500, look, NULL); }   /* gone first */
static void no(GtkWidget *b, gpointer u) { (void)b; (void)u; gtk_main_quit(); }
static gboolean key(GtkWidget *w, GdkEventKey *k, gpointer u) { (void)w; (void)u; if (k->keyval == GDK_KEY_Escape) gtk_main_quit(); return FALSE; }

int main(int argc, char **argv)
{
    gchar *self = g_file_read_link("/proc/self/exe", NULL);
    gchar *d = self ? g_path_get_dirname(self) : g_strdup("."); g_strlcpy(here, d, sizeof here); g_free(d); g_free(self);
    gtk_init(&argc, &argv);
    GtkCssProvider *css = gtk_css_provider_new(); gtk_css_provider_load_from_data(css, CSS, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Perch Look");
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
    gtk_window_set_keep_above(GTK_WINDOW(win), TRUE);
    gtk_container_set_border_width(GTK_CONTAINER(win), 22);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(key), NULL);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    GtkWidget *h = gtk_label_new("Send what's on your screen to Claude?");
    gtk_style_context_add_class(gtk_widget_get_style_context(h), "head"); gtk_label_set_xalign(GTK_LABEL(h), 0);
    GtkWidget *s = gtk_label_new("Perch reads the words in the windows you can see (not what is hidden behind\n"
                                 "other windows, and never the terminals) and saves them for Claude to read.\n"
                                 "Nothing is looked at unless you press Yes.");
    gtk_style_context_add_class(gtk_widget_get_style_context(s), "small"); gtk_label_set_xalign(GTK_LABEL(s), 0);
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *bn = gtk_button_new_with_label("No"), *by = gtk_button_new_with_label("Yes, send");
    gtk_style_context_add_class(gtk_widget_get_style_context(bn), "no");
    gtk_style_context_add_class(gtk_widget_get_style_context(by), "yes");
    g_signal_connect(bn, "clicked", G_CALLBACK(no), NULL); g_signal_connect(by, "clicked", G_CALLBACK(yes), NULL);
    gtk_box_pack_end(GTK_BOX(row), by, FALSE, FALSE, 0); gtk_box_pack_end(GTK_BOX(row), bn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), h, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(box), s, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 8);
    gtk_container_add(GTK_CONTAINER(win), box);
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(bn);                       /* No has the keyboard: Enter never sends by mistake */
    gtk_main();
    return 0;
}
