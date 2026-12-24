#pragma once
// Dia de festa: data e nome gravados UMA vez, so nesta placa, em tres copias na
// particao "dados". Nenhuma atualizacao lhes toca. Nunca escrever nomes ou datas no codigo.
// NAO RETIRAR em versoes futuras: ha garrafas oferecidas que contam com isto.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#define FESTA_MARCA 0x41545346u       // "FSTA"
typedef struct {
    uint32_t marca;
    uint8_t dia, mes, de, ate;        // das "de" horas ate antes das "ate" (24 = meia-noite)
    char nome[36];
    uint32_t crc;                     // de tudo o que esta antes
} festa_t;

static inline bool festa_valida(const festa_t *f)
{
    static const uint8_t DIAS[12] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (f->mes < 1 || f->mes > 12 || f->dia < 1 || f->dia > DIAS[f->mes - 1]) return false;
    if (f->de >= f->ate || f->ate > 24) return false;
    const size_t n = strnlen(f->nome, sizeof(f->nome));
    if (n < 1 || n > 32) return false;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)f->nome[i] < 32 || f->nome[i] == '"' || f->nome[i] == '\\') return false;
    return true;
}

// Sem hora certa (1970) nunca ha festa
static inline bool festa_e_agora(const festa_t *f, const struct tm *t)
{
    return t->tm_year >= 126 && t->tm_mon + 1 == f->mes && t->tm_mday == f->dia &&
           t->tm_hour >= f->de && t->tm_hour < f->ate;
}

#ifdef ESP_PLATFORM
#include "esp_err.h"
void        festa_inicia(void);              // le a data e acerta a hora pela internet
esp_err_t   festa_grava(const festa_t *f);   // so uma vez; depois ESP_ERR_INVALID_STATE
esp_err_t   festa_ensaio(void);              // mostra-a durante um minuto
bool        festa_ativa(void);
// O relogio nao tem pilha: sem corrente volta a 1970. Acerta-se pela internet ou, sem ela,
// pelo telemovel que abrir a pagina. A internet manda sempre.
esp_err_t   hora_acerta(const char *t);      // segundos desde 1970; INVALID_STATE se a internet ja acertou
const char *hora_estado(void);               // por_acertar, guardada (de antes de reiniciar), telemovel, internet
const char *festa_nome(void);                // "" fora da festa
#endif
