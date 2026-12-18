# Hardware Documentation

## 1. System Overview

The ice maker controller is built around an **Arduino Nano**. It
monitors three digital sensor inputs, communicates with a TM1650 keypad
and LED indicator module over I2C, and controls four external loads
through digital output signals.

The hardware interface documented here follows the pin assignments and
signal definitions in the supplied firmware.

### Main Hardware Components

  Component                Role
  ------------------------ ----------------------------------------
  Arduino Nano             Main controller
  TM1650 module            Key input and LED indication
  Ice-bin sensor           Detects a full ice bin
  Water sensor             Detects water during the filling stage
  Cradle-position sensor   Provides cradle position feedback
  Solenoid valve           Controls the water valve
  Cradle motor             Rotates the ice-making cradle
  Compressor               Provides refrigeration
  Water pump               Pumps water into the ice-making system

The exact part numbers and electrical ratings of the sensors and
actuators are not defined in the firmware.

## 2. Microcontroller

-   **Board:** Arduino Nano
-   **Role:** Reads sensors and user inputs, runs the ice-making state
    machine, and controls the actuator outputs.
-   **Digital input configuration:** `INPUT_PULLUP`
-   **Digital output logic:** Active HIGH
-   **I2C interface:** Arduino `Wire` library, configured for 100 kHz

The firmware assumes the Arduino Nano pinout listed in the connection
table below. Confirm the exact Nano board variant and its electrical
limits before assembling the hardware.

## 3. Display and Keypad Module

The user interface uses a **TM1650** module connected to the Arduino
Nano through I2C.

### I2C Connections

  TM1650 signal   Arduino Nano pin
  --------------- --------------------------
  SDA             A4
  SCL             A5
  VCC             Compatible module supply
  GND             GND

The firmware configures the I2C clock to **100 kHz** using
`Wire.setClock(100000)`.

### Addresses Defined in the Firmware

  Function         Firmware constant     Address
  ---------------- ------------------- ---------
  TM1650 command   `TM1650_CMD`           `0x24`
  Key read         `TM1650_KEY`           `0x27`
  LED write        `TM1650_DIG1`          `0x34`

These are the address values used by the supplied sketch.

### Key Codes

  Key         Firmware constant     Key code
  ----------- ------------------- ----------
  Power       `KEY_POWER`             `0x4E`
  Cube mode   `KEY_CUBE_MODE`         `0x45`

### LED Indicators

  Indicator            Firmware constant     Bit
  -------------------- ------------------- -----
  Power                `LED_POWER`             4
  Small ice mode       `LED_SMALL_CUBE`        3
  No water fault       `LED_NO_WATER`          5
  Ice bin full fault   `LED_ICE_FULL`          6

The firmware writes the LED mask to the TM1650 LED address. In standby,
all indicators are cleared. During startup, the power indicator blinks.
During normal operation, the selected mode indicator is shown. No-water
and ice-bin-full faults use their respective indicators; a
cradle-rotation timeout blinks the selected mode indicator.

## 4. Sensors and Input Logic

All three sensor inputs are configured with `INPUT_PULLUP` and are
interpreted as **Active LOW**.

When a sensor is active, its input pin must be pulled to **LOW**. When
it is inactive, the internal pull-up keeps the input at **HIGH**.

  ------------------------------------------------------------------------------------------
  Sensor                  Arduino pin Firmware definition        Active state  Inactive
                                                                 (`LOW`)       state
                                                                               (`HIGH`)
  ----------------- ----------------- -------------------------- ------------- -------------
  Ice-bin sensor                   D2 `ICE_FULL_LEVEL = LOW`     Ice bin is    Ice bin is
                                                                 full          not full

  Water sensor                     D3 `WATER_ACTIVE = LOW`       Water         Water not
                                                                 detected      detected

  Cradle-position                  D4 `POSITION_PRESSED = LOW`   Position      Position
  sensor                                                         switch is     switch is
                                                                 pressed /     released
                                                                 home position 
                                                                 detected      
  ------------------------------------------------------------------------------------------

### 4.1 Ice-Bin Sensor

The ice-bin sensor is read after the second cradle rotation.

-   `LOW`: The bin is full. The controller enters fault code `2`.
-   `HIGH`: The bin is not full. The controller proceeds to the
    water-filling stage.

### 4.2 Water Sensor

The water sensor is monitored while the pump is running.

-   `LOW`: Water is detected. The firmware latches the `waterDetected`
    flag as `true`.
-   `HIGH`: Water is not detected at that instant.

At the end of the 20-second filling period, the pump is switched off. If
the firmware has not detected water at any point during that period, it
enters fault code `1`.

### 4.3 Cradle-Position Sensor

The cradle-position sensor is used to detect a complete rotation.

The firmware uses three rotation phases:

1.  `SEEK_HOME` --- wait until the home-position switch is detected, if
    the cradle did not start at home.
2.  `WAIT_RELEASE` --- wait for the position switch to release.
3.  `WAIT_RETURN` --- wait for the switch to become active again.

The motor is switched off when the switch returns to the active position
after release. If the rotation sequence does not complete within 60
seconds, the controller enters fault code `3`.

## 5. Actuator Outputs

All four actuator control outputs are configured as **Active HIGH**.

-   `HIGH`: Output command is ON.
-   `LOW`: Output command is OFF.

  --------------------------------------------------------------------------------
  Controlled          Arduino pin Firmware constant    ON level      OFF level
  device                                                             
  ------------- ----------------- -------------------- ------------- -------------
  Solenoid                     D5 `PIN_SOLENOID`       HIGH          LOW
  valve                                                              

  Cradle motor                 D6 `PIN_CRADLE_MOTOR`   HIGH          LOW

  Compressor                   D7 `PIN_COMPRESSOR`     HIGH          LOW

  Water pump                   D8 `PIN_PUMP`           HIGH          LOW
  --------------------------------------------------------------------------------

The `setOutput()` function applies the output logic, and
`allOutputsOff()` switches all four outputs off.

### Output Driver Requirements

The firmware defines the logic level at the Arduino Nano output pins. It
does **not** define the exact external driver circuit.

The compressor, cradle motor, solenoid valve, and water pump must be
connected through suitable external driver stages. Select the driver
topology and component ratings according to the actual load voltage,
current, switching requirements, and isolation requirements.

**Do not connect these loads directly to Arduino Nano GPIO pins.**

The final driver types, component part numbers, protection components,
and load power connections must be documented from the final Altium
Designer schematic.

## 6. Complete Arduino Nano Pin Assignment

  -----------------------------------------------------------------------
  Arduino Nano pin  Direction /       Connected         Signal
                    interface         component         description
  ----------------- ----------------- ----------------- -----------------
  D2                Digital input     Ice-bin sensor    Active LOW; LOW
                                                        means bin full

  D3                Digital input     Water sensor      Active LOW; LOW
                                                        means water
                                                        detected

  D4                Digital input     Cradle-position   Active LOW; LOW
                                      sensor            means switch
                                                        pressed

  D5                Digital output    Solenoid valve    Active HIGH
                                      driver            

  D6                Digital output    Cradle motor      Active HIGH
                                      driver            

  D7                Digital output    Compressor driver Active HIGH

  D8                Digital output    Water pump driver Active HIGH

  A4                I2C SDA           TM1650 SDA        I2C data

  A5                I2C SCL           TM1650 SCL        I2C clock

  5V / VCC          Power             As required by    Verify supply
                                      the selected      compatibility
                                      board and module  

  GND               Ground            Controller and    Follow the final
                                      interface         power and
                                      reference         grounding design
  -----------------------------------------------------------------------

Pins not listed above are not assigned by the supplied firmware for the
documented functions.

## 7. Signal Polarity Summary

The following polarity definitions are implemented in the firmware.

  -----------------------------------------------------------------------
  Signal group            Logic                   Meaning
  ----------------------- ----------------------- -----------------------
  Sensor inputs           **Active LOW**          `LOW` means the sensor
                                                  or switch is active

  Actuator outputs        **Active HIGH**         `HIGH` commands the
                                                  controlled output ON
  -----------------------------------------------------------------------

### Input Configuration

The firmware uses:

``` cpp
pinMode(PIN_ICE_SENSOR, INPUT_PULLUP);
pinMode(PIN_WATER_SENSOR, INPUT_PULLUP);
pinMode(PIN_POSITION, INPUT_PULLUP);
```

The sensor interface must therefore provide a valid LOW level when
active and a valid inactive level compatible with the Nano input when
inactive. A switch-to-ground or compatible open-collector/open-drain
interface can be used where appropriate to the selected sensor.

### Output Configuration

The firmware defines:

``` cpp
#define OUTPUT_ON  HIGH
#define OUTPUT_OFF LOW
```

The external driver must interpret the Nano output HIGH as the ON
command and LOW as the OFF command.

## 8. Operating Voltage and Power Distribution

The firmware defines signal polarity and pin assignments, but it does
not specify the complete power architecture.

Before final assembly, document and verify the following from the
selected hardware and final schematic:

-   Exact Arduino Nano board variant and its supply requirements
-   Controller logic voltage and permitted input voltage range
-   TM1650 module supply voltage and I2C logic compatibility
-   Supply voltage and current requirements for each sensor
-   Supply voltage and current requirements for the compressor, motor,
    solenoid valve, and pump
-   External driver topology and ratings
-   Grounding, isolation, fusing, and transient-protection arrangements

For a classic 5 V Arduino Nano, the GPIO logic HIGH is nominally 5 V.
Confirm the actual board variant before connecting any external
circuitry. Do not infer actuator supply voltage from the firmware's
HIGH/LOW output definitions.

## 9. Schematic and Assembly Documentation

The final schematic will be created and maintained in **Altium
Designer**.

Add the exported schematic and real assembly photographs to the
repository when they are available. A suggested folder structure is:

``` text
docs/
└── images/
    ├── hardware-schematic.pdf
    ├── hardware-schematic.png
    └── assembly-photo.jpg
```

Suggested documentation links (activate these after adding the
corresponding files):

-   **Electrical schematic:** `docs/images/hardware-schematic.pdf`
-   **Schematic preview:** `docs/images/hardware-schematic.png`
-   **Real assembly photograph:** `docs/images/assembly-photo.jpg`

The schematic should show the Nano connections, TM1650 interface, sensor
wiring, actuator driver stages, power rails, protection components, and
connectors.

## 10. Hardware Information Not Defined by the Firmware

The following details must be taken from the final hardware design
rather than inferred from the source code:

-   Exact sensor models and electrical output specifications
-   Exact actuator models and their voltage/current ratings
-   Relay, MOSFET, transistor, or other driver part numbers and topology
-   Power-supply ratings and distribution
-   Connector and terminal assignments
-   Fuse and protection component ratings
-   PCB layout and physical assembly details

This document records the firmware-defined hardware interface. Update
the relevant sections when the final Altium Designer schematic and
component specifications are available.
