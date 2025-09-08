/*
 * Copyright (c) 2024
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_DRIVERS_SENSOR_STHS34PF80_STHS34PF80_H_
#define ZEPHYR_DRIVERS_SENSOR_STHS34PF80_STHS34PF80_H_

#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include "sths34pf80_reg.h"

/* Custom sensor channels - these need to be defined here for applications */
#include <zephyr/drivers/sensor.h>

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

/* ODR constants for device tree and internal use */
#define STHS34PF80_ODR_POWERDOWN	0xFF  /* Special value for power down */
#define STHS34PF80_ODR_0_25_HZ		0
#define STHS34PF80_ODR_0_5_HZ		1
#define STHS34PF80_ODR_1_HZ		2
#define STHS34PF80_ODR_2_HZ		3
#define STHS34PF80_ODR_4_HZ		4
#define STHS34PF80_ODR_8_HZ		5
#define STHS34PF80_ODR_15_HZ		6
#define STHS34PF80_ODR_30_HZ		7

/* Gain constants */
#define STHS34PF80_GAIN_WIDE		1

/* Internal constants not exposed to device tree */
#define STHS34PF80_DEFAULT_GAIN		STHS34PF80_GAIN_DEFAULT_MODE

struct sths34pf80_config {
	stmdev_ctx_t ctx;
	const struct i2c_dt_spec i2c;
	uint8_t odr;
	uint16_t avg_tobject;
	uint16_t avg_tambient;
	uint8_t gain;
	uint16_t presence_threshold;
	uint8_t presence_hysteresis;
	uint16_t motion_threshold;
	uint8_t motion_hysteresis;
};

/* STMEMSC-like macro for compile-time context initialization */
#define STHS34PF80_CTX_I2C(i2c_spec_ptr) \
	.ctx = { \
		.read_reg = (stmdev_read_ptr)sths34pf80_i2c_read, \
		.write_reg = (stmdev_write_ptr)sths34pf80_i2c_write, \
		.mdelay = (stmdev_mdelay_ptr)sths34pf80_delay_ms, \
		.handle = (void *)i2c_spec_ptr \
	}

struct sths34pf80_data {
	int16_t ambient_temp;
	int16_t object_temp;
	int16_t presence;
	int16_t motion;
	bool presence_detected;
	bool motion_detected;
};

/* Remove custom register access functions - using ST API instead */

#endif /* ZEPHYR_DRIVERS_SENSOR_STHS34PF80_STHS34PF80_H_ */