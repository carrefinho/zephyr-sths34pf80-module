# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2024

zephyr_library()
zephyr_library_sources_ifdef(CONFIG_STHS34PF80 drivers/sensor/sths34pf80/sths34pf80.c)
zephyr_library_sources_ifdef(CONFIG_STHS34PF80 drivers/sensor/sths34pf80/sths34pf80_reg.c)
zephyr_library_include_directories(include)