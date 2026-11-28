#include "lsp.h"
#include "app.h"
#include "editor.h"
#include "utils.h"

#include <string.h>
#include <unistd.h>

typedef struct {
    LcLspManager *mgr;
    gchar *language;
    gchar *command;
    GSubprocess *proc;
    GOutputStream *stdin_stream;
    GInputStream *stdout_stream;
    GAsyncQueue *queue;
    GThread *thread;
    guint idle_source;
    gint next_id;
    GHashTable *pending;
    GHashTable *open_uris;
    gboolean initialized;
    gboolean dead;
} LcLspClient;

struct _LcLspManager {
    LcApp *app;
    GHashTable *clients;
    GHashTable *failed;
};

typedef struct {
    gchar *kind;
    gchar *path;
    gint line;
    gint col;
} LspRequest;

typedef struct {
    gchar *label;
    gchar *text;
} LspItem;

static GtkWidget *completion_popover = NULL;
static GtkWidget *hover_popover = NULL;
static char eof_sentinel;

static void lsp_document_opened_send(LcLspClient *c, LcEditor *ed);

static void request_free(LspRequest *r)
{
    if (!r) return;
    g_free(r->kind);
    g_free(r->path);
    g_free(r);
}

static void item_free(LspItem *i)
{
    if (!i) return;
    g_free(i->label);
    g_free(i->text);
    g_free(i);
}

static const gchar *json_str(JsonObject *o, const gchar *key)
{
    if (!o || !json_object_has_member(o, key))
        return NULL;
    JsonNode *n = json_object_get_member(o, key);
    if (json_node_get_value_type(n) != G_TYPE_STRING)
        return NULL;
    return json_node_get_string(n);
}

static gint json_int(JsonObject *o, const gchar *key, gint fallback)
{
    if (!o || !json_object_has_member(o, key))
        return fallback;
    JsonNode *n = json_object_get_member(o, key);
    if (!JSON_NODE_HOLDS_VALUE(n))
        return fallback;
    return (gint)json_node_get_int(n);
}

static gchar *uri_to_path(const gchar *uri)
{
    if (!uri)
        return NULL;
    return g_filename_from_uri(uri, NULL, NULL);
}

static gchar *path_to_uri(const gchar *path)
{
    if (!path)
        return NULL;
    return g_filename_to_uri(path, NULL, NULL);
}

/* ---- transport ---- */

static void lsp_send_node(LcLspClient *c, JsonBuilder *builder)
{
    JsonNode *root = json_builder_get_root(builder);
    JsonGenerator *gen = json_generator_new();
    json_generator_set_root(gen, root);
    gsize len = 0;
    gchar *data = json_generator_to_data(gen, &len);
    gchar *payload = g_strdup_printf("Content-Length: %" G_GSIZE_FORMAT "\r\n\r\n%s", len, data);
    GError *err = NULL;
    if (!g_output_stream_write_all(c->stdin_stream, payload, strlen(payload),
                                   NULL, NULL, &err)) {
        c->dead = TRUE;
        g_warning("LightCode: LSP write failed: %s", err ? err->message : "unknown");
        g_clear_error(&err);
    }
    g_free(payload);
    g_free(data);
    g_object_unref(gen);
    json_node_free(root);
    g_object_unref(builder);
}

static gint lsp_request_id(LcLspClient *c, const gchar *kind, const gchar *path,
                           gint line, gint col)
{
    gint id = c->next_id++;
    LspRequest *r = g_new0(LspRequest, 1);
    r->kind = g_strdup(kind);
    r->path = g_strdup(path);
    r->line = line;
    r->col = col;
    g_hash_table_insert(c->pending, GINT_TO_POINTER(id), r);
    return id;
}

static JsonBuilder *request_builder(const gchar *method, gint id)
{
    JsonBuilder *b = json_builder_new();
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "jsonrpc");
    json_builder_add_string_value(b, "2.0");
    json_builder_set_member_name(b, "id");
    json_builder_add_int_value(b, id);
    json_builder_set_member_name(b, "method");
    json_builder_add_string_value(b, method);
    return b;
}

static JsonBuilder *notify_builder(const gchar *method)
{
    JsonBuilder *b = json_builder_new();
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "jsonrpc");
    json_builder_add_string_value(b, "2.0");
    json_builder_set_member_name(b, "method");
    json_builder_add_string_value(b, method);
    return b;
}

static void add_position(JsonBuilder *b, gint line, gint col)
{
    json_builder_set_member_name(b, "line");
    json_builder_add_int_value(b, line);
    json_builder_set_member_name(b, "character");
    json_builder_add_int_value(b, col);
}

static gchar *read_message(GDataInputStream *in, GError **error)
{
    gsize length = 0;
    while (TRUE) {
        gsize line_len = 0;
        gchar *line = g_data_input_stream_read_line(in, &line_len, NULL, error);
        if (!line)
            return NULL;
        if (*line == '\0' || (*line == '\r' && line[1] == '\0')) {
            g_free(line);
            break;
        }
        if (g_ascii_strncasecmp(line, "Content-Length:", 15) == 0) {
            const gchar *value = line + 15;
            while (*value == ' ' || *value == '\t')
                value++;
            length = (gsize)g_ascii_strtoull(value, NULL, 10);
        }
        g_free(line);
    }
    if (!length)
        return g_strdup("");
    gchar *body = g_malloc(length + 1);
    gsize got = 0;
    while (got < length) {
        gssize n = g_input_stream_read(G_INPUT_STREAM(in), body + got, length - got,
                                       NULL, error);
        if (n <= 0) {
            g_free(body);
            return NULL;
        }
        got += (gsize)n;
    }
    body[got] = '\0';
    return body;
}

static gpointer reader_thread(gpointer data)
{
    LcLspClient *c = data;
    GDataInputStream *in = G_DATA_INPUT_STREAM(g_data_input_stream_new(c->stdout_stream));
    g_data_input_stream_set_newline_type(in, G_DATA_STREAM_NEWLINE_TYPE_ANY);
    while (!c->dead) {
        GError *err = NULL;
        gchar *body = read_message(in, &err);
        if (!body) {
            g_async_queue_push(c->queue, &eof_sentinel);
            g_clear_error(&err);
            break;
        }
        g_async_queue_push(c->queue, body);
    }
    g_object_unref(in);
    return NULL;
}

/* ---- requests and notifications ---- */

static void close_popovers(void)
{
    if (completion_popover && GTK_IS_WIDGET(completion_popover))
        gtk_widget_destroy(completion_popover);
    if (hover_popover && GTK_IS_WIDGET(hover_popover))
        gtk_widget_destroy(hover_popover);
    completion_popover = NULL;
    hover_popover = NULL;
}

static void apply_completion(LcApp *app, const gchar *path, const gchar *text)
{
    LcEditor *ed = lc_app_find_editor(app, path);
    if (!ed || !text || !*text)
        return;
    GtkTextBuffer *buf = lc_editor_buffer(ed);
    GtkTextIter end, start;
    gtk_text_buffer_get_iter_at_mark(buf, &end, gtk_text_buffer_get_insert(buf));
    start = end;
    while (gtk_text_iter_backward_char(&start)) {
        gunichar ch = gtk_text_iter_get_char(&start);
        if (!(g_ascii_isalnum((gchar)ch) || ch == '_' || ch == '.')) {
            gtk_text_iter_forward_char(&start);
            break;
        }
    }
    gtk_text_buffer_delete(buf, &start, &end);
    gtk_text_buffer_insert(buf, &start, text, -1);
}

static void completion_activated(GtkListBox *list, GtkListBoxRow *row, gpointer data)
{
    GtkWidget *pop = data;
    LspItem *item = row ? g_object_get_data(G_OBJECT(row), "lsp-item") : NULL;
    const gchar *path = g_object_get_data(G_OBJECT(pop), "lsp-path");
    if (item && path) {
        LcApp *app = g_object_get_data(G_OBJECT(pop), "lsp-app");
        apply_completion(app, path, item->text);
    }
    gtk_popover_popdown(GTK_POPOVER(pop));
}

static void show_completion(LcLspClient *c, LspRequest *req, JsonNode *result)
{
    LcApp *app = c->mgr->app;
    LcEditor *ed = req->path ? lc_app_find_editor(app, req->path) : NULL;
    if (!ed)
        return;
    JsonArray *array = NULL;
    if (result && JSON_NODE_HOLDS_OBJECT(result)) {
        JsonObject *o = json_node_get_object(result);
        JsonNode *items = json_object_has_member(o, "items")
            ? json_object_get_member(o, "items") : NULL;
        if (items && JSON_NODE_HOLDS_ARRAY(items))
            array = json_node_get_array(items);
    } else if (result && JSON_NODE_HOLDS_ARRAY(result))
        array = json_node_get_array(result);
    if (!array || json_array_get_length(array) == 0) {
        lc_app_status(app, "Nenhuma sugestão disponível");
        return;
    }
    GPtrArray *items = g_ptr_array_new_with_free_func((GDestroyNotify)item_free);
    guint n = json_array_get_length(array);
    for (guint i = 0; i < n && i < 200; i++) {
        JsonNode *node = json_array_get_element(array, i);
        if (!JSON_NODE_HOLDS_OBJECT(node))
            continue;
        JsonObject *o = json_node_get_object(node);
        const gchar *label = json_str(o, "label");
        const gchar *text = label;
        if (json_object_has_member(o, "textEdit")) {
            JsonNode *te = json_object_get_member(o, "textEdit");
            if (JSON_NODE_HOLDS_OBJECT(te))
                text = json_str(json_node_get_object(te), "newText");
        }
        if (!text && json_object_has_member(o, "insertText")) {
            JsonNode *it = json_object_get_member(o, "insertText");
            if (JSON_NODE_HOLDS_VALUE(it) && json_node_get_value_type(it) == G_TYPE_STRING)
                text = json_node_get_string(it);
        }
        if (!label || !*label)
            continue;
        LspItem *item = g_new0(LspItem, 1);
        item->label = g_strdup(label);
        item->text = g_strdup(text ? text : label);
        g_ptr_array_add(items, item);
    }
    if (items->len == 0) {
        g_ptr_array_free(items, TRUE);
        return;
    }
    if (items->len == 1) {
        apply_completion(app, req->path, ((LspItem *)g_ptr_array_index(items, 0))->text);
        g_ptr_array_free(items, TRUE);
        return;
    }

    close_popovers();
    GtkWidget *pop = gtk_popover_new(GTK_WIDGET(lc_editor_view(ed)));
    gtk_popover_set_position(GTK_POPOVER(pop), GTK_POS_BOTTOM);
    lc_gtk_add_css_class(pop, "lc-palette");
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), 260);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);
    GtkWidget *list = gtk_list_box_new();
    lc_gtk_add_css_class(list, "lc-palette-list");
    for (guint i = 0; i < items->len; i++) {
        LspItem *item = g_ptr_array_index(items, i);
        GtkWidget *row = gtk_list_box_row_new();
        GtkWidget *label = gtk_label_new(item->label);
        gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
        gtk_widget_set_margin_start(label, 8);
        gtk_widget_set_margin_end(label, 8);
        gtk_widget_set_margin_top(label, 4);
        gtk_widget_set_margin_bottom(label, 4);
        gtk_container_add(GTK_CONTAINER(row), label);
        gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), TRUE);
        g_object_set_data(G_OBJECT(row), "lsp-item", item);
        gtk_list_box_insert(GTK_LIST_BOX(list), row, -1);
        gtk_widget_show_all(row);
    }
    g_signal_connect(list, "row-activated", G_CALLBACK(completion_activated), pop);
    gtk_container_add(GTK_CONTAINER(scroll), list);
    gtk_container_add(GTK_CONTAINER(pop), scroll);
    gtk_widget_show_all(scroll);
    g_object_set_data_full(G_OBJECT(pop), "lsp-items", items,
                           (GDestroyNotify)g_ptr_array_unref);
    g_object_set_data_full(G_OBJECT(pop), "lsp-path", g_strdup(req->path), g_free);
    g_object_set_data(G_OBJECT(pop), "lsp-app", app);

    GtkTextIter iter;
    gtk_text_buffer_get_iter_at_mark(GTK_TEXT_BUFFER(lc_editor_buffer(ed)), &iter,
        gtk_text_buffer_get_insert(GTK_TEXT_BUFFER(lc_editor_buffer(ed))));
    GdkRectangle rect;
    gtk_text_view_get_iter_location(GTK_TEXT_VIEW(lc_editor_view(ed)), &iter, &rect);
    gtk_popover_set_pointing_to(GTK_POPOVER(pop), &rect);
    completion_popover = pop;
    g_object_add_weak_pointer(G_OBJECT(pop), (gpointer *)&completion_popover);
    gtk_widget_show(pop);
    gtk_popover_popup(GTK_POPOVER(pop));
    gtk_widget_grab_focus(list);
}

static gchar *hover_text(JsonNode *result)
{
    if (!result)
        return NULL;
    if (JSON_NODE_HOLDS_VALUE(result) && json_node_get_value_type(result) == G_TYPE_STRING)
        return g_strdup(json_node_get_string(result));
    if (!JSON_NODE_HOLDS_OBJECT(result))
        return NULL;
    JsonObject *o = json_node_get_object(result);
    JsonNode *contents = json_object_has_member(o, "contents")
        ? json_object_get_member(o, "contents") : NULL;
    if (!contents)
        return NULL;
    if (JSON_NODE_HOLDS_VALUE(contents) &&
        json_node_get_value_type(contents) == G_TYPE_STRING)
        return g_strdup(json_node_get_string(contents));
    if (JSON_NODE_HOLDS_OBJECT(contents)) {
        const gchar *v = json_str(json_node_get_object(contents), "value");
        return v ? g_strdup(v) : NULL;
    }
    if (JSON_NODE_HOLDS_ARRAY(contents)) {
        JsonArray *a = json_node_get_array(contents);
        if (json_array_get_length(a) > 0) {
            JsonNode *first = json_array_get_element(a, 0);
            if (JSON_NODE_HOLDS_VALUE(first) &&
                json_node_get_value_type(first) == G_TYPE_STRING)
                return g_strdup(json_node_get_string(first));
            if (JSON_NODE_HOLDS_OBJECT(first))
                return g_strdup(json_str(json_node_get_object(first), "value"));
        }
    }
    return NULL;
}

static void show_hover(LcLspClient *c, LspRequest *req, JsonNode *result)
{
    gchar *text = hover_text(result);
    if (!text || !*text) {
        g_free(text);
        lc_app_status(c->mgr->app, "Sem informações rápidas");
        return;
    }
    LcEditor *ed = req->path ? lc_app_find_editor(c->mgr->app, req->path) : NULL;
    if (!ed) {
        g_free(text);
        return;
    }
    close_popovers();
    GtkWidget *pop = gtk_popover_new(GTK_WIDGET(lc_editor_view(ed)));
    gtk_popover_set_position(GTK_POPOVER(pop), GTK_POS_BOTTOM);
    lc_gtk_add_css_class(pop, "lc-palette");
    GtkWidget *label = gtk_label_new(text);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 70);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_widget_set_margin_start(label, 10);
    gtk_widget_set_margin_end(label, 10);
    gtk_widget_set_margin_top(label, 8);
    gtk_widget_set_margin_bottom(label, 8);
    gtk_container_add(GTK_CONTAINER(pop), label);
    GtkTextIter iter;
    gtk_text_buffer_get_iter_at_mark(GTK_TEXT_BUFFER(lc_editor_buffer(ed)), &iter,
        gtk_text_buffer_get_insert(GTK_TEXT_BUFFER(lc_editor_buffer(ed))));
    GdkRectangle rect;
    gtk_text_view_get_iter_location(GTK_TEXT_VIEW(lc_editor_view(ed)), &iter, &rect);
    gtk_popover_set_pointing_to(GTK_POPOVER(pop), &rect);
    hover_popover = pop;
    g_object_add_weak_pointer(G_OBJECT(pop), (gpointer *)&hover_popover);
    gtk_widget_show_all(pop);
    gtk_popover_popup(GTK_POPOVER(pop));
    g_free(text);
}

static void show_definition(LcLspClient *c, JsonNode *result)
{
    JsonObject *location = NULL;
    if (result && JSON_NODE_HOLDS_OBJECT(result))
        location = json_node_get_object(result);
    else if (result && JSON_NODE_HOLDS_ARRAY(result)) {
        JsonArray *a = json_node_get_array(result);
        if (json_array_get_length(a) > 0) {
            JsonNode *first = json_array_get_element(a, 0);
            if (JSON_NODE_HOLDS_OBJECT(first))
                location = json_node_get_object(first);
        }
    }
    if (!location) {
        lc_app_status(c->mgr->app, "Definição não encontrada");
        return;
    }
    gchar *path = uri_to_path(json_str(location, "uri"));
    if (!path) {
        lc_app_status(c->mgr->app, "A definição não possui arquivo");
        return;
    }
    gint line = 0;
    if (json_object_has_member(location, "range")) {
        JsonNode *rn = json_object_get_member(location, "range");
        if (JSON_NODE_HOLDS_OBJECT(rn)) {
            JsonObject *range = json_node_get_object(rn);
            JsonNode *sn = json_object_has_member(range, "start")
                ? json_object_get_member(range, "start") : NULL;
            if (sn && JSON_NODE_HOLDS_OBJECT(sn))
                line = json_int(json_node_get_object(sn), "line", 0);
        }
    }
    lc_app_open_file(c->mgr->app, path, line + 1);
    g_free(path);
}

static void handle_diagnostics(LcLspClient *c, JsonObject *params)
{
    gchar *path = uri_to_path(json_str(params, "uri"));
    JsonNode *dn = json_object_has_member(params, "diagnostics")
        ? json_object_get_member(params, "diagnostics") : NULL;
    if (!path || !dn || !JSON_NODE_HOLDS_ARRAY(dn)) {
        g_free(path);
        return;
    }
    JsonArray *diagnostics = json_node_get_array(dn);
    LcEditor *ed = lc_app_find_editor(c->mgr->app, path);
    if (ed)
        lc_editor_set_diagnostics(ed, diagnostics);
    lc_app_problems_add(c->mgr->app, path, diagnostics);
    g_free(path);
}

static void handle_notification(LcLspClient *c, JsonObject *msg)
{
    const gchar *method = json_str(msg, "method");
    if (!method)
        return;
    JsonObject *params = json_object_has_member(msg, "params") &&
        JSON_NODE_HOLDS_OBJECT(json_object_get_member(msg, "params"))
        ? json_node_get_object(json_object_get_member(msg, "params")) : NULL;
    if (g_strcmp0(method, "textDocument/publishDiagnostics") == 0 && params) {
        handle_diagnostics(c, params);
    } else if (g_strcmp0(method, "window/showMessage") == 0 && params) {
        const gchar *text = json_str(params, "message");
        if (text)
            lc_app_status(c->mgr->app, "LSP: %s", text);
    }
}

static void handle_response(LcLspClient *c, JsonObject *msg)
{
    JsonNode *id_node = json_object_get_member(msg, "id");
    if (!id_node || !JSON_NODE_HOLDS_VALUE(id_node))
        return;
    gint id = (gint)json_node_get_int(id_node);
    LspRequest *req = g_hash_table_lookup(c->pending, GINT_TO_POINTER(id));
    if (!req)
        return;
    g_hash_table_steal(c->pending, GINT_TO_POINTER(id));
    JsonNode *result = json_object_has_member(msg, "result")
        ? json_object_get_member(msg, "result") : NULL;
    JsonNode *error = json_object_has_member(msg, "error")
        ? json_object_get_member(msg, "error") : NULL;
    if (error && (!result || JSON_NODE_HOLDS_NULL(result))) {
        if (g_strcmp0(req->kind, "completion") != 0)
            lc_app_status(c->mgr->app, "LSP %s failed", req->kind);
    } else if (g_strcmp0(req->kind, "initialize") == 0) {
        c->initialized = TRUE;
        JsonBuilder *b = notify_builder("initialized");
        json_builder_set_member_name(b, "params");
        json_builder_begin_object(b);
        json_builder_end_object(b);
        json_builder_end_object(b);
        lsp_send_node(c, b);
        GHashTableIter it;
        gpointer key;
        g_hash_table_iter_init(&it, c->open_uris);
        while (g_hash_table_iter_next(&it, &key, NULL)) {
            const gchar *uri = key;
            gchar *path = uri_to_path(uri);
            LcEditor *ed = path ? lc_app_find_editor(c->mgr->app, path) : NULL;
            if (ed)
                lsp_document_opened_send(c, ed);
            g_free(path);
        }
        lc_app_status(c->mgr->app, "LSP pronto: %s", c->language);
        lc_app_update_status(c->mgr->app);
    } else if (g_strcmp0(req->kind, "completion") == 0) {
        show_completion(c, req, result);
    } else if (g_strcmp0(req->kind, "hover") == 0) {
        show_hover(c, req, result);
    } else if (g_strcmp0(req->kind, "definition") == 0) {
        show_definition(c, result);
    }
    request_free(req);
}

static void handle_message(LcLspClient *c, const gchar *body)
{
    JsonParser *parser = json_parser_new();
    GError *err = NULL;
    if (!json_parser_load_from_data(parser, body, -1, &err)) {
        g_clear_error(&err);
        g_object_unref(parser);
        return;
    }
    JsonNode *root = json_parser_get_root(parser);
    if (JSON_NODE_HOLDS_OBJECT(root)) {
        JsonObject *o = json_node_get_object(root);
        if (json_object_has_member(o, "method"))
            handle_notification(c, o);
        else if (json_object_has_member(o, "id"))
            handle_response(c, o);
    }
    g_object_unref(parser);
}

static gboolean lsp_dispatch(gpointer data)
{
    LcLspClient *c = data;
    gpointer item;
    while ((item = g_async_queue_try_pop(c->queue)) != NULL) {
        if (item == &eof_sentinel) {
            if (!c->dead) {
                c->dead = TRUE;
                lc_app_status(c->mgr->app, "LSP desconectado: %s", c->language);
                lc_app_update_status(c->mgr->app);
            }
            break;
        }
        handle_message(c, item);
        g_free(item);
    }
    return G_SOURCE_CONTINUE;
}

/* ---- document synchronization ---- */

static void send_initialize(LcLspClient *c)
{
    gint id = lsp_request_id(c, "initialize", NULL, 0, 0);
    JsonBuilder *b = request_builder("initialize", id);
    json_builder_set_member_name(b, "params");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "processId");
    json_builder_add_null_value(b);
    const gchar *root = c->mgr->app->project_root && *c->mgr->app->project_root
        ? c->mgr->app->project_root : g_get_home_dir();
    gchar *uri = path_to_uri(root);
    json_builder_set_member_name(b, "rootUri");
    json_builder_add_string_value(b, uri ? uri : "file:///");
    json_builder_set_member_name(b, "rootPath");
    json_builder_add_string_value(b, root);
    json_builder_set_member_name(b, "capabilities");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "textDocument");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "completion");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "completionItem");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "snippetSupport");
    json_builder_add_boolean_value(b, FALSE);
    json_builder_end_object(b);
    json_builder_end_object(b);
    json_builder_set_member_name(b, "hover");
    json_builder_begin_object(b);
    json_builder_end_object(b);
    json_builder_set_member_name(b, "definition");
    json_builder_begin_object(b);
    json_builder_end_object(b);
    json_builder_end_object(b);
    json_builder_end_object(b);
    json_builder_end_object(b);
    g_free(uri);
    json_builder_end_object(b);
    lsp_send_node(c, b);
}

static void lsp_document_opened_send(LcLspClient *c, LcEditor *ed)
{
    if (!c->initialized)
        return;
    const gchar *path = lc_editor_path(ed);
    if (!path)
        return;
    gchar *uri = path_to_uri(path);
    if (!uri)
        return;
    JsonBuilder *b = notify_builder("textDocument/didOpen");
    json_builder_set_member_name(b, "params");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "textDocument");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "uri");
    json_builder_add_string_value(b, uri);
    json_builder_set_member_name(b, "languageId");
    json_builder_add_string_value(b, lc_editor_language(ed) ? lc_editor_language(ed) : "plaintext");
    json_builder_set_member_name(b, "version");
    json_builder_add_int_value(b, lc_editor_lsp_version(ed));
    json_builder_set_member_name(b, "text");
    gchar *text = lc_editor_get_text(ed);
    json_builder_add_string_value(b, text ? text : "");
    g_free(text);
    json_builder_end_object(b);
    json_builder_end_object(b);
    json_builder_end_object(b);
    lsp_send_node(c, b);
    g_free(uri);
}

static LcLspClient *lsp_client_for(LcLspManager *mgr, LcEditor *ed)
{
    if (!mgr || !ed || !mgr->app->config->lsp_enabled)
        return NULL;
    const gchar *language = lc_editor_language(ed);
    const gchar *command = language ? lc_config_lsp(mgr->app->config, language) : NULL;
    if (!language || !command || !*command)
        return NULL;
    LcLspClient *client = g_hash_table_lookup(mgr->clients, language);
    if (client) {
        if (client->dead) {
            if (!g_hash_table_contains(mgr->failed, language))
                g_hash_table_add(mgr->failed, g_strdup(language));
            return NULL;
        }
        return client;
    }
    if (g_hash_table_contains(mgr->failed, language))
        return NULL;
    gint argc = 0;
    gchar **argv = NULL;
    GError *err = NULL;
    if (!g_shell_parse_argv(command, &argc, &argv, &err)) {
        lc_app_status(mgr->app, "Comando LSP inválido para %s: %s", language,
                      err ? err->message : "error");
        g_clear_error(&err);
        g_hash_table_add(mgr->failed, g_strdup(language));
        return NULL;
    }
    GSubprocessLauncher *launcher = g_subprocess_launcher_new(
        G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE);
    g_subprocess_launcher_set_stderr_file_path(launcher, "/dev/null");
    const gchar *cwd = mgr->app->project_root && g_file_test(mgr->app->project_root, G_FILE_TEST_IS_DIR)
        ? mgr->app->project_root : g_get_home_dir();
    g_subprocess_launcher_set_cwd(launcher, cwd);
    GSubprocess *proc = g_subprocess_launcher_spawnv(launcher,
                                                     (const gchar *const *)argv, &err);
    g_strfreev(argv);
    g_object_unref(launcher);
    if (!proc) {
        lc_app_status(mgr->app, "Servidor LSP indisponível para %s: %s", language,
                      err ? err->message : "erro desconhecido");
        g_clear_error(&err);
        g_hash_table_add(mgr->failed, g_strdup(language));
        return NULL;
    }
    client = g_new0(LcLspClient, 1);
    client->mgr = mgr;
    client->language = g_strdup(language);
    client->command = g_strdup(command);
    client->proc = proc;
    client->stdin_stream = g_object_ref(g_subprocess_get_stdin_pipe(proc));
    client->stdout_stream = g_object_ref(g_subprocess_get_stdout_pipe(proc));
    client->queue = g_async_queue_new();
    client->pending = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL,
                                            (GDestroyNotify)request_free);
    client->open_uris = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    client->idle_source = g_timeout_add(50, lsp_dispatch, client);
    client->thread = g_thread_new("lightcode-lsp", reader_thread, client);
    g_hash_table_insert(mgr->clients, g_strdup(language), client);
    send_initialize(client);
    lc_app_status(mgr->app, "Iniciando LSP: %s", language);
    lc_app_update_status(mgr->app);
    return client;
}

LcLspManager *lc_lsp_new(LcApp *app)
{
    LcLspManager *mgr = g_new0(LcLspManager, 1);
    mgr->app = app;
    mgr->clients = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    mgr->failed = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    return mgr;
}

static void lsp_client_free(LcLspClient *c)
{
    if (!c)
        return;
    if (c->idle_source)
        g_source_remove(c->idle_source);
    if (c->proc)
        g_subprocess_force_exit(c->proc);
    if (c->thread)
        g_thread_join(c->thread);
    g_hash_table_destroy(c->pending);
    g_hash_table_destroy(c->open_uris);
    if (c->stdin_stream)
        g_object_unref(c->stdin_stream);
    if (c->stdout_stream)
        g_object_unref(c->stdout_stream);
    if (c->proc)
        g_object_unref(c->proc);
    if (c->queue)
        g_async_queue_unref(c->queue);
    g_free(c->language);
    g_free(c->command);
    g_free(c);
}

void lc_lsp_free(LcLspManager *mgr)
{
    if (!mgr)
        return;
    close_popovers();
    GHashTableIter it;
    gpointer value;
    g_hash_table_iter_init(&it, mgr->clients);
    while (g_hash_table_iter_next(&it, NULL, &value))
        lsp_client_free(value);
    g_hash_table_destroy(mgr->clients);
    g_hash_table_destroy(mgr->failed);
    g_free(mgr);
}

void lc_lsp_restart(LcLspManager *mgr)
{
    if (!mgr)
        return;
    close_popovers();
    GHashTableIter it;
    gpointer value;
    g_hash_table_iter_init(&it, mgr->clients);
    while (g_hash_table_iter_next(&it, NULL, &value))
        lsp_client_free(value);
    g_hash_table_remove_all(mgr->clients);
    g_hash_table_remove_all(mgr->failed);
    lc_app_status(mgr->app, "Servidores LSP reiniciados");
    lc_app_update_status(mgr->app);
}

gboolean lc_lsp_is_active(LcLspManager *mgr, const gchar *language)
{
    if (!mgr || !language || !mgr->app->config->lsp_enabled)
        return FALSE;
    LcLspClient *c = g_hash_table_lookup(mgr->clients, language);
    return c && !c->dead;
}

void lc_lsp_document_opened(LcLspManager *mgr, LcEditor *ed)
{
    LcLspClient *c = lsp_client_for(mgr, ed);
    if (!c)
        return;
    const gchar *path = lc_editor_path(ed);
    if (!path)
        return;
    gchar *uri = path_to_uri(path);
    if (!uri)
        return;
    if (!g_hash_table_contains(c->open_uris, uri)) {
        g_hash_table_add(c->open_uris, g_strdup(uri));
        lsp_document_opened_send(c, ed);
    }
    g_free(uri);
}

void lc_lsp_document_changed(LcLspManager *mgr, LcEditor *ed)
{
    LcLspClient *c = lsp_client_for(mgr, ed);
    if (!c || !c->initialized)
        return;
    const gchar *path = lc_editor_path(ed);
    if (!path)
        return;
    gchar *uri = path_to_uri(path);
    if (!uri)
        return;
    JsonBuilder *b = notify_builder("textDocument/didChange");
    json_builder_set_member_name(b, "params");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "textDocument");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "uri");
    json_builder_add_string_value(b, uri);
    json_builder_set_member_name(b, "version");
    json_builder_add_int_value(b, lc_editor_lsp_version(ed));
    json_builder_end_object(b);
    json_builder_set_member_name(b, "contentChanges");
    json_builder_begin_array(b);
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "text");
    gchar *text = lc_editor_get_text(ed);
    json_builder_add_string_value(b, text ? text : "");
    g_free(text);
    json_builder_end_object(b);
    json_builder_end_array(b);
    json_builder_end_object(b);
    json_builder_end_object(b);
    lsp_send_node(c, b);
    g_free(uri);
}

void lc_lsp_document_saved(LcLspManager *mgr, LcEditor *ed)
{
    LcLspClient *c = lsp_client_for(mgr, ed);
    if (!c || !c->initialized)
        return;
    const gchar *path = lc_editor_path(ed);
    if (!path)
        return;
    gchar *uri = path_to_uri(path);
    if (!uri)
        return;
    JsonBuilder *b = notify_builder("textDocument/didSave");
    json_builder_set_member_name(b, "params");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "textDocument");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "uri");
    json_builder_add_string_value(b, uri);
    json_builder_end_object(b);
    json_builder_end_object(b);
    json_builder_end_object(b);
    lsp_send_node(c, b);
    g_free(uri);
}

void lc_lsp_document_closed(LcLspManager *mgr, LcEditor *ed)
{
    if (!mgr || !ed || !lc_editor_path(ed))
        return;
    const gchar *language = lc_editor_language(ed);
    LcLspClient *c = language ? g_hash_table_lookup(mgr->clients, language) : NULL;
    if (!c || !c->initialized)
        return;
    gchar *uri = path_to_uri(lc_editor_path(ed));
    if (!uri)
        return;
    g_hash_table_remove(c->open_uris, uri);
    JsonBuilder *b = notify_builder("textDocument/didClose");
    json_builder_set_member_name(b, "params");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "textDocument");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "uri");
    json_builder_add_string_value(b, uri);
    json_builder_end_object(b);
    json_builder_end_object(b);
    json_builder_end_object(b);
    lsp_send_node(c, b);
    g_free(uri);
}

static void lsp_position_request(LcLspManager *mgr, LcEditor *ed,
                                 const gchar *method, const gchar *kind)
{
    LcLspClient *c = lsp_client_for(mgr, ed);
    if (!c || !c->initialized) {
        if (c)
            lc_app_status(mgr->app, "O LSP ainda está iniciando");
        return;
    }
    const gchar *path = lc_editor_path(ed);
    if (!path)
        return;
    gchar *uri = path_to_uri(path);
    if (!uri)
        return;
    gint line = 0, col = 0;
    lc_editor_cursor_lsp_position(ed, &line, &col);
    gint id = lsp_request_id(c, kind, path, line, col);
    JsonBuilder *b = request_builder(method, id);
    json_builder_set_member_name(b, "params");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "textDocument");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "uri");
    json_builder_add_string_value(b, uri);
    json_builder_end_object(b);
    json_builder_set_member_name(b, "position");
    json_builder_begin_object(b);
    add_position(b, line, col);
    json_builder_end_object(b);
    json_builder_end_object(b);
    json_builder_end_object(b);
    lsp_send_node(c, b);
    g_free(uri);
}

void lc_lsp_completion(LcLspManager *mgr, LcEditor *ed)
{
    lsp_position_request(mgr, ed, "textDocument/completion", "completion");
}

void lc_lsp_hover(LcLspManager *mgr, LcEditor *ed)
{
    lsp_position_request(mgr, ed, "textDocument/hover", "hover");
}

void lc_lsp_definition(LcLspManager *mgr, LcEditor *ed)
{
    lsp_position_request(mgr, ed, "textDocument/definition", "definition");
}
