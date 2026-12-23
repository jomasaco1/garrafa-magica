#include <assert.h>
#include <stdio.h>
#include "sinal.h"
static sinal_t s; static uint8_t c[3];
static int cor(const char *w, const char *t, uint32_t ms) { sinal_cor(&s, w, t, ms, c); return c[0] << 16 | c[1] << 8 | c[2]; }
int main(void)
{
    int min = 999, max = 0;                                         // azul a pulsar, nunca apagado
    for (uint32_t t = 0; t < 4000; t += 50) { int v = cor("por_configurar", "nenhum", t); assert(v > 0 && v < 256); if (v < min) min = v; if (v > max) max = v; }
    assert(min < 5 && max == 40);
    assert(cor("por_configurar", "a_testar", 4250) == (40 << 16 | 20 << 8) && cor("por_configurar", "a_testar", 4500) == 0);
    assert(cor("por_configurar", "falhou", 5000) == 40 << 16 && cor("por_configurar", "falhou", 9999) == 40 << 16);
    assert(cor("por_configurar", "falhou", 10000) < 256 && c[2] > 0);   // volta ao azul
    cor("por_configurar", "a_testar", 11000);
    assert(cor("ligado", "ok", 12000) == 40 << 8 && cor("ligado", "ok", 16999) == 40 << 8 && cor("ligado", "ok", 17000) == 0);
    assert(cor("em_espera", "ok", 20000) == 40 << 16 && cor("em_espera", "ok", 20200) == 0);
    assert(cor("ligado", "ok", 30000) == 40 << 8);                      // voltou a rede: verde outra vez
    puts("sinal: passa");
}
