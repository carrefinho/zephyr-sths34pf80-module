/*
 * Copyright (c) 2024
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_DRIVERS_SENSOR_STHS34PF80_STHS34PF80_H_
#define ZEPHYR_DRIVERS_SENSOR_STHS34PF80_STHS34PF80_H_

#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>

#define DT_DRV_COMPAT st_sths34pf80

/* STHS34PF80 I2C slave address */
#define STHS34PF80_I2C_ADDR                 0x5A

/* WHO_AM_I register value */
#define STHS34PF80_WHO_AM_I_VAL             0xD3

/* Register definitions */
#define STHS34PF80_LPF1                     0x0C
#define STHS34PF80_LPF2                     0x0D
#define STHS34PF80_WHO_AM_I                 0x0F
#define STHS34PF80_AVG_TRIM                 0x10
#define STHS34PF80_CTRL0                    0x17
#define STHS34PF80_SENS_DATA                0x1D
#define STHS34PF80_CTRL1                    0x20
#define STHS34PF80_CTRL2                    0x21
#define STHS34PF80_CTRL3                    0x22
#define STHS34PF80_STATUS                   0x23
#define STHS34PF80_FUNC_STATUS              0x25
#define STHS34PF80_TOBJECT_L                0x26
#define STHS34PF80_TOBJECT_H                0x27
#define STHS34PF80_TAMBIENT_L               0x28
#define STHS34PF80_TAMBIENT_H               0x29
#define STHS34PF80_TOBJ_COMP_L              0x38
#define STHS34PF80_TOBJ_COMP_H              0x39
#define STHS34PF80_TPRESENCE_L              0x3A
#define STHS34PF80_TPRESENCE_H              0x3B
#define STHS34PF80_TMOTION_L                0x3C
#define STHS34PF80_TMOTION_H                0x3D
#define STHS34PF80_TAMB_SHOCK_L             0x3E
#define STHS34PF80_TAMB_SHOCK_H             0x3F

/* Embedded functions page register mapping */
#define STHS34PF80_FUNC_CFG_ADDR            0x08
#define STHS34PF80_FUNC_CFG_DATA            0x09
#define STHS34PF80_FUNC_PAGE_RW             0x11

/* CTRL0 register bits */
#define STHS34PF80_CTRL0_GAIN_MASK          0x07
#define STHS34PF80_CTRL0_ONE_SHOT           0x10

/* CTRL1 register bits */
#define STHS34PF80_CTRL1_ODR_MASK           0x07
#define STHS34PF80_CTRL1_BDU                0x08
#define STHS34PF80_CTRL1_AVG_T_MASK         0x30
#define STHS34PF80_CTRL1_AVG_T_SHIFT        4

/* CTRL2 register bits */
#define STHS34PF80_CTRL2_AVG_TMOS_MASK      0x07
#define STHS34PF80_CTRL2_AVG_T_MASK         0x38
#define STHS34PF80_CTRL2_AVG_T_SHIFT        3

/* CTRL3 register bits */
#define STHS34PF80_CTRL3_IEN                0x01
#define STHS34PF80_CTRL3_DRDY_PULSED        0x08

/* STATUS register bits */
#define STHS34PF80_STATUS_DRDY              0x04

/* FUNC_STATUS register bits */
#define STHS34PF80_FUNC_STATUS_TAMB_SHOCK_FLAG  0x01
#define STHS34PF80_FUNC_STATUS_TMOTION_FLAG     0x02
#define STHS34PF80_FUNC_STATUS_TPRESENCE_FLAG   0x04

/* ODR values */
#define STHS34PF80_ODR_0_25_HZ              0x00
#define STHS34PF80_ODR_0_5_HZ               0x01
#define STHS34PF80_ODR_1_HZ                 0x02
#define STHS34PF80_ODR_2_HZ                 0x03
#define STHS34PF80_ODR_4_HZ                 0x04
#define STHS34PF80_ODR_8_HZ                 0x05
#define STHS34PF80_ODR_15_HZ                0x06
#define STHS34PF80_ODR_30_HZ                0x07

/* Temperature averaging values */
#define STHS34PF80_AVG_8                    0x00
#define STHS34PF80_AVG_32                   0x01
#define STHS34PF80_AVG_128                  0x02
#define STHS34PF80_AVG_512                  0x03

/* Low-pass filter values */
#define STHS34PF80_LPF_ODR_DIV_9            0x00
#define STHS34PF80_LPF_ODR_DIV_20           0x01
#define STHS34PF80_LPF_ODR_DIV_50           0x02
#define STHS34PF80_LPF_ODR_DIV_100          0x03
#define STHS34PF80_LPF_ODR_DIV_200          0x04
#define STHS34PF80_LPF_ODR_DIV_400          0x05
#define STHS34PF80_LPF_ODR_DIV_800          0x06

/* Embedded functions page addresses */
#define STHS34PF80_PRESENCE_THS_L           0x20
#define STHS34PF80_PRESENCE_THS_H           0x21
#define STHS34PF80_MOTION_THS_L             0x22
#define STHS34PF80_MOTION_THS_H             0x23
#define STHS34PF80_TAMB_SHOCK_THS_L         0x24
#define STHS34PF80_TAMB_SHOCK_THS_H         0x25
#define STHS34PF80_HYST_MOTION              0x26
#define STHS34PF80_HYST_PRESENCE            0x27
#define STHS34PF80_ALGO_CONFIG              0x28

/* ALGO_CONFIG register bits */
#define STHS34PF80_ALGO_CONFIG_ALGO_RESET   0x01

/* Private sensor channels */
enum sths34pf80_channel {
	STHS34PF80_CHAN_OBJECT_TEMP = SENSOR_CHAN_PRIV_START,
	STHS34PF80_CHAN_MOTION,
};

/* Device configuration */
struct sths34pf80_config {
	struct i2c_dt_spec i2c;
#ifdef CONFIG_STHS34PF80_TRIGGER
	struct gpio_dt_spec int_gpio;
#endif
	uint8_t odr;
	uint8_t avg_tobject;
	uint8_t avg_tambient;
	uint8_t lpf_bandwidth;
	uint16_t presence_threshold;
	uint16_t motion_threshold;
	uint8_t presence_hysteresis;
	uint8_t motion_hysteresis;
	uint16_t tambient_shock_threshold;
};

/* Device data */
struct sths34pf80_data {
	int16_t ambient_temp;
	int16_t object_temp;
	int16_t presence_value;
	int16_t motion_value;
	int16_t tamb_shock_value;
	uint8_t func_status;
	
#ifdef CONFIG_STHS34PF80_TRIGGER
	struct gpio_callback int_callback;
	const struct device *dev;
	sensor_trigger_handler_t drdy_handler;
	const struct sensor_trigger *drdy_trigger;
	sensor_trigger_handler_t motion_handler;
	const struct sensor_trigger *motion_trigger;
	sensor_trigger_handler_t presence_handler;
	const struct sensor_trigger *presence_trigger;
	
#if defined(CONFIG_STHS34PF80_TRIGGER_OWN_THREAD)
	K_KERNEL_STACK_MEMBER(thread_stack, CONFIG_STHS34PF80_THREAD_STACK_SIZE);
	struct k_thread thread;
	struct k_sem int_sem;
#elif defined(CONFIG_STHS34PF80_TRIGGER_GLOBAL_THREAD)
	struct k_work work;
#endif
#endif
};

/* Function prototypes */
int sths34pf80_reg_read(const struct device *dev, uint8_t reg, uint8_t *val);
int sths34pf80_reg_write(const struct device *dev, uint8_t reg, uint8_t val);
int sths34pf80_reg_read_multiple(const struct device *dev, uint8_t reg, uint8_t *buf, uint8_t len);
int sths34pf80_reg_write_multiple(const struct device *dev, uint8_t reg, uint8_t *buf, uint8_t len);
int sths34pf80_func_read(const struct device *dev, uint8_t addr, uint8_t *val);
int sths34pf80_func_write(const struct device *dev, uint8_t addr, uint8_t val);

#ifdef CONFIG_STHS34PF80_TRIGGER
int sths34pf80_trigger_init(const struct device *dev);
int sths34pf80_trigger_set(const struct device *dev, 
			   const struct sensor_trigger *trig,
			   sensor_trigger_handler_t handler);
void sths34pf80_handle_interrupt(const struct device *dev);
#endif

#endif /* ZEPHYR_DRIVERS_SENSOR_STHS34PF80_STHS34PF80_H_ */