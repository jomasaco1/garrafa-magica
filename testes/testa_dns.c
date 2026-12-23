// gcc -Wall -I../main testa_dns.c -o /tmp/testa_dns && /tmp/testa_dns
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "dns.h"
static const uint8_t ip[4] = { 192, 168, 4, 1 };
static size_t faz(uint8_t *p, int tipo)
{
    const uint8_t q[] = { 0xAB,0xCD, 1,0x20, 0,1, 0,0, 0,0, 0,1, 3,'w','w','w', 2,'p','t', 0,
                          0,(uint8_t)tipo, 0,1, 0,0,41,2,0,0,0,0,0,0,0 };   // com EDNS no fim
    memcpy(p, q, sizeof(q));
    return sizeof(q);
}
int main(void)
{
    uint8_t p[512], o[512];
    size_t n = faz(p, 1); memcpy(o, p, n);
    size_t r = dns_responde(p, n, 512, ip);
    assert(r == 24 + 16);
    assert(p[0] == 0xAB && p[1] == 0xCD && p[2] == 0x85 && p[3] == 0x80);
    assert(p[5] == 1 && p[7] == 1 && p[9] == 0 && p[11] == 0);
    assert(memcmp(p + 12, o + 12, 12) == 0 && memcmp(p + r - 4, ip, 4) == 0);
    n = faz(p, 28); assert(dns_responde(p, n, 512, ip) == 24 && p[7] == 0);
    n = faz(p, 1); p[2] |= 0x80; assert(dns_responde(p, n, 512, ip) == 0);   // ja e resposta
    n = faz(p, 1); assert(dns_responde(p, n, 30, ip) == 0);                  // sem espaco
    n = faz(p, 1); p[12] = 0xC0; assert(dns_responde(p, n, 512, ip) == 0);
    for (size_t k = 0; k < 24; k++) { faz(p, 1); assert(dns_responde(p, k, 512, ip) == 0); }
    srand(1);                                                                // lixo nao rebenta
    for (int k = 0; k < 2000000; k++) {
        size_t m = rand() % 64;
        uint8_t *b = malloc(80);
        for (size_t i = 0; i < m; i++) b[i] = rand() % 3 ? rand() % 6 : rand();
        if (m > 5) { b[2] = 1; b[4] = 0; b[5] = 1; }
        assert(dns_responde(b, m, 80, ip) <= 80);
        free(b);
    }
    puts("dns: passa");
}
