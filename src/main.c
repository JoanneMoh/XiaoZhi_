/**
 * @file main.c
 * @brief ESP32 LED Blink and Serial Print Example (ESP-IDF)
 *
 * This example demonstrates multitasking on the ESP32 using FreeRTOS.
 * It blinks an external LED connected to a GPIO pin and prints a message
 * to the serial monitor at different intervals using separate tasks.
 *
 * Hardware setup:
 * - Connect an LED (with a suitable current-limiting resistor) between GPIO2 and GND.
 * - Update BLINK_GPIO if you use a different pin.
 *
 * Note:
 * - The ESP32-WROOM-32D module and the development board do not have an onboard LED.
 * - This example assumes an external LED is connected to GPIO2.
 *
 * @author Lim Kai Zhe
 * @date 2025-09-10
 */

// Standard headers
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"

#include "esp_http_client.h"
#include "cJSON.h"

// WiFi configuration 
#define WIFI_SSID      "Oppo Reno11 Pro 5G"      
#define WIFI_PASS      "12345678"  
#define WIFI_MAX_RETRY 5

static const char *TAG = "wifi_station";
static int s_retry_num = 0;


// Qwen/OpenAI API configuration
#define QWEN_API_ENDPOINT "https://dashscope-intl.aliyuncs.com/compatible-mode/v1/chat/completions" /**< Qwen/OpenAI endpoint URL */
#define QWEN_API_KEY      "Bearer sk-a6cd551e71f1472ab3ff3532c43f677a" /**< Qwen/OpenAI API key (use 'Bearer ' prefix) */
#define QWEN_MODEL        "qwen-flash"          /**< Qwen model name */

// Example user query (replace or set dynamically as needed)
#define QWEN_USER_QUERY   "What is the capital of France?"

/**
 * @brief Task to send a query to the Qwen/OpenAI endpoint and print the response.
 *
 * @param pvParameters Not used.
 */
void qwen_query_task(void *pvParameters)
{
    // Prepare JSON request body
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "model", QWEN_MODEL);
    cJSON *messages = cJSON_CreateArray();
    cJSON *user_msg = cJSON_CreateObject();
    cJSON_AddStringToObject(user_msg, "role", "user");
    cJSON_AddStringToObject(user_msg, "content", QWEN_USER_QUERY);
    cJSON_AddItemToArray(messages, user_msg);
    cJSON_AddItemToObject(root, "messages", messages);
    char *post_data = cJSON_PrintUnformatted(root);

    esp_http_client_config_t config = {
        .url = QWEN_API_ENDPOINT,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 10000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);

    // Set HTTP headers
    esp_http_client_set_header(client, "Authorization", QWEN_API_KEY);
    esp_http_client_set_header(client, "Content-Type", "application/json");

    // Set POST body
    esp_http_client_set_post_field(client, post_data, strlen(post_data));

    // Perform the request
    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        int status = esp_http_client_get_status_code(client);
        printf("Qwen API HTTP Status: %d\n", status);
        char buffer[1025];
        int read_len = esp_http_client_read_response(client, buffer, 1024);
        if (read_len > 0) {
            buffer[read_len] = '\0';
            printf("Qwen API response: %s\n", buffer);
        } else {
            printf("No response body received from Qwen API.\n");
        }
    } else {
        printf("HTTP POST request to Qwen API failed: %s\n", esp_err_to_name(err));
    }

    // Clean up
    esp_http_client_cleanup(client);
    cJSON_Delete(root);
    free(post_data);

    // Delete this task when done
    vTaskDelete(NULL);
}

/**
 * @brief Event handler for WiFi events
 */
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < WIFI_MAX_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "Retrying to connect to the AP");
        } else {
            ESP_LOGI(TAG, "Connect to the AP fail");
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP: %s", ip4addr_ntoa(&event->ip_info.ip));
        s_retry_num = 0;
    }
}

/**
 * @brief Initialize WiFi as a station and connect
 */
void wifi_init_sta(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .capable = true,
                .required = false
            },
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_init_sta finished.");
    ESP_LOGI(TAG, "connect to ap SSID:%s password:%s", WIFI_SSID, WIFI_PASS);
}


#define BLINK_GPIO GPIO_NUM_2  /**< GPIO pin for external LED */
#define BLINK_ON_TIME_MS 1000  /**< LED ON duration in milliseconds */
#define BLINK_OFF_TIME_MS 2000 /**< LED OFF duration in milliseconds */
#define SERIAL_PRINT_INTERVAL_MS 10000 /**< Serial print interval in milliseconds */

/**
 * @brief Task to blink an external LED at a 3-second interval (1s ON, 2s OFF).
 *
 * @param pvParameters Not used.
 */
void led_blink_task(void *pvParameters)
{
    // Configure the GPIO pin for output
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BLINK_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);

    while (1) {
        // Turn the LED on
        gpio_set_level(BLINK_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(BLINK_ON_TIME_MS));

        // Turn the LED off
        gpio_set_level(BLINK_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(BLINK_OFF_TIME_MS));
    }
}

/**
 * @brief Task to print a message to the serial monitor every 10 seconds.
 *
 * @param pvParameters Not used.
 */
void serial_print_task(void *pvParameters)
{
    while (1) {
        printf("Hello from ESP32! This message prints every 10 seconds.\n");
        vTaskDelay(pdMS_TO_TICKS(SERIAL_PRINT_INTERVAL_MS));
    }
}

/**
 * @brief Main application entry point.
 *
 * Creates two FreeRTOS tasks:
 * - One for blinking the LED.
 * - One for printing to the serial monitor.
 */
void app_main(void)
{
    // Initialize NVS (required for WiFi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize and connect to WiFi
    wifi_init_sta();

    // Create the LED blink task with default priority
    xTaskCreate(
        led_blink_task,      // Task function
        "LED_Blink_Task",    // Name of the task
        2048,                // Stack size in words
        NULL,                // Task input parameter
        5,                   // Priority
        NULL                 // Task handle
    );

    // Create the serial print task with default priority
    xTaskCreate(
        serial_print_task,   // Task function
        "Serial_Print_Task", // Name of the task
        2048,                // Stack size in words
        NULL,                // Task input parameter
        5,                   // Priority
        NULL                 // Task handle
    );

    // Create the Qwen query task (runs once at startup)
    xTaskCreate(
        qwen_query_task,     // Task function
        "Qwen_Query_Task",  // Name of the task
        8192,                // Stack size in words (increase if needed)
        NULL,                // Task input parameter
        5,                   // Priority
        NULL                 // Task handle
    );
}