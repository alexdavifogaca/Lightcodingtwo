/* LightCode - themes */
#ifndef LC_THEME_H
#define LC_THEME_H

#include "common.h"

struct _LcTheme {
    gchar *id;
    gchar *name;
    gboolean dark;
    gchar *bg, *fg, *muted, *panel, *border, *accent, *accent2;
    gchar *selection, *cursor, *line, *gutter, *gutter_fg;
    gchar *comment, *keyword, *string, *number, *function, *type;
    gchar *constant, *variable, *operator, *tag;
    gchar *error, *warning, *success, *info;
};

GPtrArray *lc_theme_load_all(void);
LcTheme *lc_theme_find(GPtrArray *themes, const gchar *id);
LcTheme *lc_theme_load_file(const gchar *path, LcTheme *fallback);
gboolean lc_theme_write_file(const LcTheme *theme, const gchar *path, GError **error);
void lc_theme_free(LcTheme *theme);
gchar *lc_theme_css(LcTheme *theme);

#endif
