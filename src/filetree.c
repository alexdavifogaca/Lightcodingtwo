#include "filetree.h"
#include "app.h"
#include "utils.h"

#include <string.h>

enum {
    COL_ICON,
    COL_NAME,
    COL_PATH,
    COL_IS_DIR,
    COL_LOADED,
    N_COLS
};

typedef struct {
    gchar *name;
    gchar *path;
    gboolean is_dir;
} FsEntry;

static void fs_entry_free(FsEntry *e)
{
    if (!e)
        return;
    g_free(e->name);
    g_free(e->path);
    g_free(e);
}

static gboolean ignored_name(const gchar *name)
{
    if (!name || !*name)
        return TRUE;
    if (name[0] == '.')
        return TRUE;
    return g_strcmp0(name, "node_modules") == 0 ||
           g_strcmp0(name, "__pycache__") == 0 ||
           g_strcmp0(name, ".git") == 0;
}

static gint cmp_entry(gconstpointer a, gconstpointer b)
{
    const FsEntry *ea = *(FsEntry * const *)a;
    const FsEntry *eb = *(FsEntry * const *)b;
    if (ea->is_dir != eb->is_dir)
        return ea->is_dir ? -1 : 1;
    return g_ascii_strcasecmp(ea->name, eb->name);
}

static void load_dir(GtkTreeStore *store, GtkTreeIter *parent, const gchar *path)
{
    GDir *dir = g_dir_open(path, 0, NULL);
    if (!dir)
        return;
    GPtrArray *entries = g_ptr_array_new_with_free_func((GDestroyNotify)fs_entry_free);
    const gchar *name;
    while ((name = g_dir_read_name(dir))) {
        if (ignored_name(name))
            continue;
        FsEntry *e = g_new0(FsEntry, 1);
        e->name = g_strdup(name);
        e->path = g_build_filename(path, name, NULL);
        e->is_dir = g_file_test(e->path, G_FILE_TEST_IS_DIR);
        g_ptr_array_add(entries, e);
    }
    g_dir_close(dir);
    g_ptr_array_sort(entries, cmp_entry);

    for (guint i = 0; i < entries->len; i++) {
        FsEntry *e = g_ptr_array_index(entries, i);
        GtkTreeIter iter;
        gtk_tree_store_append(store, &iter, parent);
        gtk_tree_store_set(store, &iter,
                           COL_ICON, e->is_dir ? "folder" : "text-x-generic",
                           COL_NAME, e->name,
                           COL_PATH, e->path,
                           COL_IS_DIR, e->is_dir,
                           COL_LOADED, FALSE,
                           -1);
        if (e->is_dir) {
            GtkTreeIter dummy;
            gtk_tree_store_append(store, &dummy, &iter);
            gtk_tree_store_set(store, &dummy, COL_NAME, "", COL_LOADED, TRUE, -1);
        }
    }
    g_ptr_array_free(entries, TRUE);
}

static void clear_store(GtkTreeStore *store)
{
    GtkTreeIter iter;
    if (gtk_tree_model_get_iter_first(GTK_TREE_MODEL(store), &iter)) {
        while (gtk_tree_store_remove(store, &iter)) {
        }
    }
}

static void on_row_activated(GtkTreeView *view, GtkTreePath *path,
                             GtkTreeViewColumn *column, gpointer data)
{
    GtkWidget *stack = data;
    LcApp *app = g_object_get_data(G_OBJECT(stack), "lc-filetree-app");
    GtkTreeStore *store = g_object_get_data(G_OBJECT(stack), "lc-filetree-store");
    GtkTreeIter iter;
    if (!gtk_tree_model_get_iter(GTK_TREE_MODEL(store), &iter, path))
        return;
    gboolean is_dir = FALSE;
    gchar *full = NULL;
    gtk_tree_model_get(GTK_TREE_MODEL(store), &iter, COL_IS_DIR, &is_dir, COL_PATH, &full, -1);
    if (is_dir) {
        if (gtk_tree_view_row_expanded(view, path))
            gtk_tree_view_collapse_row(view, path);
        else
            gtk_tree_view_expand_row(view, path, FALSE);
    } else if (full && app) {
        lc_app_open_file(app, full, 0);
    }
    g_free(full);
}

static void on_row_expanded(GtkTreeView *view, GtkTreeIter *iter, GtkTreePath *path,
                            gpointer data)
{
    GtkWidget *stack = data;
    GtkTreeStore *store = g_object_get_data(G_OBJECT(stack), "lc-filetree-store");
    gboolean loaded = FALSE;
    gchar *full = NULL;
    gtk_tree_model_get(GTK_TREE_MODEL(store), iter, COL_LOADED, &loaded, COL_PATH, &full, -1);
    if (loaded || !full) {
        g_free(full);
        return;
    }
    GtkTreeIter child;
    gboolean has_child = gtk_tree_model_iter_children(GTK_TREE_MODEL(store), &child, iter);
    while (has_child) {
        if (!gtk_tree_store_remove(store, &child))
            break;
        has_child = gtk_tree_model_iter_children(GTK_TREE_MODEL(store), &child, iter);
    }
    load_dir(store, iter, full);
    gtk_tree_store_set(store, iter, COL_LOADED, TRUE, -1);
    g_free(full);
}

GtkWidget *lc_filetree_new(LcApp *app)
{
    GtkWidget *stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_widget_set_vexpand(stack, TRUE);

    GtkWidget *empty = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_valign(empty, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(empty, GTK_ALIGN_CENTER);
    GtkWidget *icon = gtk_image_new_from_icon_name("folder-symbolic", GTK_ICON_SIZE_DIALOG);
    gtk_widget_set_opacity(icon, 0.35);
    gtk_box_pack_start(GTK_BOX(empty), icon, FALSE, FALSE, 0);
    GtkWidget *lbl = gtk_label_new("Abra uma pasta\npara navegar nos arquivos");
    gtk_label_set_justify(GTK_LABEL(lbl), GTK_JUSTIFY_CENTER);
    lc_gtk_add_css_class(lbl, "lc-empty");
    gtk_box_pack_start(GTK_BOX(empty), lbl, FALSE, FALSE, 0);
    gtk_stack_add_named(GTK_STACK(stack), empty, "empty");

    GtkTreeStore *store = gtk_tree_store_new(N_COLS, G_TYPE_STRING, G_TYPE_STRING,
                                             G_TYPE_STRING, G_TYPE_BOOLEAN, G_TYPE_BOOLEAN);
    GtkWidget *view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(view), FALSE);
    gtk_tree_view_set_enable_tree_lines(GTK_TREE_VIEW(view), FALSE);
    gtk_tree_view_set_show_expanders(GTK_TREE_VIEW(view), TRUE);
    gtk_tree_selection_set_mode(gtk_tree_view_get_selection(GTK_TREE_VIEW(view)),
                                GTK_SELECTION_SINGLE);

    GtkCellRenderer *pix = gtk_cell_renderer_pixbuf_new();
    g_object_set(pix, "width", 20, "xpad", 2, NULL);
    GtkTreeViewColumn *col = gtk_tree_view_column_new_with_attributes("", pix,
                                                                     "icon-name", COL_ICON, NULL);
    gtk_tree_view_column_set_sizing(col, GTK_TREE_VIEW_COLUMN_FIXED);
    gtk_tree_view_column_set_fixed_width(col, 24);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), col);

    GtkCellRenderer *text = gtk_cell_renderer_text_new();
    g_object_set(text, "ellipsize", PANGO_ELLIPSIZE_MIDDLE, NULL);
    col = gtk_tree_view_column_new_with_attributes("", text, "text", COL_NAME, NULL);
    gtk_tree_view_column_set_expand(col, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), col);

    GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scrolled), GTK_SHADOW_NONE);
    gtk_container_add(GTK_CONTAINER(scrolled), view);
    gtk_stack_add_named(GTK_STACK(stack), scrolled, "tree");
    gtk_stack_set_visible_child_name(GTK_STACK(stack), "empty");

    g_object_set_data(G_OBJECT(stack), "lc-filetree-app", app);
    g_object_set_data(G_OBJECT(stack), "lc-filetree-store", store);
    g_object_set_data(G_OBJECT(stack), "lc-filetree-view", view);
    g_signal_connect(view, "row-activated", G_CALLBACK(on_row_activated), stack);
    g_signal_connect(view, "row-expanded", G_CALLBACK(on_row_expanded), stack);
    g_object_unref(store);
    return stack;
}

void lc_filetree_set_root(GtkWidget *filetree, const gchar *root)
{
    if (!filetree)
        return;
    GtkTreeStore *store = g_object_get_data(G_OBJECT(filetree), "lc-filetree-store");
    if (!store)
        return;
    clear_store(store);
    if (!root || !*root || !g_file_test(root, G_FILE_TEST_IS_DIR)) {
        gtk_stack_set_visible_child_name(GTK_STACK(filetree), "empty");
        return;
    }
    load_dir(store, NULL, root);
    gtk_stack_set_visible_child_name(GTK_STACK(filetree), "tree");
}

void lc_filetree_refresh(GtkWidget *filetree)
{
    if (!filetree)
        return;
    LcApp *app = g_object_get_data(G_OBJECT(filetree), "lc-filetree-app");
    lc_filetree_set_root(filetree, app ? app->project_root : NULL);
}
