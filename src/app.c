#include "app.h"
#include "editor.h"
#include "filetree.h"
#include "lsp.h"
#include "plugin.h"
#include "quickbar.h"
#include "runner.h"
#include "settings.h"
#include "terminal.h"
#include "update.h"
#include "utils.h"

#include <stdarg.h>
#include <string.h>
#include <stdlib.h>

static void command_free(LcCommand *cmd)
{
    if (!cmd)
        return;
    g_free(cmd->id);
    g_free(cmd->title);
    g_free(cmd->accel);
    g_free(cmd);
}

static void on_action_activate(GSimpleAction *action, GVariant *param, gpointer data)
{
    LcCommand *cmd = data;
    if (cmd && cmd->fn)
        cmd->fn(cmd->app, cmd->data);
}

void lc_app_add_command(LcApp *app, const gchar *id, const gchar *title,
                        const gchar *accel, LcCommandFn fn, gpointer data)
{
    if (!app || !id || !fn || lc_app_has_command(app, id))
        return;
    LcCommand *cmd = g_new0(LcCommand, 1);
    cmd->app = app;
    cmd->id = g_strdup(id);
    cmd->title = g_strdup(title ? title : id);
    cmd->accel = g_strdup(accel);
    cmd->fn = fn;
    cmd->data = data;
    g_hash_table_insert(app->commands, g_strdup(id), cmd);
    g_ptr_array_add(app->command_order, cmd);

    GSimpleAction *act = g_simple_action_new(id, NULL);
    g_signal_connect(act, "activate", G_CALLBACK(on_action_activate), cmd);
    g_action_map_add_action(G_ACTION_MAP(app->gtk), G_ACTION(act));
    g_object_unref(act);

    if (accel && *accel) {
        gchar *action_name = g_strdup_printf("app.%s", id);
        const gchar *accels[] = { accel, NULL };
        gtk_application_set_accels_for_action(app->gtk, action_name, accels);
        g_free(action_name);
    }
}

void lc_app_run_command(LcApp *app, const gchar *id)
{
    if (!app || !id)
        return;
    LcCommand *cmd = g_hash_table_lookup(app->commands, id);
    if (cmd && cmd->fn)
        cmd->fn(app, cmd->data);
}

void lc_app_remove_command(LcApp *app, const gchar *id)
{
    if (!app || !id)
        return;
    LcCommand *cmd = g_hash_table_lookup(app->commands, id);
    if (!cmd)
        return;
    g_action_map_remove_action(G_ACTION_MAP(app->gtk), id);
    g_hash_table_remove(app->commands, id);
    g_ptr_array_remove(app->command_order, cmd);
}

gboolean lc_app_has_command(LcApp *app, const gchar *id)
{
    return app && id && g_hash_table_contains(app->commands, id);
}

void lc_app_status(LcApp *app, const gchar *fmt, ...)
{
    if (!app || app->closing)
        return;
    va_list ap;
    va_start(ap, fmt);
    gchar *msg = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    if (app->status_msg)
        gtk_label_set_text(GTK_LABEL(app->status_msg), msg);
    if (app->status_timeout)
        g_source_remove(app->status_timeout);
    app->status_timeout = 0;
    g_free(msg);
}

static gboolean clear_status(gpointer data)
{
    LcApp *app = data;
    app->status_timeout = 0;
    if (app->status_msg)
        gtk_label_set_text(GTK_LABEL(app->status_msg), "Pronto");
    return G_SOURCE_REMOVE;
}

static void status_timed(LcApp *app, const gchar *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    gchar *msg = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    if (app->status_msg)
        gtk_label_set_text(GTK_LABEL(app->status_msg), msg);
    if (app->status_timeout)
        g_source_remove(app->status_timeout);
    app->status_timeout = g_timeout_add_seconds(6, clear_status, app);
    g_free(msg);
}

void lc_app_apply_theme(LcApp *app)
{
    if (!app || !app->theme || !app->css)
        return;
    gchar *css = lc_theme_css(app->theme);
    GError *err = NULL;
    gtk_css_provider_load_from_data(app->css, css, -1, &err);
    if (err) {
        g_warning("LightCode: theme CSS: %s", err->message);
        g_clear_error(&err);
    }
    g_free(css);
    if (app->terminal)
        lc_terminal_apply_theme(app->terminal, app);
    lc_runner_apply_theme(app);
}

void lc_app_set_theme(LcApp *app, const gchar *id)
{
    if (!app || !id)
        return;
    LcTheme *t = lc_theme_find(app->themes, id);
    if (!t)
        return;
    app->theme = t;
    g_free(app->config->theme);
    app->config->theme = g_strdup(id);
    lc_app_apply_theme(app);
    if (app->notebook) {
        gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
        for (gint i = 0; i < n; i++) {
            GtkWidget *child = gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), i);
            LcEditor *ed = g_object_get_data(G_OBJECT(child), "lc-editor");
            if (ed)
                lc_editor_apply_theme(ed);
        }
    }
    lc_quickbar_refresh(app);
    lc_app_status(app, "Tema: %s", t->name);
}

LcEditor *lc_app_current_editor(LcApp *app)
{
    if (!app || !app->notebook)
        return NULL;
    gint page = gtk_notebook_get_current_page(GTK_NOTEBOOK(app->notebook));
    if (page < 0)
        return NULL;
    GtkWidget *child = gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), page);
    return child ? g_object_get_data(G_OBJECT(child), "lc-editor") : NULL;
}

LcEditor *lc_app_find_editor(LcApp *app, const gchar *path)
{
    if (!app || !path || !app->notebook)
        return NULL;
    gchar *abs = g_canonicalize_filename(path, NULL);
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    LcEditor *found = NULL;
    for (gint i = 0; i < n; i++) {
        GtkWidget *child = gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), i);
        LcEditor *ed = child ? g_object_get_data(G_OBJECT(child), "lc-editor") : NULL;
        if (ed && g_strcmp0(lc_editor_path(ed), abs) == 0) {
            found = ed;
            break;
        }
    }
    g_free(abs);
    return found;
}

void lc_app_reload_themes(LcApp *app)
{
    if (!app)
        return;
    gchar *id = app->theme ? g_strdup(app->theme->id) : NULL;
    g_ptr_array_free(app->themes, TRUE);
    app->themes = lc_theme_load_all();
    app->theme = id ? lc_theme_find(app->themes, id) : NULL;
    if (!app->theme && app->themes->len)
        app->theme = g_ptr_array_index(app->themes, 0);
    g_free(id);
    lc_app_apply_theme(app);
    if (app->notebook) {
        gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
        for (gint i = 0; i < n; i++) {
            GtkWidget *child = gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), i);
            LcEditor *ed = g_object_get_data(G_OBJECT(child), "lc-editor");
            if (ed)
                lc_editor_apply_theme(ed);
        }
    }
    lc_quickbar_refresh(app);
    lc_app_status(app, "Temas recarregados (%u disponíveis)", app->themes->len);
}

static gchar *theme_slug(const gchar *name)
{
    GString *s = g_string_new(NULL);
    for (const gchar *p = name; p && *p; p++) {
        if (g_ascii_isalnum(*p))
            g_string_append_c(s, g_ascii_tolower(*p));
        else if (s->len > 0 && s->str[s->len - 1] != '-')
            g_string_append_c(s, '-');
    }
    if (s->len > 0 && s->str[s->len - 1] == '-')
        g_string_truncate(s, s->len - 1);
    if (s->len == 0)
        g_string_append(s, "theme");
    return g_string_free(s, FALSE);
}

void lc_app_save_theme(LcApp *app)
{
    if (!app || !app->window || !app->theme)
        return;
    GtkWidget *dlg = gtk_dialog_new_with_buttons("Salvar tema atual",
        GTK_WINDOW(app->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        "_Cancelar", GTK_RESPONSE_CANCEL, "_Salvar", GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    gtk_container_set_border_width(GTK_CONTAINER(content), 14);
    GtkWidget *label = gtk_label_new("Theme name:");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_box_pack_start(GTK_BOX(content), label, FALSE, FALSE, 0);
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(entry), app->theme->name);
    gtk_entry_set_width_chars(GTK_ENTRY(entry), 32);
    gtk_box_pack_start(GTK_BOX(content), entry, FALSE, FALSE, 6);
    GtkWidget *hint = gtk_label_new(
        "Salvo como JSON em ~/.config/lightcode/themes/\n"
        "Compartilhe o arquivo com sua comunidade.");
    gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
    lc_gtk_add_css_class(hint, "lc-empty");
    gtk_box_pack_start(GTK_BOX(content), hint, FALSE, FALSE, 8);
    gtk_widget_show_all(content);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        const gchar *name = gtk_entry_get_text(GTK_ENTRY(entry));
        if (!name || !*name) {
            lc_app_status(app, "O tema precisa de um nome");
        } else {
            gchar *id = theme_slug(name);
            gchar *dir = lc_config_themes_dir();
            g_mkdir_with_parents(dir, 0700);
            gchar *path = g_build_filename(dir, id, ".json", NULL);
            LcTheme copy = *app->theme;
            copy.id = id;
            copy.name = (gchar *)name;
            GError *err = NULL;
            if (lc_theme_write_file(&copy, path, &err)) {
                lc_app_reload_themes(app);
                lc_app_set_theme(app, id);
                status_timed(app, "Tema salvo: %s", name);
            } else {
                lc_app_status(app, "Não foi possível salvar o tema: %s",
                              err ? err->message : "erro desconhecido");
                g_clear_error(&err);
            }
            g_free(path);
            g_free(dir);
            g_free(id);
        }
    }
    gtk_widget_destroy(dlg);
}

void lc_app_open_themes_folder(LcApp *app)
{
    if (!app || !app->window)
        return;
    gchar *dir = lc_config_themes_dir();
    g_mkdir_with_parents(dir, 0700);
    GError *err = NULL;
    gchar *uri = g_filename_to_uri(dir, NULL, &err);
    if (uri) {
        if (!gtk_show_uri_on_window(GTK_WINDOW(app->window), uri, GDK_CURRENT_TIME, &err)) {
            lc_app_status(app, "Não foi possível abrir a pasta de temas: %s",
                          err ? err->message : "erro desconhecido");
            g_clear_error(&err);
        }
    }
    g_free(uri);
    g_free(dir);
    g_clear_error(&err);
}

static gint page_for_editor(LcApp *app, LcEditor *ed)
{
    if (!app || !ed || !app->notebook)
        return -1;
    GtkWidget *target = lc_editor_widget(ed);
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    for (gint i = 0; i < n; i++) {
        if (gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), i) == target)
            return i;
    }
    return -1;
}

void lc_app_update_tab(LcApp *app, LcEditor *ed)
{
    if (!app || !ed)
        return;
    gint page = page_for_editor(app, ed);
    if (page < 0)
        return;
    GtkWidget *child = gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), page);
    GtkWidget *title = g_object_get_data(G_OBJECT(child), "lc-tab-title");
    GtkWidget *dot = g_object_get_data(G_OBJECT(child), "lc-tab-dot");
    if (title) {
        gtk_label_set_text(GTK_LABEL(title), lc_editor_display_name(ed));
        gchar *tip = ed && lc_editor_path(ed) ? g_strdup(lc_editor_path(ed))
                                              : g_strdup("Arquivo sem título");
        gtk_widget_set_tooltip_text(title, tip);
        g_free(tip);
    }
    if (dot)
        gtk_label_set_text(GTK_LABEL(dot), lc_editor_is_modified(ed) ? "●" : "");
}

void lc_app_update_title(LcApp *app)
{
    if (!app || !app->window)
        return;
    LcEditor *ed = lc_app_current_editor(app);
    const gchar *file = ed ? lc_editor_display_name(ed) : "LightCode";
    gchar *folder = app->project_root ? g_path_get_basename(app->project_root) : g_strdup("Nenhuma pasta");
    if (app->title_file)
        gtk_label_set_text(GTK_LABEL(app->title_file), file);
    if (app->title_folder)
        gtk_label_set_text(GTK_LABEL(app->title_folder), folder);
    gchar *win_title = app->project_root
        ? g_strdup_printf("%s — %s — LightCode", file, folder)
        : g_strdup_printf("%s — LightCode", file);
    gtk_window_set_title(GTK_WINDOW(app->window), win_title);
    g_free(win_title);
    g_free(folder);
}

void lc_app_update_status(LcApp *app)
{
    if (!app)
        return;
    LcEditor *ed = lc_app_current_editor(app);
    if (app->status_mode) {
        if (ed && lc_editor_vim_active(ed))
            gtk_label_set_text(GTK_LABEL(app->status_mode),
                               lc_editor_vim_insert(ed) ? "INSERIR" : "NORMAL");
        else
            gtk_label_set_text(GTK_LABEL(app->status_mode), "EDITAR");
    }
    if (app->status_pos) {
        if (ed) {
            gint line = 1, col = 1;
            lc_editor_cursor_position(ed, &line, &col);
            gchar *p = g_strdup_printf("Lin %d, Col %d", line, col);
            gtk_label_set_text(GTK_LABEL(app->status_pos), p);
            g_free(p);
        } else {
            gtk_label_set_text(GTK_LABEL(app->status_pos), "Lin 1, Col 1");
        }
    }
    if (app->status_lang)
        gtk_label_set_text(GTK_LABEL(app->status_lang),
                           ed ? lc_editor_language_name(ed) : "Texto simples");
    if (app->status_save) {
        if (!ed)
            gtk_label_set_text(GTK_LABEL(app->status_save), "");
        else if (lc_editor_is_modified(ed))
            gtk_label_set_text(GTK_LABEL(app->status_save), "● Modificado");
        else
            gtk_label_set_text(GTK_LABEL(app->status_save), "✓ Salvo");
    }
    if (app->status_branch) {
        gchar *branch = lc_git_branch_for_path(app->project_root);
        gtk_label_set_text(GTK_LABEL(app->status_branch), branch ? branch : "");
        g_free(branch);
    }
    if (app->status_lsp) {
        const gchar *language = ed ? lc_editor_language(ed) : NULL;
        if (language && app->lsp && lc_lsp_is_active(app->lsp, language)) {
            gchar *text = g_strdup_printf("LSP: %s", language);
            gtk_label_set_text(GTK_LABEL(app->status_lsp), text);
            g_free(text);
        } else {
            gtk_label_set_text(GTK_LABEL(app->status_lsp), "LSP desligado");
        }
    }
    lc_app_update_title(app);
}

void lc_app_show_welcome(LcApp *app)
{
    if (app && app->stack)
        gtk_stack_set_visible_child_name(GTK_STACK(app->stack), "welcome");
}

void lc_app_hide_welcome(LcApp *app)
{
    if (app && app->stack)
        gtk_stack_set_visible_child_name(GTK_STACK(app->stack), "editors");
}

static void find_update_info(LcApp *app, gint count)
{
    if (!app || !app->find_info)
        return;
    const gchar *needle = app->find_entry
        ? gtk_entry_get_text(GTK_ENTRY(app->find_entry)) : NULL;
    if (!needle || !*needle) {
        gtk_label_set_text(GTK_LABEL(app->find_info), "");
        return;
    }
    if (count == 0) {
        gtk_label_set_text(GTK_LABEL(app->find_info), "Nenhum resultado");
        return;
    }
    gchar *text = g_strdup_printf("%d resultado%s", count, count == 1 ? "" : "es");
    gtk_label_set_text(GTK_LABEL(app->find_info), text);
    g_free(text);
}

void lc_app_find_show(LcApp *app, gboolean show)
{
    if (!app || !app->find_revealer || !app->find_entry)
        return;
    if (!show) {
        gtk_revealer_set_reveal_child(GTK_REVEALER(app->find_revealer), FALSE);
        LcEditor *ed = lc_app_current_editor(app);
        if (ed) {
            lc_editor_find_clear(ed);
            lc_editor_focus(ed);
        }
        return;
    }
    LcEditor *ed = lc_app_current_editor(app);
    if (!ed)
        return;
    GtkTextBuffer *buffer = lc_editor_buffer(ed);
    if (gtk_text_buffer_get_has_selection(buffer)) {
        GtkTextIter start, end;
        gtk_text_buffer_get_selection_bounds(buffer, &start, &end);
        gchar *text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
        if (text && *text && !strchr(text, '\n') && g_utf8_strlen(text, -1) < 200)
            gtk_entry_set_text(GTK_ENTRY(app->find_entry), text);
        g_free(text);
    }
    gtk_revealer_set_reveal_child(GTK_REVEALER(app->find_revealer), TRUE);
    lc_app_find_update(app);
    gtk_widget_grab_focus(app->find_entry);
    gtk_editable_select_region(GTK_EDITABLE(app->find_entry), 0, -1);
}

void lc_app_find_update(LcApp *app)
{
    if (!app || !app->find_entry)
        return;
    LcEditor *ed = lc_app_current_editor(app);
    const gchar *needle = gtk_entry_get_text(GTK_ENTRY(app->find_entry));
    if (!ed) {
        find_update_info(app, 0);
        return;
    }
    if (!needle || !*needle) {
        lc_editor_find_clear(ed);
        find_update_info(app, 0);
        return;
    }
    gint count = lc_editor_find(ed, needle, TRUE, TRUE);
    find_update_info(app, count);
}

void lc_app_find_next(LcApp *app, gboolean forward)
{
    if (!app || !app->find_entry)
        return;
    const gchar *needle = gtk_entry_get_text(GTK_ENTRY(app->find_entry));
    if (!needle || !*needle) {
        lc_app_find_show(app, TRUE);
        return;
    }
    LcEditor *ed = lc_app_current_editor(app);
    if (!ed)
        return;
    if (app->find_revealer)
        gtk_revealer_set_reveal_child(GTK_REVEALER(app->find_revealer), TRUE);
    gint count = lc_editor_find(ed, needle, forward, FALSE);
    find_update_info(app, count);
}

void lc_app_toggle_sidebar(LcApp *app)
{
    if (!app || !app->sidebar_revealer)
        return;
    gboolean visible = gtk_revealer_get_reveal_child(GTK_REVEALER(app->sidebar_revealer));
    gtk_revealer_set_reveal_child(GTK_REVEALER(app->sidebar_revealer), !visible);
    app->config->show_sidebar = !visible;
}

static void update_problems_status(LcApp *app)
{
    if (!app || !app->status_problems)
        return;
    gint count = app->problems_store
        ? gtk_tree_model_iter_n_children(GTK_TREE_MODEL(app->problems_store), NULL) : 0;
    if (count > 0) {
        gchar *text = g_strdup_printf("⚠ %d problem%s", count, count == 1 ? "" : "s");
        gtk_label_set_text(GTK_LABEL(app->status_problems), text);
        g_free(text);
    } else {
        gtk_label_set_text(GTK_LABEL(app->status_problems), "");
    }
}

void lc_app_problems_clear_all(LcApp *app)
{
    if (!app || !app->problems_store)
        return;
    gtk_list_store_clear(app->problems_store);
    update_problems_status(app);
}

void lc_app_problems_clear_file(LcApp *app, const gchar *path)
{
    if (!app || !app->problems_store || !path)
        return;
    GtkTreeIter iter;
    if (!gtk_tree_model_get_iter_first(GTK_TREE_MODEL(app->problems_store), &iter))
        return;
    while (TRUE) {
        gchar *stored = NULL;
        gtk_tree_model_get(GTK_TREE_MODEL(app->problems_store), &iter, LC_PROB_PATH, &stored, -1);
        gboolean match = g_strcmp0(stored, path) == 0;
        g_free(stored);
        if (match) {
            if (!gtk_list_store_remove(app->problems_store, &iter))
                break;
            continue;
        }
        if (!gtk_tree_model_iter_next(GTK_TREE_MODEL(app->problems_store), &iter))
            break;
    }
    update_problems_status(app);
}

void lc_app_problems_add(LcApp *app, const gchar *path, JsonArray *diagnostics)
{
    if (!app || !app->problems_store || !path || !diagnostics)
        return;
    lc_app_problems_clear_file(app, path);
    guint n = json_array_get_length(diagnostics);
    for (guint i = 0; i < n; i++) {
        JsonNode *node = json_array_get_element(diagnostics, i);
        if (!JSON_NODE_HOLDS_OBJECT(node))
            continue;
        JsonObject *d = json_node_get_object(node);
        gint severity = json_object_get_int_member_with_default(d, "severity", 1);
        const gchar *sev = severity == 1 ? "Erro"
            : severity == 2 ? "Aviso" : severity == 3 ? "Informação" : "Dica";
        const gchar *message = json_object_get_string_member_with_default(
            d, "message", "Diagnóstico");
        gint line = 1;
        if (json_object_has_member(d, "range")) {
            JsonNode *rn = json_object_get_member(d, "range");
            if (JSON_NODE_HOLDS_OBJECT(rn)) {
                JsonObject *range = json_node_get_object(rn);
                JsonNode *sn = json_object_has_member(range, "start")
                    ? json_object_get_member(range, "start") : NULL;
                if (sn && JSON_NODE_HOLDS_OBJECT(sn))
                    line = json_object_get_int_member_with_default(
                        json_node_get_object(sn), "line", 0) + 1;
            }
        }
        GtkTreeIter iter;
        gtk_list_store_insert_with_values(app->problems_store, &iter, -1,
            LC_PROB_SEVERITY, sev,
            LC_PROB_MESSAGE, message,
            LC_PROB_FILE, path,
            LC_PROB_LINE, line,
            LC_PROB_PATH, path,
            -1);
    }
    update_problems_status(app);
}

void lc_app_show_problems(LcApp *app)
{
    if (app && app->problems_page)
        lc_app_panel_show(app, app->problems_page);
}

void lc_app_lsp_completion(LcApp *app)
{
    LcEditor *ed = lc_app_current_editor(app);
    if (ed && app->lsp)
        lc_lsp_completion(app->lsp, ed);
}

void lc_app_lsp_hover(LcApp *app)
{
    LcEditor *ed = lc_app_current_editor(app);
    if (ed && app->lsp)
        lc_lsp_hover(app->lsp, ed);
}

void lc_app_lsp_definition(LcApp *app)
{
    LcEditor *ed = lc_app_current_editor(app);
    if (ed && app->lsp)
        lc_lsp_definition(app->lsp, ed);
}

void lc_app_lsp_restart(LcApp *app)
{
    if (app && app->lsp)
        lc_lsp_restart(app->lsp);
}

void lc_app_show_panel(LcApp *app, gboolean show)
{
    if (!app || !app->panel_revealer)
        return;
    gtk_revealer_set_reveal_child(GTK_REVEALER(app->panel_revealer), show);
    app->config->show_terminal = show;
    if (show && app->main_paned) {
        gint total = gtk_widget_get_allocated_height(app->main_paned);
        gint height = CLAMP(app->config->panel_height, 80, 600);
        if (total > height + 120)
            gtk_paned_set_position(GTK_PANED(app->main_paned), total - height);
    }
}

void lc_app_toggle_panel(LcApp *app)
{
    if (!app || !app->panel_revealer)
        return;
    gboolean visible = gtk_revealer_get_reveal_child(GTK_REVEALER(app->panel_revealer));
    if (!visible && app->panel_notebook &&
        gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->panel_notebook)) == 0) {
        lc_app_open_terminal(app);
        return;
    }
    lc_app_show_panel(app, !visible);
}

void lc_app_panel_add(LcApp *app, GtkWidget *child, const gchar *title, gboolean closable)
{
    if (!app || !app->panel_notebook || !child)
        return;
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->panel_notebook));
    for (gint i = 0; i < n; i++) {
        if (gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->panel_notebook), i) == child) {
            gtk_notebook_set_current_page(GTK_NOTEBOOK(app->panel_notebook), i);
            lc_app_show_panel(app, TRUE);
            return;
        }
    }
    GtkWidget *label = gtk_label_new(title && *title ? title : "Painel");
    gint index = gtk_notebook_append_page(GTK_NOTEBOOK(app->panel_notebook), child, label);
    gtk_notebook_set_tab_reorderable(GTK_NOTEBOOK(app->panel_notebook), child, TRUE);
    gtk_widget_show_all(child);
    gtk_widget_show(label);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(app->panel_notebook), index);
    lc_app_show_panel(app, TRUE);
}

void lc_app_panel_show(LcApp *app, GtkWidget *child)
{
    if (!app || !app->panel_notebook || !child)
        return;
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->panel_notebook));
    for (gint i = 0; i < n; i++) {
        if (gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->panel_notebook), i) == child) {
            gtk_notebook_set_current_page(GTK_NOTEBOOK(app->panel_notebook), i);
            lc_app_show_panel(app, TRUE);
            return;
        }
    }
}

static gboolean spawn_terminal_idle(gpointer data)
{
    LcApp *app = data;
    app->terminal_idle = 0;
    if (app->terminal && !app->closing)
        lc_terminal_spawn(app->terminal, app);
    return G_SOURCE_REMOVE;
}

void lc_app_open_terminal(LcApp *app)
{
    if (!app || !app->panel_notebook)
        return;
    if (!app->terminal) {
        GtkWidget *page = lc_terminal_new(app);
        app->terminal_page = page;
        lc_app_panel_add(app, page, "Terminal", TRUE);
        app->terminal_idle = g_idle_add(spawn_terminal_idle, app);
    } else {
        lc_app_panel_show(app, app->terminal_page);
    }
    lc_app_show_panel(app, TRUE);
    lc_terminal_focus(app->terminal);
}

void lc_app_run_current(LcApp *app)
{
    lc_runner_run(app);
}

void lc_app_stop_run(LcApp *app)
{
    lc_runner_stop(app);
}

void lc_app_open_folder_dialog(LcApp *app)
{
    if (!app || !app->window)
        return;
    GtkWidget *dlg = gtk_file_chooser_dialog_new(
        "Abrir pasta", GTK_WINDOW(app->window), GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
        "_Cancelar", GTK_RESPONSE_CANCEL, "_Abrir", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_show_hidden(GTK_FILE_CHOOSER(dlg), FALSE);
    if (app->project_root)
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dlg), app->project_root);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        gchar *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        if (path) {
            lc_app_open_folder(app, path);
            g_free(path);
        }
    }
    gtk_widget_destroy(dlg);
}

void lc_app_open_folder(LcApp *app, const gchar *path)
{
    if (!app || !path || !*path)
        return;
    gchar *abs = g_canonicalize_filename(path, NULL);
    if (!g_file_test(abs, G_FILE_TEST_IS_DIR)) {
        lc_app_status(app, "Não é uma pasta: %s", abs);
        g_free(abs);
        return;
    }
    g_free(app->project_root);
    app->project_root = abs;
    g_free(app->config->last_folder);
    app->config->last_folder = g_strdup(abs);
    lc_app_update_title(app);
    lc_app_update_status(app);
    lc_app_refresh_filetree(app);
    status_timed(app, "Pasta aberta: %s", abs);
    if (app->plugins)
        lc_plugins_emit(app->plugins, "folder_open", abs);
}

void lc_app_refresh_filetree(LcApp *app)
{
    if (!app)
        return;
    if (app->filetree)
        lc_filetree_set_root(app->filetree, app->project_root);
    if (app->palette_files) {
        g_ptr_array_free(app->palette_files, TRUE);
        app->palette_files = NULL;
    }
}

static gboolean save_editor_as(LcApp *app, LcEditor *ed)
{
    if (!ed)
        return FALSE;
    GtkWidget *dlg = gtk_file_chooser_dialog_new(
        "Salvar arquivo como", GTK_WINDOW(app->window), GTK_FILE_CHOOSER_ACTION_SAVE,
        "_Cancelar", GTK_RESPONSE_CANCEL, "_Salvar", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dlg), TRUE);
    if (lc_editor_path(ed)) {
        gchar *dir = g_path_get_dirname(lc_editor_path(ed));
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dlg), dir);
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg),
                                          lc_editor_display_name(ed));
        g_free(dir);
    } else if (app->project_root) {
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dlg), app->project_root);
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg), "untitled.txt");
    }
    gboolean ok = FALSE;
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        gchar *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        if (path) {
            GError *err = NULL;
            if (lc_editor_save(ed, path, &err)) {
                status_timed(app, "Salvo %s", lc_editor_display_name(ed));
                ok = TRUE;
            } else {
                lc_app_status(app, "Falha ao salvar: %s", err ? err->message : "erro desconhecido");
                g_clear_error(&err);
            }
            g_free(path);
        }
    }
    gtk_widget_destroy(dlg);
    return ok;
}

static gboolean save_editor(LcApp *app, LcEditor *ed)
{
    if (!ed)
        return FALSE;
    if (!lc_editor_path(ed))
        return save_editor_as(app, ed);
    GError *err = NULL;
    if (!lc_editor_save(ed, NULL, &err)) {
        lc_app_status(app, "Falha ao salvar: %s", err ? err->message : "erro desconhecido");
        g_clear_error(&err);
        return FALSE;
    }
    return TRUE;
}

static gboolean confirm_close(LcApp *app, LcEditor *ed)
{
    if (!lc_editor_is_modified(ed))
        return TRUE;
    GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(app->window),
        GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        GTK_MESSAGE_WARNING, GTK_BUTTONS_NONE,
        "Salvar alterações em “%s” antes de fechar?", lc_editor_display_name(ed));
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dlg),
        "Suas alterações serão perdidas se você não salvar.");
    gtk_dialog_add_button(GTK_DIALOG(dlg), "_Cancelar", GTK_RESPONSE_CANCEL);
    gtk_dialog_add_button(GTK_DIALOG(dlg), "_Descartar", GTK_RESPONSE_REJECT);
    gtk_dialog_add_button(GTK_DIALOG(dlg), "_Salvar", GTK_RESPONSE_ACCEPT);
    gint response = gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
    if (response == GTK_RESPONSE_ACCEPT)
        return save_editor(app, ed);
    return response == GTK_RESPONSE_REJECT;
}

static void on_tab_close_clicked(GtkButton *b, gpointer data)
{
    LcApp *app = g_object_get_data(G_OBJECT(b), "lc-app");
    GtkWidget *page = g_object_get_data(G_OBJECT(b), "lc-page");
    LcEditor *ed = page ? g_object_get_data(G_OBJECT(page), "lc-editor") : NULL;
    if (app && ed)
        lc_app_close_editor(app, ed);
}

static void add_editor_tab(LcApp *app, LcEditor *ed)
{
    GtkWidget *page = lc_editor_widget(ed);
    g_object_set_data_full(G_OBJECT(page), "lc-editor", ed,
                           (GDestroyNotify)lc_editor_free);

    GtkWidget *tab = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *title = gtk_label_new(lc_editor_display_name(ed));
    lc_gtk_add_css_class(title, "lc-tab-title");
    gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_max_width_chars(GTK_LABEL(title), 22);
    GtkWidget *dot = gtk_label_new("");
    lc_gtk_add_css_class(dot, "lc-tab-modified");
    GtkWidget *close = gtk_button_new_with_label("×");
    gtk_button_set_relief(GTK_BUTTON(close), GTK_RELIEF_NONE);
    lc_gtk_add_css_class(close, "lc-tab-close");
    gtk_widget_set_tooltip_text(close, "Close tab (Ctrl+W)");
    g_object_set_data(G_OBJECT(close), "lc-page", page);
    g_object_set_data(G_OBJECT(close), "lc-app", app);
    g_signal_connect(close, "clicked", G_CALLBACK(on_tab_close_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(tab), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tab), dot, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tab), close, FALSE, FALSE, 0);
    gtk_widget_show_all(tab);

    gint idx = gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), page, tab);
    gtk_notebook_set_tab_reorderable(GTK_NOTEBOOK(app->notebook), page, TRUE);
    g_object_set_data(G_OBJECT(page), "lc-tab-title", title);
    g_object_set_data(G_OBJECT(page), "lc-tab-dot", dot);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), idx);
    gtk_widget_show_all(page);
    lc_app_hide_welcome(app);
    lc_app_update_tab(app, ed);
    lc_app_update_status(app);
    lc_editor_focus(ed);
}

void lc_app_open_file(LcApp *app, const gchar *path, gint line)
{
    if (!app || !path || !*path)
        return;
    gchar *abs = g_canonicalize_filename(path, NULL);
    if (g_file_test(abs, G_FILE_TEST_IS_DIR)) {
        lc_app_open_folder(app, abs);
        g_free(abs);
        return;
    }
    LcEditor *existing = lc_app_find_editor(app, abs);
    if (existing) {
        gint page = page_for_editor(app, existing);
        if (page >= 0)
            gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), page);
        if (line > 0)
            lc_editor_goto_line(existing, (guint)line, 1);
        lc_editor_focus(existing);
        if (app->plugins)
            lc_plugins_emit(app->plugins, "file_open", abs);
        if (app->lsp)
            lc_lsp_document_opened(app->lsp, existing);
        g_free(abs);
        return;
    }
    LcEditor *ed = lc_editor_new(app, abs);
    if (!ed) {
        g_free(abs);
        return;
    }
    add_editor_tab(app, ed);
    if (line > 0)
        lc_editor_goto_line(ed, (guint)line, 1);
    lc_config_add_recent(app->config, abs);
    lc_app_status(app, "Aberto %s", lc_editor_display_name(ed));
    if (app->plugins)
        lc_plugins_emit(app->plugins, "file_open", abs);
    if (app->lsp)
        lc_lsp_document_opened(app->lsp, ed);
    g_free(abs);
}

void lc_app_new_file(LcApp *app)
{
    if (!app)
        return;
    LcEditor *ed = lc_editor_new(app, NULL);
    if (!ed)
        return;
    add_editor_tab(app, ed);
    lc_app_status(app, "Novo arquivo sem título");
}

void lc_app_save_current(LcApp *app)
{
    LcEditor *ed = lc_app_current_editor(app);
    if (ed)
        save_editor(app, ed);
}

void lc_app_save_current_as(LcApp *app)
{
    LcEditor *ed = lc_app_current_editor(app);
    if (ed)
        save_editor_as(app, ed);
}

void lc_app_close_editor(LcApp *app, LcEditor *ed)
{
    if (!app || !ed)
        return;
    if (!confirm_close(app, ed))
        return;
    if (app->lsp)
        lc_lsp_document_closed(app->lsp, ed);
    gint page = page_for_editor(app, ed);
    if (page < 0)
        return;
    gtk_notebook_remove_page(GTK_NOTEBOOK(app->notebook), page);
    if (gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook)) == 0)
        lc_app_show_welcome(app);
    lc_app_update_status(app);
}

void lc_app_close_current(LcApp *app)
{
    LcEditor *ed = lc_app_current_editor(app);
    if (ed)
        lc_app_close_editor(app, ed);
}

void lc_app_on_editor_changed(LcApp *app, LcEditor *ed)
{
    lc_app_update_tab(app, ed);
    lc_app_update_status(app);
    if (app->lsp)
        lc_lsp_document_changed(app->lsp, ed);
}

void lc_app_on_editor_saved(LcApp *app, LcEditor *ed)
{
    lc_app_update_tab(app, ed);
    lc_app_update_status(app);
    status_timed(app, "Salvo %s", lc_editor_display_name(ed));
    if (app->plugins && lc_editor_path(ed))
        lc_plugins_emit(app->plugins, "file_save", lc_editor_path(ed));
    if (app->lsp)
        lc_lsp_document_saved(app->lsp, ed);
}

void lc_app_on_editor_cursor(LcApp *app, LcEditor *ed)
{
    if (lc_app_current_editor(app) == ed)
        lc_app_update_status(app);
}

void lc_app_on_editor_focus(LcApp *app, LcEditor *ed)
{
    if (lc_app_current_editor(app) == ed)
        lc_app_update_status(app);
}

static void on_switch_page(GtkNotebook *notebook, GtkWidget *page, guint page_num,
                           gpointer data)
{
    LcApp *app = data;
    LcEditor *ed = g_object_get_data(G_OBJECT(page), "lc-editor");
    if (ed)
        lc_app_hide_welcome(app);
    lc_app_update_status(app);
}

static void about_activated(LcApp *app, gpointer data)
{
    GtkWidget *dlg = gtk_about_dialog_new();
    gtk_about_dialog_set_program_name(GTK_ABOUT_DIALOG(dlg), "LightCode");
    gtk_about_dialog_set_version(GTK_ABOUT_DIALOG(dlg), LC_VERSION);
    gtk_about_dialog_set_comments(GTK_ABOUT_DIALOG(dlg),
        "Um ambiente de desenvolvimento leve e hackável.\n"
        "C · GTK3 · VTE · LSP · Lua plugins");
    gtk_about_dialog_set_website(GTK_ABOUT_DIALOG(dlg),
        "https://github.com/alexdavifogaca/Lightcodingtwo");
    gtk_about_dialog_set_license_type(GTK_ABOUT_DIALOG(dlg), GTK_LICENSE_MIT_X11);
    gtk_about_dialog_set_logo_icon_name(GTK_ABOUT_DIALOG(dlg), "utilities-terminal");
    gtk_window_set_transient_for(GTK_WINDOW(dlg), GTK_WINDOW(app->window));
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

static void quit_activated(LcApp *app, gpointer data)
{
    if (app->window)
        gtk_window_close(GTK_WINDOW(app->window));
}

static void open_folder_activated(LcApp *app, gpointer data)
{
    lc_app_open_folder_dialog(app);
}

static void toggle_sidebar_activated(LcApp *app, gpointer data)
{
    lc_app_toggle_sidebar(app);
}

static void palette_activated(LcApp *app, gpointer data)
{
    lc_app_palette_show(app, 0);
}

static void quick_open_activated(LcApp *app, gpointer data)
{
    lc_app_quick_open(app);
}

static void find_activated(LcApp *app, gpointer data)
{
    lc_app_find_show(app, TRUE);
}

static void find_next_activated(LcApp *app, gpointer data)
{
    lc_app_find_next(app, TRUE);
}

static void find_prev_activated(LcApp *app, gpointer data)
{
    lc_app_find_next(app, FALSE);
}

static void settings_activated(LcApp *app, gpointer data)
{
    lc_settings_show(app);
}

static void refresh_filetree_activated(LcApp *app, gpointer data)
{
    lc_app_refresh_filetree(app);
}

static void run_activated(LcApp *app, gpointer data)
{
    lc_app_run_current(app);
}

static void stop_run_activated(LcApp *app, gpointer data)
{
    lc_app_stop_run(app);
}

static void terminal_activated(LcApp *app, gpointer data)
{
    lc_app_open_terminal(app);
}

static void toggle_panel_activated(LcApp *app, gpointer data)
{
    lc_app_toggle_panel(app);
}

static void theme_activated(LcApp *app, gpointer data)
{
    lc_app_palette_show(app, 2);
}

static void reload_themes_activated(LcApp *app, gpointer data)
{
    lc_app_reload_themes(app);
}

static void save_theme_activated(LcApp *app, gpointer data)
{
    lc_app_save_theme(app);
}

static void open_themes_folder_activated(LcApp *app, gpointer data)
{
    lc_app_open_themes_folder(app);
}

static void plugins_activated(LcApp *app, gpointer data)
{
    lc_plugins_dialog(app);
}

static void update_activated(LcApp *app, gpointer data)
{
    lc_update_show(app);
}

static void lsp_completion_activated(LcApp *app, gpointer data)
{
    lc_app_lsp_completion(app);
}

static void lsp_hover_activated(LcApp *app, gpointer data)
{
    lc_app_lsp_hover(app);
}

static void lsp_definition_activated(LcApp *app, gpointer data)
{
    lc_app_lsp_definition(app);
}

static void lsp_restart_activated(LcApp *app, gpointer data)
{
    lc_app_lsp_restart(app);
}

static void problems_activated(LcApp *app, gpointer data)
{
    lc_app_show_problems(app);
}

static void new_file_activated(LcApp *app, gpointer data)
{
    lc_app_new_file(app);
}

static void open_file_activated(LcApp *app, gpointer data)
{
    if (!app->window)
        return;
    GtkWidget *dlg = gtk_file_chooser_dialog_new(
        "Abrir arquivo", GTK_WINDOW(app->window), GTK_FILE_CHOOSER_ACTION_OPEN,
        "_Cancelar", GTK_RESPONSE_CANCEL, "_Abrir", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(dlg), TRUE);
    if (app->project_root)
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dlg), app->project_root);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        GSList *files = gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(dlg));
        for (GSList *l = files; l; l = l->next)
            lc_app_open_file(app, l->data, 0);
        g_slist_free_full(files, g_free);
    }
    gtk_widget_destroy(dlg);
}

static void save_activated(LcApp *app, gpointer data) { lc_app_save_current(app); }
static void save_as_activated(LcApp *app, gpointer data) { lc_app_save_current_as(app); }
static void close_tab_activated(LcApp *app, gpointer data) { lc_app_close_current(app); }

static void next_tab_activated(LcApp *app, gpointer data)
{
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    if (n < 2)
        return;
    gint cur = gtk_notebook_get_current_page(GTK_NOTEBOOK(app->notebook));
    gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), (cur + 1) % n);
}

static void prev_tab_activated(LcApp *app, gpointer data)
{
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    if (n < 2)
        return;
    gint cur = gtk_notebook_get_current_page(GTK_NOTEBOOK(app->notebook));
    gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), (cur - 1 + n) % n);
}

static void toggle_comment_activated(LcApp *app, gpointer data)
{
    LcEditor *ed = lc_app_current_editor(app);
    if (ed)
        lc_editor_toggle_comment(ed);
}

static void goto_line_activated(LcApp *app, gpointer data)
{
    LcEditor *ed = lc_app_current_editor(app);
    if (!ed)
        return;
    GtkWidget *dlg = gtk_dialog_new_with_buttons("Ir para linha", GTK_WINDOW(app->window),
        GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        "_Cancelar", GTK_RESPONSE_CANCEL, "_Ir", GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Número da linha");
    gtk_container_set_border_width(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), 12);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), entry, FALSE, FALSE, 0);
    gtk_widget_show(entry);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        gint line = atoi(gtk_entry_get_text(GTK_ENTRY(entry)));
        if (line > 0)
            lc_editor_goto_line(ed, (guint)line, 1);
    }
    gtk_widget_destroy(dlg);
}

static void register_commands(LcApp *app)
{
    lc_app_add_command(app, "new_file", "Novo arquivo", "<Ctrl>n", new_file_activated, NULL);
    lc_app_add_command(app, "open_file", "Abrir arquivo…", "<Ctrl>o", open_file_activated, NULL);
    lc_app_add_command(app, "open_folder", "Abrir pasta…", "<Ctrl><Shift>o",
                       open_folder_activated, NULL);
    lc_app_add_command(app, "save", "Salvar", "<Ctrl>s", save_activated, NULL);
    lc_app_add_command(app, "save_as", "Salvar como…", "<Ctrl><Shift>s", save_as_activated, NULL);
    lc_app_add_command(app, "close_tab", "Fechar aba", "<Ctrl>w", close_tab_activated, NULL);
    lc_app_add_command(app, "next_tab", "Próxima aba", "<Ctrl>Tab", next_tab_activated, NULL);
    lc_app_add_command(app, "prev_tab", "Aba anterior", "<Ctrl><Shift>Tab",
                       prev_tab_activated, NULL);
    lc_app_add_command(app, "toggle_comment", "Alternar comentário", NULL,
                       toggle_comment_activated, NULL);
    lc_app_add_command(app, "goto_line", "Ir para linha…", "<Ctrl>g", goto_line_activated, NULL);
    lc_app_add_command(app, "toggle_sidebar", "Alternar barra lateral", "<Ctrl>b",
                       toggle_sidebar_activated, NULL);
    lc_app_add_command(app, "palette", "Paleta de comandos…", "<Ctrl><Shift>p",
                       palette_activated, NULL);
    lc_app_add_command(app, "quick_open", "Abrir arquivo rapidamente…", "<Ctrl>p",
                       quick_open_activated, NULL);
    lc_app_add_command(app, "find", "Buscar no arquivo…", "<Ctrl>f", find_activated, NULL);
    lc_app_add_command(app, "find_next", "Buscar próximo", "F3", find_next_activated, NULL);
    lc_app_add_command(app, "find_prev", "Buscar anterior", "<Shift>F3",
                       find_prev_activated, NULL);
    lc_app_add_command(app, "settings", "Configurações…", "<Ctrl>comma",
                       settings_activated, NULL);
    lc_app_add_command(app, "refresh_filetree", "Atualizar explorador", NULL,
                       refresh_filetree_activated, NULL);
    lc_app_add_command(app, "run", "Executar arquivo atual", "F5", run_activated, NULL);
    lc_app_add_command(app, "stop_run", "Parar execução", "<Shift>F5",
                       stop_run_activated, NULL);
    lc_app_add_command(app, "terminal", "Terminal", "<Ctrl>grave",
                       terminal_activated, NULL);
    lc_app_add_command(app, "toggle_panel", "Alternar painel", "<Ctrl>j",
                       toggle_panel_activated, NULL);
    lc_app_add_command(app, "theme", "Trocar tema…", "<Ctrl><Shift>t",
                       theme_activated, NULL);
    lc_app_add_command(app, "reload_themes", "Recarregar temas", NULL,
                       reload_themes_activated, NULL);
    lc_app_add_command(app, "save_theme", "Salvar tema atual…", NULL,
                       save_theme_activated, NULL);
    lc_app_add_command(app, "open_themes_folder", "Abrir pasta de temas", NULL,
                       open_themes_folder_activated, NULL);
    lc_app_add_command(app, "plugins", "Gerenciador de plugins…", "<Ctrl><Shift>l",
                       plugins_activated, NULL);
    lc_app_add_command(app, "lsp_completion", "Completar código", "<Ctrl>space",
                       lsp_completion_activated, NULL);
    lc_app_add_command(app, "lsp_hover", "Informações rápidas", "<Ctrl><Shift>h",
                       lsp_hover_activated, NULL);
    lc_app_add_command(app, "lsp_definition", "Ir para definição", "F12",
                       lsp_definition_activated, NULL);
    lc_app_add_command(app, "lsp_restart", "Reiniciar servidores LSP", NULL,
                       lsp_restart_activated, NULL);
    lc_app_add_command(app, "problems", "Problemas", "<Ctrl><Shift>m",
                       problems_activated, NULL);
    lc_app_add_command(app, "about", "Sobre o LightCode", NULL, about_activated, NULL);
    lc_app_add_command(app, "update", "Verificar atualizações…", "<Ctrl><Alt>u",
                       update_activated, NULL);
    lc_app_add_command(app, "quit", "Sair do LightCode", "<Ctrl>q", quit_activated, NULL);
}

LcApp *lc_app_new(GtkApplication *gtk)
{
    LcApp *app = g_new0(LcApp, 1);
    app->gtk = gtk;
    app->config = lc_config_load();
    app->themes = lc_theme_load_all();
    app->theme = lc_theme_find(app->themes, app->config->theme);
    if (!app->theme && app->themes->len)
        app->theme = g_ptr_array_index(app->themes, 0);
    app->css = gtk_css_provider_new();
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(app->css),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    app->commands = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
                                          (GDestroyNotify)command_free);
    app->command_order = g_ptr_array_new();
    register_commands(app);
    app->plugins = lc_plugins_new(app);
    lc_plugins_load_all(app->plugins);
    app->lsp = lc_lsp_new(app);
    lc_app_apply_theme(app);
    return app;
}

static void on_window_destroy(GtkWidget *widget, gpointer data)
{
    LcApp *app = data;
    app->closing = 1;
    lc_app_save_state(app);
}

static gboolean auto_update_check_cb(gpointer data)
{
    LcApp *app = data;
    app->update_check_timeout = 0;
    if (!app->update)
        lc_update_check_background(app);
    return G_SOURCE_REMOVE;
}

void lc_app_build_ui(LcApp *app)
{
    app->window = lc_window_build(app);
    g_signal_connect(app->notebook, "switch-page", G_CALLBACK(on_switch_page), app);
    g_signal_connect(app->window, "destroy", G_CALLBACK(on_window_destroy), app);
    if (app->config->show_terminal)
        lc_app_open_terminal(app);
    if (app->config->auto_update_check)
        app->update_check_timeout = g_timeout_add_seconds(
            4, auto_update_check_cb, app);
}

void lc_app_save_session(LcApp *app)
{
    if (!app)
        return;
    g_ptr_array_set_size(app->config->session_files, 0);
    gint active = gtk_notebook_get_current_page(GTK_NOTEBOOK(app->notebook));
    gint active_index = -1;
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    for (gint i = 0; i < n; i++) {
        GtkWidget *child = gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), i);
        LcEditor *ed = g_object_get_data(G_OBJECT(child), "lc-editor");
        const gchar *path = ed ? lc_editor_path(ed) : NULL;
        if (path && *path) {
            if (i == active)
                active_index = (gint)app->config->session_files->len;
            g_ptr_array_add(app->config->session_files, g_strdup(path));
        }
    }
    app->config->session_active = active_index >= 0 ? active_index : 0;
}

void lc_app_restore_session(LcApp *app)
{
    if (!app || app->session_restore)
        return;
    app->session_restore = 1;
    if (app->config->last_folder && g_file_test(app->config->last_folder, G_FILE_TEST_IS_DIR))
        lc_app_open_folder(app, app->config->last_folder);
    for (guint i = 0; i < app->config->session_files->len; i++) {
        const gchar *path = g_ptr_array_index(app->config->session_files, i);
        if (g_file_test(path, G_FILE_TEST_IS_REGULAR))
            lc_app_open_file(app, path, 0);
    }
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    if (n > 0) {
        gint active = app->config->session_active;
        if (active < 0 || active >= n)
            active = 0;
        gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), active);
    } else {
        lc_app_show_welcome(app);
    }
}

void lc_app_save_state(LcApp *app)
{
    if (!app)
        return;
    lc_app_save_session(app);
    lc_config_save(app->config);
}

void lc_app_free(LcApp *app)
{
    if (!app)
        return;
    if (app->status_timeout)
        g_source_remove(app->status_timeout);
    if (app->update_check_timeout)
        g_source_remove(app->update_check_timeout);
    if (app->terminal_idle)
        g_source_remove(app->terminal_idle);
    if (app->runner_proc)
        g_subprocess_force_exit(app->runner_proc);
    g_free(app->project_root);
    if (app->lsp)
        lc_lsp_free(app->lsp);
    if (app->plugins)
        lc_plugins_free(app->plugins);
    if (app->commands)
        g_hash_table_destroy(app->commands);
    if (app->command_order)
        g_ptr_array_free(app->command_order, TRUE);
    if (app->palette_files)
        g_ptr_array_free(app->palette_files, TRUE);
    if (app->themes)
        g_ptr_array_free(app->themes, TRUE);
    if (app->css)
        g_object_unref(app->css);
    lc_config_free(app->config);
    g_free(app);
}
