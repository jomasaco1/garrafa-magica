# Garrafa Mágica

<p align="center"><img src="docs/rotulo.jpg" width="420" alt="Rótulo da Garrafa Mágica, com as instruções de utilização"></p>

Uma garrafa de whisky transformada em candeeiro: 51 LEDs RGBNW e um ESP32-C6.
Controla-se por uma página no telemóvel, pela app ESP RainMaker, por voz com o
Google Home ou pelo botão da placa.

- Efeitos: Vela, Whisky, Arco-íris, Respiração e Cintilação, mais qualquer cor fixa
- Funciona sem internet, pela rede Wi-Fi da própria garrafa
- Acerta a hora pela internet (`pool.ntp.org`) ou, sem ela, pelo telemóvel que abrir a página
- Atualiza-se pela página, sem cabo, e volta sozinha à versão anterior se a nova falhar
- Limita a corrente da fita conforme o carregador indicado

## Usar

**Primeira vez:** quando a luz da placa pulsar em azul, toca em + na app ESP RainMaker e lê o QR
que vem com a garrafa. Escolhe um Wi-Fi de 2,4 GHz e espera pela luz verde.

| Luz da placa | Significa |
|---|---|
| Azul a pulsar | Pronta a emparelhar |
| Amarelo a piscar | A experimentar a rede |
| Verde, 5 segundos | Ligada. Depois apaga-se |
| Vermelho, 5 segundos | A rede não serviu: nome ou senha errados |
| Vermelho, um toque a cada 4 segundos | Sem Wi-Fi de casa, vai tentando |

Se a app disser que não encontra o aparelho, a garrafa já tem uma rede guardada: esquece-a primeiro.

**Voz:** na app Google Home, junta o serviço «ESP RainMaker» com a mesma conta.
Depois diz «Ok Google, liga a Vela» ou «Ok Google, muda a Garrafa Mágica para azul».
Testado só com um telemóvel Android.

**Sem a app** (funciona tudo menos a voz)**:** liga o telemóvel à rede `Garrafa-Magica` (senha de origem `garrafamagica`).
A página abre sozinha, ou vai a <http://192.168.4.1>. Na rede de casa, o endereço é
<http://garrafa-magica.local>. A rede da garrafa aparece durante 5 minutos depois de a
ligar e fica sempre ativa quando não há Wi-Fi de casa.

**Ao ligar à corrente** acende sempre em branco suave, a 30%. Se um efeito for demais para o
carregador, desliga e volta a ligar.

**Apagar sozinha:** na página, escolhe 15 ou 30 minutos, 1 ou 2 horas. No último minuto a luz baixa aos poucos.

**Atualizar:** em Definições, Atualizar, carrega em «Procurar atualização». A garrafa vai buscar a versão
nova a este repositório. Deixa a página aberta até dizer «Pronto». Nunca se atualiza sozinha.

**Perdeste o QR?** A garrafa mostra-o na página, em Definições, Código QR. É sempre o mesmo.

**Mudar de Wi-Fi:** na página, em Definições, Rede de casa. A ligação à voz mantém-se.

**Botão BOOT:** um toque passa ao efeito seguinte. Carregar 8 segundos, até piscar, e largar
esquece o Wi-Fi, para configurar de novo com o QR.

## Material e ligações

Placa ESP32-C6 com **8 MB de flash**, fita SK6812 RGBNW de 5 V e carregador de 5 V, 2,4 A ou mais.

| De | Para |
|---|---|
| 5 V | 5 V da placa e 5 V da fita |
| GND | GND da placa e GND da fita, em comum |
| GPIO2, com 330 Ω em série | DIN da fita |

- Fio de dados com menos de 10 cm: assim funcionou sem conversor de nível.
- Nunca alimentar a fita pelo pino 3V3, nem ligar a USB e outra fonte de 5 V ao mesmo tempo.
- Deixar a antena da placa livre de fita, fios e metal.
- Usar a garrafa bem lavada e completamente seca.

Os consumos medidos estão em [docs/HARDWARE.md](docs/HARDWARE.md).

## Compilar

Precisas de Linux e do [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.0.3/esp32c6/get-started/) **6.0.3**.
Os scripts procuram-no em `~/esp/esp-idf`, ou onde o `IDF_PATH` indicar.

```bash
git clone https://github.com/jomasaco1/garrafa-magica
cd garrafa-magica
./compila.sh
```

O resultado fica em `build/fita_c6.bin`. O script cria também `components/mbedtls`, uma cópia do
componente do ESP-IDF com uma correção oficial, sem a qual o C6 pode reiniciar ao ligar à voz.

Testes das contas, no PC e sem placa: `./testes/corre.sh`

## Atualizar sem cabo

Para voltar a uma versão publicada, sem compilar, usa o `.bin` das
[Releases](https://github.com/jomasaco1/garrafa-magica/releases) a partir do passo 2.

1. Sobe o `PROJECT_VER` em `CMakeLists.txt` e compila.
2. Na página: Definições, Atualizar, escolhe o `.bin` e envia.
3. Abre a página nos **5 minutos** seguintes e confirma a versão.

Sem esse último passo, a garrafa volta à versão anterior. É de propósito: protege-a de uma versão
que arranque mas perca a rede. Também dá pela linha de comandos:

```bash
curl -H "Expect:" --data-binary @build/fita_c6.bin http://garrafa-magica.local/ota
curl http://garrafa-magica.local/estado
```

## Gravar por USB

Só é preciso numa placa nova ou se a garrafa deixar de responder. Numa placa que já teve outro
programa, corre antes, **uma única vez**, `idf.py -p /dev/ttyACM0 erase-flash`.

```bash
source ~/esp/esp-idf/export.sh
idf.py -p /dev/ttyACM0 flash
```

> **Não uses `erase-flash` numa garrafa já oferecida.** Apaga a identidade da placa: o QR impresso
> deixa de servir. O comando acima mantém o Wi-Fi, a instalação e o QR.

### O QR de uma placa nova

Cada placa cria o seu código no primeiro arranque e mostra-o na página:

1. Liga o telemóvel ou o computador à rede `Garrafa-Magica` e abre <http://192.168.4.1>.
2. Em Definições, Código QR, carrega em «Guardar imagem».
3. Em Definições, Instalação, indica o número de LEDs e a corrente do carregador a 5 V.

Imprime o QR preto sobre branco, com a margem e pelo menos 3 cm de lado. **Não o publiques** nem o
geres num site: serve para configurar a garrafa. A página desenha-o sem internet.

Em alternativa, sem a página: `ferramentas/gera_qr.py` faz o QR a partir da linha
`a espera da app. QR:`, que a placa escreve na consola (`idf.py -p /dev/ttyACM0 monitor`) quando não
tem Wi-Fi guardado. As instruções estão no início do ficheiro.

## Criar um efeito

1. Escreve a função em `main/efeitos.c` e declara-a em `main/efeitos.h`. Ela só preenche as cores:
   o brilho e o limite de corrente aplicam-se depois.
2. Em `main/fita.c`, cria a pequena função `ef_…` e junta uma linha no **fim** da tabela `EFEITOS`.
   Os nomes para a voz seguem essa ordem.
3. Junta o nome no fim da lista `efeitos` em `main/pagina.html`.
4. Acrescenta-o a `testes/testa_efeitos.c`.

O comando de voz é criado sozinho, até 8 efeitos.

## Como está organizado

| Ficheiro | O que faz |
|---|---|
| `main/fita.c` | Fita, limitador de corrente e botão |
| `main/efeitos.c`, `cor.h` | Contas dos efeitos e das cores |
| `main/rede.c`, `espera.h`, `ap.h` | Wi-Fi de casa e rede da garrafa |
| `main/configura.c` | Primeira configuração, por Bluetooth com o QR |
| `main/voz.c` | ESP RainMaker e Google Home |
| `main/web.c`, `pagina.html` | Página, API e atualização |
| `main/portal.c`, `dns.h` | Abrir a página sozinha ao entrar na rede da garrafa |
| `main/sinal.c` | Luz da placa, com o estado da configuração |
| `main/atualiza.c` | Atualização pela internet, a partir das Releases |
| `main/festa.c` | Hora pela internet e dia marcado |
| `main/hora.h` | Regras para aceitar a hora do telemóvel |
| `main/config.h` | Pinos, consumos, nomes e tempos |
| `ferramentas/gera_qr.py` | Gera o QR de uma placa nova |

A API está em [docs/API.md](docs/API.md).

## Segurança

A página e a atualização **não pedem senha**. Quem estiver na mesma rede, ou na rede da garrafa,
pode controlá-la, ver o código QR e enviar-lhe firmware. Usa-a numa rede de confiança, não abras a porta 80 para a
internet e, se quiseres, muda a senha da garrafa em Definições, Rede da garrafa.

## Ideias para continuar

- Editor de efeitos na página, sem programar. A partição `dados` tem 1,9 MB livres.
- A página pedir os nomes dos efeitos à garrafa, em vez de os ter escritos.
- Atualizar à distância pelo RainMaker.

## Licença

MIT, © 2026 Jomasaco, ver [LICENSE](LICENSE). O ficheiro em `patches/` altera código da Espressif e segue a licença
Apache 2.0 do ESP-IDF. Os componentes descarregados ao compilar têm as suas próprias licenças.
