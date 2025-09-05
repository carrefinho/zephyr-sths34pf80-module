# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2024

zephyr_library()

zephyr_library_sources_ifdef(CONFIG_STHS34PF80 sths34pf80.c)
zephyr_library_sources_ifdef(CONFIG_STHS34PF80_TRIGGER sths34pf80_trigger.c)