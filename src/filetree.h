/* LightCode - project file tree */
#ifndef LC_FILETREE_H
#define LC_FILETREE_H

#include "common.h"

GtkWidget *lc_filetree_new(LcApp *app);
void lc_filetree_set_root(GtkWidget *filetree, const gchar *root);
void lc_filetree_refresh(GtkWidget *filetree);

#endif
