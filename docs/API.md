# API

Sem senha, na porta 80. Os pedidos que mudam alguma coisa são `POST`.

| Pedido | O que faz |
|---|---|
| `GET /estado` | Tudo em JSON: versão, rede, voz, efeito, cor, consumo |
| `POST /liga?v=1` | 1 liga com o último efeito usado desde o arranque, 0 apaga |
| `POST /teste?n=9&b=50` | Efeito (tabela abaixo) e brilho de 1 a 100. Ambos opcionais |
| `POST /cor?r=255&g=90&b=0&w=60` | Cor fixa, 0 a 255 por canal. Os que faltam são 0 |
| `POST /config?fonte=2400&leds=51` | Carregador em mA a 5 V (500 a 10000) e LEDs (1 a 300) |
| `POST /wifi` | Testa uma rede e só a guarda se ligar. Corpo: nome, mudança de linha, senha |
| `POST /wifi/tentar` | Tenta já a rede guardada |
| `POST /redes`, `GET /redes` | Procura redes; mostra o resultado |
| `GET /ap`, `POST /ap` | Lê ou muda o nome e a senha da rede da garrafa. Corpo como em `/wifi` |
| `POST /ap/ligar` | Liga a rede da garrafa, ou prolonga, 5 minutos |
| `POST /temporizador?min=30` | Apaga daqui a esses minutos (0 a 480). 0 cancela. O que falta vem em `apaga_s`, em `/estado` |
| `POST /atualiza/procura` | Pergunta ao GitHub qual é a versão mais recente |
| `POST /atualiza/instala` | Instala a versão encontrada e reinicia |
| `GET /atualiza` | Estado da procura ou da instalação, em percentagem |
| `GET /qr` | Texto do código QR desta placa. Não o publicar |
| `POST /repor?id=N` | Esquece o Wi-Fi e reinicia, pronta para configurar com o QR. `N` é o `id` de `/estado`, que muda em cada arranque |
| `POST /ota` | Atualiza. Corpo: o ficheiro `.bin` |

| n | Efeito | n | Efeito |
|---|---|---|---|
| 0 | Desligada | 7 | Tudo ligado |
| 1 | Vermelho | 8 | Cor fixa |
| 2 | Verde | 9 | Vela |
| 3 | Azul | 10 | Respiração |
| 4 | Branco (canal W) | 11 | Arco-íris |
| 5 | Um LED a correr | 12 | Cintilação |
| 6 | Primeiro e último LED | 13 | Whisky |

Em `/estado`, `ma` é o consumo estimado da placa mais a fita, e `limite_ma` é só da fita.
