.. _sths34pf80_display_sample:

STHS34PF80 Display Sample
#########################

Overview
********

This sample demonstrates how to use the STHS34PF80 IR temperature sensor with an SH1106 OLED display. The application displays real-time sensor readings including:

- Object temperature (IR-based measurement)
- Ambient temperature 
- Presence detection status indicator (green when detected)
- Motion detection status indicator (red when detected)

The sample uses LVGL for the graphical user interface and updates the display every 500ms.

Requirements
************

Hardware:
- nrf54l15dk board
- STHS34PF80 IR sensor (connected via I2C21)
- SH1106 128x64 OLED display (connected via I2C21)

Wiring
******

Both devices share the same I2C bus (I2C21):

STHS34PF80 Sensor:
- VDD -> 3.3V
- GND -> GND
- SDA -> P1.11 (I2C21 SDA)
- SCL -> P1.12 (I2C21 SCL)
- Address: 0x5A (fixed)

SH1106 Display:
- VCC -> 3.3V
- GND -> GND  
- SDA -> P1.11 (I2C21 SDA) - shared with sensor
- SCL -> P1.12 (I2C21 SCL) - shared with sensor
- Address: 0x3C

Building and Running
********************

Build and flash the sample using west:

.. code-block:: console

   # Using EXTRA_ZEPHYR_MODULES environment variable
   export EXTRA_ZEPHYR_MODULES="/path/to/zephyr-sths34pf80-module"
   
   west build -b nrf54l15dk_nrf54l15_cpuapp \\
     /path/to/zephyr-sths34pf80-module/samples/sensor/sths34pf80_display
   
   west flash

Or using EXTRA_ZEPHYR_MODULES parameter:

.. code-block:: console

   west build -b nrf54l15dk_nrf54l15_cpuapp \\
     /path/to/zephyr-sths34pf80-module/samples/sensor/sths34pf80_display \\
     -- -DEXTRA_ZEPHYR_MODULES="/path/to/zephyr-sths34pf80-module"
   
   west flash

Using with Shields
******************

If you have shield configurations available, you can use them:

.. code-block:: console

   # With STHS34PF80 shield (if display is separate)
   west build -b nrf54l15dk_nrf54l15_cpuapp \\
     /path/to/zephyr-sths34pf80-module/samples/sensor/sths34pf80_display \\
     --shield sths34pf80_nrf54l15dk \\
     -- -DEXTRA_ZEPHYR_MODULES="/path/to/zephyr-sths34pf80-module"

   # With SH1106 display shield
   west build -b nrf54l15dk_nrf54l15_cpuapp \\
     /path/to/zephyr-sths34pf80-module/samples/sensor/sths34pf80_display \\
     --shield sh1106_128x64 \\
     -- -DEXTRA_ZEPHYR_MODULES="/path/to/zephyr-sths34pf80-module"

Sample Output
*************

Display Layout:
- Top: Object temperature in large font
- Below: Ambient temperature in smaller font
- Bottom left: "PRESENCE" label with green/gray indicator
- Bottom right: "MOTION" label with red/gray indicator

Console output shows initialization status and any errors.

Configuration
*************

The sensor is configured with:
- ODR: 2 Hz (updates every 500ms)
- Object averaging: 32 samples
- Ambient averaging: 8 samples
- Detection thresholds: 200 (default)
- Hysteresis: 50 (default)

These can be modified in the device tree overlay file.

Troubleshooting
***************

**Display not working:**
- Check I2C connections for display (I2C21 bus)
- Verify display address is 0x3C
- Ensure ``CONFIG_DISPLAY=y`` and ``CONFIG_LVGL=y`` in prj.conf

**Sensor not working:**
- Check I2C connections for sensor (I2C21 bus)  
- Verify sensor address is 0x5A
- Ensure ``CONFIG_STHS34PF80=y`` in prj.conf

**I2C bus conflicts:**
- Both devices use I2C21 with different addresses (0x5A and 0x3C)
- Check for proper pull-up resistors on SDA/SCL lines
- Verify both devices have stable power supply

**Build errors:**
- Verify ``EXTRA_ZEPHYR_MODULES`` points to the correct module directory
- Check that the module's include directory is accessible
- Ensure all required Kconfig options are enabled