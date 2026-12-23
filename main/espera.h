#pragma once
// Regras de espera entre tentativas de ligacao. So contas, sem ESP-IDF,
// para se poderem testar no PC (testes/testa_espera.c).
#include <stdint.h>

#define MAX_FALHAS 6   // rede visivel que nao aceita a ligacao: desiste a 6.a

// Rede fora de alcance. As primeiras sao curtas: depois de uma falha de luz
// o router demora minutos a arrancar. A seguir e muito esporadico, sem fim.
// n = quantas vezes seguidas nao foi vista (1, 2, ...). Devolve segundos.
static inline uint32_t espera_invisivel(int n)
{
    static const uint16_t MIN[] = { 1, 2, 5, 10, 60, 120, 240, 360 };
    const int max = sizeof(MIN) / sizeof(MIN[0]);
    if (n < 1) n = 1;
    if (n > max) n = max;
    return MIN[n - 1] * 60u;
}

// Rede visivel mas a ligacao falhou n vezes: 1, 2, 4, 8, 16 minutos.
// Devolve 0 quando e para desistir.
static inline uint32_t espera_falha(int n)
{
    if (n < 1) n = 1;
    if (n >= MAX_FALHAS) return 0;
    return 60u << (n - 1);
}
