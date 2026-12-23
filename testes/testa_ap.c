// gcc -Wall -I../main testa_ap.c -o /tmp/testa_ap && /tmp/testa_ap
#include <assert.h>
#include <stdio.h>
#include "ap.h"
int main(void)
{
    char s63[64], s64[65], n32[33], n33[34], d[140];
    memset(s63, 'a', 63); s63[63] = 0;
    memset(s64, 'a', 64); s64[64] = 0;
    memset(n32, 'n', 32); n32[32] = 0;
    memset(n33, 'n', 33); n33[33] = 0;
    assert(ap_valido("Garrafa-Magica", "garrafamagica"));
    assert(ap_valido("Garrafa Mágica", "12345678"));
    assert(ap_valido(n32, s63));
    assert(!ap_valido(n33, "12345678"));
    assert(!ap_valido("x", s64));
    assert(!ap_valido("", "12345678"));
    assert(!ap_valido("x", "1234567"));
    assert(!ap_valido("x", ""));
    assert(!ap_valido("x", "senhação"));
    assert(!ap_valido("a\tb", "12345678"));
    json_escapa(d, "a\"b\\c\nd");
    assert(strcmp(d, "a\\\"b\\\\c d") == 0);
    puts("ap: passa");
}
