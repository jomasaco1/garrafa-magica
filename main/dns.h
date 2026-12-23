// Resposta DNS do portal cativo: qualquer nome da o IP da peca. So contas.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// p: pergunta recebida (n bytes), reescrita como resposta; tam: espaco em p.
// So as perguntas A levam endereco; as outras (AAAA, HTTPS) vao sem resposta.
// Devolve o tamanho da resposta, ou 0 para nao responder.
static inline size_t dns_responde(uint8_t *p, size_t n, size_t tam, const uint8_t ip[4])
{
    if (n < 17 || (p[2] & 0xF8) != 0 || p[4] != 0 || p[5] != 1) return 0;   // so 1 pergunta normal
    size_t i = 12;
    while (i < n && p[i] != 0) {
        if (p[i] > 63) return 0;
        i += p[i] + 1;
    }
    if (i + 5 > n) return 0;
    const int tipo = p[i + 1] << 8 | p[i + 2], classe = p[i + 3] << 8 | p[i + 4];
    i += 5;
    const int a = tipo == 1 && classe == 1;
    if (a && i + 16 > tam) return 0;
    p[2] = 0x84 | (p[2] & 1);        // resposta, com autoridade
    p[3] = 0x80;
    memset(p + 6, 0, 6);
    if (!a) return i;
    p[7] = 1;
    const uint8_t r[12] = { 0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 1, 0, 4 };   // validade: 1 s
    memcpy(p + i, r, 12);
    memcpy(p + i + 12, ip, 4);
    return i + 16;
}
