#include "syntax.h"
#include "utils.h"

#include <string.h>

typedef struct {
    const gchar *id;
    const gchar *name;
    const gchar *exts;
    const gchar *keywords;
    const gchar *types;
    const gchar *constants;
    const gchar *line_comment;
    const gchar *block_start;
    const gchar *block_end;
    gboolean keys;
    gboolean case_insensitive;
} LangDef;

static const LangDef langs[] = {
    { "c", "C", "c h",
      "auto break case const continue default do else enum extern for goto if inline "
      "register restrict return sizeof static struct switch typedef union volatile while "
      "_Alignas _Alignof _Atomic _Generic _Noreturn _Static_assert _Thread_local",
      "char double float int long short signed unsigned void size_t ssize_t ptrdiff_t "
      "int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t FILE",
      "NULL true false", "//", "/*", "*/", FALSE, FALSE },
    { "cpp", "C++", "cpp cc cxx c++ hpp hh hxx h++",
      "alignas alignof and asm auto bitand bitor bool break case catch class compl concept "
      "const consteval constexpr constinit const_cast continue co_await co_return co_yield "
      "decltype default delete do dynamic_cast else enum explicit export extern false for "
      "friend goto if inline mutable namespace new noexcept not nullptr operator or private "
      "protected public register reinterpret_cast requires return sizeof static static_assert "
      "static_cast struct switch template this throw true try typedef typeid typename union "
      "using virtual void volatile while xor",
      "char double float int long short signed unsigned void wchar_t size_t std string vector "
      "map unordered_map set unique_ptr shared_ptr auto",
      "NULL nullptr true false", "//", "/*", "*/", FALSE, FALSE },
    { "python", "Python", "py pyw pyi",
      "and as assert async await break class continue def del elif else except finally for "
      "from global if import in is lambda nonlocal not or pass raise return try while with yield "
      "match case",
      "int float complex str bytes bool list dict set tuple frozenset object type range "
      "Exception ValueError TypeError",
      "True False None NotImplemented Ellipsis self cls", "#", NULL, NULL, FALSE, FALSE },
    { "javascript", "JavaScript", "js mjs cjs jsx",
      "async await break case catch class const continue debugger default delete do else export "
      "extends finally for from function get if import in instanceof let new of return set static "
      "super switch this throw try typeof var void while with yield",
      "Array Object String Number Boolean Promise Map Set WeakMap WeakSet Symbol BigInt Date "
      "RegExp Error JSON Math console window document",
      "true false null undefined NaN Infinity", "//", "/*", "*/", FALSE, FALSE },
    { "typescript", "TypeScript", "ts tsx mts cts",
      "abstract any as async await break case catch class const constructor continue declare "
      "default delete do else enum export extends false finally for from function get if "
      "implements import in infer instanceof interface is keyof let module namespace never new "
      "null of private protected public readonly return satisfies set static super switch this "
      "throw true try type typeof undefined unique unknown var void while with yield",
      "Array Object String Number Boolean Promise Map Set Symbol BigInt Date RegExp Error JSON "
      "Partial Required Record Pick Omit Readonly",
      "true false null undefined NaN Infinity", "//", "/*", "*/", FALSE, FALSE },
    { "lua", "Lua", "lua",
      "and break do else elseif end for function goto if in local not or repeat return then "
      "until while",
      "string number boolean table function thread userdata",
      "true false nil _G _VERSION self", "--", "--[[", "]]", FALSE, FALSE },
    { "rust", "Rust", "rs",
      "as async await break const continue crate dyn else enum extern false fn for if impl in "
      "let loop match mod move mut pub ref return self Self static struct super trait true type "
      "unsafe use where while",
      "i8 i16 i32 i64 i128 isize u8 u16 u32 u64 u128 usize f32 f64 bool char str String Vec "
      "Option Result Box Rc Arc HashMap",
      "true false None Some Ok Err", "//", "/*", "*/", FALSE, FALSE },
    { "go", "Go", "go",
      "break case chan const continue default defer else fallthrough for func go goto if import "
      "interface map package range return select struct switch type var",
      "bool byte complex64 complex128 error float32 float64 int int8 int16 int32 int64 rune "
      "string uint uint8 uint16 uint32 uint64 uintptr",
      "true false nil iota", "//", "/*", "*/", FALSE, FALSE },
    { "shell", "Shell", "sh bash zsh fish ksh",
      "if then else elif fi for while do done case esac function in return export local readonly "
      "declare unset source alias set shift trap",
      "string int array",
      "true false", "#", NULL, NULL, FALSE, FALSE },
    { "json", "JSON", "json",
      "", "", "true false null", NULL, NULL, NULL, TRUE, FALSE },
    { "html", "HTML", "html htm xhtml xml svg vue",
      "", "", "", NULL, "<!--", "-->", FALSE, FALSE },
    { "css", "CSS", "css scss sass less",
      "important media keyframes import charset supports font-face from to and not only",
      "px em rem vh vw percent fr s ms deg",
      "", NULL, "/*", "*/", FALSE, FALSE },
    { "markdown", "Markdown", "md markdown mdx",
      "", "", "", NULL, NULL, NULL, FALSE, FALSE },
    { "toml", "TOML", "toml",
      "true false", "", "true false", "#", NULL, NULL, TRUE, FALSE },
    { "yaml", "YAML", "yaml yml",
      "", "", "true false null yes no on off", "#", NULL, NULL, TRUE, FALSE },
    { "sql", "SQL", "sql",
      "select from where insert into values update set delete create table alter drop index "
      "join left right inner outer on group by order having limit offset union all distinct as "
      "and or not null is in like between case when then else end primary key foreign references "
      "default unique check constraint view trigger procedure function begin commit rollback",
      "int integer bigint smallint varchar char text date time timestamp boolean decimal numeric "
      "serial primary key",
      "null true false", "--", "/*", "*/", TRUE, TRUE },
    { "makefile", "Makefile", "mk make",
      "ifeq ifneq ifdef ifndef else endif include export define endef",
      "", "", "#", NULL, NULL, FALSE, FALSE },
};

#define LANG_COUNT G_N_ELEMENTS(langs)
#define TAG_COUNT 10

static const gchar *tag_names[TAG_COUNT] = {
    "lc-comment", "lc-keyword", "lc-string", "lc-number", "lc-function",
    "lc-type", "lc-constant", "lc-variable", "lc-operator", "lc-tag"
};

static GHashTable *kw_cache[LANG_COUNT];
static GHashTable *type_cache[LANG_COUNT];
static GHashTable *const_cache[LANG_COUNT];

static void split_into(GHashTable *h, const gchar *words, gboolean lower)
{
    if (!h || !words)
        return;
    gchar **parts = g_strsplit_set(words, " \t\n", -1);
    for (gint i = 0; parts[i]; i++) {
        if (!*parts[i])
            continue;
        gchar *key = lower ? g_ascii_strdown(parts[i], -1) : g_strdup(parts[i]);
        g_hash_table_add(h, key);
    }
    g_strfreev(parts);
}

static gint lang_index(const gchar *id)
{
    if (!id)
        return -1;
    for (guint i = 0; i < LANG_COUNT; i++)
        if (g_strcmp0(langs[i].id, id) == 0)
            return (gint)i;
    return -1;
}

static GHashTable *get_set(gint idx, GHashTable **cache, const gchar *words)
{
    if (idx < 0 || idx >= (gint)LANG_COUNT)
        return NULL;
    if (!cache[idx])
        cache[idx] = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    if (g_hash_table_size(cache[idx]) == 0)
        split_into(cache[idx], words, langs[idx].case_insensitive);
    return cache[idx];
}

static gboolean set_has(GHashTable *h, const gchar *word, gboolean lower)
{
    if (!h || !word)
        return FALSE;
    if (lower) {
        gchar *l = g_ascii_strdown(word, -1);
        gboolean r = g_hash_table_contains(h, l);
        g_free(l);
        return r;
    }
    return g_hash_table_contains(h, word);
}

static GtkTextTag *tag_lookup(GtkTextBuffer *b, const gchar *name)
{
    return gtk_text_tag_table_lookup(gtk_text_buffer_get_tag_table(b), name);
}

static void ensure_tag(GtkTextBuffer *b, const gchar *name, const gchar *color,
                       gboolean italic, gboolean bold)
{
    GtkTextTag *tag = tag_lookup(b, name);
    if (!tag)
        tag = gtk_text_buffer_create_tag(b, name, NULL);
    g_object_set(tag,
                 "foreground", color,
                 "style", italic ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL,
                 "weight", bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL,
                 NULL);
}

void lc_syntax_ensure_tags(GtkTextBuffer *buffer, LcTheme *theme)
{
    if (!buffer || !theme)
        return;

    GtkTextTag *line = tag_lookup(buffer, "lc-line");
    if (!line)
        line = gtk_text_buffer_create_tag(buffer, "lc-line", NULL);
    g_object_set(line, "paragraph-background", theme->line, NULL);

    GtkTextTag *search = tag_lookup(buffer, "lc-search");
    if (!search)
        search = gtk_text_buffer_create_tag(buffer, "lc-search", NULL);
    g_object_set(search, "background", theme->selection, NULL);

    GtkTextTag *current = tag_lookup(buffer, "lc-search-current");
    if (!current)
        current = gtk_text_buffer_create_tag(buffer, "lc-search-current", NULL);
    g_object_set(current, "background", theme->accent, "foreground", theme->bg, NULL);

    GtkTextTag *diag_err = tag_lookup(buffer, "lc-diag-error");
    if (!diag_err)
        diag_err = gtk_text_buffer_create_tag(buffer, "lc-diag-error", NULL);
    g_object_set(diag_err, "underline", PANGO_UNDERLINE_ERROR, NULL);

    GtkTextTag *diag_warn = tag_lookup(buffer, "lc-diag-warning");
    if (!diag_warn)
        diag_warn = gtk_text_buffer_create_tag(buffer, "lc-diag-warning", NULL);
    g_object_set(diag_warn, "underline", PANGO_UNDERLINE_SINGLE, NULL);

    GtkTextTag *diag_info = tag_lookup(buffer, "lc-diag-info");
    if (!diag_info)
        diag_info = gtk_text_buffer_create_tag(buffer, "lc-diag-info", NULL);
    g_object_set(diag_info, "underline", PANGO_UNDERLINE_SINGLE, NULL);

    ensure_tag(buffer, "lc-comment", theme->comment, TRUE, FALSE);
    ensure_tag(buffer, "lc-keyword", theme->keyword, FALSE, TRUE);
    ensure_tag(buffer, "lc-string", theme->string, FALSE, FALSE);
    ensure_tag(buffer, "lc-number", theme->number, FALSE, FALSE);
    ensure_tag(buffer, "lc-function", theme->function, FALSE, FALSE);
    ensure_tag(buffer, "lc-type", theme->type, FALSE, FALSE);
    ensure_tag(buffer, "lc-constant", theme->constant, FALSE, FALSE);
    ensure_tag(buffer, "lc-variable", theme->variable, FALSE, FALSE);
    ensure_tag(buffer, "lc-operator", theme->operator, FALSE, FALSE);
    ensure_tag(buffer, "lc-tag", theme->tag, FALSE, FALSE);
}

static void apply(GtkTextBuffer *b, const gchar *tag, glong start, glong end)
{
    if (end <= start)
        return;
    GtkTextIter a, z;
    gtk_text_buffer_get_iter_at_offset(b, &a, start);
    gtk_text_buffer_get_iter_at_offset(b, &z, end);
    gtk_text_buffer_apply_tag_by_name(b, tag, &a, &z);
}

static void clear_syntax_tags(GtkTextBuffer *b)
{
    GtkTextIter a, z;
    gtk_text_buffer_get_bounds(b, &a, &z);
    for (guint i = 0; i < TAG_COUNT; i++)
        gtk_text_buffer_remove_tag_by_name(b, tag_names[i], &a, &z);
}

static gboolean is_ident_start(gunichar c)
{
    return g_unichar_isalpha(c) || c == '_' || c == '$';
}

static gboolean is_ident_char(gunichar c)
{
    return g_unichar_isalnum(c) || c == '_' || c == '$';
}

static gboolean is_op_char(gunichar c)
{
    return strchr("+-*/%=<>!&|^~?:", (gchar)c) != NULL && c < 128;
}

static void highlight_generic(GtkTextBuffer *b, const gchar *text, gsize len,
                              gint idx, const LangDef *def)
{
    GHashTable *kw = get_set(idx, kw_cache, def->keywords);
    GHashTable *types = get_set(idx, type_cache, def->types);
    GHashTable *consts = get_set(idx, const_cache, def->constants);
    gboolean ci = def->case_insensitive;

    const gchar *p = text;
    const gchar *end = text + len;
    const gchar *line_start = text;
    glong coff = 0;

    while (p < end) {
        gsize left = (gsize)(end - p);

        if (*p == '\n') {
            p++;
            coff++;
            line_start = p;
            continue;
        }

        /* C-style preprocessor directive */
        if ((idx == 0 || idx == 1) && *p == '#') {
            const gchar *q = line_start;
            while (q < p && (*q == ' ' || *q == '\t'))
                q++;
            if (q == p) {
                const gchar *eol = memchr(p, '\n', (gsize)(end - p));
                gsize n = eol ? (gsize)(eol - p) : (gsize)(end - p);
                apply(b, "lc-keyword", coff, coff + g_utf8_strlen(p, n));
                coff += g_utf8_strlen(p, n);
                p += n;
                continue;
            }
        }

        if (def->line_comment && left >= strlen(def->line_comment) &&
            strncmp(p, def->line_comment, strlen(def->line_comment)) == 0) {
            const gchar *eol = memchr(p, '\n', left);
            gsize n = eol ? (gsize)(eol - p) : left;
            apply(b, "lc-comment", coff, coff + g_utf8_strlen(p, n));
            coff += g_utf8_strlen(p, n);
            p += n;
            continue;
        }

        if (def->block_start && left >= strlen(def->block_start) &&
            strncmp(p, def->block_start, strlen(def->block_start)) == 0) {
            const gchar *close = def->block_end ? strstr(p + strlen(def->block_start), def->block_end) : NULL;
            gsize n;
            if (close)
                n = (gsize)(close - p) + strlen(def->block_end);
            else
                n = left;
            apply(b, "lc-comment", coff, coff + g_utf8_strlen(p, n));
            coff += g_utf8_strlen(p, n);
            p += n;
            continue;
        }

        if (*p == '"' || *p == '\'' || *p == '`') {
            gchar quote = *p;
            gboolean triple = FALSE;
            if (left >= 3 && p[1] == quote && p[2] == quote) {
                triple = TRUE;
                p += 3;
                coff += 3;
                const gchar *q = p;
                while (q + 2 < end) {
                    if (q[0] == quote && q[1] == quote && q[2] == quote)
                        break;
                    q = g_utf8_next_char(q);
                }
                gsize n = (q + 2 < end) ? (gsize)(q - p) + 3 : (gsize)(end - p);
                apply(b, "lc-string", coff, coff + g_utf8_strlen(p, n));
                coff += g_utf8_strlen(p, n);
                p += n;
                continue;
            }
            (void)triple;
            p++;
            coff++;
            const gchar *q = p;
            gboolean closed = FALSE;
            while (q < end) {
                if (*q == '\\' && q + 1 < end) {
                    q += 2;
                    continue;
                }
                if (*q == quote) {
                    q++;
                    closed = TRUE;
                    break;
                }
                if (*q == '\n')
                    break;
                q = g_utf8_next_char(q);
            }
            gsize n = (gsize)(q - p);
            glong chars = g_utf8_strlen(p, n);
            gboolean is_key = FALSE;
            if (def->keys) {
                const gchar *r = q;
                if (closed && r < end) {
                    while (r < end && (*r == ' ' || *r == '\t'))
                        r++;
                    if (r < end && (*r == ':' || *r == '='))
                        is_key = TRUE;
                }
            }
            apply(b, is_key ? "lc-function" : "lc-string", coff, coff + chars);
            coff += chars;
            p = q;
            continue;
        }

        if (g_ascii_isdigit(*p) || (*p == '.' && left > 1 && g_ascii_isdigit(p[1]))) {
            const gchar *q = p;
            if (q[0] == '0' && (q[1] == 'x' || q[1] == 'X')) {
                q += 2;
                while (q < end && (g_ascii_isxdigit(*q) || *q == '_'))
                    q++;
            } else {
                while (q < end && (g_ascii_isdigit(*q) || *q == '_' || *q == '.'))
                    q++;
                if (q < end && (*q == 'e' || *q == 'E')) {
                    q++;
                    if (q < end && (*q == '+' || *q == '-'))
                        q++;
                    while (q < end && g_ascii_isdigit(*q))
                        q++;
                }
                while (q < end && strchr("fFuUlL", *q))
                    q++;
            }
            gsize n = (gsize)(q - p);
            apply(b, "lc-number", coff, coff + g_utf8_strlen(p, n));
            coff += g_utf8_strlen(p, n);
            p = q;
            continue;
        }

        gunichar c = g_utf8_get_char(p);
        if (is_ident_start(c)) {
            const gchar *q = g_utf8_next_char(p);
            while (q < end) {
                gunichar d = g_utf8_get_char(q);
                if (!is_ident_char(d))
                    break;
                q = g_utf8_next_char(q);
            }
            gsize n = (gsize)(q - p);
            gchar *word = g_strndup(p, n);
            const gchar *tag = NULL;
            if (set_has(kw, word, ci))
                tag = "lc-keyword";
            else if (set_has(consts, word, ci))
                tag = "lc-constant";
            else if (set_has(types, word, ci))
                tag = "lc-type";
            else {
                const gchar *r = q;
                while (r < end && (*r == ' ' || *r == '\t'))
                    r++;
                if (r < end && *r == '(')
                    tag = "lc-function";
            }
            if (!tag && def->keys) {
                const gchar *r = q;
                while (r < end && (*r == ' ' || *r == '\t'))
                    r++;
                if (r < end && (*r == ':' || *r == '='))
                    tag = "lc-function";
            }
            if (tag)
                apply(b, tag, coff, coff + g_utf8_strlen(p, n));
            coff += g_utf8_strlen(p, n);
            p = q;
            g_free(word);
            continue;
        }

        if (c < 128 && is_op_char((gchar)c)) {
            apply(b, "lc-operator", coff, coff + 1);
            p++;
            coff++;
            continue;
        }

        p = g_utf8_next_char(p);
        coff++;
    }
}

static void highlight_markdown(GtkTextBuffer *b, const gchar *text, gsize len)
{
    const gchar *p = text, *end = text + len;
    glong coff = 0;
    gboolean fence = FALSE;
    while (p < end) {
        const gchar *eol = memchr(p, '\n', (gsize)(end - p));
        gsize n = eol ? (gsize)(eol - p) : (gsize)(end - p);
        glong chars = g_utf8_strlen(p, n);
        const gchar *q = p;
        gsize lead = 0;
        while (q + lead < p + n && (q[lead] == ' ' || q[lead] == '\t'))
            lead++;
        const gchar *s = p + lead;
        gsize rem = n - lead;

        if (rem >= 3 && strncmp(s, "```", 3) == 0) {
            apply(b, "lc-string", coff, coff + chars);
            fence = !fence;
        } else if (fence) {
            apply(b, "lc-string", coff, coff + chars);
        } else if (rem >= 1 && s[0] == '#') {
            apply(b, "lc-keyword", coff, coff + chars);
        } else if (rem >= 1 && s[0] == '>') {
            apply(b, "lc-comment", coff, coff + chars);
        } else if ((rem >= 2 && (strncmp(s, "- ", 2) == 0 || strncmp(s, "* ", 2) == 0 ||
                                 strncmp(s, "+ ", 2) == 0)) ||
                   (rem >= 3 && g_ascii_isdigit(s[0]) && s[1] == '.' && s[2] == ' ')) {
            apply(b, "lc-keyword", coff + lead, coff + lead + (rem >= 3 && g_ascii_isdigit(s[0]) ? 3 : 2));
        } else if (rem >= 3 && (strncmp(s, "---", 3) == 0 || strncmp(s, "***", 3) == 0)) {
            apply(b, "lc-comment", coff, coff + chars);
        } else {
            /* inline code, bold and links */
            const gchar *r = s;
            const gchar *line_end = p + n;
            while (r < line_end) {
                if (*r == '`') {
                    const gchar *close = memchr(r + 1, '`', (gsize)(line_end - r - 1));
                    if (close) {
                        glong a = coff + g_utf8_strlen(p, (gsize)(r - p));
                        glong z = coff + g_utf8_strlen(p, (gsize)(close + 1 - p));
                        apply(b, "lc-string", a, z);
                        r = close + 1;
                        continue;
                    }
                }
                if (r + 1 < line_end && r[0] == '*' && r[1] == '*') {
                    const gchar *close = strstr(r + 2, "**");
                    if (close && close < line_end) {
                        glong a = coff + g_utf8_strlen(p, (gsize)(r - p));
                        glong z = coff + g_utf8_strlen(p, (gsize)(close + 2 - p));
                        apply(b, "lc-function", a, z);
                        r = close + 2;
                        continue;
                    }
                }
                if (*r == '[') {
                    const gchar *close = memchr(r, ']', (gsize)(line_end - r));
                    if (close && close + 1 < line_end && close[1] == '(') {
                        const gchar *pc = memchr(close, ')', (gsize)(line_end - close));
                        if (pc) {
                            glong a = coff + g_utf8_strlen(p, (gsize)(r - p));
                            glong z = coff + g_utf8_strlen(p, (gsize)(pc + 1 - p));
                            apply(b, "lc-tag", a, z);
                            r = pc + 1;
                            continue;
                        }
                    }
                }
                r++;
            }
        }
        coff += chars;
        p += n;
        if (p < end && *p == '\n') {
            p++;
            coff++;
        }
    }
}

static void highlight_html(GtkTextBuffer *b, const gchar *text, gsize len)
{
    const gchar *p = text, *end = text + len;
    glong coff = 0;
    while (p < end) {
        if (p + 3 < end && strncmp(p, "<!--", 4) == 0) {
            const gchar *close = strstr(p + 4, "-->");
            gsize n = close ? (gsize)(close - p) + 3 : (gsize)(end - p);
            apply(b, "lc-comment", coff, coff + g_utf8_strlen(p, n));
            coff += g_utf8_strlen(p, n);
            p += n;
            continue;
        }
        if (*p == '<') {
            const gchar *q = p + 1;
            if (q < end && (*q == '/' || *q == '?' || *q == '!'))
                q++;
            const gchar *name_start = q;
            while (q < end && (g_ascii_isalnum(*q) || *q == '-' || *q == ':'))
                q++;
            if (q > name_start) {
                apply(b, "lc-tag", coff + 1, coff + 1 + g_utf8_strlen(p + 1, (gsize)(q - p - 1)));
                while (q < end && *q != '>') {
                    if (*q == '"' || *q == '\'') {
                        gchar quote = *q;
                        const gchar *s = q + 1;
                        const gchar *e = memchr(s, quote, (gsize)(end - s));
                        gsize n = e ? (gsize)(e - q) + 1 : (gsize)(end - q);
                        apply(b, "lc-string", coff + g_utf8_strlen(p, (gsize)(q - p)),
                              coff + g_utf8_strlen(p, (gsize)(q - p)) + g_utf8_strlen(q, n));
                        q += n;
                        continue;
                    }
                    if (g_ascii_isalpha(*q)) {
                        const gchar *a = q;
                        while (q < end && (g_ascii_isalnum(*q) || *q == '-' || *q == ':'))
                            q++;
                        apply(b, "lc-function", coff + g_utf8_strlen(p, (gsize)(a - p)),
                              coff + g_utf8_strlen(p, (gsize)(q - p)));
                        continue;
                    }
                    q++;
                }
            }
            gsize n = (gsize)(q - p);
            if (q < end)
                n++;
            coff += g_utf8_strlen(p, n);
            p += n;
            continue;
        }
        if (*p == '&') {
            const gchar *semi = memchr(p, ';', (gsize)(end - p));
            if (semi && semi - p < 10) {
                gsize n = (gsize)(semi - p) + 1;
                apply(b, "lc-constant", coff, coff + g_utf8_strlen(p, n));
                coff += g_utf8_strlen(p, n);
                p += n;
                continue;
            }
        }
        p = g_utf8_next_char(p);
        coff++;
    }
}

static void highlight_css(GtkTextBuffer *b, const gchar *text, gsize len)
{
    const gchar *p = text, *end = text + len;
    glong coff = 0;
    gint depth = 0;
    while (p < end) {
        if (p + 1 < end && p[0] == '/' && p[1] == '*') {
            const gchar *close = strstr(p + 2, "*/");
            gsize n = close ? (gsize)(close - p) + 2 : (gsize)(end - p);
            apply(b, "lc-comment", coff, coff + g_utf8_strlen(p, n));
            coff += g_utf8_strlen(p, n);
            p += n;
            continue;
        }
        if (*p == '"' || *p == '\'') {
            gchar quote = *p;
            const gchar *q = p + 1;
            while (q < end && *q != quote && *q != '\n') {
                if (*q == '\\')
                    q++;
                q++;
            }
            if (q < end && *q == quote)
                q++;
            gsize n = (gsize)(q - p);
            apply(b, "lc-string", coff, coff + g_utf8_strlen(p, n));
            coff += g_utf8_strlen(p, n);
            p = q;
            continue;
        }
        if (*p == '{') {
            depth++;
            p++;
            coff++;
            continue;
        }
        if (*p == '}') {
            if (depth > 0)
                depth--;
            p++;
            coff++;
            continue;
        }
        if (depth > 0) {
            if (g_ascii_isdigit(*p)) {
                const gchar *q = p;
                while (q < end && (g_ascii_isalnum(*q) || *q == '.' || *q == '%'))
                    q++;
                gsize n = (gsize)(q - p);
                apply(b, "lc-number", coff, coff + g_utf8_strlen(p, n));
                coff += g_utf8_strlen(p, n);
                p = q;
                continue;
            }
            if (g_ascii_isalpha(*p) || *p == '-' || *p == '_') {
                const gchar *q = p;
                while (q < end && (g_ascii_isalnum(*q) || *q == '-' || *q == '_'))
                    q++;
                const gchar *r = q;
                while (r < end && (*r == ' ' || *r == '\t'))
                    r++;
                gsize n = (gsize)(q - p);
                if (r < end && *r == ':')
                    apply(b, "lc-function", coff, coff + g_utf8_strlen(p, n));
                coff += g_utf8_strlen(p, n);
                p = q;
                continue;
            }
        } else {
            if (g_ascii_isalpha(*p) || *p == '.' || *p == '#' || *p == ':' || *p == '*' || *p == '[') {
                const gchar *q = p;
                while (q < end && *q != '{' && *q != ',' && *q != '\n' && *q != ';')
                    q++;
                gsize n = (gsize)(q - p);
                if (n > 0)
                    apply(b, "lc-keyword", coff, coff + g_utf8_strlen(p, n));
                coff += g_utf8_strlen(p, n);
                p = q;
                continue;
            }
        }
        p = g_utf8_next_char(p);
        coff++;
    }
}

void lc_syntax_highlight(GtkTextBuffer *buffer, const gchar *language, LcTheme *theme)
{
    if (!buffer)
        return;
    clear_syntax_tags(buffer);
    gint idx = lang_index(language);
    if (idx < 0)
        return;
    lc_syntax_ensure_tags(buffer, theme);

    GtkTextIter a, z;
    gtk_text_buffer_get_bounds(buffer, &a, &z);
    gchar *text = gtk_text_buffer_get_text(buffer, &a, &z, FALSE);
    if (!text)
        return;
    gsize len = strlen(text);
    if (len > 3 * 1024 * 1024) {
        g_free(text);
        return;
    }
    const LangDef *def = &langs[idx];
    if (idx == lang_index("markdown"))
        highlight_markdown(buffer, text, len);
    else if (idx == lang_index("html"))
        highlight_html(buffer, text, len);
    else if (idx == lang_index("css"))
        highlight_css(buffer, text, len);
    else
        highlight_generic(buffer, text, len, idx, def);
    g_free(text);
}

const gchar *lc_language_from_path(const gchar *path)
{
    if (!path)
        return "plain";
    gchar *base = g_path_get_basename(path);
    const gchar *result = NULL;
    if (g_ascii_strcasecmp(base, "Makefile") == 0 ||
        g_ascii_strcasecmp(base, "makefile") == 0 ||
        g_ascii_strcasecmp(base, "GNUmakefile") == 0)
        result = "makefile";
    else if (g_ascii_strcasecmp(base, "CMakeLists.txt") == 0)
        result = "makefile";
    else if (g_ascii_strcasecmp(base, "Dockerfile") == 0)
        result = "shell";
    else if (lc_str_ends_with(base, ".cmake"))
        result = "makefile";
    if (result) {
        g_free(base);
        return result;
    }
    const gchar *ext = lc_path_extension(base);
    if (*ext) {
        for (guint i = 0; i < LANG_COUNT; i++) {
            gchar **parts = g_strsplit(langs[i].exts, " ", -1);
            for (gint j = 0; parts[j]; j++) {
                if (*parts[j] && g_ascii_strcasecmp(parts[j], ext) == 0) {
                    result = langs[i].id;
                    break;
                }
            }
            g_strfreev(parts);
            if (result)
                break;
        }
    }
    g_free(base);
    return result ? result : "plain";
}

const gchar *lc_language_name(const gchar *language)
{
    gint idx = lang_index(language);
    return idx >= 0 ? langs[idx].name : "Texto simples";
}

const gchar *lc_language_line_comment(const gchar *language)
{
    gint idx = lang_index(language);
    return idx >= 0 ? langs[idx].line_comment : NULL;
}
