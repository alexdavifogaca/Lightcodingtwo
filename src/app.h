/* LightCode - application core */
#ifndef LC_APP_H
#define LC_APP_H

#include "common.h"
#include "config.h"
#include "theme.h"

typedef void (*LcCommandFn)(LcApp *app, gpointer data);

enum {
    LC_PROB_SEVERITY,
    LC_PROB_MESSAGE,
    LC_PROB_FILE,
    LC_PROB_LINE,
    LC_PROB_PATH,
    LC_PROB_N_COLS
};

typedef struct {
    LcApp *app;
    gchar *id;
    gchar *title;
    gchar *accel;
    LcCommandFn fn;
    gpointer data;
} LcCommand;

struct _LcApp {
    GtkApplication *gtk;
    GtkWidget *window;

    LcConfig *config;
    GPtrArray *themes;
    LcTheme *theme;
    GtkCssProvider *css;

    GtkWidget *header;
    GtkWidget *quickbar;
    GtkWidget *title_file;
    GtkWidget *title_folder;

    GtkWidget *content_paned;
    GtkWidget *sidebar_revealer;
    GtkWidget *sidebar_box;
    GtkWidget *sidebar_content;
    GtkWidget *sidebar_placeholder;
    GtkWidget *filetree;

    GtkWidget *main_paned;
    GtkWidget *stack;
    GtkWidget *welcome;
    GtkWidget *notebook;
    GtkWidget *find_revealer;
    GtkWidget *find_entry;
    GtkWidget *find_info;

    GtkWidget *panel_revealer;
    GtkWidget *panel_notebook;
    GtkWidget *terminal;
    GtkWidget *terminal_page;
    GtkWidget *runner_view;
    GtkTextBuffer *runner_buffer;
    GtkWidget *output_page;
    GSubprocess *runner_proc;
    guint runner_generation;
    GtkWidget *problems_view;
    GtkWidget *problems_page;
    GtkListStore *problems_store;

    GtkWidget *statusbar;
    GtkWidget *status_mode;
    GtkWidget *status_pos;
    GtkWidget *status_lang;
    GtkWidget *status_lsp;
    GtkWidget *status_msg;
    GtkWidget *status_branch;
    GtkWidget *status_problems;
    GtkWidget *status_save;

    GtkWidget *palette_popover;
    GtkWidget *palette_entry;
    GtkWidget *palette_list;
    GtkWidget *palette_scroll;
    gint palette_mode;
    GPtrArray *palette_files;  /* gchar* relative paths for quick open */

    GHashTable *commands;      /* id -> LcCommand* */
    GPtrArray *command_order;  /* LcCommand* */

    LcPluginManager *plugins;
    LcLspManager *lsp;
    LcUpdate *update;

    gchar *project_root;
    guint status_timeout;
    guint update_check_timeout;
    guint terminal_idle;
    guint closing : 1;
    guint session_restore : 1;
};

LcApp *lc_app_new(GtkApplication *gtk);
void lc_app_build_ui(LcApp *app);
void lc_app_free(LcApp *app);
void lc_app_save_state(LcApp *app);

void lc_app_apply_theme(LcApp *app);
void lc_app_set_theme(LcApp *app, const gchar *id);
void lc_app_reload_themes(LcApp *app);
void lc_app_save_theme(LcApp *app);
void lc_app_open_themes_folder(LcApp *app);

void lc_app_add_command(LcApp *app, const gchar *id, const gchar *title,
                        const gchar *accel, LcCommandFn fn, gpointer data);
void lc_app_run_command(LcApp *app, const gchar *id);
void lc_app_remove_command(LcApp *app, const gchar *id);
gboolean lc_app_has_command(LcApp *app, const gchar *id);

void lc_app_status(LcApp *app, const gchar *fmt, ...) G_GNUC_PRINTF(2, 3);
void lc_app_update_title(LcApp *app);
void lc_app_update_status(LcApp *app);

void lc_app_open_folder(LcApp *app, const gchar *path);
void lc_app_open_folder_dialog(LcApp *app);
void lc_app_refresh_filetree(LcApp *app);

void lc_app_open_file(LcApp *app, const gchar *path, gint line);
void lc_app_new_file(LcApp *app);
void lc_app_save_current(LcApp *app);
void lc_app_save_current_as(LcApp *app);
void lc_app_close_current(LcApp *app);
void lc_app_close_editor(LcApp *app, LcEditor *ed);
LcEditor *lc_app_current_editor(LcApp *app);
LcEditor *lc_app_find_editor(LcApp *app, const gchar *path);
void lc_app_update_tab(LcApp *app, LcEditor *ed);
void lc_app_show_welcome(LcApp *app);
void lc_app_hide_welcome(LcApp *app);

void lc_app_toggle_sidebar(LcApp *app);
void lc_app_toggle_panel(LcApp *app);
void lc_app_show_panel(LcApp *app, gboolean show);
void lc_app_panel_add(LcApp *app, GtkWidget *child, const gchar *title, gboolean closable);
void lc_app_panel_show(LcApp *app, GtkWidget *child);

void lc_app_palette_show(LcApp *app, gint mode);
void lc_app_quick_open(LcApp *app);
void lc_app_find_show(LcApp *app, gboolean show);
void lc_app_find_update(LcApp *app);
void lc_app_find_next(LcApp *app, gboolean forward);

void lc_app_settings(LcApp *app);
void lc_app_plugins_dialog(LcApp *app);
void lc_app_open_terminal(LcApp *app);
void lc_app_run_current(LcApp *app);
void lc_app_stop_run(LcApp *app);

void lc_app_problems_clear_all(LcApp *app);
void lc_app_problems_clear_file(LcApp *app, const gchar *path);
void lc_app_problems_add(LcApp *app, const gchar *path, JsonArray *diagnostics);
void lc_app_show_problems(LcApp *app);
void lc_app_lsp_completion(LcApp *app);
void lc_app_lsp_hover(LcApp *app);
void lc_app_lsp_definition(LcApp *app);
void lc_app_lsp_restart(LcApp *app);

void lc_app_on_editor_changed(LcApp *app, LcEditor *ed);
void lc_app_on_editor_saved(LcApp *app, LcEditor *ed);
void lc_app_on_editor_cursor(LcApp *app, LcEditor *ed);
void lc_app_on_editor_focus(LcApp *app, LcEditor *ed);

void lc_app_save_session(LcApp *app);
void lc_app_restore_session(LcApp *app);

/* Implemented in window.c */
GtkWidget *lc_window_build(LcApp *app);

#endif
