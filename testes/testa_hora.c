// gcc -Wall -Imain -o t testes/testa_hora.c && ./t
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include "hora.h"
int main(void)
{
    static const char *M[] = { "Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec" };
    for (int64_t s = 1735689600; s < 1735689600 + 40LL * 366 * 86400; s += 86400) {   // todos os dias de 2025 a 2065
        const time_t t = s; struct tm u; gmtime_r(&t, &u);
        char d[40]; snprintf(d, sizeof(d), "%s %2d %d", M[u.tm_mon], u.tm_mday, u.tm_year + 1900);
        assert(hora_minima(d) == s - 86400);
    }
    assert(hora_minima(__DATE__) <= time(NULL) && hora_minima(__DATE__) > time(NULL) - 3 * 86400);
    assert(hora_minima("") == 0 && hora_minima("Xyz 24 2026") == 0);
    const int64_t m = hora_minima("Dec 24 2026");
    char t[24];
    snprintf(t, sizeof(t), "%lld", (long long)m);     assert(hora_do_telemovel(t, m) == m);
    snprintf(t, sizeof(t), "%lld", (long long)m - 1); assert(hora_do_telemovel(t, m) == 0);
    assert(hora_do_telemovel("0", m) == 0 && hora_do_telemovel("", m) == 0 && hora_do_telemovel("-1800000000", m) == 0);
    assert(hora_do_telemovel("1800000000", m) == 1800000000);                         // 15/1/2027
    assert(hora_do_telemovel("1800000000.5", m) == 0 && hora_do_telemovel("1800000000000", m) == 0 && hora_do_telemovel("99999999999", m) == 0);
    puts("hora: passa");
}
