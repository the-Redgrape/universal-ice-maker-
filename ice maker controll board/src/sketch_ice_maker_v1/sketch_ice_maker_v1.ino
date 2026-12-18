
#include <Wire.h>

#define TM1650_CMD       0x24
#define TM1650_KEY       0x27
#define TM1650_DIG1      0x34

#define KEY_POWER        0x4E
#define KEY_CUBE_MODE    0x45

#define LED_POWER        (1 << 4)
#define LED_SMALL_CUBE   (1 << 3)
#define LED_NO_WATER     (1 << 5)
#define LED_ICE_FULL     (1 << 6)

#define PIN_ICE_SENSOR     2
#define PIN_WATER_SENSOR   3
#define PIN_POSITION       4

#define PIN_SOLENOID       5
#define PIN_CRADLE_MOTOR   6
#define PIN_COMPRESSOR     7
#define PIN_PUMP           8

#define OUTPUT_ON  HIGH
#define OUTPUT_OFF LOW

#define ICE_FULL_LEVEL    LOW
#define WATER_ACTIVE      LOW
#define POSITION_PRESSED  LOW

const unsigned long START_DELAY = 60000UL;
const unsigned long FILL_TIME = 30000UL;

const unsigned long NORMAL_FREEZE_TIME = 660000UL;
const unsigned long SMALL_FREEZE_TIME = 420000UL;

const unsigned long ROTATION_TIMEOUT = 60000UL;

const unsigned long KEY_SCAN_INTERVAL = 20UL;
const unsigned long KEY_DEBOUNCE_TIME = 30UL;
const unsigned long POSITION_DEBOUNCE_TIME = 25UL;

const unsigned long LED_BLINK_INTERVAL = 500UL;
const unsigned long FAULT_BLINK_INTERVAL = 150UL;

enum MachineState {
  STANDBY,
  STARTUP_DELAY,
  ROTATE_FIRST,
  ROTATE_SECOND,
  PUMP_FILL,
  FREEZE_WAIT,
  FAULT
};

enum RotationPhase {
  SEEK_HOME,
  WAIT_RELEASE,
  WAIT_RETURN
};

MachineState machineState = STANDBY;
RotationPhase rotationPhase = SEEK_HOME;

byte faultCode = 0;

byte keyCandidate = 0;
byte keyStable = 0;

bool smallCubeMode = false;
bool waterDetected = false;
bool ledBlinkState = false;

bool positionRaw = false;
bool positionStable = false;

unsigned long stateTimer = 0;
unsigned long rotationTimer = 0;
unsigned long ledTimer = 0;
unsigned long keyTimer = 0;
unsigned long positionTimer = 0;
unsigned long keyScanTimer = 0;


void setOutput(byte pin, bool state) {
  digitalWrite(pin, state ? OUTPUT_ON : OUTPUT_OFF);
}


void allOutputsOff() {
  setOutput(PIN_SOLENOID, false);
  setOutput(PIN_CRADLE_MOTOR, false);
  setOutput(PIN_COMPRESSOR, false);
  setOutput(PIN_PUMP, false);
}


void writeLEDs(byte mask) {
  Wire.beginTransmission(TM1650_DIG1);
  Wire.write(mask);

  byte result = Wire.endTransmission();

  if (result != 0) {
    Serial.print("[I2C ERROR] LED WRITE: ");
    Serial.println(result);
  }
}


byte readKey() {
  byte received = Wire.requestFrom((byte)TM1650_KEY, (byte)1);

  if (received == 1 && Wire.available()) {
    return Wire.read();
  }

  return 0xFF;
}


byte getModeLED() {
  return smallCubeMode ? LED_SMALL_CUBE : LED_POWER;
}


void refreshLEDs() {

  if (machineState == STANDBY) {
    writeLEDs(0);
    return;
  }

  if (machineState == STARTUP_DELAY) {
    writeLEDs(ledBlinkState ? LED_POWER : 0);
    return;
  }

  if (machineState == FAULT) {

    if (faultCode == 1) {
      writeLEDs(LED_NO_WATER);
    }
    else if (faultCode == 2) {
      writeLEDs(LED_ICE_FULL);
    }
    else {
      writeLEDs(ledBlinkState ? getModeLED() : 0);
    }

    return;
  }

  writeLEDs(getModeLED());
}


void enterFault(byte code) {

  faultCode = code;

  allOutputsOff();

  machineState = FAULT;

  ledBlinkState = false;
  ledTimer = millis();

  refreshLEDs();

  Serial.print("[FAULT] CODE: ");
  Serial.println(faultCode);

  if (faultCode == 1) {
    Serial.println("[FAULT] NO WATER DETECTED");
  }
  else if (faultCode == 2) {
    Serial.println("[FAULT] ICE BIN FULL");
  }
  else if (faultCode == 3) {
    Serial.println("[FAULT] CRADLE ROTATION TIMEOUT");
  }
}


void startStartup() {

  allOutputsOff();

  faultCode = 0;
  waterDetected = false;

  machineState = STARTUP_DELAY;

  stateTimer = millis();
  ledTimer = millis();

  ledBlinkState = false;

  refreshLEDs();

  Serial.println("[POWER] ON");

  Serial.println(
    smallCubeMode
    ? "[MODE] SMALL CUBE - 7 MINUTES"
    : "[MODE] NORMAL CUBE - 15 MINUTES"
  );

  Serial.println("[STATE] STARTUP DELAY - 60 SECONDS");
}


void powerOff() {

  allOutputsOff();

  machineState = STANDBY;

  faultCode = 0;
  waterDetected = false;

  refreshLEDs();

  Serial.println("[POWER] OFF");
}


void handlePowerButton() {

  if (machineState == FAULT) {
    powerOff();
    Serial.println("[FAULT] CLEARED");
    return;
  }

  if (machineState == STANDBY) {
    startStartup();
    return;
  }

  powerOff();
}


void toggleCubeMode() {

  if (machineState == STANDBY ||
      machineState == FAULT) {
    return;
  }

  smallCubeMode = !smallCubeMode;

  refreshLEDs();

  Serial.println(
    smallCubeMode
    ? "[MODE] SMALL CUBE - 7 MINUTES"
    : "[MODE] NORMAL CUBE - 15 MINUTES"
  );
}


void scanPowerButton() {

  if (millis() - keyScanTimer < KEY_SCAN_INTERVAL) {
    return;
  }

  keyScanTimer = millis();

  byte key = readKey();

  if (key == 0xFF) {
    return;
  }

  static byte lastRawKey = 0xFF;

  if (key != lastRawKey) {
    Serial.print("[KEY RAW] 0x");
    Serial.println(key, HEX);

    lastRawKey = key;
  }

  byte reading = 0;

  if (key == KEY_POWER) {
    reading = 1;
  }
  else if (key == KEY_CUBE_MODE) {
    reading = 2;
  }

  if (reading != keyCandidate) {
    keyCandidate = reading;
    keyTimer = millis();
  }

  if (millis() - keyTimer >= KEY_DEBOUNCE_TIME) {

    if (keyStable != keyCandidate) {

      keyStable = keyCandidate;

      if (keyStable == 1) {
        Serial.println("[EVENT] POWER BUTTON PRESSED");
        handlePowerButton();
      }

      else if (keyStable == 2) {
        Serial.println("[EVENT] CUBE MODE BUTTON PRESSED");
        toggleCubeMode();
      }
    }
  }
}


bool updatePositionSensor() {

  bool reading =
    (digitalRead(PIN_POSITION) == POSITION_PRESSED);

  if (reading != positionRaw) {
    positionRaw = reading;
    positionTimer = millis();
  }

  if (millis() - positionTimer >= POSITION_DEBOUNCE_TIME) {
    positionStable = positionRaw;
  }

  return positionStable;
}


void startRotation() {

  bool atHome = updatePositionSensor();

  rotationTimer = millis();

  if (atHome) {
    rotationPhase = WAIT_RELEASE;
  }
  else {
    rotationPhase = SEEK_HOME;
  }

  setOutput(PIN_CRADLE_MOTOR, true);

  Serial.println("[MOTOR] CRADLE ROTATION STARTED");
}


bool updateRotation() {

  bool pressed = updatePositionSensor();

  if (millis() - rotationTimer >= ROTATION_TIMEOUT) {
    enterFault(3);
    return false;
  }

  switch (rotationPhase) {

    case SEEK_HOME:

      if (pressed) {
        rotationPhase = WAIT_RELEASE;
        Serial.println("[ROTATION] HOME DETECTED");
      }

      break;


    case WAIT_RELEASE:

      if (!pressed) {
        rotationPhase = WAIT_RETURN;
        Serial.println("[ROTATION] SWITCH RELEASED");
      }

      break;


    case WAIT_RETURN:

      if (pressed) {

        setOutput(PIN_CRADLE_MOTOR, false);

        Serial.println("[MOTOR] CRADLE ROTATION COMPLETE");

        return true;
      }

      break;
  }

  return false;
}


void updateMachine() {

  if (machineState == STANDBY) {
    return;
  }


  if (machineState == FAULT) {

    if (faultCode == 3 &&
        millis() - ledTimer >= FAULT_BLINK_INTERVAL) {

      ledTimer = millis();

      ledBlinkState = !ledBlinkState;

      refreshLEDs();
    }

    return;
  }


  switch (machineState) {

    case STARTUP_DELAY:

      if (millis() - ledTimer >= LED_BLINK_INTERVAL) {

        ledTimer = millis();

        ledBlinkState = !ledBlinkState;

        refreshLEDs();
      }

      if (millis() - stateTimer >= START_DELAY) {

        machineState = ROTATE_FIRST;

        refreshLEDs();

        setOutput(PIN_COMPRESSOR, true);

        Serial.println("[COMPRESSOR] ON");
        Serial.println("[STATE] FIRST CRADLE ROTATION");

        startRotation();
      }

      break;


    case ROTATE_FIRST:

      if (updateRotation()) {

        setOutput(PIN_SOLENOID, true);

        Serial.println("[SOLENOID] ON");
        Serial.println("[STATE] SECOND CRADLE ROTATION");

        machineState = ROTATE_SECOND;

        startRotation();
      }

      break;


    case ROTATE_SECOND:

      if (updateRotation()) {

        if (digitalRead(PIN_ICE_SENSOR) == ICE_FULL_LEVEL) {

          enterFault(2);

          break;
        }

        Serial.println("[ICE SENSOR] BIN NOT FULL");

        waterDetected = false;

        setOutput(PIN_PUMP, true);

        machineState = PUMP_FILL;

        stateTimer = millis();

        Serial.println("[PUMP] ON");
        Serial.println("[STATE] WATER FILL - 20 SECONDS");
      }

      break;


    case PUMP_FILL:

      if (digitalRead(PIN_WATER_SENSOR) == WATER_ACTIVE) {

        if (!waterDetected) {
          Serial.println("[WATER SENSOR] FLOW DETECTED");
        }

        waterDetected = true;
      }

      if (millis() - stateTimer >= FILL_TIME) {

        setOutput(PIN_PUMP, false);

        Serial.println("[PUMP] OFF");

        if (!waterDetected) {

          enterFault(1);

          break;
        }

        setOutput(PIN_SOLENOID, false);

        machineState = FREEZE_WAIT;

        stateTimer = millis();

        Serial.println("[SOLENOID] OFF");

        Serial.println(
          smallCubeMode
          ? "[STATE] FREEZE WAIT - 7 MINUTES"
          : "[STATE] FREEZE WAIT - 15 MINUTES"
        );
      }

      break;


    case FREEZE_WAIT: {

      unsigned long selectedFreezeTime =
        smallCubeMode
        ? SMALL_FREEZE_TIME
        : NORMAL_FREEZE_TIME;

      if (millis() - stateTimer >= selectedFreezeTime) {

        machineState = ROTATE_FIRST;

        Serial.println("[STATE] NEW CYCLE");

        startRotation();
      }

      break;
    }


    default:
      break;
  }
}


void setup() {

  Serial.begin(115200);

  digitalWrite(PIN_SOLENOID, LOW);
  digitalWrite(PIN_CRADLE_MOTOR, LOW);
  digitalWrite(PIN_COMPRESSOR, LOW);
  digitalWrite(PIN_PUMP, LOW);

  pinMode(PIN_SOLENOID, OUTPUT);
  pinMode(PIN_CRADLE_MOTOR, OUTPUT);
  pinMode(PIN_COMPRESSOR, OUTPUT);
  pinMode(PIN_PUMP, OUTPUT);

  pinMode(PIN_ICE_SENSOR, INPUT_PULLUP);
  pinMode(PIN_WATER_SENSOR, INPUT_PULLUP);
  pinMode(PIN_POSITION, INPUT_PULLUP);

  allOutputsOff();

  Wire.begin();
  Wire.setClock(100000);

  delay(100);

  Wire.beginTransmission(TM1650_CMD);
  Wire.write(0x01);

  byte initResult = Wire.endTransmission();

  if (initResult == 0) {
    Serial.println("[TM1650] INITIALIZATION OK");
  }
  else {
    Serial.print("[TM1650] INITIALIZATION ERROR: ");
    Serial.println(initResult);
  }

  writeLEDs(0);

  positionRaw =
    (digitalRead(PIN_POSITION) == POSITION_PRESSED);

  positionStable = positionRaw;
  positionTimer = millis();

  Serial.println("ICE MAKER CONTROLLER READY");
}


void loop() {

  scanPowerButton();

  updateMachine();
}
