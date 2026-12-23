// gcc -Wall -fsanitize=address,undefined -Imain -o t testes/testa_efeitos.c main/efeitos.c && ./t
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "efeitos.h"
#define MAX_LEDS 300
typedef void (*ef_t)(const cena_t *);
int main(void)
{
    setbuf(stdout, NULL);
    const ef_t E[] = { efeito_vela, efeito_respiracao, efeito_arco_iris, efeito_cintilacao, efeito_whisky };
    const char *N[] = { "vela", "respiracao", "arco-iris", "cintilacao", "whisky" };
    const uint8_t cor[4] = { 0, 60, 255, 40 };
    for (int e = 0; e < 5; e++) for (int k = 0; k < 4; k++) {
        const uint32_t n = (uint32_t[]){ 1, 51, 141, 300 }[k];
        static uint8_t q[MAX_LEDS + 1][4], ant[MAX_LEDS][4];
        int salto = 0; uint32_t min = 9999, max = 0; double media = 0;
        memset(q, 0xAA, sizeof q);
        const uint32_t t0 = k == 3 ? 4294900000u : 0;          // passa tambem pela volta do contador
        for (uint32_t f = 0; f < 4000; f++) {
            E[e](&(cena_t){ q, n, t0 + f * 25, cor });
            for (int c = 0; c < 4; c++) assert(q[n][c] == 0xAA);   // nao escreve fora
            uint32_t s = 0;
            for (uint32_t i = 0; i < n; i++) for (int c = 0; c < 4; c++) {
                s += q[i][c];
                if (f > 80 && t0 == 0) { int d = abs(q[i][c] - ant[i][c]); if (d > salto) salto = d; }
                ant[i][c] = q[i][c];
            }
            s /= n; media += s;
            if (f > 80) { if (s < min) min = s; if (s > max) max = s; }
        }
        printf("%-11s n=%-3u soma media %5.0f (min %3u max %3u) maior salto por quadro %d\n", N[e], n, media / 4000, min, max, salto);
        assert(max > 40);
        assert(salto <= (e == 0 ? 90 : 26));                    // so a chama pode ser brusca
    }
    // Vela: base (ultimo LED) sempre acesa, ponta fraca em media, e tremor que se nota
    enum { L = 51, Q = 4000 };
    static uint8_t q[L][4];
    double base = 0, topo = 0, s1 = 0, s2 = 0; int basemin = 255, acesos_min = L, acesos_max = 0;
    for (int f = 0; f < Q; f++) {
        efeito_vela(&(cena_t){ q, L, f * 25u, cor });
        double s = 0; int acesos = 0;
        for (int i = 0; i < L; i++) { s += q[i][0] + q[i][1] + q[i][3]; acesos += q[i][0] > 100; }
        base += q[L - 3][0]; topo += q[2][0]; s1 += s; s2 += s * s;
        if (q[L - 3][0] < basemin) basemin = q[L - 3][0];
        if (acesos < acesos_min) acesos_min = acesos;
        if (acesos > acesos_max) acesos_max = acesos;
        if (getenv("PPM") && f < 480) { static FILE *o; if (!o) { o = fopen(getenv("PPM"), "wb"); fprintf(o, "P6 %d 480 255\n", L); }
            for (int i = 0; i < L; i++) for (int k = 0; k < 3; k++) {
                int v = q[i][k] + q[i][3] * (int[]){ 255, 215, 150 }[k] / 255; fputc(v > 255 ? 255 : v, o); }
            if (f == 479) fclose(o); }
    }
    s1 /= Q; const double var = (s2 / Q - s1 * s1) / (s1 * s1);
    printf("vela: base %.0f (min %d), topo %.0f, LEDs acesos %d a %d, variacao^2 %.3f\n", base / Q, basemin, topo / Q, acesos_min, acesos_max, var);
    assert(basemin > 90 && base > 2 * topo);
    assert(acesos_max - acesos_min > L / 3 && var > 0.01);
    // Whisky: cheio em baixo, quase escuro no gargalo, e a superficie mexe-se
    int sup_min = L, sup_max = 0;
    for (int f = 0; f < Q; f++) {
        efeito_whisky(&(cena_t){ q, L, f * 25u, cor });
        int m = 0;
        for (int i = 1; i < L; i++) if (q[i][3] + q[i][1] > q[m][3] + q[m][1]) m = i;
        if (m < sup_min) sup_min = m;
        if (m > sup_max) sup_max = m;
        assert(q[0][0] < 60 && q[L - 1][0] > 50);
        if (getenv("PPM2") && f < 480) { static FILE *o; if (!o) { o = fopen(getenv("PPM2"), "wb"); fprintf(o, "P6 %d 480 255\n", L); }
            for (int i = 0; i < L; i++) for (int k = 0; k < 3; k++) {
                int v = q[i][k] + q[i][3] * (int[]){ 255, 215, 150 }[k] / 255; fputc(v > 255 ? 255 : v, o); }
            if (f == 479) fclose(o); }
    }
    printf("whisky: superficie entre os LEDs %d e %d\n", sup_min, sup_max);
    assert(sup_max - sup_min >= 5 && sup_max < L / 2);
    puts("efeitos: ok");
}
