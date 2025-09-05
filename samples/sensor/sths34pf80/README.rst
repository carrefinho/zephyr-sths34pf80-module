.. _sths34pf80_sample:

STHS34PF80 IR Temperature Sensor Sample
########################################

Overview
********

This sample demonstrates how to use the STHS34PF80 IR temperature sensor driver.
The STHS34PF80 is an advanced infrared sensor that provides:

* Ambient temperature measurement
* Object temperature measurement (IR-based)
* Presence detection (up to 4 meters range)
* Motion detection
* Embedded algorithms with configurable thresholds

Features demonstrated:
* Reading ambient and object temperatures
* Presence and motion detection
* Optional interrupt-driven operation
* Runtime configuration of sensor parameters

Requirements
************

* A board with I2C support
* STHS34PF80 sensor connected via I2C
* Optional: GPIO pin for interrupt support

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

Build and flash the sample for your target board:

.. zephyr-app-commands::
   :zephyr-app: samples/sensor/sths34pf80
   :board: nrf52840dk_nrf52840
   :goals: build flash
   :compact:

Device Tree Configuration
*************************

Add the sensor to your board's device tree overlay:

.. code-block:: devicetree

   &i2c0 {
       status = "okay";
       
       sths34pf80: sths34pf80@5a {
           compatible = "st,sths34pf80";
           reg = <0x5a>;
           
           /* Optional interrupt pin */
           int-gpios = <&gpio0 11 GPIO_ACTIVE_HIGH>;
           
           /* Configuration parameters */
           odr = <6>;                       /* 15 Hz */
           avg-tobject = <32>;             /* Object temp averaging */
           avg-tambient = <8>;             /* Ambient temp averaging */
           lpf-bandwidth = <50>;           /* Low-pass filter */
           presence-threshold = <200>;      /* Presence threshold */
           motion-threshold = <200>;        /* Motion threshold */
           presence-hysteresis = <32>;      /* Presence hysteresis */
           motion-hysteresis = <32>;        /* Motion hysteresis */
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