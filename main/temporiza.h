#pragma once
// Conta do temporizador, sem nada do ESP-IDF. Teste em testes/testa_temporiza.c
#include <stdint.h>
#define TEMPO_MAX_MIN   480        // 8 horas
#define TEMPO_ESCURECE 60000       // no ultimo minuto a luz baixa aos poucos

// Parte do brilho a mostrar, de 0 a 256, quando faltam "ms" para apagar
static inline uint32_t tempo_parte(int64_t ms)
{
    if (ms <= 0) return 0;
    if (ms >= TEMPO_ESCURECE) return 256;
    return (uint32_t)(ms * 256 / TEMPO_ESCURECE);
}
