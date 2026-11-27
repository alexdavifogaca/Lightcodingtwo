/* LightCode - syntax highlighting */
#ifndef LC_SYNTAX_H
#define LC_SYNTAX_H

#include "common.h"
#include "theme.h"

void lc_syntax_ensure_tags(GtkTextBuffer *buffer, LcTheme *theme);
void lc_syntax_highlight(GtkTextBuffer *buffer, const gchar *language, LcTheme *theme);

const gchar *lc_language_from_path(const gchar *path);
const gchar *lc_language_name(const gchar *language);
const gchar *lc_language_line_comment(const gchar *language);

#endif
