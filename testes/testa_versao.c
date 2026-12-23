// gcc -Wall -I../main testa_versao.c -o /tmp/testa_versao && /tmp/testa_versao
#include <assert.h>
#include <stdio.h>
#include "versao.h"
static bool maior(const char *a, const char *b)
{
    int x[3], y[3];
    assert(versao_le(a, x) && versao_le(b, y));
    return versao_maior(x, y);
}
int main(void)
{
    int v[3];
    assert(maior("0.10.0", "0.9.1") && !maior("0.9.1", "0.10.0"));   // nao comparar como texto
    assert(maior("1.0.0", "0.99.99") && maior("0.9.2", "0.9.1") && !maior("0.9.1", "0.9.1"));
    assert(versao_do_endereco("https://github.com/x/y/releases/tag/v0.10.3", v) && v[0] == 0 && v[1] == 10 && v[2] == 3);
    assert(!versao_do_endereco("https://github.com/x/y/releases", v));          // ainda sem versoes
    assert(!versao_do_endereco("https://github.com/x/y/releases/tag/v1.0", v));
    assert(!versao_do_endereco("https://github.com/x/y/releases/tag/v1.0.0/../z", v));
    const char *maus[] = { "", ".", "1", "1.2", "1.2.", "1.2.3.4", "1.2.3-beta", "a.b.c", "-1.0.0", " 1.0.0", "99999.0.0" };
    for (unsigned i = 0; i < sizeof(maus) / sizeof(maus[0]); i++) assert(!versao_le(maus[i], v));
    puts("versao: passa");
}
