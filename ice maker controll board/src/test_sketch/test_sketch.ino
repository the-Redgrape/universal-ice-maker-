
#include <Wire.h>

#define TM1650_CMD 0x24
#define TM1650_LED 0x34

#define PIN_ICE_FULL 2
#define PIN_WATER_FLOW 3
#define PIN_POSITION 4

#define PIN_SOLENOID 5
#define PIN_CRADLE 6
#define PIN_COMPRESSOR 7
#define PIN_PUMP 8

#define LED_POWER (1 << 4)
#define LED_SMALL_CUBE (1 << 3)
#define LED_NO_WATER (1 << 5)
#define LED_ICE_FULL (1 << 6)

const unsigned long DEBOUNCE_TIME = 30;
const unsigned long LED_INTERVAL = 500;
const unsigned long PUMP_ON_TIME = 5000;
const unsigned long PUMP_OFF_TIME = 2000;

const byte ledSequence[] = {
  LED_POWER,
  LED_SMALL_CUBE,
  LED_NO_WATER,
  LED_ICE_FULL
};

const byte ledCount = sizeof(ledSequence) / sizeof(ledSequence[0]);

struct Sensor {
  byte pin;
  bool rawState;
  bool stableState;
  unsigned long timer;
};

Sensor waterSensor;
Sensor positionSensor;
Sensor iceSensor;

byte ledIndex = 0;
bool ledOn = false;
unsigned long ledTimer = 0;

bool pumpState = true;
unsigned long pumpTimer = 0;

void writeLED(byte value) {
  Wire.beginTransmission(TM1650_LED);
  Wire.write(value);
  byte result = Wire.endTransmission();

  if (result != 0) {
    Serial.print("[I2C ERROR] LED write: ");
    Serial.println(result);
  }
}

void initializeSensor(Sensor &sensor, byte pin) {
  sensor.pin = pin;
  pinMode(pin, INPUT_PULLUP);

  sensor.rawState = digitalRead(pin);
  sensor.stableState = sensor.rawState;
  sensor.timer = millis();
}

void updateSensor(Sensor &sensor, const char* name) {
  bool currentState = digitalRead(sensor.pin);

  if (currentState != sensor.rawState) {
    sensor.rawState = currentState;
    sensor.timer = millis();
  }

  if (millis() - sensor.timer >= DEBOUNCE_TIME) {
    if (sensor.stableState != sensor.rawState) {
      sensor.stableState = sensor.rawState;

      Serial.print("[SENSOR] ");
      Serial.print(name);
      Serial.print(" : ");

      if (sensor.stableState == LOW) {
        Serial.println("ACTIVE");
      } else {
        Serial.println("INACTIVE");
      }
    }
  }
}

void updatePump() {
  unsigned long now = millis();

  if (pumpState && now - pumpTimer >= PUMP_ON_TIME) {
    pumpState = false;
    pumpTimer = now;
    digitalWrite(PIN_PUMP, LOW);
    Serial.println("[PUMP] OFF");
  }
  else if (!pumpState && now - pumpTimer >= PUMP_OFF_TIME) {
    pumpState = true;
    pumpTimer = now;
    digitalWrite(PIN_PUMP, HIGH);
    Serial.println("[PUMP] ON");
  }
}

void updateLEDs() {
  if (millis() - ledTimer < LED_INTERVAL) {
    return;
  }

  ledTimer = millis();

  if (ledOn) {
    writeLED(0);
    ledOn = false;

    ledIndex++;

    if (ledIndex >= ledCount) {
      ledIndex = 0;
    }
  } else {
    writeLED(ledSequence[ledIndex]);
    ledOn = true;
  }
}

void setup() {
  Serial.begin(115200);

  digitalWrite(PIN_SOLENOID, LOW);
  digitalWrite(PIN_CRADLE, LOW);
  digitalWrite(PIN_COMPRESSOR, LOW);
  digitalWrite(PIN_PUMP, LOW);

  pinMode(PIN_SOLENOID, OUTPUT);
  pinMode(PIN_CRADLE, OUTPUT);
  pinMode(PIN_COMPRESSOR, OUTPUT);
  pinMode(PIN_PUMP, OUTPUT);

  digitalWrite(PIN_SOLENOID, LOW);
  digitalWrite(PIN_CRADLE, HIGH);
  digitalWrite(PIN_COMPRESSOR, LOW);
  digitalWrite(PIN_PUMP, HIGH);

  initializeSensor(waterSensor, PIN_WATER_FLOW);
  initializeSensor(positionSensor, PIN_POSITION);
  initializeSensor(iceSensor, PIN_ICE_FULL);

  pumpState = true;
  pumpTimer = millis();

  Wire.begin();
  Wire.setClock(100000);

  delay(100);

  Wire.beginTransmission(TM1650_CMD);
  Wire.write(0x01);
  Wire.endTransmission();

  writeLED(0);

  Serial.println();
  Serial.println("===== ICE MAKER TEST MODE =====");
  Serial.println("[OUTPUT] WATER PUMP ON");
  Serial.println("[OUTPUT] CRADLE MOTOR ON");
  Serial.println("[OUTPUT] SOLENOID OFF");
  Serial.println("[OUTPUT] COMPRESSOR OFF");

  Serial.println("[INPUT] Initial sensor states:");

  Serial.print("Water flow: ");
  Serial.println(waterSensor.stableState == LOW ? "ACTIVE" : "INACTIVE");

  Serial.print("Cradle switch: ");
  Serial.println(positionSensor.stableState == LOW ? "PRESSED" : "RELEASED");

  Serial.print("Ice full: ");
  Serial.println(iceSensor.stableState == LOW ? "ACTIVE" : "INACTIVE");

  Serial.println("===============================");
}

void loop() {
  updatePump();

  updateSensor(waterSensor, "WATER FLOW");
  updateSensor(positionSensor, "CRADLE LIMIT SWITCH");
  updateSensor(iceSensor, "ICE BIN FULL");

  updateLEDs();
}
