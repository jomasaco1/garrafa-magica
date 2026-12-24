#include "esp_app_desc.h"
#include "esp_check.h"
#include "esp_log.h"
#include "festa.h"
#include "fita.h"
#include "nvs_flash.h"
#include "portal.h"
#include "rede.h"
#include "sinal.h"
#include "voz.h"
#include "web.h"

void app_main(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        e = nvs_flash_init();
    }
    ESP_ERROR_CHECK(e);
    ESP_LOGI("main", "fita_c6 versao %s", esp_app_get_description()->version);

    fita_inicia();   // branco a 30%, sempre
    rede_inicia();
    festa_inicia();  // depois da rede (usa o TCP/IP)
    voz_inicia();    // tem de vir antes de a rede comecar a ligar
    rede_arranca();
    web_inicia();
    portal_inicia();
    sinal_inicia();
}
