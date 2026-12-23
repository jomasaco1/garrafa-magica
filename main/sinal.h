#pragma once
// LED RGB da placa (GPIO8): diz em que ponto esta a configuracao.
//   azul a pulsar      pronta a emparelhar (le o QR na app)
//   amarelo a piscar   a experimentar a rede
//   verde, 5 s         ligada; depois apaga
//   vermelho, 5 s      a rede nao serviu (senha ou nome errado)
//   vermelho, de 4 em 4 s   sem a rede de casa, vai tentando
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

void sinal_inicia(void);

typedef struct { bool ligado, falhou; uint32_t verde_ate, vermelho_ate; } sinal_t;

// So contas, para se testar no PC. t em ms desde o arranque; wifi e teste como em rede_info().
static inline void sinal_cor(sinal_t *s, const char *wifi, const char *teste, uint32_t t, uint8_t c[3])
{
    enum { MAX = 40, FICA = 5000 };
    const bool ligado = strcmp(wifi, "ligado") == 0, falhou = strcmp(teste, "falhou") == 0;
    const bool testa = strcmp(wifi, "a_testar") == 0 || strcmp(wifi, "a_ligar") == 0 ||
                       strcmp(teste, "a_testar") == 0;
    if (ligado && !s->ligado) s->verde_ate = t + FICA;
    if (falhou && !s->falhou) s->vermelho_ate = t + FICA;
    s->ligado = ligado;
    s->falhou = falhou;
    c[0] = c[1] = c[2] = 0;
    if (t < s->vermelho_ate) c[0] = MAX;
    else if (testa) { if (t / 250 % 2) { c[0] = MAX; c[1] = MAX / 2; } }
    else if (ligado) { if (t < s->verde_ate) c[1] = MAX; }
    else if (strcmp(wifi, "por_configurar") == 0) {
        const uint32_t f = t % 2000, r = f < 1000 ? f : 2000 - f;
        c[2] = (uint8_t)(2 + r * (MAX - 2) / 1000);
    } else if (t % 4000 < 150) c[0] = MAX;
}
