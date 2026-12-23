# Garrafa Mágica: notas para o Claude Code

Responder em português europeu. Ler primeiro `README.md`; consumos em `docs/HARDWARE.md`, API em `docs/API.md`.

## Regras
- ESP-IDF 6.0.3, alvo esp32c6. Compilar com `./compila.sh`. Testes no PC: `./testes/corre.sh`.
- Só `mostra()` em `main/fita.c` escreve cores na fita, e aplica sempre o limitador. Não o contornar.
- As constantes `DM_*` só se mudam com medições novas, registadas em `docs/HARDWARE.md`.
- Manter sempre `/ota`, `/config`, a rede própria e a confirmação após atualizar. Sem isso, só o USB salva a placa.
- Nunca correr `erase-flash` sem a pessoa confirmar: apaga a identidade RainMaker e o QR impresso deixa de servir.
- `partitions.csv` só muda por USB. Não mexer sem necessidade.
- Subir `PROJECT_VER` em cada atualização. Depois de enviar, ler `/estado` em menos de 5 minutos.
- Efeitos novos vão no FIM da tabela `EFEITOS`: os ids da voz (`Efeito1`...) seguem a ordem e não podem mudar.
- `voz.c` só muda a fita através de `fita.h`.
- Nunca pôr no repositório senhas da rede de casa, o QR ou o código da placa.
- Pedir confirmação antes de gravar por USB ou enviar uma atualização.

## Decisões
- Matter posto de lado: a Google pede um hub. A voz usa o RainMaker.
- A rede escolhida na app ou na página é testada antes de ser guardada.
- A fita arranca sempre em branco (só o LED W) a 30%. Não guardar o último efeito: com um carregador fraco, a garrafa prendia em cada arranque.
- O nome do projeto e do `.bin` continua `fita_c6`.
- Atualização pela internet: a Release tem de ter a etiqueta `vX.Y.Z` e o ficheiro `fita_c6_X.Y.Z.bin`. Só a pedido da pessoa.
