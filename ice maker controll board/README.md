# Arduino Nano Ice Maker Controller

An Arduino Nano-based control system for an automatic ice maker. The
firmware manages the ice-making cycle, monitors the ice-bin, water, and
cradle-position sensors, and controls the compressor, cradle motor,
solenoid valve, and water pump.

The user interface is based on a TM1650 display and keypad module
connected through the I2C bus.

## Features

-   Arduino Nano-based controller
-   TM1650 keypad and LED indicator interface
-   State-machine-based operating sequence
-   60-second startup delay
-   Automatic cradle rotation monitoring using a position sensor
-   Ice-bin-full detection
-   Water-presence detection during the filling stage
-   Timed water filling
-   Two selectable ice-production modes:
    -   **Normal ice:** 15-minute freezing period
    -   **Small ice:** 7-minute freezing period
-   Non-blocking cycle timing using `millis()`
-   Fault handling for:
    -   No water detected
    -   Ice bin full
    -   Cradle rotation timeout
-   Outputs are switched off when the controller is stopped or enters a
    fault state

## Hardware Overview

  -----------------------------------------------------------------------
  Component                           Function
  ----------------------------------- -----------------------------------
  Arduino Nano                        Main controller

  TM1650 module                       User input and LED indicators

  Ice-bin sensor                      Detects whether the ice bin is full

  Water sensor                        Detects water during the filling
                                      stage

  Cradle-position sensor              Detects the cradle's home position
                                      and rotation

  Solenoid valve                      Controls the water valve

  Cradle motor                        Rotates the ice-making cradle

  Compressor                          Provides the refrigeration function

  Water pump                          Pumps water during the filling
                                      stage
  -----------------------------------------------------------------------

For the complete pin assignment, signal polarity, I2C connections, and
hardware integration notes, see [hardware.md](hardware.md).

## Operating Sequence

1.  The controller waits in **STANDBY** with all controlled outputs off.
2.  Pressing the Power key starts the process.
3.  The controller performs a 60-second startup delay.
4.  The compressor is switched on and the first cradle rotation begins.
5.  After the first rotation, the solenoid valve is switched on and the
    second cradle rotation begins.
6.  When the second rotation is complete, the controller checks the
    ice-bin sensor.
7.  If the bin is not full, the water pump runs for 20 seconds.
8.  The water sensor is monitored during the filling period. If water is
    not detected at any time during that period, the controller enters
    the no-water fault state.
9.  When filling is complete and water has been detected, the solenoid
    valve is switched off and the selected freezing period begins.
10. After the freezing period, the next ice-making cycle starts.

## User Interface

The TM1650 module provides the Power and ice-size mode keys.

-   **Power key:** Starts the process from standby, stops an active
    process, or clears a fault and returns the controller to standby.
-   **Cube Mode key:** Toggles between normal-ice and small-ice modes
    while the controller is not in standby or fault state.

The firmware also controls the TM1650 LED indicators for power,
small-ice mode, no-water fault, and ice-bin-full fault.

## Fault Handling

  -----------------------------------------------------------------------
  Fault code              Condition               Controller response
  ----------------------- ----------------------- -----------------------
  `1`                     No water detected       All controlled outputs
                          during the 20-second    are switched off; the
                          filling period          no-water indicator is
                                                  turned on

  `2`                     Ice bin detected as     All controlled outputs
                          full                    are switched off; the
                                                  ice-bin-full indicator
                                                  is turned on

  `3`                     Cradle rotation does    All controlled outputs
                          not complete within 60  are switched off; the
                          seconds                 mode indicator blinks
  -----------------------------------------------------------------------

Pressing the Power key while a fault is active clears the fault and
returns the controller to standby.

## Firmware Timing

  Operation                        Duration
  ---------------------------- ------------
  Startup delay                  60 seconds
  Water filling                  20 seconds
  Normal-ice freezing period     15 minutes
  Small-ice freezing period       7 minutes
  Cradle rotation timeout        60 seconds

The firmware uses `millis()` for the main operating timers and does not
use long blocking delays for the ice-making sequence.

## Repository Contents

The documentation files are:

-   `README.md` --- project overview, features, operating sequence, and
    fault summary
-   `hardware.md` --- controller, I/O, sensor, actuator, and wiring
    documentation

Add the final firmware source, Altium Designer schematic exports, and
assembly photographs to the repository as they become available. A
suggested documentation image location is `docs/images/`.

## Hardware Documentation Status

The final electrical schematic and real assembly photographs are
maintained separately and can be added to the repository when available.
The firmware defines the controller pin assignments and signal logic,
but it does not specify the electrical ratings or exact driver topology
of the external actuator circuits. Refer to the final Altium Designer
schematic for those implementation details.

## Important Electrical Note

The Arduino Nano GPIO pins provide control signals; they must not be
used to power the compressor, motor, pump, or solenoid directly. Use
external driver circuitry rated for the voltage, current, and load
characteristics of each actuator. The exact driver components and
power-supply arrangement must be taken from the final hardware design.

## Firmware Configuration

The firmware uses the Arduino `Wire` library for I2C communication with
the TM1650 module. The I2C clock is configured to 100 kHz in the sketch.

The firmware's sensor inputs are configured as `INPUT_PULLUP` and
interpreted as **Active LOW**. The actuator control outputs are
configured as **Active HIGH**.
