#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct {
    const char *wifi;      // por_configurar, sem_rede, a_ligar, ligado, em_espera, desistiu, a_testar
    const char *motivo;    // ultima falha, "" se nenhuma
    const char *teste;     // nenhum, a_testar, ok, falhou (rede nova pedida na pagina)
    bool ap;               // AP ligado
    int clientes;          // ligados ao AP
    uint32_t ap_s;         // segundos ate o AP poder desligar (0 = sem prazo)
    uint32_t proxima_s;    // segundos ate a proxima tentativa (0 = nenhuma)
} rede_info_t;

void rede_inicia(void);                   // prepara o Wi-Fi
void rede_arranca(void);                  // comeca a ligar (ou a configurar)
void rede_esquece(void);                  // apaga a rede guardada e reinicia
// Pede o teste de uma rede nova. So fica guardada se ligar e receber IP.
esp_err_t rede_testa(const char *ssid, const char *senha);
void rede_tenta_ja(void);                 // recomeca as tentativas com a rede guardada
void rede_info(rede_info_t *i);

// Procura de redes, para escolher na pagina. Demora 2 a 3 s.
#define MAX_REDES 16
typedef struct { char ssid[33]; int8_t rssi; bool aberta; } rede_vista_t;
void rede_procura(void);
const char *rede_procura_estado(void);    // nunca, a_procurar, pronta, falhou
int rede_vistas(rede_vista_t v[MAX_REDES]);   // da mais forte para a mais fraca

// AP proprio: nome e senha guardados na NVS (de origem, os de config.h).
// Quem estiver ligado ao AP cai quando mudam. ESP_ERR_INVALID_ARG se nao servem.
esp_err_t rede_ap_muda(const char *nome, const char *senha);
void rede_ap_dados(char nome[33], char senha[65]);
void rede_ap_liga(void);                  // liga (ou prolonga) por AP_MINUTOS
const char *rede_ip(void);                // "" se desligado
