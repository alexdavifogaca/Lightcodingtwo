/* LightCode - LSP client */
#ifndef LC_LSP_H
#define LC_LSP_H

#include "common.h"

LcLspManager *lc_lsp_new(LcApp *app);
void lc_lsp_free(LcLspManager *mgr);

gboolean lc_lsp_is_active(LcLspManager *mgr, const gchar *language);
void lc_lsp_restart(LcLspManager *mgr);

void lc_lsp_document_opened(LcLspManager *mgr, LcEditor *ed);
void lc_lsp_document_changed(LcLspManager *mgr, LcEditor *ed);
void lc_lsp_document_saved(LcLspManager *mgr, LcEditor *ed);
void lc_lsp_document_closed(LcLspManager *mgr, LcEditor *ed);

void lc_lsp_completion(LcLspManager *mgr, LcEditor *ed);
void lc_lsp_hover(LcLspManager *mgr, LcEditor *ed);
void lc_lsp_definition(LcLspManager *mgr, LcEditor *ed);

#endif
