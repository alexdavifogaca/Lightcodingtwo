#include "plugin.h"
#include "app.h"
#include "editor.h"
#include "utils.h"

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#include <string.h>

typedef struct _LcPlugin LcPlugin;

typedef struct {
    LcPlugin *plugin;
    gchar *id;
    gint ref;
} LcPluginCommand;

typedef struct {
    LcPlugin *plugin;
    gchar *event;
    gint ref;
} LcPluginHook;

struct _LcPlugin {
    LcPluginManager *mgr;
    gchar *id;
    gchar *name;
    gchar *version;
    gchar *author;
    gchar *description;
    gchar *main;
    gchar *dir;
    gboolean enabled;
    lua_State *L;
    GPtrArray *commands;
    GPtrArray *hooks;
};

struct _LcPluginManager {
    LcApp *app;
    GPtrArray *plugins;
};

static char lua_context_key;

static void lua_command_dispatch(LcApp *app, gpointer data);

static LcPlugin *lua_plugin(lua_State *L)
{
    lua_pushlightuserdata(L, &lua_context_key);
    lua_rawget(L, LUA_REGISTRYINDEX);
    LcPlugin *p = lua_touserdata(L, -1);
    lua_pop(L, 1);
    return p;
}

static void report_lua_error(LcPlugin *p, lua_State *L)
{
    const gchar *msg = lua_tostring(L, -1);
    lc_app_status(p->mgr->app, "Plugin %s: %s", p->id, msg ? msg : "erro desconhecido");
    lua_pop(L, 1);
}

/* ---- Lua API ---- */

static int l_version(lua_State *L)
{
    lua_pushstring(L, LC_VERSION);
    return 1;
}

static int l_status(lua_State *L)
{
    LcPlugin *p = lua_plugin(L);
    const gchar *msg = luaL_checkstring(L, 1);
    lc_app_status(p->mgr->app, "%s", msg);
    return 0;
}

static int l_register_command(lua_State *L)
{
    LcPlugin *p = lua_plugin(L);
    const gchar *id = luaL_checkstring(L, 1);
    const gchar *title = luaL_checkstring(L, 2);
    const gchar *accel = lua_isstring(L, 4) ? lua_tostring(L, 4) : NULL;
    luaL_checktype(L, 3, LUA_TFUNCTION);
    LcApp *app = p->mgr->app;
    if (lc_app_has_command(app, id))
        return luaL_error(L, "command already exists: %s", id);
    lua_pushvalue(L, 3);
    gint ref = luaL_ref(L, LUA_REGISTRYINDEX);
    LcPluginCommand *cmd = g_new0(LcPluginCommand, 1);
    cmd->plugin = p;
    cmd->id = g_strdup(id);
    cmd->ref = ref;
    g_ptr_array_add(p->commands, cmd);
    lc_app_add_command(app, id, title, accel, lua_command_dispatch, cmd);
    return 0;
}

static void lua_command_dispatch(LcApp *app, gpointer data)
{
    LcPluginCommand *cmd = data;
    LcPlugin *p = cmd->plugin;
    if (!p || !p->enabled || !p->L)
        return;
    lua_State *L = p->L;
    lua_rawgeti(L, LUA_REGISTRYINDEX, cmd->ref);
    if (lua_pcall(L, 0, 0, 0) != 0)
        report_lua_error(p, L);
}

static int l_on(lua_State *L)
{
    LcPlugin *p = lua_plugin(L);
    const gchar *event = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_pushvalue(L, 2);
    gint ref = luaL_ref(L, LUA_REGISTRYINDEX);
    LcPluginHook *hook = g_new0(LcPluginHook, 1);
    hook->plugin = p;
    hook->event = g_strdup(event);
    hook->ref = ref;
    g_ptr_array_add(p->hooks, hook);
    return 0;
}

static int l_active_file(lua_State *L)
{
    LcPlugin *p = lua_plugin(L);
    LcEditor *ed = lc_app_current_editor(p->mgr->app);
    const gchar *path = ed ? lc_editor_path(ed) : NULL;
    if (path)
        lua_pushstring(L, path);
    else
        lua_pushnil(L);
    return 1;
}

static int l_open_file(lua_State *L)
{
    LcPlugin *p = lua_plugin(L);
    const gchar *path = luaL_checkstring(L, 1);
    lc_app_open_file(p->mgr->app, path, 0);
    return 0;
}

static int l_selected_text(lua_State *L)
{
    LcPlugin *p = lua_plugin(L);
    LcEditor *ed = lc_app_current_editor(p->mgr->app);
    if (!ed) {
        lua_pushliteral(L, "");
        return 1;
    }
    GtkTextBuffer *buf = lc_editor_buffer(ed);
    GtkTextIter a, z;
    if (!gtk_text_buffer_get_selection_bounds(buf, &a, &z)) {
        lua_pushliteral(L, "");
        return 1;
    }
    gchar *text = gtk_text_buffer_get_text(buf, &a, &z, FALSE);
    lua_pushstring(L, text ? text : "");
    g_free(text);
    return 1;
}

static int l_insert(lua_State *L)
{
    LcPlugin *p = lua_plugin(L);
    const gchar *text = luaL_checkstring(L, 1);
    LcEditor *ed = lc_app_current_editor(p->mgr->app);
    if (ed)
        lc_editor_insert(ed, text);
    return 0;
}

static int l_config(lua_State *L)
{
    LcPlugin *p = lua_plugin(L);
    const gchar *key = luaL_checkstring(L, 1);
    LcConfig *cfg = p->mgr->app->config;
    if (g_strcmp0(key, "theme") == 0)
        lua_pushstring(L, cfg->theme ? cfg->theme : "");
    else if (g_strcmp0(key, "font") == 0)
        lua_pushstring(L, cfg->font_family ? cfg->font_family : "");
    else if (g_strcmp0(key, "font_size") == 0)
        lua_pushinteger(L, cfg->font_size);
    else if (g_strcmp0(key, "tab_width") == 0)
        lua_pushinteger(L, cfg->tab_width);
    else if (g_strcmp0(key, "autosave") == 0)
        lua_pushboolean(L, cfg->autosave);
    else if (g_strcmp0(key, "word_wrap") == 0)
        lua_pushboolean(L, cfg->word_wrap);
    else if (g_strcmp0(key, "shell") == 0)
        lua_pushstring(L, cfg->shell ? cfg->shell : "");
    else if (g_strcmp0(key, "project_root") == 0) {
        if (p->mgr->app->project_root)
            lua_pushstring(L, p->mgr->app->project_root);
        else
            lua_pushnil(L);
    } else
        lua_pushnil(L);
    return 1;
}

static const luaL_Reg plugin_api[] = {
    { "version", l_version },
    { "status", l_status },
    { "log", l_status },
    { "register_command", l_register_command },
    { "on", l_on },
    { "active_file", l_active_file },
    { "open_file", l_open_file },
    { "selected_text", l_selected_text },
    { "insert", l_insert },
    { "config", l_config },
    { NULL, NULL }
};

/* ---- plugin lifecycle ---- */

static void plugin_free(LcPlugin *p)
{
    if (!p)
        return;
    for (guint i = 0; i < p->commands->len; i++) {
        LcPluginCommand *cmd = g_ptr_array_index(p->commands, i);
        if (p->mgr && p->mgr->app)
            lc_app_remove_command(p->mgr->app, cmd->id);
        g_free(cmd->id);
        g_free(cmd);
    }
    g_ptr_array_free(p->commands, TRUE);
    for (guint i = 0; i < p->hooks->len; i++) {
        LcPluginHook *hook = g_ptr_array_index(p->hooks, i);
        g_free(hook->event);
        g_free(hook);
    }
    g_ptr_array_free(p->hooks, TRUE);
    if (p->L)
        lua_close(p->L);
    g_free(p->id);
    g_free(p->name);
    g_free(p->version);
    g_free(p->author);
    g_free(p->description);
    g_free(p->main);
    g_free(p->dir);
    g_free(p);
}

static void plugin_load_lua(LcPlugin *p)
{
    if (!p || !p->enabled || p->L)
        return;
    lua_State *L = luaL_newstate();
    if (!L)
        return;
    luaL_openlibs(L);
    p->L = L;
    lua_pushlightuserdata(L, &lua_context_key);
    lua_pushlightuserdata(L, p);
    lua_rawset(L, LUA_REGISTRYINDEX);
    luaL_newlib(L, plugin_api);
    lua_setglobal(L, "lightcode");

    gchar *path = g_build_filename(p->dir, p->main && *p->main ? p->main : "init.lua", NULL);
    if (luaL_dofile(L, path) != 0) {
        report_lua_error(p, L);
        /* Drop the state and its commands so a fixed plugin can load again. */
        for (guint i = 0; i < p->commands->len; i++) {
            LcPluginCommand *cmd = g_ptr_array_index(p->commands, i);
            lc_app_remove_command(p->mgr->app, cmd->id);
            g_free(cmd->id);
            g_free(cmd);
        }
        for (guint i = 0; i < p->hooks->len; i++) {
            LcPluginHook *hook = g_ptr_array_index(p->hooks, i);
            g_free(hook->event);
            g_free(hook);
        }
        g_ptr_array_set_size(p->commands, 0);
        g_ptr_array_set_size(p->hooks, 0);
        lua_close(L);
        p->L = NULL;
    }
    g_free(path);
}

static const gchar *manifest_string(JsonObject *o, const gchar *key, const gchar *fallback)
{
    if (!o || !json_object_has_member(o, key))
        return fallback;
    JsonNode *n = json_object_get_member(o, key);
    if (json_node_get_value_type(n) != G_TYPE_STRING)
        return fallback;
    const gchar *s = json_node_get_string(n);
    return s && *s ? s : fallback;
}

static LcPlugin *plugin_from_dir(LcPluginManager *mgr, const gchar *dir, const gchar *name)
{
    gchar *manifest = g_build_filename(dir, "plugin.json", NULL);
    if (!g_file_test(manifest, G_FILE_TEST_IS_REGULAR)) {
        g_free(manifest);
        return NULL;
    }
    JsonParser *parser = json_parser_new();
    GError *err = NULL;
    if (!json_parser_load_from_file(parser, manifest, &err)) {
        g_warning("LightCode: plugin %s: %s", name, err ? err->message : "invalid JSON");
        g_clear_error(&err);
        g_object_unref(parser);
        g_free(manifest);
        return NULL;
    }
    JsonNode *root = json_parser_get_root(parser);
    JsonObject *o = JSON_NODE_HOLDS_OBJECT(root) ? json_node_get_object(root) : NULL;
    if (!o) {
        g_object_unref(parser);
        g_free(manifest);
        return NULL;
    }
    LcPlugin *p = g_new0(LcPlugin, 1);
    p->mgr = mgr;
    p->dir = g_strdup(dir);
    p->id = g_strdup(manifest_string(o, "id", name));
    p->name = g_strdup(manifest_string(o, "name", p->id));
    p->version = g_strdup(manifest_string(o, "version", "0.1.0"));
    p->author = g_strdup(manifest_string(o, "author", ""));
    p->description = g_strdup(manifest_string(o, "description", ""));
    p->main = g_strdup(manifest_string(o, "main", "init.lua"));
    p->commands = g_ptr_array_new();
    p->hooks = g_ptr_array_new();

    LcConfig *cfg = mgr->app->config;
    if (g_hash_table_contains(cfg->plugins, p->id))
        p->enabled = lc_config_plugin_enabled(cfg, p->id);
    else if (json_object_has_member(o, "enabled")) {
        JsonNode *en = json_object_get_member(o, "enabled");
        p->enabled = JSON_NODE_HOLDS_VALUE(en)
            ? json_node_get_boolean(en) : TRUE;
    } else
        p->enabled = TRUE;

    g_object_unref(parser);
    g_free(manifest);
    return p;
}

LcPluginManager *lc_plugins_new(LcApp *app)
{
    LcPluginManager *mgr = g_new0(LcPluginManager, 1);
    mgr->app = app;
    mgr->plugins = g_ptr_array_new();
    gchar *dir = lc_config_plugins_dir();
    g_mkdir_with_parents(dir, 0700);
    g_free(dir);
    return mgr;
}

void lc_plugins_load_all(LcPluginManager *mgr)
{
    if (!mgr)
        return;
    for (guint i = 0; i < mgr->plugins->len; i++)
        plugin_free(g_ptr_array_index(mgr->plugins, i));
    g_ptr_array_set_size(mgr->plugins, 0);

    gchar *root = lc_config_plugins_dir();
    GDir *d = g_dir_open(root, 0, NULL);
    if (d) {
        const gchar *name;
        while ((name = g_dir_read_name(d))) {
            if (name[0] == '.')
                continue;
            gchar *dir = g_build_filename(root, name, NULL);
            if (g_file_test(dir, G_FILE_TEST_IS_DIR)) {
                LcPlugin *p = plugin_from_dir(mgr, dir, name);
                if (p) {
                    g_ptr_array_add(mgr->plugins, p);
                    plugin_load_lua(p);
                }
            }
            g_free(dir);
        }
        g_dir_close(d);
    }
    g_free(root);
}

void lc_plugins_emit(LcPluginManager *mgr, const gchar *event, const gchar *value)
{
    if (!mgr || !event)
        return;
    for (guint i = 0; i < mgr->plugins->len; i++) {
        LcPlugin *p = g_ptr_array_index(mgr->plugins, i);
        if (!p->enabled || !p->L)
            continue;
        for (guint j = 0; j < p->hooks->len; j++) {
            LcPluginHook *hook = g_ptr_array_index(p->hooks, j);
            if (g_strcmp0(hook->event, event) != 0 || hook->ref == LUA_NOREF)
                continue;
            lua_State *L = p->L;
            lua_rawgeti(L, LUA_REGISTRYINDEX, hook->ref);
            if (value)
                lua_pushstring(L, value);
            else
                lua_pushnil(L);
            if (lua_pcall(L, 1, 0, 0) != 0)
                report_lua_error(p, L);
        }
    }
}

void lc_plugins_free(LcPluginManager *mgr)
{
    if (!mgr)
        return;
    for (guint i = 0; i < mgr->plugins->len; i++)
        plugin_free(g_ptr_array_index(mgr->plugins, i));
    g_ptr_array_free(mgr->plugins, TRUE);
    g_free(mgr);
}

/* ---- manager dialog ---- */

enum {
    P_COL_ENABLED,
    P_COL_NAME,
    P_COL_ID,
    P_COL_VERSION,
    P_COL_DESCRIPTION,
    P_N_COLS
};

typedef struct {
    LcApp *app;
    GtkWidget *dialog;
    GtkListStore *store;
    GtkWidget *view;
} PluginDialog;

static LcPlugin *find_plugin(LcPluginManager *mgr, const gchar *id)
{
    if (!mgr || !id)
        return NULL;
    for (guint i = 0; i < mgr->plugins->len; i++) {
        LcPlugin *p = g_ptr_array_index(mgr->plugins, i);
        if (g_strcmp0(p->id, id) == 0)
            return p;
    }
    return NULL;
}

static void fill_store(PluginDialog *ctx)
{
    gtk_list_store_clear(ctx->store);
    for (guint i = 0; i < ctx->app->plugins->plugins->len; i++) {
        LcPlugin *p = g_ptr_array_index(ctx->app->plugins->plugins, i);
        GtkTreeIter iter;
        gtk_list_store_append(ctx->store, &iter);
        gtk_list_store_set(ctx->store, &iter,
                           P_COL_ENABLED, p->enabled,
                           P_COL_NAME, p->name,
                           P_COL_ID, p->id,
                           P_COL_VERSION, p->version,
                           P_COL_DESCRIPTION, p->description,
                           -1);
    }
}

static void on_enabled_toggled(GtkCellRendererToggle *renderer, gchar *path_str,
                               gpointer data)
{
    PluginDialog *ctx = data;
    GtkTreeIter iter;
    if (!gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(ctx->store), &iter, path_str))
        return;
    gchar *id = NULL;
    gtk_tree_model_get(GTK_TREE_MODEL(ctx->store), &iter, P_COL_ID, &id, -1);
    LcPlugin *p = find_plugin(ctx->app->plugins, id);
    g_free(id);
    if (!p)
        return;
    p->enabled = !p->enabled;
    lc_config_set_plugin_enabled(ctx->app->config, p->id, p->enabled);
    gtk_list_store_set(ctx->store, &iter, P_COL_ENABLED, p->enabled, -1);
    if (p->enabled)
        plugin_load_lua(p);
}

static void on_reload_clicked(GtkButton *button, gpointer data)
{
    PluginDialog *ctx = data;
    lc_plugins_load_all(ctx->app->plugins);
    fill_store(ctx);
    lc_app_status(ctx->app, "Plugins recarregados");
}

static void on_folder_clicked(GtkButton *button, gpointer data)
{
    LcApp *app = data;
    gchar *dir = lc_config_plugins_dir();
    g_mkdir_with_parents(dir, 0700);
    GError *err = NULL;
    gchar *uri = g_filename_to_uri(dir, NULL, &err);
    if (uri && !gtk_show_uri_on_window(GTK_WINDOW(app->window), uri,
                                       GDK_CURRENT_TIME, &err)) {
        lc_app_status(app, "Não foi possível abrir a pasta de plugins: %s",
                      err ? err->message : "erro desconhecido");
        g_clear_error(&err);
    }
    g_free(uri);
    g_free(dir);
    g_clear_error(&err);
}

static gchar *plugin_slug(const gchar *name)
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
        g_string_append(s, "plugin");
    return g_string_free(s, FALSE);
}

static void on_new_clicked(GtkButton *button, gpointer data)
{
    PluginDialog *ctx = data;
    GtkWidget *dlg = gtk_dialog_new_with_buttons("New Plugin",
        GTK_WINDOW(ctx->dialog), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        "_Cancelar", GTK_RESPONSE_CANCEL, "_Criar", GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    gtk_container_set_border_width(GTK_CONTAINER(content), 14);
    GtkWidget *label = gtk_label_new("Nome do plugin:");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_box_pack_start(GTK_BOX(content), label, FALSE, FALSE, 0);
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(entry), "My Plugin");
    gtk_box_pack_start(GTK_BOX(content), entry, FALSE, FALSE, 6);
    gtk_widget_show_all(content);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) != GTK_RESPONSE_ACCEPT) {
        gtk_widget_destroy(dlg);
        return;
    }
    const gchar *name = gtk_entry_get_text(GTK_ENTRY(entry));
    gtk_widget_destroy(dlg);
    if (!name || !*name)
        return;
    gchar *id = plugin_slug(name);
    gchar *root = lc_config_plugins_dir();
    gchar *dir = g_build_filename(root, id, NULL);
    g_mkdir_with_parents(dir, 0700);
    gchar *manifest = g_build_filename(dir, "plugin.json", NULL);
    gchar *script = g_build_filename(dir, "init.lua", NULL);
    gchar *command_id = g_strdup(id);
    for (gchar *c = command_id; *c; c++)
        if (*c == '-') *c = '_';

    GError *err = NULL;
    gchar *manifest_text = g_strdup_printf(
        "{\n"
        "  \"id\": \"%s\",\n"
        "  \"name\": \"%s\",\n"
        "  \"version\": \"0.1.0\",\n"
        "  \"author\": \"Você\",\n"
        "  \"description\": \"A LightCode Lua plugin.\",\n"
        "  \"main\": \"init.lua\",\n"
        "  \"enabled\": true\n"
        "}\n", id, name);
    gchar *script_text = g_strdup_printf(
        "-- %s\n"
        "lightcode.register_command(\"%s\", \"%s: Hello\", function()\n"
        "    lightcode.status(\"Hello from %s!\")\n"
        "end)\n\n"
        "lightcode.on(\"file_open\", function(path)\n"
        "    lightcode.status(\"Opened: \" .. path)\n"
        "end)\n", name, command_id, name, name);
    if (!g_file_set_contents(manifest, manifest_text, -1, &err) ||
        !g_file_set_contents(script, script_text, -1, &err)) {
        lc_app_status(ctx->app, "Não foi possível criar o plugin: %s",
                      err ? err->message : "erro desconhecido");
        g_clear_error(&err);
    } else {
        lc_config_set_plugin_enabled(ctx->app->config, id, TRUE);
        lc_plugins_load_all(ctx->app->plugins);
        fill_store(ctx);
        lc_app_status(ctx->app, "Plugin criado: %s", name);
    }
    g_free(manifest_text);
    g_free(script_text);
    g_free(command_id);
    g_free(manifest);
    g_free(script);
    g_free(dir);
    g_free(root);
    g_free(id);
}

static void build_plugin_list(PluginDialog *ctx)
{
    ctx->store = gtk_list_store_new(P_N_COLS, G_TYPE_BOOLEAN, G_TYPE_STRING,
                                    G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    GtkWidget *view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(ctx->store));
    ctx->view = view;
    GtkCellRenderer *toggle = gtk_cell_renderer_toggle_new();
    g_signal_connect(toggle, "toggled", G_CALLBACK(on_enabled_toggled), ctx);
    GtkTreeViewColumn *col = gtk_tree_view_column_new_with_attributes(
        "Ativo", toggle, "active", P_COL_ENABLED, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), col);
    const gchar *titles[] = { "Nome", "ID", "Versão", "Descrição" };
    for (gint i = 0; i < 4; i++) {
        GtkCellRenderer *text = gtk_cell_renderer_text_new();
        col = gtk_tree_view_column_new_with_attributes(titles[i], text,
                                                       "text", P_COL_NAME + i, NULL);
        gtk_tree_view_column_set_expand(col, i == 3);
        gtk_tree_view_append_column(GTK_TREE_VIEW(view), col);
    }
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scroll, 620, 300);
    gtk_container_add(GTK_CONTAINER(scroll), view);
    GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(ctx->dialog));
    gtk_box_pack_start(GTK_BOX(area), scroll, TRUE, TRUE, 6);
    fill_store(ctx);
}

void lc_plugins_dialog(LcApp *app)
{
    if (!app || !app->window)
        return;
    PluginDialog ctx = { 0 };
    ctx.app = app;
    GtkWidget *dlg = gtk_dialog_new_with_buttons("Gerenciador de plugins",
        GTK_WINDOW(app->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        "_Fechar", GTK_RESPONSE_CLOSE, NULL);
    ctx.dialog = dlg;
    gtk_window_set_default_size(GTK_WINDOW(dlg), 680, 440);
    GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(dlg));

    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *newb = gtk_button_new_with_label("Novo plugin…");
    GtkWidget *reload = gtk_button_new_with_label("Recarregar");
    GtkWidget *folder = gtk_button_new_with_label("Abrir pasta de plugins");
    g_signal_connect(newb, "clicked", G_CALLBACK(on_new_clicked), &ctx);
    g_signal_connect(reload, "clicked", G_CALLBACK(on_reload_clicked), &ctx);
    g_signal_connect(folder, "clicked", G_CALLBACK(on_folder_clicked), app);
    gtk_box_pack_start(GTK_BOX(buttons), newb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), reload, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), folder, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(area), buttons, FALSE, FALSE, 0);

    build_plugin_list(&ctx);
    gtk_widget_show_all(dlg);
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
    g_object_unref(ctx.store);
}
