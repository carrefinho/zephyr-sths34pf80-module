/*
 * Copyright (c) 2024
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/sensor/sths34pf80.h>
#include <zephyr/drivers/display.h>
#include <zephyr/logging/log.h>
#include <zephyr/dt-bindings/sensor/sths34pf80.h>
#include <lvgl.h>
#include <stdio.h>

LOG_MODULE_REGISTER(main, LOG_LEVEL_DBG);

LV_FONT_DECLARE(TX_02_Medium_Condensed_18);
LV_FONT_DECLARE(TX_02_Medium_Condensed_20);
LV_FONT_DECLARE(TX_02_SemiCondensed_42);

#define STHS34PF80_NODE DT_NODELABEL(sths34pf80_sensor)

#if DT_NODE_EXISTS(STHS34PF80_NODE)
static const struct device *const sths34pf80_dev = DEVICE_DT_GET(STHS34PF80_NODE);
#else
#error "STHS34PF80 device node not found in device tree"
#endif

/* LVGL UI elements */
static lv_obj_t *presence_indicator;
static lv_obj_t *motion_indicator;
static lv_obj_t *presence_label;
static lv_obj_t *motion_label;
static lv_obj_t *presence_title_label;
static lv_obj_t *presence_value_label;
static lv_obj_t *motion_title_label;
static lv_obj_t *motion_value_label;

/* Shared sensor data structure */
static struct {
	bool presence_detected;
	bool motion_detected;
	int16_t presence_raw;
	int16_t motion_raw;
} sensor_data;

/* Mutex for thread-safe access to sensor data */
static K_MUTEX_DEFINE(sensor_data_mutex);

/* Thread stacks */
#define SENSOR_THREAD_STACK_SIZE 2048
#define DISPLAY_THREAD_STACK_SIZE 4096

static K_THREAD_STACK_DEFINE(sensor_thread_stack, SENSOR_THREAD_STACK_SIZE);
static K_THREAD_STACK_DEFINE(display_thread_stack, DISPLAY_THREAD_STACK_SIZE);

static struct k_thread sensor_thread_data;
static struct k_thread display_thread_data;

/* Thread timing intervals */
#define SENSOR_READ_INTERVAL_MS 33  /* 30Hz ODR / 2 = ~15Hz reading rate */
#define DISPLAY_UPDATE_INTERVAL_MS 10  /* 100Hz display updates */

static void create_ui(void)
{
	/* Create main screen layout */
	lv_obj_t *screen = lv_screen_active();

	/* Set black background */
	lv_obj_set_style_bg_color(screen, lv_color_hex(0x000000), LV_PART_MAIN);

	/* Get screen dimensions */
	lv_coord_t screen_width = lv_obj_get_width(screen);
	lv_coord_t screen_height = lv_obj_get_height(screen);

	/* Presence raw section - title and value labels */
	presence_title_label = lv_label_create(screen);
	lv_label_set_text(presence_title_label, "PRESENCE");
	lv_obj_set_style_text_font(presence_title_label, &TX_02_Medium_Condensed_20, LV_PART_MAIN);
	lv_obj_set_style_text_color(presence_title_label, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
	lv_obj_align(presence_title_label, LV_ALIGN_TOP_LEFT, 8, 10);

	presence_value_label = lv_label_create(screen);
	lv_label_set_text(presence_value_label, "----");
	lv_obj_set_style_text_font(presence_value_label, &TX_02_SemiCondensed_42, LV_PART_MAIN);
	lv_obj_set_style_text_color(presence_value_label, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
	lv_obj_align_to(presence_value_label, presence_title_label, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);

	/* Motion raw section - title and value labels */
	motion_title_label = lv_label_create(screen);
	lv_label_set_text(motion_title_label, "MOTION");
	lv_obj_set_style_text_font(motion_title_label, &TX_02_Medium_Condensed_20, LV_PART_MAIN);
	lv_obj_set_style_text_color(motion_title_label, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
	lv_obj_align_to(motion_title_label, presence_value_label, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 15);

	motion_value_label = lv_label_create(screen);
	lv_label_set_text(motion_value_label, "----");
	lv_obj_set_style_text_font(motion_value_label, &TX_02_SemiCondensed_42, LV_PART_MAIN);
	lv_obj_set_style_text_color(motion_value_label, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
	lv_obj_align_to(motion_value_label, motion_title_label, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);

	/* Calculate indicator dimensions - presence 60% width, motion 40% width minus margins */
	lv_coord_t margin = 10;
	lv_coord_t presence_indicator_width = (screen_width - 3 * margin) * 60 / 100;
	lv_coord_t motion_indicator_width = (screen_width - 3 * margin) * 40 / 100;
	lv_coord_t indicator_height = 60;

	/* Presence detection label - above indicator */
	presence_label = lv_label_create(screen);
	lv_label_set_text(presence_label, "PRESENCE");
	lv_obj_set_style_text_font(presence_label, &TX_02_Medium_Condensed_18, LV_PART_MAIN);
	lv_obj_set_style_text_color(presence_label, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
	lv_obj_align(presence_label, LV_ALIGN_BOTTOM_LEFT, margin, 0);

	/* Presence detection indicator - left side */
	presence_indicator = lv_obj_create(screen);
	lv_obj_set_size(presence_indicator, presence_indicator_width, indicator_height);
	lv_obj_set_style_bg_color(presence_indicator, lv_color_hex(0x404040), LV_PART_MAIN);
	lv_obj_set_style_border_width(presence_indicator, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(presence_indicator, 5, LV_PART_MAIN);
	lv_obj_align_to(presence_indicator, presence_label, LV_ALIGN_OUT_TOP_LEFT, 0, -5);

	/* Motion detection label - above indicator */
	motion_label = lv_label_create(screen);
	lv_label_set_text(motion_label, "MOTION");
	lv_obj_set_style_text_font(motion_label, &TX_02_Medium_Condensed_18, LV_PART_MAIN);
	lv_obj_set_style_text_color(motion_label, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
	lv_obj_align(motion_label, LV_ALIGN_BOTTOM_RIGHT, -margin, 0);

	/* Motion detection indicator - right side */
	motion_indicator = lv_obj_create(screen);
	lv_obj_set_size(motion_indicator, motion_indicator_width, indicator_height);
	lv_obj_set_style_bg_color(motion_indicator, lv_color_hex(0x404040), LV_PART_MAIN);
	lv_obj_set_style_border_width(motion_indicator, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(motion_indicator, 5, LV_PART_MAIN);
	lv_obj_align_to(motion_indicator, motion_label, LV_ALIGN_OUT_TOP_RIGHT, 0, -5);
}

static void sensor_thread(void *p1, void *p2, void *p3)
{
	struct sensor_value presence_raw, motion_raw, presence, motion;
	int ret;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	LOG_INF("Sensor thread started - reading at 15Hz");

	while (1) {
		/* Fetch sensor data */
		ret = sensor_sample_fetch(sths34pf80_dev);
		if (ret < 0) {
			LOG_ERR("Failed to fetch sensor data: %d", ret);
			k_sleep(K_MSEC(SENSOR_READ_INTERVAL_MS));
			continue;
		}

		/* Read raw presence value */
		ret = sensor_channel_get(sths34pf80_dev, STHS34PF80_CHAN_PRESENCE_RAW, &presence_raw);
		if (ret != 0) {
			LOG_WRN("Failed to read raw presence: %d", ret);
		}

		/* Read raw motion value */
		ret = sensor_channel_get(sths34pf80_dev, STHS34PF80_CHAN_MOTION_RAW, &motion_raw);
		if (ret != 0) {
			LOG_WRN("Failed to read raw motion: %d", ret);
		}

		/* Read presence detection */
		ret = sensor_channel_get(sths34pf80_dev, SENSOR_CHAN_PROX, &presence);
		if (ret != 0) {
			LOG_WRN("Failed to read presence: %d", ret);
		}

		/* Read motion detection */
		ret = sensor_channel_get(sths34pf80_dev, STHS34PF80_CHAN_MOTION, &motion);
		if (ret != 0) {
			LOG_WRN("Failed to read motion: %d", ret);
		}

		/* Update shared data with mutex protection */
		k_mutex_lock(&sensor_data_mutex, K_FOREVER);
		sensor_data.presence_raw = presence_raw.val1;
		sensor_data.motion_raw = motion_raw.val1;
		sensor_data.presence_detected = (presence.val1 != 0);
		sensor_data.motion_detected = (motion.val1 != 0);
		k_mutex_unlock(&sensor_data_mutex);

		/* Sleep until next reading */
		k_sleep(K_MSEC(SENSOR_READ_INTERVAL_MS));
	}
}

static void display_thread(void *p1, void *p2, void *p3)
{
	bool local_presence, local_motion;
	int16_t local_presence_raw, local_motion_raw;
	char raw_str[32];

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	LOG_INF("Display thread started - updating at 100Hz");

	while (1) {
		/* Copy sensor data with mutex protection */
		k_mutex_lock(&sensor_data_mutex, K_FOREVER);
		local_presence = sensor_data.presence_detected;
		local_motion = sensor_data.motion_detected;
		local_presence_raw = sensor_data.presence_raw;
		local_motion_raw = sensor_data.motion_raw;
		k_mutex_unlock(&sensor_data_mutex);


		/* Update raw value displays - only update the value labels */
		snprintf(raw_str, sizeof(raw_str), "%d", local_presence_raw);
		lv_label_set_text(presence_value_label, raw_str);

		snprintf(raw_str, sizeof(raw_str), "%d", local_motion_raw);
		lv_label_set_text(motion_value_label, raw_str);

		/* Update presence indicator */
		if (local_presence) {
			lv_obj_set_style_bg_color(presence_indicator, lv_color_hex(0x00FF00), LV_PART_MAIN);
		} else {
			lv_obj_set_style_bg_color(presence_indicator, lv_color_hex(0x404040), LV_PART_MAIN);
		}

		/* Update motion indicator */
		if (local_motion) {
			lv_obj_set_style_bg_color(motion_indicator, lv_color_hex(0xFF0000), LV_PART_MAIN);
		} else {
			lv_obj_set_style_bg_color(motion_indicator, lv_color_hex(0x404040), LV_PART_MAIN);
		}

		/* Handle LVGL tasks */
		lv_timer_handler();

		/* Sleep until next display update */
		k_sleep(K_MSEC(DISPLAY_UPDATE_INTERVAL_MS));
	}
}

int main(void)
{
	const struct device *display_dev;
	k_tid_t sensor_tid, display_tid;

	LOG_INF("STHS34PF80 Display Sample");
	LOG_INF("========================");

	/* Initialize display */
	display_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	if (!device_is_ready(display_dev)) {
		LOG_ERR("Display device not ready");
		return -1;
	}

	/* Check sensor device */
	if (!device_is_ready(sths34pf80_dev)) {
		LOG_ERR("STHS34PF80 device not ready");
		return -1;
	}

	/* Initialize sensor data */
	sensor_data.presence_detected = false;
	sensor_data.motion_detected = false;
	sensor_data.presence_raw = 0;
	sensor_data.motion_raw = 0;

	/* Create LVGL UI */
	create_ui();

	/* Initial LVGL timer handler and turn on display */
	lv_timer_handler();
	display_blanking_off(display_dev);

	LOG_INF("Display initialized");
	LOG_INF("STHS34PF80 device ready");
	LOG_INF("Starting threads - sensor at 15Hz, display at 100Hz");

	/* Create sensor reading thread */
	sensor_tid = k_thread_create(&sensor_thread_data, sensor_thread_stack,
				     K_THREAD_STACK_SIZEOF(sensor_thread_stack),
				     sensor_thread, NULL, NULL, NULL,
				     7, 0, K_NO_WAIT);
	k_thread_name_set(sensor_tid, "sensor");

	/* Create display update thread */
	display_tid = k_thread_create(&display_thread_data, display_thread_stack,
				      K_THREAD_STACK_SIZEOF(display_thread_stack),
				      display_thread, NULL, NULL, NULL,
				      6, 0, K_NO_WAIT);
	k_thread_name_set(display_tid, "display");

	/* Main thread just waits */
	while (1) {
		k_sleep(K_FOREVER);
	}

	return 0;
}