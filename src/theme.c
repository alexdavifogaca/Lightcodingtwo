#include "theme.h"
#include "config.h"
#include "utils.h"

#include <string.h>

static const LcTheme builtin_midnight = {
    .id = "midnight", .name = "Meia-noite", .dark = TRUE,
    .bg = "#0d1017", .fg = "#c8d3e0", .muted = "#7b8798",
    .panel = "#131822", .border = "#1e2532",
    .accent = "#6cb6ff", .accent2 = "#a78bfa",
    .selection = "#1e3a5f", .cursor = "#6cb6ff",
    .line = "#151b26", .gutter = "#0d1017", .gutter_fg = "#485568",
    .comment = "#5b6a80", .keyword = "#c792ea", .string = "#9ece6a",
    .number = "#ff9e64", .function = "#7aa2f7", .type = "#2ac3de",
    .constant = "#ff9e64", .variable = "#c8d3e0", .operator = "#89ddff",
    .tag = "#f7768e", .error = "#f7768e", .warning = "#e0af68",
    .success = "#9ece6a", .info = "#7dcfff",
};

static const LcTheme builtin_nord = {
    .id = "nord", .name = "Nord", .dark = TRUE,
    .bg = "#2e3440", .fg = "#d8dee9", .muted = "#8f9aab",
    .panel = "#3b4252", .border = "#434c5e",
    .accent = "#88c0d0", .accent2 = "#b48ead",
    .selection = "#434c5e", .cursor = "#88c0d0",
    .line = "#343b48", .gutter = "#2e3440", .gutter_fg = "#616e88",
    .comment = "#616e88", .keyword = "#81a1c1", .string = "#a3be8c",
    .number = "#b48ead", .function = "#88c0d0", .type = "#8fbcbb",
    .constant = "#d08770", .variable = "#d8dee9", .operator = "#81a1c1",
    .tag = "#bf616a", .error = "#bf616a", .warning = "#ebcb8b",
    .success = "#a3be8c", .info = "#5e81ac",
};

static const LcTheme builtin_dawn = {
    .id = "dawn", .name = "Amanhecer", .dark = FALSE,
    .bg = "#fafafa", .fg = "#2b303b", .muted = "#6b7280",
    .panel = "#f0f0f2", .border = "#dcdce2",
    .accent = "#3b6ef5", .accent2 = "#7c3aed",
    .selection = "#cfe0ff", .cursor = "#3b6ef5",
    .line = "#f2f5fb", .gutter = "#fafafa", .gutter_fg = "#a0a4ae",
    .comment = "#8a919e", .keyword = "#8f3bbd", .string = "#2f8a3e",
    .number = "#b35c00", .function = "#2563eb", .type = "#0f7c8c",
    .constant = "#b35c00", .variable = "#2b303b", .operator = "#0f7c8c",
    .tag = "#c026d3", .error = "#d1242f", .warning = "#9a6700",
    .success = "#1a7f37", .info = "#0969da",
};

static const LcTheme builtin_ember = {
    .id = "ember", .name = "Brasa", .dark = TRUE,
    .bg = "#1a1512", .fg = "#e8ddd2", .muted = "#9c8b7c",
    .panel = "#221b17", .border = "#332820",
    .accent = "#f59e0b", .accent2 = "#fb7185",
    .selection = "#3d2a1c", .cursor = "#f59e0b",
    .line = "#201914", .gutter = "#1a1512", .gutter_fg = "#6f5f52",
    .comment = "#7a6a5c", .keyword = "#f0a868", .string = "#a3c98f",
    .number = "#f0b37e", .function = "#f7c873", .type = "#8ec9c0",
    .constant = "#f0b37e", .variable = "#e8ddd2", .operator = "#d8a27a",
    .tag = "#fb7185", .error = "#ef6b73", .warning = "#fbbf24",
    .success = "#a3c98f", .info = "#7dd3fc",
};

static const LcTheme builtin_ocean = {
    .id = "ocean", .name = "Oceano", .dark = TRUE,
    .bg = "#0b1220", .fg = "#cfe3f7", .muted = "#7b90ab",
    .panel = "#111a2b", .border = "#1c2b44",
    .accent = "#38bdf8", .accent2 = "#818cf8",
    .selection = "#1e3a5f", .cursor = "#38bdf8",
    .line = "#101a2b", .gutter = "#0b1220", .gutter_fg = "#4d6480",
    .comment = "#5c7291", .keyword = "#7dd3fc", .string = "#86efac",
    .number = "#fbbf24", .function = "#60a5fa", .type = "#5eead4",
    .constant = "#fbbf24", .variable = "#cfe3f7", .operator = "#93c5fd",
    .tag = "#f472b6", .error = "#fb7185", .warning = "#fbbf24",
    .success = "#4ade80", .info = "#38bdf8",
};

#define DUP_FIELD(f) out->f = g_strdup(src->f)

static LcTheme *theme_dup(const LcTheme *src)
{
    LcTheme *out = g_new0(LcTheme, 1);
    DUP_FIELD(id);
    DUP_FIELD(name);
    out->dark = src->dark;
    DUP_FIELD(bg);
    DUP_FIELD(fg);
    DUP_FIELD(muted);
    DUP_FIELD(panel);
    DUP_FIELD(border);
    DUP_FIELD(accent);
    DUP_FIELD(accent2);
    DUP_FIELD(selection);
    DUP_FIELD(cursor);
    DUP_FIELD(line);
    DUP_FIELD(gutter);
    DUP_FIELD(gutter_fg);
    DUP_FIELD(comment);
    DUP_FIELD(keyword);
    DUP_FIELD(string);
    DUP_FIELD(number);
    DUP_FIELD(function);
    DUP_FIELD(type);
    DUP_FIELD(constant);
    DUP_FIELD(variable);
    DUP_FIELD(operator);
    DUP_FIELD(tag);
    DUP_FIELD(error);
    DUP_FIELD(warning);
    DUP_FIELD(success);
    DUP_FIELD(info);
    return out;
}

void lc_theme_free(LcTheme *t)
{
    if (!t)
        return;
    g_free(t->id);
    g_free(t->name);
    g_free(t->bg);
    g_free(t->fg);
    g_free(t->muted);
    g_free(t->panel);
    g_free(t->border);
    g_free(t->accent);
    g_free(t->accent2);
    g_free(t->selection);
    g_free(t->cursor);
    g_free(t->line);
    g_free(t->gutter);
    g_free(t->gutter_fg);
    g_free(t->comment);
    g_free(t->keyword);
    g_free(t->string);
    g_free(t->number);
    g_free(t->function);
    g_free(t->type);
    g_free(t->constant);
    g_free(t->variable);
    g_free(t->operator);
    g_free(t->tag);
    g_free(t->error);
    g_free(t->warning);
    g_free(t->success);
    g_free(t->info);
    g_free(t);
}

static const gchar *tget(JsonObject *o, const gchar *key, const gchar *fallback)
{
    if (!o || !json_object_has_member(o, key))
        return fallback;
    JsonNode *n = json_object_get_member(o, key);
    if (json_node_get_value_type(n) != G_TYPE_STRING)
        return fallback;
    const gchar *s = json_node_get_string(n);
    return (s && *s) ? s : fallback;
}

LcTheme *lc_theme_load_file(const gchar *path, LcTheme *fallback)
{
    LcTheme *base = fallback ? fallback : (LcTheme *)&builtin_midnight;
    JsonParser *p = json_parser_new();
    GError *err = NULL;
    if (!json_parser_load_from_file(p, path, &err)) {
        g_warning("LightCode: theme %s: %s", path, err->message);
        g_clear_error(&err);
        g_object_unref(p);
        return NULL;
    }
    JsonNode *rn = json_parser_get_root(p);
    JsonObject *o = JSON_NODE_HOLDS_OBJECT(rn) ? json_node_get_object(rn) : NULL;
    if (!o) {
        g_object_unref(p);
        return NULL;
    }
    LcTheme *t = g_new0(LcTheme, 1);
    gchar *base_id = g_path_get_basename(path);
    gchar *dot = strrchr(base_id, '.');
    if (dot)
        *dot = '\0';
    t->id = g_strdup(tget(o, "id", base_id));
    t->name = g_strdup(tget(o, "name", t->id));
    t->dark = TRUE;
    if (json_object_has_member(o, "dark")) {
        JsonNode *n = json_object_get_member(o, "dark");
        if (json_node_get_value_type(n) == G_TYPE_BOOLEAN)
            t->dark = json_node_get_boolean(n);
    }
    t->bg = g_strdup(tget(o, "bg", base->bg));
    t->fg = g_strdup(tget(o, "fg", base->fg));
    t->muted = g_strdup(tget(o, "muted", base->muted));
    t->panel = g_strdup(tget(o, "panel", base->panel));
    t->border = g_strdup(tget(o, "border", base->border));
    t->accent = g_strdup(tget(o, "accent", base->accent));
    t->accent2 = g_strdup(tget(o, "accent2", base->accent2));
    t->selection = g_strdup(tget(o, "selection", base->selection));
    t->cursor = g_strdup(tget(o, "cursor", base->cursor));
    t->line = g_strdup(tget(o, "line", base->line));
    t->gutter = g_strdup(tget(o, "gutter", base->gutter));
    t->gutter_fg = g_strdup(tget(o, "gutter_fg", base->gutter_fg));
    t->comment = g_strdup(tget(o, "comment", base->comment));
    t->keyword = g_strdup(tget(o, "keyword", base->keyword));
    t->string = g_strdup(tget(o, "string", base->string));
    t->number = g_strdup(tget(o, "number", base->number));
    t->function = g_strdup(tget(o, "function", base->function));
    t->type = g_strdup(tget(o, "type", base->type));
    t->constant = g_strdup(tget(o, "constant", base->constant));
    t->variable = g_strdup(tget(o, "variable", base->variable));
    t->operator = g_strdup(tget(o, "operator", base->operator));
    t->tag = g_strdup(tget(o, "tag", base->tag));
    t->error = g_strdup(tget(o, "error", base->error));
    t->warning = g_strdup(tget(o, "warning", base->warning));
    t->success = g_strdup(tget(o, "success", base->success));
    t->info = g_strdup(tget(o, "info", base->info));
    g_free(base_id);
    g_object_unref(p);
    return t;
}

gboolean lc_theme_write_file(const LcTheme *t, const gchar *path, GError **error)
{
    if (!t || !path)
        return FALSE;
    JsonBuilder *b = json_builder_new();
    json_builder_begin_object(b);
#define THEME_MEMBER(key, field) do { \
        json_builder_set_member_name(b, key); \
        json_builder_add_string_value(b, t->field ? t->field : ""); \
    } while (0)
    THEME_MEMBER("id", id);
    THEME_MEMBER("name", name);
    json_builder_set_member_name(b, "dark");
    json_builder_add_boolean_value(b, t->dark);
    THEME_MEMBER("bg", bg);
    THEME_MEMBER("fg", fg);
    THEME_MEMBER("muted", muted);
    THEME_MEMBER("panel", panel);
    THEME_MEMBER("border", border);
    THEME_MEMBER("accent", accent);
    THEME_MEMBER("accent2", accent2);
    THEME_MEMBER("selection", selection);
    THEME_MEMBER("cursor", cursor);
    THEME_MEMBER("line", line);
    THEME_MEMBER("gutter", gutter);
    THEME_MEMBER("gutter_fg", gutter_fg);
    THEME_MEMBER("comment", comment);
    THEME_MEMBER("keyword", keyword);
    THEME_MEMBER("string", string);
    THEME_MEMBER("number", number);
    THEME_MEMBER("function", function);
    THEME_MEMBER("type", type);
    THEME_MEMBER("constant", constant);
    THEME_MEMBER("variable", variable);
    THEME_MEMBER("operator", operator);
    THEME_MEMBER("tag", tag);
    THEME_MEMBER("error", error);
    THEME_MEMBER("warning", warning);
    THEME_MEMBER("success", success);
    THEME_MEMBER("info", info);
#undef THEME_MEMBER
    json_builder_end_object(b);

    JsonNode *root = json_builder_get_root(b);
    JsonGenerator *gen = json_generator_new();
    json_generator_set_pretty(gen, TRUE);
    json_generator_set_root(gen, root);
    gboolean ok = json_generator_to_file(gen, path, error);
    g_object_unref(gen);
    json_node_free(root);
    g_object_unref(b);
    return ok;
}

GPtrArray *lc_theme_load_all(void)
{
    GPtrArray *arr = g_ptr_array_new_with_free_func((GDestroyNotify)lc_theme_free);
    g_ptr_array_add(arr, theme_dup(&builtin_midnight));
    g_ptr_array_add(arr, theme_dup(&builtin_nord));
    g_ptr_array_add(arr, theme_dup(&builtin_dawn));
    g_ptr_array_add(arr, theme_dup(&builtin_ember));
    g_ptr_array_add(arr, theme_dup(&builtin_ocean));

    gchar *dir = lc_config_themes_dir();
    GDir *d = g_dir_open(dir, 0, NULL);
    if (d) {
        const gchar *name;
        while ((name = g_dir_read_name(d))) {
            if (!lc_str_ends_with(name, ".json"))
                continue;
            gchar *path = g_build_filename(dir, name, NULL);
            LcTheme *t = lc_theme_load_file(path, (LcTheme *)&builtin_midnight);
            if (t) {
                LcTheme *existing = lc_theme_find(arr, t->id);
                if (existing)
                    g_ptr_array_remove(arr, existing);
                g_ptr_array_add(arr, t);
            }
            g_free(path);
        }
        g_dir_close(d);
    }
    g_free(dir);
    return arr;
}

LcTheme *lc_theme_find(GPtrArray *themes, const gchar *id)
{
    if (!themes || !id)
        return NULL;
    for (guint i = 0; i < themes->len; i++) {
        LcTheme *t = g_ptr_array_index(themes, i);
        if (g_strcmp0(t->id, id) == 0)
            return t;
    }
    return NULL;
}

gchar *lc_theme_css(LcTheme *t)
{
    if (!t)
        return g_strdup("");
    GString *s = g_string_new(NULL);
    g_string_append_printf(s,
        "@define-color lc_bg %s;\n"
        "@define-color lc_fg %s;\n"
        "@define-color lc_muted %s;\n"
        "@define-color lc_panel %s;\n"
        "@define-color lc_border %s;\n"
        "@define-color lc_accent %s;\n"
        "@define-color lc_accent2 %s;\n"
        "@define-color lc_selection %s;\n"
        "@define-color lc_cursor %s;\n"
        "@define-color lc_line %s;\n"
        "@define-color lc_gutter %s;\n"
        "@define-color lc_gutter_fg %s;\n"
        "@define-color lc_error %s;\n"
        "@define-color lc_warning %s;\n"
        "@define-color lc_success %s;\n"
        "@define-color lc_info %s;\n",
        t->bg, t->fg, t->muted, t->panel, t->border, t->accent, t->accent2,
        t->selection, t->cursor, t->line, t->gutter, t->gutter_fg,
        t->error, t->warning, t->success, t->info);

    g_string_append(s,
        "* { outline: none; }\n"
        "window, .background { background-color: @lc_bg; color: @lc_fg; }\n"
        "headerbar { background-image: none; background-color: @lc_panel;"
        "  border: none; border-bottom: 1px solid @lc_border; box-shadow: none;"
        "  min-height: 44px; padding: 0 6px; color: @lc_fg; }\n"
        "headerbar:backdrop { background-color: @lc_panel; color: @lc_muted; }\n"
        "headerbar button { background: transparent; border: none; box-shadow: none;"
        "  color: @lc_fg; border-radius: 6px; }\n"
        "headerbar button:hover { background: alpha(@lc_fg, 0.08); }\n"
        "headerbar button:active, headerbar button:checked { background: alpha(@lc_accent, 0.18); }\n"
        ".lc-title { font-weight: 700; font-size: 13px; color: @lc_fg; }\n"
        ".lc-subtitle { font-size: 10px; color: @lc_muted; }\n"
        ".lc-logo { background: @lc_accent; color: @lc_bg; font-weight: 800;"
        "  font-size: 13px; border-radius: 7px; padding: 4px 7px; }\n"
        ".lc-icon-button { padding: 4px; min-width: 26px; min-height: 26px;"
        "  border-radius: 6px; background: transparent; border: none; box-shadow: none; }\n"
        ".lc-icon-button:hover { background: alpha(@lc_fg, 0.08); }\n"
        ".lc-icon-button:active { background: alpha(@lc_accent, 0.20); }\n"
        ".lc-sidebar { background: @lc_panel; border-right: 1px solid @lc_border; }\n"
        ".lc-sidebar-header { padding: 9px 12px 7px 12px; }\n"
        ".lc-section-title { font-size: 10px; font-weight: 700; color: @lc_muted; }\n"
        ".lc-panel { background: @lc_panel; }\n"
        ".lc-panel-header { background: @lc_panel; border-bottom: 1px solid @lc_border; padding: 2px 6px; }\n"
        "treeview { background: transparent; color: @lc_fg; }\n"
        "treeview.view { background: transparent; }\n"
        "treeview:selected, treeview.view:selected { background: alpha(@lc_accent, 0.22); color: @lc_fg; }\n"
        "treeview:hover { background: alpha(@lc_fg, 0.04); }\n"
        "notebook { background: @lc_bg; border: none; }\n"
        "notebook > header { background: @lc_panel; border: none; border-bottom: 1px solid @lc_border; }\n"
        "notebook > header > tabs > tab { padding: 5px 9px; min-height: 28px; border: none;"
        "  background: transparent; color: @lc_muted; }\n"
        "notebook > header > tabs > tab:checked { background: @lc_bg; color: @lc_fg;"
        "  box-shadow: inset 0 -2px @lc_accent; }\n"
        "notebook > header > tabs > tab:hover { color: @lc_fg; background: alpha(@lc_fg, 0.04); }\n"
        "notebook > stack { background: @lc_bg; }\n"
        ".lc-tab-title { font-size: 12px; }\n"
        ".lc-tab-close { padding: 0; min-width: 16px; min-height: 16px; border-radius: 8px;"
        "  background: transparent; border: none; box-shadow: none; color: @lc_muted; }\n"
        ".lc-tab-close:hover { background: alpha(@lc_fg, 0.12); color: @lc_fg; }\n"
        ".lc-tab-modified { color: @lc_accent; font-weight: 700; }\n"
        ".lc-statusbar { background: @lc_panel; border-top: 1px solid @lc_border;"
        "  padding: 2px 10px; font-size: 11px; color: @lc_muted; min-height: 24px; }\n"
        ".lc-statusbar label { color: @lc_muted; font-size: 11px; }\n"
        ".lc-status-accent { color: @lc_accent; }\n"
        ".lc-status-error { color: @lc_error; }\n"
        ".lc-status-warning { color: @lc_warning; }\n"
        ".lc-status-ok { color: @lc_success; }\n"
        ".lc-welcome { background: @lc_bg; }\n"
        ".lc-welcome-logo { font-size: 46px; font-weight: 800; color: @lc_accent; }\n"
        ".lc-welcome-title { font-size: 32px; font-weight: 800; color: @lc_fg; }\n"
        ".lc-welcome-sub { font-size: 13px; color: @lc_muted; }\n"
        ".lc-welcome-hint { font-size: 11px; color: @lc_muted; }\n"
        ".lc-action-button { background: @lc_panel; border: 1px solid @lc_border;"
        "  border-radius: 8px; padding: 7px 16px; color: @lc_fg; box-shadow: none; }\n"
        ".lc-action-button:hover { border-color: @lc_accent; background: alpha(@lc_accent, 0.10); }\n"
        ".lc-primary-button { background: @lc_accent; color: @lc_bg; border: none;"
        "  border-radius: 8px; padding: 7px 16px; font-weight: 700; box-shadow: none; }\n"
        ".lc-primary-button:hover { background: @lc_accent2; }\n"
        "entry { background: @lc_panel; border: 1px solid @lc_border; border-radius: 6px;"
        "  padding: 5px 8px; color: @lc_fg; caret-color: @lc_accent; }\n"
        "entry:focus { border-color: @lc_accent; }\n"
        "entry selection { background: @lc_selection; color: @lc_fg; }\n"
        "textview { background: @lc_bg; color: @lc_fg; caret-color: @lc_accent; }\n"
        "textview text { background: @lc_bg; color: @lc_fg; caret-color: @lc_accent; }\n"
        "textview border { background: @lc_bg; }\n"
        "scrolledwindow { border: none; }\n"
        "scrollbar { background: transparent; border: none; }\n"
        "scrollbar slider { background: alpha(@lc_fg, 0.16); border-radius: 6px;"
        "  min-width: 6px; min-height: 6px; margin: 2px; }\n"
        "scrollbar slider:hover { background: alpha(@lc_fg, 0.30); }\n"
        "scrollbar slider:active { background: alpha(@lc_accent, 0.55); }\n"
        "paned > separator { background: @lc_border; min-width: 1px; min-height: 1px; }\n"
        "popover.background { background: @lc_panel; border: 1px solid @lc_border;"
        "  border-radius: 10px; box-shadow: 0 8px 28px alpha(#000000, 0.35); }\n"
        "popover > box { padding: 4px; }\n"
        "popover modelbutton, popover button.lc-menu-item { padding: 6px 10px; border-radius: 6px;"
        "  background: transparent; border: none; box-shadow: none; color: @lc_fg; }\n"
        "popover modelbutton:hover, popover button.lc-menu-item:hover { background: alpha(@lc_accent, 0.16); }\n"
        "menu, menu.background { background: @lc_panel; border: 1px solid @lc_border;"
        "  border-radius: 8px; box-shadow: 0 8px 28px alpha(#000000, 0.35); }\n"
        "menuitem.lc-menu-item { padding: 6px 10px; color: @lc_fg; background: transparent; }\n"
        "menuitem.lc-menu-item:hover { background: alpha(@lc_accent, 0.16); }\n"
        "menu separator { background: @lc_border; min-height: 1px; margin: 4px 6px; }\n"
        ".lc-menu-accel { font-size: 10px; color: @lc_muted; }\n"
        ".lc-palette { background: @lc_panel; border-radius: 12px; }\n"
        ".lc-palette entry { border: none; background: transparent; font-size: 15px; padding: 10px; }\n"
        ".lc-palette-list row { padding: 6px 10px; border-radius: 6px; }\n"
        ".lc-palette-list row:selected { background: alpha(@lc_accent, 0.24); }\n"
        ".lc-palette-title { font-size: 13px; color: @lc_fg; }\n"
        ".lc-palette-detail { font-size: 10px; color: @lc_muted; }\n"
        ".lc-find-bar { background: @lc_panel; border-bottom: 1px solid @lc_border; padding: 5px 8px; }\n"
        ".lc-find-bar entry { min-width: 220px; }\n"
        ".lc-find-info { font-size: 11px; color: @lc_muted; }\n"
        ".lc-badge { background: alpha(@lc_accent, 0.18); color: @lc_accent;"
        "  border-radius: 10px; padding: 1px 7px; font-size: 10px; font-weight: 700; }\n"
        ".lc-badge-error { background: alpha(@lc_error, 0.18); color: @lc_error; }\n"
        ".lc-badge-warning { background: alpha(@lc_warning, 0.18); color: @lc_warning; }\n"
        ".lc-problems treeview { font-size: 12px; }\n"
        ".lc-problem-error { color: @lc_error; }\n"
        ".lc-problem-warning { color: @lc_warning; }\n"
        ".lc-problem-info { color: @lc_info; }\n"
        ".lc-terminal { padding: 4px; background: @lc_bg; }\n"
        ".lc-runner { background: @lc_bg; color: @lc_fg; font-size: 12px; }\n"
        ".lc-toolbar { background: @lc_panel; border-bottom: 1px solid @lc_border; padding: 3px 6px; }\n"
        ".lc-toolbar button { background: transparent; border: none; box-shadow: none;"
        "  color: @lc_muted; border-radius: 5px; padding: 3px 8px; }\n"
        ".lc-toolbar button:hover { background: alpha(@lc_fg, 0.08); color: @lc_fg; }\n"
        ".lc-toolbar button.lc-active { color: @lc_accent; background: alpha(@lc_accent, 0.12); }\n"
        ".lc-quickbar { padding: 4px 10px; }\n"
        ".lc-quick-label { font-size: 11px; color: @lc_muted; }\n"
        ".lc-quickbar spinbutton { font-size: 11px; padding: 2px 4px; min-height: 22px; }\n"
        ".lc-quickbar combo { font-size: 11px; min-height: 22px; }\n"
        ".lc-quick-toggle { font-size: 11px; padding: 2px 8px; min-height: 22px;"
        "  border-radius: 5px; border: 1px solid @lc_border; background: transparent;"
        "  color: @lc_muted; box-shadow: none; }\n"
        ".lc-quick-toggle:checked { color: @lc_accent; border-color: @lc_accent;"
        "  background: alpha(@lc_accent, 0.14); }\n"
        ".lc-empty { color: @lc_muted; font-size: 12px; }\n"
        "tooltip { background: @lc_panel; color: @lc_fg; border: 1px solid @lc_border;"
        "  border-radius: 6px; padding: 4px 8px; }\n"
        "dialog, messagedialog { background: @lc_bg; color: @lc_fg; }\n"
        "dialog .dialog-action-area button { padding: 6px 14px; border-radius: 6px; }\n"
        "switch { background: @lc_border; border-radius: 12px; }\n"
        "switch:checked { background: @lc_accent; }\n"
        "switch slider { background: @lc_fg; border-radius: 10px; }\n"
        "separator { background: @lc_border; }\n"
        "list { background: transparent; color: @lc_fg; }\n"
        "list row { padding: 4px; }\n"
        "list row:selected { background: alpha(@lc_accent, 0.18); }\n"
        "spinbutton { background: @lc_panel; border: 1px solid @lc_border; border-radius: 6px; }\n"
        "combobox button { background: @lc_panel; border: 1px solid @lc_border; border-radius: 6px; }\n"
        "checkbutton check { background: @lc_panel; border: 1px solid @lc_border; border-radius: 4px; }\n"
        "checkbutton check:checked { background: @lc_accent; border-color: @lc_accent; }\n"
        "progressbar trough { background: @lc_border; border-radius: 4px; min-height: 6px; }\n"
        "progressbar progress { background: @lc_accent; border-radius: 4px; min-height: 6px; }\n");
    return g_string_free(s, FALSE);
}
