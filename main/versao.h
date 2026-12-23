#pragma once
// Contas das versoes "0.10.0", sem nada do ESP-IDF. Teste em testes/testa_versao.c
#include <stdbool.h>
#include <string.h>

// Le "0.10.0" ate ao fim do texto. So algarismos: o resultado entra num endereco.
static inline bool versao_le(const char *t, int v[3])
{
    for (int i = 0; i < 3; i++) {
        int n = 0, c = 0;
        while (*t >= '0' && *t <= '9' && c < 4) { n = n * 10 + (*t++ - '0'); c++; }
        if (c == 0 || *t != (i < 2 ? '.' : '\0')) return false;
        if (i < 2) t++;
        v[i] = n;
    }
    return true;
}

// ".../releases/tag/v0.10.0" -> 0.10.0
static inline bool versao_do_endereco(const char *u, int v[3])
{
    const char *p = strstr(u, "/releases/tag/v");
    return p && versao_le(p + strlen("/releases/tag/v"), v);
}

static inline bool versao_maior(const int a[3], const int b[3])
{
    for (int i = 0; i < 3; i++) if (a[i] != b[i]) return a[i] > b[i];
    return false;
}
