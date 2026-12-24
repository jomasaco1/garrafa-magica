// gcc -Wall -I../main testa_festa.c -o /tmp/testa_festa && /tmp/testa_festa
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "config.h"
#include "festa.h"
static bool em(const festa_t *f, time_t t) { struct tm l; localtime_r(&t, &l); return festa_e_agora(f, &l); }
static time_t utc(int a, int m, int d, int h, int mi)
{
    struct tm t = { .tm_year = a - 1900, .tm_mon = m - 1, .tm_mday = d, .tm_hour = h, .tm_min = mi };
    return timegm(&t);
}
int main(void)
{
    setenv("TZ", FUSO, 1); tzset();
    const festa_t f = { .dia = 14, .mes = 7, .de = 8, .ate = 24, .nome = "Zé" };
    assert(festa_valida(&f));
    for (int a = 2027; a < 2045; a++) {                        // todos os anos, no verao (UTC+2)
        assert(!em(&f, utc(a, 7, 14, 5, 59)) && em(&f, utc(a, 7, 14, 6, 0)));
        assert(em(&f, utc(a, 7, 14, 21, 59)) && !em(&f, utc(a, 7, 14, 22, 0)));
        assert(!em(&f, utc(a, 7, 13, 12, 0)) && !em(&f, utc(a, 8, 14, 12, 0)));
    }
    const festa_t i = { .dia = 20, .mes = 1, .de = 0, .ate = 24, .nome = "A" };   // inverno (UTC+1)
    assert(!em(&i, utc(2027, 1, 19, 22, 59)) && em(&i, utc(2027, 1, 19, 23, 0)) && !em(&i, utc(2027, 1, 20, 23, 0)));
    const festa_t z = { .dia = 1, .mes = 1, .de = 0, .ate = 24, .nome = "A" };
    assert(!em(&z, 0) && !em(&z, 3600));                       // sem hora certa: 1 de janeiro de 1970
    festa_t m = f; m.dia = 0;  assert(!festa_valida(&m));
    m = f; m.mes = 2; m.dia = 30; assert(!festa_valida(&m)); m.dia = 29; assert(festa_valida(&m));
    m = f; m.mes = 13; assert(!festa_valida(&m)); m = f; m.de = 24; assert(!festa_valida(&m)); m = f; m.ate = 25; assert(!festa_valida(&m));
    m = f; m.nome[0] = 0; assert(!festa_valida(&m)); m = f; m.nome[1] = '"'; assert(!festa_valida(&m));
    memset(m.nome, 'a', sizeof(m.nome)); assert(!festa_valida(&m));
    puts("festa: passa");
}
