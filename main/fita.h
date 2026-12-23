#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

void fita_inicia(void);
void fita_teste(int n);          // 0 = desligada
int  fita_teste_atual(void);
void fita_liga(bool ligada);     // ligar volta ao que estava antes de desligar
bool fita_ligada(void);
int  fita_num_testes(void);
const char *fita_nome_teste(void);
// Efeitos decorativos, para a app, a pagina e o botao: 0 = cor fixa, 1.. = efeitos
int  fita_num_efeitos(void);
const char *fita_nome_efeito(int i);
void fita_efeito(int i);         // tambem liga
int  fita_efeito_atual(void);    // o que esta (ou estava, se desligada); -1 = teste tecnico
// Temporizador: apaga daqui a "min" minutos (0 cancela). Falha se a luz estiver apagada.
esp_err_t fita_apaga_em(int min);
uint32_t fita_apaga_falta(void); // segundos que faltam, 0 = sem temporizador
void fita_brilho(int pct);       // 1..100
int  fita_brilho_atual(void);
void fita_cor(uint8_t r, uint8_t g, uint8_t b, uint8_t w);   // cor fixa (teste 8)
void fita_cor_valores(uint8_t out[4]);
void fita_pausa(bool pausa);     // apaga e para de escrever (durante o OTA)

// Limitador e instalacao
uint32_t  fita_ma(void);         // corrente estimada apos o limite, em mA
bool      fita_cortando(void);   // true se o limite esta a reduzir o brilho
uint32_t  fita_fonte_ma(void);   // corrente da fonte a 5 V, em mA
uint32_t  fita_num_leds(void);   // LEDs que acendem (1..MAX_LEDS)
int32_t   fita_limite_ma(void);  // limite de corrente usado pelo limitador, em mA
esp_err_t fita_config_grava(uint32_t fonte_ma, uint32_t num_leds);  // valida, grava na NVS e aplica
