#include "app.h"

#include <gtk/gtk.h>

static void on_activate(GtkApplication *gtk, gpointer data)
{
    LcApp *app = g_object_get_data(G_OBJECT(gtk), "lc-app");
    if (app) {
        gtk_window_present(GTK_WINDOW(app->window));
        return;
    }
    app = lc_app_new(gtk);
    g_object_set_data_full(G_OBJECT(gtk), "lc-app", app, (GDestroyNotify)lc_app_free);
    lc_app_build_ui(app);
    gtk_widget_show_all(app->window);
    lc_app_update_status(app);
}

int main(int argc, char **argv)
{
    g_set_application_name("LightCode");
    g_set_prgname("lightcode");
    gtk_window_set_default_icon_name("lightcode");

    GtkApplication *gtk = gtk_application_new("org.lightcode.LightCode",
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(gtk, "activate", G_CALLBACK(on_activate), NULL);
    int status = g_application_run(G_APPLICATION(gtk), argc, argv);
    g_object_unref(gtk);
    return status;
}
