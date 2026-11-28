/* LightCode - small utilities */
#ifndef LC_UTILS_H
#define LC_UTILS_H

#include "common.h"

gchar *lc_file_read(const gchar *path, gsize *len, GError **error);
gboolean lc_file_write_atomic(const gchar *path, const gchar *data, gssize len, GError **error);
gchar *lc_path_expand(const gchar *path);
gchar *lc_path_dirname(const gchar *path);
gchar *lc_path_basename(const gchar *path);
const gchar *lc_path_extension(const gchar *path);
gboolean lc_str_ends_with(const gchar *s, const gchar *suffix);
gchar *lc_str_replace(const gchar *s, const gchar *from, const gchar *to);
gchar *lc_shell_quote(const gchar *s);
gchar *lc_uri_from_path(const gchar *path);
gchar *lc_path_from_uri(const gchar *uri);
glong lc_utf8_to_utf16_col(const gchar *text, glong char_offset);
glong lc_utf16_to_utf8_col(const gchar *text, glong utf16_col);
gboolean lc_mkdir_p(const gchar *path);
gchar *lc_home_relative(const gchar *path);
void lc_gtk_add_css_class(GtkWidget *w, const gchar *cls);
GtkWidget *lc_button_new_icon(const gchar *icon, const gchar *tooltip);
GtkWidget *lc_label_new(const gchar *text, const gchar *css_class);
gchar *lc_git_branch_for_path(const gchar *path);
void lc_kill_process_group(GSubprocess *proc);

#endif
