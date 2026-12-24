#pragma once

// ---- Fita ----
#define PINO_FITA      2      // GPIO2, com 330 ohm em serie ate ao DIN
#define PINO_BOTAO     9      // BOOT, ativo a LOW
#define PINO_SINAL     8      // LED RGB da placa: estado da configuracao (sinal.h)
#define ORDEM_SINAL    LED_STRIP_COLOR_COMPONENT_FMT_GRB   // se verde e vermelho sairem trocados: FMT_RGB
#define SEG_REPOR      8      // carregar tanto tempo esquece a rede (para configurar de novo)
#define MAX_LEDS       300    // a fita e criada com este tamanho; num_leds (NVS) diz quantos acendem
// Se vermelho e verde sairem trocados: LED_STRIP_COLOR_COMPONENT_FMT_RGBW
#define ORDEM_CORES    LED_STRIP_COLOR_COMPONENT_FMT_GRBW
#define BRILHO_INICIAL 30     // %, so o LED branco: qualquer carregador aguenta
#define LED0_NO_GARGALO 1    // na garrafa, a fita comeca em cima e acaba no fundo
#define MS_QUADRO      25
#define MS_TRANSICAO   900    // ao mudar de cor ou de efeito, ligar e desligar

// ---- Limitador de corrente ----
// Medido a 22/12/2026 (FICHA_PLACA_E_CONSUMO.md). Decimas de mA por LED a 255, por canal.
#define DM_R            78
#define DM_G            79
#define DM_B            78
#define DM_W           161

// Instalacao: configuravel por POST /config e guardada na NVS
#define FONTE_MA_PADRAO 1000  // sem configurar: fonte de 1 A
#define FONTE_MA_MIN    500
#define FONTE_MA_MAX    10000
#define LEDS_PADRAO     141

// A placa sozinha mede 130 a 150 mA com Wi-Fi. A reserva e maior por causa dos picos de radio.
#define PLACA_MA         150  // somado ao consumo mostrado
#define RESERVA_PLACA_MA 300  // descontado ao que a fita pode gastar
// limite_ma (so a fita) = fonte_ma * 90 / 100 - RESERVA_PLACA_MA, e nunca acima de TETO_MA
#define TETO_MA         5000

// Hora local, so para saber o dia (festa.c). Belgica; Portugal seria "WET0WEST,M3.5.0/1,M10.5.0"
#define FUSO           "CET-1CEST,M3.5.0,M10.5.0/3"
#define SERVIDOR_HORA  "pool.ntp.org"        // sem internet, a pagina da a hora do telemovel

// ---- Rede ----
#define NOME_PECA      "Garrafa Mágica"      // nome inicial na app; muda-se la
#define NOME_REDE      "garrafa-magica"      // http://garrafa-magica.local
#define AP_SSID        "Garrafa-Magica"
#define AP_SENHA       "garrafamagica"  // minimo 8 caracteres
#define AP_MINUTOS     5              // apos o arranque ou apos configurar a rede
#define AP_SEM_WIFI_S  120            // Wi-Fi perdido ha tanto tempo: o AP volta

// Onde a garrafa procura versoes novas: Release vX.Y.Z com o ficheiro fita_c6_X.Y.Z.bin
#define REPOSITORIO    "https://github.com/jomasaco1/garrafa-magica"

// Depois de um OTA, se ninguem abrir a pagina neste tempo, volta ao anterior
#define SEG_CONFIRMAR  300
