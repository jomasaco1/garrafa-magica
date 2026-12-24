#pragma once
// Regras da hora, sem nada do ESP-IDF. Teste em testes/testa_hora.c
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// "Dec 24 2026" (__DATE__) -> segundos desde 1970, um dia antes por causa dos fusos.
// Um relogio anterior a isto esta por acertar.
static inline int64_t hora_minima(const char *data)
{
    static const char M[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int m = 0, d = 0, a = 0;
    while (m < 12 && strncmp(M + m * 3, data, 3) != 0) m++;
    if (m == 12 || strlen(data) != 11) return 0;
    for (int i = 4; i < 6; i++) if (data[i] != ' ') d = d * 10 + data[i] - '0';
    for (int i = 7; i < 11; i++) a = a * 10 + data[i] - '0';
    const int y = m < 2 ? a - 1 : a, mm = (m + 10) % 12;        // o ano comeca em marco
    const int64_t dias = 365LL * y + y / 4 - y / 100 + y / 400 + (mm * 306 + 5) / 10 + d - 1 - 719468;
    return (dias - 1) * 86400;
}

// A hora que o telemovel diz: so algarismos, nem antes da compilacao nem 30 anos depois. 0 = recusada
static inline int64_t hora_do_telemovel(const char *t, int64_t minima)
{
    int64_t v = 0;
    const size_t n = strlen(t);
    if (n < 1 || n > 11) return 0;
    for (size_t i = 0; i < n; i++) {
        if (t[i] < '0' || t[i] > '9') return 0;
        v = v * 10 + t[i] - '0';
    }
    return v >= minima && v < minima + 30LL * 366 * 86400 ? v : 0;
}
