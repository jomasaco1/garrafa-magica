#include "festa.h"
#include <stddef.h>
#include <stdlib.h>
#include <sys/time.h>
#include "config.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "hora.h"

static const char *TAG = "festa";
#define SETOR   4096
#define COPIAS  3
#define AFASTA  0x20000               // entre copias. No inicio da particao: houve uma placa em
                                      // que o ultimo MB da flash (0x700000 em diante) nao gravava
static festa_t s_festa;
static volatile bool s_ha = false;
static volatile uint32_t s_ensaio_s = 0;     // o ensaio acaba neste segundo

static const esp_partition_t *onde(void)
{
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "dados");
}

static uint32_t soma(const festa_t *f) { return esp_rom_crc32_le(0, (const uint8_t *)f, offsetof(festa_t, crc)); }

static bool le_copia(const esp_partition_t *p, int i, festa_t *f)
{
    return esp_partition_read(p, i * AFASTA, f, sizeof(*f)) == ESP_OK &&
           f->marca == FESTA_MARCA && f->crc == soma(f) && festa_valida(f);
}

static bool le(festa_t *f)            // basta uma copia boa
{
    const esp_partition_t *p = onde();
    for (int i = 0; p && i < COPIAS; i++) if (le_copia(p, i, f)) return true;
    return false;
}

static volatile bool s_internet = false, s_telemovel = false;

static void pela_internet(struct timeval *tv) { s_internet = true; ESP_LOGI(TAG, "hora certa pela internet"); }

static int64_t minima(void) { return hora_minima(esp_app_get_description()->date); }

const char *hora_estado(void)
{
    return s_internet ? "internet" : time(NULL) < minima() ? "por_acertar" : s_telemovel ? "telemovel" : "guardada";
}

esp_err_t hora_acerta(const char *t)
{
    if (s_internet) return ESP_ERR_INVALID_STATE;
    const struct timeval tv = { .tv_sec = hora_do_telemovel(t, minima()) };
    if (tv.tv_sec == 0) return ESP_ERR_INVALID_ARG;
    settimeofday(&tv, NULL);
    s_telemovel = true;
    ESP_LOGI(TAG, "hora certa pelo telemovel");
    return ESP_OK;
}

void festa_inicia(void)
{
    setenv("TZ", FUSO, 1);
    tzset();
    festa_t f;
    if (le(&f)) { s_festa = f; s_ha = true; }
    ESP_LOGI(TAG, "%s", s_ha ? "ha um dia marcado" : "sem dia marcado");
    if (!esp_sntp_enabled()) {
        esp_sntp_config_t c = ESP_NETIF_SNTP_DEFAULT_CONFIG(SERVIDOR_HORA);
        c.sync_cb = pela_internet;
        const esp_err_t e = esp_netif_sntp_init(&c);     // insiste sozinho ate haver rede
        if (e != ESP_OK) ESP_LOGW(TAG, "hora: %s", esp_err_to_name(e));
    }
}

esp_err_t festa_grava(const festa_t *nova)
{
    festa_t f, lida;
    if (s_ha || le(&lida)) return ESP_ERR_INVALID_STATE;
    if (!festa_valida(nova)) return ESP_ERR_INVALID_ARG;
    memset(&f, 0, sizeof(f));
    f.marca = FESTA_MARCA;
    f.dia = nova->dia; f.mes = nova->mes; f.de = nova->de; f.ate = nova->ate;
    memcpy(f.nome, nova->nome, strnlen(nova->nome, 32));
    f.crc = soma(&f);
    const esp_partition_t *p = onde();
    if (!p) return ESP_ERR_NOT_FOUND;
    int boas = 0;
    for (int i = 0; i < COPIAS; i++) {
        esp_err_t e = esp_partition_erase_range(p, i * AFASTA, SETOR);
        if (e == ESP_OK) e = esp_partition_write(p, i * AFASTA, &f, sizeof(f));
        if (e == ESP_OK && le_copia(p, i, &lida) && memcmp(&lida, &f, sizeof(f)) == 0) boas++;
        else ESP_LOGE(TAG, "copia %d: %s", i, esp_err_to_name(e));
    }
    ESP_LOGI(TAG, "dia marcado, %d copias de %d", boas, COPIAS);
    if (boas == 0) return ESP_FAIL;
    s_festa = f;
    s_ha = true;
    return ESP_OK;
}

static uint32_t agora_s(void) { return (uint32_t)(esp_timer_get_time() / 1000000); }

esp_err_t festa_ensaio(void)
{
    if (!s_ha) return ESP_ERR_INVALID_STATE;
    s_ensaio_s = agora_s() + 60;
    return ESP_OK;
}

bool festa_ativa(void)
{
    if (!s_ha) return false;
    if (agora_s() < s_ensaio_s) return true;
    const time_t t = time(NULL);
    struct tm l;
    localtime_r(&t, &l);
    return festa_e_agora(&s_festa, &l);
}

const char *festa_nome(void) { return festa_ativa() ? s_festa.nome : ""; }
