#pragma once
// ESP RainMaker: app no telemovel e "Hey Google". So muda a fita atraves de
// fita.h, por isso o limitador de corrente aplica-se sempre.
void voz_inicia(void);              // depois do Wi-Fi iniciado, antes de rede_arranca()
const char *voz_estado(void);       // ligada, sem_ligacao, por_associar, indisponivel
