#include "efeitos.h"
#include "config.h"
#include "cor.h"

// Sobe e desce suavemente: fase 0..65535 -> 0..255..0
static uint32_t onda(uint32_t fase)
{
    fase &= 0xFFFF;
    const uint32_t t = fase < 32768 ? fase * 2 : (65535 - fase) * 2;
    const uint32_t u = t >> 6;                                  // 0..1023
    return (u * u * (3069 - 2 * u) / (1023 * 1023)) * 255 / 1023;
}

// Fase de um ciclo de "periodo" ms no instante t
static uint32_t fase(uint32_t t, uint32_t periodo)
{
    return (uint32_t)((uint64_t)(t % periodo) * 65536 / periodo);
}

static uint32_t acaso(void)                                     // xorshift
{
    static uint32_t s = 0x9E3779B9;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

static void poe(uint8_t p[4], const uint8_t cor[4], uint32_t nivel)   // nivel 0..255
{
    for (int k = 0; k < 4; k++) p[k] = (uint8_t)(cor[k] * nivel / 255);
}

// ---- Vela: uma chama ao alto na garrafa ----
static uint32_t ponto(uint32_t x, uint32_t y)                   // acaso fixo por ponto, 0..255
{
    uint32_t h = x * 374761393u + y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (h ^ (h >> 16)) & 255;
}

// Ruido suave numa linha (x em 1/256 de passo), 0..255. "linha" separa ruidos.
static uint32_t ruido(uint32_t x, uint32_t linha)
{
    const uint32_t f = x & 255, s = f * f * (768 - 2 * f) >> 16;      // 0..255
    return (ponto(x >> 8, linha) * (256 - s) + ponto((x >> 8) + 1, linha) * s) >> 8;
}

static uint32_t passos(uint32_t t, uint32_t ms) { return (uint32_t)((uint64_t)t * 256 / ms); }

// Calor 0..255 -> cor: brasa, vermelho, laranja, amarelo com branco quente
static void cor_do_fogo(uint8_t p[4], uint32_t calor)
{
    static const uint8_t M[5][5] = {    // calor, R, G, B, W
        { 0, 0, 0, 0, 0 }, { 40, 60, 3, 0, 0 }, { 110, 200, 34, 0, 0 },
        { 180, 255, 76, 0, 25 }, { 255, 255, 108, 0, 130 } };
    int k = 0;
    while (k < 3 && calor > M[k + 1][0]) k++;
    const int32_t de = calor - M[k][0], total = M[k + 1][0] - M[k][0];
    for (int c = 0; c < 4; c++)
        p[c] = (uint8_t)(M[k][c + 1] + (M[k + 1][c + 1] - M[k][c + 1]) * de / total);
}

// A base fica no fundo da garrafa e a ponta danca para o gargalo. A altura
// varia devagar e depressa, com um sopro de vez em quando; por dentro ha
// linguas que sobem e que se notam mais perto da ponta.
void efeito_vela(const cena_t *c)
{
    const uint32_t lenta = ruido(passos(c->t, 420), 1), rapida = ruido(passos(c->t, 130), 2);
    const uint32_t ar = ruido(passos(c->t, 1500), 3), sopro = ar > 180 ? (ar - 180) * 5 / 4 : 0;
    const uint32_t altura = 125 + lenta * 90 / 255 + rapida * 40 / 255 - sopro;      // 31..255
    const uint32_t forca = 185 + rapida * 70 / 255;
    for (uint32_t i = 0; i < c->n; i++) {
        const uint32_t p = c->n > 1 ? i * 255 / (c->n - 1) : 255;
        const uint32_t h = LED0_NO_GARGALO ? 255 - p : p;       // 0 = fundo, 255 = gargalo
        const uint32_t y = h * 256 / altura;                    // 256 = ponta da chama
        uint32_t calor = y < 64 ? 191 + y : y < 320 ? 319 - y : 0;
        if (calor > 255) calor = 255;
        uint32_t k = 60 + y / 2;                                // quanto as linguas mexem
        if (k > 190) k = 190;
        const uint32_t lingua = ruido(0x40000000u + h * 6 - passos(c->t, 170), 4);
        calor = calor * (255 - (255 - lingua) * k / 255) / 255 * forca / 255;
        cor_do_fogo(c->q[i], calor < 20 ? 20 : calor);          // o resto fica em brasa
    }
}

void efeito_respiracao(const cena_t *c)
{
    const uint32_t v = 38 + onda(fase(c->t, 6000)) * 217 / 255;     // nunca apaga de todo
    for (uint32_t i = 0; i < c->n; i++) poe(c->q[i], c->cor, v);
}

void efeito_arco_iris(const cena_t *c)
{
    const uint32_t base = fase(c->t, 20000);
    for (uint32_t i = 0; i < c->n; i++) {
        const uint32_t f = (base + i * 65536 / c->n) & 0xFFFF;
        cor_de_hs((int)(f * 360 / 65536), 100, c->q[i]);
    }
}

// Fundo baixo na cor escolhida, com pontos de luz branca que nascem e morrem
void efeito_cintilacao(const cena_t *c)
{
    static uint8_t vida[MAX_LEDS];                              // 0 = parado
    for (uint32_t i = 0; i < c->n; i++) {
        if (vida[i]) vida[i] = vida[i] > 250 ? 0 : vida[i] + 4;
        else if (acaso() % 220 == 0) vida[i] = 1;
        const uint32_t luz = vida[i] ? onda(vida[i] * 256u) : 0;
        poe(c->q[i], c->cor, 45);
        const uint32_t w = c->q[i][3] + luz;
        c->q[i][3] = (uint8_t)(w > 255 ? 255 : w);
    }
}

// Garrafa cheia ate perto do gargalo: a superficie brilha e balanca, umas vezes
// mais, outras menos; por dentro passam reflexos lentos, com o fundo mais
// escuro; por cima fica so um brilho tenue. Alturas em 1/16 (0 = fundo, 4080 = gargalo).
void efeito_whisky(const cena_t *c)
{
    enum { CHEIO = 180 * 16, LINHA = 15 * 16, MARGEM = 8 * 16 };
    const int32_t vai = 80 + (int32_t)onda(fase(c->t, 11000)) * 175 / 255;
    const int32_t balanco = ((int32_t)onda(fase(c->t, 3400)) - 127) * 16 * 16 / 127 +
                            ((int32_t)onda(fase(c->t, 2100)) - 127) * 6 * 16 / 127;
    const int32_t nivel = CHEIO + balanco * vai / 255;
    const uint32_t cintila = 175 + ruido(passos(c->t, 600), 5) * 80 / 255;
    for (uint32_t i = 0; i < c->n; i++) {
        const int32_t p = c->n > 1 ? (int32_t)(i * 4080 / (c->n - 1)) : CHEIO;
        const int32_t h = LED0_NO_GARGALO && c->n > 1 ? 4080 - p : p;
        const int32_t d = nivel - h;                            // > 0: dentro do liquido
        const uint32_t x = (uint32_t)h * 16;
        const uint32_t a = onda(fase(c->t, 5200) + 2 * x), b = onda(fase(c->t, 7900) + 0x40000 - 3 * x);
        const uint32_t v = (a * b / 255 + (a + b) / 2) / 2;     // reflexos, 0..255
        int32_t dentro = (d + MARGEM) * 255 / (2 * MARGEM);
        if (dentro < 0) dentro = 0;
        if (dentro > 255) dentro = 255;
        const int32_t alto = h < nivel ? h * 255 / nivel : 255; // 0 no fundo, 255 a superficie
        const int32_t luz = 140 + (int32_t)v * 115 / 255;
        const int32_t liq[4] = { (190 + alto * 65 / 255) * luz / 255, (58 + alto * 54 / 255) * luz / 255,
                                 0, 6 + (int32_t)v * 44 / 255 };
        static const int32_t AR[4] = { 26, 7, 0, 0 };
        int32_t linha = LINHA - (d < 0 ? -d : d);
        linha = linha > 0 ? (int32_t)onda((uint32_t)linha * 32767 / LINHA) * (int32_t)cintila / 255 : 0;
        static const int32_t BRILHO[4] = { 90, 60, 0, 120 };
        for (int k = 0; k < 4; k++) {
            const int32_t s = AR[k] + (liq[k] - AR[k]) * dentro / 255 + BRILHO[k] * linha / 255;
            c->q[i][k] = (uint8_t)(s > 255 ? 255 : s);
        }
    }
}

// ---- Festa: flashes de cor ao acaso, com escuro total entre eles. Umas vezes a
// fita toda numa cor, outras em 2 a 5 partes, cada uma na sua ----
// Um ciclo nunca dura menos de 400 ms: ate 3 flashes por segundo, o limite aceite
// para nao provocar crises de epilepsia fotossensivel. Nao acelerar.
void efeito_festa(const cena_t *c)
{
    enum { PARTES = 5, SOBE = 50, DESCE = 75 };
    static uint32_t t0, aceso, total, partes, fim[PARTES];      // fim: primeiro LED fora da parte
    static uint8_t cor[PARTES][4];
    static int matiz;

    uint32_t d = c->t - t0;
    if (d >= total) {                                           // flash novo
        t0 = c->t; d = 0;
        aceso = 180 + acaso() % 150;
        total = aceso + 220 + acaso() % 200;
        partes = acaso() % 5 < 2 ? 1 : 2 + acaso() % (PARTES - 1);
        uint32_t soma = 0;
        for (uint32_t k = 0; k < partes; k++) {
            fim[k] = soma += 2 + acaso() % 4;                   // larguras desiguais
            matiz = (matiz + 70 + (int)(acaso() % 221)) % 360;  // bem diferente da anterior
            cor_de_hs(matiz, 100, cor[k]);
            const uint32_t s = cor[k][0] + cor[k][1] + cor[k][2] + cor[k][3];
            if (s > 255) for (int j = 0; j < 4; j++) cor[k][j] = (uint8_t)(cor[k][j] * 255u / s);   // consumo igual em todas
        }
        for (uint32_t k = 0; k < partes; k++) fim[k] = fim[k] * c->n / soma;
    }
    const uint32_t luz = d < SOBE ? (d + 25) * 255 / (SOBE + 25) : d < aceso - DESCE ? 255 : d < aceso ? (aceso - d) * 255 / DESCE : 0;
    for (uint32_t i = 0, k = 0; i < c->n; i++) {
        while (k + 1 < partes && i >= fim[k]) k++;
        poe(c->q[i], cor[k], luz);
    }
}
