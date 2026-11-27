#include "app.h"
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
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "New File", "Ctrl+N", "new_file"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Open File…", "Ctrl+O", "open_file"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Open Folder…", "Ctrl+Shift+O", "open_folder"));
    GtkWidget *sep1 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_top(sep1, 4);
    gtk_widget_set_margin_bottom(sep1, 4);
    gtk_container_add(GTK_CONTAINER(box), sep1);
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Save", "Ctrl+S", "save"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Save As…", "Ctrl+Shift+S", "save_as"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Close Tab", "Ctrl+W", "close_tab"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Go to Line…", "Ctrl+G", "goto_line"));
    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_top(sep, 4);
    gtk_widget_set_margin_bottom(sep, 4);
    gtk_container_add(GTK_CONTAINER(box), sep);
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Toggle Sidebar", "Ctrl+B", "toggle_sidebar"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "About LightCode", NULL, "about"));
    gtk_container_add(GTK_CONTAINER(box), menu_item(app, "Quit", "Ctrl+Q", "quit"));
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
        command_icon_button(app, "view-list-symbolic", "Toggle sidebar (Ctrl+B)", "toggle_sidebar"),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "document-new-symbolic", "New file (Ctrl+N)", "new_file"),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "document-open-symbolic", "Open file (Ctrl+O)", "open_file"),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "document-save-symbolic", "Save (Ctrl+S)", "save"),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),
        command_icon_button(app, "folder-open-symbolic", "Open folder (Ctrl+Shift+O)", "open_folder"),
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
    app->title_folder = gtk_label_new("No folder");
    gtk_label_set_xalign(GTK_LABEL(app->title_folder), 0.0f);
    lc_gtk_add_css_class(app->title_folder, "lc-subtitle");
    gtk_box_pack_start(GTK_BOX(tbox), app->title_file, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tbox), app->title_folder, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(title), tbox, FALSE, FALSE, 0);
    gtk_header_bar_set_custom_title(GTK_HEADER_BAR(hb), title);

    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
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

    GtkWidget *sub = gtk_label_new("A lightweight, hackable development environment.");
    lc_gtk_add_css_class(sub, "lc-welcome-sub");
    gtk_widget_set_margin_bottom(sub, 10);
    gtk_box_pack_start(GTK_BOX(box), sub, FALSE, FALSE, 0);

    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(actions, GTK_ALIGN_CENTER);
    GtkWidget *newb = gtk_button_new_with_label("New File");
    lc_gtk_add_css_class(newb, "lc-primary-button");
    g_object_set_data_full(G_OBJECT(newb), "lc-command", g_strdup("new_file"), g_free);
    g_signal_connect(newb, "clicked", G_CALLBACK(command_button_clicked), app);
    gtk_box_pack_start(GTK_BOX(actions), newb, FALSE, FALSE, 0);

    GtkWidget *open = gtk_button_new_with_label("Open Folder");
    lc_gtk_add_css_class(open, "lc-action-button");
    g_object_set_data_full(G_OBJECT(open), "lc-command", g_strdup("open_folder"), g_free);
    g_signal_connect(open, "clicked", G_CALLBACK(command_button_clicked), app);
    gtk_box_pack_start(GTK_BOX(actions), open, FALSE, FALSE, 0);

    GtkWidget *openf = gtk_button_new_with_label("Open File");
    lc_gtk_add_css_class(openf, "lc-action-button");
    g_object_set_data_full(G_OBJECT(openf), "lc-command", g_strdup("open_file"), g_free);
    g_signal_connect(openf, "clicked", G_CALLBACK(command_button_clicked), app);
    gtk_box_pack_start(GTK_BOX(actions), openf, FALSE, FALSE, 0);

    GtkWidget *about = gtk_button_new_with_label("About");
    lc_gtk_add_css_class(about, "lc-action-button");
    g_object_set_data_full(G_OBJECT(about), "lc-command", g_strdup("about"), g_free);
    g_signal_connect(about, "clicked", G_CALLBACK(command_button_clicked), app);
    gtk_box_pack_start(GTK_BOX(actions), about, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), actions, FALSE, FALSE, 0);

    GtkWidget *hint = gtk_label_new("Ctrl+N  new   ·   Ctrl+O  open   ·   Ctrl+S  save   ·   Ctrl+B  sidebar");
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
    GtkWidget *label = gtk_label_new("EXPLORER");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_widget_set_hexpand(label, TRUE);
    lc_gtk_add_css_class(label, "lc-section-title");
    gtk_box_pack_start(GTK_BOX(header), label, TRUE, TRUE, 0);
    GtkWidget *open = command_icon_button(app, "folder-open-symbolic", "Open folder", "open_folder");
    gtk_box_pack_end(GTK_BOX(header), open, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), header, FALSE, FALSE, 0);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(content, TRUE);
    app->sidebar_content = content;
    GtkWidget *placeholder = gtk_label_new("Open a folder to browse files.");
    gtk_label_set_xalign(GTK_LABEL(placeholder), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(placeholder), TRUE);
    gtk_widget_set_margin_start(placeholder, 12);
    gtk_widget_set_margin_end(placeholder, 12);
    gtk_widget_set_margin_top(placeholder, 10);
    lc_gtk_add_css_class(placeholder, "lc-empty");
    app->sidebar_placeholder = placeholder;
    gtk_box_pack_start(GTK_BOX(content), placeholder, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), content, TRUE, TRUE, 0);

    GtkWidget *revealer = gtk_revealer_new();
    gtk_revealer_set_transition_type(GTK_REVEALER(revealer), GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT);
    gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 160);
    gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), app->config->show_sidebar);
    gtk_container_add(GTK_CONTAINER(revealer), box);
    app->sidebar_revealer = revealer;
    return revealer;
}

static GtkWidget *build_statusbar(LcApp *app)
{
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    lc_gtk_add_css_class(bar, "lc-statusbar");
    app->statusbar = bar;

    app->status_msg = gtk_label_new("Ready");
    gtk_label_set_xalign(GTK_LABEL(app->status_msg), 0.0f);
    gtk_widget_set_hexpand(app->status_msg, TRUE);
    gtk_label_set_ellipsize(GTK_LABEL(app->status_msg), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(bar), app->status_msg, TRUE, TRUE, 0);

    app->status_pos = gtk_label_new("Ln 1, Col 1");
    gtk_box_pack_start(GTK_BOX(bar), app->status_pos, FALSE, FALSE, 0);

    app->status_save = gtk_label_new("");
    lc_gtk_add_css_class(app->status_save, "lc-status-ok");
    gtk_box_pack_end(GTK_BOX(bar), app->status_save, FALSE, FALSE, 0);

    app->status_lsp = gtk_label_new("LSP off");
    gtk_box_pack_end(GTK_BOX(bar), app->status_lsp, FALSE, FALSE, 0);

    app->status_lang = gtk_label_new("Plain Text");
    gtk_box_pack_end(GTK_BOX(bar), app->status_lang, FALSE, FALSE, 0);

    app->status_branch = gtk_label_new("");
    lc_gtk_add_css_class(app->status_branch, "lc-status-accent");
    gtk_box_pack_end(GTK_BOX(bar), app->status_branch, FALSE, FALSE, 0);

    app->status_problems = gtk_label_new("");
    gtk_box_pack_end(GTK_BOX(bar), app->status_problems, FALSE, FALSE, 0);

    return bar;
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

    gtk_box_pack_start(GTK_BOX(main_box), stack, TRUE, TRUE, 0);
    gtk_paned_pack2(GTK_PANED(paned), main_box, TRUE, FALSE);

    gtk_box_pack_start(GTK_BOX(root), paned, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(root), build_statusbar(app), FALSE, FALSE, 0);

    if (app->project_root)
        lc_app_refresh_filetree(app);
    lc_app_update_status(app);
    return win;
}
