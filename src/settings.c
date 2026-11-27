#include "settings.h"
#include "app.h"
#include "editor.h"
#include "quickbar.h"
#include "runner.h"
#include "terminal.h"
#include "utils.h"

#include <string.h>

typedef struct {
    LcApp *app;
    GtkWidget *dialog;
    GtkWidget *font_button;
    GtkWidget *theme_combo;
    GtkWidget *wrap_switch;
    GtkWidget *numbers_switch;
    GtkWidget *current_switch;
    GtkWidget *autosave_switch;
    GtkWidget *autosave_spin;
    GtkWidget *tab_spin;
    GtkWidget *indent_switch;
    GtkWidget *close_switch;
    GtkWidget *vim_switch;
    GtkWidget *lsp_switch;
    GtkWidget *shell_entry;
    GtkListStore *runners_store;
    GtkListStore *lsp_store;
    GtkWidget *runners_view;
    GtkWidget *lsp_view;
} SettingsCtx;

static GtkWidget *page_grid(void)
{
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 18);
    return grid;
}

static void grid_label(GtkGrid *grid, const gchar *text, gint row)
{
    GtkWidget *l = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    gtk_grid_attach(grid, l, 0, row, 1, 1);
}

static GtkWidget *add_switch(GtkGrid *grid, gint row, const gchar *text, gboolean active)
{
    grid_label(grid, text, row);
    GtkWidget *sw = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(sw), active);
    gtk_widget_set_halign(sw, GTK_ALIGN_START);
    gtk_grid_attach(grid, sw, 1, row, 1, 1);
    return sw;
}

static GtkWidget *add_spin(GtkGrid *grid, gint row, const gchar *text,
                           gdouble value, gdouble min, gdouble max, gdouble step)
{
    grid_label(grid, text, row);
    GtkWidget *sp = gtk_spin_button_new_with_range(min, max, step);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(sp), value);
    gtk_widget_set_halign(sp, GTK_ALIGN_START);
    gtk_grid_attach(grid, sp, 1, row, 1, 1);
    return sp;
}

static void on_cell_edited(GtkCellRendererText *renderer, const gchar *path,
                           const gchar *new_text, gpointer data)
{
    GtkListStore *store = data;
    GtkTreeIter iter;
    if (!gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(store), &iter, path))
        return;
    gint col = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(renderer), "lc-col"));
    gtk_list_store_set(store, &iter, col, new_text, -1);
}

static GtkWidget *build_table(GtkListStore *store, const gchar *col0, const gchar *col1,
                              gint height)
{
    GtkWidget *view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(view), TRUE);
    for (gint i = 0; i < 2; i++) {
        GtkCellRenderer *r = gtk_cell_renderer_text_new();
        g_object_set(r, "editable", TRUE, NULL);
        g_object_set_data(G_OBJECT(r), "lc-col", GINT_TO_POINTER(i));
        g_signal_connect(r, "edited", G_CALLBACK(on_cell_edited), store);
        GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(
            i == 0 ? col0 : col1, r, "text", i, NULL);
        gtk_tree_view_column_set_expand(c, i == 1);
        gtk_tree_view_append_column(GTK_TREE_VIEW(view), c);
    }
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scroll, -1, height);
    gtk_container_add(GTK_CONTAINER(scroll), view);
    return scroll;
}

static void on_add_row(GtkButton *b, gpointer data)
{
    GtkListStore *store = data;
    GtkTreeIter iter;
    gtk_list_store_append(store, &iter);
    gtk_list_store_set(store, &iter, 0, "ext", 1, "command {file}", -1);
}

static void on_remove_row(GtkButton *b, gpointer data)
{
    GtkWidget *view = data;
    GtkTreeModel *model = gtk_tree_view_get_model(GTK_TREE_VIEW(view));
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(view));
    GtkTreeIter iter;
    if (gtk_tree_selection_get_selected(sel, NULL, &iter))
        gtk_list_store_remove(GTK_LIST_STORE(model), &iter);
}

static GtkWidget *table_buttons(GtkListStore *store, GtkWidget *view)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *add = gtk_button_new_with_label("Add");
    GtkWidget *rem = gtk_button_new_with_label("Remove");
    g_signal_connect(add, "clicked", G_CALLBACK(on_add_row), store);
    g_signal_connect(rem, "clicked", G_CALLBACK(on_remove_row), view);
    gtk_box_pack_start(GTK_BOX(box), add, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), rem, FALSE, FALSE, 0);
    return box;
}

static GtkWidget *build_editor_page(SettingsCtx *ctx)
{
    LcConfig *cfg = ctx->app->config;
    GtkWidget *grid = page_grid();
    gint row = 0;

    grid_label(GTK_GRID(grid), "Fonte", row);
    gchar *font = g_strdup_printf("%s %d", cfg->font_family, cfg->font_size);
    ctx->font_button = gtk_font_button_new_with_font(font);
    g_free(font);
    gtk_font_button_set_show_style(GTK_FONT_BUTTON(ctx->font_button), FALSE);
    gtk_widget_set_halign(ctx->font_button, GTK_ALIGN_START);
    gtk_grid_attach(GTK_GRID(grid), ctx->font_button, 1, row++, 1, 1);

    ctx->wrap_switch = add_switch(GTK_GRID(grid), row++, "Quebra de linha", cfg->word_wrap);
    ctx->numbers_switch = add_switch(GTK_GRID(grid), row++, "Números de linha", cfg->line_numbers);
    ctx->current_switch = add_switch(GTK_GRID(grid), row++, "Destacar linha atual",
                                     cfg->highlight_current_line);
    ctx->autosave_switch = add_switch(GTK_GRID(grid), row++, "Salvamento automático", cfg->autosave);
    ctx->autosave_spin = add_spin(GTK_GRID(grid), row++, "Atraso do autosave (ms)",
                                  cfg->autosave_delay, 300, 60000, 100);
    ctx->tab_spin = add_spin(GTK_GRID(grid), row++, "Largura da tabulação", cfg->tab_width, 1, 16, 1);
    ctx->indent_switch = add_switch(GTK_GRID(grid), row++, "Indentação automática", cfg->auto_indent);
    ctx->close_switch = add_switch(GTK_GRID(grid), row++, "Fechar colchetes automaticamente", cfg->auto_close);
    ctx->vim_switch = add_switch(GTK_GRID(grid), row++, "Modo Vim (hjkl, i, Esc, dw, dd)", cfg->vim_mode);
    return grid;
}

static GtkWidget *build_appearance_page(SettingsCtx *ctx)
{
    GtkWidget *grid = page_grid();
    gint row = 0;
    grid_label(GTK_GRID(grid), "Tema", row);
    ctx->theme_combo = gtk_combo_box_text_new();
    for (guint i = 0; i < ctx->app->themes->len; i++) {
        LcTheme *t = g_ptr_array_index(ctx->app->themes, i);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(ctx->theme_combo), t->id, t->name);
        if (t == ctx->app->theme)
            gtk_combo_box_set_active(GTK_COMBO_BOX(ctx->theme_combo), (gint)i);
    }
    gtk_widget_set_halign(ctx->theme_combo, GTK_ALIGN_START);
    gtk_grid_attach(GTK_GRID(grid), ctx->theme_combo, 1, row++, 1, 1);

    GtkWidget *hint = gtk_label_new(
        "Coloque arquivos JSON de tema em ~/.config/lightcode/themes/ e use\n"
        "“Recarregar temas” na paleta de comandos (Ctrl+Shift+P) para atualizar.\n"
        "Salve o tema atual como JSON com o comando Salvar tema atual.");
    gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
    lc_gtk_add_css_class(hint, "lc-empty");
    gtk_grid_attach(GTK_GRID(grid), hint, 0, row++, 2, 1);
    return grid;
}

static GtkWidget *build_tools_page(SettingsCtx *ctx)
{
    LcConfig *cfg = ctx->app->config;
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(box), 18);

    GtkWidget *lsp_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *lsp_label = gtk_label_new("Ativar LSP");
    gtk_widget_set_hexpand(lsp_label, TRUE);
    gtk_label_set_xalign(GTK_LABEL(lsp_label), 0.0f);
    ctx->lsp_switch = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(ctx->lsp_switch), cfg->lsp_enabled);
    gtk_box_pack_start(GTK_BOX(lsp_row), lsp_label, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(lsp_row), ctx->lsp_switch, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), lsp_row, FALSE, FALSE, 0);

    GtkWidget *shell_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *shell_label = gtk_label_new("Shell do terminal");
    gtk_label_set_xalign(GTK_LABEL(shell_label), 0.0f);
    ctx->shell_entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(ctx->shell_entry), cfg->shell ? cfg->shell : "/bin/bash");
    gtk_widget_set_hexpand(ctx->shell_entry, TRUE);
    gtk_box_pack_start(GTK_BOX(shell_row), shell_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(shell_row), ctx->shell_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), shell_row, FALSE, FALSE, 0);

    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(box), sep, FALSE, FALSE, 4);

    GtkWidget *run_label = gtk_label_new("Executores por linguagem (extensão → comando)");
    gtk_label_set_xalign(GTK_LABEL(run_label), 0.0f);
    lc_gtk_add_css_class(run_label, "lc-section-title");
    gtk_box_pack_start(GTK_BOX(box), run_label, FALSE, FALSE, 0);

    ctx->runners_store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_STRING);
    GHashTableIter it;
    gpointer k, v;
    g_hash_table_iter_init(&it, cfg->runners);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        GtkTreeIter row;
        gtk_list_store_append(ctx->runners_store, &row);
        gtk_list_store_set(ctx->runners_store, &row, 0, k, 1, v, -1);
    }
    GtkWidget *runners_scroll = build_table(ctx->runners_store, "Extensão", "Comando", 130);
    ctx->runners_view = gtk_bin_get_child(GTK_BIN(runners_scroll));
    gtk_box_pack_start(GTK_BOX(box), runners_scroll, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box),
        table_buttons(ctx->runners_store, ctx->runners_view), FALSE, FALSE, 0);

    GtkWidget *lsp_label2 = gtk_label_new("Servidores de linguagem (linguagem → comando)");
    gtk_label_set_xalign(GTK_LABEL(lsp_label2), 0.0f);
    lc_gtk_add_css_class(lsp_label2, "lc-section-title");
    gtk_box_pack_start(GTK_BOX(box), lsp_label2, FALSE, FALSE, 4);

    ctx->lsp_store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_STRING);
    g_hash_table_iter_init(&it, cfg->lsp_servers);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        GtkTreeIter row;
        gtk_list_store_append(ctx->lsp_store, &row);
        gtk_list_store_set(ctx->lsp_store, &row, 0, k, 1, v, -1);
    }
    GtkWidget *lsp_scroll = build_table(ctx->lsp_store, "Linguagem", "Comando", 110);
    ctx->lsp_view = gtk_bin_get_child(GTK_BIN(lsp_scroll));
    gtk_box_pack_start(GTK_BOX(box), lsp_scroll, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box),
        table_buttons(ctx->lsp_store, ctx->lsp_view), FALSE, FALSE, 0);

    GtkWidget *hint = gtk_label_new(
        "Servidores iniciam sob demanda ao abrir um arquivo compatível. "
        "Comandos são divididos como o shell faria.");
    gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
    lc_gtk_add_css_class(hint, "lc-empty");
    gtk_box_pack_start(GTK_BOX(box), hint, FALSE, FALSE, 0);
    return box;
}

static void rebuild_map(GHashTable *table, GtkListStore *store)
{
    g_hash_table_remove_all(table);
    GtkTreeIter iter;
    if (!gtk_tree_model_get_iter_first(GTK_TREE_MODEL(store), &iter))
        return;
    do {
        gchar *key = NULL, *value = NULL;
        gtk_tree_model_get(GTK_TREE_MODEL(store), &iter, 0, &key, 1, &value, -1);
        if (key && *key && value && *value)
            g_hash_table_replace(table, g_strdup(key), g_strdup(value));
        g_free(key);
        g_free(value);
    } while (gtk_tree_model_iter_next(GTK_TREE_MODEL(store), &iter));
}

static void apply_settings(SettingsCtx *ctx)
{
    LcApp *app = ctx->app;
    LcConfig *cfg = app->config;

    const gchar *font = gtk_font_chooser_get_font(GTK_FONT_CHOOSER(ctx->font_button));
    if (font && *font) {
        PangoFontDescription *fd = pango_font_description_from_string(font);
        if (fd) {
            const gchar *family = pango_font_description_get_family(fd);
            if (family && *family) {
                g_free(cfg->font_family);
                cfg->font_family = g_strdup(family);
            }
            gint size = pango_font_description_get_size(fd) / PANGO_SCALE;
            if (size > 0)
                cfg->font_size = CLAMP(size, 6, 72);
            pango_font_description_free(fd);
        }
    }

    cfg->word_wrap = gtk_switch_get_active(GTK_SWITCH(ctx->wrap_switch));
    cfg->line_numbers = gtk_switch_get_active(GTK_SWITCH(ctx->numbers_switch));
    cfg->highlight_current_line = gtk_switch_get_active(GTK_SWITCH(ctx->current_switch));
    cfg->autosave = gtk_switch_get_active(GTK_SWITCH(ctx->autosave_switch));
    cfg->autosave_delay = (guint)gtk_spin_button_get_value(GTK_SPIN_BUTTON(ctx->autosave_spin));
    cfg->tab_width = (guint)gtk_spin_button_get_value(GTK_SPIN_BUTTON(ctx->tab_spin));
    cfg->auto_indent = gtk_switch_get_active(GTK_SWITCH(ctx->indent_switch));
    cfg->auto_close = gtk_switch_get_active(GTK_SWITCH(ctx->close_switch));
    cfg->vim_mode = gtk_switch_get_active(GTK_SWITCH(ctx->vim_switch));
    cfg->lsp_enabled = gtk_switch_get_active(GTK_SWITCH(ctx->lsp_switch));

    const gchar *shell = gtk_entry_get_text(GTK_ENTRY(ctx->shell_entry));
    if (shell && *shell) {
        g_free(cfg->shell);
        cfg->shell = g_strdup(shell);
    }

    gint theme_idx = gtk_combo_box_get_active(GTK_COMBO_BOX(ctx->theme_combo));
    if (theme_idx >= 0 && (guint)theme_idx < app->themes->len) {
        LcTheme *t = g_ptr_array_index(app->themes, theme_idx);
        if (t != app->theme)
            lc_app_set_theme(app, t->id);
    }

    rebuild_map(cfg->runners, ctx->runners_store);
    rebuild_map(cfg->lsp_servers, ctx->lsp_store);
    lc_config_save(cfg);

    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    for (gint i = 0; i < n; i++) {
        GtkWidget *child = gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), i);
        LcEditor *ed = g_object_get_data(G_OBJECT(child), "lc-editor");
        if (ed) {
            lc_editor_apply_settings(ed);
            lc_editor_apply_theme(ed);
            lc_editor_vim_sync(ed);
        }
    }
    if (app->terminal)
        lc_terminal_apply_theme(app->terminal, app);
    lc_runner_apply_theme(app);
    lc_quickbar_refresh(app);
    lc_app_update_status(app);
    lc_app_status(app, "Settings saved");
}

void lc_settings_show(LcApp *app)
{
    if (!app || !app->window)
        return;
    SettingsCtx ctx = { 0 };
    ctx.app = app;
    GtkWidget *dlg = gtk_dialog_new_with_buttons("Configurações", GTK_WINDOW(app->window),
        GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        "_Cancelar", GTK_RESPONSE_CANCEL, "_Salvar", GTK_RESPONSE_ACCEPT, NULL);
    ctx.dialog = dlg;
    gtk_window_set_default_size(GTK_WINDOW(dlg), 700, 620);

    GtkWidget *nb = gtk_notebook_new();
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), build_editor_page(&ctx),
                             gtk_label_new("Editor"));
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), build_appearance_page(&ctx),
                             gtk_label_new("Aparência"));
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), build_tools_page(&ctx),
                             gtk_label_new("Ferramentas"));
    gtk_container_set_border_width(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), 8);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), nb, TRUE, TRUE, 0);
    gtk_widget_show_all(nb);

    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT)
        apply_settings(&ctx);
    gtk_widget_destroy(dlg);
    g_object_unref(ctx.runners_store);
    g_object_unref(ctx.lsp_store);
}
