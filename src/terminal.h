/* LightCode - integrated terminal */
#ifndef LC_TERMINAL_H
#define LC_TERMINAL_H

#include "common.h"

GtkWidget *lc_terminal_new(LcApp *app);
void lc_terminal_spawn(GtkWidget *terminal, LcApp *app);
void lc_terminal_apply_theme(GtkWidget *terminal, LcApp *app);
void lc_terminal_focus(GtkWidget *terminal);

#endif
