#include "app.h"
#include "update.h"

#include <gtk/gtk.h>
#include <string.h>

static LcApp *ensure_app(GtkApplication *gtk, gboolean restore)
{
    LcApp *app = g_object_get_data(G_OBJECT(gtk), "lc-app");
    if (app) {
        gtk_window_present(GTK_WINDOW(app->window));
        return app;
    }
    app = lc_app_new(gtk);
    g_object_set_data_full(G_OBJECT(gtk), "lc-app", app, (GDestroyNotify)lc_app_free);
    lc_app_build_ui(app);
    if (restore)
        lc_app_restore_session(app);
    gtk_widget_show_all(app->window);
    lc_app_update_status(app);
    return app;
}

static void on_activate(GtkApplication *gtk, gpointer data)
{
    ensure_app(gtk, TRUE);
}

static void on_open(GtkApplication *gtk, GFile **files, gint n_files,
                    const gchar *hint, gpointer data)
{
    LcApp *app = ensure_app(gtk, FALSE);
    for (gint i = 0; i < n_files; i++) {
        gchar *path = g_file_get_path(files[i]);
        if (path) {
            lc_app_open_file(app, path, 0);
            g_free(path);
        }
    }
    gtk_window_present(GTK_WINDOW(app->window));
}

int main(int argc, char **argv)
{
    if (argc == 2 && (g_strcmp0(argv[1], "--version") == 0 ||
                      g_strcmp0(argv[1], "-v") == 0)) {
        g_print("LightCode %s\n", LC_VERSION);
        return 0;
    }
    if (argc >= 2 && (g_strcmp0(argv[1], "--atualizar") == 0 ||
                      g_strcmp0(argv[1], "--update") == 0)) {
        return lc_update_cli(argc - 1, argv + 1);
    }
    if (argc == 2 && (g_strcmp0(argv[1], "--help") == 0 ||
                      g_strcmp0(argv[1], "-h") == 0)) {
        g_print("Uso: lightcode [ARQUIVO…]\n"
                "     lightcode --atualizar [--check] [--sem-build] [--sem-instalar]\n\n"
                "Um ambiente de desenvolvimento leve e hackável.\n"
                "Config:  ~/.config/lightcode/config.json\n"
                "Temas:   ~/.config/lightcode/themes/*.json\n"
                "Plugins: ~/.local/share/lightcode/plugins/\n");
        return 0;
    }

    g_set_application_name("LightCode");
    g_set_prgname("lightcode");
    gtk_window_set_default_icon_name("lightcode");

    GtkApplication *gtk = gtk_application_new("org.lightcode.LightCode",
                                              G_APPLICATION_HANDLES_OPEN |
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(gtk, "activate", G_CALLBACK(on_activate), NULL);
    g_signal_connect(gtk, "open", G_CALLBACK(on_open), NULL);
    int status = g_application_run(G_APPLICATION(gtk), argc, argv);
    g_object_unref(gtk);
    return status;
}
