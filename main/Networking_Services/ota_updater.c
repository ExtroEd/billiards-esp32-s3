#include "ota_updater.h"
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_ota_ops.h"
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"

static const char *TAG = "OTA_UPDATER";
static volatile bool s_ota_in_progress = false;

static void ota_task(void *pvParameter)
{
    char *url = (char *)pvParameter;
    ESP_LOGI(TAG, "Запуск OTA с URL: %s", url);

    esp_http_client_config_t http_cfg = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach, // Поддержка публичных HTTPS-сертификатов
        .timeout_ms = 15000,
        .keep_alive_enable = true,
    };

    esp_https_ota_config_t ota_cfg = {
        .http_config = &http_cfg,
    };

    esp_err_t err = esp_https_ota(&ota_cfg);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "OTA успешно завершено, перезагружаем ESP32-S3...");
        vTaskDelay(pdMS_TO_TICKS(1000));
        esp_restart();
    } else {
        ESP_LOGE(TAG, "Ошибка OTA: %s", esp_err_to_name(err));
        s_ota_in_progress = false;
    }

    free(url);
    vTaskDelete(NULL);
}

esp_err_t ota_start_update(const char *firmware_url)
{
    if (!firmware_url || strlen(firmware_url) == 0) {
        ESP_LOGE(TAG, "Пустой URL прошивки");
        return ESP_ERR_INVALID_ARG;
    }

    if (s_ota_in_progress) {
        ESP_LOGW(TAG, "OTA уже выполняется");
        return ESP_ERR_INVALID_STATE;
    }

    char *url_copy = strdup(firmware_url);
    if (!url_copy) {
        return ESP_ERR_NO_MEM;
    }

    s_ota_in_progress = true;
    BaseType_t ok = xTaskCreate(ota_task, "ota_task", 8192, url_copy, 5, NULL);
    if (ok != pdPASS) {
        ESP_LOGE(TAG, "Не удалось создать задачу ota_task");
        free(url_copy);
        s_ota_in_progress = false;
        return ESP_FAIL;
    }

    return ESP_OK;
}

void ota_confirm_current_firmware(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t ota_state;

    if (esp_ota_get_state_partition(running, &ota_state) == ESP_OK) {
        if (ota_state == ESP_OTA_IMG_PENDING_VERIFY) {
            ESP_LOGI(TAG, "Подтверждаем новую OTA-прошивку (отмена rollback)");
            esp_ota_mark_app_valid_cancel_rollback();
        }
    }
}
