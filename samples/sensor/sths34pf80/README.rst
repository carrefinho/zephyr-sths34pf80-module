.. _sths34pf80_sample:

STHS34PF80 Simple Polling Sample
################################

Overview
********

This is a simplified polling sample for the STHS34PF80 IR temperature sensor.
The STHS34PF80 is an advanced infrared sensor that provides:

* Ambient temperature measurement
* Object temperature measurement (IR-based) 
* Presence detection (up to 4 meters range)
* Motion detection
* Embedded algorithms with configurable thresholds

Features demonstrated:
* Simple polling-based sensor reading
* Reading ambient and object temperatures  
* Presence and motion detection flags
* Using device tree configuration defaults
* Clean logging output for debugging

Requirements
************

* Nordic nrf54l15dk development kit
* STHS34PF80 sensor shield (sths34pf80_nrf54l15dk)
* I2C connection via shield connector

Wiring
******

The STHS34PF80 uses I2C communication with a fixed address of 0x5A:

* VCC: 3.3V
* GND: Ground
* SDA: I2C data line
* SCL: I2C clock line
* INT: (Optional) Interrupt output to GPIO pin

Building and Running  
********************

This sample is designed to work with the Nordic nrf54l15dk development kit and the sths34pf80_nrf54l15dk shield.

Build with external Zephyr instance:

.. code-block:: console

   west build -b nrf54l15dk_nrf54l15_cpuapp \
     /path/to/zephyr-sths34pf80-module/samples/sensor/sths34pf80 \
     --shield sths34pf80_nrf54l15dk \
     -- -DEXTRA_ZEPHYR_MODULES="/path/to/zephyr-sths34pf80-module"

Or using environment variable:

.. code-block:: console

   export EXTRA_ZEPHYR_MODULES="/path/to/zephyr-sths34pf80-module"
   west build -b nrf54l15dk_nrf54l15_cpuapp \
     /path/to/zephyr-sths34pf80-module/samples/sensor/sths34pf80 \
     --shield sths34pf80_nrf54l15dk

Flash to the board:

.. code-block:: console

   west flash

Configuration
*************

The sample uses device tree configuration defaults (200/50 thresholds, 1Hz ODR).
All configuration comes from the shield's device tree overlay at:
``boards/shields/sths34pf80_nrf54l15dk/sths34pf80_nrf54l15dk.overlay``

No runtime configuration is needed - the sample demonstrates simple polling operation.
       };
   };

Sample Output
*************

The sample will output sensor readings every 2 seconds:

.. code-block:: console

   [00:00:00.123,000] <inf> main: STHS34PF80 IR Temperature Sensor Sample
   [00:00:00.123,000] <inf> main: =========================================
   [00:00:00.124,000] <inf> main: STHS34PF80 device found and ready
   [00:00:00.125,000] <inf> main: Set ODR to 4 Hz
   [00:00:00.126,000] <inf> main: Starting sensor readings...
   [00:00:00.200,000] <inf> main: Ambient Temp (°C): 23.450000
   [00:00:00.201,000] <inf> main: Object Temp (°C): 22.100000
   [00:00:00.202,000] <inf> main: Presence Detected: NO
   [00:00:00.203,000] <inf> main: Motion Detected: NO
   [00:00:02.250,000] <inf> main: Ambient Temp (°C): 23.460000
   [00:00:02.251,000] <inf> main: Object Temp (°C): 25.800000
   [00:00:02.252,000] <inf> main: Presence Detected: YES
   [00:00:02.253,000] <inf> main: Motion Detected: YES

Configuration Options
*********************

The sensor can be configured at build time or runtime:

Build-time Configuration (Kconfig):
* ``CONFIG_STHS34PF80`` - Enable the driver
* ``CONFIG_STHS34PF80_TRIGGER_GLOBAL_THREAD`` - Use global thread for interrupts
* ``CONFIG_STHS34PF80_TRIGGER_OWN_THREAD`` - Use dedicated thread for interrupts

Device Tree Properties:
* ``odr`` - Output data rate (0-7, corresponding to 0.25Hz to 30Hz)
* ``avg-tobject`` - Object temperature averaging (8, 32, 128, 512)
* ``avg-tambient`` - Ambient temperature averaging (8, 32, 128, 512)
* ``lpf-bandwidth`` - Low-pass filter bandwidth (9, 20, 50, 100, 200, 400, 800)
* ``presence-threshold`` - Presence detection threshold (0-32767)
* ``motion-threshold`` - Motion detection threshold (0-32767)
* ``presence-hysteresis`` - Presence hysteresis (0-255)
* ``motion-hysteresis`` - Motion hysteresis (0-255)

Runtime Configuration:
The sample demonstrates how to configure sensor parameters at runtime using
the sensor API attribute functions.