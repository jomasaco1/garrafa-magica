#include "voz.h"
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "cor.h"
#include "esp_log.h"
#include "esp_rmaker_core.h"
#include "esp_rmaker_mqtt.h"
#include "esp_rmaker_standard_devices.h"
#include "esp_rmaker_standard_params.h"
#include "esp_rmaker_standard_types.h"
#include "esp_rmaker_utils.h"
#include "esp_rmaker_user_mapping.h"
#include "fita.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "voz";
#define ID_LUZ "Luz"                // interno: mudar cria outro aparelho no Google
#define NOME_EFEITO "Efeito"

// O Google nao conhece a lista "Efeito". Por isso cada efeito e tambem um
// interruptor com o nome dele: "liga a Vela". O efeito 0 (cor fixa) nao precisa.
#define MAX_INT 8
static esp_rmaker_param_t *s_p_int[MAX_INT];
static volatile bool s_int[MAX_INT];             // o que a app ja sabe
static int s_num_int = 0;
static bool a_correr(int k) { return fita_ligada() && fita_efeito_atual() == k + 1; }

typedef struct { int ligada, brilho, tom, sat, efeito; } luz_t;   // so int: compara-se com memcmp

static bool s_pronta = false;
static esp_rmaker_param_t *s_p_liga, *s_p_brilho, *s_p_tom, *s_p_sat, *s_p_efeito;
static luz_t s_enviada;             // o que a app ja sabe
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static luz_t le_fita(luz_t anterior)
{
    luz_t l = anterior;
    l.ligada = fita_ligada();
    l.brilho = fita_brilho_atual();
    l.efeito = fita_efeito_atual() < 0 ? 0 : fita_efeito_atual();
    uint8_t c[4];
    fita_cor_valores(c);
    int tom, sat;
    cor_para_hs(c, &tom, &sat);
    // A conversao arredonda: diferencas de 1 ou 2 nao sao mudancas
    int dt = tom > l.tom ? tom - l.tom : l.tom - tom;
    if (dt > 180) dt = 360 - dt;
    int ds = sat > l.sat ? sat - l.sat : l.sat - sat;
    if (ds > 2 || (sat > 2 && dt > 2 + 100 / sat)) { l.tom = tom; l.sat = sat; }
    return l;
}

// Pedido da app ou do Google. Chegam varios valores juntos (cor + brilho).
static esp_err_t recebe(const esp_rmaker_device_t *d, const esp_rmaker_param_write_req_t p[],
                        uint8_t n, void *priv, esp_rmaker_write_ctx_t *ctx)
{
    taskENTER_CRITICAL(&s_mux);
    luz_t l = s_enviada;
    taskEXIT_CRITICAL(&s_mux);
    bool cor = false, liga = false, desliga = false;
    int efeito = -1;

    for (int i = 0; i < n; i++) {
        const esp_rmaker_param_t *q = p[i].param;
        if (q == s_p_liga) { if (p[i].val.val.b) liga = true; else desliga = true; }
        else if (q == s_p_brilho) { l.brilho = p[i].val.val.i; }
        else if (q == s_p_tom)    { l.tom = p[i].val.val.i; cor = true; }
        else if (q == s_p_sat)    { l.sat = p[i].val.val.i; cor = true; }
        else if (q == s_p_efeito && p[i].val.val.s)
            for (int k = 0; k < fita_num_efeitos(); k++)
                if (strcmp(p[i].val.val.s, fita_nome_efeito(k)) == 0) efeito = k;
    }
    if (l.brilho > 0) fita_brilho(l.brilho); else desliga = true;   // brilho 0 = apagar
    if (cor) {
        uint8_t c[4];
        cor_de_hs(l.tom, l.sat, c);
        fita_cor(c[0], c[1], c[2], c[3]);                           // tambem liga
    }
    if (efeito >= 0) fita_efeito(efeito);                           // tambem liga
    if (desliga) fita_liga(false); else if (liga) fita_liga(true);

    for (int i = 0; i < n; i++) esp_rmaker_param_update(p[i].param, p[i].val);
    ESP_LOGI(TAG, "%s: %s, brilho %d, tom %d, saturacao %d",
             ctx ? esp_rmaker_device_cb_src_to_str(ctx->src) : "?",
             fita_ligada() ? "ligada" : "desligada", l.brilho, l.tom, l.sat);

    taskENTER_CRITICAL(&s_mux);
    s_enviada.tom = l.tom; s_enviada.sat = l.sat;
    if (l.brilho > 0) s_enviada.brilho = l.brilho;
    if (liga || desliga) s_enviada.ligada = !desliga;
    if (efeito >= 0) s_enviada.efeito = efeito;
    taskEXIT_CRITICAL(&s_mux);
    return ESP_OK;
}

// "Liga a Vela" muda para esse efeito; "desliga a Vela" apaga a garrafa, mas so
// se for esse o efeito que esta a correr.
static esp_err_t recebe_efeito(const esp_rmaker_device_t *d, const esp_rmaker_param_write_req_t p[],
                               uint8_t n, void *priv, esp_rmaker_write_ctx_t *ctx)
{
    const int k = (int)(intptr_t)priv;
    for (int i = 0; i < n; i++) {
        if (p[i].param == s_p_int[k]) {
            const bool v = p[i].val.val.b;
            if (v) fita_efeito(k + 1);
            else if (a_correr(k)) fita_liga(false);
            s_int[k] = v;
            ESP_LOGI(TAG, "%s: %s %s", ctx ? esp_rmaker_device_cb_src_to_str(ctx->src) : "?",
                     fita_nome_efeito(k + 1), v ? "ligado" : "desligado");
        }
        esp_rmaker_param_update(p[i].param, p[i].val);
    }
    return ESP_OK;                              // a luz e os outros interruptores: sincroniza()
}

static void cria_interruptores(esp_rmaker_node_t *no)
{
    for (int k = 0; k + 1 < fita_num_efeitos() && k < MAX_INT; k++) {
        char id[12];                            // interno: mudar cria outro aparelho no Google
        snprintf(id, sizeof(id), "Efeito%d", k + 1);
        esp_rmaker_device_t *d = esp_rmaker_device_create(id, ESP_RMAKER_DEVICE_SWITCH, (void *)(intptr_t)k);
        esp_rmaker_param_t *nome = esp_rmaker_name_param_create(ESP_RMAKER_DEF_NAME_PARAM, fita_nome_efeito(k + 1));
        s_int[k] = a_correr(k);
        s_p_int[k] = esp_rmaker_power_param_create(ESP_RMAKER_DEF_POWER_NAME, s_int[k]);
        if (!d || !nome || !s_p_int[k]) { ESP_LOGE(TAG, "sem memoria para %s", id); return; }
        esp_rmaker_device_add_param(d, nome);
        esp_rmaker_device_add_param(d, s_p_int[k]);
        esp_rmaker_device_assign_primary_param(d, s_p_int[k]);
        esp_rmaker_device_add_bulk_cb(d, recebe_efeito, NULL);
        esp_rmaker_node_add_device(no, d);
        s_num_int = k + 1;
    }
}

// So o interruptor do efeito que esta a correr fica ligado
static void sincroniza_interruptores(void)
{
    int ultimo = -1;
    for (int k = 0; k < s_num_int; k++) if (a_correr(k) != s_int[k]) ultimo = k;
    for (int k = 0; k <= ultimo; k++) {
        const bool v = a_correr(k);
        if (v == s_int[k]) continue;
        if (k < ultimo) esp_rmaker_param_update(s_p_int[k], esp_rmaker_bool(v));
        else esp_rmaker_param_update_and_report(s_p_int[k], esp_rmaker_bool(v));   // envia todos
        s_int[k] = v;
    }
}

// Mudancas feitas na pagina ou no botao: avisa a app quando estabilizam
static void sincroniza(void *arg)
{
    luz_t vista = s_enviada;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        taskENTER_CRITICAL(&s_mux);
        luz_t antes = s_enviada;
        taskEXIT_CRITICAL(&s_mux);
        luz_t l = le_fita(antes);
        bool estavel = memcmp(&l, &vista, sizeof(l)) == 0;
        vista = l;
        if (!estavel || !esp_rmaker_is_mqtt_connected()) continue;
        sincroniza_interruptores();
        if (memcmp(&l, &antes, sizeof(l)) == 0) continue;
        if (l.brilho != antes.brilho) esp_rmaker_param_update(s_p_brilho, esp_rmaker_int(l.brilho));
        if (l.tom != antes.tom) esp_rmaker_param_update(s_p_tom, esp_rmaker_int(l.tom));
        if (l.sat != antes.sat) esp_rmaker_param_update(s_p_sat, esp_rmaker_int(l.sat));
        if (l.efeito != antes.efeito)
            esp_rmaker_param_update(s_p_efeito, esp_rmaker_str(fita_nome_efeito(l.efeito)));
        esp_rmaker_param_update_and_report(s_p_liga, esp_rmaker_bool(l.ligada));  // envia todos
        taskENTER_CRITICAL(&s_mux);
        s_enviada = l;
        taskEXIT_CRITICAL(&s_mux);
    }
}

void voz_inicia(void)
{
    // Se falhar, o candeeiro funciona na mesma: so fica sem voz
    esp_rmaker_config_t cfg = { .enable_time_sync = false };
    esp_rmaker_node_t *no = esp_rmaker_node_init(&cfg, NOME_PECA, "Lightbulb");
    if (!no) { ESP_LOGE(TAG, "RainMaker indisponivel"); return; }

    memset(&s_enviada, 0, sizeof(s_enviada));
    s_enviada.tom = s_enviada.sat = -100;            // obriga a ler a cor atual
    s_enviada = le_fita(s_enviada);
    esp_rmaker_device_t *luz = esp_rmaker_device_create(ID_LUZ, ESP_RMAKER_DEVICE_LIGHTBULB, NULL);
    esp_rmaker_param_t *nome = esp_rmaker_name_param_create(ESP_RMAKER_DEF_NAME_PARAM, NOME_PECA);
    s_p_liga = esp_rmaker_power_param_create(ESP_RMAKER_DEF_POWER_NAME, s_enviada.ligada);
    s_p_efeito = esp_rmaker_param_create(NOME_EFEITO, NULL,
                                         esp_rmaker_str(fita_nome_efeito(s_enviada.efeito)),
                                         PROP_FLAG_READ | PROP_FLAG_WRITE);
    s_p_brilho = esp_rmaker_brightness_param_create(ESP_RMAKER_DEF_BRIGHTNESS_NAME, s_enviada.brilho);
    s_p_tom = esp_rmaker_hue_param_create(ESP_RMAKER_DEF_HUE_NAME, s_enviada.tom);
    s_p_sat = esp_rmaker_saturation_param_create(ESP_RMAKER_DEF_SATURATION_NAME, s_enviada.sat);
    if (!luz || !nome || !s_p_efeito || !s_p_liga || !s_p_brilho || !s_p_tom || !s_p_sat) {
        ESP_LOGE(TAG, "sem memoria para a luz");
        return;
    }
    static const char *nomes[16];                    // a lista tem de continuar viva
    const int n = fita_num_efeitos();
    for (int i = 0; i < n && i < 16; i++) nomes[i] = fita_nome_efeito(i);
    esp_rmaker_param_add_ui_type(s_p_efeito, ESP_RMAKER_UI_DROPDOWN);
    esp_rmaker_param_add_valid_str_list(s_p_efeito, nomes, n);
    esp_rmaker_device_add_param(luz, nome);
    esp_rmaker_device_add_param(luz, s_p_liga);
    esp_rmaker_device_assign_primary_param(luz, s_p_liga);
    esp_rmaker_device_add_param(luz, s_p_brilho);
    esp_rmaker_device_add_param(luz, s_p_tom);
    esp_rmaker_device_add_param(luz, s_p_sat);
    esp_rmaker_device_add_param(luz, s_p_efeito);
    esp_rmaker_device_add_bulk_cb(luz, recebe, NULL);
    esp_rmaker_node_add_device(no, luz);
    cria_interruptores(no);
    if (esp_rmaker_start() != ESP_OK) { ESP_LOGE(TAG, "nao arrancou"); return; }
    s_pronta = true;
    xTaskCreate(sincroniza, "voz", 4096, NULL, 3, NULL);
}

const char *voz_estado(void)
{
    if (!s_pronta) return "indisponivel";
    if (esp_rmaker_user_node_mapping_get_state() != ESP_RMAKER_USER_MAPPING_DONE) return "por_associar";
    return esp_rmaker_is_mqtt_connected() ? "ligada" : "sem_ligacao";
}
