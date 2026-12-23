// gcc -Wall -o t testes/testa_cor.c && ./t
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../main/cor.h"
static void igual(int t, int s, int r, int g, int b, int w)
{
    uint8_t c[4]; cor_de_hs(t, s, c);
    if (c[0] != r || c[1] != g || c[2] != b || c[3] != w) { printf("%d %d -> %d %d %d %d\n", t, s, c[0], c[1], c[2], c[3]); abort(); }
}
int main(void)
{
    igual(0, 100, 255, 0, 0, 0); igual(120, 100, 0, 255, 0, 0); igual(240, 100, 0, 0, 255, 0);
    igual(60, 100, 255, 255, 0, 0); igual(0, 0, 0, 0, 0, 255); igual(360, 100, 255, 0, 0, 0);
    int pior_t = 0, pior_s = 0;
    for (int t = 0; t < 360; t++) for (int s = 0; s <= 100; s++) {
        uint8_t c[4]; int t2, s2; cor_de_hs(t, s, c); cor_para_hs(c, &t2, &s2);
        assert(t2 >= 0 && t2 < 360 && s2 >= 0 && s2 <= 100);
        int d = abs(t - t2); if (d > 180) d = 360 - d;
        if (s >= 20 && d > pior_t) pior_t = d;
        if (abs(s - s2) > pior_s) pior_s = abs(s - s2);
    }
    printf("cor: ok, ida e volta erra no maximo %d graus e %d%%\n", pior_t, pior_s);
    assert(pior_t <= 2 && pior_s <= 2);
}
