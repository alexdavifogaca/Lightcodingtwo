#include "palette.h"
#include "app.h"
#include "utils.h"

#include <string.h>

enum { ROW_COMMAND, ROW_FILE, ROW_THEME };

static void refill(LcApp *app);
static void activate_row(LcApp *app, GtkListBoxRow *row);

static void clear_list(LcApp *app)
{
    GList *children = gtk_container_get_children(GTK_CONTAINER(app->palette_list));
    for (GList *l = children; l; l = l->next)
        gtk_widget_destroy(GTK_WIDGET(l->data));
    g_list_free(children);
}

static GtkWidget *add_row(LcApp *app, const gchar *title, const gchar *detail,
                          gint kind, const gchar *value)
{
    GtkWidget *row = gtk_list_box_row_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    gtk_container_set_border_width(GTK_CONTAINER(box), 6);
    GtkWidget *t = gtk_label_new(title);
    gtk_label_set_xalign(GTK_LABEL(t), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(t), PANGO_ELLIPSIZE_MIDDLE);
    lc_gtk_add_css_class(t, "lc-palette-title");
    gtk_box_pack_start(GTK_BOX(box), t, FALSE, FALSE, 0);
    if (detail && *detail) {
        GtkWidget *d = gtk_label_new(detail);
        gtk_label_set_xalign(GTK_LABEL(d), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(d), PANGO_ELLIPSIZE_MIDDLE);
        lc_gtk_add_css_class(d, "lc-palette-detail");
        gtk_box_pack_start(GTK_BOX(box), d, FALSE, FALSE, 0);
    }
    gtk_container_add(GTK_CONTAINER(row), box);
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), TRUE);
    g_object_set_data(G_OBJECT(row), "lc-kind", GINT_TO_POINTER(kind));
    g_object_set_data_full(G_OBJECT(row), "lc-value", g_strdup(value), g_free);
    gtk_list_box_insert(GTK_LIST_BOX(app->palette_list), row, -1);
    gtk_widget_show_all(row);
    return row;
}

static gboolean matches(const gchar *haystack, const gchar *needle)
{
    if (!needle || !*needle)
        return TRUE;
    if (!haystack)
        return FALSE;
    gchar *hc = g_utf8_casefold(haystack, -1);
    gchar *nc = g_utf8_casefold(needle, -1);
    gboolean ok;
    if (!hc || !nc) {
        ok = FALSE;
    } else {
        gchar *h = g_utf8_normalize(hc, -1, G_NORMALIZE_ALL);
        gchar *n = g_utf8_normalize(nc, -1, G_NORMALIZE_ALL);
        ok = h && n && strstr(h, n) != NULL;
        g_free(h);
        g_free(n);
    }
    g_free(hc);
    g_free(nc);
    return ok;
}

static void refill(LcApp *app)
{
    clear_list(app);
    const gchar *query = gtk_entry_get_text(GTK_ENTRY(app->palette_entry));
    if (app->palette_mode == 2) {
        for (guint i = 0; i < app->themes->len; i++) {
            LcTheme *theme = g_ptr_array_index(app->themes, i);
            if (matches(theme->name, query) || matches(theme->id, query)) {
                gchar *detail = theme == app->theme
                    ? g_strdup_printf("Tema · %s · ativo", theme->id)
                    : g_strdup_printf("Theme · %s", theme->id);
                add_row(app, theme->name, detail, ROW_THEME, theme->id);
                g_free(detail);
            }
        }
    } else if (app->palette_mode == 1) {
        if (!app->palette_files)
            return;
        for (guint i = 0; i < app->palette_files->len; i++) {
            const gchar *rel = g_ptr_array_index(app->palette_files, i);
            if (matches(rel, query))
                add_row(app, rel, "Arquivo", ROW_FILE, rel);
        }
    } else {
        for (guint i = 0; i < app->command_order->len; i++) {
            LcCommand *cmd = g_ptr_array_index(app->command_order, i);
            if (matches(cmd->title, query) || matches(cmd->id, query)) {
                gchar *detail = cmd->accel && *cmd->accel
                    ? g_strdup_printf("Comando  ·  %s", cmd->accel)
                    : g_strdup("Comando");
                add_row(app, cmd->title, detail, ROW_COMMAND, cmd->id);
                g_free(detail);
            }
        }
    }
    GtkListBoxRow *first = gtk_list_box_get_row_at_index(GTK_LIST_BOX(app->palette_list), 0);
    if (first)
        gtk_list_box_select_row(GTK_LIST_BOX(app->palette_list), first);
}

static void on_entry_changed(GtkEditable *editable, gpointer data)
{
    refill(data);
}

static void activate_row(LcApp *app, GtkListBoxRow *row)
{
    if (!row)
        return;
    gint kind = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "lc-kind"));
    const gchar *value = g_object_get_data(G_OBJECT(row), "lc-value");
    if (!value)
        return;
    gchar *copy = g_strdup(value);
    gtk_popover_popdown(GTK_POPOVER(app->palette_popover));
    if (kind == ROW_FILE)
        lc_app_open_file(app, copy, 0);
    else if (kind == ROW_THEME)
        lc_app_set_theme(app, copy);
    else
        lc_app_run_command(app, copy);
    g_free(copy);
}

static void on_row_activated(GtkListBox *list, GtkListBoxRow *row, gpointer data)
{
    activate_row(data, row);
}

static void on_entry_activate(GtkEntry *entry, gpointer data)
{
    LcApp *app = data;
    GtkListBoxRow *row = gtk_list_box_get_selected_row(GTK_LIST_BOX(app->palette_list));
    if (!row)
        row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(app->palette_list), 0);
    activate_row(app, row);
}

static gboolean on_entry_key(GtkWidget *widget, GdkEventKey *event, gpointer data)
{
    LcApp *app = data;
    if (event->keyval == GDK_KEY_Escape) {
        gtk_popover_popdown(GTK_POPOVER(app->palette_popover));
        return TRUE;
    }
    if (event->keyval == GDK_KEY_Down || event->keyval == GDK_KEY_Up) {
        GtkListBox *list = GTK_LIST_BOX(app->palette_list);
        GtkListBoxRow *cur = gtk_list_box_get_selected_row(list);
        gint index = 0;
        if (cur)
            index = gtk_list_box_row_get_index(cur);
        if (event->keyval == GDK_KEY_Down)
            index++;
        else if (index > 0)
            index--;
        GtkListBoxRow *next = gtk_list_box_get_row_at_index(list, index);
        if (next)
            gtk_list_box_select_row(list, next);
        return TRUE;
    }
    return FALSE;
}

GtkWidget *lc_palette_new(LcApp *app)
{
    GtkWidget *pop = gtk_popover_new(app->header);
    gtk_popover_set_position(GTK_POPOVER(pop), GTK_POS_BOTTOM);
    gtk_popover_set_modal(GTK_POPOVER(pop), TRUE);
    gtk_popover_set_constrain_to(GTK_POPOVER(pop), GTK_POPOVER_CONSTRAINT_WINDOW);
    lc_gtk_add_css_class(pop, "lc-palette");

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(box, 580, -1);
    GtkWidget *entry = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Digite um comando…");
    gtk_widget_set_margin_start(entry, 8);
    gtk_widget_set_margin_end(entry, 8);
    gtk_widget_set_margin_top(entry, 8);
    gtk_widget_set_margin_bottom(entry, 4);
    gtk_box_pack_start(GTK_BOX(box), entry, FALSE, FALSE, 0);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), 360);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);
    GtkWidget *list = gtk_list_box_new();
    lc_gtk_add_css_class(list, "lc-palette-list");
    gtk_container_add(GTK_CONTAINER(scroll), list);
    gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(pop), box);

    app->palette_popover = pop;
    app->palette_entry = entry;
    app->palette_list = list;
    app->palette_scroll = scroll;

    g_signal_connect(entry, "changed", G_CALLBACK(on_entry_changed), app);
    g_signal_connect(entry, "activate", G_CALLBACK(on_entry_activate), app);
    g_signal_connect(entry, "key-press-event", G_CALLBACK(on_entry_key), app);
    g_signal_connect(list, "row-activated", G_CALLBACK(on_row_activated), app);
    return pop;
}

static void scan_dir(const gchar *root, const gchar *rel, GPtrArray *out,
                     guint *count, gint depth)
{
    if (*count >= 8000 || depth > 14)
        return;
    gchar *path = rel && *rel ? g_build_filename(root, rel, NULL) : g_strdup(root);
    GDir *dir = g_dir_open(path, 0, NULL);
    if (!dir) {
        g_free(path);
        return;
    }
    const gchar *name;
    while ((name = g_dir_read_name(dir)) && *count < 8000) {
        if (name[0] == '.' || g_strcmp0(name, "node_modules") == 0 ||
            g_strcmp0(name, "__pycache__") == 0)
            continue;
        gchar *child_rel = rel && *rel ? g_build_filename(rel, name, NULL) : g_strdup(name);
        gchar *child_abs = g_build_filename(path, name, NULL);
        if (g_file_test(child_abs, G_FILE_TEST_IS_SYMLINK)) {
            g_free(child_abs);
            g_free(child_rel);
            continue;
        }
        if (g_file_test(child_abs, G_FILE_TEST_IS_DIR)) {
            scan_dir(root, child_rel, out, count, depth + 1);
        } else if (g_file_test(child_abs, G_FILE_TEST_IS_REGULAR)) {
            g_ptr_array_add(out, child_rel);
            child_rel = NULL;
            (*count)++;
        }
        g_free(child_rel);
        g_free(child_abs);
    }
    g_dir_close(dir);
    g_free(path);
}

static gint cmp_str(gconstpointer a, gconstpointer b)
{
    return g_ascii_strcasecmp(*(const gchar * const *)a, *(const gchar * const *)b);
}

void lc_app_palette_show(LcApp *app, gint mode)
{
    if (!app || !app->palette_popover)
        return;
    app->palette_mode = mode;
    if (mode == 1) {
        if (app->palette_files)
            g_ptr_array_free(app->palette_files, TRUE);
        app->palette_files = g_ptr_array_new_with_free_func(g_free);
        if (app->project_root) {
            guint count = 0;
            scan_dir(app->project_root, "", app->palette_files, &count, 0);
            g_ptr_array_sort(app->palette_files, cmp_str);
        } else {
            for (guint i = 0; i < app->config->recent_files->len; i++)
                g_ptr_array_add(app->palette_files,
                                g_strdup(g_ptr_array_index(app->config->recent_files, i)));
        }
        gtk_entry_set_placeholder_text(GTK_ENTRY(app->palette_entry), "Ir para arquivo…");
    } else if (mode == 2) {
        gtk_entry_set_placeholder_text(GTK_ENTRY(app->palette_entry), "Selecione um tema…");
    } else {
        gtk_entry_set_placeholder_text(GTK_ENTRY(app->palette_entry), "Digite um comando…");
    }
    gtk_entry_set_text(GTK_ENTRY(app->palette_entry), "");
    refill(app);
    gtk_popover_popup(GTK_POPOVER(app->palette_popover));
    gtk_widget_grab_focus(app->palette_entry);
}

void lc_app_quick_open(LcApp *app)
{
    lc_app_palette_show(app, 1);
}
