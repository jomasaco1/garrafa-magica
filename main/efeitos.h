#pragma once
// Efeitos decorativos. So contas, sem ESP-IDF, para se testarem no PC
// (testes/testa_efeitos.c). Cada um preenche o quadro (R, G, B, W) com o brilho
// todo; o brilho pedido e o limite de corrente aplicam-se depois, em fita.c.
#include <stdint.h>

typedef struct {
    uint8_t (*q)[4];        // quadro a preencher
    uint32_t n;             // LEDs em uso (>= 1)
    uint32_t t;             // tempo em ms
    const uint8_t *cor;     // cor escolhida (R, G, B, W)
} cena_t;

void efeito_vela(const cena_t *c);
void efeito_respiracao(const cena_t *c);
void efeito_arco_iris(const cena_t *c);
void efeito_cintilacao(const cena_t *c);
void efeito_whisky(const cena_t *c);
// So no dia de festa (festa.c). Fica fora da tabela EFEITOS: nao se escolhe nem se apaga.
void efeito_festa(const cena_t *c);
