# Operating Principle

## 1. Overview

This document describes the operating sequence of the automatic ice
maker controller implemented on the Arduino Nano.

The controller operates as a state machine. It reads the TM1650 keypad,
monitors the ice-bin, water, and cradle-position sensors, and controls
the compressor, cradle motor, solenoid valve, and water pump.

The firmware supports two ice-production modes:

-   **Normal ice:** 15-minute freezing period
-   **Small ice:** 7-minute freezing period

All sensor inputs are interpreted as **Active LOW**. All actuator
control outputs are **Active HIGH**.

## 2. Standby State

After power-up or after the user stops the machine, the controller
remains in `STANDBY`.

In this state:

-   The solenoid valve is OFF.
-   The cradle motor is OFF.
-   The compressor is OFF.
-   The water pump is OFF.
-   All TM1650 LED indicators are cleared.
-   The controller continues scanning the TM1650 keypad.

Pressing the Power key starts the operating sequence.

## 3. Starting the Machine

When the Power key is pressed in `STANDBY`, the firmware:

1.  Ensures that all controlled outputs are OFF.
2.  Clears the current fault code.
3.  Clears the water-detected flag.
4.  Enters `STARTUP_DELAY`.
5.  Starts the 60-second startup timer.
6.  Starts blinking the Power indicator.

The selected ice mode is not reset when the machine starts. The mode is
initialized to normal ice when the Arduino starts or resets, and can
then be changed while the machine is operating.

## 4. Startup Delay

The controller waits for **60 seconds** before starting the
refrigeration and cradle sequence.

During this delay:

-   All controlled outputs remain OFF.
-   The Power LED blinks at an interval of approximately 500 ms.
-   The firmware continues scanning the keypad.

When the 60-second delay expires:

1.  The state changes to `ROTATE_FIRST`.
2.  The compressor output is switched ON.
3.  The first cradle rotation starts.

## 5. First Cradle Rotation

The cradle motor is switched ON.

The firmware uses the cradle-position sensor to detect a complete
rotation. The rotation sequence depends on the sensor state when
rotation starts:

-   If the sensor is already active, the controller waits for it to
    release and then become active again.
-   If the sensor is inactive, the controller first waits for the home
    position to be detected, then waits for release, and finally waits
    for the sensor to become active again.

The motor is switched OFF when the sensor returns to its active position
after the release phase.

If the rotation does not complete within **60 seconds**, the controller
enters fault code `3` (cradle rotation timeout).

When the first rotation completes:

1.  The cradle motor is switched OFF.
2.  The solenoid valve is switched ON.
3.  The state changes to `ROTATE_SECOND`.
4.  The second cradle rotation starts.

## 6. Second Cradle Rotation

The cradle motor is switched ON for the second rotation.

The solenoid valve remains ON during this rotation.

The same position-sensor sequence is used to detect completion. The
rotation must complete within 60 seconds.

When the second rotation completes:

1.  The cradle motor is switched OFF.
2.  The ice-bin sensor is checked.

### Ice-bin check

The ice-bin sensor is Active LOW:

-   **LOW:** The ice bin is full. The controller enters fault code `2`.
-   **HIGH:** The ice bin is not full. The controller proceeds to the
    water-filling stage.

The ice-bin sensor is checked after the second cradle rotation, as
implemented in the firmware.

## 7. Water Filling

If the ice bin is not full:

1.  The `waterDetected` flag is reset to `false`.
2.  The water pump is switched ON.
3.  The controller enters `PUMP_FILL`.
4.  A 20-second filling timer starts.

The water sensor is monitored throughout this 20-second period.

The water sensor is Active LOW:

-   **LOW:** Water is detected. The firmware sets `waterDetected` to
    `true`.
-   **HIGH:** Water is not detected at that instant.

Once water has been detected during the filling period, the flag remains
true for the rest of that filling stage. The sensor does not have to
remain active for the entire 20 seconds.

When the 20-second timer expires:

1.  The water pump is switched OFF.
2.  If water has not been detected at any time during the filling
    period, the controller enters fault code `1`.
3.  If water has been detected, the solenoid valve is switched OFF and
    the controller enters `FREEZE_WAIT`.

The pump always runs for the programmed 20-second period unless the user
stops the machine or a fault is entered.

## 8. Freezing Period

After successful water filling:

-   The water pump is OFF.
-   The solenoid valve is OFF.
-   The cradle motor is OFF.
-   The compressor remains ON.
-   The controller enters `FREEZE_WAIT`.

The freezing duration depends on the selected ice mode.

  Ice mode       Freezing duration
  ------------ -------------------
  Normal ice            15 minutes
  Small ice              7 minutes

The freezing timer starts when the controller enters `FREEZE_WAIT`.

When the selected freezing time expires:

1.  The state changes to `ROTATE_FIRST`.
2.  A new ice-making cycle begins.
3.  The first cradle rotation starts.

The compressor remains ON between normal cycles. It is switched OFF when
the machine is stopped or when a fault occurs.

### Changing the ice mode

The Cube Mode key can be used while the controller is operating, but
mode changes are ignored in `STANDBY` and `FAULT`.

The firmware reads the selected mode when evaluating the freezing timer.
Therefore, changing the mode during `FREEZE_WAIT` changes the required
time threshold without restarting the freeze timer.

## 9. Repeating the Ice-Making Cycle

After the freezing period, the controller repeats the following
sequence:

1.  First cradle rotation
2.  Solenoid valve ON
3.  Second cradle rotation
4.  Ice-bin check
5.  Water filling for 20 seconds
6.  Solenoid valve OFF
7.  Selected freezing period

The sequence continues until the user presses the Power key or the
controller enters a fault state.

## 10. Fault Conditions and Responses

Whenever a fault is detected, the firmware calls the fault-handling
routine.

The routine:

-   Stores the fault code.
-   Switches OFF all controlled outputs.
-   Changes the machine state to `FAULT`.
-   Updates the TM1650 LED indication.
-   Prints the fault information to the Serial Monitor.

  ------------------------------------------------------------------------
             Fault code Fault            Detection        LED indication
                                         condition        
  --------------------- ---------------- ---------------- ----------------
                    `1` No water         Water was not    No Water LED ON
                        detected         detected at any  
                                         time during the  
                                         20-second        
                                         filling period   

                    `2` Ice bin full     Ice-bin sensor   Ice Full LED ON
                                         reads LOW after  
                                         the second       
                                         cradle rotation  

                    `3` Cradle rotation  A cradle         Selected mode
                        timeout          rotation does    LED blinks
                                         not complete     rapidly
                                         within 60        
                                         seconds          
  ------------------------------------------------------------------------

### 10.1 No Water --- Fault 1

If the water sensor has not been detected active during the filling
period, the pump is switched OFF and fault code `1` is raised.

All controlled outputs are switched OFF and the No Water LED is turned
ON.

### 10.2 Ice Bin Full --- Fault 2

If the ice-bin sensor reads LOW after the second cradle rotation, the
controller raises fault code `2`.

All controlled outputs are switched OFF and the Ice Full LED is turned
ON.

### 10.3 Cradle Rotation Timeout --- Fault 3

If the cradle-position sequence is not completed within 60 seconds, the
controller raises fault code `3`.

All controlled outputs are switched OFF. The currently selected mode
indicator blinks at the fault blink interval.

## 11. Stopping the Machine and Clearing a Fault

The Power key has the following behavior:

-   In `STANDBY`: starts the machine.
-   During an active operating state: switches all controlled outputs
    OFF and returns to `STANDBY`.
-   In `FAULT`: switches all controlled outputs OFF, clears the fault
    code, and returns to `STANDBY`.

Faults are not cleared automatically. The user must press the Power key.

The Cube Mode key is ignored in `STANDBY` and `FAULT`.

## 12. Timing Reference

  Operation                           Firmware constant              Duration
  ----------------------------------- -------------------------- ------------
  Startup delay                       `START_DELAY`                 60,000 ms
  Water filling                       `FILL_TIME`                   20,000 ms
  Normal freezing                     `NORMAL_FREEZE_TIME`         900,000 ms
  Small-ice freezing                  `SMALL_FREEZE_TIME`          420,000 ms
  Cradle rotation timeout             `ROTATION_TIMEOUT`            60,000 ms
  Key scan interval                   `KEY_SCAN_INTERVAL`               20 ms
  Key debounce                        `KEY_DEBOUNCE_TIME`               30 ms
  Position sensor debounce            `POSITION_DEBOUNCE_TIME`          25 ms
  Startup LED blink interval          `LED_BLINK_INTERVAL`             500 ms
  Rotation fault LED blink interval   `FAULT_BLINK_INTERVAL`           150 ms

The main operating sequence uses `millis()`-based timing.

## 13. Operating Flowchart

``` mermaid
flowchart TD
    A[STANDBY] -->|Power ON| B[STARTUP DELAY - 60 s]
    B --> C[COMPRESSOR ON]
    C --> D[FIRST CRADLE ROTATION]
    D -->|Rotation complete| E[SOLENOID ON]
    E --> F[SECOND CRADLE ROTATION]
    F -->|Rotation complete| G{ICE BIN FULL?}
    G -->|Yes| H[FAULT 2 - ICE BIN FULL]
    G -->|No| I[PUMP ON - 20 s]
    I --> J{WATER DETECTED DURING FILL?}
    J -->|No| K[FAULT 1 - NO WATER]
    J -->|Yes| L[PUMP OFF - SOLENOID OFF]
    L --> M[FREEZE WAIT]
    M -->|Selected time elapsed| D

    D -.->|60 s timeout| N[FAULT 3 - ROTATION TIMEOUT]
    F -.->|60 s timeout| N

    H -->|Power key| A
    K -->|Power key| A
    N -->|Power key| A
```

**Power-key behavior:** Pressing Power during any active operating state
stops the machine, switches all controlled outputs OFF, and returns it
to `STANDBY`.
