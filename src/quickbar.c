#include "quickbar.h"
#include "app.h"
#include "editor.h"
#include "lsp.h"
#include "runner.h"
#include "settings.h"
#include "terminal.h"
#include "utils.h"

#define KEY_THEME   "lc-qb-theme"
#define KEY_FONT    "lc-qb-font"
#define KEY_TABS    "lc-qb-tabs"
#define KEY_LINES   "lc-qb-lines"
#define KEY_WRAP    "lc-qb-wrap"
#define KEY_SAVE    "lc-qb-save"
#define KEY_CURRENT "lc-qb-current"
#define KEY_LSP     "lc-qb-lsp"
#define KEY_VIM     "lc-qb-vim"

static void block(GtkWidget *widget, const gchar *key, gboolean block_it)
{
    gulong id = (gulong)GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(widget), key));
    if (!id)
        return;
    if (block_it)
        g_signal_handler_block(widget, id);
    else
        g_signal_handler_unblock(widget, id);
}

static void remember(GtkWidget *widget, const gchar *key, gulong handler)
{
    g_object_set_data(G_OBJECT(widget), key, GUINT_TO_POINTER((guint)handler));
}

static void apply_and_save(LcApp *app)
{
    gint n = app->notebook ? gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook)) : 0;
    for (gint i = 0; i < n; i++) {
        GtkWidget *child = gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), i);
        LcEditor *ed = g_object_get_data(G_OBJECT(child), "lc-editor");
        if (ed) {
            lc_editor_apply_settings(ed);
            lc_editor_apply_theme(ed);
        }
    }
    if (app->terminal)
        lc_terminal_apply_theme(app->terminal, app);
    lc_runner_apply_theme(app);
    lc_config_save(app->config);
    lc_app_update_status(app);
}

static void on_theme_changed(GtkComboBox *combo, gpointer data)
{
    LcApp *app = data;
    gint index = gtk_combo_box_get_active(combo);
    if (index < 0 || (guint)index >= app->themes->len)
        return;
    LcTheme *theme = g_ptr_array_index(app->themes, index);
    lc_app_set_theme(app, theme->id);
    lc_config_save(app->config);
}

static void on_font_changed(GtkSpinButton *spin, gpointer data)
{
    LcApp *app = data;
    app->config->font_size = (gint)gtk_spin_button_get_value(spin);
    apply_and_save(app);
}

static void on_tabs_changed(GtkSpinButton *spin, gpointer data)
{
    LcApp *app = data;
    app->config->tab_width = (guint)gtk_spin_button_get_value(spin);
    apply_and_save(app);
}

static void on_toggle(GtkToggleButton *button, gpointer data)
{
    LcApp *app = data;
    const gchar *key = g_object_get_data(G_OBJECT(button), "lc-qb-key");
    gboolean active = gtk_toggle_button_get_active(button);
    LcConfig *cfg = app->config;
    if (g_strcmp0(key, "lines") == 0)
        cfg->line_numbers = active;
    else if (g_strcmp0(key, "wrap") == 0)
        cfg->word_wrap = active;
    else if (g_strcmp0(key, "save") == 0)
        cfg->autosave = active;
    else if (g_strcmp0(key, "current") == 0)
        cfg->highlight_current_line = active;
    else if (g_strcmp0(key, "lsp") == 0) {
        cfg->lsp_enabled = active;
        lc_app_lsp_restart(app);
        if (active) {
            LcEditor *ed = lc_app_current_editor(app);
            if (ed && app->lsp)
                lc_lsp_document_opened(app->lsp, ed);
        }
    } else if (g_strcmp0(key, "vim") == 0) {
        cfg->vim_mode = active;
        gint pages = app->notebook ? gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook)) : 0;
        for (gint i = 0; i < pages; i++) {
            GtkWidget *child = gtk_notebook_get_nth_page(GTK_NOTEBOOK(app->notebook), i);
            LcEditor *ed = child ? g_object_get_data(G_OBJECT(child), "lc-editor") : NULL;
            if (ed)
                lc_editor_vim_sync(ed);
        }
    }
    apply_and_save(app);
}

static GtkWidget *add_toggle(LcApp *app, GtkWidget *bar, const gchar *label,
                             const gchar *tooltip, const gchar *key, gboolean active)
{
    GtkWidget *button = gtk_toggle_button_new_with_label(label);
    gtk_widget_set_tooltip_text(button, tooltip);
    lc_gtk_add_css_class(button, "lc-quick-toggle");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(button), active);
    g_object_set_data_full(G_OBJECT(button), "lc-qb-key", g_strdup(key), g_free);
    remember(button, key, g_signal_connect(button, "toggled",
                                           G_CALLBACK(on_toggle), app));
    gtk_box_pack_start(GTK_BOX(bar), button, FALSE, FALSE, 0);
    return button;
}

static GtkWidget *add_spinner(LcApp *app, GtkWidget *bar, const gchar *label,
                              gdouble min, gdouble max, gdouble value,
                              const gchar *key, GCallback callback)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget *l = gtk_label_new(label);
    lc_gtk_add_css_class(l, "lc-quick-label");
    GtkWidget *spin = gtk_spin_button_new_with_range(min, max, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), value);
    gtk_widget_set_size_request(spin, 58, -1);
    gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), spin, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), box, FALSE, FALSE, 0);
    remember(spin, key, g_signal_connect(spin, "value-changed", callback, app));
    return spin;
}

static void settings_button_clicked(GtkButton *button, gpointer data)
{
    lc_settings_show(data);
}

GtkWidget *lc_quickbar_new(LcApp *app)
{
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    lc_gtk_add_css_class(bar, "lc-toolbar");
    lc_gtk_add_css_class(bar, "lc-quickbar");
    app->quickbar = bar;

    GtkWidget *theme_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget *theme_label = gtk_label_new("Tema");
    lc_gtk_add_css_class(theme_label, "lc-quick-label");
    GtkWidget *combo = gtk_combo_box_text_new();
    gtk_widget_set_size_request(combo, 130, -1);
    for (guint i = 0; i < app->themes->len; i++) {
        LcTheme *theme = g_ptr_array_index(app->themes, i);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), theme->id, theme->name);
        if (theme == app->theme)
            gtk_combo_box_set_active(GTK_COMBO_BOX(combo), (gint)i);
    }
    g_object_set_data(G_OBJECT(bar), KEY_THEME, combo);
    remember(combo, KEY_THEME, g_signal_connect(combo, "changed",
                                                G_CALLBACK(on_theme_changed), app));
    gtk_box_pack_start(GTK_BOX(theme_box), theme_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(theme_box), combo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), theme_box, FALSE, FALSE, 0);

    GtkWidget *sep1 = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
    gtk_widget_set_size_request(sep1, -1, 18);
    gtk_box_pack_start(GTK_BOX(bar), sep1, FALSE, FALSE, 2);

    GtkWidget *font = add_spinner(app, bar, "Fonte", 6, 72,
                                  app->config->font_size, KEY_FONT,
                                  G_CALLBACK(on_font_changed));
    GtkWidget *tabs = add_spinner(app, bar, "Tab", 1, 16,
                                  app->config->tab_width, KEY_TABS,
                                  G_CALLBACK(on_tabs_changed));
    g_object_set_data(G_OBJECT(bar), KEY_FONT, font);
    g_object_set_data(G_OBJECT(bar), KEY_TABS, tabs);

    GtkWidget *sep2 = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
    gtk_widget_set_size_request(sep2, -1, 18);
    gtk_box_pack_start(GTK_BOX(bar), sep2, FALSE, FALSE, 2);

    GtkWidget *lines = add_toggle(app, bar, "Linhas", "Números de linha", "lines",
                                  app->config->line_numbers);
    GtkWidget *wrap = add_toggle(app, bar, "Quebrar", "Quebra de linha", "wrap",
                                 app->config->word_wrap);
    GtkWidget *save = add_toggle(app, bar, "Salvar", "Salvamento automático", "save",
                                 app->config->autosave);
    GtkWidget *current = add_toggle(app, bar, "Linha", "Destacar linha atual",
                                    "current", app->config->highlight_current_line);
    GtkWidget *lsp = add_toggle(app, bar, "LSP", "Ativar servidores de linguagem", "lsp",
                                app->config->lsp_enabled);
    GtkWidget *vim = add_toggle(app, bar, "Vim", "Navegação Vim (hjkl, i, Esc, dw, dd)",
                                "vim", app->config->vim_mode);
    g_object_set_data(G_OBJECT(bar), KEY_LINES, lines);
    g_object_set_data(G_OBJECT(bar), KEY_WRAP, wrap);
    g_object_set_data(G_OBJECT(bar), KEY_SAVE, save);
    g_object_set_data(G_OBJECT(bar), KEY_CURRENT, current);
    g_object_set_data(G_OBJECT(bar), KEY_LSP, lsp);
    g_object_set_data(G_OBJECT(bar), KEY_VIM, vim);

    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_pack_start(GTK_BOX(bar), spacer, TRUE, TRUE, 0);

    GtkWidget *settings = lc_button_new_icon("preferences-system-symbolic",
                                             "Configurações completas (Ctrl+,)");
    g_signal_connect(settings, "clicked", G_CALLBACK(settings_button_clicked), app);
    gtk_box_pack_end(GTK_BOX(bar), settings, FALSE, FALSE, 0);
    return bar;
}

void lc_quickbar_refresh(LcApp *app)
{
    if (!app || !app->quickbar)
        return;
    GtkWidget *bar = app->quickbar;
    GtkWidget *combo = g_object_get_data(G_OBJECT(bar), KEY_THEME);
    if (combo) {
        block(combo, KEY_THEME, TRUE);
        gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(combo));
        gint active = -1;
        for (guint i = 0; i < app->themes->len; i++) {
            LcTheme *theme = g_ptr_array_index(app->themes, i);
            gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), theme->id, theme->name);
            if (theme == app->theme)
                active = (gint)i;
        }
        gtk_combo_box_set_active(GTK_COMBO_BOX(combo), active);
        block(combo, KEY_THEME, FALSE);
    }
    GtkWidget *font = g_object_get_data(G_OBJECT(bar), KEY_FONT);
    if (font) {
        block(font, KEY_FONT, TRUE);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(font), app->config->font_size);
        block(font, KEY_FONT, FALSE);
    }
    GtkWidget *tabs = g_object_get_data(G_OBJECT(bar), KEY_TABS);
    if (tabs) {
        block(tabs, KEY_TABS, TRUE);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(tabs), app->config->tab_width);
        block(tabs, KEY_TABS, FALSE);
    }
    const struct {
        const gchar *key;
        gboolean value;
    } toggles[] = {
        { KEY_LINES, app->config->line_numbers },
        { KEY_WRAP, app->config->word_wrap },
        { KEY_SAVE, app->config->autosave },
        { KEY_CURRENT, app->config->highlight_current_line },
        { KEY_LSP, app->config->lsp_enabled },
        { KEY_VIM, app->config->vim_mode },
    };
    for (guint i = 0; i < G_N_ELEMENTS(toggles); i++) {
        GtkWidget *button = g_object_get_data(G_OBJECT(bar), toggles[i].key);
        if (!button)
            continue;
        block(button, toggles[i].key, TRUE);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(button), toggles[i].value);
        block(button, toggles[i].key, FALSE);
    }
}
