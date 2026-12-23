#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

// Atualizacao pela internet, a partir das Releases do GitHub. So a pedido da pessoa.
esp_err_t atualiza_procura(void);            // pergunta qual e a versao mais recente
esp_err_t atualiza_instala(void);            // instala a que foi encontrada e reinicia
bool      atualiza_ocupada(void);
void      atualiza_json(char *t, size_t tam);
