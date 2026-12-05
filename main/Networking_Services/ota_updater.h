#pragma once

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Запускает фоновую задачу OTA-обновления по указанному URL.
 * Возвращает ESP_OK, если задача успешно стартовала.
 */
esp_err_t ota_start_update(const char *firmware_url);

/**
 * Подтверждает, что текущая загруженная по OTA прошивка работает штатно,
 * и отменяет автоматический откат при следующей перезагрузке.
 * Вызывать после успешного старта Wi-Fi и подключения к MQTT-брокеру.
 */
void ota_confirm_current_firmware(void);

#ifdef __cplusplus
}
#endif
