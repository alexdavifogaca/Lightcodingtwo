#include "config.h"
#include "utils.h"

#include <string.h>

static const struct { const gchar *ext, *cmd; } default_runners[] = {
    { "py",   "python3 {file}" },
    { "js",   "node {file}" },
    { "mjs",  "node {file}" },
    { "cjs",  "node {file}" },
    { "sh",   "bash {file}" },
    { "bash", "bash {file}" },
    { "lua",  "lua {file}" },
    { "rb",   "ruby {file}" },
    { "php",  "php {file}" },
    { "pl",   "perl {file}" },
    { "go",   "go run {file}" },
    { "rs",   "rustc {file} -o /tmp/lightcode_run && /tmp/lightcode_run" },
    { "c",    "gcc -O0 -g {file} -o /tmp/lightcode_run -lm && /tmp/lightcode_run" },
    { "cpp",  "g++ -O0 -g {file} -o /tmp/lightcode_run -lm && /tmp/lightcode_run" },
    { "cc",   "g++ -O0 -g {file} -o /tmp/lightcode_run -lm && /tmp/lightcode_run" },
    { "java", "java {file}" },
    { NULL, NULL }
};

static const struct { const gchar *lang, *cmd; } default_lsp[] = {
    { "c",          "clangd" },
    { "cpp",        "clangd" },
    { "python",     "pylsp" },
    { "javascript", "typescript-language-server --stdio" },
    { "typescript", "typescript-language-server --stdio" },
    { "lua",        "lua-language-server" },
    { "rust",       "rust-analyzer" },
    { "go",         "gopls" },
    { NULL, NULL }
};

gchar *lc_config_dir(void)
{
    return g_build_filename(g_get_user_config_dir(), "lightcode", NULL);
}

gchar *lc_config_path(void)
{
    gchar *d = lc_config_dir();
    gchar *p = g_build_filename(d, "config.json", NULL);
    g_free(d);
    return p;
}

gchar *lc_config_plugins_dir(void)
{
    return g_build_filename(g_get_user_data_dir(), "lightcode", "plugins", NULL);
}

gchar *lc_config_themes_dir(void)
{
    gchar *d = lc_config_dir();
    gchar *p = g_build_filename(d, "themes", NULL);
    g_free(d);
    return p;
}

static const gchar *obj_string(JsonObject *o, const gchar *key, const gchar *def)
{
    if (!o || !json_object_has_member(o, key))
        return def;
    JsonNode *n = json_object_get_member(o, key);
    if (json_node_get_value_type(n) != G_TYPE_STRING)
        return def;
    return json_node_get_string(n);
}

static gboolean obj_bool(JsonObject *o, const gchar *key, gboolean def)
{
    if (!o || !json_object_has_member(o, key))
        return def;
    JsonNode *n = json_object_get_member(o, key);
    if (json_node_get_value_type(n) != G_TYPE_BOOLEAN)
        return def;
    return json_node_get_boolean(n);
}

static gint obj_int(JsonObject *o, const gchar *key, gint def)
{
    if (!o || !json_object_has_member(o, key))
        return def;
    JsonNode *n = json_object_get_member(o, key);
    if (json_node_get_value_type(n) != G_TYPE_INT64)
        return def;
    return (gint)json_node_get_int(n);
}

static JsonObject *obj_object(JsonObject *o, const gchar *key)
{
    if (!o || !json_object_has_member(o, key))
        return NULL;
    JsonNode *n = json_object_get_member(o, key);
    if (!JSON_NODE_HOLDS_OBJECT(n))
        return NULL;
    return json_node_get_object(n);
}

static void load_string_map(GHashTable *h, JsonObject *o)
{
    if (!o)
        return;
    GList *members = json_object_get_members(o);
    for (GList *l = members; l; l = l->next) {
        JsonNode *n = json_object_get_member(o, l->data);
        if (json_node_get_value_type(n) == G_TYPE_STRING)
            g_hash_table_replace(h, g_strdup(l->data), g_strdup(json_node_get_string(n)));
    }
    g_list_free(members);
}

static void load_string_array(GPtrArray *arr, JsonObject *root, const gchar *key)
{
    if (!root || !json_object_has_member(root, key))
        return;
    JsonNode *n = json_object_get_member(root, key);
    if (!JSON_NODE_HOLDS_ARRAY(n))
        return;
    JsonArray *a = json_node_get_array(n);
    guint len = json_array_get_length(a);
    for (guint i = 0; i < len; i++) {
        JsonNode *e = json_array_get_element(a, i);
        if (json_node_get_value_type(e) == G_TYPE_STRING)
            g_ptr_array_add(arr, g_strdup(json_node_get_string(e)));
    }
}

LcConfig *lc_config_load(void)
{
    LcConfig *cfg = g_new0(LcConfig, 1);
    cfg->theme = g_strdup("midnight");
    cfg->font_family = g_strdup("JetBrains Mono");
    cfg->font_size = 12;
    cfg->word_wrap = FALSE;
    cfg->line_numbers = TRUE;
    cfg->highlight_current_line = TRUE;
    cfg->autosave = TRUE;
    cfg->autosave_delay = 1200;
    cfg->tab_width = 4;
    cfg->auto_indent = TRUE;
    cfg->auto_close = TRUE;
    cfg->vim_mode = TRUE;
    cfg->sidebar_width = 250;
    cfg->panel_height = 220;
    cfg->show_sidebar = TRUE;
    cfg->show_terminal = FALSE;
    cfg->lsp_enabled = TRUE;
    const gchar *env_shell = g_getenv("SHELL");
    cfg->shell = g_strdup(env_shell && *env_shell ? env_shell : "/bin/bash");
    cfg->last_folder = g_strdup("");
    cfg->update_url = g_strdup("");
    cfg->auto_update_check = FALSE;
    cfg->recent_files = g_ptr_array_new_with_free_func(g_free);
    cfg->session_files = g_ptr_array_new_with_free_func(g_free);
    cfg->runners = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    cfg->lsp_servers = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    cfg->plugins = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);

    for (int i = 0; default_runners[i].ext; i++)
        g_hash_table_insert(cfg->runners, g_strdup(default_runners[i].ext),
                            g_strdup(default_runners[i].cmd));
    for (int i = 0; default_lsp[i].lang; i++)
        g_hash_table_insert(cfg->lsp_servers, g_strdup(default_lsp[i].lang),
                            g_strdup(default_lsp[i].cmd));

    gchar *path = lc_config_path();
    JsonParser *parser = json_parser_new();
    GError *err = NULL;
    if (!json_parser_load_from_file(parser, path, &err)) {
        if (!g_error_matches(err, G_FILE_ERROR, G_FILE_ERROR_NOENT))
            g_warning("LightCode: could not read %s: %s", path, err->message);
        g_clear_error(&err);
        g_object_unref(parser);
        g_free(path);
        return cfg;
    }
    g_free(path);

    JsonNode *root_node = json_parser_get_root(parser);
    JsonObject *root = JSON_NODE_HOLDS_OBJECT(root_node) ? json_node_get_object(root_node) : NULL;
    if (!root) {
        g_object_unref(parser);
        return cfg;
    }

    if (json_object_has_member(root, "theme"))
        g_free(cfg->theme), cfg->theme = g_strdup(obj_string(root, "theme", "midnight"));

    JsonObject *ed = obj_object(root, "editor");
    if (ed) {
        g_free(cfg->font_family);
        cfg->font_family = g_strdup(obj_string(ed, "font_family", "JetBrains Mono"));
        cfg->font_size = CLAMP(obj_int(ed, "font_size", 12), 6, 72);
        cfg->word_wrap = obj_bool(ed, "word_wrap", FALSE);
        cfg->line_numbers = obj_bool(ed, "line_numbers", TRUE);
        cfg->highlight_current_line = obj_bool(ed, "highlight_current_line", TRUE);
        cfg->autosave = obj_bool(ed, "autosave", TRUE);
        cfg->autosave_delay = CLAMP(obj_int(ed, "autosave_delay", 1200), 300, 60000);
        cfg->tab_width = CLAMP(obj_int(ed, "tab_width", 4), 1, 16);
        cfg->auto_indent = obj_bool(ed, "auto_indent", TRUE);
        cfg->auto_close = obj_bool(ed, "auto_close", TRUE);
        cfg->vim_mode = obj_bool(ed, "vim_mode", TRUE);
    }

    JsonObject *ui = obj_object(root, "ui");
    if (ui) {
        cfg->sidebar_width = CLAMP(obj_int(ui, "sidebar_width", 250), 120, 900);
        cfg->panel_height = CLAMP(obj_int(ui, "panel_height", 220), 80, 1200);
        cfg->show_sidebar = obj_bool(ui, "show_sidebar", TRUE);
        cfg->show_terminal = obj_bool(ui, "show_terminal", FALSE);
    }

    JsonObject *lsp = obj_object(root, "lsp");
    if (lsp) {
        cfg->lsp_enabled = obj_bool(lsp, "enabled", TRUE);
        load_string_map(cfg->lsp_servers, obj_object(lsp, "servers"));
    }

    load_string_map(cfg->runners, obj_object(root, "runners"));

    JsonObject *plugins = obj_object(root, "plugins");
    if (plugins) {
        GList *members = json_object_get_members(plugins);
        for (GList *l = members; l; l = l->next) {
            JsonNode *n = json_object_get_member(plugins, l->data);
            if (json_node_get_value_type(n) == G_TYPE_BOOLEAN)
                g_hash_table_replace(cfg->plugins, g_strdup(l->data),
                                     GINT_TO_POINTER(json_node_get_boolean(n) ? 1 : 0));
        }
        g_list_free(members);
    }

    const gchar *shell = obj_string(root, "shell", NULL);
    if (shell && *shell) {
        g_free(cfg->shell);
        cfg->shell = g_strdup(shell);
    }
    const gchar *folder = obj_string(root, "last_folder", NULL);
    if (folder) {
        g_free(cfg->last_folder);
        cfg->last_folder = g_strdup(folder);
    }
    const gchar *update_url = obj_string(root, "update_url", NULL);
    if (update_url) {
        g_free(cfg->update_url);
        cfg->update_url = g_strdup(update_url);
    }
    cfg->auto_update_check = obj_bool(root, "auto_update_check", FALSE);
    load_string_array(cfg->recent_files, root, "recent_files");

    JsonObject *session = obj_object(root, "session");
    if (session) {
        load_string_array(cfg->session_files, session, "files");
        cfg->session_active = obj_int(session, "active", 0);
    }

    g_object_unref(parser);
    return cfg;
}

static void add_string_map(JsonBuilder *b, const gchar *name, GHashTable *h)
{
    json_builder_set_member_name(b, name);
    json_builder_begin_object(b);
    GHashTableIter it;
    gpointer k, v;
    g_hash_table_iter_init(&it, h);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        json_builder_set_member_name(b, k);
        json_builder_add_string_value(b, v);
    }
    json_builder_end_object(b);
}

void lc_config_save(LcConfig *cfg)
{
    if (!cfg)
        return;
    gchar *dir = lc_config_dir();
    lc_mkdir_p(dir);
    g_free(dir);

    JsonBuilder *b = json_builder_new();
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "version");
    json_builder_add_int_value(b, 1);
    json_builder_set_member_name(b, "theme");
    json_builder_add_string_value(b, cfg->theme);

    json_builder_set_member_name(b, "editor");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "font_family");
    json_builder_add_string_value(b, cfg->font_family);
    json_builder_set_member_name(b, "font_size");
    json_builder_add_int_value(b, cfg->font_size);
    json_builder_set_member_name(b, "word_wrap");
    json_builder_add_boolean_value(b, cfg->word_wrap);
    json_builder_set_member_name(b, "line_numbers");
    json_builder_add_boolean_value(b, cfg->line_numbers);
    json_builder_set_member_name(b, "highlight_current_line");
    json_builder_add_boolean_value(b, cfg->highlight_current_line);
    json_builder_set_member_name(b, "autosave");
    json_builder_add_boolean_value(b, cfg->autosave);
    json_builder_set_member_name(b, "autosave_delay");
    json_builder_add_int_value(b, cfg->autosave_delay);
    json_builder_set_member_name(b, "tab_width");
    json_builder_add_int_value(b, cfg->tab_width);
    json_builder_set_member_name(b, "auto_indent");
    json_builder_add_boolean_value(b, cfg->auto_indent);
    json_builder_set_member_name(b, "auto_close");
    json_builder_add_boolean_value(b, cfg->auto_close);
    json_builder_set_member_name(b, "vim_mode");
    json_builder_add_boolean_value(b, cfg->vim_mode);
    json_builder_end_object(b);

    json_builder_set_member_name(b, "ui");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "sidebar_width");
    json_builder_add_int_value(b, cfg->sidebar_width);
    json_builder_set_member_name(b, "panel_height");
    json_builder_add_int_value(b, cfg->panel_height);
    json_builder_set_member_name(b, "show_sidebar");
    json_builder_add_boolean_value(b, cfg->show_sidebar);
    json_builder_set_member_name(b, "show_terminal");
    json_builder_add_boolean_value(b, cfg->show_terminal);
    json_builder_end_object(b);

    json_builder_set_member_name(b, "lsp");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "enabled");
    json_builder_add_boolean_value(b, cfg->lsp_enabled);
    add_string_map(b, "servers", cfg->lsp_servers);
    json_builder_end_object(b);

    add_string_map(b, "runners", cfg->runners);

    json_builder_set_member_name(b, "plugins");
    json_builder_begin_object(b);
    GHashTableIter it;
    gpointer k, v;
    g_hash_table_iter_init(&it, cfg->plugins);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        json_builder_set_member_name(b, k);
        json_builder_add_boolean_value(b, GPOINTER_TO_INT(v) != 0);
    }
    json_builder_end_object(b);

    json_builder_set_member_name(b, "shell");
    json_builder_add_string_value(b, cfg->shell);
    json_builder_set_member_name(b, "last_folder");
    json_builder_add_string_value(b, cfg->last_folder);
    json_builder_set_member_name(b, "update_url");
    json_builder_add_string_value(b, cfg->update_url ? cfg->update_url : "");
    json_builder_set_member_name(b, "auto_update_check");
    json_builder_add_boolean_value(b, cfg->auto_update_check);

    json_builder_set_member_name(b, "recent_files");
    json_builder_begin_array(b);
    for (guint i = 0; i < cfg->recent_files->len && i < 20; i++)
        json_builder_add_string_value(b, g_ptr_array_index(cfg->recent_files, i));
    json_builder_end_array(b);

    json_builder_set_member_name(b, "session");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "files");
    json_builder_begin_array(b);
    for (guint i = 0; i < cfg->session_files->len; i++)
        json_builder_add_string_value(b, g_ptr_array_index(cfg->session_files, i));
    json_builder_end_array(b);
    json_builder_set_member_name(b, "active");
    json_builder_add_int_value(b, cfg->session_active);
    json_builder_end_object(b);

    json_builder_end_object(b);

    JsonGenerator *gen = json_generator_new();
    JsonNode *node = json_builder_get_root(b);
    json_generator_set_root(gen, node);
    json_generator_set_pretty(gen, TRUE);
    gchar *data = json_generator_to_data(gen, NULL);
    gchar *path = lc_config_path();
    GError *err = NULL;
    if (!lc_file_write_atomic(path, data, -1, &err)) {
        g_warning("LightCode: could not save config: %s", err->message);
        g_clear_error(&err);
    }
    g_free(path);
    g_free(data);
    json_node_free(node);
    g_object_unref(gen);
    g_object_unref(b);
}

void lc_config_free(LcConfig *cfg)
{
    if (!cfg)
        return;
    g_free(cfg->theme);
    g_free(cfg->font_family);
    g_free(cfg->shell);
    g_free(cfg->last_folder);
    g_free(cfg->update_url);
    g_ptr_array_free(cfg->recent_files, TRUE);
    g_ptr_array_free(cfg->session_files, TRUE);
    g_hash_table_destroy(cfg->runners);
    g_hash_table_destroy(cfg->lsp_servers);
    g_hash_table_destroy(cfg->plugins);
    g_free(cfg);
}

const gchar *lc_config_runner(LcConfig *cfg, const gchar *ext)
{
    if (!cfg || !ext)
        return NULL;
    return g_hash_table_lookup(cfg->runners, ext);
}

const gchar *lc_config_lsp(LcConfig *cfg, const gchar *language)
{
    if (!cfg || !language)
        return NULL;
    return g_hash_table_lookup(cfg->lsp_servers, language);
}

void lc_config_set_runner(LcConfig *cfg, const gchar *ext, const gchar *command)
{
    if (!cfg || !ext)
        return;
    if (command && *command)
        g_hash_table_replace(cfg->runners, g_strdup(ext), g_strdup(command));
    else
        g_hash_table_remove(cfg->runners, ext);
}

void lc_config_set_plugin_enabled(LcConfig *cfg, const gchar *id, gboolean enabled)
{
    if (!cfg || !id)
        return;
    g_hash_table_replace(cfg->plugins, g_strdup(id), GINT_TO_POINTER(enabled ? 1 : 0));
}

gboolean lc_config_plugin_enabled(LcConfig *cfg, const gchar *id)
{
    if (!cfg || !id)
        return FALSE;
    return GPOINTER_TO_INT(g_hash_table_lookup(cfg->plugins, id)) != 0;
}

void lc_config_add_recent(LcConfig *cfg, const gchar *path)
{
    if (!cfg || !path || !*path)
        return;
    gchar *abs = g_canonicalize_filename(path, NULL);
    for (guint i = 0; i < cfg->recent_files->len; i++) {
        if (g_strcmp0(g_ptr_array_index(cfg->recent_files, i), abs) == 0) {
            g_ptr_array_remove_index(cfg->recent_files, i);
            break;
        }
    }
    g_ptr_array_insert(cfg->recent_files, 0, abs);
    while (cfg->recent_files->len > 20)
        g_ptr_array_remove_index(cfg->recent_files, cfg->recent_files->len - 1);
}
