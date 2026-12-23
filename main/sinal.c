#include "sinal.h"
#include "config.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "rede.h"

static led_strip_handle_t s_led;

static void tarefa(void *arg)
{
    sinal_t s = {0};
    uint8_t antes[3] = { 1, 1, 1 };       // diferente de apagado: obriga a escrever logo
    while (1) {
        rede_info_t r;
        uint8_t c[3];
        rede_info(&r);
        sinal_cor(&s, r.wifi, r.teste, (uint32_t)(esp_timer_get_time() / 1000), c);
        if (memcmp(c, antes, sizeof(c)) != 0) {
            led_strip_set_pixel(s_led, 0, c[0], c[1], c[2]);
            if (led_strip_refresh(s_led) == ESP_OK) memcpy(antes, c, sizeof(c));
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void sinal_inicia(void)
{
    // Por SPI: a fita usa os dois canais de envio do RMT
    const led_strip_config_t cfg = {
        .strip_gpio_num = PINO_SINAL,
        .max_leds = 1,
        .led_model = LED_MODEL_WS2812,
        .color_component_format = ORDEM_SINAL,
    };
    const led_strip_spi_config_t spi = { .clk_src = SPI_CLK_SRC_DEFAULT, .spi_bus = SPI2_HOST };
    esp_err_t e = led_strip_new_spi_device(&cfg, &spi, &s_led);
    if (e != ESP_OK) {                    // sem sinal, a peca funciona na mesma
        ESP_LOGE("sinal", "LED da placa: %s", esp_err_to_name(e));
        return;
    }
    xTaskCreate(tarefa, "sinal", 3072, NULL, 2, NULL);
}
