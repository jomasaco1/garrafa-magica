// Wi-Fi de casa e AP proprio. Uma unica tarefa decide tudo.
//  - AP: 5 min apos o arranque ou apos configurar a rede; depois desliga, se
//    houver Wi-Fi e ninguem ligado ao AP. Sem Wi-Fi, fica (ou volta) ligado.
//  - Rede nova: testa primeiro, guarda so se receber IP; senao volta a antiga.
//  - Tentativas: ver espera.h.
//  - Sem rede guardada: abre tambem a configuracao pela app (configura.c). A rede
//    escolhida na app ou na pagina passa pelo mesmo teste, e so entao se guarda.
#include "rede.h"
#include <stdlib.h>
#include <string.h>
#include "ap.h"
#include "config.h"
#include "configura.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "espera.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "mdns.h"
#include "network_provisioning/manager.h"
#include "nvs.h"

static const char *TAG = "rede";

#define BIT_IP     BIT0
#define BIT_CAIU   BIT1
#define BIT_PEDIDO BIT2      // rede nova para testar
#define BIT_JA     BIT3      // tentar ja a rede guardada
#define BIT_PROCURA BIT5     // procurar redes para a pagina
#define BIT_AP_MUDA BIT6     // nome ou senha do AP mudaram
#define BIT_AP_LIGA BIT7     // ligar o AP por AP_MINUTOS
#define BIT_CONF   BIT4      // a configuracao (app ou pagina) ligou

typedef struct { char ssid[33]; char senha[65]; } cred_t;
typedef enum { POR_CONFIGURAR, SEM_REDE, A_LIGAR, LIGADO, EM_ESPERA, DESISTIU, A_TESTAR } wifi_estado_t;
static const char *const NOME_ESTADO[] = {
    "por_configurar", "sem_rede", "a_ligar", "ligado", "em_espera", "desistiu", "a_testar" };

static EventGroupHandle_t s_bits;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static cred_t s_pedido;                   // protegido por s_mux
static cred_t s_ap_cred = { AP_SSID, AP_SENHA };       // protegido por s_mux
static cred_t s_casa;                     // so a tarefa mexe
static char s_ip[16] = "";
static volatile wifi_estado_t s_estado = SEM_REDE;
static const char *volatile s_motivo = "";
static const char *volatile s_teste = "nenhum";
static volatile int s_razao = 0;          // motivo da ultima queda, do driver
static volatile bool s_ap = true;
static volatile int64_t s_ap_ate = 0, s_proxima = 0;   // em segundos de arranque
static int s_invisivel = 0, s_falhas = 0;
static const char *volatile s_procura = "nunca";
static rede_vista_t s_vistas[MAX_REDES];  // protegido por s_mux
static int s_num_vistas = 0;

static int64_t agora_s(void) { return esp_timer_get_time() / 1000000; }

static void eventos(void *arg, esp_event_base_t base, int32_t id, void *dados)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_razao = ((wifi_event_sta_disconnected_t *)dados)->reason;
        s_ip[0] = 0;
        xEventGroupClearBits(s_bits, BIT_IP);
        xEventGroupSetBits(s_bits, BIT_CAIU);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        esp_ip4addr_ntoa(&((ip_event_got_ip_t *)dados)->ip_info.ip, s_ip, sizeof(s_ip));
        xEventGroupSetBits(s_bits, BIT_IP);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_LOST_IP) {
        s_razao = 0;
        s_ip[0] = 0;
        xEventGroupClearBits(s_bits, BIT_IP);
        xEventGroupSetBits(s_bits, BIT_CAIU);
    }
}

// Resultado do teste feito pelo gestor de configuracao
static void eventos_conf(void *arg, esp_event_base_t base, int32_t id, void *dados)
{
    if (id == NETWORK_PROV_WIFI_CRED_RECV) {
        s_motivo = "";
        s_teste = "a_testar";
        ESP_LOGI(TAG, "a testar a rede escolhida");
    } else if (id == NETWORK_PROV_WIFI_CRED_FAIL) {
        s_motivo = *(network_prov_wifi_sta_fail_reason_t *)dados == NETWORK_PROV_WIFI_STA_AUTH_ERROR
                   ? "senha recusada" : "rede nao encontrada";
        ESP_LOGW(TAG, "nao ligou: %s", s_motivo);
        network_prov_mgr_reset_wifi_sm_state_on_failure();     // deixa tentar outra vez
        s_teste = "falhou";
    } else if (id == NETWORK_PROV_WIFI_CRED_SUCCESS) {
        xEventGroupSetBits(s_bits, BIT_CONF);
    }
}

// ---- Rede guardada (NVS, namespace "rede") ----
static bool le_guardada(cred_t *c)
{
    memset(c, 0, sizeof(*c));
    nvs_handle_t h;
    if (nvs_open("rede", NVS_READONLY, &h) != ESP_OK) return false;
    size_t a = sizeof(c->ssid), b = sizeof(c->senha);
    bool ok = nvs_get_str(h, "ssid", c->ssid, &a) == ESP_OK && c->ssid[0] &&
              nvs_get_str(h, "senha", c->senha, &b) == ESP_OK;
    nvs_close(h);
    return ok;
}

static esp_err_t guarda(const cred_t *c)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open("rede", NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_str(h, "ssid", c->ssid);
    if (e == ESP_OK) e = nvs_set_str(h, "senha", c->senha);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e;
}

// Depois de rede_esquece() a chave existe mas esta vazia
static bool foi_esquecida(void)
{
    nvs_handle_t h;
    if (nvs_open("rede", NVS_READONLY, &h) != ESP_OK) return false;
    size_t n = 0;
    bool existe = nvs_get_str(h, "ssid", NULL, &n) == ESP_OK;
    nvs_close(h);
    return existe;
}

// ---- AP ----
static void le_ap(void)
{
    cred_t c = {0};
    nvs_handle_t h;
    if (nvs_open("rede", NVS_READONLY, &h) != ESP_OK) return;
    size_t a = sizeof(c.ssid), b = sizeof(c.senha);
    if (nvs_get_str(h, "ap_ssid", c.ssid, &a) == ESP_OK &&
        nvs_get_str(h, "ap_senha", c.senha, &b) == ESP_OK && ap_valido(c.ssid, c.senha))
        s_ap_cred = c;
    nvs_close(h);
}

// So funciona com o AP ligado
static esp_err_t aplica_ap(void)
{
    cred_t c;
    taskENTER_CRITICAL(&s_mux);
    c = s_ap_cred;
    taskEXIT_CRITICAL(&s_mux);
    wifi_config_t w = { .ap = { .channel = 1, .max_connection = 4, .authmode = WIFI_AUTH_WPA2_PSK } };
    w.ap.ssid_len = strlen(c.ssid);
    memcpy(w.ap.ssid, c.ssid, w.ap.ssid_len);
    memcpy(w.ap.password, c.senha, strlen(c.senha));
    return esp_wifi_set_config(WIFI_IF_AP, &w);
}

static int clientes(void)
{
    wifi_sta_list_t l;
    return s_ap && esp_wifi_ap_get_sta_list(&l) == ESP_OK ? l.num : 0;
}

static void poe_ap(bool ligado)
{
    if (ligado == s_ap) return;
    esp_err_t e = esp_wifi_set_mode(ligado ? WIFI_MODE_APSTA : WIFI_MODE_STA);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "AP: %s", esp_err_to_name(e));
        return;
    }
    s_ap = ligado;
    if (ligado && (e = aplica_ap()) != ESP_OK) ESP_LOGE(TAG, "AP: %s", esp_err_to_name(e));
    ESP_LOGI(TAG, "AP %s", ligado ? "ligado" : "desligado");
}

// ---- Ligar ----
// 1 = a rede ouve-se, 0 = nao, -1 = nao deu para procurar
static int visivel(const cred_t *c)
{
    wifi_scan_config_t s = { .ssid = (uint8_t *)c->ssid, .show_hidden = true };
    if (esp_wifi_scan_start(&s, true) != ESP_OK) return -1;
    uint16_t n = 0;
    esp_wifi_scan_get_ap_num(&n);
    esp_wifi_clear_ap_list();
    return n > 0;
}

// O driver ja devolve as redes por ordem de sinal
static void procura(void)
{
    enum { MAX = 30 };
    uint16_t n = MAX;
    wifi_ap_record_t *r = calloc(MAX, sizeof(*r));
    esp_err_t e = r ? esp_wifi_scan_start(NULL, true) : ESP_ERR_NO_MEM;
    if (e == ESP_OK) e = esp_wifi_scan_get_ap_records(&n, r);
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "procurar redes: %s", esp_err_to_name(e));
        free(r);
        s_procura = "falhou";
        return;
    }
    rede_vista_t v[MAX_REDES] = {0};
    int k = 0;
    for (int i = 0; i < n && k < MAX_REDES; i++) {
        const char *nome = (const char *)r[i].ssid;
        bool repetida = nome[0] == 0;                     // escondida: nao da para escolher
        for (int j = 0; j < k && !repetida; j++) repetida = strcmp(v[j].ssid, nome) == 0;
        if (repetida) continue;
        strlcpy(v[k].ssid, nome, sizeof(v[k].ssid));
        v[k].rssi = r[i].rssi;
        v[k].aberta = r[i].authmode == WIFI_AUTH_OPEN;
        k++;
    }
    free(r);
    taskENTER_CRITICAL(&s_mux);
    memcpy(s_vistas, v, sizeof(v));
    s_num_vistas = k;
    taskEXIT_CRITICAL(&s_mux);
    ESP_LOGI(TAG, "%d redes a vista", k);
    s_procura = "pronta";
}

static const char *explica(int razao)
{
    switch (razao) {
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE:   return "senha recusada";
    case WIFI_REASON_NO_AP_FOUND:   return "rede nao encontrada";
    default:                        return "ligacao recusada";
    }
}

// Tenta ligar durante 25 s no maximo. So e sucesso quando ha IP.
static bool liga(const cred_t *c)
{
    wifi_config_t w = {0};
    memcpy(w.sta.ssid, c->ssid, strlen(c->ssid));
    memcpy(w.sta.password, c->senha, strlen(c->senha));

    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(300));       // deixa passar o evento desta saida
    esp_err_t e = esp_wifi_set_config(WIFI_IF_STA, &w);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "config: %s", esp_err_to_name(e));
        s_motivo = "dados invalidos";
        return false;
    }
    const int64_t fim = agora_s() + 25;
    const char *motivo = "sem resposta";
    for (int i = 0; i < 3 && agora_s() < fim; i++) {
        xEventGroupClearBits(s_bits, BIT_IP | BIT_CAIU);
        if (esp_wifi_connect() != ESP_OK) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
        EventBits_t b = xEventGroupWaitBits(s_bits, BIT_IP | BIT_CAIU, pdFALSE, pdFALSE,
                                            pdMS_TO_TICKS((fim - agora_s()) * 1000));
        if (b & BIT_IP) { s_motivo = ""; return true; }
        motivo = b & BIT_CAIU ? explica(s_razao) : "ligou mas nao recebeu IP";
        ESP_LOGW(TAG, "tentativa %d: %s (%d)", i + 1, motivo, s_razao);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    esp_wifi_disconnect();
    s_motivo = motivo;
    return false;
}

static void ficou_ligado(void)
{
    s_estado = LIGADO;
    s_invisivel = s_falhas = 0;
    s_proxima = 0;
    // Se o AP so estava ligado por falta de Wi-Fi, da tempo a ver o IP
    if (s_ap && agora_s() >= s_ap_ate) s_ap_ate = agora_s() + AP_MINUTOS * 60;
    ESP_LOGI(TAG, "na rede de casa: http://%s  ou  http://%s.local", s_ip, NOME_REDE);
}

static void tenta_guardada(void)
{
    s_estado = A_LIGAR;
    uint32_t espera;
    if (visivel(&s_casa) == 0) {
        s_motivo = "rede nao encontrada";
        espera = espera_invisivel(++s_invisivel);
    } else if (liga(&s_casa)) {
        ficou_ligado();
        return;
    } else {
        espera = espera_falha(++s_falhas);
        if (espera == 0) {
            ESP_LOGW(TAG, "%d falhas: desiste ate reiniciar ou ser pedido", s_falhas);
            s_proxima = 0;
            s_estado = DESISTIU;
            return;
        }
    }
    s_proxima = agora_s() + espera;
    s_estado = EM_ESPERA;
    ESP_LOGI(TAG, "%s: nova tentativa em %lu s", s_motivo, (unsigned long)espera);
}

static void recomeca(void)
{
    s_invisivel = s_falhas = 0;
    s_proxima = agora_s();
    s_estado = EM_ESPERA;
}

static void testa_nova(void)
{
    cred_t nova;
    taskENTER_CRITICAL(&s_mux);
    nova = s_pedido;
    memset(&s_pedido, 0, sizeof(s_pedido));
    taskEXIT_CRITICAL(&s_mux);

    s_ap_ate = agora_s() + AP_MINUTOS * 60;
    poe_ap(true);                         // para se poder ver o resultado
    vTaskDelay(pdMS_TO_TICKS(500));       // deixa sair a resposta HTTP
    s_estado = A_TESTAR;
    ESP_LOGI(TAG, "a testar a rede \"%s\"", nova.ssid);

    if (liga(&nova)) {
        esp_err_t e = guarda(&nova);
        if (e != ESP_OK) ESP_LOGE(TAG, "guardar: %s", esp_err_to_name(e));
        s_casa = nova;
        s_ap_ate = agora_s() + AP_MINUTOS * 60;
        ficou_ligado();
        s_teste = e == ESP_OK ? "ok" : "falhou";
        if (e != ESP_OK) s_motivo = "ligou mas nao ficou guardada";
        return;
    }
    const char *motivo = s_motivo;        // o que interessa mostrar e a falha da nova
    if (s_casa.ssid[0]) {
        recomeca();
        tenta_guardada();
    } else {
        s_estado = SEM_REDE;
    }
    s_motivo = motivo;
    s_teste = "falhou";
}

static void tarefa(void *arg)
{
    int64_t sem_ip_desde = agora_s();
    if (s_casa.ssid[0]) {
        configura_dispensa();
        recomeca();
    } else if (configura_inicia() == ESP_OK) {
        s_estado = POR_CONFIGURAR;
        esp_wifi_set_mode(WIFI_MODE_APSTA);     // o gestor desliga o AP ao comecar
    } else {
        ESP_LOGE(TAG, "sem Bluetooth: configurar pela pagina do AP");
    }

    while (1) {
        EventBits_t b = xEventGroupWaitBits(s_bits, BIT_PEDIDO | BIT_JA | BIT_CONF | BIT_PROCURA |
                                            BIT_AP_MUDA | BIT_AP_LIGA, pdTRUE, pdFALSE,
                                            pdMS_TO_TICKS(500));
        const int64_t t = agora_s();
        if (b & BIT_PROCURA) procura();
        if (b & BIT_AP_LIGA) {
            s_ap_ate = agora_s() + AP_MINUTOS * 60;
            poe_ap(true);
        }
        if ((b & BIT_AP_MUDA) && s_ap) {          // desligado: aplica-se ao ligar
            vTaskDelay(pdMS_TO_TICKS(700));       // deixa sair a resposta HTTP
            esp_err_t e = aplica_ap();
            ESP_LOGI(TAG, "AP com nome e senha novos: %s", esp_err_to_name(e));
            esp_wifi_deauth_sta(0);               // quem la estava volta a entrar
            s_ap_ate = agora_s() + AP_MINUTOS * 60;
        }
        if (b & BIT_CONF) {
            wifi_config_t w = {0};
            esp_wifi_get_config(WIFI_IF_STA, &w);
            esp_wifi_set_storage(WIFI_STORAGE_RAM);      // o gestor tinha posto em flash
            memset(&s_casa, 0, sizeof(s_casa));
            memcpy(s_casa.ssid, w.sta.ssid, sizeof(w.sta.ssid));
            memcpy(s_casa.senha, w.sta.password, sizeof(w.sta.password));
            esp_err_t e = guarda(&s_casa);
            if (e != ESP_OK) ESP_LOGE(TAG, "guardar: %s", esp_err_to_name(e));
            xEventGroupClearBits(s_bits, BIT_CAIU);
            s_ap_ate = agora_s() + AP_MINUTOS * 60;
            ficou_ligado();
            s_motivo = e == ESP_OK ? "" : "ligou mas nao ficou guardada";
            s_teste = e == ESP_OK ? "ok" : "falhou";
        } else if (b & BIT_PEDIDO) {
            testa_nova();
        } else if ((b & BIT_JA) && s_casa.ssid[0] && s_estado != LIGADO) {
            recomeca();
            tenta_guardada();
        } else if (s_estado == LIGADO && (xEventGroupGetBits(s_bits) & BIT_CAIU)) {
            ESP_LOGW(TAG, "Wi-Fi perdido (%d)", s_razao);
            s_motivo = "ligacao perdida";
            sem_ip_desde = t;
            recomeca();
        } else if (s_estado == EM_ESPERA && t >= s_proxima) {
            // Tentar perturba quem esta no AP: adia, mas 10 min no maximo
            if (clientes() == 0 || t >= s_proxima + 600 || t < 10) tenta_guardada();
        }

        if (s_estado == LIGADO) {
            sem_ip_desde = agora_s();
            if (s_ap && agora_s() >= s_ap_ate && clientes() == 0) poe_ap(false);
            // O gestor de configuracao desliga o AP quando acaba: repoe-no
            wifi_mode_t m;
            if (s_ap && !configura_ativa() && esp_wifi_get_mode(&m) == ESP_OK && m == WIFI_MODE_STA)
                esp_wifi_set_mode(WIFI_MODE_APSTA);
        } else if (!s_ap && agora_s() - sem_ip_desde >= AP_SEM_WIFI_S) {
            poe_ap(true);
        }
    }
}

void rede_inicia(void)
{
    s_bits = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();
    esp_netif_t *sta = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(sta, NOME_REDE);

    wifi_init_config_t ini = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&ini));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, eventos, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, eventos, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(NETWORK_PROV_EVENT, ESP_EVENT_ANY_ID, eventos_conf, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));

    if (!le_guardada(&s_casa) && !foi_esquecida()) {
        // Ate a 0.2.2 a rede era guardada pelo driver Wi-Fi: passa-a para aqui
        wifi_config_t antiga = {0};
        memset(&s_casa, 0, sizeof(s_casa));
        if (esp_wifi_get_config(WIFI_IF_STA, &antiga) == ESP_OK && antiga.sta.ssid[0]) {
            memcpy(s_casa.ssid, antiga.sta.ssid, sizeof(antiga.sta.ssid));
            memcpy(s_casa.senha, antiga.sta.password, sizeof(antiga.sta.password));
            ESP_LOGI(TAG, "rede da versao anterior: %s", esp_err_to_name(guarda(&s_casa)));
        }
    }
    // Daqui em diante o driver nao grava nada: so guarda() o faz
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    le_ap();
    ESP_ERROR_CHECK(aplica_ap());
    ESP_ERROR_CHECK(esp_wifi_start());
    s_ap_ate = agora_s() + AP_MINUTOS * 60;
    ESP_LOGI(TAG, "AP \"%s\": http://192.168.4.1", s_ap_cred.ssid);

    // Sem mDNS continua tudo a funcionar pelo IP
    if (mdns_init() == ESP_OK) {
        mdns_hostname_set(NOME_REDE);
        mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);
    }
}

void rede_arranca(void) { xTaskCreate(tarefa, "rede", 6144, NULL, 4, NULL); }

void rede_esquece(void)
{
    const cred_t vazia = {0};
    esp_err_t e = guarda(&vazia);
    ESP_LOGW(TAG, "rede esquecida (%s), a reiniciar", esp_err_to_name(e));
    vTaskDelay(pdMS_TO_TICKS(500));
    // O driver tem a sua propria copia (posta pelo gestor da app): apaga-a tambem.
    // Mesmo antes de reiniciar, para nada a voltar a gravar.
    e = esp_wifi_restore();
    if (e != ESP_OK) ESP_LOGE(TAG, "copia do driver: %s", esp_err_to_name(e));
    esp_restart();
}

esp_err_t rede_testa(const char *ssid, const char *senha)
{
    size_t ns = strlen(ssid), np = strlen(senha);
    if (ns == 0 || ns > 32 || np > 64 || (np > 0 && np < 8)) return ESP_ERR_INVALID_ARG;
    if (strcmp(s_teste, "a_testar") == 0) return ESP_ERR_INVALID_STATE;
    if (configura_ativa()) {
        wifi_config_t w = {0};
        memcpy(w.sta.ssid, ssid, ns);
        memcpy(w.sta.password, senha, np);
        return configura_testa(&w) == ESP_OK ? ESP_OK : ESP_ERR_INVALID_STATE;
    }
    s_teste = "a_testar";
    taskENTER_CRITICAL(&s_mux);
    memset(&s_pedido, 0, sizeof(s_pedido));
    memcpy(s_pedido.ssid, ssid, ns);
    memcpy(s_pedido.senha, senha, np);
    taskEXIT_CRITICAL(&s_mux);
    xEventGroupSetBits(s_bits, BIT_PEDIDO);
    return ESP_OK;
}

void rede_procura(void)
{
    if (strcmp(s_procura, "a_procurar") == 0) return;
    s_procura = "a_procurar";
    xEventGroupSetBits(s_bits, BIT_PROCURA);
}

const char *rede_procura_estado(void) { return s_procura; }

int rede_vistas(rede_vista_t v[MAX_REDES])
{
    taskENTER_CRITICAL(&s_mux);
    memcpy(v, s_vistas, sizeof(s_vistas));
    const int n = s_num_vistas;
    taskEXIT_CRITICAL(&s_mux);
    return n;
}

esp_err_t rede_ap_muda(const char *nome, const char *senha)
{
    if (!ap_valido(nome, senha)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h;
    esp_err_t e = nvs_open("rede", NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_str(h, "ap_ssid", nome);
    if (e == ESP_OK) e = nvs_set_str(h, "ap_senha", senha);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    if (e != ESP_OK) return e;
    cred_t c = {0};
    strlcpy(c.ssid, nome, sizeof(c.ssid));
    strlcpy(c.senha, senha, sizeof(c.senha));
    taskENTER_CRITICAL(&s_mux);
    s_ap_cred = c;
    taskEXIT_CRITICAL(&s_mux);
    xEventGroupSetBits(s_bits, BIT_AP_MUDA);
    return ESP_OK;
}

void rede_ap_dados(char nome[33], char senha[65])
{
    taskENTER_CRITICAL(&s_mux);
    memcpy(nome, s_ap_cred.ssid, 33);
    memcpy(senha, s_ap_cred.senha, 65);
    taskEXIT_CRITICAL(&s_mux);
}

void rede_ap_liga(void) { xEventGroupSetBits(s_bits, BIT_AP_LIGA); }

void rede_tenta_ja(void) { xEventGroupSetBits(s_bits, BIT_JA); }

void rede_info(rede_info_t *i)
{
    const int64_t t = agora_s(), ate = s_ap_ate, prox = s_proxima;
    i->wifi = NOME_ESTADO[s_estado];
    i->motivo = s_motivo;
    i->teste = s_teste;
    i->ap = s_ap;
    i->clientes = clientes();
    i->ap_s = s_ap && s_estado == LIGADO && ate > t ? (uint32_t)(ate - t) : 0;
    i->proxima_s = s_estado == EM_ESPERA && prox > t ? (uint32_t)(prox - t) : 0;
}

const char *rede_ip(void) { return s_ip; }
