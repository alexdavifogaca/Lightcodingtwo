#include "terminal.h"
#include "app.h"
#include "utils.h"

#include <vte/vte.h>

static void parse_color(GdkRGBA *out, const gchar *value, const gchar *fallback)
{
    if (!value || !*value || !gdk_rgba_parse(out, value))
        gdk_rgba_parse(out, fallback);
}

GtkWidget *lc_terminal_new(LcApp *app)
{
    VteTerminal *term = VTE_TERMINAL(vte_terminal_new());
    vte_terminal_set_scrollback_lines(term, 10000);
    vte_terminal_set_mouse_autohide(term, TRUE);
    vte_terminal_set_cursor_blink_mode(term, VTE_CURSOR_BLINK_ON);
    vte_terminal_set_scroll_on_output(term, FALSE);
    vte_terminal_set_scroll_on_keystroke(term, TRUE);
    app->terminal = GTK_WIDGET(term);
    lc_terminal_apply_theme(GTK_WIDGET(term), app);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll), GTK_SHADOW_NONE);
    gtk_container_add(GTK_CONTAINER(scroll), GTK_WIDGET(term));
    lc_gtk_add_css_class(scroll, "lc-terminal");
    return scroll;
}

void lc_terminal_spawn(GtkWidget *terminal, LcApp *app)
{
    if (!terminal || !app)
        return;
    const gchar *shell = app->config->shell && *app->config->shell
        ? app->config->shell : g_getenv("SHELL");
    if (!shell || !*shell)
        shell = "/bin/bash";
    gchar *argv[] = { (gchar *)shell, NULL };
    gchar *cwd = app->project_root && g_file_test(app->project_root, G_FILE_TEST_IS_DIR)
        ? g_strdup(app->project_root) : g_get_current_dir();
    vte_terminal_spawn_async(VTE_TERMINAL(terminal), VTE_PTY_DEFAULT, cwd, argv,
                             NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL,
                             -1, NULL, NULL, NULL);
    g_free(cwd);
}

void lc_terminal_apply_theme(GtkWidget *terminal, LcApp *app)
{
    if (!terminal || !app || !app->theme)
        return;
    LcTheme *t = app->theme;
    GdkRGBA fg, bg, cursor, selection;
    parse_color(&fg, t->fg, "#d8dee9");
    parse_color(&bg, t->bg, "#1e1e2e");
    parse_color(&cursor, t->cursor, t->accent ? t->accent : "#88c0d0");
    parse_color(&selection, t->selection, "#3b4252");

    vte_terminal_set_colors(VTE_TERMINAL(terminal), &fg, &bg, NULL, 0);
    vte_terminal_set_color_cursor(VTE_TERMINAL(terminal), &cursor);
    vte_terminal_set_color_highlight(VTE_TERMINAL(terminal), &selection);
    vte_terminal_set_color_highlight_foreground(VTE_TERMINAL(terminal), &fg);

    LcConfig *cfg = app->config;
    gchar *font = g_strdup_printf("%s %d",
        cfg->font_family && *cfg->font_family ? cfg->font_family : "Monospace",
        cfg->font_size > 0 ? cfg->font_size : 12);
    PangoFontDescription *fd = pango_font_description_from_string(font);
    if (fd) {
        vte_terminal_set_font(VTE_TERMINAL(terminal), fd);
        pango_font_description_free(fd);
    }
    g_free(font);
}

void lc_terminal_focus(GtkWidget *terminal)
{
    if (terminal)
        gtk_widget_grab_focus(terminal);
}
