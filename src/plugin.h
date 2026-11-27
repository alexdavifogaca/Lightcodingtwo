/* LightCode - Lua plugin manager */
#ifndef LC_PLUGIN_H
#define LC_PLUGIN_H

#include "common.h"

LcPluginManager *lc_plugins_new(LcApp *app);
void lc_plugins_free(LcPluginManager *mgr);
void lc_plugins_load_all(LcPluginManager *mgr);
void lc_plugins_emit(LcPluginManager *mgr, const gchar *event, const gchar *value);
void lc_plugins_dialog(LcApp *app);

#endif
