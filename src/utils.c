#include "utils.h"
#include <glib/gstdio.h>

#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>

gchar *lc_file_read(const gchar *path, gsize *len, GError **error)
{
    gchar *data = NULL;
    gsize l = 0;
    if (!g_file_get_contents(path, &data, &l, error))
        return NULL;
    if (len)
        *len = l;
    return data;
}

gboolean lc_file_write_atomic(const gchar *path, const gchar *data, gssize len, GError **error)
{
    gchar *tmp = g_strdup_printf("%s.lc-tmp-%u", path, g_random_int());
    struct stat st;
    gboolean have_mode = g_stat(path, &st) == 0;
    gboolean ok = g_file_set_contents(tmp, data, len, error);
    if (ok) {
        if (have_mode)
            g_chmod(tmp, st.st_mode & 07777);
        if (g_rename(tmp, path) != 0) {
            g_set_error(error, G_FILE_ERROR, g_file_error_from_errno(errno),
                        "Unable to replace %s: %s", path, g_strerror(errno));
            ok = FALSE;
        }
    }
    if (!ok)
        g_unlink(tmp);
    g_free(tmp);
    return ok;
}

void lc_kill_process_group(GSubprocess *proc)
{
    const gchar *id = proc ? g_subprocess_get_identifier(proc) : NULL;
    if (!id)
        return;
    gint64 n = g_ascii_strtoll(id, NULL, 10);
    if (n > 0)
        kill(-(pid_t)n, SIGKILL);
}

gchar *lc_path_expand(const gchar *path)
{
    if (!path)
        return NULL;
    if (path[0] == '~') {
        const gchar *home = g_get_home_dir();
        if (path[1] == '\0')
            return g_strdup(home);
        if (path[1] == '/')
            return g_strdup_printf("%s%s", home, path + 1);
    }
    return g_strdup(path);
}

gchar *lc_path_dirname(const gchar *path)
{
    if (!path)
        return NULL;
    return g_path_get_dirname(path);
}

gchar *lc_path_basename(const gchar *path)
{
    if (!path)
        return NULL;
    return g_path_get_basename(path);
}

const gchar *lc_path_extension(const gchar *path)
{
    if (!path)
        return "";
    const gchar *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    const gchar *dot = strrchr(base, '.');
    if (!dot || dot == base)
        return "";
    return dot + 1;
}

gboolean lc_str_ends_with(const gchar *s, const gchar *suffix)
{
    if (!s || !suffix)
        return FALSE;
    gsize ls = strlen(s), lf = strlen(suffix);
    return ls >= lf && memcmp(s + ls - lf, suffix, lf) == 0;
}

gchar *lc_str_replace(const gchar *s, const gchar *from, const gchar *to)
{
    if (!s)
        return NULL;
    if (!from || !*from)
        return g_strdup(s);
    GString *out = g_string_new(NULL);
    const gchar *p = s;
    while (*p) {
        const gchar *hit = strstr(p, from);
        if (!hit) {
            g_string_append(out, p);
            break;
        }
        g_string_append_len(out, p, hit - p);
        g_string_append(out, to);
        p = hit + strlen(from);
    }
    return g_string_free(out, FALSE);
}

gchar *lc_shell_quote(const gchar *s)
{
    GString *out = g_string_new("'");
    for (const gchar *p = s; *p; p++) {
        if (*p == '\'')
            g_string_append(out, "'\\''");
        else
            g_string_append_c(out, *p);
    }
    g_string_append_c(out, '\'');
    return g_string_free(out, FALSE);
}

gchar *lc_uri_from_path(const gchar *path)
{
    if (!path)
        return NULL;
    gchar *abs = g_canonicalize_filename(path, NULL);
    gchar *uri = g_filename_to_uri(abs, NULL, NULL);
    g_free(abs);
    return uri;
}

gchar *lc_path_from_uri(const gchar *uri)
{
    if (!uri)
        return NULL;
    return g_filename_from_uri(uri, NULL, NULL);
}

glong lc_utf8_to_utf16_col(const gchar *text, glong char_offset)
{
    if (!text)
        return 0;
    const gchar *p = text;
    glong col = 0, n = 0;
    while (*p && n < char_offset) {
        gunichar c = g_utf8_get_char(p);
        col += (c > 0xFFFF) ? 2 : 1;
        p = g_utf8_next_char(p);
        n++;
    }
    return col;
}

glong lc_utf16_to_utf8_col(const gchar *text, glong utf16_col)
{
    if (!text)
        return 0;
    const gchar *p = text;
    glong col = 0, n = 0;
    while (*p && col < utf16_col) {
        gunichar c = g_utf8_get_char(p);
        glong w = (c > 0xFFFF) ? 2 : 1;
        if (col + w > utf16_col)
            break;
        col += w;
        p = g_utf8_next_char(p);
        n++;
    }
    return n;
}

gboolean lc_mkdir_p(const gchar *path)
{
    if (!path || !*path)
        return FALSE;
    if (g_file_test(path, G_FILE_TEST_IS_DIR))
        return TRUE;
    gchar *parent = g_path_get_dirname(path);
    gboolean ok = lc_mkdir_p(parent);
    g_free(parent);
    if (!ok)
        return FALSE;
    if (g_mkdir(path, 0755) != 0 && errno != EEXIST)
        return FALSE;
    return TRUE;
}

gchar *lc_home_relative(const gchar *path)
{
    const gchar *home = g_get_home_dir();
    if (path && home && g_str_has_prefix(path, home)) {
        if (path[strlen(home)] == '\0')
            return g_strdup("~");
        if (path[strlen(home)] == '/')
            return g_strdup_printf("~%s", path + strlen(home));
    }
    return g_strdup(path);
}

void lc_gtk_add_css_class(GtkWidget *w, const gchar *cls)
{
    if (w && cls)
        gtk_style_context_add_class(gtk_widget_get_style_context(w), cls);
}

GtkWidget *lc_button_new_icon(const gchar *icon, const gchar *tooltip)
{
    GtkWidget *b = gtk_button_new_from_icon_name(icon, GTK_ICON_SIZE_BUTTON);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    gtk_widget_set_tooltip_text(b, tooltip);
    lc_gtk_add_css_class(b, "lc-icon-button");
    return b;
}

GtkWidget *lc_label_new(const gchar *text, const gchar *css_class)
{
    GtkWidget *l = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    if (css_class)
        lc_gtk_add_css_class(l, css_class);
    return l;
}

gchar *lc_git_branch_for_path(const gchar *path)
{
    if (!path)
        return NULL;
    gchar *cur = g_file_test(path, G_FILE_TEST_IS_DIR) ? g_strdup(path) : g_path_get_dirname(path);
    for (int depth = 0; depth < 40 && cur && *cur; depth++) {
        gchar *git = g_build_filename(cur, ".git", NULL);
        if (g_file_test(git, G_FILE_TEST_IS_DIR)) {
            gchar *head = g_build_filename(git, "HEAD", NULL);
            gchar *data = NULL;
            gchar *branch = NULL;
            if (g_file_get_contents(head, &data, NULL, NULL)) {
                g_strstrip(data);
                if (g_str_has_prefix(data, "ref: refs/heads/"))
                    branch = g_strdup(data + strlen("ref: refs/heads/"));
                else if (strlen(data) >= 7)
                    branch = g_strndup(data, 7);
            }
            g_free(data);
            g_free(head);
            g_free(git);
            g_free(cur);
            return branch;
        }
        g_free(git);
        gchar *parent = g_path_get_dirname(cur);
        if (g_strcmp0(parent, cur) == 0) {
            g_free(parent);
            break;
        }
        g_free(cur);
        cur = parent;
    }
    g_free(cur);
    return NULL;
}
