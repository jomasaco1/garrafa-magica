#include "fita.h"
#include "config.h"
#include "efeitos.h"
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "nvs.h"
#include "rede.h"
#include <string.h>

static const char *TAG = "fita";

// Decimas de mA por LED a 255, por canal (R, G, B, W)
static const uint32_t DM_CANAL[4] = { DM_R, DM_G, DM_B, DM_W };

static led_strip_handle_t s_fita;
static uint8_t s_quadro[MAX_LEDS][4];     // R, G, B, W pedidos pelo efeito atual
static volatile int s_teste = 0;          // sem nada guardado, arranca apagada
static volatile int s_brilho = BRILHO_INICIAL;
static volatile int s_antes = 8;          // o que volta quando se liga (8 = cor fixa)
static uint32_t s_brilho_q = 0;           // brilho mostrado x 256: segue s_brilho devagar
static volatile uint8_t s_cor[4] = { 0, 0, 0, 255 };   // valores do efeito «cor fixa»
static volatile uint32_t s_fonte_ma = FONTE_MA_PADRAO;
static volatile uint32_t s_num_leds = LEDS_PADRAO;
static volatile uint32_t s_ma = 0;
static volatile bool s_cortando = false;
static volatile bool s_pausa = false;

// ---- Efeitos ----
// Cada efeito e uma funcao que preenche s_quadro. O brilho e o limite
// aplicam-se depois, em mostra(), por isso nenhum efeito os trata.
static void enche(uint8_t r, uint8_t g, uint8_t b, uint8_t w)
{
    uint32_t n = s_num_leds;
    for (uint32_t i = 0; i < n; i++) {
        s_quadro[i][0] = r; s_quadro[i][1] = g;
        s_quadro[i][2] = b; s_quadro[i][3] = w;
    }
}

static void ef_apaga(void)     { enche(0, 0, 0, 0); }
static void ef_vermelho(void)  { enche(255, 0, 0, 0); }
static void ef_verde(void)     { enche(0, 255, 0, 0); }
static void ef_azul(void)      { enche(0, 0, 255, 0); }
static void ef_branco(void)    { enche(0, 0, 0, 255); }
static void ef_tudo(void)      { enche(255, 255, 255, 255); }
static void ef_cor(void)       { enche(s_cor[0], s_cor[1], s_cor[2], s_cor[3]); }

static void ef_um_led(void)
{
    enche(0, 0, 0, 0);
    s_quadro[(esp_timer_get_time() / 30000) % s_num_leds][3] = 255;
}

static void ef_extremos(void)
{
    enche(0, 0, 0, 0);
    s_quadro[0][3] = 255;
    s_quadro[s_num_leds - 1][3] = 255;
}

// Decorativos: as contas estao em efeitos.c
static void cena(void (*fn)(const cena_t *))
{
    const uint8_t cor[4] = { s_cor[0], s_cor[1], s_cor[2], s_cor[3] };
    const cena_t c = { s_quadro, s_num_leds, (uint32_t)(esp_timer_get_time() / 1000), cor };
    fn(&c);
}
static void ef_vela(void)       { cena(efeito_vela); }
static void ef_respiracao(void) { cena(efeito_respiracao); }
static void ef_arco_iris(void)  { cena(efeito_arco_iris); }
static void ef_cintilacao(void) { cena(efeito_cintilacao); }
static void ef_whisky(void)     { cena(efeito_whisky); }

typedef struct {
    const char *nome;
    void (*fn)(void);
} efeito_t;

// A posicao na tabela e o numero do teste (POST /teste?n=…)
static const efeito_t EFEITOS[] = {
    { "desligada",             ef_apaga },     // 0
    { "vermelho",              ef_vermelho },  // 1
    { "verde",                 ef_verde },     // 2
    { "azul",                  ef_azul },      // 3
    { "branco (canal W)",      ef_branco },    // 4
    { "um LED a correr",       ef_um_led },    // 5
    { "primeiro e ultimo LED", ef_extremos },  // 6
    { "tudo ligado",           ef_tudo },      // 7
    // Daqui em diante sao os que se mostram a quem usa a peca
    { "Cor fixa",              ef_cor },       // 8, via POST /cor
    { "Vela",                  ef_vela },      // 9
    { "Respiração",            ef_respiracao },
    { "Arco-íris",             ef_arco_iris },
    { "Cintilação",            ef_cintilacao },
    { "Whisky",                ef_whisky },    // 13
};
#define NUM_TESTES ((int)(sizeof(EFEITOS) / sizeof(EFEITOS[0])))
#define TESTE_COR  8

// Unico sitio que escreve na fita: aplica SEMPRE o brilho e o limite.
// A corrente estimada e a soma de valor x decimas de mA por canal (uint64).
static void mostra(void)
{
    const uint32_t n = s_num_leds;
    uint8_t vb[MAX_LEDS][4];
    uint64_t soma = 0;   // soma/255 = decimas de mA, com o brilho aplicado

    for (uint32_t i = 0; i < n; i++) {
        for (int c = 0; c < 4; c++) {
            vb[i][c] = (uint8_t)((uint32_t)s_quadro[i][c] * s_brilho_q / (100 * 256));
            soma += (uint64_t)vb[i][c] * DM_CANAL[c];
        }
    }

    // limite em mA = limite em decimas x 10, logo soma <= limite_ma * 2550
    const uint64_t maximo = (uint64_t)fita_limite_ma() * 2550;
    uint32_t escala = 256;
    if (soma > maximo) escala = (uint32_t)(maximo * 256 / soma);
    s_cortando = escala < 256;

    uint64_t real = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t v[4];
        for (int c = 0; c < 4; c++) {
            v[c] = (uint8_t)(vb[i][c] * escala / 256);
            real += (uint64_t)v[c] * DM_CANAL[c];
        }
        led_strip_set_pixel_rgbw(s_fita, i, v[0], v[1], v[2], v[3]);
    }
    // LEDs acima de num_leds ficam sempre a zero
    for (uint32_t i = n; i < MAX_LEDS; i++)
        led_strip_set_pixel_rgbw(s_fita, i, 0, 0, 0, 0);

    esp_err_t e = led_strip_refresh(s_fita);
    if (e != ESP_OK) ESP_LOGW(TAG, "refresh: %s", esp_err_to_name(e));
    s_ma = (uint32_t)(real / 2550);
}

// Desenha o efeito e, se a cor ou o efeito mudaram, funde-o com o que se via.
static void desenha(void)
{
    static uint8_t visto[MAX_LEDS][4], de[MAX_LEDS][4];
    static int teste = 0;
    static uint8_t cor[4];
    static int64_t inicio = -10000000;
    const int64_t agora = esp_timer_get_time();
    const int novo = s_teste;
    uint8_t c[4];
    fita_cor_valores(c);

    // Os testes tecnicos (1 a 7) mudam logo, para se medir sem esperas
    const bool tecnico = novo >= 1 && novo < TESTE_COR;
    if (novo != teste || (novo >= TESTE_COR && memcmp(c, cor, sizeof(c)) != 0)) {
        memcpy(de, visto, sizeof(de));
        inicio = tecnico ? -10000000 : agora;
        teste = novo;
    }
    memcpy(cor, c, sizeof(c));

    EFEITOS[novo].fn();
    const int64_t ms = (agora - inicio) / 1000;
    if (ms < MS_TRANSICAO) {
        const int32_t a = (int32_t)(ms * 256 / MS_TRANSICAO);
        for (uint32_t i = 0; i < s_num_leds; i++)
            for (int k = 0; k < 4; k++)
                s_quadro[i][k] = (uint8_t)(de[i][k] + (s_quadro[i][k] - de[i][k]) * a / 256);
    }
    memcpy(visto, s_quadro, sizeof(visto));

    // O brilho tambem desliza: 0 a 100% em MS_TRANSICAO
    const uint32_t alvo = (uint32_t)s_brilho * 256, passo = 100 * 256 * MS_QUADRO / MS_TRANSICAO;
    if (tecnico || (alvo > s_brilho_q ? alvo - s_brilho_q : s_brilho_q - alvo) <= passo) s_brilho_q = alvo;
    else s_brilho_q += alvo > s_brilho_q ? passo : -passo;
}

// ---- Ultimo estado: o candeeiro acende como estava ----
typedef struct { uint8_t teste, brilho, cor[4], antes; } ultimo_t;
static ultimo_t s_gravado;

static ultimo_t estado_atual(void)
{
    ultimo_t u = { .teste = s_teste, .brilho = s_brilho, .antes = s_antes };
    fita_cor_valores(u.cor);
    return u;
}

static void carrega_ultimo(void)
{
    nvs_handle_t h;
    ultimo_t u;
    size_t n = sizeof(u);
    if (nvs_open("fita", NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_blob(h, "ultimo", &u, &n) == ESP_OK && n == sizeof(u) &&
            u.teste < NUM_TESTES && u.antes > 0 && u.antes < NUM_TESTES && u.brilho >= 1 && u.brilho <= 100) {
            s_brilho = u.brilho;
            s_antes = u.antes;
            for (int c = 0; c < 4; c++) s_cor[c] = u.cor[c];
            // Depois de uma quebra de tensao arranca apagada, senao podia
            // ficar a acender e a reiniciar sem parar
            if (esp_reset_reason() != ESP_RST_BROWNOUT) s_teste = u.teste;
        }
        nvs_close(h);
    }
    s_gravado = estado_atual();
}

// Grava so 5 s depois da ultima mudanca, para poupar a flash
static void grava_ultimo(void)
{
    static ultimo_t visto;
    static int64_t desde;
    ultimo_t u = estado_atual();
    if (memcmp(&u, &visto, sizeof(u)) != 0) {
        visto = u;
        desde = esp_timer_get_time();
        return;
    }
    if (memcmp(&u, &s_gravado, sizeof(u)) == 0 || esp_timer_get_time() - desde < 5000000) return;
    s_gravado = u;                 // mesmo que falhe, nao insiste a cada quadro
    nvs_handle_t h;
    esp_err_t e = nvs_open("fita", NVS_READWRITE, &h);
    if (e == ESP_OK) {
        e = nvs_set_blob(h, "ultimo", &u, sizeof(u));
        if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h);
    }
    if (e != ESP_OK) ESP_LOGW(TAG, "guardar estado: %s", esp_err_to_name(e));
}

static void tarefa(void *arg)
{
    int64_t premido = 0;          // instante em que se carregou, 0 = solto
    while (1) {
        const int64_t t = esp_timer_get_time();
        const bool em_baixo = gpio_get_level(PINO_BOTAO) == 0;
        const bool longo = premido && t - premido >= SEG_REPOR * 1000000LL;
        if (em_baixo && !premido) premido = t;
        if (!em_baixo && premido) {
            // So age ao largar: reiniciar com o BOOT em baixo pararia no modo de gravacao
            premido = 0;
            if (longo) { ESP_LOGW(TAG, "esquecer a rede: botao"); rede_esquece(); }
            else if (s_teste < TESTE_COR) fita_teste(TESTE_COR);        // apagada: acende
            else fita_teste(s_teste + 1 < NUM_TESTES ? s_teste + 1 : 0); // depois do ultimo, apaga
        }
        if (longo && em_baixo && !s_pausa) {      // pisca: ja se pode largar
            enche(0, 0, 0, (t / 250000) % 2 ? 60 : 0);
            mostra();
            vTaskDelay(pdMS_TO_TICKS(30));
            continue;
        }

        // Reescreve sempre, mesmo parada: um erro de dados ve-se como piscadela
        if (!s_pausa) {
            desenha();
            mostra();
            grava_ultimo();
        }
        vTaskDelay(pdMS_TO_TICKS(MS_QUADRO));
    }
}

// Le a instalacao da NVS. Se nao houver valores validos, fica com os padroes.
static void carrega_config(void)
{
    nvs_handle_t h;
    if (nvs_open("fita", NVS_READONLY, &h) != ESP_OK) return;
    uint32_t f = FONTE_MA_PADRAO, l = LEDS_PADRAO;
    nvs_get_u32(h, "fonte_ma", &f);
    nvs_get_u32(h, "num_leds", &l);
    nvs_close(h);
    if (f < FONTE_MA_MIN || f > FONTE_MA_MAX || l < 1 || l > MAX_LEDS) {
        ESP_LOGW(TAG, "instalacao guardada fora do intervalo: a usar padroes");
        return;
    }
    s_fonte_ma = f;
    s_num_leds = l;
}

void fita_inicia(void)
{
    carrega_config();
    carrega_ultimo();

    gpio_config_t b = {
        .pin_bit_mask = 1ULL << PINO_BOTAO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&b));

    led_strip_config_t cfg = {
        .strip_gpio_num = PINO_FITA,
        .max_leds = MAX_LEDS,
        .led_model = LED_MODEL_SK6812,
        .color_component_format = ORDEM_CORES,
    };
    led_strip_rmt_config_t rmt = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
        .mem_block_symbols = 96,   // os 2 blocos TX do C6: mais folga com Wi-Fi
    };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&cfg, &rmt, &s_fita));
    ESP_ERROR_CHECK(led_strip_clear(s_fita));
    xTaskCreate(tarefa, "fita", 5120, NULL, 5, NULL);
    ESP_LOGI(TAG, "instalacao: fonte %lu mA, %lu LEDs, limite %ld mA",
             (unsigned long)s_fonte_ma, (unsigned long)s_num_leds, (long)fita_limite_ma());
}

void fita_teste(int n)
{
    if (n < 0 || n >= NUM_TESTES) return;
    if (n != 0) s_antes = n;
    s_teste = n;
    ESP_LOGI(TAG, "teste %d: %s", n, EFEITOS[n].nome);
}

void fita_cor(uint8_t r, uint8_t g, uint8_t b, uint8_t w)
{
    s_cor[0] = r; s_cor[1] = g; s_cor[2] = b; s_cor[3] = w;
    s_antes = TESTE_COR;
    s_teste = TESTE_COR;
    ESP_LOGI(TAG, "cor fixa: %d %d %d %d", r, g, b, w);
}

void fita_cor_valores(uint8_t out[4])
{
    for (int c = 0; c < 4; c++) out[c] = s_cor[c];
}

void fita_liga(bool ligada)
{
    if (ligada == fita_ligada()) return;
    // Cor fixa toda a zero seria "ligada" as escuras: usa o branco
    if (ligada && s_antes == TESTE_COR && !(s_cor[0] | s_cor[1] | s_cor[2] | s_cor[3])) s_cor[3] = 255;
    fita_teste(ligada ? s_antes : 0);
}

bool fita_ligada(void) { return s_teste != 0; }

int fita_num_efeitos(void) { return NUM_TESTES - TESTE_COR; }
const char *fita_nome_efeito(int i) { return EFEITOS[TESTE_COR + i].nome; }
void fita_efeito(int i) { if (i >= 0 && i < fita_num_efeitos()) fita_teste(TESTE_COR + i); }
int fita_efeito_atual(void)
{
    const int t = s_teste ? s_teste : s_antes;
    return t >= TESTE_COR ? t - TESTE_COR : -1;
}

void fita_brilho(int pct)
{
    if (pct < 1) pct = 1;
    if (pct > 100) pct = 100;
    s_brilho = pct;
}

void fita_pausa(bool pausa)
{
    s_pausa = pausa;
    if (pausa) {
        vTaskDelay(pdMS_TO_TICKS(100));   // deixa acabar o quadro em curso
        led_strip_clear(s_fita);
    }
}

esp_err_t fita_config_grava(uint32_t fonte_ma, uint32_t num_leds)
{
    if (fonte_ma < FONTE_MA_MIN || fonte_ma > FONTE_MA_MAX) return ESP_ERR_INVALID_ARG;
    if (num_leds < 1 || num_leds > MAX_LEDS) return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t e = nvs_open("fita", NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_u32(h, "fonte_ma", fonte_ma);
    if (e == ESP_OK) e = nvs_set_u32(h, "num_leds", num_leds);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    if (e != ESP_OK) return e;

    s_fonte_ma = fonte_ma;   // so depois de gravar: o efeito e imediato
    s_num_leds = num_leds;
    ESP_LOGI(TAG, "instalacao guardada: fonte %lu mA, %lu LEDs",
             (unsigned long)fonte_ma, (unsigned long)num_leds);
    return ESP_OK;
}

int fita_teste_atual(void) { return s_teste; }
int fita_num_testes(void) { return NUM_TESTES; }
const char *fita_nome_teste(void) { return EFEITOS[s_teste].nome; }
int fita_brilho_atual(void) { return s_brilho; }
uint32_t fita_ma(void) { return s_ma; }
bool fita_cortando(void) { return s_cortando; }
uint32_t fita_fonte_ma(void) { return s_fonte_ma; }
uint32_t fita_num_leds(void) { return s_num_leds; }

int32_t fita_limite_ma(void)
{
    int32_t l = (int32_t)(s_fonte_ma * 90 / 100) - RESERVA_PLACA_MA;
    if (l > TETO_MA) l = TETO_MA;
    if (l < 0) l = 0;
    return l;
}
