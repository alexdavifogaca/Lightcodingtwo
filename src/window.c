#include "app.h"
#include "filetree.h"
#include "palette.h"
#include "quickbar.h"
#include "utils.h"

static void command_button_clicked(GtkButton *b, gpointer data)
{
    LcApp *app = data;
    const gchar *cmd = g_object_get_data(G_OBJECT(b), "lc-command");
    if (cmd)
        lc_app_run_command(app, cmd);
}

static GtkWidget *command_icon_button(LcApp *app, const gchar *icon,
                                      const gchar *tooltip, const gchar *command)
{
    GtkWidget *b = lc_button_new_icon(icon, tooltip);
    g_object_set_data_full(G_OBJECT(b), "lc-command", g_strdup(command), g_free);
    g_signal_connect(b, "clicked", G_CALLBACK(command_button_clicked), app);
    return b;
}

static void menu_command_clicked(GtkButton *b, gpointer data)
{
    LcApp *app = data;
    const gchar *cmd = g_object_get_data(G_OBJECT(b), "lc-command");
    GtkWidget *pop = gtk_widget_get_ancestor(GTK_WIDGET(b), GTK_TYPE_POPOVER);
    if (pop)
        gtk_popover_popdown(GTK_POPOVER(pop));
    if (cmd)
        lc_app_run_command(app, cmd);
}

static GtkWidget *menu_item(LcApp *app, const gchar *label,
                            const gchar *accel, const gchar *command)
{
    GtkWidget *b = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    lc_gtk_add_css_class(b, "lc-menu-item");
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 24);
    GtkWidget *l = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    gtk_widget_set_hexpand(l, TRUE);
    gtk_box_pack_start(GTK_BOX(box), l, TRUE, TRUE, 0);
    if (accel) {
        GtkWidget *a = gtk_label_new(accel);
        gtk_label_set_xalign(GTK_LABEL(a), 1.0f);
        lc_gtk_add_css_class(a, "lc-menu-accel");
        gtk_box_pack_end(GTK_BOX(box), a, FALSE, FALSE, 0);
    }
    gtk_container_add(GTK_CONTAINER(b), box);
    g_object_set_data_full(G_OBJECT(b), "lc-command", g_strdup(command), g_free);
    g_signal_connect(b, "clicked", G_CALLBACK(menu_command_clicked), app);
    return b;
}

static GtkWidget *build_menu(LcApp *app)
{
    GtkWidget *pop = gtk_popover_new(NULL);
    gtk_popover_set_position(GTK_POPOVER(pop), GTK_POS_BOTTOM);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    gtk_container_set_border_width(GTK_CONTAINER(box), 4);
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Novo arquivo", "Ctrl+N", "new_file"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Abrir arquivo…", "Ctrl+O", "open_file"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Abrir pasta…", "Ctrl+Shift+O", "open_folder"));
    GtkWidget *sep1 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_top(sep1, 4);
    gtk_widget_set_margin_bottom(sep1, 4);
    gtk_container_add(GTK_CONTAINER(box), sep1);
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Paleta de comandos…", "Ctrl+Shift+P", "palette"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Abrir arquivo rapidamente…", "Ctrl+P", "quick_open"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Buscar no arquivo…", "Ctrl+F", "find"));
    GtkWidget *sep2 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_top(sep2, 4);
    gtk_widget_set_margin_bottom(sep2, 4);
    gtk_container_add(GTK_CONTAINER(box), sep2);
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Salvar", "Ctrl+S", "save"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Salvar como…", "Ctrl+Shift+S", "save_as"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Fechar aba", "Ctrl+W", "close_tab"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Ir para linha…", "Ctrl+G", "goto_line"));
    GtkWidget *sep3 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_top(sep3, 4);
    gtk_widget_set_margin_bottom(sep3, 4);
    gtk_container_add(GTK_CONTAINER(box), sep3);
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Executar arquivo atual", "F5", "run"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Parar execução", "Shift+F5", "stop_run"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Terminal", "Ctrl+`", "terminal"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Alternar painel", "Ctrl+J", "toggle_panel"));
    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_top(sep, 4);
    gtk_widget_set_margin_bottom(sep, 4);
    gtk_container_add(GTK_CONTAINER(box), sep);
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Alternar barra lateral", "Ctrl+B", "toggle_sidebar"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Trocar tema…", "Ctrl+Shift+T", "theme"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Salvar tema atual…", NULL, "save_theme"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Abrir pasta de temas", NULL, "open_themes_folder"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Gerenciador de plugins…", "Ctrl+Shift+L", "plugins"));
    GtkWidget *sep4 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_top(sep4, 4);
    gtk_widget_set_margin_bottom(sep4, 4);
    gtk_container_add(GTK_CONTAINER(box), sep4);
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Completar código", "Ctrl+Space", "lsp_completion"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Informações rápidas", "Ctrl+Shift+H", "lsp_hover"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Ir para definição", "F12", "lsp_definition"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Problemas", "Ctrl+Shift+M", "problems"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Reiniciar servidores LSP", NULL, "lsp_restart"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Configurações…", "Ctrl+,", "settings"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Verificar atualizações…", NULL, "update"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Sobre o LightCode", NULL, "about"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Sair", "Ctrl+Q", "quit"));
    gtk_container_add(GTK_CONTAINER(pop), box);
    return pop;
}

static GtkWidget *build_header(LcApp *app)
{
    GtkWidget *hb = gtk_header_bar_new();
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(hb), TRUE);
    gtk_header_bar_set_has_subtitle(GTK_HEADER_BAR(hb), FALSE);
    app->header = hb;

    GtkWidget *left = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "view-list-symbolic", "Alternar barra lateral (Ctrl+B)", "toggle_sidebar"),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "document-new-symbolic", "Novo arquivo (Ctrl+N)", "new_file"),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "document-open-symbolic", "Abrir arquivo (Ctrl+O)", "open_file"),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "document-save-symbolic", "Salvar (Ctrl+S)", "save"),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "folder-open-symbolic", "Abrir pasta (Ctrl+Shift+O)", "open_folder"),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "media-playback-start-symbolic", "Executar arquivo atual (F5)", "run"),
        FALSE, FALSE, 0);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(hb), left);

    GtkWidget *title = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_valign(title, GTK_ALIGN_CENTER);
    GtkWidget *logo = gtk_label_new("LC");
    lc_gtk_add_css_class(logo, "lc-logo");
    gtk_widget_set_valign(logo, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(title), logo, FALSE, FALSE, 0);
    GtkWidget *tbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_valign(tbox, GTK_ALIGN_CENTER);
    app->title_file = gtk_label_new("LightCode");
    gtk_label_set_xalign(GTK_LABEL(app->title_file), 0.0f);
    lc_gtk_add_css_class(app->title_file, "lc-title");
    app->title_folder = gtk_label_new("Nenhuma pasta");
    gtk_label_set_xalign(GTK_LABEL(app->title_folder), 0.0f);
    lc_gtk_add_css_class(app->title_folder, "lc-subtitle");
    gtk_box_pack_start(GTK_BOX(tbox), app->title_file, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tbox), app->title_folder, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(title), tbox, FALSE, FALSE, 0);
    gtk_header_bar_set_custom_title(GTK_HEADER_BAR(hb), title);

    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_pack_start(GTK_BOX(right),
        command_icon_button(app, "edit-find-symbolic", "Abrir arquivo rapidamente (Ctrl+P)", "quick_open"),
        FALSE, FALSE, 0);
    GtkWidget *menu_btn = gtk_menu_button_new();
    gtk_button_set_relief(GTK_BUTTON(menu_btn), GTK_RELIEF_NONE);
    gtk_widget_set_tooltip_text(menu_btn, "Menu");
    lc_gtk_add_css_class(menu_btn, "lc-icon-button");
    gtk_container_add(GTK_CONTAINER(menu_btn),
                      gtk_image_new_from_icon_name("open-menu-symbolic", GTK_ICON_SIZE_BUTTON));
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(menu_btn), build_menu(app));
    gtk_box_pack_end(GTK_BOX(right), menu_btn, FALSE, FALSE, 0);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(hb), right);

    return hb;
}

static GtkWidget *build_welcome(LcApp *app)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    lc_gtk_add_css_class(box, "lc-welcome");
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(box, TRUE);
    gtk_widget_set_vexpand(box, TRUE);

    GtkWidget *logo = gtk_label_new("LC");
    lc_gtk_add_css_class(logo, "lc-welcome-logo");
    gtk_box_pack_start(GTK_BOX(box), logo, FALSE, FALSE, 0);

    GtkWidget *title = gtk_label_new("LightCode");
    lc_gtk_add_css_class(title, "lc-welcome-title");
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);

    GtkWidget *sub = gtk_label_new("Um ambiente de desenvolvimento leve e hackável.");
    lc_gtk_add_css_class(sub, "lc-welcome-sub");
    gtk_widget_set_margin_bottom(sub, 10);
    gtk_box_pack_start(GTK_BOX(box), sub, FALSE, FALSE, 0);

    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(actions, GTK_ALIGN_CENTER);
    GtkWidget *newb = gtk_button_new_with_label("Novo arquivo");
    lc_gtk_add_css_class(newb, "lc-primary-button");
    g_object_set_data_full(G_OBJECT(newb), "lc-command", g_strdup("new_file"), g_free);
    g_signal_connect(newb, "clicked", G_CALLBACK(command_button_clicked), app);
    gtk_box_pack_start(GTK_BOX(actions), newb, FALSE, FALSE, 0);

    GtkWidget *open = gtk_button_new_with_label("Abrir pasta");
    lc_gtk_add_css_class(open, "lc-action-button");
    g_object_set_data_full(G_OBJECT(open), "lc-command", g_strdup("open_folder"), g_free);
    g_signal_connect(open, "clicked", G_CALLBACK(command_button_clicked), app);
    gtk_box_pack_start(GTK_BOX(actions), open, FALSE, FALSE, 0);

    GtkWidget *openf = gtk_button_new_with_label("Abrir arquivo");
    lc_gtk_add_css_class(openf, "lc-action-button");
    g_object_set_data_full(G_OBJECT(openf), "lc-command", g_strdup("open_file"), g_free);
    g_signal_connect(openf, "clicked", G_CALLBACK(command_button_clicked), app);
    gtk_box_pack_start(GTK_BOX(actions), openf, FALSE, FALSE, 0);

    GtkWidget *about = gtk_button_new_with_label("Sobre");
    lc_gtk_add_css_class(about, "lc-action-button");
    g_object_set_data_full(G_OBJECT(about), "lc-command", g_strdup("about"), g_free);
    g_signal_connect(about, "clicked", G_CALLBACK(command_button_clicked), app);
    gtk_box_pack_start(GTK_BOX(actions), about, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), actions, FALSE, FALSE, 0);

    GtkWidget *hint = gtk_label_new("Ctrl+N  novo   ·   Ctrl+O  abrir   ·   Ctrl+S  salvar   ·   Ctrl+B  lateral");
    lc_gtk_add_css_class(hint, "lc-welcome-hint");
    gtk_widget_set_margin_top(hint, 16);
    gtk_box_pack_start(GTK_BOX(box), hint, FALSE, FALSE, 0);

    GtkWidget *version = gtk_label_new("v" LC_VERSION "  ·  C · GTK3 · VTE · LSP · Lua");
    lc_gtk_add_css_class(version, "lc-welcome-hint");
    gtk_widget_set_margin_top(version, 4);
    gtk_box_pack_start(GTK_BOX(box), version, FALSE, FALSE, 0);

    return box;
}

static GtkWidget *build_sidebar(LcApp *app)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    lc_gtk_add_css_class(box, "lc-sidebar");
    gtk_widget_set_size_request(box, 230, -1);
    app->sidebar_box = box;

    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    lc_gtk_add_css_class(header, "lc-sidebar-header");
    GtkWidget *label = gtk_label_new("EXPLORADOR");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_widget_set_hexpand(label, TRUE);
    lc_gtk_add_css_class(label, "lc-section-title");
    gtk_box_pack_start(GTK_BOX(header), label, TRUE, TRUE, 0);
    GtkWidget *refresh = command_icon_button(app, "view-refresh-symbolic",
                                             "Atualizar explorador", "refresh_filetree");
    gtk_box_pack_end(GTK_BOX(header), refresh, FALSE, FALSE, 0);
    GtkWidget *open = command_icon_button(app, "folder-open-symbolic", "Abrir pasta", "open_folder");
    gtk_box_pack_end(GTK_BOX(header), open, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), header, FALSE, FALSE, 0);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(content, TRUE);
    app->sidebar_content = content;
    app->filetree = lc_filetree_new(app);
    gtk_box_pack_start(GTK_BOX(content), app->filetree, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), content, TRUE, TRUE, 0);

    GtkWidget *revealer = gtk_revealer_new();
    gtk_revealer_set_transition_type(GTK_REVEALER(revealer), GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT);
    gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 160);
    gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), app->config->show_sidebar);
    gtk_container_add(GTK_CONTAINER(revealer), box);
    app->sidebar_revealer = revealer;
    return revealer;
}

static gboolean on_problems_clicked(GtkWidget *widget, GdkEventButton *event,
                                    gpointer data)
{
    lc_app_show_problems(data);
    return TRUE;
}

static GtkWidget *build_statusbar(LcApp *app)
{
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    lc_gtk_add_css_class(bar, "lc-statusbar");
    app->statusbar = bar;

    app->status_mode = gtk_label_new("NORMAL");
    lc_gtk_add_css_class(app->status_mode, "lc-status-accent");
    gtk_box_pack_start(GTK_BOX(bar), app->status_mode, FALSE, FALSE, 0);

    app->status_msg = gtk_label_new("Pronto");
    gtk_label_set_xalign(GTK_LABEL(app->status_msg), 0.0f);
    gtk_widget_set_hexpand(app->status_msg, TRUE);
    gtk_label_set_ellipsize(GTK_LABEL(app->status_msg), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(bar), app->status_msg, TRUE, TRUE, 0);

    app->status_pos = gtk_label_new("Lin 1, Col 1");
    gtk_box_pack_start(GTK_BOX(bar), app->status_pos, FALSE, FALSE, 0);

    app->status_save = gtk_label_new("");
    lc_gtk_add_css_class(app->status_save, "lc-status-ok");
    gtk_box_pack_end(GTK_BOX(bar), app->status_save, FALSE, FALSE, 0);

    app->status_lsp = gtk_label_new("LSP desligado");
    gtk_box_pack_end(GTK_BOX(bar), app->status_lsp, FALSE, FALSE, 0);

    app->status_lang = gtk_label_new("Texto simples");
    gtk_box_pack_end(GTK_BOX(bar), app->status_lang, FALSE, FALSE, 0);

    app->status_branch = gtk_label_new("");
    lc_gtk_add_css_class(app->status_branch, "lc-status-accent");
    gtk_box_pack_end(GTK_BOX(bar), app->status_branch, FALSE, FALSE, 0);

    app->status_problems = gtk_label_new("");
    lc_gtk_add_css_class(app->status_problems, "lc-status-warning");
    GtkWidget *problems_box = gtk_event_box_new();
    gtk_container_add(GTK_CONTAINER(problems_box), app->status_problems);
    g_signal_connect(problems_box, "button-press-event",
                     G_CALLBACK(on_problems_clicked), app);
    gtk_box_pack_end(GTK_BOX(bar), problems_box, FALSE, FALSE, 0);

    return bar;
}

static void find_changed(GtkEditable *editable, gpointer data)
{
    lc_app_find_update(data);
}

static void find_activate(GtkEntry *entry, gpointer data)
{
    lc_app_find_next(data, TRUE);
}

static gboolean find_key_pressed(GtkWidget *widget, GdkEventKey *event, gpointer data)
{
    LcApp *app = data;
    if (event->keyval == GDK_KEY_Return || event->keyval == GDK_KEY_KP_Enter) {
        lc_app_find_next(app, !(event->state & GDK_SHIFT_MASK));
        return TRUE;
    }
    if (event->keyval == GDK_KEY_Escape) {
        lc_app_find_show(app, FALSE);
        return TRUE;
    }
    return FALSE;
}

static void find_prev_clicked(GtkButton *b, gpointer data)
{
    lc_app_find_next(data, FALSE);
}

static void find_next_clicked(GtkButton *b, gpointer data)
{
    lc_app_find_next(data, TRUE);
}

static void find_close_clicked(GtkButton *b, gpointer data)
{
    lc_app_find_show(data, FALSE);
}

static void find_stop_search(GtkSearchEntry *entry, gpointer data)
{
    lc_app_find_show(data, FALSE);
}

static GtkWidget *build_find_bar(LcApp *app)
{
    GtkWidget *revealer = gtk_revealer_new();
    gtk_revealer_set_transition_type(GTK_REVEALER(revealer),
                                     GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
    gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 120);
    gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), FALSE);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lc_gtk_add_css_class(bar, "lc-find-bar");

    GtkWidget *entry = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Buscar no arquivo…");
    gtk_widget_set_hexpand(entry, TRUE);
    gtk_entry_set_width_chars(GTK_ENTRY(entry), 26);
    app->find_entry = entry;

    app->find_info = gtk_label_new("");
    lc_gtk_add_css_class(app->find_info, "lc-find-info");
    gtk_widget_set_margin_end(app->find_info, 4);

    GtkWidget *prev = lc_button_new_icon("go-up-symbolic", "Resultado anterior (Shift+F3)");
    GtkWidget *next = lc_button_new_icon("go-down-symbolic", "Próximo resultado (F3)");
    GtkWidget *close = lc_button_new_icon("window-close-symbolic", "Fechar busca (Esc)");

    gtk_box_pack_start(GTK_BOX(bar), entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bar), app->find_info, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), prev, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), next, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), close, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(revealer), bar);
    app->find_revealer = revealer;

    g_signal_connect(entry, "changed", G_CALLBACK(find_changed), app);
    g_signal_connect(entry, "activate", G_CALLBACK(find_activate), app);
    g_signal_connect(entry, "key-press-event", G_CALLBACK(find_key_pressed), app);
    g_signal_connect(entry, "stop-search", G_CALLBACK(find_stop_search), app);
    g_signal_connect(prev, "clicked", G_CALLBACK(find_prev_clicked), app);
    g_signal_connect(next, "clicked", G_CALLBACK(find_next_clicked), app);
    g_signal_connect(close, "clicked", G_CALLBACK(find_close_clicked), app);
    return revealer;
}

static void panel_close_clicked(GtkButton *b, gpointer data)
{
    lc_app_show_panel(data, FALSE);
}

static void on_problem_activated(GtkTreeView *view, GtkTreePath *path,
                                 GtkTreeViewColumn *column, gpointer data)
{
    LcApp *app = data;
    GtkTreeIter iter;
    if (!app->problems_store ||
        !gtk_tree_model_get_iter(GTK_TREE_MODEL(app->problems_store), &iter, path))
        return;
    gchar *file = NULL;
    gint line = 1;
    gtk_tree_model_get(GTK_TREE_MODEL(app->problems_store), &iter,
                       LC_PROB_PATH, &file, LC_PROB_LINE, &line, -1);
    if (file)
        lc_app_open_file(app, file, line);
    g_free(file);
}

static void problem_severity_data(GtkTreeViewColumn *column,
                                  GtkCellRenderer *renderer,
                                  GtkTreeModel *model, GtkTreeIter *iter,
                                  gpointer data)
{
    LcApp *app = data;
    gchar *severity = NULL;
    gtk_tree_model_get(model, iter, LC_PROB_SEVERITY, &severity, -1);
    const gchar *color = NULL;
    if (g_strcmp0(severity, "Erro") == 0)
        color = app->theme ? app->theme->error : "#f7768e";
    else if (g_strcmp0(severity, "Aviso") == 0)
        color = app->theme ? app->theme->warning : "#e0af68";
    else if (g_strcmp0(severity, "Informação") == 0)
        color = app->theme ? app->theme->info : "#7dcfff";
    g_object_set(renderer, "text", severity ? severity : "",
                 "foreground", color, NULL);
    g_free(severity);
}

static GtkWidget *build_panel(LcApp *app)
{
    GtkWidget *revealer = gtk_revealer_new();
    gtk_revealer_set_transition_type(GTK_REVEALER(revealer),
                                     GTK_REVEALER_TRANSITION_TYPE_SLIDE_UP);
    gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 140);
    gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), FALSE);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    lc_gtk_add_css_class(box, "lc-panel");
    GtkWidget *nb = gtk_notebook_new();
    app->panel_notebook = nb;
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(nb), TRUE);
    gtk_notebook_set_show_border(GTK_NOTEBOOK(nb), FALSE);
    gtk_notebook_set_tab_pos(GTK_NOTEBOOK(nb), GTK_POS_TOP);
    gtk_widget_set_size_request(nb, -1, CLAMP(app->config->panel_height, 80, 600));

    GtkListStore *store = gtk_list_store_new(LC_PROB_N_COLS, G_TYPE_STRING,
                                             G_TYPE_STRING, G_TYPE_STRING,
                                             G_TYPE_INT, G_TYPE_STRING);
    app->problems_store = store;
    GtkWidget *pview = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    app->problems_view = pview;
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(pview), TRUE);
    const gchar *titles[] = { "Gravidade", "Mensagem", "Arquivo", "Linha" };
    for (gint i = 0; i < 4; i++) {
        GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
        GtkTreeViewColumn *column;
        if (i == LC_PROB_SEVERITY) {
            column = gtk_tree_view_column_new_with_attributes(titles[i], renderer, NULL);
            gtk_tree_view_column_set_cell_data_func(column, renderer,
                                                    problem_severity_data, app, NULL);
        } else {
            column = gtk_tree_view_column_new_with_attributes(titles[i], renderer,
                                                              "text", i, NULL);
        }
        gtk_tree_view_column_set_expand(column, i == 1);
        gtk_tree_view_append_column(GTK_TREE_VIEW(pview), column);
    }
    g_signal_connect(pview, "row-activated", G_CALLBACK(on_problem_activated), app);
    GtkWidget *pscroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pscroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(pscroll), pview);
    app->problems_page = pscroll;
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), pscroll, gtk_label_new("Problemas"));

    GtkWidget *close = lc_button_new_icon("window-close-symbolic", "Ocultar painel (Ctrl+J)");
    g_signal_connect(close, "clicked", G_CALLBACK(panel_close_clicked), app);
    gtk_notebook_set_action_widget(GTK_NOTEBOOK(nb), close, GTK_PACK_END);
    gtk_widget_show(close);

    gtk_box_pack_start(GTK_BOX(box), nb, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(revealer), box);
    app->panel_revealer = revealer;
    return revealer;
}

static void on_panel_position(GObject *object, GParamSpec *pspec, gpointer data)
{
    LcApp *app = data;
    if (!app->panel_revealer ||
        !gtk_revealer_get_reveal_child(GTK_REVEALER(app->panel_revealer)))
        return;
    gint total = gtk_widget_get_allocated_height(GTK_WIDGET(object));
    if (total <= 0)
        return;
    gint height = total - gtk_paned_get_position(GTK_PANED(object));
    if (height > 60 && height < 900)
        app->config->panel_height = height;
}

GtkWidget *lc_window_build(LcApp *app)
{
    GtkWidget *win = gtk_application_window_new(app->gtk);
    gtk_window_set_title(GTK_WINDOW(win), "LightCode");
    gtk_window_set_default_size(GTK_WINDOW(win), 1180, 760);
    gtk_window_set_icon_name(GTK_WINDOW(win), "lightcode");
    gtk_widget_set_size_request(win, 760, 480);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(win), root);

    GtkWidget *header = build_header(app);
    gtk_window_set_titlebar(GTK_WINDOW(win), header);
    lc_palette_new(app);
    app->quickbar = lc_quickbar_new(app);
    gtk_box_pack_start(GTK_BOX(root), app->quickbar, FALSE, FALSE, 0);

    GtkWidget *paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    app->content_paned = paned;
    gtk_paned_set_position(GTK_PANED(paned), app->config->sidebar_width);
    gtk_paned_pack1(GTK_PANED(paned), build_sidebar(app), FALSE, FALSE);

    GtkWidget *main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *stack = gtk_stack_new();
    app->stack = stack;
    gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(stack), 120);

    app->welcome = build_welcome(app);
    gtk_stack_add_named(GTK_STACK(stack), app->welcome, "welcome");

    GtkWidget *notebook = gtk_notebook_new();
    app->notebook = notebook;
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(notebook), TRUE);
    gtk_notebook_set_show_border(GTK_NOTEBOOK(notebook), FALSE);
    gtk_notebook_set_tab_pos(GTK_NOTEBOOK(notebook), GTK_POS_TOP);
    gtk_stack_add_named(GTK_STACK(stack), notebook, "editors");
    gtk_stack_set_visible_child_name(GTK_STACK(stack), "welcome");

    gtk_box_pack_start(GTK_BOX(main_box), build_find_bar(app), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(main_box), stack, TRUE, TRUE, 0);

    GtkWidget *vpaned = gtk_paned_new(GTK_ORIENTATION_VERTICAL);
    app->main_paned = vpaned;
    gtk_paned_pack1(GTK_PANED(vpaned), main_box, TRUE, FALSE);
    gtk_paned_pack2(GTK_PANED(vpaned), build_panel(app), FALSE, FALSE);
    g_signal_connect(vpaned, "notify::position", G_CALLBACK(on_panel_position), app);
    gtk_paned_pack2(GTK_PANED(paned), vpaned, TRUE, FALSE);

    gtk_box_pack_start(GTK_BOX(root), paned, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(root), build_statusbar(app), FALSE, FALSE, 0);

    if (app->project_root)
        lc_app_refresh_filetree(app);
    lc_app_update_status(app);
    return win;
}
