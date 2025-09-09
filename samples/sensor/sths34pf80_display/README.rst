.. _sths34pf80_display_sample:

STHS34PF80 Display Sample
#########################

Overview
********

This sample demonstrates how to use the STHS34PF80 IR sensor with an ST7789V TFT display. The application displays real-time sensor data including:

- Raw presence detection values (numeric display)
- Raw motion detection values (numeric display)
- Presence detection status indicator (green bar when detected)
- Motion detection status indicator (red bar when detected)

Requirements
************

Hardware:
- nRF54L15 DK
- STHS34PF80 IR sensor (connected via I2C21)
- ST7789V 170x320 TFT display (connected via SPI)

Wiring
******

STHS34PF80 Sensor (I2C21):
- VDD -> 3.3V
- GND -> GND
- SDA -> P1.11 (I2C21 SDA)
- SCL -> P1.12 (I2C21 SCL)
- Address: 0x5A (fixed)

ST7789V Display (SPI):
- VCC -> 3.3V
- GND -> GND
- SCK -> SPI SCK
- MOSI -> SPI MOSI
- DC -> P2.6 (D9)
- RST -> P2.8 (D8)

Building and Running
********************

.. code-block:: console

   west build -b nrf54l15dk_nrf54l15_cpuapp \\
     /path/to/zephyr-sths34pf80-module/samples/sensor/sths34pf80_display \\
     -- -DEXTRA_ZEPHYR_MODULES="/path/to/zephyr-sths34pf80-module"

   west flash
