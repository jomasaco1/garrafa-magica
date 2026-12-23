#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "esp_wifi.h"

// Primeira configuracao pela app ESP RainMaker: Bluetooth + QR.
// So corre quando nao ha rede guardada. O resultado chega por eventos
// NETWORK_PROV_EVENT, tratados em rede.c.
esp_err_t configura_inicia(void);
// Rede escolhida na pagina: passa pelo mesmo teste que a da app.
esp_err_t configura_testa(wifi_config_t *w);
bool configura_ativa(void);
// Ja ha rede: devolve a memoria do Bluetooth.
void configura_dispensa(void);

// Texto do QR desta placa, para o mostrar na pagina. Falha se nao houver identidade.
#include <stddef.h>
esp_err_t configura_qr(char *texto, size_t tam);
