#/**
 * @file main.c
 * @brief ESP32 LED Blink Example (ESP-IDF)
 *
 * This example blinks an external LED connected to a GPIO pin on the ESP32.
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

#define BLINK_GPIO GPIO_NUM_2  /**< Default LED GPIO (GPIO2 for most ESP32-DevKitC boards) */

/**
 * @brief Main application entry point.
 *
 * Configures the LED GPIO and blinks the LED at 500ms intervals.
 */
void app_main() {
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
		vTaskDelay(pdMS_TO_TICKS(500));
		// Turn the LED off
		gpio_set_level(BLINK_GPIO, 0);
		vTaskDelay(pdMS_TO_TICKS(500));
	}
}