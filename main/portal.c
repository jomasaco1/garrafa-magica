// Servidor DNS so no AP proprio: responde a qualquer nome com o IP da peca.
// O telemovel testa a internet, cai na pagina (ver nao_existe() em web.c) e
// abre-a como "inicio de sessao". Na rede de casa nao responde a ninguem.
#include "portal.h"
#include "dns.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

static const char *TAG = "portal";

static void tarefa(void *arg)
{
    static uint8_t p[512];
    while (1) {
        esp_netif_ip_info_t ip = {0};
        esp_netif_get_ip_info(esp_netif_get_handle_from_ifkey("WIFI_AP_DEF"), &ip);
        int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        struct sockaddr_in eu = { .sin_family = AF_INET, .sin_port = htons(53),
                                  .sin_addr.s_addr = ip.ip.addr };
        if (ip.ip.addr && s >= 0 && bind(s, (struct sockaddr *)&eu, sizeof(eu)) == 0) {
            ESP_LOGI(TAG, "pronto em " IPSTR, IP2STR(&ip.ip));
            while (1) {
                struct sockaddr_in de;
                socklen_t t = sizeof(de);
                int n = recvfrom(s, p, sizeof(p), 0, (struct sockaddr *)&de, &t);
                if (n < 0) break;
                size_t r = dns_responde(p, n, sizeof(p), (const uint8_t *)&ip.ip.addr);
                if (r) sendto(s, p, r, 0, (struct sockaddr *)&de, t);
            }
        }
        ESP_LOGW(TAG, "DNS parou, recomeca em 5 s");
        if (s >= 0) close(s);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void portal_inicia(void) { xTaskCreate(tarefa, "portal", 3072, NULL, 3, NULL); }
