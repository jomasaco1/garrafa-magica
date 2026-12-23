// gcc -Wall -I../main testa_temporiza.c -o /tmp/testa_temporiza && /tmp/testa_temporiza
#include <assert.h>
#include <stdio.h>
#include "temporiza.h"
int main(void)
{
    assert(tempo_parte(-5) == 0 && tempo_parte(0) == 0);
    assert(tempo_parte(TEMPO_ESCURECE) == 256 && tempo_parte(480LL * 60000) == 256);
    assert(tempo_parte(TEMPO_ESCURECE / 2) == 128);
    for (int64_t t = 0; t < TEMPO_ESCURECE; t += 25) {     // desce sempre, sem saltos
        const uint32_t a = tempo_parte(t), b = tempo_parte(t + 25);
        assert(b >= a && b - a <= 1);
    }
    puts("temporizador: passa");
}
