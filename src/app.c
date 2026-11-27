#include "app.h"
#include "utils.h"

#include <stdarg.h>
#include <string.h>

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

gboolean lc_app_has_command(LcApp *app, const gchar *id)
{
    return app && id && g_hash_table_contains(app->commands, id);
}

void lc_app_status(LcApp *app, const gchar *fmt, ...)
{
    if (!app)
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
        gtk_label_set_text(GTK_LABEL(app->status_msg), "Ready");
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
    lc_app_status(app, "Theme: %s", t->name);
}

void lc_app_update_title(LcApp *app)
{
    if (!app || !app->window)
        return;
    const gchar *file = "LightCode";
    gchar *folder = app->project_root ? g_path_get_basename(app->project_root) : g_strdup("No folder");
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
    if (app->status_pos)
        gtk_label_set_text(GTK_LABEL(app->status_pos), "Ln 1, Col 1");
    if (app->status_lang)
        gtk_label_set_text(GTK_LABEL(app->status_lang), "Plain Text");
    if (app->status_save)
        gtk_label_set_text(GTK_LABEL(app->status_save), "");
    if (app->status_lsp)
        gtk_label_set_text(GTK_LABEL(app->status_lsp), "LSP off");
    if (app->status_branch) {
        gchar *branch = lc_git_branch_for_path(app->project_root);
        gtk_label_set_text(GTK_LABEL(app->status_branch), branch ? branch : "");
        g_free(branch);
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

void lc_app_toggle_sidebar(LcApp *app)
{
    if (!app || !app->sidebar_revealer)
        return;
    gboolean visible = gtk_revealer_get_reveal_child(GTK_REVEALER(app->sidebar_revealer));
    gtk_revealer_set_reveal_child(GTK_REVEALER(app->sidebar_revealer), !visible);
    app->config->show_sidebar = !visible;
}

void lc_app_open_folder_dialog(LcApp *app)
{
    if (!app || !app->window)
        return;
    GtkWidget *dlg = gtk_file_chooser_dialog_new(
        "Open Folder", GTK_WINDOW(app->window), GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Open", GTK_RESPONSE_ACCEPT, NULL);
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
        lc_app_status(app, "Not a folder: %s", abs);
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
    status_timed(app, "Folder opened: %s", abs);
}

void lc_app_refresh_filetree(LcApp *app)
{
    if (!app)
        return;
    if (app->sidebar_placeholder) {
        if (app->project_root) {
            gchar *rel = lc_home_relative(app->project_root);
            gchar *text = g_strdup_printf("Project\n%s", rel);
            gtk_label_set_text(GTK_LABEL(app->sidebar_placeholder), text);
            g_free(text);
            g_free(rel);
        } else {
            gtk_label_set_text(GTK_LABEL(app->sidebar_placeholder),
                               "Open a folder to browse files.");
        }
    }
}

static void about_activated(LcApp *app, gpointer data)
{
    GtkWidget *dlg = gtk_about_dialog_new();
    gtk_about_dialog_set_program_name(GTK_ABOUT_DIALOG(dlg), "LightCode");
    gtk_about_dialog_set_version(GTK_ABOUT_DIALOG(dlg), LC_VERSION);
    gtk_about_dialog_set_comments(GTK_ABOUT_DIALOG(dlg),
        "A lightweight, hackable development environment.\n"
        "C · GTK3 · VTE · LSP · Lua plugins");
    gtk_about_dialog_set_website(GTK_ABOUT_DIALOG(dlg), "https://github.com/lightcode");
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

static void register_commands(LcApp *app)
{
    lc_app_add_command(app, "open_folder", "Open Folder…", "<Ctrl><Shift>o",
                       open_folder_activated, NULL);
    lc_app_add_command(app, "toggle_sidebar", "Toggle Sidebar", "<Ctrl>b",
                       toggle_sidebar_activated, NULL);
    lc_app_add_command(app, "about", "About LightCode", NULL, about_activated, NULL);
    lc_app_add_command(app, "quit", "Quit LightCode", "<Ctrl>q", quit_activated, NULL);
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
    lc_app_apply_theme(app);
    return app;
}

static void on_window_destroy(GtkWidget *widget, gpointer data)
{
    LcApp *app = data;
    lc_app_save_state(app);
}

void lc_app_build_ui(LcApp *app)
{
    app->window = lc_window_build(app);
    g_signal_connect(app->window, "destroy", G_CALLBACK(on_window_destroy), app);
}

void lc_app_save_session(LcApp *app)
{
    (void)app;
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
    g_free(app->project_root);
    if (app->commands)
        g_hash_table_destroy(app->commands);
    if (app->command_order)
        g_ptr_array_free(app->command_order, TRUE);
    if (app->themes)
        g_ptr_array_free(app->themes, TRUE);
    if (app->css)
        g_object_unref(app->css);
    lc_config_free(app->config);
    g_free(app);
}
