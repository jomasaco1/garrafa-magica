#include "web.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ap.h"
#include "atualiza.h"
#include "config.h"
#include "configura.h"
#include "esp_app_desc.h"
#include "esp_check.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "festa.h"
#include "fita.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "rede.h"
#include "voz.h"

static const char *TAG = "web";
static volatile bool s_por_confirmar = false;
static uint32_t s_id = 0;                 // muda em cada arranque; ver repor()
extern const char pagina_ini[] asm("_binary_pagina_html_start");

// ---- Confirmacao do firmware novo ----
// So e aceite quando a pagina responde a alguem. Assim, um firmware que
// arranca mas perde a rede nao obriga a voltar ao cabo USB.
static void confirma(void)
{
    if (!s_por_confirmar) return;
    if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
        s_por_confirmar = false;
        ESP_LOGI(TAG, "firmware novo confirmado");
    }
}

static void prazo(void *arg)
{
    if (!s_por_confirmar) return;
    ESP_LOGE(TAG, "ninguem abriu a pagina: volta ao firmware anterior");
    esp_ota_mark_app_invalid_rollback_and_reboot();
}

static const char *motivo_arranque(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "alimentacao ligada";
    case ESP_RST_SW:       return "reinicio pedido";
    case ESP_RST_BROWNOUT: return "QUEBRA DE TENSAO";
    case ESP_RST_PANIC:    return "ERRO NO FIRMWARE";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "WATCHDOG";
    default:               return "outro";
    }
}

static esp_err_t pagina(httpd_req_t *req)
{
    confirma();
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_sendstr(req, pagina_ini);
}

static esp_err_t estado(httpd_req_t *req)
{
    confirma();
    char j[1200];
    uint8_t c[4];
    rede_info_t r;
    fita_cor_valores(c);
    rede_info(&r);
    // "ma" e o total estimado: placa + fita. "limite_ma" e so da fita.
    snprintf(j, sizeof(j),
             "{\"id\":%lu,\"versao\":\"%s\",\"particao\":\"%s\",\"confirmado\":%s,"
             "\"arranque\":\"%s\",\"segundos\":%lld,\"ram_livre\":%lu,\"ram_minima\":%lu,"
             "\"voz\":\"%s\",\"ip\":\"%s\",\"wifi\":\"%s\",\"wifi_motivo\":\"%s\",\"wifi_teste\":\"%s\","
             "\"proxima_s\":%lu,\"ap\":%s,\"ap_clientes\":%d,\"ap_s\":%lu,"
             "\"teste\":%d,\"nome\":\"%s\",\"brilho\":%d,\"cor\":[%d,%d,%d,%d],"
             "\"ma\":%lu,\"ma_fita\":%lu,\"ma_placa\":%d,"
             "\"fonte_ma\":%lu,\"num_leds\":%lu,\"limite_ma\":%ld,\"cortando\":%s,\"apaga_s\":%lu,\"agora\":%lld,\"hora\":\"%s\",\"festa\":\"%s\"}",
             (unsigned long)s_id, esp_app_get_description()->version,
             esp_ota_get_running_partition()->label,
             s_por_confirmar ? "false" : "true", motivo_arranque(),
             (long long)(esp_timer_get_time() / 1000000),
             (unsigned long)esp_get_free_heap_size(),
             (unsigned long)esp_get_minimum_free_heap_size(),
             voz_estado(), rede_ip(), r.wifi, r.motivo, r.teste, (unsigned long)r.proxima_s,
             r.ap ? "true" : "false", r.clientes, (unsigned long)r.ap_s,
             fita_teste_atual(), fita_nome_teste(), fita_brilho_atual(), c[0], c[1], c[2], c[3],
             (unsigned long)(fita_ma() + PLACA_MA), (unsigned long)fita_ma(), PLACA_MA,
             (unsigned long)fita_fonte_ma(), (unsigned long)fita_num_leds(),
             (long)fita_limite_ma(), fita_cortando() ? "true" : "false", (unsigned long)fita_apaga_falta(),
             (long long)time(NULL), hora_estado(), festa_nome());
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, j);
}

// POST /teste?n=4&b=30   (n = teste, b = brilho em %; ambos opcionais)
static esp_err_t teste(httpd_req_t *req)
{
    char q[48], v[8];
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK) {
        if (httpd_query_key_value(q, "b", v, sizeof(v)) == ESP_OK) fita_brilho(atoi(v));
        if (httpd_query_key_value(q, "n", v, sizeof(v)) == ESP_OK) fita_teste(atoi(v));
    }
    return estado(req);
}

// POST /liga?v=1   (1 liga como estava, 0 desliga)
static esp_err_t liga(httpd_req_t *req)
{
    char q[16], v[4];
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK &&
        httpd_query_key_value(q, "v", v, sizeof(v)) == ESP_OK) fita_liga(atoi(v) != 0);
    return estado(req);
}

// POST /temporizador?min=30   (apaga daqui a 30 minutos; 0 cancela)
static esp_err_t temporizador(httpd_req_t *req)
{
    char q[16], v[6];
    esp_err_t e = ESP_ERR_INVALID_ARG;
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK &&
        httpd_query_key_value(q, "min", v, sizeof(v)) == ESP_OK && v[0] >= '0' && v[0] <= '9') e = fita_apaga_em(atoi(v));
    if (e == ESP_OK) return estado(req);
    httpd_resp_set_status(req, e == ESP_ERR_INVALID_STATE ? "409 Conflict" : "400 Bad Request");
    return httpd_resp_sendstr(req, e == ESP_ERR_INVALID_STATE ? "A luz está apagada." : "Os minutos vão de 0 a 480.");
}

// POST /hora?t=1800000000   (a pagina manda a hora do telemovel; so conta se a internet nao a deu)
static esp_err_t hora(httpd_req_t *req)
{
    char q[24], v[14];
    esp_err_t e = ESP_ERR_INVALID_ARG;
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK &&
        httpd_query_key_value(q, "t", v, sizeof(v)) == ESP_OK) e = hora_acerta(v);
    if (e == ESP_OK) return estado(req);
    httpd_resp_set_status(req, e == ESP_ERR_INVALID_STATE ? "409 Conflict" : "400 Bad Request");
    return httpd_resp_sendstr(req, e == ESP_ERR_INVALID_STATE ? "A hora já está certa pela internet." : "Hora inválida.");
}

// POST /festa?dia=1&mes=1&de=8&ate=24, corpo: o nome. Grava-se uma unica vez.
// POST /festa/ensaio mostra-a durante um minuto.
static esp_err_t festa(httpd_req_t *req)
{
    esp_err_t e = ESP_ERR_INVALID_ARG;
    if (strstr(req->uri, "/ensaio")) e = festa_ensaio();
    else {
        char q[48];
        festa_t f = { 0 };
        if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK && req->content_len > 0 && req->content_len <= 32) {
            int v[4] = { 0, 0, 8, 24 };
            const char *K[4] = { "dia", "mes", "de", "ate" };
            char n[4];
            for (int i = 0; i < 4; i++)
                if (httpd_query_key_value(q, K[i], n, sizeof(n)) == ESP_OK) v[i] = atoi(n);
            size_t li = 0;
            while (li < req->content_len) {
                const int k = httpd_req_recv(req, f.nome + li, req->content_len - li);
                if (k <= 0) return ESP_FAIL;
                li += k;
            }
            bool bons = true;
            for (int i = 0; i < 4; i++) if (v[i] < 0 || v[i] > 31) bons = false;
            f.dia = v[0]; f.mes = v[1]; f.de = v[2]; f.ate = v[3];
            if (bons) e = festa_grava(&f);
        }
    }
    if (e == ESP_OK) return httpd_resp_sendstr(req, "Feito.");
    httpd_resp_set_status(req, e == ESP_ERR_INVALID_STATE ? "409 Conflict" : e == ESP_ERR_INVALID_ARG ? "400 Bad Request" : "500 Internal Server Error");
    return httpd_resp_sendstr(req, e == ESP_ERR_INVALID_STATE ? "Já está marcado e não se muda, ou ainda não há dia marcado." :
                                   e == ESP_ERR_INVALID_ARG ? "Data, horas ou nome inválidos." : "Não ficou gravado.");
}

// POST /config?fonte=3000&leds=141   (fonte em mA a 5 V; ambos opcionais)
// Valida, grava na NVS e aplica logo. Valores invalidos dao 400 e nada muda.
static esp_err_t config(httpd_req_t *req)
{
    char q[64], v[12];
    uint32_t fonte = fita_fonte_ma(), leds = fita_num_leds();
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK) {
        if (httpd_query_key_value(q, "fonte", v, sizeof(v)) == ESP_OK)
            fonte = (uint32_t)strtoul(v, NULL, 10);
        if (httpd_query_key_value(q, "leds", v, sizeof(v)) == ESP_OK)
            leds = (uint32_t)strtoul(v, NULL, 10);
    }
    if (fita_config_grava(fonte, leds) != ESP_OK) {
        char t[120];
        snprintf(t, sizeof(t), "Valores fora do intervalo: fonte %d a %d mA, LEDs 1 a %d",
                 FONTE_MA_MIN, FONTE_MA_MAX, MAX_LEDS);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, t);
    }
    return estado(req);
}

// POST /cor?r=255&g=0&b=0&w=0   (0-255 cada; os em falta sao 0)
static esp_err_t cor(httpd_req_t *req)
{
    char q[64], v[8];
    const char *chaves[4] = { "r", "g", "b", "w" };
    int c[4] = { 0, 0, 0, 0 };
    q[0] = 0;
    httpd_req_get_url_query_str(req, q, sizeof(q));
    for (int i = 0; i < 4; i++) {
        if (httpd_query_key_value(q, chaves[i], v, sizeof(v)) == ESP_OK) c[i] = atoi(v);
        if (c[i] < 0 || c[i] > 255)
            return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "cor fora de 0 a 255");
    }
    fita_cor((uint8_t)c[0], (uint8_t)c[1], (uint8_t)c[2], (uint8_t)c[3]);
    return estado(req);
}

// Corpo em texto: nome na 1.a linha, senha na 2.a. NULL se nao serve.
static char *le_nome_senha(httpd_req_t *req, char *c, size_t tam)
{
    if (req->content_len == 0 || req->content_len >= tam) return NULL;
    size_t lido = 0;
    while (lido < req->content_len) {
        int n = httpd_req_recv(req, c + lido, req->content_len - lido);
        if (n <= 0) return NULL;
        lido += n;
    }
    c[lido] = 0;
    char *senha = strchr(c, '\n');
    if (senha) *senha++ = 0; else senha = c + lido;
    senha[strcspn(senha, "\r\n")] = 0;
    c[strcspn(c, "\r")] = 0;
    return senha;
}

// POST /wifi   nome e senha da rede de casa
static esp_err_t wifi(httpd_req_t *req)
{
    char c[128];
    char *senha = le_nome_senha(req, c, sizeof(c));
    if (!senha) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "tamanho invalido");

    // So pede: o teste demora ate 25 s e o AP pode mudar de canal entretanto.
    // O resultado aparece em /estado (wifi_teste).
    esp_err_t e = rede_testa(c, senha);
    if (e == ESP_ERR_INVALID_STATE)
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "ja esta a testar uma rede");
    if (e != ESP_OK)
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                   "nome vazio ou longo, ou senha com menos de 8 letras");
    return httpd_resp_sendstr(req, "A testar a rede");
}

// GET /redes: resultado da ultima procura.  POST /redes: procura de novo
static esp_err_t redes(httpd_req_t *req)
{
    if (req->method == HTTP_POST) rede_procura();
    rede_vista_t v[MAX_REDES];
    const int n = rede_vistas(v);
    char p[160];
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    snprintf(p, sizeof(p), "{\"estado\":\"%s\",\"redes\":[", rede_procura_estado());
    httpd_resp_sendstr_chunk(req, p);
    for (int i = 0; i < n; i++) {
        char nome[65];                       // o nome vem de fora: escapa-se para JSON
        json_escapa(nome, v[i].ssid);
        snprintf(p, sizeof(p), "%s{\"nome\":\"%s\",\"rssi\":%d,\"aberta\":%s}", i ? "," : "",
                 nome, v[i].rssi, v[i].aberta ? "true" : "false");
        httpd_resp_sendstr_chunk(req, p);
    }
    httpd_resp_sendstr_chunk(req, "]}");
    return httpd_resp_sendstr_chunk(req, NULL);
}

// GET /ap: nome e senha do AP proprio.  POST /ap: muda-os (corpo como em /wifi)
static esp_err_t ap(httpd_req_t *req)
{
    if (req->method == HTTP_POST) {
        char c[128];
        char *senha = le_nome_senha(req, c, sizeof(c));
        esp_err_t e = senha ? rede_ap_muda(c, senha) : ESP_ERR_INVALID_ARG;
        if (e == ESP_ERR_INVALID_ARG)
            return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                       "O nome vai de 1 a 32 letras e a senha de 8 a 63, sem acentos.");
        if (e != ESP_OK)
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Não ficou guardado.");
    }
    char nome[33], senha[65], n[65], s[129], j[230];
    rede_ap_dados(nome, senha);
    json_escapa(n, nome);
    json_escapa(s, senha);
    snprintf(j, sizeof(j), "{\"nome\":\"%s\",\"senha\":\"%s\"}", n, s);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, j);
}

// POST /ap/ligar   liga o AP proprio (ou prolonga) por AP_MINUTOS
static esp_err_t ap_ligar(httpd_req_t *req)
{
    rede_ap_liga();
    return httpd_resp_sendstr(req, "A ligar");
}

// POST /wifi/tentar   recomeca as tentativas com a rede guardada
static esp_err_t wifi_tentar(httpd_req_t *req)
{
    rede_tenta_ja();
    return httpd_resp_sendstr(req, "A tentar ligar");
}

// GET /qr: o texto do QR desta placa. A pagina desenha-o sozinha, sem internet.
static esp_err_t qr(httpd_req_t *req)
{
    char t[128];
    if (configura_qr(t, sizeof(t)) != ESP_OK)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Esta placa ainda não tem código.");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, t);
}

// POST /repor?id=N   esquece a rede e reinicia, pronto para configurar com a app.
// N e o "id" de /estado e so vale neste arranque: um pedido repetido pelo navegador,
// entregue quando a peca volta a rede, apagaria a rede acabada de configurar.
static esp_err_t repor(httpd_req_t *req)
{
    char q[32], v[12] = "";
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK) httpd_query_key_value(q, "id", v, sizeof(v));
    if (strtoul(v, NULL, 10) != s_id) {
        ESP_LOGW(TAG, "pedido para esquecer a rede recusado: e de outro arranque");
        httpd_resp_set_status(req, "409 Conflict");
        return httpd_resp_sendstr(req, "Pedido antigo, nada mudou. Abre a página de novo.");
    }
    ESP_LOGW(TAG, "esquecer a rede: pedido na pagina");
    httpd_resp_sendstr(req, "Rede esquecida. Quando a luz da placa pulsar em azul, lê o QR na app.");
    vTaskDelay(pdMS_TO_TICKS(300));
    rede_esquece();
    return ESP_OK;
}

// O pedido entrou pelo AP proprio? Ve-se pelo endereco local da ligacao.
static bool veio_do_ap(httpd_req_t *req, char ip[16])
{
    esp_netif_ip_info_t ap = {0};
    struct sockaddr_storage l;
    socklen_t t = sizeof(l);
    if (esp_netif_get_ip_info(esp_netif_get_handle_from_ifkey("WIFI_AP_DEF"), &ap) != ESP_OK ||
        getsockname(httpd_req_to_sockfd(req), (struct sockaddr *)&l, &t) != 0) return false;
    uint32_t a;
    if (l.ss_family == AF_INET6)             // IPv4 dentro de IPv6: os ultimos 4 bytes
        memcpy(&a, (uint8_t *)&((struct sockaddr_in6 *)&l)->sin6_addr + 12, 4);
    else
        a = ((struct sockaddr_in *)&l)->sin_addr.s_addr;
    esp_ip4addr_ntoa(&ap.ip, ip, 16);
    return a == ap.ip.addr;
}

// Portal cativo: no AP proprio, qualquer endereco desconhecido (como os que os
// telemoveis usam para testar a internet) leva a pagina. Na rede de casa da 404.
static esp_err_t nao_existe(httpd_req_t *req, httpd_err_code_t erro)
{
    char ip[16], u[32];
    if (!veio_do_ap(req, ip)) return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Não existe");
    snprintf(u, sizeof(u), "http://%s/", ip);
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", u);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, "Garrafa");
}

static esp_err_t ota_falha(httpd_req_t *req, const char *msg, esp_err_t e)
{
    char t[96];
    snprintf(t, sizeof(t), "OTA falhou: %s (%s)", msg, esp_err_to_name(e));
    ESP_LOGE(TAG, "%s", t);
    fita_pausa(false);
    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, t);
    return ESP_FAIL;   // fecha a ligacao; o firmware atual fica como estava
}

// GET /atualiza: como vai. POST /atualiza/procura e POST /atualiza/instala: comecam.
static esp_err_t atualiza(httpd_req_t *req)
{
    char t[256];
    atualiza_json(t, sizeof(t));
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, t);
}

static esp_err_t atualiza_pede(httpd_req_t *req)
{
    confirma();                            // com um firmware por confirmar nao se pode gravar outro
    const esp_err_t e = strstr(req->uri, "instala") ? atualiza_instala() : atualiza_procura();
    if (e == ESP_ERR_INVALID_STATE) {
        httpd_resp_set_status(req, "409 Conflict");
        return httpd_resp_sendstr(req, "Agora não: já está a trabalhar, ou falta procurar primeiro.");
    }
    return atualiza(req);
}

// POST /ota   corpo = o ficheiro .bin tal e qual
static esp_err_t ota(httpd_req_t *req)
{
    static char buf[4096];
    if (atualiza_ocupada()) {
        httpd_resp_set_status(req, "409 Conflict");
        httpd_resp_sendstr(req, "Já há uma atualização a correr.");
        return ESP_FAIL;
    }
    confirma();
    const esp_partition_t *p = esp_ota_get_next_update_partition(NULL);
    fita_pausa(true);
    if (!p) return ota_falha(req, "sem particao OTA", ESP_ERR_NOT_FOUND);
    if (req->content_len == 0 || req->content_len > p->size)
        return ota_falha(req, "tamanho invalido", ESP_ERR_INVALID_SIZE);

    esp_ota_handle_t h;
    esp_err_t e = esp_ota_begin(p, OTA_WITH_SEQUENTIAL_WRITES, &h);
    if (e != ESP_OK) return ota_falha(req, "begin", e);
    ESP_LOGI(TAG, "OTA de %u bytes para %s", (unsigned)req->content_len, p->label);

    size_t falta = req->content_len;
    int esperas = 0;
    while (falta > 0) {
        int n = httpd_req_recv(req, buf, falta < sizeof(buf) ? falta : sizeof(buf));
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++esperas < 5) continue;
        if (n <= 0) {
            esp_ota_abort(h);
            return ota_falha(req, "ligacao perdida", ESP_FAIL);
        }
        esperas = 0;
        e = esp_ota_write(h, buf, n);
        if (e != ESP_OK) {
            esp_ota_abort(h);
            return ota_falha(req, "escrita", e);
        }
        falta -= n;
    }
    e = esp_ota_end(h);                       // valida a imagem
    if (e != ESP_OK) return ota_falha(req, "imagem invalida", e);
    e = esp_ota_set_boot_partition(p);
    if (e != ESP_OK) return ota_falha(req, "particao de arranque", e);

    httpd_resp_sendstr(req, "OK, a reiniciar\n");
    ESP_LOGI(TAG, "OTA concluido, a reiniciar");
    vTaskDelay(pdMS_TO_TICKS(800));
    esp_restart();
    return ESP_OK;
}

void web_inicia(void)
{
    s_id = esp_random() | 1;               // nunca 0, que e o valor de um pedido sem id
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK &&
        st == ESP_OTA_IMG_PENDING_VERIFY) {
        s_por_confirmar = true;
        esp_timer_handle_t t;
        const esp_timer_create_args_t a = { .callback = prazo, .name = "prazo" };
        ESP_ERROR_CHECK(esp_timer_create(&a, &t));
        ESP_ERROR_CHECK(esp_timer_start_once(t, SEG_CONFIRMAR * 1000000ULL));
        ESP_LOGW(TAG, "firmware novo: abrir a pagina em %d s para confirmar", SEG_CONFIRMAR);
    }

    httpd_handle_t s = NULL;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    cfg.lru_purge_enable = true;
    cfg.max_uri_handlers = 28;
    ESP_ERROR_CHECK(httpd_start(&s, &cfg));

    const httpd_uri_t rotas[] = {
        { .uri = "/",       .method = HTTP_GET,  .handler = pagina },
        { .uri = "/estado", .method = HTTP_GET,  .handler = estado },
        { .uri = "/teste",  .method = HTTP_POST, .handler = teste },
        { .uri = "/liga",   .method = HTTP_POST, .handler = liga },
        { .uri = "/temporizador", .method = HTTP_POST, .handler = temporizador },
        { .uri = "/hora",   .method = HTTP_POST, .handler = hora },
        { .uri = "/festa",  .method = HTTP_POST, .handler = festa },
        { .uri = "/festa/ensaio", .method = HTTP_POST, .handler = festa },
        { .uri = "/config", .method = HTTP_POST, .handler = config },
        { .uri = "/cor",    .method = HTTP_POST, .handler = cor },
        { .uri = "/wifi",   .method = HTTP_POST, .handler = wifi },
        { .uri = "/wifi/tentar", .method = HTTP_POST, .handler = wifi_tentar },
        { .uri = "/redes",  .method = HTTP_GET,  .handler = redes },
        { .uri = "/redes",  .method = HTTP_POST, .handler = redes },
        { .uri = "/ap",     .method = HTTP_GET,  .handler = ap },
        { .uri = "/ap",     .method = HTTP_POST, .handler = ap },
        { .uri = "/ap/ligar", .method = HTTP_POST, .handler = ap_ligar },
        { .uri = "/qr",     .method = HTTP_GET,  .handler = qr },
        { .uri = "/repor",  .method = HTTP_POST, .handler = repor },
        { .uri = "/atualiza", .method = HTTP_GET, .handler = atualiza },
        { .uri = "/atualiza/procura", .method = HTTP_POST, .handler = atualiza_pede },
        { .uri = "/atualiza/instala", .method = HTTP_POST, .handler = atualiza_pede },
        { .uri = "/ota",    .method = HTTP_POST, .handler = ota },
    };
    for (size_t i = 0; i < sizeof(rotas) / sizeof(rotas[0]); i++)
        ESP_ERROR_CHECK(httpd_register_uri_handler(s, &rotas[i]));
    ESP_ERROR_CHECK(httpd_register_err_handler(s, HTTPD_404_NOT_FOUND, nao_existe));
}
