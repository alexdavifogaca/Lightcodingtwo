/* LightCode - editor tab */
#ifndef LC_EDITOR_H
#define LC_EDITOR_H

#include "common.h"

LcEditor *lc_editor_new(LcApp *app, const gchar *path);
void lc_editor_free(LcEditor *ed);

GtkWidget *lc_editor_widget(LcEditor *ed);
GtkWidget *lc_editor_view(LcEditor *ed);
GtkTextBuffer *lc_editor_buffer(LcEditor *ed);
const gchar *lc_editor_path(LcEditor *ed);
const gchar *lc_editor_display_name(LcEditor *ed);
const gchar *lc_editor_language(LcEditor *ed);
const gchar *lc_editor_language_name(LcEditor *ed);
gboolean lc_editor_is_modified(LcEditor *ed);
gboolean lc_editor_vim_active(LcEditor *ed);
gboolean lc_editor_vim_insert(LcEditor *ed);
void lc_editor_vim_set_insert(LcEditor *ed, gboolean insert);
void lc_editor_vim_sync(LcEditor *ed);

gboolean lc_editor_save(LcEditor *ed, const gchar *path, GError **error);
void lc_editor_set_path(LcEditor *ed, const gchar *path);
gchar *lc_editor_get_text(LcEditor *ed);
void lc_editor_set_text(LcEditor *ed, const gchar *text);
void lc_editor_insert(LcEditor *ed, const gchar *text);
void lc_editor_goto_line(LcEditor *ed, guint line, guint col);
void lc_editor_cursor_position(LcEditor *ed, gint *line, gint *col);
void lc_editor_cursor_lsp_position(LcEditor *ed, gint *line0, gint *col16);
void lc_editor_position_to_iter(LcEditor *ed, gint line0, gint col16, GtkTextIter *out);
void lc_editor_focus(LcEditor *ed);

void lc_editor_apply_theme(LcEditor *ed);
void lc_editor_apply_settings(LcEditor *ed);
void lc_editor_set_language(LcEditor *ed, const gchar *language);
void lc_editor_refresh_highlight(LcEditor *ed);

gint lc_editor_find(LcEditor *ed, const gchar *needle, gboolean forward, gboolean restart);
void lc_editor_find_clear(LcEditor *ed);
void lc_editor_toggle_comment(LcEditor *ed);

guint lc_editor_lsp_version(LcEditor *ed);
void lc_editor_set_diagnostics(LcEditor *ed, JsonArray *diagnostics);
void lc_editor_clear_diagnostics(LcEditor *ed);
void lc_editor_set_autosave_suspended(LcEditor *ed, gboolean suspended);

#endif
