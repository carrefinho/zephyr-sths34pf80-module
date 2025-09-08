/*
 * Copyright (c) 2024
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Custom channels for STHS34PF80 IR temperature sensor
 *
 * These channels provide additional sensor data not covered by the standard
 * Zephyr sensor channels. Applications must include this header to access
 * these custom channels.
 *
 * Example usage:
 * @code{c}
 * #include <zephyr/drivers/sensor/sths34pf80.h>
 *
 * if (sensor_channel_get(dev, STHS34PF80_CHAN_OBJECT_TEMP, &temp_val)) {
 *     printk("Object temperature: %d.%06d°C\n", temp_val.val1, temp_val.val2);
 * }
 *
 * if (sensor_channel_get(dev, STHS34PF80_CHAN_MOTION, &motion_val)) {
 *     printk("Motion detected: %s\n", motion_val.val1 ? "yes" : "no");
 * }
 *
 * if (sensor_channel_get(dev, STHS34PF80_CHAN_PRESENCE_RAW, &raw_val)) {
 *     printk("Raw presence value: %d\n", raw_val.val1);
 * }
 *
 * if (sensor_channel_get(dev, STHS34PF80_CHAN_MOTION_RAW, &raw_val)) {
 *     printk("Raw motion value: %d\n", raw_val.val1);
 * }
 * @endcode
 */

#ifndef ZEPHYR_INCLUDE_DRIVERS_SENSOR_STHS34PF80_H_
#define ZEPHYR_INCLUDE_DRIVERS_SENSOR_STHS34PF80_H_

#include <zephyr/drivers/sensor.h>

/**
 * @brief STHS34PF80 specific sensor channels
 */
enum sths34pf80_channel {
	/** Object temperature (IR-based), in degrees Celsius */
	STHS34PF80_CHAN_OBJECT_TEMP = SENSOR_CHAN_PRIV_START,
	/** Motion detection flag. Value of 1 indicates motion detected, 0 = no motion */
	STHS34PF80_CHAN_MOTION,
	/** Raw presence algorithm output (int16_t value before threshold comparison) */
	STHS34PF80_CHAN_PRESENCE_RAW,
	/** Raw motion algorithm output (int16_t value before threshold comparison) */
	STHS34PF80_CHAN_MOTION_RAW,
};

#endif /* ZEPHYR_INCLUDE_DRIVERS_SENSOR_STHS34PF80_H_ */