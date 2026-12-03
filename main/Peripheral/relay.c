#include "relay.h"
#include "hardware_config.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "RELAY";
static bool s_relay_is_on = false;

void relay_init(void) {
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << RELAY_LIGHT_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);
    
    gpio_set_level(RELAY_LIGHT_GPIO, 0); // По умолчанию выключено
    s_relay_is_on = false;
    
    ESP_LOGI(TAG, "Relay initialized successfully on GPIO %d", RELAY_LIGHT_GPIO);
}

void relay_set_state(bool enable) {
    s_relay_is_on = enable;
    gpio_set_level(RELAY_LIGHT_GPIO, enable ? 1 : 0);
    ESP_LOGI(TAG, "Relay state -> %s", enable ? "ON (Свет горит)" : "OFF (Свет выключен)");
}

bool relay_get_state(void) {
    return s_relay_is_on;
}
