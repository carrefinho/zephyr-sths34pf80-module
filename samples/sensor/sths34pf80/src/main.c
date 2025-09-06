/*
 * Copyright (c) 2024
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/sensor/sths34pf80.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/dt-bindings/sensor/sths34pf80.h>

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

#define STHS34PF80_NODE DT_NODELABEL(sths34pf80_sensor)

#if DT_NODE_EXISTS(STHS34PF80_NODE)
static const struct device *const sths34pf80_dev = DEVICE_DT_GET(STHS34PF80_NODE);
#else
#error "STHS34PF80 device node not found in device tree"
#endif

/* LED definitions - using led0 for presence, led1 for motion */
static const struct gpio_dt_spec presence_led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec motion_led = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);

/* Get ODR from device tree and calculate polling interval */
#define SENSOR_ODR DT_PROP(STHS34PF80_NODE, odr)

/* Convert ODR enum to actual frequency in Hz */
static float odr_to_frequency(uint8_t odr) {
	switch (odr) {
	case STHS34PF80_DT_ODR_0_25_HZ: return 0.25f;
	case STHS34PF80_DT_ODR_0_5_HZ:  return 0.5f;
	case STHS34PF80_DT_ODR_1_HZ:    return 1.0f;
	case STHS34PF80_DT_ODR_2_HZ:    return 2.0f;
	case STHS34PF80_DT_ODR_4_HZ:    return 4.0f;
	case STHS34PF80_DT_ODR_8_HZ:    return 8.0f;
	case STHS34PF80_DT_ODR_15_HZ:   return 15.0f;
	case STHS34PF80_DT_ODR_30_HZ:   return 30.0f;
	default:                        return 1.0f;  /* fallback */
	}
}

/* Calculate polling interval: 2x the ODR period (half the ODR frequency) */
static uint32_t get_polling_interval_ms(void) {
	float odr_freq = odr_to_frequency(SENSOR_ODR);
	float polling_freq = odr_freq / 2.0f;  /* Half the ODR frequency */
	uint32_t interval_ms = (uint32_t)(1000.0f / polling_freq);
	return interval_ms;
}

static void print_sensor_value(const char *name, struct sensor_value *val)
{
	if (val->val2 >= 0) {
		LOG_INF("%s: %d.%06d", name, val->val1, val->val2);
	} else {
		LOG_INF("%s: %d.%06d", name, val->val1, -val->val2);
	}
}

static void read_and_display_sensors(const struct device *dev)
{
	struct sensor_value ambient_temp, object_temp, presence, motion;
	int ret;

	/* Fetch sensor data */
	ret = sensor_sample_fetch(dev);
	if (ret < 0) {
		LOG_ERR("Failed to fetch sensor data: %d", ret);
		return;
	}

	/* Read ambient temperature */
	ret = sensor_channel_get(dev, SENSOR_CHAN_AMBIENT_TEMP, &ambient_temp);
	if (ret < 0) {
		LOG_ERR("Failed to read ambient temperature: %d", ret);
	} else {
		print_sensor_value("Ambient Temp (°C)", &ambient_temp);
	}

	/* Read object temperature */
	ret = sensor_channel_get(dev, STHS34PF80_CHAN_OBJECT_TEMP, &object_temp);
	if (ret < 0) {
		LOG_ERR("Failed to read object temperature: %d", ret);
	} else {
		print_sensor_value("Object Temp (°C)", &object_temp);
	}

	/* Read presence detection */
	ret = sensor_channel_get(dev, SENSOR_CHAN_PROX, &presence);
	if (ret < 0) {
		LOG_ERR("Failed to read presence: %d", ret);
	} else {
		LOG_INF("Presence Detected: %s", presence.val1 ? "YES" : "NO");
		/* Control presence LED */
		gpio_pin_set_dt(&presence_led, presence.val1 ? 1 : 0);
	}

	/* Read motion detection */
	ret = sensor_channel_get(dev, STHS34PF80_CHAN_MOTION, &motion);
	if (ret < 0) {
		LOG_ERR("Failed to read motion: %d", ret);
	} else {
		LOG_INF("Motion Detected: %s", motion.val1 ? "YES" : "NO");
		/* Control motion LED */
		gpio_pin_set_dt(&motion_led, motion.val1 ? 1 : 0);
	}

	LOG_INF("---");
}

int main(void)
{
	LOG_INF("STHS34PF80 Simple Polling Sample with LED indicators");
	LOG_INF("==================================================");

	/* Check sensor device */
	if (!device_is_ready(sths34pf80_dev)) {
		LOG_ERR("STHS34PF80 device not ready");
		return -1;
	}

	/* Initialize LEDs */
	if (!gpio_is_ready_dt(&presence_led)) {
		LOG_ERR("Presence LED GPIO device not ready");
		return -1;
	}
	
	if (!gpio_is_ready_dt(&motion_led)) {
		LOG_ERR("Motion LED GPIO device not ready");
		return -1;
	}

	/* Configure LED pins as outputs and turn off initially */
	int ret = gpio_pin_configure_dt(&presence_led, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		LOG_ERR("Failed to configure presence LED: %d", ret);
		return -1;
	}

	ret = gpio_pin_configure_dt(&motion_led, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		LOG_ERR("Failed to configure motion LED: %d", ret);
		return -1;
	}

	uint32_t polling_interval_ms = get_polling_interval_ms();
	float odr_freq = odr_to_frequency(SENSOR_ODR);
	float polling_freq = odr_freq / 2.0f;

	LOG_INF("STHS34PF80 device found and ready");
	LOG_INF("LEDs initialized: LED0=presence, LED1=motion");
	LOG_INF("Using device tree configuration defaults");
	LOG_INF("Sensor ODR: %.2f Hz, Polling rate: %.2f Hz (every %u ms)", 
		(double)odr_freq, (double)polling_freq, polling_interval_ms);
	LOG_INF("Starting sensor readings...");
	LOG_INF("Move your hand in front of the sensor to test detection");

	while (1) {
		read_and_display_sensors(sths34pf80_dev);
		
		/* Sleep for calculated interval based on ODR */
		k_sleep(K_MSEC(polling_interval_ms));
	}

	return 0;
}