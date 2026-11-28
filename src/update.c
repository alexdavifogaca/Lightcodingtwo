/* LightCode - atualização automática via git */
#include "update.h"
#include "app.h"
#include "utils.h"

#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static void update_child_setup(gpointer data)
{
    (void)data;
    setpgid(0, 0);
}

typedef struct {
    LcApp *app;
    GObject *hold;   /* mantém o GtkApplication (e seus dados) vivos */
} BgCheckJob;

#ifndef LC_SOURCE_DIR
#define LC_SOURCE_DIR "."
#endif
#ifndef LC_UPDATE_URL
#define LC_UPDATE_URL "https://github.com/alexdavifogaca/Lightcodingtwo.git"
#endif

struct _LcUpdate {
    LcApp *app;
    GtkWidget *dialog;
    GtkWidget *summary;
    GtkWidget *spinner;
    GtkWidget *log_view;
    GtkTextBuffer *log;
    GtkWidget *url_entry;
    GtkWidget *build_check;
    GtkWidget *install_check;
    GtkWidget *autocheck_check;
    GtkWidget *check_btn;
    GtkWidget *update_btn;
    GtkWidget *cancel_btn;
    GSubprocess *proc;
    GInputStream *stream;
    gchar buffer[4096];
    gboolean running;
    gboolean check_mode;
    gboolean closing;
    gboolean detached;
    gboolean canceled;
};

typedef struct {
    gchar *src;
    gchar *script;
    gchar *url;
    gchar *jobs;
} UpdateCmd;

/* ---------- localização do checkout ---------- */

static gboolean has_cmake(const gchar *dir)
{
    if (!dir || !*dir)
        return FALSE;
    gchar *path = g_build_filename(dir, "CMakeLists.txt", NULL);
    gboolean ok = g_file_test(path, G_FILE_TEST_IS_REGULAR);
    g_free(path);
    return ok;
}

static gchar *source_from_executable(void)
{
    gchar *exe = g_file_read_link("/proc/self/exe", NULL);
    if (!exe)
        return NULL;
    gchar *dir = g_path_get_dirname(exe);
    gchar *parent = g_path_get_dirname(dir);
    gchar *found = NULL;
    if (has_cmake(parent))
        found = g_strdup(parent);
    else if (has_cmake(dir))
        found = g_strdup(dir);
    g_free(parent);
    g_free(dir);
    g_free(exe);
    return found;
}

gchar *lc_update_source_dir(void)
{
    if (has_cmake(LC_SOURCE_DIR))
        return g_strdup(LC_SOURCE_DIR);
    gchar *from_exe = source_from_executable();
    if (from_exe)
        return from_exe;
    gchar *cwd = g_get_current_dir();
    if (has_cmake(cwd))
        return cwd;
    g_free(cwd);
    return NULL;
}

gchar *lc_update_repo_url(LcApp *app)
{
    if (app && app->config && app->config->update_url &&
        *app->config->update_url)
        return g_strdup(app->config->update_url);
    return g_strdup(LC_UPDATE_URL);
}

/* ---------- execução do script ---------- */

static void cmd_free(UpdateCmd *cmd)
{
    g_free(cmd->src);
    g_free(cmd->script);
    g_free(cmd->url);
    g_free(cmd->jobs);
}

static gboolean cmd_prepare(LcApp *app, const gchar *url_in, UpdateCmd *cmd,
                            GError **error)
{
    cmd->src = lc_update_source_dir();
    if (!cmd->src) {
        g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_NOENT,
            "não encontrei o código-fonte do LightCode (CMakeLists.txt). "
            "Rode o app a partir do repositório clonado.");
        return FALSE;
    }
    cmd->script = g_build_filename(cmd->src, "atualizar.sh", NULL);
    if (!g_file_test(cmd->script, G_FILE_TEST_IS_REGULAR)) {
        g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_NOENT,
            "atualizador não encontrado em %s", cmd->script);
        return FALSE;
    }
    if (url_in && *url_in)
        cmd->url = g_strdup(url_in);
    else
        cmd->url = lc_update_repo_url(app);
    cmd->jobs = g_strdup_printf("%d", MAX(1, g_get_num_processors()));
    return TRUE;
}

static GSubprocess *spawn_update(LcApp *app, gboolean check, gboolean build,
                                 gboolean install, const gchar *url,
                                 GSubprocessFlags flags, GError **error)
{
    UpdateCmd cmd = { 0 };
    if (!cmd_prepare(app, url, &cmd, error)) {
        cmd_free(&cmd);
        return NULL;
    }

    const gchar *argv[16];
    guint n = 0;
    gchar *bash = g_find_program_in_path("bash");
    if (!bash) {
        g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_NOENT,
                            "bash não encontrado no PATH");
        cmd_free(&cmd);
        return NULL;
    }
    argv[n++] = bash;
    argv[n++] = cmd.script;
    if (check)
        argv[n++] = "--check";
    argv[n++] = "--dir";
    argv[n++] = cmd.src;
    argv[n++] = "--url";
    argv[n++] = cmd.url;
    argv[n++] = build ? "--build" : "--sem-build";
    argv[n++] = (build && install) ? "--instalar" : "--sem-instalar";
    argv[n++] = "--jobs";
    argv[n++] = cmd.jobs;
    argv[n] = NULL;

    GSubprocessLauncher *launcher = g_subprocess_launcher_new(flags);
    g_subprocess_launcher_set_cwd(launcher, cmd.src);
    g_subprocess_launcher_set_child_setup(launcher, update_child_setup, NULL, NULL);
    /* No diálogo não há terminal para digitar credenciais. */
    if (flags & G_SUBPROCESS_FLAGS_STDOUT_PIPE) {
        g_subprocess_launcher_setenv(launcher, "GIT_TERMINAL_PROMPT", "0", TRUE);
        g_subprocess_launcher_setenv(launcher, "GIT_SSH_COMMAND",
                                     "ssh -o BatchMode=yes", TRUE);
    }
    GSubprocess *proc = g_subprocess_launcher_spawnv(
        launcher, (const gchar * const *)argv, error);
    g_object_unref(launcher);
    g_free(bash);
    cmd_free(&cmd);
    return proc;
}

/* ---------- diálogo ---------- */

static void log_append(LcUpdate *u, const gchar *text, gssize len)
{
    if (!u || !u->log || !text)
        return;
    if (len < 0)
        len = (gssize)strlen(text);
    if (len <= 0)
        return;
    gchar *valid = g_utf8_validate(text, len, NULL)
        ? g_strndup(text, (gsize)len) : g_utf8_make_valid(text, len);
    if (!valid)
        return;
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(u->log, &end);
    gtk_text_buffer_insert(u->log, &end, valid, -1);
    gtk_text_buffer_get_end_iter(u->log, &end);
    if (u->log_view)
        gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(u->log_view), &end,
                                     0.0, FALSE, 0.0, 0.0);
    g_free(valid);
}

static void log_line(LcUpdate *u, const gchar *text)
{
    log_append(u, text, -1);
    log_append(u, "\n", -1);
}

static void set_summary(LcUpdate *u, const gchar *text)
{
    if (u && u->summary)
        gtk_label_set_text(GTK_LABEL(u->summary), text);
}

static void update_free(LcUpdate *u)
{
    if (!u)
        return;
    if (u->stream)
        g_object_unref(u->stream);
    if (u->proc)
        g_object_unref(u->proc);
    g_free(u);
}

static void set_running(LcUpdate *u, gboolean running, gboolean check_mode)
{
    if (!u)
        return;
    u->running = running;
    u->check_mode = check_mode;
    if (u->check_btn)
        gtk_widget_set_sensitive(u->check_btn, !running);
    if (u->update_btn)
        gtk_widget_set_sensitive(u->update_btn, !running);
    if (u->url_entry)
        gtk_widget_set_sensitive(u->url_entry, !running);
    if (u->build_check)
        gtk_widget_set_sensitive(u->build_check, !running);
    if (u->install_check) {
        gboolean build = !u->build_check ||
            gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(u->build_check));
        gtk_widget_set_sensitive(u->install_check, !running && build);
    }
    if (u->autocheck_check)
        gtk_widget_set_sensitive(u->autocheck_check, !running);
    if (u->cancel_btn)
        gtk_widget_set_visible(u->cancel_btn, running);
    if (u->spinner) {
        if (running) {
            gtk_widget_show(u->spinner);
            gtk_spinner_start(GTK_SPINNER(u->spinner));
        } else {
            gtk_spinner_stop(GTK_SPINNER(u->spinner));
            gtk_widget_hide(u->spinner);
        }
    }
}

static gchar *log_contents(LcUpdate *u)
{
    if (!u || !u->log)
        return NULL;
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(u->log, &start, &end);
    return gtk_text_buffer_get_text(u->log, &start, &end, FALSE);
}

static void read_more(LcUpdate *u);
static void on_wait(GObject *source, GAsyncResult *result, gpointer data);

static void on_read(GObject *source, GAsyncResult *result, gpointer data)
{
    LcUpdate *u = data;
    GError *err = NULL;
    gssize n = g_input_stream_read_finish(G_INPUT_STREAM(source), result, &err);
    if (n > 0) {
        log_append(u, u->buffer, n);
        read_more(u);
        g_clear_error(&err);
        return;
    }
    if (err) {
        gchar *msg = g_strdup_printf("[erro de leitura: %s]", err->message);
        log_line(u, msg);
        g_free(msg);
        g_clear_error(&err);
    }
    if (u->stream) {
        g_input_stream_close(u->stream, NULL, NULL);
        g_clear_object(&u->stream);
    }
    if (u->proc)
        g_subprocess_wait_async(u->proc, NULL, on_wait, u);
}

static void on_wait(GObject *source, GAsyncResult *result, gpointer data)
{
    LcUpdate *u = data;
    GError *err = NULL;
    g_subprocess_wait_finish(G_SUBPROCESS(source), result, &err);
    g_clear_error(&err);

    gint code = -1;
    if (g_subprocess_get_if_exited(G_SUBPROCESS(source)))
        code = g_subprocess_get_exit_status(G_SUBPROCESS(source));
    else if (g_subprocess_get_if_signaled(G_SUBPROCESS(source)))
        code = -1;

    gchar *all = log_contents(u);
    gboolean available = all && strstr(all, "STATUS: updates-available");
    gboolean up_to_date = all && strstr(all, "STATUS: up-to-date");
    gboolean updated = all && strstr(all, "STATUS: updated");
    g_free(all);

    if (u->check_mode) {
        if (u->canceled)
            set_summary(u, "Verificação cancelada.");
        else if (code == 0 && available)
            set_summary(u, "Atualizações disponíveis — clique em “Atualizar agora”.");
        else if (code == 0 && up_to_date)
            set_summary(u, "Você já está na versão mais recente.");
        else if (code == 0)
            set_summary(u, "Verificação concluída.");
        else
            set_summary(u, "Não foi possível verificar as atualizações.");
    } else if (u->canceled) {
        set_summary(u, "Atualização cancelada.");
    } else if (code == 0 && updated) {
        set_summary(u, "Atualização concluída. Reinicie o LightCode para usar a versão nova.");
    } else if (code == 0) {
        set_summary(u, "Arquivos atualizados. A compilação não foi executada.");
    } else {
        set_summary(u, "Falha na atualização — veja o log acima.");
    }

    g_clear_object(&u->proc);
    g_clear_object(&u->stream);
    set_running(u, FALSE, u->check_mode);

    if (u->closing || u->detached) {
        if (u->dialog && u->closing)
            gtk_widget_destroy(u->dialog);
        else
            update_free(u);
    }
}

static void read_more(LcUpdate *u)
{
    if (!u || !u->stream)
        return;
    g_input_stream_read_async(u->stream, u->buffer, sizeof u->buffer,
                              G_PRIORITY_DEFAULT, NULL, on_read, u);
}

static gboolean start_job(LcUpdate *u, gboolean check_mode)
{
    if (!u || u->running)
        return FALSE;

    const gchar *url = u->url_entry
        ? gtk_entry_get_text(GTK_ENTRY(u->url_entry)) : NULL;
    gboolean build = u->build_check
        ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(u->build_check)) : FALSE;
    gboolean install = build && u->install_check
        ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(u->install_check)) : FALSE;

    GError *err = NULL;
    GSubprocess *proc = spawn_update(u->app, check_mode, build, install, url,
        G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_MERGE, &err);
    if (!proc) {
        gchar *msg = g_strdup_printf("ERRO: %s",
            err ? err->message : "não foi possível iniciar o atualizador");
        log_line(u, msg);
        set_summary(u, msg);
        g_free(msg);
        g_clear_error(&err);
        return FALSE;
    }

    if (u->app && u->app->config && url && *url) {
        g_free(u->app->config->update_url);
        u->app->config->update_url = g_strdup(url);
        lc_config_save(u->app->config);
    }

    gtk_text_buffer_set_text(u->log, "", 0);
    gchar *header = g_strdup_printf("$ atualizar.sh %s\n\n",
                                    check_mode ? "--check" : "— atualizando");
    log_append(u, header, -1);
    g_free(header);

    u->proc = proc;
    u->stream = g_subprocess_get_stdout_pipe(proc);
    if (u->stream)
        g_object_ref(u->stream);

    u->canceled = FALSE;
    set_running(u, TRUE, check_mode);
    set_summary(u, check_mode ? "Verificando atualizações…"
                              : "Atualizando arquivos…");
    if (u->stream)
        read_more(u);
    else
        g_subprocess_wait_async(proc, NULL, on_wait, u);
    return TRUE;
}

static void cancel_job(LcUpdate *u)
{
    if (!u || !u->running || !u->proc)
        return;
    u->canceled = TRUE;
    lc_kill_process_group(u->proc);
    g_subprocess_force_exit(u->proc);
    log_line(u, "\n[Cancelado]");
    set_summary(u, "Cancelando…");
}

static void on_build_toggled(GtkToggleButton *button, gpointer data)
{
    LcUpdate *u = data;
    if (u->install_check)
        gtk_widget_set_sensitive(u->install_check,
            gtk_toggle_button_get_active(button));
}

static void on_autocheck_toggled(GtkToggleButton *button, gpointer data)
{
    LcUpdate *u = data;
    if (!u->app || !u->app->config)
        return;
    u->app->config->auto_update_check = gtk_toggle_button_get_active(button);
    lc_config_save(u->app->config);
}

static void on_dialog_destroy(GtkWidget *widget, gpointer data)
{
    LcUpdate *u = data;
    u->dialog = NULL;
    u->summary = NULL;
    u->spinner = NULL;
    u->log_view = NULL;
    u->log = NULL;
    u->url_entry = NULL;
    u->build_check = NULL;
    u->install_check = NULL;
    u->autocheck_check = NULL;
    u->check_btn = NULL;
    u->update_btn = NULL;
    u->cancel_btn = NULL;
    if (u->app)
        u->app->update = NULL;
    if (u->running) {
        if (u->proc) {
            lc_kill_process_group(u->proc);
            g_subprocess_force_exit(u->proc);
        }
        u->detached = TRUE;
        return;
    }
    update_free(u);
}

static void on_response(GtkDialog *dialog, gint response, gpointer data)
{
    LcUpdate *u = data;
    switch (response) {
    case GTK_RESPONSE_APPLY:
        start_job(u, TRUE);
        break;
    case GTK_RESPONSE_ACCEPT: {
        if (u->running)
            break;
        GtkWidget *confirm = gtk_message_dialog_new(GTK_WINDOW(dialog),
            GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
            GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
            "Atualizar o LightCode agora?");
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(confirm),
            "O repositório será clonado, os arquivos alterados serão "
            "substituídos e os arquivos que saíram da versão nova serão "
            "removidos.\n\nAlterações locais não salvas no repositório "
            "serão sobrescritas.");
        gtk_dialog_add_button(GTK_DIALOG(confirm), "_Cancelar", GTK_RESPONSE_CANCEL);
        gtk_dialog_add_button(GTK_DIALOG(confirm), "_Atualizar", GTK_RESPONSE_ACCEPT);
        gint answer = gtk_dialog_run(GTK_DIALOG(confirm));
        gtk_widget_destroy(confirm);
        if (answer == GTK_RESPONSE_ACCEPT)
            start_job(u, FALSE);
        break;
    }
    case GTK_RESPONSE_CANCEL:
        cancel_job(u);
        break;
    case GTK_RESPONSE_CLOSE:
    case GTK_RESPONSE_DELETE_EVENT:
        if (u->running) {
            u->closing = TRUE;
            cancel_job(u);
        } else {
            gtk_widget_destroy(GTK_WIDGET(dialog));
        }
        break;
    default:
        break;
    }
}

static GtkWidget *label_wrapped(const gchar *text)
{
    GtkWidget *label = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_selectable(GTK_LABEL(label), TRUE);
    return label;
}

void lc_update_show(LcApp *app)
{
    if (!app || !app->window)
        return;
    if (app->update) {
        if (app->update->dialog)
            gtk_window_present(GTK_WINDOW(app->update->dialog));
        return;
    }

    LcUpdate *u = g_new0(LcUpdate, 1);
    u->app = app;
    app->update = u;

    gchar *src = lc_update_source_dir();
    gchar *url = lc_update_repo_url(app);

    GtkWidget *dialog = gtk_dialog_new_with_buttons("Atualizar LightCode",
        GTK_WINDOW(app->window),
        GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        "_Fechar", GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 760, 560);
    u->dialog = dialog;

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    gtk_container_set_border_width(GTK_CONTAINER(content), 14);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_add(GTK_CONTAINER(content), box);

    gchar *title = g_strdup_printf(
        "<b>Atualização automática</b>  ·  versão atual %s", LC_VERSION);
    GtkWidget *head = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(head), title);
    gtk_label_set_xalign(GTK_LABEL(head), 0.0f);
    gtk_box_pack_start(GTK_BOX(box), head, FALSE, FALSE, 0);
    g_free(title);

    gchar *desc_text = g_strdup_printf(
        "Clona o repositório, substitui só os arquivos que mudaram e remove "
        "os que não existem mais. Depois recompila e instala.\n"
        "Diretório de código: %s",
        src ? src : "não encontrado");
    GtkWidget *desc = label_wrapped(desc_text);
    lc_gtk_add_css_class(desc, "lc-empty");
    gtk_box_pack_start(GTK_BOX(box), desc, FALSE, FALSE, 0);
    g_free(desc_text);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    GtkWidget *url_label = gtk_label_new("Repositório:");
    gtk_label_set_xalign(GTK_LABEL(url_label), 0.0f);
    gtk_grid_attach(GTK_GRID(grid), url_label, 0, 0, 1, 1);
    u->url_entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(u->url_entry), url);
    gtk_widget_set_hexpand(u->url_entry, TRUE);
    gtk_grid_attach(GTK_GRID(grid), u->url_entry, 1, 0, 1, 1);
    gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);

    u->build_check = gtk_check_button_new_with_label("Recompilar depois de atualizar");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(u->build_check), TRUE);
    gtk_box_pack_start(GTK_BOX(box), u->build_check, FALSE, FALSE, 0);
    g_signal_connect(u->build_check, "toggled", G_CALLBACK(on_build_toggled), u);

    u->install_check = gtk_check_button_new_with_label(
        "Instalar em /usr/local depois de compilar (pode pedir senha)");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(u->install_check), TRUE);
    gtk_widget_set_margin_start(u->install_check, 22);
    gtk_box_pack_start(GTK_BOX(box), u->install_check, FALSE, FALSE, 0);

    u->autocheck_check = gtk_check_button_new_with_label(
        "Verificar atualizações ao iniciar");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(u->autocheck_check),
        app->config && app->config->auto_update_check);
    gtk_box_pack_start(GTK_BOX(box), u->autocheck_check, FALSE, FALSE, 0);
    g_signal_connect(u->autocheck_check, "toggled",
                     G_CALLBACK(on_autocheck_toggled), u);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_widget_set_size_request(scroll, -1, 240);
    u->log_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(u->log_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(u->log_view), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(u->log_view), TRUE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(u->log_view), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(u->log_view), 8);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(u->log_view), 8);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(u->log_view), 6);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(u->log_view), 6);
    lc_gtk_add_css_class(u->log_view, "lc-runner");
    u->log = gtk_text_view_get_buffer(GTK_TEXT_VIEW(u->log_view));
    gtk_container_add(GTK_CONTAINER(scroll), u->log_view);
    gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);

    GtkWidget *status_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    u->spinner = gtk_spinner_new();
    gtk_box_pack_start(GTK_BOX(status_row), u->spinner, FALSE, FALSE, 0);
    u->summary = gtk_label_new("Verifique as atualizações ou atualize agora.");
    gtk_label_set_xalign(GTK_LABEL(u->summary), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(u->summary), PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand(u->summary, TRUE);
    gtk_box_pack_start(GTK_BOX(status_row), u->summary, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), status_row, FALSE, FALSE, 0);

    u->check_btn = gtk_dialog_add_button(GTK_DIALOG(dialog),
        "Verificar atualizações", GTK_RESPONSE_APPLY);
    u->update_btn = gtk_dialog_add_button(GTK_DIALOG(dialog),
        "Atualizar agora", GTK_RESPONSE_ACCEPT);
    u->cancel_btn = gtk_dialog_add_button(GTK_DIALOG(dialog),
        "Cancelar", GTK_RESPONSE_CANCEL);
    gtk_style_context_add_class(
        gtk_widget_get_style_context(u->update_btn), "suggested-action");

    g_signal_connect(dialog, "response", G_CALLBACK(on_response), u);
    g_signal_connect(dialog, "destroy", G_CALLBACK(on_dialog_destroy), u);

    gtk_widget_show_all(content);
    gtk_widget_set_visible(u->cancel_btn, FALSE);
    gtk_widget_hide(u->spinner);
    gtk_widget_show(dialog);

    if (!src)
        log_line(u, "ERRO: não encontrei o código-fonte do LightCode. "
                    "Rode o app a partir do repositório clonado ou use "
                    "`lightcode --atualizar --dir CAMINHO`.");

    g_free(src);
    g_free(url);
}

/* ---------- verificação silenciosa ---------- */

static void on_bg_check(GObject *source, GAsyncResult *result, gpointer data)
{
    BgCheckJob *job = data;
    GError *err = NULL;
    gchar *out = NULL;
    g_subprocess_communicate_utf8_finish(G_SUBPROCESS(source), result,
                                         &out, NULL, &err);
    if (out && strstr(out, "STATUS: updates-available") && !job->app->closing)
        lc_app_status(job->app, "Atualização disponível — menu → Verificar atualizações…");
    g_free(out);
    g_clear_error(&err);
    g_object_unref(source);
    g_clear_object(&job->hold);
    g_free(job);
}

void lc_update_check_background(LcApp *app)
{
    if (!app)
        return;
    GError *err = NULL;
    GSubprocess *proc = spawn_update(app, TRUE, FALSE, FALSE, NULL,
        G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_MERGE, &err);
    if (!proc) {
        g_clear_error(&err);
        return;
    }
    BgCheckJob *job = g_new0(BgCheckJob, 1);
    job->app = app;
    if (app->gtk)
        job->hold = G_OBJECT(g_object_ref(app->gtk));
    g_subprocess_communicate_utf8_async(proc, NULL, NULL, on_bg_check, job);
}

/* ---------- linha de comando ---------- */

int lc_update_cli(int argc, char **argv)
{
    gboolean check = FALSE;
    gboolean build = TRUE;
    gboolean install = TRUE;
    const gchar *dir = NULL;
    const gchar *url = NULL;

    for (int i = 1; i < argc; i++) {
        if (g_strcmp0(argv[i], "--check") == 0) {
            check = TRUE;
        } else if (g_strcmp0(argv[i], "--sem-build") == 0) {
            build = FALSE;
        } else if (g_strcmp0(argv[i], "--sem-instalar") == 0) {
            install = FALSE;
        } else if (g_strcmp0(argv[i], "--dir") == 0 && i + 1 < argc) {
            dir = argv[++i];
        } else if (g_strcmp0(argv[i], "--url") == 0 && i + 1 < argc) {
            url = argv[++i];
        } else if (g_strcmp0(argv[i], "--help") == 0 ||
                   g_strcmp0(argv[i], "-h") == 0) {
            g_print("Uso: lightcode --atualizar [OPÇÕES]\n\n"
                    "  --check         apenas verifica o que mudaria\n"
                    "  --sem-build     atualiza os arquivos sem compilar\n"
                    "  --sem-instalar  compila mas não instala\n"
                    "  --dir DIR       checkout alvo (padrão: código-fonte)\n"
                    "  --url URL       repositório remoto\n");
            return 0;
        } else {
            g_printerr("Opção desconhecida: %s\n", argv[i]);
            return 2;
        }
    }

    gchar *auto_dir = NULL;
    if (!dir) {
        auto_dir = lc_update_source_dir();
        dir = auto_dir;
    }
    if (!dir) {
        g_printerr("ERRO: não encontrei o código-fonte do LightCode.\n"
                   "Use --dir CAMINHO para indicar o checkout.\n");
        return 2;
    }

    gchar *script = g_build_filename(dir, "atualizar.sh", NULL);
    if (!g_file_test(script, G_FILE_TEST_IS_REGULAR)) {
        g_printerr("ERRO: atualizador não encontrado em %s\n", script);
        g_free(script);
        g_free(auto_dir);
        return 2;
    }

    const gchar *args[16];
    guint n = 0;
    gchar *bash = g_find_program_in_path("bash");
    if (!bash) {
        g_printerr("ERRO: bash não encontrado no PATH.\n");
        g_free(script);
        g_free(auto_dir);
        return 2;
    }
    args[n++] = bash;
    args[n++] = script;
    if (check)
        args[n++] = "--check";
    args[n++] = "--dir";
    args[n++] = dir;
    if (url) {
        args[n++] = "--url";
        args[n++] = url;
    }
    args[n++] = build ? "--build" : "--sem-build";
    args[n++] = (build && install) ? "--instalar" : "--sem-instalar";
    args[n] = NULL;

    GError *err = NULL;
    gint wait_status = 0;
    gboolean ok = g_spawn_sync(NULL, (gchar **)args, NULL,
                               G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL,
                               &wait_status, &err);
    if (!ok) {
        g_printerr("ERRO: não foi possível executar o atualizador: %s\n",
                   err ? err->message : "erro desconhecido");
        g_clear_error(&err);
        g_free(bash);
        g_free(script);
        g_free(auto_dir);
        return 1;
    }

    gint code = WIFEXITED(wait_status) ? WEXITSTATUS(wait_status) : 1;
    g_free(bash);
    g_free(script);
    g_free(auto_dir);
    return code;
}
