/*
 * Copyright (c) 2024
 * SPDX-License-Identifier: Apache-2.0
 */

#define DT_DRV_COMPAT st_sths34pf80

#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

#include "sths34pf80.h"

LOG_MODULE_DECLARE(STHS34PF80, CONFIG_SENSOR_LOG_LEVEL);

static void sths34pf80_gpio_callback(const struct device *dev,
				     struct gpio_callback *cb, uint32_t pins)
{
	struct sths34pf80_data *data = CONTAINER_OF(cb, struct sths34pf80_data, int_callback);

#if defined(CONFIG_STHS34PF80_TRIGGER_OWN_THREAD)
	k_sem_give(&data->int_sem);
#elif defined(CONFIG_STHS34PF80_TRIGGER_GLOBAL_THREAD)
	k_work_submit(&data->work);
#endif
}

static void sths34pf80_handle_interrupt_work(struct k_work *work)
{
	struct sths34pf80_data *data = CONTAINER_OF(work, struct sths34pf80_data, work);
	
	sths34pf80_handle_interrupt(data->dev);
}

void sths34pf80_handle_interrupt(const struct device *dev)
{
	struct sths34pf80_data *data = dev->data;
	uint8_t status, func_status;
	int ret;

	/* Read status registers */
	ret = sths34pf80_reg_read(dev, STHS34PF80_STATUS, &status);
	if (ret < 0) {
		LOG_ERR("Failed to read STATUS register");
		return;
	}

	ret = sths34pf80_reg_read(dev, STHS34PF80_FUNC_STATUS, &func_status);
	if (ret < 0) {
		LOG_ERR("Failed to read FUNC_STATUS register");
		return;
	}

	/* Handle data ready interrupt */
	if ((status & STHS34PF80_STATUS_DRDY) && data->drdy_handler) {
		data->drdy_handler(dev, data->drdy_trigger);
	}

	/* Handle presence detection interrupt */
	if ((func_status & STHS34PF80_FUNC_STATUS_TPRESENCE_FLAG) && data->presence_handler) {
		data->presence_handler(dev, data->presence_trigger);
	}

	/* Handle motion detection interrupt */
	if ((func_status & STHS34PF80_FUNC_STATUS_TMOTION_FLAG) && data->motion_handler) {
		data->motion_handler(dev, data->motion_trigger);
	}
}

#ifdef CONFIG_STHS34PF80_TRIGGER_OWN_THREAD
static void sths34pf80_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	struct sths34pf80_data *data = p1;

	while (1) {
		k_sem_take(&data->int_sem, K_FOREVER);
		sths34pf80_handle_interrupt(data->dev);
	}
}
#endif

int sths34pf80_trigger_set(const struct device *dev,
			   const struct sensor_trigger *trig,
			   sensor_trigger_handler_t handler)
{
	struct sths34pf80_data *data = dev->data;
	const struct sths34pf80_config *config = dev->config;
	uint8_t reg_val;
	int ret;

	if (!gpio_is_ready_dt(&config->int_gpio)) {
		LOG_ERR("Interrupt GPIO not ready");
		return -ENODEV;
	}

	switch (trig->type) {
	case SENSOR_TRIG_DATA_READY:
		data->drdy_handler = handler;
		data->drdy_trigger = trig;
		break;
		
	case SENSOR_TRIG_THRESHOLD:
		if (trig->chan == SENSOR_CHAN_PROX) {
			data->presence_handler = handler;
			data->presence_trigger = trig;
		} else if (trig->chan == STHS34PF80_CHAN_MOTION) {
			data->motion_handler = handler;
			data->motion_trigger = trig;
		} else {
			return -ENOTSUP;
		}
		break;
		
	default:
		return -ENOTSUP;
	}

	/* Configure interrupt control register */
	ret = sths34pf80_reg_read(dev, STHS34PF80_CTRL3, &reg_val);
	if (ret < 0) {
		LOG_ERR("Failed to read CTRL3 register");
		return ret;
	}

	if (handler != NULL) {
		/* Enable interrupts */
		reg_val |= STHS34PF80_CTRL3_IEN;
	} else {
		/* Check if any other handlers are still active */
		if (!data->drdy_handler && !data->presence_handler && !data->motion_handler) {
			/* Disable interrupts if no handlers are active */
			reg_val &= ~STHS34PF80_CTRL3_IEN;
		}
	}

	ret = sths34pf80_reg_write(dev, STHS34PF80_CTRL3, reg_val);
	if (ret < 0) {
		LOG_ERR("Failed to configure CTRL3 register");
		return ret;
	}

	return 0;
}

int sths34pf80_trigger_init(const struct device *dev)
{
	struct sths34pf80_data *data = dev->data;
	const struct sths34pf80_config *config = dev->config;
	int ret;

	/* Check if interrupt GPIO is configured */
	if (!gpio_is_ready_dt(&config->int_gpio)) {
		LOG_INF("Interrupt GPIO not configured, running in polling mode");
		return 0;
	}

	data->dev = dev;

	/* Configure interrupt GPIO */
	ret = gpio_pin_configure_dt(&config->int_gpio, GPIO_INPUT);
	if (ret < 0) {
		LOG_ERR("Failed to configure interrupt GPIO");
		return ret;
	}

	gpio_init_callback(&data->int_callback, sths34pf80_gpio_callback,
			   BIT(config->int_gpio.pin));

	ret = gpio_add_callback_dt(&config->int_gpio, &data->int_callback);
	if (ret < 0) {
		LOG_ERR("Failed to add GPIO callback");
		return ret;
	}

	ret = gpio_pin_interrupt_configure_dt(&config->int_gpio, GPIO_INT_EDGE_RISING);
	if (ret < 0) {
		LOG_ERR("Failed to configure GPIO interrupt");
		return ret;
	}

#if defined(CONFIG_STHS34PF80_TRIGGER_OWN_THREAD)
	k_sem_init(&data->int_sem, 0, K_SEM_MAX_LIMIT);

	k_thread_create(&data->thread, data->thread_stack,
			CONFIG_STHS34PF80_THREAD_STACK_SIZE,
			sths34pf80_thread, data, NULL, NULL,
			K_PRIO_COOP(CONFIG_STHS34PF80_THREAD_PRIORITY),
			0, K_NO_WAIT);
#elif defined(CONFIG_STHS34PF80_TRIGGER_GLOBAL_THREAD)
	k_work_init(&data->work, sths34pf80_handle_interrupt_work);
#endif

	LOG_INF("STHS34PF80 trigger support initialized");
	return 0;
}