# Hardware e consumos

## Placa

ESP32-C6 com 8 MB de flash e conversor USB CH343. A tabela de partições (`partitions.csv`) precisa
dos 8 MB e **não se muda por atualização sem fios**: só por USB.

| Partição | Tamanho | Para que serve |
|---|---|---|
| `nvs` | 48 KB | Wi-Fi, instalação, último estado |
| `fctry` | 24 KB | Identidade RainMaker. Se se perder, o QR impresso deixa de servir |
| `ota_0`, `ota_1` | 3 MB cada | Duas versões do firmware |
| `dados` | 1920 KB | Livre |

Pinos: GPIO2 para a fita, GPIO8 para o LED RGB da placa, GPIO9 para o botão BOOT. Evitar GPIO4, 5, 8, 9 e 15 (arranque) e
GPIO12 e 13 (USB) para outras coisas.

## Fita

51 LEDs, ordem GRBW, alimentada só numa ponta. O LED 0 fica no gargalo e o último no fundo
(`LED0_NO_GARGALO` em `main/config.h`).

## Consumo medido a 5 V

| Situação | Total, com a placa |
|---|---|
| 51 LEDs, tudo a 100% | 1,81 A (cerca de 9 W) |
| Placa sozinha, com Wi-Fi | 0,13 a 0,15 A |

As constantes do limitador vêm de medições com 141 LEDs, alimentados nas duas pontas:

| Canal | mA por LED a 100% | Constante |
|---|---|---|
| Vermelho | 7,8 | `DM_R` 78 |
| Verde | 7,9 | `DM_G` 79 |
| Azul | 7,8 | `DM_B` 78 |
| Branco | 16,1 | `DM_W` 161 |

Cada canal é linear: a 50% gasta metade. Com tudo ligado, as contas ficam acima do real (cerca de
17% com 51 LEDs), ou seja, erram para o lado seguro.

## Limitador

`limite da fita = 90% da corrente do carregador − 300 mA para a placa`, no máximo 5 A.

O carregador indica-se na página, em Definições, Instalação. Conta a corrente **a 5 V**: muitos
carregadores de telemóvel só dão a potência anunciada a 9 V. Com 2,4 A e 51 LEDs, só o teste
«Tudo ligado» é ligeiramente reduzido. Sem configurar, assume um carregador de 1 A.

## Por medir

Picos de consumo do Wi-Fi e aquecimento durante várias horas dentro da garrafa.

## Problemas conhecidos

| Sintoma | Causa provável |
|---|---|
| Estado diz `QUEBRA DE TENSAO` | Carregador fraco ou fios finos. Desligar da ficha também pode contar. Baixa a corrente em Definições, Instalação |
| Branco passa a âmbar fraco no «tudo ligado» | A alimentação não aguenta. Desliga e volta a ligar: arranca em branco a 30%. Depois baixa a corrente na Instalação. O limite controla a média, não os picos |
| Vermelho e verde trocados | Mudar `ORDEM_CORES` em `main/config.h` |
| Piscadelas com a cor parada | Fio de dados comprido ou GND em falta. Também ajuda alimentar só o primeiro LED por um 1N4007 |
| Último LED apagado no teste «Primeiro e último» | Fita interrompida ou número de LEDs errado |
| Some da rede depois de atualizar | Esperar 5 minutos: volta à versão anterior. Costuma ser sinal fraco |
| O Google não consegue aceder | Abrir a app Google Home e tentar outra vez |
