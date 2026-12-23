#include "configura.h"
#include <stdio.h>
#include <string.h>
#include "esp_check.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_srp.h"
#include "network_provisioning/manager.h"
#include "network_provisioning/scheme_ble.h"
#include "nvs.h"

static const char *TAG = "configura";
#define UTILIZADOR "wifiprov"

static volatile bool s_ativa = false;

static network_prov_mgr_config_t opcoes(void)
{
    network_prov_mgr_config_t c = {
        .scheme = network_prov_scheme_ble,
        .scheme_event_handler = NETWORK_PROV_SCHEME_BLE_EVENT_HANDLER_FREE_BTDM,
        .network_prov_wifi_conn_cfg = { .wifi_conn_attempts = 3 },
    };
    c.scheme.wifi_mode = WIFI_MODE_APSTA;   // a pagina no AP continua disponivel
    return c;
}

static void terminou(void *arg, esp_event_base_t base, int32_t id, void *dados)
{
    s_ativa = false;
    network_prov_mgr_deinit();              // liberta a memoria do Bluetooth
    ESP_LOGI(TAG, "Bluetooth desligado");
}

// Nome e codigo saem dos bytes aleatorios que o RainMaker gravou na particao
// "fctry": sao fixos em cada placa, por isso o QR impresso serve sempre.
static esp_err_t identidade(char nome[12], char codigo[9])
{
    uint8_t r[64];
    size_t n = sizeof(r);
    nvs_handle_t h;
    ESP_RETURN_ON_ERROR(nvs_open_from_partition(CONFIG_ESP_RMAKER_FACTORY_PARTITION_NAME,
                        CONFIG_ESP_RMAKER_FACTORY_NAMESPACE, NVS_READONLY, &h), TAG, "fctry");
    esp_err_t e = nvs_get_blob(h, "random", r, &n);
    nvs_close(h);
    if (e != ESP_OK || n < 4) return ESP_ERR_NOT_FOUND;
    snprintf(nome, 12, "PROV_%02x%02x%02x", r[n - 3], r[n - 2], r[n - 1]);
    snprintf(codigo, 9, "%02x%02x%02x%02x", r[0], r[1], r[2], r[3]);
    return ESP_OK;
}

esp_err_t configura_qr(char *texto, size_t tam)
{
    char nome[12], codigo[9];
    ESP_RETURN_ON_ERROR(identidade(nome, codigo), TAG, "sem identidade RainMaker");
    const int n = snprintf(texto, tam, "{\"ver\":\"v1\",\"name\":\"%s\",\"username\":\"%s\","
                           "\"pop\":\"%s\",\"transport\":\"ble\"}", nome, UTILIZADOR, codigo);
    return n > 0 && (size_t)n < tam ? ESP_OK : ESP_ERR_INVALID_SIZE;
}

esp_err_t configura_inicia(void)
{
    // O gestor guarda os ponteiros: tem de ser tudo estatico
    static network_prov_security2_params_t sec;
    static uint8_t uuid[] = { 0xb4, 0xdf, 0x5a, 0x1c, 0x3f, 0x6b, 0xf4, 0xbf,
                              0xea, 0x4a, 0x82, 0x03, 0x04, 0x90, 0x1a, 0x02 };
    static uint8_t anuncio[] = { 0xe5, 0x02, 'N', 'o', 'v', 'a', 0x00, 0x01,   // RainMaker
                                 0x00, 0x05, 0x01, 0x00 };                     // tipo: luz
    char nome[12], codigo[9];
    ESP_RETURN_ON_ERROR(identidade(nome, codigo), TAG, "sem identidade RainMaker");

    char *sal = NULL, *ver = NULL;
    int nver = 0;
    ESP_RETURN_ON_ERROR(esp_srp_gen_salt_verifier(UTILIZADOR, strlen(UTILIZADOR), codigo,
                        strlen(codigo), &sal, 16, &ver, &nver), TAG, "srp");
    sec.salt = sal; sec.salt_len = 16;
    sec.verifier = ver; sec.verifier_len = nver;

    ESP_RETURN_ON_ERROR(esp_event_handler_register(NETWORK_PROV_EVENT, NETWORK_PROV_END,
                        terminou, NULL), TAG, "eventos");
    ESP_RETURN_ON_ERROR(network_prov_mgr_init(opcoes()), TAG, "init");
    network_prov_scheme_ble_set_service_uuid(uuid);
    network_prov_scheme_ble_set_mfg_data(anuncio, sizeof(anuncio));
    esp_err_t e = network_prov_mgr_start_provisioning(NETWORK_PROV_SECURITY_2, &sec, nome, NULL);
    if (e != ESP_OK) {
        network_prov_mgr_deinit();
        return e;
    }
    s_ativa = true;
    char qr[128];
    if (configura_qr(qr, sizeof(qr)) == ESP_OK) ESP_LOGI(TAG, "a espera da app. QR: %s", qr);
    return ESP_OK;
}

esp_err_t configura_testa(wifi_config_t *w) { return network_prov_mgr_configure_wifi_sta(w); }
bool configura_ativa(void) { return s_ativa; }

void configura_dispensa(void)
{
    if (network_prov_mgr_init(opcoes()) == ESP_OK) network_prov_mgr_deinit();
}
