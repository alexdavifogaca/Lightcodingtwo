#include "runner.h"
#include "app.h"
#include "editor.h"
#include "utils.h"

#include <string.h>
#include <unistd.h>

static void runner_child_setup(gpointer data)
{
    (void)data;
    setpgid(0, 0);
}

static void stop_runner_process(LcApp *app)
{
    if (!app || !app->runner_proc)
        return;
    lc_kill_process_group(app->runner_proc);
    g_subprocess_force_exit(app->runner_proc);
    app->runner_proc = NULL;
}

typedef struct {
    LcApp *app;
    GObject *hold;   /* mantém o GtkApplication vivo até o job terminar */
    GSubprocess *proc;
    GInputStream *stream;
    guint generation;
    gchar buffer[8192];
} RunnerJob;

static void append_text(LcApp *app, const gchar *text, gssize len)
{
    if (!app || app->closing || !app->runner_buffer || !app->runner_view || !text)
        return;
    if (len < 0)
        len = (gssize)strlen(text);
    if (len == 0)
        return;
    gchar *valid = g_utf8_validate(text, len, NULL)
        ? g_strndup(text, (gsize)len) : g_utf8_make_valid(text, len);
    if (!valid)
        return;
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(app->runner_buffer, &end);
    gtk_text_buffer_insert(app->runner_buffer, &end, valid, -1);
    g_free(valid);
    gtk_text_buffer_get_end_iter(app->runner_buffer, &end);
    gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(app->runner_view), &end,
                                 0.0, FALSE, 0.0, 0.0);
}

static void ensure_view(LcApp *app)
{
    if (!app || app->runner_view)
        return;
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll), GTK_SHADOW_NONE);
    GtkWidget *view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 10);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 10);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 6);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(view), 6);
    lc_gtk_add_css_class(view, "lc-runner");
    gtk_container_add(GTK_CONTAINER(scroll), view);

    app->runner_view = view;
    app->runner_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
    app->output_page = scroll;
    lc_app_panel_add(app, scroll, "Saída", TRUE);
    lc_runner_apply_theme(app);
}

void lc_runner_apply_theme(LcApp *app)
{
    if (!app || !app->runner_view)
        return;
    LcConfig *cfg = app->config;
    gchar *font = g_strdup_printf("%s %d",
        cfg->font_family && *cfg->font_family ? cfg->font_family : "Monospace",
        cfg->font_size > 0 ? cfg->font_size : 12);
    PangoFontDescription *fd = pango_font_description_from_string(font);
    if (fd) {
        G_GNUC_BEGIN_IGNORE_DEPRECATIONS
        gtk_widget_override_font(app->runner_view, fd);
        G_GNUC_END_IGNORE_DEPRECATIONS
        pango_font_description_free(fd);
    }
    g_free(font);
}

void lc_runner_clear(LcApp *app)
{
    if (app && app->runner_buffer)
        gtk_text_buffer_set_text(app->runner_buffer, "", 0);
}

static void job_free(RunnerJob *job)
{
    if (!job)
        return;
    if (job->stream)
        g_object_unref(job->stream);
    g_object_unref(job->proc);
    g_clear_object(&job->hold);
    g_free(job);
}

static void on_wait(GObject *source, GAsyncResult *result, gpointer data)
{
    RunnerJob *job = data;
    LcApp *app = job->app;
    GError *err = NULL;
    g_subprocess_wait_finish(job->proc, result, &err);
    if (job->generation == app->runner_generation) {
        if (g_subprocess_get_if_exited(job->proc)) {
            gint code = g_subprocess_get_exit_status(job->proc);
            gchar *msg = g_strdup_printf("\n[Finished with exit code %d]\n", code);
            append_text(app, msg, -1);
            g_free(msg);
            lc_app_status(app, "Finalizado com código %d", code);
        } else if (g_subprocess_get_if_signaled(job->proc)) {
            gint sig = g_subprocess_get_term_sig(job->proc);
            gchar *msg = g_strdup_printf("\n[Stopped by signal %d]\n", sig);
            append_text(app, msg, -1);
            g_free(msg);
            lc_app_status(app, "Execução parada");
        }
        if (app->runner_proc == job->proc)
            app->runner_proc = NULL;
    }
    g_clear_error(&err);
    job_free(job);
}

static void read_more(RunnerJob *job);

static void on_read(GObject *source, GAsyncResult *result, gpointer data)
{
    RunnerJob *job = data;
    GError *err = NULL;
    gssize n = g_input_stream_read_finish(G_INPUT_STREAM(source), result, &err);
    if (n > 0) {
        if (job->generation == job->app->runner_generation)
            append_text(job->app, job->buffer, n);
        read_more(job);
        g_clear_error(&err);
        return;
    }
    if (err) {
        if (job->generation == job->app->runner_generation) {
            gchar *msg = g_strdup_printf("\n[Read error: %s]\n", err->message);
            append_text(job->app, msg, -1);
            g_free(msg);
        }
        g_clear_error(&err);
    }
    g_input_stream_close(job->stream, NULL, NULL);
    g_subprocess_wait_async(job->proc, NULL, on_wait, job);
}

static void read_more(RunnerJob *job)
{
    g_input_stream_read_async(job->stream, job->buffer, sizeof job->buffer,
                              G_PRIORITY_DEFAULT, NULL, on_read, job);
}

static gchar *replace_all(const gchar *source, const gchar *token, const gchar *value)
{
    GString *out = g_string_new(NULL);
    const gchar *p = source;
    gsize token_len = strlen(token);
    while (p && *p) {
        const gchar *hit = strstr(p, token);
        if (!hit) {
            g_string_append(out, p);
            break;
        }
        g_string_append_len(out, p, hit - p);
        g_string_append(out, value);
        p = hit + token_len;
    }
    return g_string_free(out, FALSE);
}

void lc_runner_run(LcApp *app)
{
    if (!app)
        return;
    LcEditor *ed = lc_app_current_editor(app);
    if (!ed) {
        lc_app_status(app, "Abra um arquivo para executá-lo");
        return;
    }
    const gchar *path = lc_editor_path(ed);
    if (!path || !*path) {
        lc_app_status(app, "Salve o arquivo antes de executar");
        return;
    }
    if (lc_editor_is_modified(ed)) {
        GError *err = NULL;
        if (!lc_editor_save(ed, NULL, &err)) {
            lc_app_status(app, "Não foi possível salvar antes de executar: %s",
                          err ? err->message : "erro desconhecido");
            g_clear_error(&err);
            return;
        }
    }

    const gchar *dot = strrchr(path, '.');
    gchar *ext = dot && dot[1] ? g_ascii_strdown(dot + 1, -1) : g_strdup("");
    const gchar *tmpl = lc_config_runner(app->config, ext);
    g_free(ext);

    ensure_view(app);
    lc_runner_clear(app);
    lc_app_panel_show(app, app->output_page);
    lc_app_show_panel(app, TRUE);

    if (!tmpl || !*tmpl) {
        gchar *msg = g_strdup_printf(
            "Nenhum executor configurado para arquivos .%s.\n"
            "Adicione um em Configurações → Ferramentas.\n", dot && dot[1] ? dot + 1 : "?");
        append_text(app, msg, -1);
        g_free(msg);
        lc_app_status(app, "Nenhum executor configurado");
        return;
    }

    gchar *dir = g_path_get_dirname(path);
    gchar *name = g_path_get_basename(path);
    gchar *qfile = g_shell_quote(path);
    gchar *qdir = g_shell_quote(dir);
    gchar *qname = g_shell_quote(name);
    gchar *cmd = replace_all(tmpl, "{file}", qfile);
    gchar *tmp = replace_all(cmd, "{dir}", qdir);
    g_free(cmd);
    cmd = tmp;
    tmp = replace_all(cmd, "{name}", qname);
    g_free(cmd);
    cmd = tmp;

    stop_runner_process(app);
    app->runner_generation++;
    guint generation = app->runner_generation;

    GSubprocessLauncher *launcher = g_subprocess_launcher_new(
        G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_MERGE);
    g_subprocess_launcher_set_cwd(launcher, dir);
    g_subprocess_launcher_set_child_setup(launcher, runner_child_setup, NULL, NULL);
    GError *err = NULL;
    GSubprocess *proc = g_subprocess_launcher_spawn(launcher, &err,
                                                    "/bin/sh", "-c", cmd, NULL);
    g_object_unref(launcher);

    if (!proc) {
        gchar *msg = g_strdup_printf("Could not start runner: %s\n",
                                     err ? err->message : "erro desconhecido");
        append_text(app, msg, -1);
        g_free(msg);
        g_clear_error(&err);
        lc_app_status(app, "Falha ao iniciar o executor");
        g_free(dir);
        g_free(name);
        g_free(qfile);
        g_free(qdir);
        g_free(qname);
        g_free(cmd);
        return;
    }

    app->runner_proc = proc;
    RunnerJob *job = g_new0(RunnerJob, 1);
    job->app = app;
    if (app->gtk)
        job->hold = G_OBJECT(g_object_ref(app->gtk));
    job->proc = proc;
    job->stream = g_subprocess_get_stdout_pipe(proc);
    if (job->stream)
        g_object_ref(job->stream);
    job->generation = generation;

    gchar *header = g_strdup_printf("$ %s\n\n", cmd);
    append_text(app, header, -1);
    g_free(header);
    lc_app_status(app, "Executando %s", name);
    if (job->stream)
        read_more(job);
    else
        g_subprocess_wait_async(proc, NULL, on_wait, job);

    g_free(dir);
    g_free(name);
    g_free(qfile);
    g_free(qdir);
    g_free(qname);
    g_free(cmd);
}

void lc_runner_stop(LcApp *app)
{
    if (!app || !app->runner_proc) {
        if (app)
            lc_app_status(app, "Nada está em execução");
        return;
    }
    stop_runner_process(app);
    app->runner_generation++;
    append_text(app, "\n[Stopped]\n", -1);
    lc_app_status(app, "Execução parada");
}
