/*
 * Copyright (c) 2024
 * SPDX-License-Identifier: Apache-2.0
 *
 * Datasheet:
 * https://www.st.com/resource/en/datasheet/sths34pf80.pdf
 */

#define DT_DRV_COMPAT st_sths34pf80

#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device.h>

#include "sths34pf80.h"

LOG_MODULE_REGISTER(STHS34PF80, CONFIG_SENSOR_LOG_LEVEL);

/* Helper macros for temperature conversion */
#define STHS34PF80_AMBIENT_TEMP_SENSITIVITY_LSB_PER_C   100
#define STHS34PF80_OBJECT_TEMP_SENSITIVITY_LSB_PER_C    2000
// #define STHS34PF80_TEMP_OFFSET_C                        25

int sths34pf80_reg_read(const struct device *dev, uint8_t reg, uint8_t *val)
{
	const struct sths34pf80_config *config = dev->config;

	return i2c_reg_read_byte_dt(&config->i2c, reg, val);
}

int sths34pf80_reg_write(const struct device *dev, uint8_t reg, uint8_t val)
{
	const struct sths34pf80_config *config = dev->config;

	return i2c_reg_write_byte_dt(&config->i2c, reg, val);
}

int sths34pf80_reg_read_multiple(const struct device *dev, uint8_t reg,
					uint8_t *buf, uint8_t len)
{
	const struct sths34pf80_config *config = dev->config;

	return i2c_burst_read_dt(&config->i2c, reg, buf, len);
}

int sths34pf80_reg_write_multiple(const struct device *dev, uint8_t reg,
					 uint8_t *buf, uint8_t len)
{
	const struct sths34pf80_config *config = dev->config;

	return i2c_burst_write_dt(&config->i2c, reg, buf, len);
}

int sths34pf80_func_read(const struct device *dev, uint8_t addr, uint8_t *val)
{
	int ret;

	/* Access embedded functions page */
	ret = sths34pf80_reg_write(dev, STHS34PF80_FUNC_PAGE_RW, 0x40);
	if (ret < 0) {
		return ret;
	}

	ret = sths34pf80_reg_write(dev, STHS34PF80_FUNC_CFG_ADDR, addr);
	if (ret < 0) {
		return ret;
	}

	ret = sths34pf80_reg_read(dev, STHS34PF80_FUNC_CFG_DATA, val);
	if (ret < 0) {
		return ret;
	}

	/* Exit embedded functions page */
	ret = sths34pf80_reg_write(dev, STHS34PF80_FUNC_PAGE_RW, 0x00);

	return ret;
}

int sths34pf80_func_write(const struct device *dev, uint8_t addr, uint8_t val)
{
	int ret;

	/* Access embedded functions page */
	ret = sths34pf80_reg_write(dev, STHS34PF80_FUNC_PAGE_RW, 0x40);
	if (ret < 0) {
		return ret;
	}

	ret = sths34pf80_reg_write(dev, STHS34PF80_FUNC_CFG_ADDR, addr);
	if (ret < 0) {
		return ret;
	}

	ret = sths34pf80_reg_write(dev, STHS34PF80_FUNC_CFG_DATA, val);
	if (ret < 0) {
		return ret;
	}

	/* Exit embedded functions page */
	ret = sths34pf80_reg_write(dev, STHS34PF80_FUNC_PAGE_RW, 0x00);

	return ret;
}

static int sths34pf80_odr_to_reg(uint8_t odr)
{
	switch (odr) {
	case 0:
		return STHS34PF80_ODR_0_25_HZ;
	case 1:
		return STHS34PF80_ODR_0_5_HZ;
	case 2:
		return STHS34PF80_ODR_1_HZ;
	case 3:
		return STHS34PF80_ODR_2_HZ;
	case 4:
		return STHS34PF80_ODR_4_HZ;
	case 5:
		return STHS34PF80_ODR_8_HZ;
	case 6:
		return STHS34PF80_ODR_15_HZ;
	case 7:
		return STHS34PF80_ODR_30_HZ;
	default:
		return -EINVAL;
	}
}

static int sths34pf80_avg_to_reg(uint16_t avg)
{
	switch (avg) {
	case 8:
		return STHS34PF80_AVG_8;
	case 32:
		return STHS34PF80_AVG_32;
	case 128:
		return STHS34PF80_AVG_128;
	case 512:
		return STHS34PF80_AVG_512;
	default:
		return -EINVAL;
	}
}

static int sths34pf80_lpf_to_reg(uint16_t lpf)
{
	switch (lpf) {
	case 9:
		return STHS34PF80_LPF_ODR_DIV_9;
	case 20:
		return STHS34PF80_LPF_ODR_DIV_20;
	case 50:
		return STHS34PF80_LPF_ODR_DIV_50;
	case 100:
		return STHS34PF80_LPF_ODR_DIV_100;
	case 200:
		return STHS34PF80_LPF_ODR_DIV_200;
	case 400:
		return STHS34PF80_LPF_ODR_DIV_400;
	case 800:
		return STHS34PF80_LPF_ODR_DIV_800;
	default:
		return -EINVAL;
	}
}

static void sths34pf80_ambient_temp_convert(struct sensor_value *val, int16_t raw_temp)
{
	/* Ambient temperature in Celsius: raw_value / 100 */
	int32_t temp_int = raw_temp / STHS34PF80_AMBIENT_TEMP_SENSITIVITY_LSB_PER_C;
	int32_t remainder = raw_temp % STHS34PF80_AMBIENT_TEMP_SENSITIVITY_LSB_PER_C;

	val->val1 = temp_int;
	val->val2 = (remainder * 1000000) / STHS34PF80_AMBIENT_TEMP_SENSITIVITY_LSB_PER_C;

	LOG_DBG("Ambient temp convert: raw=%d, temp_part=%d, remainder=%d, final=%d.%06d°C",
		raw_temp, temp_int, remainder, val->val1, val->val2);
}

static void sths34pf80_object_temp_convert(struct sensor_value *val, int16_t raw_temp)
{
	/* Object temperature in Celsius: raw_value / 2000 */
	int32_t temp_int = raw_temp / STHS34PF80_OBJECT_TEMP_SENSITIVITY_LSB_PER_C;
	int32_t remainder = raw_temp % STHS34PF80_OBJECT_TEMP_SENSITIVITY_LSB_PER_C;

	val->val1 = temp_int;
	val->val2 = (remainder * 1000000) / STHS34PF80_OBJECT_TEMP_SENSITIVITY_LSB_PER_C;

	LOG_DBG("Object temp convert: raw=%d, temp_part=%d, remainder=%d, final=%d.%06d°C",
		raw_temp, temp_int, remainder, val->val1, val->val2);
}

static int sths34pf80_sample_fetch(const struct device *dev, enum sensor_channel chan)
{
	struct sths34pf80_data *data = dev->data;
	uint8_t buf[2];
	int ret;

	__ASSERT_NO_MSG(chan == SENSOR_CHAN_ALL ||
			 chan == SENSOR_CHAN_AMBIENT_TEMP ||
			 chan == STHS34PF80_CHAN_OBJECT_TEMP ||
			 chan == SENSOR_CHAN_PROX ||
			 chan == STHS34PF80_CHAN_MOTION);

	/* Check data ready status */
	uint8_t status;
	ret = sths34pf80_reg_read(dev, STHS34PF80_STATUS, &status);
	if (ret < 0) {
		LOG_ERR("Failed to read status register");
		return ret;
	}

	LOG_DBG("Status register: 0x%02x, DRDY: %s", status,
		(status & STHS34PF80_STATUS_DRDY) ? "ready" : "not ready");

	if (!(status & STHS34PF80_STATUS_DRDY)) {
		LOG_DBG("Data not ready");
		return -EBUSY;
	}

	if (chan == SENSOR_CHAN_ALL || chan == SENSOR_CHAN_AMBIENT_TEMP) {
		/* Read ambient temperature */
		ret = sths34pf80_reg_read_multiple(dev, STHS34PF80_TAMBIENT_L, buf, 2);
		if (ret < 0) {
			LOG_ERR("Failed to read ambient temperature");
			return ret;
		}
		uint16_t raw_unsigned = sys_le16_to_cpu(*(uint16_t *)buf);
		data->ambient_temp = (int16_t)raw_unsigned;
		LOG_DBG("Ambient temp: raw_bytes=[0x%02x,0x%02x], unsigned=0x%04x (%u), signed=%d",
			buf[0], buf[1], raw_unsigned, raw_unsigned, data->ambient_temp);
	}

	if (chan == SENSOR_CHAN_ALL || (enum sths34pf80_channel)chan == STHS34PF80_CHAN_OBJECT_TEMP) {
		/* Read object temperature */
		ret = sths34pf80_reg_read_multiple(dev, STHS34PF80_TOBJECT_L, buf, 2);
		if (ret < 0) {
			LOG_ERR("Failed to read object temperature");
			return ret;
		}
		uint16_t raw_unsigned = sys_le16_to_cpu(*(uint16_t *)buf);
		data->object_temp = (int16_t)raw_unsigned;
		LOG_DBG("Object temp: raw_bytes=[0x%02x,0x%02x], unsigned=0x%04x (%u), signed=%d",
			buf[0], buf[1], raw_unsigned, raw_unsigned, data->object_temp);
	}

	if (chan == SENSOR_CHAN_ALL || chan == SENSOR_CHAN_PROX) {
		/* Read presence value */
		ret = sths34pf80_reg_read_multiple(dev, STHS34PF80_TPRESENCE_L, buf, 2);
		if (ret < 0) {
			LOG_ERR("Failed to read presence value");
			return ret;
		}
		data->presence_value = (int16_t)sys_le16_to_cpu(*(uint16_t *)buf);
	}

	if (chan == SENSOR_CHAN_ALL || (enum sths34pf80_channel)chan == STHS34PF80_CHAN_MOTION) {
		/* Read motion value */
		ret = sths34pf80_reg_read_multiple(dev, STHS34PF80_TMOTION_L, buf, 2);
		if (ret < 0) {
			LOG_ERR("Failed to read motion value");
			return ret;
		}
		data->motion_value = (int16_t)sys_le16_to_cpu(*(uint16_t *)buf);
	}

	/* Read function status for detection flags */
	ret = sths34pf80_reg_read(dev, STHS34PF80_FUNC_STATUS, &data->func_status);
	if (ret < 0) {
		LOG_ERR("Failed to read function status");
		return ret;
	}

	return 0;
}

static int sths34pf80_channel_get(const struct device *dev,
				  enum sensor_channel chan,
				  struct sensor_value *val)
{
	struct sths34pf80_data *data = dev->data;

	LOG_DBG("Channel get: requested chan=%d", (uint32_t)chan);

	switch ((uint32_t)chan) {
	case SENSOR_CHAN_AMBIENT_TEMP:
		sths34pf80_ambient_temp_convert(val, data->ambient_temp);
		LOG_INF("Ambient temperature: %d.%06d°C", val->val1, val->val2);
		break;
	case STHS34PF80_CHAN_OBJECT_TEMP:
		sths34pf80_object_temp_convert(val, data->object_temp);
		LOG_INF("Object temperature: %d.%06d°C", val->val1, val->val2);
		break;
	case SENSOR_CHAN_PROX:
		/* Return detection flag (1 = presence detected, 0 = no presence) */
		val->val1 = !!(data->func_status & STHS34PF80_FUNC_STATUS_TPRESENCE_FLAG);
		val->val2 = 0;
		LOG_DBG("Presence: %s (func_status=0x%02x)", val->val1 ? "detected" : "not detected",
			data->func_status);
		break;
	case STHS34PF80_CHAN_MOTION:
		/* Return detection flag (1 = motion detected, 0 = no motion) */
		val->val1 = !!(data->func_status & STHS34PF80_FUNC_STATUS_TMOTION_FLAG);
		val->val2 = 0;
		LOG_DBG("Motion: %s (func_status=0x%02x)", val->val1 ? "detected" : "not detected",
			data->func_status);
		break;
	default:
		LOG_ERR("Unsupported channel: %d", (uint32_t)chan);
		return -ENOTSUP;
	}

	return 0;
}

static int sths34pf80_attr_set(const struct device *dev,
			       enum sensor_channel chan,
			       enum sensor_attribute attr,
			       const struct sensor_value *val)
{
	uint8_t reg_val;
	int ret;

	switch (attr) {
	case SENSOR_ATTR_SAMPLING_FREQUENCY:
		if (chan != SENSOR_CHAN_ALL) {
			return -ENOTSUP;
		}

		ret = sths34pf80_odr_to_reg(val->val1);
		if (ret < 0) {
			return ret;
		}

		ret = sths34pf80_reg_read(dev, STHS34PF80_CTRL1, &reg_val);
		if (ret < 0) {
			return ret;
		}

		reg_val = (reg_val & ~STHS34PF80_CTRL1_ODR_MASK) | ret;
		return sths34pf80_reg_write(dev, STHS34PF80_CTRL1, reg_val);

	case SENSOR_ATTR_UPPER_THRESH:
		if (chan == SENSOR_CHAN_PROX) {
			/* Set presence threshold */
			uint16_t threshold = (uint16_t)val->val1;
			ret = sths34pf80_func_write(dev, STHS34PF80_PRESENCE_THS_L,
						   threshold & 0xFF);
			if (ret < 0) {
				return ret;
			}
			return sths34pf80_func_write(dev, STHS34PF80_PRESENCE_THS_H,
						    (threshold >> 8) & 0xFF);
		} else if ((enum sths34pf80_channel)chan == STHS34PF80_CHAN_MOTION) {
			/* Set motion threshold */
			uint16_t threshold = (uint16_t)val->val1;
			ret = sths34pf80_func_write(dev, STHS34PF80_MOTION_THS_L,
						   threshold & 0xFF);
			if (ret < 0) {
				return ret;
			}
			return sths34pf80_func_write(dev, STHS34PF80_MOTION_THS_H,
						    (threshold >> 8) & 0xFF);
		}
		return -ENOTSUP;

	case SENSOR_ATTR_HYSTERESIS:
		if (chan == SENSOR_CHAN_PROX) {
			/* Set presence hysteresis */
			return sths34pf80_func_write(dev, STHS34PF80_HYST_PRESENCE,
						    (uint8_t)val->val1);
		} else if ((enum sths34pf80_channel)chan == STHS34PF80_CHAN_MOTION) {
			/* Set motion hysteresis */
			return sths34pf80_func_write(dev, STHS34PF80_HYST_MOTION,
						    (uint8_t)val->val1);
		}
		return -ENOTSUP;

	default:
		return -ENOTSUP;
	}
}

#ifdef CONFIG_PM_DEVICE
static int sths34pf80_reset_algo(const struct device *dev)
{
	int ret;

	/* Reset algorithms following AN5867 Section 7.4 procedure:
	 * 1. Set ALGO_RESET bit to 1
	 * 2. Set ALGO_RESET bit to 0
	 */
	ret = sths34pf80_func_write(dev, STHS34PF80_ALGO_CONFIG,
				   STHS34PF80_ALGO_CONFIG_ALGO_RESET);
	if (ret < 0) {
		LOG_ERR("Failed to set ALGO_RESET bit");
		return ret;
	}

	ret = sths34pf80_func_write(dev, STHS34PF80_ALGO_CONFIG, 0x00);
	if (ret < 0) {
		LOG_ERR("Failed to clear ALGO_RESET bit");
		return ret;
	}

	LOG_DBG("Algorithm reset completed");
	return 0;
}

static int sths34pf80_pm_action(const struct device *dev, enum pm_device_action action)
{
	const struct sths34pf80_config *config = dev->config;
	uint8_t ctrl1_reg;
	int ret;

	switch (action) {
	case PM_DEVICE_ACTION_SUSPEND:
		/* Enter power-down mode following AN5867 Section 3.1:
		 * 1. Read current CTRL1 register
		 * 2. Set ODR[3:0] = 0000 to enter power-down mode (1.5µA)
		 * 3. Keep other bits unchanged (BDU, AVG_T)
		 */
		LOG_DBG("Entering power-down mode");

		ret = sths34pf80_reg_read(dev, STHS34PF80_CTRL1, &ctrl1_reg);
		if (ret < 0) {
			LOG_ERR("Failed to read CTRL1 register for suspend");
			return ret;
		}

		/* Clear ODR bits to enter power-down mode */
		ctrl1_reg &= ~STHS34PF80_CTRL1_ODR_MASK;

		ret = sths34pf80_reg_write(dev, STHS34PF80_CTRL1, ctrl1_reg);
		if (ret < 0) {
			LOG_ERR("Failed to enter power-down mode");
			return ret;
		}

		LOG_INF("STHS34PF80 entered power-down mode (1.5µA)");
		break;

	case PM_DEVICE_ACTION_RESUME:
		/* Exit power-down mode following AN5867 Section 3.3:
		 * 1. Restore ODR from device tree configuration
		 * 2. Reset embedded algorithms (AN5867 Section 7.4)
		 * 3. Wait for stabilization
		 */
		LOG_DBG("Resuming from power-down mode");

		ret = sths34pf80_reg_read(dev, STHS34PF80_CTRL1, &ctrl1_reg);
		if (ret < 0) {
			LOG_ERR("Failed to read CTRL1 register for resume");
			return ret;
		}

		/* Restore ODR from device tree config */
		int odr_reg = sths34pf80_odr_to_reg(config->odr);
		if (odr_reg < 0) {
			LOG_ERR("Invalid ODR value during resume: %d", config->odr);
			return odr_reg;
		}

		ctrl1_reg = (ctrl1_reg & ~STHS34PF80_CTRL1_ODR_MASK) | odr_reg;

		ret = sths34pf80_reg_write(dev, STHS34PF80_CTRL1, ctrl1_reg);
		if (ret < 0) {
			LOG_ERR("Failed to restore ODR during resume");
			return ret;
		}

		/* Reset embedded algorithms as per AN5867 Section 7.4 */
		ret = sths34pf80_reset_algo(dev);
		if (ret < 0) {
			LOG_ERR("Failed to reset algorithms during resume");
			return ret;
		}

		/* Allow sensor to stabilize */
		k_msleep(5);

		LOG_INF("STHS34PF80 resumed from power-down mode");
		break;

	default:
		return -ENOTSUP;
	}

	return 0;
}
#endif /* CONFIG_PM_DEVICE */

static int sths34pf80_init(const struct device *dev)
{
	const struct sths34pf80_config *config = dev->config;
	uint8_t who_am_i, reg_val;
	int ret, odr_reg, avg_tobj_reg, avg_tamb_reg, lpf_reg;

	LOG_INF("Initializing STHS34PF80 sensor");

	if (!device_is_ready(config->i2c.bus)) {
		LOG_ERR("I2C bus device not ready");
		return -ENODEV;
	}

	/* Read WHO_AM_I register */
	ret = sths34pf80_reg_read(dev, STHS34PF80_WHO_AM_I, &who_am_i);
	if (ret < 0) {
		LOG_ERR("Failed to read WHO_AM_I register");
		return ret;
	}

	if (who_am_i != STHS34PF80_WHO_AM_I_VAL) {
		LOG_ERR("Invalid WHO_AM_I value: 0x%02x", who_am_i);
		return -EINVAL;
	}

	LOG_INF("Found STHS34PF80 sensor (WHO_AM_I: 0x%02x)", who_am_i);

	/* Log configuration */
	LOG_INF("Configuration: ODR=%d, TOBJECT_AVG=%d, TAMBIENT_AVG=%d, LPF=%d",
		config->odr, config->avg_tobject, config->avg_tambient, config->lpf_bandwidth);
	LOG_INF("Thresholds: PRES=%d, MOT=%d, TAMB_SHOCK=%d",
		config->presence_threshold, config->motion_threshold, config->tambient_shock_threshold);

	/* Software reset - write to CTRL2 register */
	ret = sths34pf80_reg_write(dev, STHS34PF80_CTRL2, 0x80);
	if (ret < 0) {
		LOG_ERR("Failed to perform software reset");
		return ret;
	}

	/* Wait for reset to complete */
	k_msleep(10);

	/* Convert configuration parameters to register values */
	odr_reg = sths34pf80_odr_to_reg(config->odr);
	if (odr_reg < 0) {
		LOG_ERR("Invalid ODR value: %d", config->odr);
		return odr_reg;
	}

	avg_tobj_reg = sths34pf80_avg_to_reg(config->avg_tobject);
	if (avg_tobj_reg < 0) {
		LOG_ERR("Invalid TOBJECT averaging value: %d", config->avg_tobject);
		return avg_tobj_reg;
	}

	avg_tamb_reg = sths34pf80_avg_to_reg(config->avg_tambient);
	if (avg_tamb_reg < 0) {
		LOG_ERR("Invalid TAMBIENT averaging value: %d", config->avg_tambient);
		return avg_tamb_reg;
	}

	lpf_reg = sths34pf80_lpf_to_reg(config->lpf_bandwidth);
	if (lpf_reg < 0) {
		LOG_ERR("Invalid LPF bandwidth value: %d", config->lpf_bandwidth);
		return lpf_reg;
	}

	/* Configure CTRL1 register: ODR + BDU + TAMBIENT averaging */
	reg_val = odr_reg | STHS34PF80_CTRL1_BDU |
		  (avg_tamb_reg << STHS34PF80_CTRL1_AVG_T_SHIFT);
	ret = sths34pf80_reg_write(dev, STHS34PF80_CTRL1, reg_val);
	if (ret < 0) {
		LOG_ERR("Failed to configure CTRL1 register");
		return ret;
	}
	LOG_DBG("CTRL1 configured: 0x%02x (ODR=%d, BDU=1, TAMBIENT_AVG=%d)",
		reg_val, odr_reg, avg_tamb_reg);

	/* Configure CTRL2 register: TOBJECT averaging */
	reg_val = (avg_tobj_reg << STHS34PF80_CTRL2_AVG_T_SHIFT);
	ret = sths34pf80_reg_write(dev, STHS34PF80_CTRL2, reg_val);
	if (ret < 0) {
		LOG_ERR("Failed to configure CTRL2 register");
		return ret;
	}
	LOG_DBG("CTRL2 configured: 0x%02x (TOBJECT_AVG=%d)", reg_val, avg_tobj_reg);

	/* Configure low-pass filters */
	ret = sths34pf80_reg_write(dev, STHS34PF80_LPF1, lpf_reg);
	if (ret < 0) {
		LOG_ERR("Failed to configure LPF1 register");
		return ret;
	}

	ret = sths34pf80_reg_write(dev, STHS34PF80_LPF2, lpf_reg);
	if (ret < 0) {
		LOG_ERR("Failed to configure LPF2 register");
		return ret;
	}

	/* Configure thresholds and hysteresis */
	ret = sths34pf80_func_write(dev, STHS34PF80_PRESENCE_THS_L,
				   config->presence_threshold & 0xFF);
	if (ret < 0) {
		LOG_ERR("Failed to set presence threshold LSB");
		return ret;
	}

	ret = sths34pf80_func_write(dev, STHS34PF80_PRESENCE_THS_H,
				   (config->presence_threshold >> 8) & 0xFF);
	if (ret < 0) {
		LOG_ERR("Failed to set presence threshold MSB");
		return ret;
	}

	ret = sths34pf80_func_write(dev, STHS34PF80_MOTION_THS_L,
				   config->motion_threshold & 0xFF);
	if (ret < 0) {
		LOG_ERR("Failed to set motion threshold LSB");
		return ret;
	}

	ret = sths34pf80_func_write(dev, STHS34PF80_MOTION_THS_H,
				   (config->motion_threshold >> 8) & 0xFF);
	if (ret < 0) {
		LOG_ERR("Failed to set motion threshold MSB");
		return ret;
	}

	ret = sths34pf80_func_write(dev, STHS34PF80_HYST_PRESENCE,
				   config->presence_hysteresis);
	if (ret < 0) {
		LOG_ERR("Failed to set presence hysteresis");
		return ret;
	}

	ret = sths34pf80_func_write(dev, STHS34PF80_HYST_MOTION,
				   config->motion_hysteresis);
	if (ret < 0) {
		LOG_ERR("Failed to set motion hysteresis");
		return ret;
	}

	ret = sths34pf80_func_write(dev, STHS34PF80_TAMB_SHOCK_THS_L,
				   config->tambient_shock_threshold & 0xFF);
	if (ret < 0) {
		LOG_ERR("Failed to set ambient shock threshold LSB");
		return ret;
	}

	ret = sths34pf80_func_write(dev, STHS34PF80_TAMB_SHOCK_THS_H,
				   (config->tambient_shock_threshold >> 8) & 0xFF);
	if (ret < 0) {
		LOG_ERR("Failed to set ambient shock threshold MSB");
		return ret;
	}

#ifdef CONFIG_STHS34PF80_TRIGGER
	ret = sths34pf80_trigger_init(dev);
	if (ret < 0) {
		LOG_ERR("Failed to initialize triggers");
		return ret;
	}
#endif

	LOG_INF("STHS34PF80 sensor initialized successfully");
	return 0;
}

static DEVICE_API(sensor, sths34pf80_driver_api) = {
	.sample_fetch = sths34pf80_sample_fetch,
	.channel_get = sths34pf80_channel_get,
	.attr_set = sths34pf80_attr_set,
#ifdef CONFIG_STHS34PF80_TRIGGER
	.trigger_set = sths34pf80_trigger_set,
#endif
};

/* Macro to get DT property with fallback */
#define STHS34PF80_DT_GET_PROP(node_id, prop, default_val) \
	COND_CODE_1(DT_NODE_HAS_PROP(node_id, prop), \
		    (DT_PROP(node_id, prop)), (default_val))

#define STHS34PF80_INIT(inst)							\
	static struct sths34pf80_data sths34pf80_data_##inst;			\
										\
	static const struct sths34pf80_config sths34pf80_config_##inst = {	\
		.i2c = I2C_DT_SPEC_INST_GET(inst),				\
		IF_ENABLED(CONFIG_STHS34PF80_TRIGGER,				\
			(.int_gpio = GPIO_DT_SPEC_INST_GET_OR(inst, int_gpios, {0}),)) \
		.odr = STHS34PF80_DT_GET_PROP(DT_DRV_INST(inst), odr, 6),	\
		.avg_tobject = STHS34PF80_DT_GET_PROP(DT_DRV_INST(inst), avg_tobject, 8), \
		.avg_tambient = STHS34PF80_DT_GET_PROP(DT_DRV_INST(inst), avg_tambient, 8), \
		.lpf_bandwidth = STHS34PF80_DT_GET_PROP(DT_DRV_INST(inst), lpf_bandwidth, 9), \
		.presence_threshold = STHS34PF80_DT_GET_PROP(DT_DRV_INST(inst), presence_threshold, 200), \
		.motion_threshold = STHS34PF80_DT_GET_PROP(DT_DRV_INST(inst), motion_threshold, 200), \
		.presence_hysteresis = STHS34PF80_DT_GET_PROP(DT_DRV_INST(inst), presence_hysteresis, 32), \
		.motion_hysteresis = STHS34PF80_DT_GET_PROP(DT_DRV_INST(inst), motion_hysteresis, 32), \
		.tambient_shock_threshold = STHS34PF80_DT_GET_PROP(DT_DRV_INST(inst), tambient_shock_threshold, 10), \
	};									\
										\
	IF_ENABLED(CONFIG_PM_DEVICE, (PM_DEVICE_DT_INST_DEFINE(inst, sths34pf80_pm_action);)) \
										\
	SENSOR_DEVICE_DT_INST_DEFINE(inst, sths34pf80_init,			\
				     COND_CODE_1(CONFIG_PM_DEVICE,		\
						 (PM_DEVICE_DT_INST_GET(inst)),	\
						 (NULL)),			\
				     &sths34pf80_data_##inst,			\
				     &sths34pf80_config_##inst,			\
				     POST_KERNEL,				\
				     CONFIG_SENSOR_INIT_PRIORITY,		\
				     &sths34pf80_driver_api);

DT_INST_FOREACH_STATUS_OKAY(STHS34PF80_INIT)