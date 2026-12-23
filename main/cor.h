#pragma once
// Tom (0-359) e saturacao (0-100) <-> R, G, B, W. So contas, para testar no PC.
// O branco sai do LED branco da fita e nao da mistura das tres cores.
#include <stdint.h>

static inline void cor_de_hs(int tom, int sat, uint8_t c[4])
{
    tom = ((tom % 360) + 360) % 360;
    if (sat < 0) sat = 0;
    if (sat > 100) sat = 100;
    const int branco = 255 * (100 - sat) / 100, cheio = 255 - branco;
    const int s = tom / 60, f = tom % 60;
    const int sobe = cheio * f / 60, desce = cheio * (60 - f) / 60;
    int r = 0, g = 0, b = 0;
    switch (s) {
    case 0: r = cheio; g = sobe;  break;
    case 1: r = desce; g = cheio; break;
    case 2: g = cheio; b = sobe;  break;
    case 3: g = desce; b = cheio; break;
    case 4: r = sobe;  b = cheio; break;
    default: r = cheio; b = desce; break;
    }
    c[0] = r; c[1] = g; c[2] = b; c[3] = branco;
}

static inline void cor_para_hs(const uint8_t c[4], int *tom, int *sat)
{
    const int r = c[0], g = c[1], b = c[2];
    int max = r > g ? r : g, min = r < g ? r : g;
    if (b > max) max = b;
    if (b < min) min = b;
    const int d = max - min, total = max + c[3];
    if (d == 0 || total == 0) { *tom = 0; *sat = 0; return; }
    int t;
    if (max == r)      t = (60 * (g - b) + (g >= b ? d / 2 : -d / 2)) / d;
    else if (max == g) t = 120 + (60 * (b - r) + (b >= r ? d / 2 : -d / 2)) / d;
    else               t = 240 + (60 * (r - g) + (r >= g ? d / 2 : -d / 2)) / d;
    *tom = (t + 360) % 360;
    *sat = (100 * d + total / 2) / total;
}
