#include "editor.h"
#include "app.h"
#include "syntax.h"
#include "utils.h"

#include <string.h>
#include <stdio.h>

struct _LcEditor {
    LcApp *app;
    GtkWidget *container;
    GtkWidget *gutter;
    GtkWidget *scrolled;
    GtkWidget *view;
    GtkTextBuffer *buffer;
    gchar *path;
    gchar *language;
    gboolean modified;
    gboolean loading;
    gboolean highlighting;
    gboolean autosave_suspended;
    gboolean realized;
    guint highlight_timeout;
    guint autosave_timeout;
    guint lsp_version;
    PangoFontDescription *font;
    gint char_width;
    gint char_height;
    gint gutter_width;
    gchar *search_text;
    gint last_cursor_line;
    gboolean vim_insert;
    gchar vim_operator;
    gint vim_desired_col;
    gchar *vim_yank;
};

static void update_current_line(LcEditor *ed);
static void update_gutter_width(LcEditor *ed);

static void gutter_queue_draw(LcEditor *ed)
{
    if (ed->gutter && ed->app->config->line_numbers)
        gtk_widget_queue_draw(ed->gutter);
}

static gboolean on_gutter_draw(GtkWidget *widget, cairo_t *cr, gpointer data)
{
    LcEditor *ed = data;
    LcTheme *theme = ed->app->theme;
    if (!ed->app->config->line_numbers)
        return TRUE;

    GtkAllocation alloc;
    gtk_widget_get_allocation(widget, &alloc);

    GdkRGBA bg;
    gdk_rgba_parse(&bg, theme->gutter);
    cairo_set_source_rgba(cr, bg.red, bg.green, bg.blue, bg.alpha);
    cairo_paint(cr);

    cairo_set_source_rgba(cr, 0.5, 0.5, 0.5, 0.12);
    cairo_set_line_width(cr, 1);
    cairo_move_to(cr, ed->gutter_width - 0.5, 0);
    cairo_line_to(cr, ed->gutter_width - 0.5, alloc.height);
    cairo_stroke(cr);

    PangoLayout *layout = pango_cairo_create_layout(cr);
    pango_layout_set_font_description(layout, ed->font);

    GtkTextIter iter;
    gtk_text_view_get_iter_at_location(GTK_TEXT_VIEW(ed->view), &iter, 0, 0);
    GtkTextIter cursor;
    gtk_text_buffer_get_iter_at_mark(ed->buffer, &cursor,
                                     gtk_text_buffer_get_insert(ed->buffer));
    gint cursor_line = gtk_text_iter_get_line(&cursor);
    gint last_line = -1;

    while (TRUE) {
        gint line = gtk_text_iter_get_line(&iter);
        GdkRectangle rect;
        gtk_text_view_get_iter_location(GTK_TEXT_VIEW(ed->view), &iter, &rect);
        gint wx = 0, wy = 0;
        gtk_text_view_buffer_to_window_coords(GTK_TEXT_VIEW(ed->view),
                                              GTK_TEXT_WINDOW_TEXT,
                                              rect.x, rect.y, &wx, &wy);
        if (wy > alloc.height)
            break;
        if (line != last_line) {
            if (line == cursor_line && ed->app->config->highlight_current_line) {
                GdkRGBA hl;
                gdk_rgba_parse(&hl, theme->line);
                cairo_set_source_rgba(cr, hl.red, hl.green, hl.blue, 0.55);
                cairo_rectangle(cr, 0, wy, ed->gutter_width - 1, rect.height);
                cairo_fill(cr);
            }
            gchar num[24];
            g_snprintf(num, sizeof(num), "%d", line + 1);
            pango_layout_set_text(layout, num, -1);
            gint tw = 0, th = 0;
            pango_layout_get_pixel_size(layout, &tw, &th);
            GdkRGBA fg;
            gdk_rgba_parse(&fg, line == cursor_line ? theme->accent : theme->gutter_fg);
            cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, fg.alpha);
            cairo_move_to(cr, ed->gutter_width - 9 - tw,
                          wy + (rect.height - th) / 2.0);
            pango_cairo_show_layout(cr, layout);
            last_line = line;
        }
        if (!gtk_text_view_forward_display_line(GTK_TEXT_VIEW(ed->view), &iter))
            break;
        if (gtk_text_iter_is_end(&iter))
            break;
    }
    g_object_unref(layout);
    return TRUE;
}

static void on_vadj_changed(GtkAdjustment *adj, gpointer data)
{
    LcEditor *ed = data;
    gutter_queue_draw(ed);
}

static void on_view_realize(GtkWidget *widget, gpointer data)
{
    LcEditor *ed = data;
    if (ed->realized)
        return;
    ed->realized = TRUE;
    GtkAdjustment *v = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(ed->view));
    if (v)
        g_signal_connect(v, "value-changed", G_CALLBACK(on_vadj_changed), ed);
    update_gutter_width(ed);
    gutter_queue_draw(ed);
}

static gint measure_char_width(LcEditor *ed)
{
    PangoLayout *l = gtk_widget_create_pango_layout(ed->view, "0");
    pango_layout_set_font_description(l, ed->font);
    gint w = 8, h = 16;
    pango_layout_get_pixel_size(l, &w, &h);
    g_object_unref(l);
    ed->char_width = MAX(4, w);
    ed->char_height = MAX(8, h);
    return ed->char_width;
}

static void update_gutter_width(LcEditor *ed)
{
    if (!ed->gutter)
        return;
    if (!ed->app->config->line_numbers) {
        gtk_widget_set_size_request(ed->gutter, 0, -1);
        gtk_widget_set_visible(ed->gutter, FALSE);
        ed->gutter_width = 0;
        return;
    }
    gtk_widget_set_visible(ed->gutter, TRUE);
    gint lines = gtk_text_buffer_get_line_count(ed->buffer);
    gint digits = 1;
    while (lines >= 10) {
        digits++;
        lines /= 10;
    }
    if (digits < 3)
        digits = 3;
    gint cw = ed->char_width > 0 ? ed->char_width : measure_char_width(ed);
    gint width = digits * cw + 20;
    if (width != ed->gutter_width) {
        ed->gutter_width = width;
        gtk_widget_set_size_request(ed->gutter, width, -1);
    }
}

void lc_editor_apply_settings(LcEditor *ed)
{
    LcConfig *cfg = ed->app->config;
    if (ed->font)
        pango_font_description_free(ed->font);
    ed->font = pango_font_description_new();
    pango_font_description_set_family(ed->font,
        cfg->font_family && *cfg->font_family ? cfg->font_family : "Monospace");
    pango_font_description_set_size(ed->font, cfg->font_size * PANGO_SCALE);
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    gtk_widget_override_font(ed->view, ed->font);
    G_GNUC_END_IGNORE_DEPRECATIONS

    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(ed->view), TRUE);
    gtk_text_view_set_overwrite(GTK_TEXT_VIEW(ed->view), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(ed->view),
        cfg->word_wrap ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(ed->view), 10);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(ed->view), 16);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(ed->view), 6);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(ed->view), 6);

    measure_char_width(ed);
    update_gutter_width(ed);
    update_current_line(ed);
    gutter_queue_draw(ed);
}

void lc_editor_apply_theme(LcEditor *ed)
{
    if (!ed)
        return;
    lc_syntax_ensure_tags(ed->buffer, ed->app->theme);
    lc_editor_refresh_highlight(ed);
    gutter_queue_draw(ed);
}

static void update_current_line(LcEditor *ed)
{
    gboolean was = ed->highlighting;
    ed->highlighting = TRUE;
    GtkTextIter a, z;
    gtk_text_buffer_get_bounds(ed->buffer, &a, &z);
    gtk_text_buffer_remove_tag_by_name(ed->buffer, "lc-line", &a, &z);
    if (!ed->app->config->highlight_current_line) {
        gtk_text_buffer_set_modified(ed->buffer, ed->modified);
        ed->highlighting = was;
        return;
    }
    GtkTextIter it;
    gtk_text_buffer_get_iter_at_mark(ed->buffer, &it,
                                     gtk_text_buffer_get_insert(ed->buffer));
    GtkTextIter ls = it, le = it;
    gtk_text_iter_set_line_offset(&ls, 0);
    if (!gtk_text_iter_ends_line(&le))
        gtk_text_iter_forward_to_line_end(&le);
    gtk_text_buffer_apply_tag_by_name(ed->buffer, "lc-line", &ls, &le);
    gtk_text_buffer_set_modified(ed->buffer, ed->modified);
    ed->highlighting = was;
}

static void schedule_highlight(LcEditor *ed);
static void schedule_autosave(LcEditor *ed);

static void on_buffer_changed(GtkTextBuffer *buffer, gpointer data)
{
    LcEditor *ed = data;
    if (ed->loading || ed->highlighting)
        return;
    ed->modified = TRUE;
    ed->lsp_version++;
    gtk_text_buffer_set_modified(buffer, TRUE);
    lc_app_on_editor_changed(ed->app, ed);
    schedule_highlight(ed);
    schedule_autosave(ed);
    update_gutter_width(ed);
    gutter_queue_draw(ed);
}

static void on_mark_set(GtkTextBuffer *buffer, GtkTextIter *location,
                        GtkTextMark *mark, gpointer data)
{
    LcEditor *ed = data;
    if (g_strcmp0(gtk_text_mark_get_name(mark), "insert") != 0)
        return;
    gint line = gtk_text_iter_get_line(location);
    if (line != ed->last_cursor_line) {
        ed->last_cursor_line = line;
        update_current_line(ed);
        gutter_queue_draw(ed);
    }
    lc_app_on_editor_cursor(ed->app, ed);
}

static gboolean highlight_cb(gpointer data)
{
    LcEditor *ed = data;
    ed->highlight_timeout = 0;
    ed->highlighting = TRUE;
    lc_syntax_highlight(ed->buffer, ed->language, ed->app->theme);
    ed->highlighting = FALSE;
    update_current_line(ed);
    gutter_queue_draw(ed);
    return G_SOURCE_REMOVE;
}

static void schedule_highlight(LcEditor *ed)
{
    if (ed->highlight_timeout)
        g_source_remove(ed->highlight_timeout);
    ed->highlight_timeout = g_timeout_add(130, highlight_cb, ed);
}

static gboolean autosave_cb(gpointer data)
{
    LcEditor *ed = data;
    ed->autosave_timeout = 0;
    if (!ed->modified || !ed->path || ed->autosave_suspended)
        return G_SOURCE_REMOVE;
    GError *err = NULL;
    if (lc_editor_save(ed, NULL, &err)) {
        gchar *base = g_path_get_basename(ed->path);
        lc_app_status(ed->app, "Salvo automaticamente %s", base);
        g_free(base);
    } else {
        lc_app_status(ed->app, "Falha no autosave: %s", err ? err->message : "erro desconhecido");
        g_clear_error(&err);
    }
    return G_SOURCE_REMOVE;
}

static void schedule_autosave(LcEditor *ed)
{
    if (ed->autosave_timeout)
        g_source_remove(ed->autosave_timeout);
    ed->autosave_timeout = 0;
    if (ed->app->config->autosave && ed->path && !ed->autosave_suspended)
        ed->autosave_timeout = g_timeout_add(ed->app->config->autosave_delay,
                                             autosave_cb, ed);
}

static void insert_indent(LcEditor *ed)
{
    GtkTextIter it;
    gtk_text_buffer_get_iter_at_mark(ed->buffer, &it,
                                     gtk_text_buffer_get_insert(ed->buffer));
    if (gtk_text_buffer_get_has_selection(ed->buffer)) {
        gtk_text_buffer_delete_selection(ed->buffer, TRUE, TRUE);
        gtk_text_buffer_get_iter_at_mark(ed->buffer, &it,
                                         gtk_text_buffer_get_insert(ed->buffer));
    }
    GtkTextIter ls = it;
    gtk_text_iter_set_line_offset(&ls, 0);
    gchar *prefix = gtk_text_buffer_get_text(ed->buffer, &ls, &it, FALSE);
    GString *indent = g_string_new(NULL);
    for (const gchar *p = prefix; *p; p++) {
        if (*p == ' ' || *p == '\t')
            g_string_append_c(indent, *p);
        else
            break;
    }
    gboolean extra = FALSE;
    for (gint i = (gint)strlen(prefix) - 1; i >= 0; i--) {
        if (prefix[i] == ' ' || prefix[i] == '\t')
            continue;
        extra = strchr("{[(::", prefix[i]) != NULL;
        break;
    }
    GString *ins = g_string_new("\n");
    g_string_append(ins, indent->str);
    if (extra) {
        for (guint i = 0; i < ed->app->config->tab_width; i++)
            g_string_append_c(ins, ' ');
    }
    gtk_text_buffer_begin_user_action(ed->buffer);
    gtk_text_buffer_insert_at_cursor(ed->buffer, ins->str, -1);
    gtk_text_buffer_end_user_action(ed->buffer);
    g_string_free(ins, TRUE);
    g_string_free(indent, TRUE);
    g_free(prefix);
}

static void indent_selection(LcEditor *ed, gboolean add)
{
    GtkTextIter a, z;
    if (gtk_text_buffer_get_has_selection(ed->buffer))
        gtk_text_buffer_get_selection_bounds(ed->buffer, &a, &z);
    else {
        gtk_text_buffer_get_iter_at_mark(ed->buffer, &a,
                                         gtk_text_buffer_get_insert(ed->buffer));
        z = a;
    }
    gint start = gtk_text_iter_get_line(&a);
    gint end = gtk_text_iter_get_line(&z);
    if (gtk_text_buffer_get_has_selection(ed->buffer) &&
        gtk_text_iter_get_line_offset(&z) == 0 &&
        gtk_text_iter_compare(&z, &a) > 0 && end > start)
        end--;
    guint tw = ed->app->config->tab_width;
    gtk_text_buffer_begin_user_action(ed->buffer);
    for (gint line = end; line >= start; line--) {
        GtkTextIter it;
        gtk_text_buffer_get_iter_at_line(ed->buffer, &it, line);
        if (add) {
            gchar *spaces = g_strnfill(tw, ' ');
            gtk_text_buffer_insert(ed->buffer, &it, spaces, -1);
            g_free(spaces);
        } else {
            for (guint i = 0; i < tw; i++) {
                GtkTextIter next = it;
                if (!gtk_text_iter_forward_char(&next))
                    break;
                gunichar c = gtk_text_iter_get_char(&it);
                if (c != ' ' && c != '\t')
                    break;
                gtk_text_buffer_delete(ed->buffer, &it, &next);
            }
        }
    }
    gtk_text_buffer_end_user_action(ed->buffer);
}

static void insert_tab(LcEditor *ed)
{
    if (gtk_text_buffer_get_has_selection(ed->buffer)) {
        indent_selection(ed, TRUE);
        return;
    }
    GtkTextIter it;
    gtk_text_buffer_get_iter_at_mark(ed->buffer, &it,
                                     gtk_text_buffer_get_insert(ed->buffer));
    gint col = gtk_text_iter_get_line_offset(&it);
    guint tw = ed->app->config->tab_width;
    gint n = (gint)tw - (col % (gint)tw);
    gchar *spaces = g_strnfill(n, ' ');
    gtk_text_buffer_insert_at_cursor(ed->buffer, spaces, -1);
    g_free(spaces);
}

static gboolean auto_close_char(LcEditor *ed, gunichar c)
{
    gchar open = 0, close = 0;
    switch (c) {
    case '(': open = '('; close = ')'; break;
    case '[': open = '['; close = ']'; break;
    case '{': open = '{'; close = '}'; break;
    case '"': open = '"'; close = '"'; break;
    case '\'': open = '\''; close = '\''; break;
    case '`': open = '`'; close = '`'; break;
    default: return FALSE;
    }
    GtkTextIter it;
    gtk_text_buffer_get_iter_at_mark(ed->buffer, &it,
                                     gtk_text_buffer_get_insert(ed->buffer));
    gunichar next = gtk_text_iter_get_char(&it);
    if (next == (gunichar)close) {
        GtkTextIter after = it;
        gtk_text_iter_forward_char(&after);
        gtk_text_buffer_place_cursor(ed->buffer, &after);
        return TRUE;
    }
    if (gtk_text_buffer_get_has_selection(ed->buffer))
        return FALSE;
    gchar ins[3] = { open, close, 0 };
    gtk_text_buffer_insert_at_cursor(ed->buffer, ins, 2);
    GtkTextIter back;
    gtk_text_buffer_get_iter_at_mark(ed->buffer, &back,
                                     gtk_text_buffer_get_insert(ed->buffer));
    gtk_text_iter_backward_char(&back);
    gtk_text_buffer_place_cursor(ed->buffer, &back);
    return TRUE;
}

/* ---- modo Vim (navegação e comandos básicos) ---- */

static gboolean vim_active(LcEditor *ed)
{
    return ed->app->config->vim_mode;
}

static void vim_set_insert(LcEditor *ed, gboolean insert)
{
    ed->vim_insert = insert;
    ed->vim_operator = 0;
    lc_app_update_status(ed->app);
}

static void vim_iter(LcEditor *ed, GtkTextIter *it)
{
    gtk_text_buffer_get_iter_at_mark(ed->buffer, it,
                                     gtk_text_buffer_get_insert(ed->buffer));
}

static void vim_go(LcEditor *ed, GtkTextIter *it)
{
    gtk_text_buffer_place_cursor(ed->buffer, it);
    gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(ed->view),
                                 gtk_text_buffer_get_insert(ed->buffer),
                                 0.0, FALSE, 0.0, 0.0);
    ed->vim_desired_col = gtk_text_iter_get_line_offset(it);
}

static void vim_move_chars(LcEditor *ed, gint amount)
{
    GtkTextIter it;
    vim_iter(ed, &it);
    if (amount > 0) {
        for (gint i = 0; i < amount; i++)
            if (!gtk_text_iter_forward_char(&it))
                break;
    } else {
        for (gint i = 0; i > amount; i--)
            if (!gtk_text_iter_backward_char(&it))
                break;
    }
    vim_go(ed, &it);
}

static void vim_move_vertical(LcEditor *ed, gint delta)
{
    GtkTextIter it;
    vim_iter(ed, &it);
    gint line = gtk_text_iter_get_line(&it);
    gint last = gtk_text_buffer_get_line_count(ed->buffer) - 1;
    gint target = CLAMP(line + delta, 0, last);
    gtk_text_buffer_get_iter_at_line(ed->buffer, &it, target);
    gint offset = 0;
    GtkTextIter end = it;
    gtk_text_iter_forward_to_line_end(&end);
    offset = gtk_text_iter_get_line_offset(&end);
    gtk_text_iter_set_line_offset(&it, MIN(ed->vim_desired_col, offset));
    gint desired = ed->vim_desired_col;
    vim_go(ed, &it);
    ed->vim_desired_col = desired;
}

static void vim_line_bounds(LcEditor *ed, GtkTextIter *start, GtkTextIter *end,
                            gboolean with_newline)
{
    vim_iter(ed, start);
    gtk_text_iter_set_line_offset(start, 0);
    *end = *start;
    gtk_text_iter_forward_to_line_end(end);
    if (with_newline && !gtk_text_iter_is_end(end))
        gtk_text_iter_forward_char(end);
}

static void vim_delete_range(LcEditor *ed, GtkTextIter *start, GtkTextIter *end)
{
    gtk_text_buffer_delete(ed->buffer, start, end);
    vim_go(ed, start);
}

static void vim_delete_line(LcEditor *ed)
{
    GtkTextIter start, end;
    vim_line_bounds(ed, &start, &end, TRUE);
    vim_delete_range(ed, &start, &end);
}

static gchar *vim_indent_of_line(LcEditor *ed, GtkTextIter *it)
{
    GtkTextIter start = *it;
    gtk_text_iter_set_line_offset(&start, 0);
    GtkTextIter end = start;
    gunichar c;
    while ((c = gtk_text_iter_get_char(&end)) == ' ' || c == '\t')
        gtk_text_iter_forward_char(&end);
    return gtk_text_buffer_get_text(ed->buffer, &start, &end, FALSE);
}

static void vim_yank_line(LcEditor *ed)
{
    GtkTextIter start, end;
    vim_line_bounds(ed, &start, &end, FALSE);
    g_free(ed->vim_yank);
    ed->vim_yank = gtk_text_buffer_get_text(ed->buffer, &start, &end, FALSE);
}

static void vim_paste_line(LcEditor *ed, gboolean before)
{
    if (!ed->vim_yank)
        return;
    GtkTextIter pos;
    vim_iter(ed, &pos);
    gtk_text_iter_set_line_offset(&pos, 0);
    if (!before)
        gtk_text_iter_forward_line(&pos);
    gchar *text = g_strdup_printf("%s\n", ed->vim_yank);
    gint offset = gtk_text_iter_get_offset(&pos);
    gtk_text_buffer_insert(ed->buffer, &pos, text, -1);
    g_free(text);
    gtk_text_buffer_get_iter_at_offset(ed->buffer, &pos, offset);
    vim_go(ed, &pos);
}

static void vim_open_line(LcEditor *ed, gboolean below)
{
    GtkTextIter start, end;
    vim_line_bounds(ed, &start, &end, FALSE);
    gchar *indent = vim_indent_of_line(ed, &start);
    gint offset = gtk_text_iter_get_offset(below ? &end : &start);
    GtkTextIter at;
    gtk_text_buffer_insert(ed->buffer, below ? &end : &start, "\n", 1);
    gtk_text_buffer_get_iter_at_offset(ed->buffer, &at,
                                       below ? offset + 1 : offset);
    gtk_text_buffer_insert(ed->buffer, &at, indent, -1);
    gtk_text_buffer_place_cursor(ed->buffer, &at);
    vim_go(ed, &at);
    g_free(indent);
    vim_set_insert(ed, TRUE);
}

static void vim_delete_word(LcEditor *ed)
{
    GtkTextIter start, end;
    vim_iter(ed, &start);
    end = start;
    gunichar c = gtk_text_iter_get_char(&end);
    gboolean word = g_ascii_isalnum((gchar)c) || c == '_';
    if (word) {
        while ((c = gtk_text_iter_get_char(&end)) &&
               (g_ascii_isalnum((gchar)c) || c == '_'))
            gtk_text_iter_forward_char(&end);
        while ((c = gtk_text_iter_get_char(&end)) && (c == ' ' || c == '\t'))
            gtk_text_iter_forward_char(&end);
    } else {
        while ((c = gtk_text_iter_get_char(&end)) && c != ' ' && c != '\t' && c != '\n')
            gtk_text_iter_forward_char(&end);
        while ((c = gtk_text_iter_get_char(&end)) && (c == ' ' || c == '\t'))
            gtk_text_iter_forward_char(&end);
    }
    vim_delete_range(ed, &start, &end);
}

static void vim_change_line(LcEditor *ed)
{
    GtkTextIter start, end;
    vim_line_bounds(ed, &start, &end, FALSE);
    gchar *indent = vim_indent_of_line(ed, &start);
    gint offset = gtk_text_iter_get_offset(&start);
    gtk_text_buffer_delete(ed->buffer, &start, &end);
    gtk_text_buffer_get_iter_at_offset(ed->buffer, &start, offset);
    gtk_text_buffer_insert(ed->buffer, &start, indent, -1);
    gtk_text_buffer_place_cursor(ed->buffer, &start);
    vim_go(ed, &start);
    g_free(indent);
    vim_set_insert(ed, TRUE);
}

static void vim_move_word(LcEditor *ed, gboolean forward)
{
    GtkTextIter it;
    vim_iter(ed, &it);
    gunichar c;
    if (forward) {
        gint before = gtk_text_iter_get_offset(&it);
        while ((c = gtk_text_iter_get_char(&it)) &&
               (g_ascii_isalnum((gchar)c) || c == '_'))
            gtk_text_iter_forward_char(&it);
        while ((c = gtk_text_iter_get_char(&it)) && (c == ' ' || c == '\t'))
            gtk_text_iter_forward_char(&it);
        if (c == '\n')
            gtk_text_iter_forward_char(&it);
        if (gtk_text_iter_get_offset(&it) == before && !gtk_text_iter_is_end(&it))
            gtk_text_iter_forward_char(&it);
    } else {
        GtkTextIter start = it;
        while (gtk_text_iter_backward_char(&start)) {
            c = gtk_text_iter_get_char(&start);
            if (c != ' ' && c != '\t' && c != '\n') {
                gtk_text_iter_forward_char(&start);
                break;
            }
        }
        GtkTextIter word = start;
        while (gtk_text_iter_backward_char(&word)) {
            c = gtk_text_iter_get_char(&word);
            if (c == ' ' || c == '\t' || c == '\n') {
                gtk_text_iter_forward_char(&word);
                break;
            }
        }
        it = word;
    }
    vim_go(ed, &it);
}

static gboolean vim_normal_key(LcEditor *ed, GdkEventKey *event)
{
    guint key = event->keyval;
    gchar op = ed->vim_operator;
    ed->vim_operator = 0;

    if (op) {
        switch (key) {
        case GDK_KEY_d:
            if (op == 'd') vim_delete_line(ed);
            return TRUE;
        case GDK_KEY_c:
            if (op == 'c') vim_change_line(ed);
            return TRUE;
        case GDK_KEY_y:
            if (op == 'y') vim_yank_line(ed);
            return TRUE;
        case GDK_KEY_w:
            if (op == 'd') vim_delete_word(ed);
            else if (op == 'c') { vim_delete_word(ed); vim_set_insert(ed, TRUE); }
            else if (op == 'y') {
                GtkTextIter a, z;
                vim_iter(ed, &a); z = a;
                gunichar c;
                while ((c = gtk_text_iter_get_char(&z)) &&
                       (g_ascii_isalnum((gchar)c) || c == '_'))
                    gtk_text_iter_forward_char(&z);
                while ((c = gtk_text_iter_get_char(&z)) && (c == ' ' || c == '\t'))
                    gtk_text_iter_forward_char(&z);
                g_free(ed->vim_yank);
                ed->vim_yank = gtk_text_buffer_get_text(ed->buffer, &a, &z, FALSE);
            }
            return TRUE;
        case GDK_KEY_dollar: {
            GtkTextIter a, z;
            vim_iter(ed, &a); z = a;
            gtk_text_iter_forward_to_line_end(&z);
            if (op == 'd') vim_delete_range(ed, &a, &z);
            else if (op == 'c') { vim_delete_range(ed, &a, &z); vim_set_insert(ed, TRUE); }
            return TRUE;
        }
        case GDK_KEY_0: {
            GtkTextIter a, z;
            vim_iter(ed, &a); z = a;
            gtk_text_iter_set_line_offset(&z, 0);
            if (op == 'd') vim_delete_range(ed, &z, &a);
            else if (op == 'c') { vim_delete_range(ed, &z, &a); vim_set_insert(ed, TRUE); }
            return TRUE;
        }
        case GDK_KEY_h:
        case GDK_KEY_l: {
            GtkTextIter a, z;
            vim_iter(ed, &a); z = a;
            if (key == GDK_KEY_h) {
                if (gtk_text_iter_starts_line(&a))
                    return TRUE;
                gtk_text_iter_backward_char(&z);
            } else {
                if (gtk_text_iter_ends_line(&a))
                    return TRUE;
                gtk_text_iter_forward_char(&z);
            }
            GtkTextIter first = a, second = z;
            if (gtk_text_iter_compare(&first, &second) > 0) {
                first = z; second = a;
            }
            if (op == 'd') vim_delete_range(ed, &first, &second);
            else if (op == 'c') { vim_delete_range(ed, &first, &second); vim_set_insert(ed, TRUE); }
            return TRUE;
        }
        default:
            return TRUE;
        }
    }

    switch (key) {
    case GDK_KEY_h: vim_move_chars(ed, -1); return TRUE;
    case GDK_KEY_l: vim_move_chars(ed, 1); return TRUE;
    case GDK_KEY_j: vim_move_vertical(ed, 1); return TRUE;
    case GDK_KEY_k: vim_move_vertical(ed, -1); return TRUE;
    case GDK_KEY_w: vim_move_word(ed, TRUE); return TRUE;
    case GDK_KEY_b: vim_move_word(ed, FALSE); return TRUE;
    case GDK_KEY_0: {
        GtkTextIter it; vim_iter(ed, &it);
        gtk_text_iter_set_line_offset(&it, 0);
        vim_go(ed, &it); return TRUE;
    }
    case GDK_KEY_asciicircum: {
        GtkTextIter it; vim_iter(ed, &it);
        gtk_text_iter_set_line_offset(&it, 0);
        gunichar c;
        while ((c = gtk_text_iter_get_char(&it)) == ' ' || c == '\t')
            gtk_text_iter_forward_char(&it);
        vim_go(ed, &it); return TRUE;
    }
    case GDK_KEY_dollar: {
        GtkTextIter it; vim_iter(ed, &it);
        gtk_text_iter_forward_to_line_end(&it);
        vim_go(ed, &it); return TRUE;
    }
    case GDK_KEY_i: vim_set_insert(ed, TRUE); return TRUE;
    case GDK_KEY_a: vim_move_chars(ed, 1); vim_set_insert(ed, TRUE); return TRUE;
    case GDK_KEY_I: {
        GtkTextIter it; vim_iter(ed, &it);
        gtk_text_iter_set_line_offset(&it, 0);
        gunichar c;
        while ((c = gtk_text_iter_get_char(&it)) == ' ' || c == '\t')
            gtk_text_iter_forward_char(&it);
        vim_go(ed, &it); vim_set_insert(ed, TRUE); return TRUE;
    }
    case GDK_KEY_A: {
        GtkTextIter it; vim_iter(ed, &it);
        gtk_text_iter_forward_to_line_end(&it);
        vim_go(ed, &it); vim_set_insert(ed, TRUE); return TRUE;
    }
    case GDK_KEY_o: vim_open_line(ed, TRUE); return TRUE;
    case GDK_KEY_O: vim_open_line(ed, FALSE); return TRUE;
    case GDK_KEY_x: {
        GtkTextIter a, z;
        vim_iter(ed, &a);
        if (gtk_text_iter_ends_line(&a))
            return TRUE;
        z = a;
        gtk_text_iter_forward_char(&z);
        vim_delete_range(ed, &a, &z); return TRUE;
    }
    case GDK_KEY_d: ed->vim_operator = 'd'; return TRUE;
    case GDK_KEY_c: ed->vim_operator = 'c'; return TRUE;
    case GDK_KEY_y: ed->vim_operator = 'y'; return TRUE;
    case GDK_KEY_p: vim_paste_line(ed, FALSE); return TRUE;
    case GDK_KEY_P: vim_paste_line(ed, TRUE); return TRUE;
    default:
        return TRUE;
    }
}

static gboolean on_key_press(GtkWidget *widget, GdkEventKey *event, gpointer data)
{
    LcEditor *ed = data;
    gboolean ctrl = (event->state & GDK_CONTROL_MASK) != 0;
    gboolean alt = (event->state & GDK_MOD1_MASK) != 0;

    if (ctrl && (event->keyval == GDK_KEY_slash || event->keyval == GDK_KEY_question)) {
        lc_editor_toggle_comment(ed);
        return TRUE;
    }
    if (vim_active(ed)) {
        if (event->keyval == GDK_KEY_Escape ||
            (ctrl && event->keyval == GDK_KEY_bracketleft)) {
            vim_set_insert(ed, FALSE);
            return TRUE;
        }
        if (!ed->vim_insert && !ctrl && !alt)
            return vim_normal_key(ed, event);
    }
    if (event->keyval == GDK_KEY_Tab || event->keyval == GDK_KEY_ISO_Left_Tab) {
        if (event->keyval == GDK_KEY_ISO_Left_Tab || (event->state & GDK_SHIFT_MASK))
            indent_selection(ed, FALSE);
        else
            insert_tab(ed);
        return TRUE;
    }
    if (!ctrl && !alt && (event->keyval == GDK_KEY_Return || event->keyval == GDK_KEY_KP_Enter)) {
        if (ed->app->config->auto_indent) {
            insert_indent(ed);
            return TRUE;
        }
        return FALSE;
    }
    if (!ctrl && !alt && ed->app->config->auto_close) {
        gunichar c = gdk_keyval_to_unicode(event->keyval);
        if (c && auto_close_char(ed, c))
            return TRUE;
    }
    return FALSE;
}

static void on_focus_in(GtkWidget *widget, GdkEventFocus *event, gpointer data)
{
    LcEditor *ed = data;
    lc_app_on_editor_focus(ed->app, ed);
}

LcEditor *lc_editor_new(LcApp *app, const gchar *path)
{
    LcEditor *ed = g_new0(LcEditor, 1);
    ed->app = app;
    ed->language = g_strdup("plain");
    ed->lsp_version = 1;
    ed->last_cursor_line = -1;

    ed->container = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    ed->gutter = gtk_drawing_area_new();
    gtk_widget_set_size_request(ed->gutter, 44, -1);
    g_signal_connect(ed->gutter, "draw", G_CALLBACK(on_gutter_draw), ed);
    gtk_box_pack_start(GTK_BOX(ed->container), ed->gutter, FALSE, FALSE, 0);

    ed->scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(ed->scrolled),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(ed->scrolled),
                                        GTK_SHADOW_NONE);
    lc_gtk_add_css_class(ed->scrolled, "lc-editor-scroll");
    gtk_box_pack_start(GTK_BOX(ed->container), ed->scrolled, TRUE, TRUE, 0);

    ed->view = gtk_text_view_new();
    gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(ed->view), FALSE);
    gtk_text_view_set_pixels_above_lines(GTK_TEXT_VIEW(ed->view), 1);
    gtk_text_view_set_pixels_below_lines(GTK_TEXT_VIEW(ed->view), 1);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(ed->view), TRUE);
    lc_gtk_add_css_class(ed->view, "lc-editor");
    gtk_container_add(GTK_CONTAINER(ed->scrolled), ed->view);
    ed->buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(ed->view));

    lc_syntax_ensure_tags(ed->buffer, app->theme);
    lc_editor_apply_settings(ed);

    ed->loading = TRUE;
    if (path && *path) {
        gsize len = 0;
        GError *err = NULL;
        gchar *data = lc_file_read(path, &len, &err);
        if (!data) {
            lc_app_status(app, "Não foi possível abrir %s: %s", path, err ? err->message : "error");
            g_clear_error(&err);
            ed->loading = FALSE;
            gtk_widget_destroy(ed->container);
            lc_editor_free(ed);
            return NULL;
        }
        gchar *valid = NULL;
        if (!g_utf8_validate(data, (gssize)len, NULL))
            valid = g_utf8_make_valid(data, (gssize)len);
        gtk_text_buffer_set_text(ed->buffer, valid ? valid : data,
                                 valid ? (gint)strlen(valid) : (gint)len);
        g_free(valid);
        g_free(data);
        ed->path = g_canonicalize_filename(path, NULL);
        g_free(ed->language);
        ed->language = g_strdup(lc_language_from_path(ed->path));
    } else {
        gtk_text_buffer_set_text(ed->buffer, "", 0);
    }
    ed->loading = FALSE;
    ed->modified = FALSE;
    gtk_text_buffer_set_modified(ed->buffer, FALSE);

    g_signal_connect(ed->buffer, "changed", G_CALLBACK(on_buffer_changed), ed);
    g_signal_connect(ed->buffer, "mark-set", G_CALLBACK(on_mark_set), ed);
    g_signal_connect(ed->view, "key-press-event", G_CALLBACK(on_key_press), ed);
    g_signal_connect(ed->view, "focus-in-event", G_CALLBACK(on_focus_in), ed);
    g_signal_connect(ed->view, "realize", G_CALLBACK(on_view_realize), ed);

    ed->highlighting = TRUE;
    lc_syntax_highlight(ed->buffer, ed->language, app->theme);
    ed->highlighting = FALSE;
    update_current_line(ed);
    update_gutter_width(ed);
    return ed;
}

gboolean lc_editor_vim_active(LcEditor *ed)
{
    return ed && vim_active(ed);
}

gboolean lc_editor_vim_insert(LcEditor *ed)
{
    return ed && vim_active(ed) && ed->vim_insert;
}

void lc_editor_vim_set_insert(LcEditor *ed, gboolean insert)
{
    if (ed && vim_active(ed))
        vim_set_insert(ed, insert);
}

void lc_editor_vim_sync(LcEditor *ed)
{
    if (!ed)
        return;
    ed->vim_operator = 0;
    ed->vim_insert = vim_active(ed) ? FALSE : TRUE;
    lc_app_update_status(ed->app);
}

void lc_editor_free(LcEditor *ed)
{
    if (!ed)
        return;
    g_free(ed->vim_yank);
    if (ed->highlight_timeout)
        g_source_remove(ed->highlight_timeout);
    if (ed->autosave_timeout)
        g_source_remove(ed->autosave_timeout);
    if (ed->font)
        pango_font_description_free(ed->font);
    g_free(ed->path);
    g_free(ed->language);
    g_free(ed->search_text);
    g_free(ed);
}

GtkWidget *lc_editor_widget(LcEditor *ed) { return ed ? ed->container : NULL; }
GtkWidget *lc_editor_view(LcEditor *ed) { return ed ? ed->view : NULL; }
GtkTextBuffer *lc_editor_buffer(LcEditor *ed) { return ed ? ed->buffer : NULL; }
const gchar *lc_editor_path(LcEditor *ed) { return ed ? ed->path : NULL; }
const gchar *lc_editor_language(LcEditor *ed) { return ed ? ed->language : "plain"; }

const gchar *lc_editor_display_name(LcEditor *ed)
{
    if (!ed)
        return "LightCode";
    if (!ed->path)
        return "Sem título";
    const gchar *base = strrchr(ed->path, '/');
    return base ? base + 1 : ed->path;
}

const gchar *lc_editor_language_name(LcEditor *ed)
{
    return ed ? lc_language_name(ed->language) : "Texto simples";
}

gboolean lc_editor_is_modified(LcEditor *ed) { return ed && ed->modified; }

gchar *lc_editor_get_text(LcEditor *ed)
{
    if (!ed)
        return NULL;
    GtkTextIter a, z;
    gtk_text_buffer_get_bounds(ed->buffer, &a, &z);
    return gtk_text_buffer_get_text(ed->buffer, &a, &z, FALSE);
}

void lc_editor_set_text(LcEditor *ed, const gchar *text)
{
    if (!ed)
        return;
    ed->loading = TRUE;
    gtk_text_buffer_set_text(ed->buffer, text ? text : "", -1);
    ed->loading = FALSE;
    ed->modified = TRUE;
    gtk_text_buffer_set_modified(ed->buffer, TRUE);
    lc_editor_refresh_highlight(ed);
    lc_app_update_tab(ed->app, ed);
    lc_app_update_status(ed->app);
}

void lc_editor_insert(LcEditor *ed, const gchar *text)
{
    if (ed && text)
        gtk_text_buffer_insert_at_cursor(ed->buffer, text, -1);
}

void lc_editor_set_language(LcEditor *ed, const gchar *language)
{
    if (!ed)
        return;
    g_free(ed->language);
    ed->language = g_strdup(language && *language ? language : "plain");
    lc_editor_refresh_highlight(ed);
}

void lc_editor_set_path(LcEditor *ed, const gchar *path)
{
    if (!ed)
        return;
    g_free(ed->path);
    ed->path = path ? g_canonicalize_filename(path, NULL) : NULL;
    g_free(ed->language);
    ed->language = g_strdup(lc_language_from_path(ed->path));
    lc_editor_refresh_highlight(ed);
    lc_app_update_tab(ed->app, ed);
    lc_app_update_status(ed->app);
}

void lc_editor_refresh_highlight(LcEditor *ed)
{
    if (!ed)
        return;
    if (ed->highlight_timeout) {
        g_source_remove(ed->highlight_timeout);
        ed->highlight_timeout = 0;
    }
    ed->highlighting = TRUE;
    lc_syntax_highlight(ed->buffer, ed->language, ed->app->theme);
    ed->highlighting = FALSE;
    update_current_line(ed);
    gutter_queue_draw(ed);
}

static gsize editor_text_bytes(GtkTextBuffer *buffer)
{
    GtkTextIter it;
    gchar utf8[8];
    gsize len = 0;
    gtk_text_buffer_get_start_iter(buffer, &it);
    do {
        len += (gsize)g_unichar_to_utf8(gtk_text_iter_get_char(&it), utf8);
    } while (gtk_text_iter_forward_char(&it));
    return len;
}

gboolean lc_editor_save(LcEditor *ed, const gchar *path, GError **error)
{
    if (!ed) {
        g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "Nenhum editor");
        return FALSE;
    }
    gchar *target = path && *path ? g_canonicalize_filename(path, NULL) : g_strdup(ed->path);
    if (!target) {
        g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "Sem nome de arquivo");
        return FALSE;
    }
    gchar *text = lc_editor_get_text(ed);
    gsize len = editor_text_bytes(ed->buffer);
    gboolean ok = lc_file_write_atomic(target, text, (gssize)len, error);
    g_free(text);
    if (!ok) {
        g_free(target);
        return FALSE;
    }
    if (!ed->path || g_strcmp0(ed->path, target) != 0)
        lc_editor_set_path(ed, target);
    ed->modified = FALSE;
    gtk_text_buffer_set_modified(ed->buffer, FALSE);
    if (ed->autosave_timeout) {
        g_source_remove(ed->autosave_timeout);
        ed->autosave_timeout = 0;
    }
    lc_config_add_recent(ed->app->config, target);
    lc_app_on_editor_saved(ed->app, ed);
    g_free(target);
    return TRUE;
}

void lc_editor_goto_line(LcEditor *ed, guint line, guint col)
{
    if (!ed)
        return;
    GtkTextIter it;
    gint line0 = (gint)line - 1;
    if (line0 < 0)
        line0 = 0;
    if (line0 >= gtk_text_buffer_get_line_count(ed->buffer))
        gtk_text_buffer_get_end_iter(ed->buffer, &it);
    else
        gtk_text_buffer_get_iter_at_line(ed->buffer, &it, line0);
    gint col0 = (gint)col - 1;
    if (col0 < 0)
        col0 = 0;
    gtk_text_iter_set_line_offset(&it, col0);
    gtk_text_buffer_place_cursor(ed->buffer, &it);
    gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(ed->view), &it, 0.15, TRUE, 0.5, 0.5);
    lc_editor_focus(ed);
}

void lc_editor_cursor_position(LcEditor *ed, gint *line, gint *col)
{
    if (!ed) {
        if (line) *line = 1;
        if (col) *col = 1;
        return;
    }
    GtkTextIter it;
    gtk_text_buffer_get_iter_at_mark(ed->buffer, &it,
                                     gtk_text_buffer_get_insert(ed->buffer));
    if (line) *line = gtk_text_iter_get_line(&it) + 1;
    if (col) *col = gtk_text_iter_get_line_offset(&it) + 1;
}

void lc_editor_cursor_lsp_position(LcEditor *ed, gint *line0, gint *col16)
{
    if (!ed) {
        if (line0) *line0 = 0;
        if (col16) *col16 = 0;
        return;
    }
    GtkTextIter it;
    gtk_text_buffer_get_iter_at_mark(ed->buffer, &it,
                                     gtk_text_buffer_get_insert(ed->buffer));
    gint line = gtk_text_iter_get_line(&it);
    GtkTextIter ls = it;
    gtk_text_iter_set_line_offset(&ls, 0);
    gchar *before = gtk_text_buffer_get_text(ed->buffer, &ls, &it, FALSE);
    if (line0) *line0 = line;
    if (col16) *col16 = (gint)lc_utf8_to_utf16_col(before, gtk_text_iter_get_line_offset(&it));
    g_free(before);
}

void lc_editor_position_to_iter(LcEditor *ed, gint line0, gint col16, GtkTextIter *out)
{
    if (!ed || !out)
        return;
    GtkTextIter it;
    if (line0 < 0)
        line0 = 0;
    if (line0 >= gtk_text_buffer_get_line_count(ed->buffer)) {
        gtk_text_buffer_get_end_iter(ed->buffer, &it);
        *out = it;
        return;
    }
    gtk_text_buffer_get_iter_at_line(ed->buffer, &it, line0);
    GtkTextIter le = it;
    gtk_text_iter_forward_to_line_end(&le);
    gchar *line_text = gtk_text_buffer_get_text(ed->buffer, &it, &le, FALSE);
    glong chars = lc_utf16_to_utf8_col(line_text, col16 < 0 ? 0 : col16);
    g_free(line_text);
    gtk_text_iter_set_line_offset(&it, chars);
    *out = it;
}

void lc_editor_focus(LcEditor *ed)
{
    if (ed)
        gtk_widget_grab_focus(ed->view);
}

guint lc_editor_lsp_version(LcEditor *ed) { return ed ? ed->lsp_version : 0; }

void lc_editor_toggle_comment(LcEditor *ed)
{
    if (!ed)
        return;
    const gchar *prefix = lc_language_line_comment(ed->language);
    if (!prefix || !*prefix)
        return;
    GtkTextIter a, z;
    if (gtk_text_buffer_get_has_selection(ed->buffer))
        gtk_text_buffer_get_selection_bounds(ed->buffer, &a, &z);
    else {
        gtk_text_buffer_get_iter_at_mark(ed->buffer, &a,
                                         gtk_text_buffer_get_insert(ed->buffer));
        z = a;
    }
    gint start = gtk_text_iter_get_line(&a);
    gint end = gtk_text_iter_get_line(&z);
    if (gtk_text_buffer_get_has_selection(ed->buffer) &&
        gtk_text_iter_get_line_offset(&z) == 0 &&
        gtk_text_iter_compare(&z, &a) > 0 && end > start)
        end--;
    gsize plen = strlen(prefix);

    gboolean all_commented = TRUE;
    for (gint line = start; line <= end; line++) {
        GtkTextIter it;
        gtk_text_buffer_get_iter_at_line(ed->buffer, &it, line);
        while (!gtk_text_iter_ends_line(&it)) {
            gunichar c = gtk_text_iter_get_char(&it);
            if (c == ' ' || c == '\t') {
                gtk_text_iter_forward_char(&it);
                continue;
            }
            break;
        }
        GtkTextIter probe = it;
        gboolean match = TRUE;
        for (gsize i = 0; i < plen; i++) {
            if (gtk_text_iter_is_end(&probe) || gtk_text_iter_get_char(&probe) != (gunichar)prefix[i]) {
                match = FALSE;
                break;
            }
            gtk_text_iter_forward_char(&probe);
        }
        if (!match)
            all_commented = FALSE;
        if (!match)
            break;
    }

    gtk_text_buffer_begin_user_action(ed->buffer);
    for (gint line = end; line >= start; line--) {
        GtkTextIter it;
        gtk_text_buffer_get_iter_at_line(ed->buffer, &it, line);
        while (!gtk_text_iter_ends_line(&it)) {
            gunichar c = gtk_text_iter_get_char(&it);
            if (c == ' ' || c == '\t')
                gtk_text_iter_forward_char(&it);
            else
                break;
        }
        if (all_commented) {
            GtkTextIter after = it;
            gboolean ok = TRUE;
            for (gsize i = 0; i < plen; i++) {
                if (gtk_text_iter_is_end(&after) ||
                    gtk_text_iter_get_char(&after) != (gunichar)prefix[i]) {
                    ok = FALSE;
                    break;
                }
                gtk_text_iter_forward_char(&after);
            }
            if (ok) {
                gtk_text_buffer_delete(ed->buffer, &it, &after);
                GtkTextIter space = it;
                if (gtk_text_iter_get_char(&space) == ' ') {
                    GtkTextIter next = space;
                    gtk_text_iter_forward_char(&next);
                    gtk_text_buffer_delete(ed->buffer, &space, &next);
                }
            }
        } else {
            gchar *ins = g_strdup_printf("%s ", prefix);
            gtk_text_buffer_insert(ed->buffer, &it, ins, -1);
            g_free(ins);
        }
    }
    gtk_text_buffer_end_user_action(ed->buffer);
}

gint lc_editor_find(LcEditor *ed, const gchar *needle, gboolean forward, gboolean restart)
{
    if (!ed)
        return 0;
    GtkTextIter a, z;
    gtk_text_buffer_get_bounds(ed->buffer, &a, &z);
    gtk_text_buffer_remove_tag_by_name(ed->buffer, "lc-search", &a, &z);
    gtk_text_buffer_remove_tag_by_name(ed->buffer, "lc-search-current", &a, &z);
    if (!needle || !*needle) {
        g_free(ed->search_text);
        ed->search_text = NULL;
        return 0;
    }
    if (g_strcmp0(ed->search_text, needle) != 0) {
        g_free(ed->search_text);
        ed->search_text = g_strdup(needle);
    }

    gint count = 0;
    GtkTextIter it = a;
    while (TRUE) {
        GtkTextIter ms, me;
        if (!gtk_text_iter_forward_search(&it, needle,
                                            GTK_TEXT_SEARCH_CASE_INSENSITIVE, &ms, &me, NULL))
            break;
        if (count < 2000)
            gtk_text_buffer_apply_tag_by_name(ed->buffer, "lc-search", &ms, &me);
        it = me;
        count++;
    }
    gtk_text_buffer_set_modified(ed->buffer, ed->modified);
    if (count == 0)
        return 0;

    GtkTextIter start;
    gboolean has_sel = gtk_text_buffer_get_has_selection(ed->buffer);
    GtkTextIter sel_a, sel_z;
    if (has_sel)
        gtk_text_buffer_get_selection_bounds(ed->buffer, &sel_a, &sel_z);
    if (restart) {
        gtk_text_buffer_get_start_iter(ed->buffer, &start);
    } else if (forward && has_sel) {
        start = sel_z;
    } else if (!forward && has_sel) {
        start = sel_a;
    } else {
        gtk_text_buffer_get_iter_at_mark(ed->buffer, &start,
                                         gtk_text_buffer_get_insert(ed->buffer));
    }

    GtkTextIter ms, me;
    gboolean found = FALSE;
    if (forward) {
        found = gtk_text_iter_forward_search(&start, needle,
                                               GTK_TEXT_SEARCH_CASE_INSENSITIVE, &ms, &me, NULL);
        if (!found) {
            gtk_text_buffer_get_start_iter(ed->buffer, &start);
            found = gtk_text_iter_forward_search(&start, needle,
                                                   GTK_TEXT_SEARCH_CASE_INSENSITIVE, &ms, &me, NULL);
        }
    } else {
        found = gtk_text_iter_backward_search(&start, needle,
                                                GTK_TEXT_SEARCH_CASE_INSENSITIVE, &ms, &me, NULL);
        if (!found) {
            gtk_text_buffer_get_end_iter(ed->buffer, &start);
            found = gtk_text_iter_backward_search(&start, needle,
                                                    GTK_TEXT_SEARCH_CASE_INSENSITIVE, &ms, &me, NULL);
        }
    }
    if (found) {
        gtk_text_buffer_apply_tag_by_name(ed->buffer, "lc-search-current", &ms, &me);
        gtk_text_buffer_select_range(ed->buffer, &ms, &me);
        gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(ed->view),
                                     gtk_text_buffer_get_insert(ed->buffer),
                                     0.2, TRUE, 0.5, 0.5);
    }
    gtk_text_buffer_set_modified(ed->buffer, ed->modified);
    return count;
}

void lc_editor_find_clear(LcEditor *ed)
{
    if (!ed)
        return;
    GtkTextIter a, z;
    gtk_text_buffer_get_bounds(ed->buffer, &a, &z);
    gtk_text_buffer_remove_tag_by_name(ed->buffer, "lc-search", &a, &z);
    gtk_text_buffer_remove_tag_by_name(ed->buffer, "lc-search-current", &a, &z);
    g_free(ed->search_text);
    ed->search_text = NULL;
    gtk_text_buffer_set_modified(ed->buffer, ed->modified);
}

void lc_editor_clear_diagnostics(LcEditor *ed)
{
    if (!ed)
        return;
    GtkTextIter a, z;
    gtk_text_buffer_get_bounds(ed->buffer, &a, &z);
    gtk_text_buffer_remove_tag_by_name(ed->buffer, "lc-diag-error", &a, &z);
    gtk_text_buffer_remove_tag_by_name(ed->buffer, "lc-diag-warning", &a, &z);
    gtk_text_buffer_remove_tag_by_name(ed->buffer, "lc-diag-info", &a, &z);
    gtk_text_buffer_set_modified(ed->buffer, ed->modified);
}

void lc_editor_set_diagnostics(LcEditor *ed, JsonArray *diagnostics)
{
    if (!ed)
        return;
    lc_editor_clear_diagnostics(ed);
    if (!diagnostics)
        return;
    guint n = json_array_get_length(diagnostics);
    for (guint i = 0; i < n; i++) {
        JsonNode *node = json_array_get_element(diagnostics, i);
        if (!JSON_NODE_HOLDS_OBJECT(node))
            continue;
        JsonObject *d = json_node_get_object(node);
        if (!json_object_has_member(d, "range"))
            continue;
        JsonObject *range = json_object_get_object_member(d, "range");
        if (!range)
            continue;
        JsonObject *start = json_object_has_member(range, "start")
            ? json_object_get_object_member(range, "start") : NULL;
        JsonObject *end = json_object_has_member(range, "end")
            ? json_object_get_object_member(range, "end") : NULL;
        if (!start)
            continue;
        gint sl = json_object_get_int_member_with_default(start, "line", 0);
        gint sc = json_object_get_int_member_with_default(start, "character", 0);
        gint el = end ? json_object_get_int_member_with_default(end, "line", sl) : sl;
        gint ec = end ? json_object_get_int_member_with_default(end, "character", sc + 1) : sc + 1;
        GtkTextIter a, z;
        lc_editor_position_to_iter(ed, sl, sc, &a);
        lc_editor_position_to_iter(ed, el, ec, &z);
        if (gtk_text_iter_compare(&a, &z) >= 0) {
            z = a;
            gtk_text_iter_forward_char(&z);
        }
        gint severity = json_object_get_int_member_with_default(d, "severity", 1);
        const gchar *tag = severity == 1 ? "lc-diag-error"
                          : severity == 2 ? "lc-diag-warning" : "lc-diag-info";
        gtk_text_buffer_apply_tag_by_name(ed->buffer, tag, &a, &z);
    }
    gtk_text_buffer_set_modified(ed->buffer, ed->modified);
}

void lc_editor_set_autosave_suspended(LcEditor *ed, gboolean suspended)
{
    if (!ed)
        return;
    ed->autosave_suspended = suspended;
    if (suspended && ed->autosave_timeout) {
        g_source_remove(ed->autosave_timeout);
        ed->autosave_timeout = 0;
    }
}
