#include "atualiza.h"
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_system.h"
#include "fita.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "versao.h"

static const char *TAG = "atualiza";
// Os pedidos chegam todos pela tarefa da pagina, um de cada vez.
static const char *volatile s_estado = "nenhum";
static const char *volatile s_erro = "";
static volatile int s_pct = 0;
static int s_nova[3];
static volatile bool s_ha_nova = false, s_ocupada = false;

static void acaba(const char *estado, const char *erro)
{
    s_erro = erro;
    s_estado = estado;
    s_ocupada = false;
}

// ---- Procurar: o GitHub reencaminha /releases/latest para /releases/tag/vX.Y.Z ----
typedef struct { bool lida; int v[3]; } resposta_t;

static esp_err_t cabecalho(esp_http_client_event_t *e)
{
    resposta_t *r = e->user_data;
    if (e->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(e->header_key, "Location") == 0)
        r->lida = versao_do_endereco(e->header_value, r->v);
    return ESP_OK;
}

static void procura(void *arg)
{
    resposta_t r = { 0 };
    const esp_http_client_config_t c = {
        .url = REPOSITORIO "/releases/latest",
        .method = HTTP_METHOD_HEAD,
        .disable_auto_redirect = true,
        .event_handler = cabecalho,
        .user_data = &r,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000,
        .buffer_size = 6144,               // o GitHub manda um cabecalho com varios KB
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    const esp_err_t e = h ? esp_http_client_perform(h) : ESP_ERR_NO_MEM;
    if (h) esp_http_client_cleanup(h);

    int minha[3];
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "procurar: %s", esp_err_to_name(e));
        acaba("falhou", "Não consegui falar com o GitHub. Vê se a garrafa tem internet.");
    } else if (!r.lida || !versao_le(esp_app_get_description()->version, minha)) {
        acaba("falhou", "Não percebi a resposta do GitHub. Tenta mais tarde.");
    } else {
        memcpy(s_nova, r.v, sizeof(s_nova));
        s_ha_nova = versao_maior(r.v, minha);
        ESP_LOGI(TAG, "no GitHub: %d.%d.%d", r.v[0], r.v[1], r.v[2]);
        acaba(s_ha_nova ? "nova" : "atual", "");
    }
    vTaskDelete(NULL);
}

// ---- Instalar ----
static esp_err_t descarrega(void)
{
    char url[160], versao[16];
    snprintf(versao, sizeof(versao), "%d.%d.%d", s_nova[0], s_nova[1], s_nova[2]);
    snprintf(url, sizeof(url), REPOSITORIO "/releases/download/v%s/fita_c6_%s.bin", versao, versao);
    const esp_http_client_config_t c = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000,
        .buffer_size = 6144,
        .buffer_size_tx = 2048,            // o endereco final do GitHub tem perto de 1 KB
        .keep_alive_enable = true,
    };
    const esp_https_ota_config_t o = { .http_config = &c };
    esp_https_ota_handle_t h = NULL;
    esp_err_t e = esp_https_ota_begin(&o, &h);
    if (e != ESP_OK) return e;

    // Tem de ser este programa e a versao anunciada
    esp_app_desc_t d;
    e = esp_https_ota_get_img_desc(h, &d);
    if (e == ESP_OK && (strncmp(d.project_name, esp_app_get_description()->project_name, sizeof(d.project_name)) != 0 ||
                        strncmp(d.version, versao, sizeof(d.version)) != 0)) e = ESP_ERR_INVALID_VERSION;
    const int total = esp_https_ota_get_image_size(h);
    while (e == ESP_OK) {
        e = esp_https_ota_perform(h);
        if (e != ESP_ERR_HTTPS_OTA_IN_PROGRESS) break;
        e = ESP_OK;
        if (total > 0) s_pct = (int)(100LL * esp_https_ota_get_image_len_read(h) / total);
    }
    if (e == ESP_OK && !esp_https_ota_is_complete_data_received(h)) e = ESP_ERR_INVALID_SIZE;
    if (e != ESP_OK) { esp_https_ota_abort(h); return e; }
    return esp_https_ota_finish(h);        // valida a imagem e escolhe-a para o arranque
}

static void instala(void *arg)
{
    fita_pausa(true);
    const esp_err_t e = descarrega();
    if (e == ESP_OK) {
        s_pct = 100;
        s_estado = "a_reiniciar";
        ESP_LOGI(TAG, "instalada, a reiniciar");
        vTaskDelay(pdMS_TO_TICKS(2500));   // a pagina ainda le o estado
        esp_restart();
    }
    ESP_LOGE(TAG, "instalar: %s", esp_err_to_name(e));
    fita_pausa(false);
    acaba("falhou", "A atualização não ficou instalada. A garrafa continua na versão que tinha.");
    vTaskDelete(NULL);
}

static esp_err_t arranca(TaskFunction_t f, const char *estado)
{
    s_ocupada = true;
    s_pct = 0;
    s_erro = "";
    s_estado = estado;
    if (xTaskCreate(f, "atualiza", 10240, NULL, 4, NULL) == pdPASS) return ESP_OK;
    acaba("falhou", "Sem memória livre. Reinicia a garrafa e tenta outra vez.");
    return ESP_ERR_NO_MEM;
}

esp_err_t atualiza_procura(void)
{
    if (s_ocupada) return ESP_ERR_INVALID_STATE;
    s_ha_nova = false;
    return arranca(procura, "a_procurar");
}

esp_err_t atualiza_instala(void)
{
    if (s_ocupada || !s_ha_nova) return ESP_ERR_INVALID_STATE;
    return arranca(instala, "a_instalar");
}

bool atualiza_ocupada(void) { return s_ocupada; }

void atualiza_json(char *t, size_t tam)
{
    snprintf(t, tam, "{\"estado\":\"%s\",\"nova\":\"%d.%d.%d\",\"pct\":%d,\"erro\":\"%s\"}",
             s_estado, s_nova[0], s_nova[1], s_nova[2], s_pct, s_erro);
}
