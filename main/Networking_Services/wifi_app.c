#include "wifi_app.h"
#include "app_mqtt_client.h"
#include "secrets.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_netif.h"
#include "system_state.h"

static const char *TAG = "WIFI_APP";

#define NVS_NAMESPACE      "wifi_config"
#define NVS_KEY_SSID       "ssid"
#define NVS_KEY_PASS       "pass"

#define WIFI_NO_INTERNET_INITIAL_SEC  90    // Начальный порог без MQTT/интернета
#define WIFI_NO_INTERNET_MAX_SEC      300   // Максимальная пауза между принудительными переподключениями
#define WIFI_MONITOR_PERIOD_MS        5000

static EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static wifi_app_mode_t s_current_mode = WIFI_APP_MODE_NONE;
static esp_netif_t *s_netif_sta = NULL;
static int s_retry_num = 0;
static volatile int s_no_internet_sec = 0;
static volatile int s_reconnect_threshold_sec = WIFI_NO_INTERNET_INITIAL_SEC;
static volatile bool s_manual_reconnecting = false;

static bool connect_to_wifi(const char *ssid, const char *pass);
static void wifi_health_monitor_task(void *pvParameters);

void wifi_app_force_reconnect(void)
{
    ESP_LOGW(TAG, "Принудительное переподключение Wi-Fi из-за потери интернета (следующий порог: %d сек)...",
             s_reconnect_threshold_sec);
    s_manual_reconnecting = true;
    s_no_internet_sec = 0;
    s_current_mode = WIFI_APP_MODE_NONE;

    if (s_wifi_event_group != NULL) {
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }

    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(500));
    s_manual_reconnecting = false;
    esp_wifi_connect();
}

static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        s_current_mode = WIFI_APP_MODE_NONE;
        if (s_wifi_event_group != NULL) {
            xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        }

        if (s_manual_reconnecting) {
            return;
        }

        s_retry_num++;
        int delay_ms = (s_retry_num <= 10) ? 500 : 3000;
        ESP_LOGW(TAG, "Wi-Fi отключён. Повтор #%d через %d мс...", s_retry_num, delay_ms);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
        esp_wifi_connect();
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Успешно получен IP-адрес: " IPSTR, IP2STR(&event->ip_info.ip));

        s_retry_num = 0;
        s_no_internet_sec = 0;
        s_current_mode = WIFI_APP_MODE_STA;

        system_state_init_sntp();

        ESP_LOGI(TAG, "Запуск/проверка MQTT клиента...");
        mqtt_app_start();

        if (s_wifi_event_group != NULL) {
            xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        }
    }
}

static void wifi_health_monitor_task(void *pvParameters)
{
    (void)pvParameters;

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(WIFI_MONITOR_PERIOD_MS));

        if (s_current_mode == WIFI_APP_MODE_STA) {
            if (mqtt_app_is_connected()) {
                s_no_internet_sec = 0;
                s_reconnect_threshold_sec = WIFI_NO_INTERNET_INITIAL_SEC;
            } else {
                s_no_internet_sec += (WIFI_MONITOR_PERIOD_MS / 1000);
                ESP_LOGW(TAG, "Wi-Fi есть, но MQTT не в сети уже %d сек (порог %d сек)",
                         s_no_internet_sec, s_reconnect_threshold_sec);

                if (s_no_internet_sec >= s_reconnect_threshold_sec) {
                    int next_threshold = s_reconnect_threshold_sec * 2;
                    if (next_threshold > WIFI_NO_INTERNET_MAX_SEC) {
                        next_threshold = WIFI_NO_INTERNET_MAX_SEC;
                    }
                    s_reconnect_threshold_sec = next_threshold;
                    wifi_app_force_reconnect();
                }
            }
        } else {
            s_no_internet_sec = 0;
        }
    }
}

static bool connect_to_wifi(const char *ssid, const char *pass)
{
    if (s_wifi_event_group == NULL) {
        s_wifi_event_group = xEventGroupCreate();
    } else {
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);
    }

    s_retry_num = 0;
    s_no_internet_sec = 0;
    s_reconnect_threshold_sec = WIFI_NO_INTERNET_INITIAL_SEC;

    if (s_netif_sta == NULL) {
        s_netif_sta = esp_netif_create_default_wifi_sta();
    }

    wifi_config_t wifi_config = {0};
    strncpy((char*)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid));
    strncpy((char*)wifi_config.sta.password, pass, sizeof(wifi_config.sta.password));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    esp_wifi_set_max_tx_power(28);

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE, pdFALSE, portMAX_DELAY);

    return (bits & WIFI_CONNECTED_BIT) != 0;
}

void wifi_app_init(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    xTaskCreate(wifi_health_monitor_task, "wifi_health_mon", 3072, NULL, 4, NULL);

    ESP_LOGI(TAG, "Подключение к Wi-Fi сети из secrets.h (%s)...", SECRET_WIFI_SSID);

    if (connect_to_wifi(SECRET_WIFI_SSID, SECRET_WIFI_PASS)) {
        ESP_LOGI(TAG, "Wi-Fi успешно подключен!");
    } else {
        ESP_LOGE(TAG, "Критическая ошибка: не удалось подключиться к Wi-Fi.");
    }
}

bool wifi_app_is_connected(void)
{
    return (s_current_mode == WIFI_APP_MODE_STA);
}

wifi_app_mode_t wifi_app_get_mode(void)
{
    return s_current_mode;
}
