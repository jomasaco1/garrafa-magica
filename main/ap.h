// Regras do nome e da senha do AP proprio, e texto para JSON. So contas.
#pragma once
#include <stdbool.h>
#include <string.h>

// Nome: 1 a 32 bytes, sem caracteres de controlo (acentos valem 2 bytes).
// Senha: 8 a 63 caracteres ASCII visiveis, como o WPA2 exige.
static inline bool ap_valido(const char *nome, const char *senha)
{
    const size_t n = strlen(nome), s = strlen(senha);
    if (n < 1 || n > 32 || s < 8 || s > 63) return false;
    for (const char *p = nome; *p; p++)
        if ((unsigned char)*p < 32 || *p == 127) return false;
    for (const char *p = senha; *p; p++)
        if (*p < 32 || *p > 126) return false;
    return true;
}

// d precisa de 2 * strlen(s) + 1 bytes
static inline void json_escapa(char *d, const char *s)
{
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') *d++ = '\\';
        *d++ = (unsigned char)*s < 32 ? ' ' : *s;
    }
    *d = 0;
}
