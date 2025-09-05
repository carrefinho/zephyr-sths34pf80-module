/*
 * Copyright (c) 2024
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/sensor/sths34pf80.h>
#include <zephyr/logging/log.h>
#include <stdio.h>

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

#define STHS34PF80_NODE DT_NODELABEL(sths34pf80)

#if DT_NODE_EXISTS(STHS34PF80_NODE)
static const struct device *const sths34pf80_dev = DEVICE_DT_GET(STHS34PF80_NODE);
#else
#error "STHS34PF80 device node not found in device tree"
#endif

static void print_sensor_value(const char *name, struct sensor_value *val)
{
	if (val->val2 >= 0) {
		LOG_INF("%s: %d.%06d", name, val->val1, val->val2);
	} else {
		LOG_INF("%s: %d.%06d", name, val->val1, -val->val2);
	}
}

#ifdef CONFIG_STHS34PF80_TRIGGER
static volatile bool trigger_fired = false;

static void sths34pf80_trigger_handler(const struct device *dev,
				       const struct sensor_trigger *trigger)
{
	trigger_fired = true;
	
	switch (trigger->type) {
	case SENSOR_TRIG_DATA_READY:
		LOG_INF("Data ready interrupt");
		break;
	case SENSOR_TRIG_THRESHOLD:
		if (trigger->chan == SENSOR_CHAN_PROX) {
			LOG_INF("Presence detection interrupt");
		} else if (trigger->chan == STHS34PF80_CHAN_MOTION) {
			LOG_INF("Motion detection interrupt");
		}
		break;
	}
}

static int setup_triggers(const struct device *dev)
{
	int ret;
	struct sensor_trigger trig;

	/* Setup data ready trigger */
	trig.type = SENSOR_TRIG_DATA_READY;
	trig.chan = SENSOR_CHAN_ALL;
	ret = sensor_trigger_set(dev, &trig, sths34pf80_trigger_handler);
	if (ret < 0) {
		LOG_ERR("Failed to set data ready trigger");
		return ret;
	}

	/* Setup presence detection trigger */
	trig.type = SENSOR_TRIG_THRESHOLD;
	trig.chan = SENSOR_CHAN_PROX;
	ret = sensor_trigger_set(dev, &trig, sths34pf80_trigger_handler);
	if (ret < 0) {
		LOG_ERR("Failed to set presence trigger");
		return ret;
	}

	/* Setup motion detection trigger */
	trig.type = SENSOR_TRIG_THRESHOLD;
	trig.chan = STHS34PF80_CHAN_MOTION;
	ret = sensor_trigger_set(dev, &trig, sths34pf80_trigger_handler);
	if (ret < 0) {
		LOG_ERR("Failed to set motion trigger");
		return ret;
	}

	LOG_INF("Triggers configured successfully");
	return 0;
}
#endif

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
	}

	/* Read motion detection */
	ret = sensor_channel_get(dev, STHS34PF80_CHAN_MOTION, &motion);
	if (ret < 0) {
		LOG_ERR("Failed to read motion: %d", ret);
	} else {
		LOG_INF("Motion Detected: %s", motion.val1 ? "YES" : "NO");
	}

	LOG_INF("---");
}

static int configure_sensor(const struct device *dev)
{
	struct sensor_value val;
	int ret;

	/* Set output data rate to 4 Hz */
	val.val1 = 4;
	val.val2 = 0;
	ret = sensor_attr_set(dev, SENSOR_CHAN_ALL, SENSOR_ATTR_SAMPLING_FREQUENCY, &val);
	if (ret < 0) {
		LOG_WRN("Failed to set ODR: %d", ret);
	} else {
		LOG_INF("Set ODR to 4 Hz");
	}

	/* Set presence detection threshold */
	val.val1 = 150;
	val.val2 = 0;
	ret = sensor_attr_set(dev, SENSOR_CHAN_PROX, SENSOR_ATTR_UPPER_THRESH, &val);
	if (ret < 0) {
		LOG_WRN("Failed to set presence threshold: %d", ret);
	} else {
		LOG_INF("Set presence threshold to 150");
	}

	/* Set motion detection threshold */
	val.val1 = 150;
	val.val2 = 0;
	ret = sensor_attr_set(dev, STHS34PF80_CHAN_MOTION, SENSOR_ATTR_UPPER_THRESH, &val);
	if (ret < 0) {
		LOG_WRN("Failed to set motion threshold: %d", ret);
	} else {
		LOG_INF("Set motion threshold to 150");
	}

	/* Set presence hysteresis */
	val.val1 = 16;
	val.val2 = 0;
	ret = sensor_attr_set(dev, SENSOR_CHAN_PROX, SENSOR_ATTR_HYSTERESIS, &val);
	if (ret < 0) {
		LOG_WRN("Failed to set presence hysteresis: %d", ret);
	} else {
		LOG_INF("Set presence hysteresis to 16");
	}

	/* Set motion hysteresis */
	val.val1 = 16;
	val.val2 = 0;
	ret = sensor_attr_set(dev, STHS34PF80_CHAN_MOTION, SENSOR_ATTR_HYSTERESIS, &val);
	if (ret < 0) {
		LOG_WRN("Failed to set motion hysteresis: %d", ret);
	} else {
		LOG_INF("Set motion hysteresis to 16");
	}

	return 0;
}

int main(void)
{
	int ret;

	LOG_INF("STHS34PF80 IR Temperature Sensor Sample");
	LOG_INF("=========================================");

	if (!device_is_ready(sths34pf80_dev)) {
		LOG_ERR("STHS34PF80 device not ready");
		return -1;
	}

	LOG_INF("STHS34PF80 device found and ready");

	/* Configure sensor parameters */
	ret = configure_sensor(sths34pf80_dev);
	if (ret < 0) {
		LOG_ERR("Failed to configure sensor");
		return ret;
	}

#ifdef CONFIG_STHS34PF80_TRIGGER
	/* Setup interrupt triggers if available */
	ret = setup_triggers(sths34pf80_dev);
	if (ret < 0) {
		LOG_WRN("Failed to setup triggers, continuing in polling mode");
	}
#endif

	LOG_INF("Starting sensor readings...");
	LOG_INF("Move your hand in front of the sensor to test presence/motion detection");

	while (1) {
#ifdef CONFIG_STHS34PF80_TRIGGER
		if (trigger_fired) {
			trigger_fired = false;
			LOG_INF("=== Interrupt Triggered ===");
		}
#endif

		read_and_display_sensors(sths34pf80_dev);
		
		/* Sleep for 2 seconds between readings */
		k_sleep(K_SECONDS(2));
	}

	return 0;
}