// gcc -Wall -o /tmp/t testes/testa_espera.c && /tmp/t
#include <assert.h>
#include <stdio.h>
#include "../main/espera.h"
int main(void)
{
    const uint32_t inv[] = { 1, 2, 5, 10, 60, 120, 240, 360, 360, 360 };
    for (int i = 0; i < 10; i++) assert(espera_invisivel(i + 1) == inv[i] * 60);
    assert(espera_invisivel(0) == 60 && espera_invisivel(100000) == 360 * 60);
    const uint32_t fal[] = { 1, 2, 4, 8, 16, 0, 0 };
    for (int i = 0; i < 7; i++) assert(espera_falha(i + 1) == fal[i] * 60);
    puts("espera: ok");
    return 0;
}
