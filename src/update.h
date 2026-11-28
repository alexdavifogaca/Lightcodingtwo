/* LightCode - atualização automática via git */
#ifndef LC_UPDATE_H
#define LC_UPDATE_H

#include "common.h"

/* Diretório do checkout usado como alvo da atualização (ou NULL). */
gchar *lc_update_source_dir(void);
gchar *lc_update_repo_url(LcApp *app);

/* Abre o diálogo "Verificar atualizações". */
void lc_update_show(LcApp *app);

/* Verificação silenciosa na inicialização (se ativada na configuração). */
void lc_update_check_background(LcApp *app);

/* Implementação de `lightcode --atualizar`; retorna o código de saída. */
int lc_update_cli(int argc, char **argv);

#endif
