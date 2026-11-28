/* LightCode - JSON configuration */
#ifndef LC_CONFIG_H
#define LC_CONFIG_H

#include "common.h"

struct _LcConfig {
    gchar *theme;
    gchar *font_family;
    gint font_size;
    gboolean word_wrap;
    gboolean line_numbers;
    gboolean highlight_current_line;
    gboolean autosave;
    guint autosave_delay;
    guint tab_width;
    gboolean auto_indent;
    gboolean auto_close;
    gboolean vim_mode;
    gint sidebar_width;
    gint panel_height;
    gboolean show_sidebar;
    gboolean show_terminal;
    gboolean lsp_enabled;
    gchar *shell;
    gchar *last_folder;
    gchar *update_url;         /* repositório usado pelo auto-atualizador */
    gboolean auto_update_check;
    GPtrArray *recent_files;   /* gchar* */
    GPtrArray *session_files;  /* gchar* */
    gint session_active;
    GHashTable *runners;       /* ext -> command */
    GHashTable *lsp_servers;   /* language -> command */
    GHashTable *plugins;       /* plugin id -> GINT_TO_POINTER(enabled) */
};

LcConfig *lc_config_load(void);
void lc_config_save(LcConfig *cfg);
void lc_config_free(LcConfig *cfg);

gchar *lc_config_dir(void);
gchar *lc_config_path(void);
gchar *lc_config_plugins_dir(void);
gchar *lc_config_themes_dir(void);

const gchar *lc_config_runner(LcConfig *cfg, const gchar *ext);
const gchar *lc_config_lsp(LcConfig *cfg, const gchar *language);
void lc_config_set_runner(LcConfig *cfg, const gchar *ext, const gchar *command);
void lc_config_set_plugin_enabled(LcConfig *cfg, const gchar *id, gboolean enabled);
gboolean lc_config_plugin_enabled(LcConfig *cfg, const gchar *id);
void lc_config_add_recent(LcConfig *cfg, const gchar *path);

#endif
