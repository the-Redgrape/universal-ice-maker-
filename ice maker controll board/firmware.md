# Firmware Architecture

## 1. Overview

The firmware runs on an Arduino Nano and controls an automatic
ice-making process.

The program is organized around a finite state machine. It separates
keypad scanning, sensor processing, cradle rotation monitoring, actuator
control, timing, fault handling, and TM1650 LED updates into dedicated
functions.

The main operating sequence is non-blocking and uses `millis()` for
elapsed-time checks.

## 2. Main Program Structure

The firmware has two Arduino entry points:

### `setup()`

The setup routine:

1.  Starts serial communication at 115200 baud.
2.  Writes LOW to the actuator output pins before configuring them as
    outputs.
3.  Configures the four actuator pins as `OUTPUT`.
4.  Configures the three sensor pins as `INPUT_PULLUP`.
5.  Switches all controlled outputs OFF.
6.  Starts I2C using `Wire.begin()`.
7.  Sets the I2C clock to 100 kHz.
8.  Waits 100 ms for module startup.
9.  Sends the TM1650 initialization command.
10. Clears the TM1650 LED indicators.
11. Initializes the debounced cradle-position sensor state.
12. Prints the controller-ready message to the Serial Monitor.

### `loop()`

The main loop repeatedly calls:

``` cpp
void loop() {
    scanPowerButton();
    updateMachine();
}
```

`scanPowerButton()` processes user input. `updateMachine()` advances the
machine state and performs the required actions.

## 3. State Machine

The main state is stored in the `MachineState` variable.

  -----------------------------------------------------------------------
  State                               Purpose
  ----------------------------------- -----------------------------------
  `STANDBY`                           Waiting for the Power key; all
                                      controlled outputs are OFF

  `STARTUP_DELAY`                     Waiting 60 seconds before starting
                                      the compressor and cradle

  `ROTATE_FIRST`                      Performing the first cradle
                                      rotation

  `ROTATE_SECOND`                     Performing the second cradle
                                      rotation

  `PUMP_FILL`                         Running the water pump and
                                      monitoring the water sensor

  `FREEZE_WAIT`                       Waiting for the selected freezing
                                      period

  `FAULT`                             Holding a fault condition with all
                                      controlled outputs OFF
  -----------------------------------------------------------------------

### State transitions

  -----------------------------------------------------------------------
  Current state     Condition or      Next state        Main action
                    event                               
  ----------------- ----------------- ----------------- -----------------
  `STANDBY`         Power key pressed `STARTUP_DELAY`   Clear fault,
                                                        switch outputs
                                                        OFF, start
                                                        60-second timer

  `STARTUP_DELAY`   60 seconds        `ROTATE_FIRST`    Compressor ON;
                    elapsed                             start first
                                                        rotation

  `ROTATE_FIRST`    Rotation complete `ROTATE_SECOND`   Solenoid ON;
                                                        start second
                                                        rotation

  `ROTATE_SECOND`   Rotation complete `PUMP_FILL`       Pump ON; start
                    and bin not full                    20-second timer

  `ROTATE_SECOND`   Ice bin full      `FAULT`           Fault code 2; all
                                                        outputs OFF

  `PUMP_FILL`       20 seconds        `FREEZE_WAIT`     Pump OFF;
                    elapsed and water                   solenoid OFF;
                    detected                            start freeze
                                                        timer

  `PUMP_FILL`       20 seconds        `FAULT`           Fault code 1; all
                    elapsed and no                      outputs OFF
                    water detected                      

  `FREEZE_WAIT`     Selected freezing `ROTATE_FIRST`    Start the next
                    time elapsed                        cycle's first
                                                        rotation

  Either rotation   Rotation timeout  `FAULT`           Fault code 3; all
  state                                                 outputs OFF

  Any active state  Power key pressed `STANDBY`         All controlled
                                                        outputs OFF

  `FAULT`           Power key pressed `STANDBY`         Clear fault and
                                                        return to standby
  -----------------------------------------------------------------------

The state machine is advanced by repeated calls to `updateMachine()`.
The firmware does not use a blocking delay for the main operating
sequence.

## 4. TM1650 Keypad and LED Interface

The TM1650 module is accessed through the Arduino `Wire` library.

### I2C configuration

  Function         Address constant      Value
  ---------------- ------------------ --------
  TM1650 command   `TM1650_CMD`         `0x24`
  Key read         `TM1650_KEY`         `0x27`
  LED write        `TM1650_DIG1`        `0x34`

The I2C clock is configured to 100 kHz.

### Key input

The `readKey()` function requests one byte from address `0x27`.

  Key         Constant              Code
  ----------- ----------------- --------
  Power       `KEY_POWER`         `0x4E`
  Cube mode   `KEY_CUBE_MODE`     `0x45`

The `scanPowerButton()` function:

-   Scans the key interface every 20 ms.
-   Converts the recognized key codes into internal key states.
-   Applies a 30 ms debounce interval.
-   Executes an action only when the debounced key state changes to a
    pressed state.
-   Treats an unavailable I2C key read (`0xFF`) as no new reading for
    that scan.

The Power key starts, stops, or clears the machine according to the
current machine state.

The Cube Mode key toggles the selected mode only when the machine is not
in `STANDBY` or `FAULT`.

### LED output

The `writeLEDs()` function writes an LED bit mask to address `0x34`.

  Indicator             Constant             Bit
  --------------------- ------------------ -----
  Power / normal mode   `LED_POWER`            4
  Small ice mode        `LED_SMALL_CUBE`       3
  No water fault        `LED_NO_WATER`         5
  Ice bin full fault    `LED_ICE_FULL`         6

The `refreshLEDs()` function selects the indicator pattern based on the
machine state and fault code.

-   `STANDBY`: all LEDs OFF.
-   `STARTUP_DELAY`: Power LED blinks at 500 ms intervals.
-   Normal operation: selected mode LED ON.
-   Fault 1: No Water LED ON.
-   Fault 2: Ice Full LED ON.
-   Fault 3: selected mode LED blinks at 150 ms intervals.

I2C transmission errors during LED writes are printed to the Serial
Monitor. They do not create a machine fault state.

## 5. Sensor Management

All three sensor inputs use the Arduino's internal pull-up
configuration.

``` cpp
pinMode(PIN_ICE_SENSOR, INPUT_PULLUP);
pinMode(PIN_WATER_SENSOR, INPUT_PULLUP);
pinMode(PIN_POSITION, INPUT_PULLUP);
```

The firmware defines the sensor-active level as LOW.

  -------------------------------------------------------------------------
  Sensor                              Pin Active condition Firmware use
  ----------------- --------------------- ---------------- ----------------
  Ice-bin sensor                       D2 LOW              Checks whether
                                                           the bin is full
                                                           after the second
                                                           rotation

  Water sensor                         D3 LOW              Detects water
                                                           during the
                                                           20-second pump
                                                           period

  Cradle-position                      D4 LOW              Detects the
  sensor                                                   cradle's
                                                           home-position
                                                           switch
  -------------------------------------------------------------------------

### Ice-bin sensor

The ice-bin sensor is read after the second cradle rotation.

``` cpp
if (digitalRead(PIN_ICE_SENSOR) == ICE_FULL_LEVEL) {
    enterFault(2);
}
```

A LOW reading means the bin is full and causes fault code 2.

### Water sensor

At the beginning of `PUMP_FILL`, `waterDetected` is reset to `false`.

While the pump is running, a LOW reading sets this flag to `true`. The
flag remains true for the rest of that filling stage, even if the sensor
later returns HIGH.

At the end of the 20-second filling period, the firmware checks the
flag. If it is still false, fault code 1 is raised.

### Cradle-position sensor debounce

The `updatePositionSensor()` function:

1.  Reads the digital input.
2.  Detects a change from the previous raw reading.
3.  Restarts the position debounce timer when the raw reading changes.
4.  Updates the stable sensor state after 25 ms without a further
    change.

The function returns the debounced position state.

## 6. Cradle Motor Control and Rotation Detection

The cradle motor is controlled through D6 using an Active HIGH output.

Rotation monitoring uses the `RotationPhase` enumeration:

  Phase            Meaning
  ---------------- ----------------------------------------------------
  `SEEK_HOME`      Wait for the home-position sensor to become active
  `WAIT_RELEASE`   Wait for the sensor to become inactive
  `WAIT_RETURN`    Wait for the sensor to become active again

### Rotation start

The `startRotation()` function:

1.  Reads the debounced position sensor.
2.  Starts the 60-second rotation timeout timer.
3.  Selects the initial rotation phase.
4.  Switches the cradle motor ON.

If the sensor is active at the start, the phase is set to
`WAIT_RELEASE`. Otherwise, it starts in `SEEK_HOME`.

### Rotation update

The `updateRotation()` function checks the position sensor and rotation
timeout.

-   In `SEEK_HOME`, it waits for the sensor to become active.
-   In `WAIT_RELEASE`, it waits for the sensor to become inactive.
-   In `WAIT_RETURN`, it waits for the sensor to become active again.

When the final active position is detected, the motor is switched OFF
and the function reports that rotation is complete.

If 60 seconds elapse before completion, the function calls
`enterFault(3)` and reports that the rotation has not completed.

The same rotation-monitoring function is used for both cradle rotations.

## 7. Actuator Output Management

All actuator outputs are Active HIGH.

``` cpp
#define OUTPUT_ON  HIGH
#define OUTPUT_OFF LOW
```

  Actuator           Pin Firmware constant
  ---------------- ----- --------------------
  Solenoid valve      D5 `PIN_SOLENOID`
  Cradle motor        D6 `PIN_CRADLE_MOTOR`
  Compressor          D7 `PIN_COMPRESSOR`
  Water pump          D8 `PIN_PUMP`

The `setOutput()` function applies the ON/OFF logic.

The `allOutputsOff()` function switches OFF the solenoid valve, cradle
motor, compressor, and water pump. It is used when starting, stopping,
or entering a fault state.

The Arduino pins provide control signals only. External driver circuits
are required for the actual loads.

## 8. Timing Management

The firmware uses `millis()` to measure elapsed time without blocking
the main loop during normal operation.

Elapsed-time checks use the unsigned subtraction pattern:

``` cpp
if (millis() - stateTimer >= requiredTime) {
    // Advance to the next operation
}
```

This approach is used for startup, filling, freezing, rotation timeout,
LED blinking, key scanning, and debounce timing.

### Timing constants

  -----------------------------------------------------------------------------
  Constant                                          Value Purpose
  -------------------------- ---------------------------- ---------------------
  `START_DELAY`                                 60,000 ms Startup delay

  `FILL_TIME`                                   20,000 ms Pump filling period

  `NORMAL_FREEZE_TIME`                         900,000 ms Normal ice freezing
                                                          period

  `SMALL_FREEZE_TIME`                          420,000 ms Small ice freezing
                                                          period

  `ROTATION_TIMEOUT`                            60,000 ms Maximum time for one
                                                          cradle rotation

  `KEY_SCAN_INTERVAL`                               20 ms TM1650 key scan
                                                          interval

  `KEY_DEBOUNCE_TIME`                               30 ms Key debounce time

  `POSITION_DEBOUNCE_TIME`                          25 ms Position sensor
                                                          debounce time

  `LED_BLINK_INTERVAL`                             500 ms Startup LED blink
                                                          interval

  `FAULT_BLINK_INTERVAL`                           150 ms Rotation fault LED
                                                          blink interval
  -----------------------------------------------------------------------------

The `setup()` routine contains a 100 ms startup delay after initializing
I2C. This is separate from the non-blocking operating sequence.

## 9. Ice Mode Management

The `smallCubeMode` Boolean variable stores the selected ice mode.

-   `false`: Normal ice, 15-minute freezing period.
-   `true`: Small ice, 7-minute freezing period.

The `toggleCubeMode()` function changes this variable when the
controller is not in `STANDBY` or `FAULT`.

The selected duration is evaluated in `FREEZE_WAIT`. The freeze timer is
not restarted when the mode changes; the current elapsed time is
compared with the newly selected duration.

The mode variable is initialized to `false` when the Arduino starts or
resets. It is not cleared by the normal Power OFF routine.

## 10. Fault Management

All fault handling is centralized in `enterFault(byte code)`.

The function:

1.  Stores the fault code.
2.  Switches all controlled outputs OFF.
3.  Changes the state to `FAULT`.
4.  Resets the fault LED blink state and timer.
5.  Refreshes the TM1650 LED indication.
6.  Prints the fault code and description to the Serial Monitor.

  ------------------------------------------------------------------------
                    Fault code Meaning               Detection point
  ---------------------------- --------------------- ---------------------
                           `1` No water detected     End of the 20-second
                                                     filling period

                           `2` Ice bin full          After the second
                                                     cradle rotation

                           `3` Cradle rotation       Rotation has not
                               timeout               completed within 60
                                                     seconds
  ------------------------------------------------------------------------

In `FAULT`, the machine does not resume automatically. Pressing the
Power key calls `powerOff()`, clears the fault code, and returns the
controller to `STANDBY`.

## 11. Serial Diagnostics

Serial communication is initialized at **115200 baud**.

The firmware prints diagnostic messages for:

-   Controller startup
-   TM1650 initialization status
-   Raw key changes and recognized key events
-   Power ON and OFF events
-   Selected ice mode
-   State transitions
-   Compressor, motor, solenoid, and pump commands
-   Position sensor rotation phases
-   Water detection
-   Fault codes and fault descriptions
-   TM1650 LED write errors

These messages can be viewed using the Arduino IDE Serial Monitor.

## 12. Firmware Flowchart

``` mermaid
flowchart TD
    A[STANDBY] -->|Power key| B[STARTUP_DELAY]
    B -->|60 seconds elapsed| C[ROTATE_FIRST]
    C -->|Rotation complete| D[ROTATE_SECOND]
    D -->|Rotation complete| E{ICE BIN FULL?}
    E -->|Yes| F[FAULT 2]
    E -->|No| G[PUMP_FILL]
    G -->|20 seconds elapsed| H{WATER DETECTED?}
    H -->|No| I[FAULT 1]
    H -->|Yes| J[FREEZE_WAIT]
    J -->|Selected freeze time elapsed| C

    C -.->|60-second timeout| K[FAULT 3]
    D -.->|60-second timeout| K

    F -->|Power key| A
    I -->|Power key| A
    K -->|Power key| A

    B -.->|Power key| A
    C -.->|Power key| A
    D -.->|Power key| A
    G -.->|Power key| A
    J -.->|Power key| A
```

## 13. Implementation Notes and Boundaries

The following behavior is defined by the supplied firmware:

-   The ice-bin sensor is checked after the second rotation, not
    continuously.
-   The water sensor is checked during `PUMP_FILL`, not during the other
    states.
-   Water detection is latched once it has been detected during a
    filling period.
-   The pump uses a fixed 20-second filling period; it is not stopped
    early by the water sensor.
-   Each cradle rotation has its own 60-second timeout.
-   The compressor remains ON between normal production cycles. It is
    switched OFF by a stop command or a fault.
-   A Power-key press during an active state immediately switches all
    controlled outputs OFF; no cooldown sequence is implemented.
-   TM1650 LED write errors are logged but do not stop the machine or
    create a fault code.
-   The firmware does not read compressor, pump, motor, or solenoid
    feedback.
-   The firmware defines output logic levels, but does not define the
    external driver circuit, load voltage, or load current.

These are descriptions of the current firmware implementation, not a
substitute for electrical protection, hardware interlocks, or safety
validation of the finished machine.
