/*
 * Copyright (c) 2024
 * SPDX-License-Identifier: Apache-2.0
 */

#define DT_DRV_COMPAT st_sths34pf80

#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>

#include "sths34pf80.h"

/* Temperature sensitivity constants from ST datasheet */
#define STHS34PF80_TEMP_SENS_OBJECT   (2000) /* LSB/°C for object temperature */
#define STHS34PF80_TEMP_SENS_AMBIENT  (100)  /* LSB/°C for ambient temperature */

LOG_MODULE_REGISTER(STHS34PF80, CONFIG_SENSOR_LOG_LEVEL);

/* I2C wrapper functions for ST API */
static int32_t sths34pf80_i2c_read(void *handle, uint8_t reg, uint8_t *data, uint16_t len)
{
	const struct device *dev = (const struct device *)handle;
	const struct sths34pf80_config *cfg = dev->config;
	
	return i2c_burst_read_dt(&cfg->i2c, reg, data, len);
}

static int32_t sths34pf80_i2c_write(void *handle, uint8_t reg, const uint8_t *data, uint16_t len)
{
	const struct device *dev = (const struct device *)handle;
	const struct sths34pf80_config *cfg = dev->config;
	
	return i2c_burst_write_dt(&cfg->i2c, reg, data, len);
}

static void sths34pf80_delay_ms(uint32_t ms)
{
	k_msleep(ms);
}

/* Initialize ST API context with I2C functions */
static void sths34pf80_init_ctx(const struct device *dev)
{
	const struct sths34pf80_config *cfg = dev->config;
	stmdev_ctx_t *ctx = (stmdev_ctx_t *)&cfg->ctx;
	
	ctx->write_reg = sths34pf80_i2c_write;
	ctx->read_reg = sths34pf80_i2c_read;
	ctx->mdelay = sths34pf80_delay_ms;
	ctx->handle = (void *)dev;
}




static int sths34pf80_sample_fetch(const struct device *dev, enum sensor_channel chan)
{
	const struct sths34pf80_config *cfg = dev->config;
	stmdev_ctx_t *ctx = (stmdev_ctx_t *)&cfg->ctx;
	struct sths34pf80_data *data = dev->data;
	sths34pf80_tmos_drdy_status_t drdy;
	int ret;

	if (chan != SENSOR_CHAN_ALL) {
		LOG_WRN("Unsupported channel: %d", chan);
		return -ENOTSUP;
	}

	/* Check if data is ready using ST API */
	ret = sths34pf80_tmos_drdy_status_get(ctx, &drdy);
	if (ret != 0) {
		LOG_ERR("Failed to check data ready status: %d", ret);
		return -EIO;
	}

	if (!drdy.drdy) {
		LOG_DBG("Data not ready, skipping fetch");
		return -EBUSY;
	}

	/* Fetch all sensor data using ST API */
	ret = sths34pf80_tambient_raw_get(ctx, &data->ambient_temp);
	if (ret != 0) {
		LOG_ERR("Failed to read ambient temperature: %d", ret);
		return -EIO;
	}

	ret = sths34pf80_tobject_raw_get(ctx, &data->object_temp);
	if (ret != 0) {
		LOG_ERR("Failed to read object temperature: %d", ret);
		return -EIO;
	}

	ret = sths34pf80_tpresence_raw_get(ctx, &data->presence);
	if (ret != 0) {
		LOG_ERR("Failed to read presence: %d", ret);
		return -EIO;
	}

	ret = sths34pf80_tmotion_raw_get(ctx, &data->motion);
	if (ret != 0) {
		LOG_ERR("Failed to read motion: %d", ret);
		return -EIO;
	}

	/* Get status flags using ST API */
	sths34pf80_tmos_func_status_t func_status;
	ret = sths34pf80_tmos_func_status_get(ctx, &func_status);
	if (ret != 0) {
		LOG_ERR("Failed to read function status: %d", ret);
		return -EIO;
	}

	data->presence_detected = func_status.pres_flag;
	data->motion_detected = func_status.mot_flag;
	
	LOG_DBG("Sample fetch: ambient=%d, object=%d, presence=%d, motion=%d", 
		data->ambient_temp, data->object_temp, data->presence, data->motion);
	LOG_DBG("Detection flags: presence=%s, motion=%s", 
		data->presence_detected ? "yes" : "no",
		data->motion_detected ? "yes" : "no");

	return 0;
}

static int sths34pf80_channel_get(const struct device *dev, enum sensor_channel chan,
				  struct sensor_value *val)
{
	struct sths34pf80_data *data = dev->data;

	switch ((int)chan) {
	case SENSOR_CHAN_AMBIENT_TEMP:
		/* Convert using ST datasheet sensitivity: 100 LSB/°C */
		val->val1 = data->ambient_temp / STHS34PF80_TEMP_SENS_AMBIENT;
		val->val2 = ((data->ambient_temp % STHS34PF80_TEMP_SENS_AMBIENT) * 1000000) / STHS34PF80_TEMP_SENS_AMBIENT;
		break;
	case STHS34PF80_CHAN_OBJECT_TEMP:
		/* Convert using ST datasheet sensitivity: 2000 LSB/°C */
		val->val1 = data->object_temp / STHS34PF80_TEMP_SENS_OBJECT;
		val->val2 = ((data->object_temp % STHS34PF80_TEMP_SENS_OBJECT) * 1000000) / STHS34PF80_TEMP_SENS_OBJECT;
		break;
	case SENSOR_CHAN_PROX:
		val->val1 = data->presence_detected ? 1 : 0;
		val->val2 = 0;
		break;
	case STHS34PF80_CHAN_MOTION:
		val->val1 = data->motion_detected ? 1 : 0;
		val->val2 = 0;
		break;
	default:
		return -ENOTSUP;
	}

	return 0;
}

static int sths34pf80_power_down(const struct device *dev, sths34pf80_tmos_odr_t *saved_odr)
{
	const struct sths34pf80_config *cfg = dev->config;
	stmdev_ctx_t *ctx = (stmdev_ctx_t *)&cfg->ctx;
	int ret;

	/* Get current ODR using ST API */
	ret = sths34pf80_tmos_odr_get(ctx, saved_odr);
	if (ret != 0) {
		LOG_ERR("Failed to get current ODR: %d", ret);
		return -EIO;
	}

	/* Power down if not already powered down */
	if (*saved_odr != STHS34PF80_TMOS_ODR_OFF) {
		ret = sths34pf80_tmos_odr_set(ctx, STHS34PF80_TMOS_ODR_OFF);
		if (ret != 0) {
			LOG_ERR("Failed to power down device: %d", ret);
			return -EIO;
		}
		LOG_DBG("Device powered down, saved ODR: %d", *saved_odr);
	}

	return 0;
}

static int sths34pf80_restore_odr(const struct device *dev, sths34pf80_tmos_odr_t saved_odr)
{
	const struct sths34pf80_config *cfg = dev->config;
	stmdev_ctx_t *ctx = (stmdev_ctx_t *)&cfg->ctx;
	int ret;

	if (saved_odr == STHS34PF80_TMOS_ODR_OFF) {
		return 0; /* Already in power-down */
	}

	/* Reset algorithm before changing ODR using ST API */
	ret = sths34pf80_algo_reset(ctx);
	if (ret != 0) {
		LOG_ERR("Failed to reset algorithm: %d", ret);
		return -EIO;
	}

	/* Restore ODR using ST API */
	ret = sths34pf80_tmos_odr_set(ctx, saved_odr);
	if (ret != 0) {
		LOG_ERR("Failed to restore ODR: %d", ret);
		return -EIO;
	}

	LOG_DBG("ODR restored to: %d", saved_odr);
	return 0;
}

static int sths34pf80_config_algo(const struct device *dev)
{
	const struct sths34pf80_config *cfg = dev->config;
	stmdev_ctx_t *ctx = (stmdev_ctx_t *)&cfg->ctx;
	sths34pf80_tmos_odr_t saved_odr;
	int ret;

	LOG_INF("Configuring algorithm with presence_threshold=%d, motion_threshold=%d", 
		cfg->presence_threshold, cfg->motion_threshold);

	/* Power down before configuring embedded functions */
	ret = sths34pf80_power_down(dev, &saved_odr);
	if (ret < 0) {
		LOG_ERR("Failed to power down for algo config: %d", ret);
		return ret;
	}

	/* Configure presence detection using ST API */
	ret = sths34pf80_presence_threshold_set(ctx, cfg->presence_threshold);
	if (ret != 0) {
		LOG_ERR("Failed to set presence threshold: %d", ret);
		goto restore_power;
	}

	ret = sths34pf80_presence_hysteresis_set(ctx, cfg->presence_hysteresis);
	if (ret != 0) {
		LOG_ERR("Failed to set presence hysteresis: %d", ret);
		goto restore_power;
	}

	/* Configure motion detection using ST API */
	ret = sths34pf80_motion_threshold_set(ctx, cfg->motion_threshold);
	if (ret != 0) {
		LOG_ERR("Failed to set motion threshold: %d", ret);
		goto restore_power;
	}

	ret = sths34pf80_motion_hysteresis_set(ctx, cfg->motion_hysteresis);
	if (ret != 0) {
		LOG_ERR("Failed to set motion hysteresis: %d", ret);
		goto restore_power;
	}

	/* Set pulsed interrupt mode using ST API */
	ret = sths34pf80_int_or_pulsed_set(ctx, 1);
	if (ret != 0) {
		LOG_ERR("Failed to set pulsed mode: %d", ret);
		goto restore_power;
	}

	/* Verify configuration by reading back */
	uint16_t readback_val;
	ret = sths34pf80_presence_threshold_get(ctx, &readback_val);
	if (ret == 0) {
		LOG_DBG("Presence threshold readback: %d", readback_val);
	}

	uint8_t readback_hyst;
	ret = sths34pf80_presence_hysteresis_get(ctx, &readback_hyst);
	if (ret == 0) {
		LOG_DBG("Presence hysteresis readback: %d", readback_hyst);
	}

restore_power:
	/* Restore ODR */
	int restore_ret = sths34pf80_restore_odr(dev, saved_odr);
	if (restore_ret < 0) {
		LOG_ERR("Failed to restore ODR: %d", restore_ret);
		return restore_ret;
	}

	if (ret == 0) {
		LOG_INF("Algorithm configuration complete");
	}
	return ret == 0 ? 0 : -EIO;
}

static sths34pf80_avg_tambient_num_t sths34pf80_avg_tambient_to_st(uint16_t avg_val)
{
	switch (avg_val) {
	case 8: return STHS34PF80_AVG_T_8;
	case 4: return STHS34PF80_AVG_T_4;
	case 2: return STHS34PF80_AVG_T_2;
	case 1: return STHS34PF80_AVG_T_1;
	default: return STHS34PF80_AVG_T_8;
	}
}

static sths34pf80_avg_tobject_num_t sths34pf80_avg_tobject_to_st(uint16_t avg_val)
{
	switch (avg_val) {
	case 2: return STHS34PF80_AVG_TMOS_2;
	case 8: return STHS34PF80_AVG_TMOS_8;
	case 32: return STHS34PF80_AVG_TMOS_32;
	case 128: return STHS34PF80_AVG_TMOS_128;
	default: return STHS34PF80_AVG_TMOS_32;
	}
}

static sths34pf80_tmos_odr_t sths34pf80_odr_to_st(uint8_t odr)
{
	switch (odr) {
	case STHS34PF80_ODR_POWERDOWN: return STHS34PF80_TMOS_ODR_OFF;
	case STHS34PF80_ODR_0_25_HZ: return STHS34PF80_TMOS_ODR_AT_0Hz25;
	case STHS34PF80_ODR_0_5_HZ: return STHS34PF80_TMOS_ODR_AT_0Hz50;
	case STHS34PF80_ODR_1_HZ: return STHS34PF80_TMOS_ODR_AT_1Hz;
	case STHS34PF80_ODR_2_HZ: return STHS34PF80_TMOS_ODR_AT_2Hz;
	case STHS34PF80_ODR_4_HZ: return STHS34PF80_TMOS_ODR_AT_4Hz;
	case STHS34PF80_ODR_8_HZ: return STHS34PF80_TMOS_ODR_AT_8Hz;
	case STHS34PF80_ODR_15_HZ: return STHS34PF80_TMOS_ODR_AT_15Hz;
	case STHS34PF80_ODR_30_HZ: return STHS34PF80_TMOS_ODR_AT_30Hz;
	default: return STHS34PF80_TMOS_ODR_AT_1Hz;
	}
}

static int sths34pf80_setup(const struct device *dev)
{
	const struct sths34pf80_config *cfg = dev->config;
	stmdev_ctx_t *ctx = (stmdev_ctx_t *)&cfg->ctx;
	int ret;

	LOG_INF("Starting device setup");

	/* Perform software reset using ST API */
	LOG_INF("Performing software reset");
	ret = sths34pf80_boot_set(ctx, 1);
	if (ret != 0) {
		LOG_ERR("Failed to reset device: %d", ret);
		return -EIO;
	}

	k_msleep(10); /* Wait for reset completion per ST driver */

	/* Configure averaging using ST API */
	sths34pf80_avg_tambient_num_t avg_tamb = sths34pf80_avg_tambient_to_st(cfg->avg_tambient);
	sths34pf80_avg_tobject_num_t avg_tobj = sths34pf80_avg_tobject_to_st(cfg->avg_tobject);
	
	LOG_INF("Setting averaging: tambient=%d, tobject=%d",
		cfg->avg_tambient, cfg->avg_tobject);
		
	ret = sths34pf80_avg_tambient_num_set(ctx, avg_tamb);
	if (ret != 0) {
		LOG_ERR("Failed to set ambient temperature averaging: %d", ret);
		return -EIO;
	}

	ret = sths34pf80_avg_tobject_num_set(ctx, avg_tobj);
	if (ret != 0) {
		LOG_ERR("Failed to set object temperature averaging: %d", ret);
		return -EIO;
	}

	/* Configure gain using ST API */
	sths34pf80_gain_mode_t gain_mode = (cfg->gain == STHS34PF80_GAIN_WIDE) ? 
		STHS34PF80_GAIN_WIDE_MODE : STHS34PF80_GAIN_DEFAULT_MODE;
	LOG_INF("Setting gain mode: 0x%02x", gain_mode);
	ret = sths34pf80_gain_mode_set(ctx, gain_mode);
	if (ret != 0) {
		LOG_ERR("Failed to set gain mode: %d", ret);
		return -EIO;
	}

	/* Enable block data update using ST API */
	ret = sths34pf80_block_data_update_set(ctx, 1);
	if (ret != 0) {
		LOG_ERR("Failed to enable block data update: %d", ret);
		return -EIO;
	}

	/* Configure algorithm parameters */
	ret = sths34pf80_config_algo(dev);
	if (ret < 0) {
		LOG_ERR("Failed to configure algorithm: %d", ret);
		return ret;
	}

	/* Set ODR to enable device using ST API */
	sths34pf80_tmos_odr_t st_odr = sths34pf80_odr_to_st(cfg->odr);
	LOG_INF("Enabling device with ODR=%d", cfg->odr);
	ret = sths34pf80_tmos_odr_set(ctx, st_odr);
	if (ret != 0) {
		LOG_ERR("Failed to set ODR and enable device: %d", ret);
		return -EIO;
	}

	/* Verify configuration by reading back key settings */
	sths34pf80_tmos_odr_t readback_odr;
	ret = sths34pf80_tmos_odr_get(ctx, &readback_odr);
	if (ret == 0) {
		LOG_INF("ODR readback: %d", readback_odr);
	}

	sths34pf80_avg_tambient_num_t readback_avg_tamb;
	ret = sths34pf80_avg_tambient_num_get(ctx, &readback_avg_tamb);
	if (ret == 0) {
		LOG_INF("Tambient averaging readback: %d", readback_avg_tamb);
	}

	LOG_INF("Device setup complete");
	return 0;
}

static int sths34pf80_init(const struct device *dev)
{
	const struct sths34pf80_config *cfg = dev->config;
	stmdev_ctx_t *ctx = (stmdev_ctx_t *)&cfg->ctx;
	uint8_t who_am_i;
	int ret;

	LOG_INF("=== STHS34PF80 Initialization Starting ===");
	
	/* Initialize ST API context with I2C functions */
	sths34pf80_init_ctx(dev);
	
	LOG_INF("I2C bus: %s, address: 0x%02x", cfg->i2c.bus->name, cfg->i2c.addr);
	LOG_INF("Config: odr=%d, avg_tobject=%d, avg_tambient=%d", 
		cfg->odr, cfg->avg_tobject, cfg->avg_tambient);
	LOG_INF("Config: presence_threshold=%d, motion_threshold=%d",
		cfg->presence_threshold, cfg->motion_threshold);

	if (!i2c_is_ready_dt(&cfg->i2c)) {
		LOG_ERR("I2C device not ready");
		return -ENODEV;
	}

	LOG_INF("I2C device ready, waiting 10ms for sensor startup");
	k_msleep(10);

	/* Check device ID using ST API */
	LOG_INF("Reading WHO_AM_I register");
	ret = sths34pf80_device_id_get(ctx, &who_am_i);
	if (ret != 0) {
		LOG_ERR("Failed to read WHO_AM_I: %d", ret);
		return -EIO;
	}

	if (who_am_i != STHS34PF80_ID) {
		LOG_ERR("Invalid WHO_AM_I: expected 0x%02x, got 0x%02x", 
			STHS34PF80_ID, who_am_i);
		return -ENODEV;
	}

	LOG_INF("✓ STHS34PF80 WHO_AM_I verified: 0x%02x", who_am_i);

	/* Read some initial states using ST API */
	sths34pf80_tmos_odr_t initial_odr;
	ret = sths34pf80_tmos_odr_get(ctx, &initial_odr);
	if (ret == 0) {
		LOG_INF("Initial ODR: %d", initial_odr);
	}
	
	sths34pf80_tmos_drdy_status_t initial_drdy;
	ret = sths34pf80_tmos_drdy_status_get(ctx, &initial_drdy);
	if (ret == 0) {
		LOG_INF("Initial DRDY status: %d", initial_drdy.drdy);
	}

	sths34pf80_tmos_func_status_t initial_func_status;
	ret = sths34pf80_tmos_func_status_get(ctx, &initial_func_status);
	if (ret == 0) {
		LOG_INF("Initial FUNC_STATUS: pres=%d, mot=%d, tamb_shock=%d", 
			initial_func_status.pres_flag,
			initial_func_status.mot_flag,
			initial_func_status.tamb_shock_flag);
	}

	LOG_INF("Starting device setup");
	ret = sths34pf80_setup(dev);
	if (ret < 0) {
		LOG_ERR("Failed to setup device: %d", ret);
		return ret;
	}

	/* Post-setup diagnostic checks */
	LOG_INF("=== Post-Setup Diagnostic ===");
	sths34pf80_tmos_drdy_status_t final_drdy;
	ret = sths34pf80_tmos_drdy_status_get(ctx, &final_drdy);
	if (ret == 0) {
		LOG_INF("Final DRDY status: %d", final_drdy.drdy);
	}

	sths34pf80_tmos_func_status_t final_func_status;
	ret = sths34pf80_tmos_func_status_get(ctx, &final_func_status);
	if (ret == 0) {
		LOG_INF("Final FUNC_STATUS: pres=%d, mot=%d, tamb_shock=%d", 
			final_func_status.pres_flag,
			final_func_status.mot_flag,
			final_func_status.tamb_shock_flag);
	}

	LOG_INF("=== STHS34PF80 Initialization Complete ===");
	return 0;
}

static DEVICE_API(sensor, sths34pf80_driver_api) = {
	.sample_fetch = &sths34pf80_sample_fetch,
	.channel_get = &sths34pf80_channel_get,
};

#define STHS34PF80_CONFIG_COMMON(inst)					\
	.i2c = I2C_DT_SPEC_INST_GET(inst),				\
	.odr = DT_INST_PROP_OR(inst, odr, STHS34PF80_DEFAULT_ODR),	\
	.avg_tobject = DT_INST_PROP_OR(inst, avg_tobject, 		\
				       STHS34PF80_DEFAULT_AVG_TMOS),	\
	.avg_tambient = DT_INST_PROP_OR(inst, avg_tambient,		\
					STHS34PF80_DEFAULT_AVG_T),	\
	.gain = STHS34PF80_DEFAULT_GAIN,				\
	.presence_threshold = DT_INST_PROP_OR(inst, presence_threshold,	\
					      STHS34PF80_DEFAULT_PRESENCE_THS), \
	.presence_hysteresis = DT_INST_PROP_OR(inst, presence_hysteresis, \
					       STHS34PF80_DEFAULT_PRESENCE_HYST), \
	.motion_threshold = DT_INST_PROP_OR(inst, motion_threshold, 	\
					    STHS34PF80_DEFAULT_MOTION_THS), \
	.motion_hysteresis = DT_INST_PROP_OR(inst, motion_hysteresis, 	\
					     STHS34PF80_DEFAULT_MOTION_HYST)

#define STHS34PF80_DEFINE(inst)						\
	static struct sths34pf80_data sths34pf80_data_##inst;		\
									\
	static const struct sths34pf80_config sths34pf80_config_##inst = { \
		STHS34PF80_CONFIG_COMMON(inst)				\
	};								\
									\
	SENSOR_DEVICE_DT_INST_DEFINE(inst, sths34pf80_init, NULL,	\
				      &sths34pf80_data_##inst,		\
				      &sths34pf80_config_##inst,	\
				      POST_KERNEL,			\
				      CONFIG_SENSOR_INIT_PRIORITY,	\
				      &sths34pf80_driver_api);

DT_INST_FOREACH_STATUS_OKAY(STHS34PF80_DEFINE)