/*
* @author Hailey Tam
*/

// Libaries
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <Servo.h>


// Pins
#define TRIG_PIN 2
#define ECHO_PIN 3
#define BUZZER_PIN 17
#define SERVO_PIN 15
#define LOCK_BUTTON_PIN 16


// Constants
#define DISTANCE_THRESHOLD 30    // cm
#define ALARM_BEEP_DURATION 200  // ms
#define MAX_ATTEMPTS 3
#define LCD_ADDRESS 0x27


// Mutable correct code storage
char correctCode[5] = "1234";  // 4 chars + null

// LCD setup
LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);

// Servo setup
Servo doorServo;

// Keypad Setup
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  { '1', '2', '3', 'A' },
  { '4', '5', '6', 'B' },
  { '7', '8', '9', 'C' },
  { '*', '0', '#', 'D' }
};
byte rowPins[ROWS] = { 13, 12, 11, 10 };
byte colPins[COLS] = { 9, 8, 7, 6 };
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);


// State variables
bool isLocked = true;
bool alarmActive = false;
String enteredCode = "";
unsigned long lastButtonPress = 0;
unsigned long lastBeepTime = 0;
int failedAttempts = 0;
unsigned long lastDistanceMeasure = 0;
float distance = 0;
bool entryDelayActive = false;
unsigned long entryDelayStart = 0;

// Checks that the given String only contains numeric digits
bool isNumeric(String str) {
  for (unsigned int i = 0; i < str.length(); i++) {
    if (!isdigit(str[i])) return false;
  }
  return true;
}

// Reads the distance an object is away from the sensor
float readUltrasonic() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 30000);

  if (duration == 0) {
    Serial.println("ERROR:SENSOR");
    return -1.0;
  }

  float dist = duration * 0.034 / 2;
  if (dist > 400) return -1.0;
  return dist;
}

// Controls the door state if the door is locked/unlocked
void setLockState(bool locked) {
  isLocked = locked;
  int targetAngle = locked ? 0 : 90;
  doorServo.write(targetAngle);
  delay(500);

  if (locked) {
    digitalWrite(LED_BUILTIN, HIGH);
    Serial.println("DOOR_LOCKED");
  } else {
    digitalWrite(LED_BUILTIN, LOW);
    activateAlarm(false);
    Serial.println("DOOR_UNLOCKED");
  }
}

// Controls the buzzer alarm
void activateAlarm(bool active) {
  if (active == alarmActive) return;
  alarmActive = active;

  if (active) {
    lastBeepTime = millis();
    tone(BUZZER_PIN, 500);
    lcd.clear();
    lcd.print("PEOPLE DETECTED");
    lcd.setCursor(0, 1);
    lcd.print("ALARM ACTIVE");
    Serial.println("ALARM_TRIGGERED");
  } else {
    noTone(BUZZER_PIN);
    lcd.clear();
    lcd.print("Door Locked");
    resetPinEntry();
    Serial.println("ALARM_STOPPED");
  }
}

// Resets the Pin entry screen on the LCD
void resetPinEntry() {
  enteredCode = "";
  lcd.clear();
  lcd.print("Enter PIN: ");
  lcd.setCursor(0, 1);
  lcd.print(">");
  lcd.setCursor(1, 1);
}

// Sends the status information of the alarm system to the serial monitor
void sendStatus() {
  Serial.print("STATUS:");
  Serial.print(isLocked ? "LOCKED" : "UNLOCKED");
  Serial.print(",");
  Serial.print("DIST:");
  Serial.print(distance);
  Serial.print(",");
  Serial.print("ALARM:");
  Serial.println(alarmActive ? "ON" : "OFF");
}


void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(LOCK_BUTTON_PIN, INPUT_PULLDOWN);
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);


  Wire.begin();
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.print("LCD OK");
  delay(500);

  // Verify LCD presence
  byte error;
  Wire.beginTransmission(LCD_ADDRESS);
  error = Wire.endTransmission();
  if (error != 0) {
    Serial.println("ERROR:LCD not connected properly");
    while (1) {
      digitalWrite(LED_BUILTIN, HIGH);
      delay(200);
      digitalWrite(LED_BUILTIN, LOW);
      delay(200);
    }
  }

  doorServo.attach(SERVO_PIN);
  setLockState(true);
  lcd.clear();
  lcd.print("Door locked");
  while (keypad.getKey())
    ;
  Serial.println("READY");
}


void loop() {
  // Ultrasonic distance is checked every 200ms
  if (millis() - lastDistanceMeasure >= 200) {
    float rawDist = readUltrasonic();

    if (rawDist >= 0) distance = rawDist;
    lastDistanceMeasure = millis();

    //When a perosn is less than 30 cm away from the door, an entry delay will begin to give the user time to enter their PIN
    if (isLocked && distance < DISTANCE_THRESHOLD && distance > 2) {
      if (!alarmActive && !entryDelayActive) {
        entryDelayActive = true;
        entryDelayStart = millis();
        lcd.clear();
        lcd.print("Person Detected");
        delay(1000);
        resetPinEntry();
      }
    }
  }


  // Entry delay timeout (10 seconds after detection)
  if (entryDelayActive && (millis() - entryDelayStart >= 31000)) {
    entryDelayActive = false;
    activateAlarm(true);
  }


  // Alarm beeping (non-blocking)
  if (alarmActive && (millis() - lastBeepTime >= ALARM_BEEP_DURATION)) {
    static bool beepState = false;

    if (beepState) tone(BUZZER_PIN, 500);
    else noTone(BUZZER_PIN);
    beepState = !beepState;
    lastBeepTime = millis();
  }


  // Lock button debounce
  if (digitalRead(LOCK_BUTTON_PIN) == HIGH && millis() - lastButtonPress > 200) {
    delay(50);
    if (digitalRead(LOCK_BUTTON_PIN) == HIGH) {
      if (!isLocked) setLockState(true);
      lastButtonPress = millis();
      lcd.clear();
      lcd.print("Door locked");
    }
  }

  // Keypad handling (only when locked and in entry delay)
  char key = keypad.getKey();
  if (key && isLocked && entryDelayActive) {
    delay(50);
    if (key >= '0' && key <= '9') {
      if (enteredCode.length() < 4) {
        enteredCode += key;
        lcd.setCursor(1, 1);
        lcd.print(enteredCode);
      }
    }

    // Allows the user to verify their PIN matches the correct PIN
    else if (key == '#') {
      if (enteredCode.length() != 4) {
        lcd.clear();
        lcd.print("PIN must be");
        lcd.setCursor(0, 1);
        lcd.print("4 digits!");
        delay(1500);
        resetPinEntry();
        failedAttempts++;

        if (failedAttempts >= MAX_ATTEMPTS) {
          lcd.clear();
          lcd.print("Too many fails");
          lcd.setCursor(0, 1);
          lcd.print("Wait 5s");
          delay(5000);
          failedAttempts = 0;
          resetPinEntry();
        }
      } else if (enteredCode == correctCode) {
        entryDelayActive = false;
        setLockState(false);
        failedAttempts = 0;
        lcd.clear();
        lcd.print("Door Unlocked");
      } else {
        failedAttempts++;
        lcd.clear();
        lcd.print("Wrong PIN");
        lcd.setCursor(0, 1);
        lcd.print("Attempts: ");
        lcd.print(failedAttempts);
        delay(1500);
        resetPinEntry();
        if (failedAttempts >= MAX_ATTEMPTS) {
          lcd.clear();
          lcd.print("Too many fails");
          lcd.setCursor(0, 1);
          lcd.print("Wait 5s");
          delay(5000);
          failedAttempts = 0;
          resetPinEntry();
        }
      }
      enteredCode = "";
      while (keypad.getKey())
        ;
    } else if (key == '*') {
      enteredCode = "";
      lcd.setCursor(1, 1);
      lcd.print("    ");
      lcd.setCursor(1, 1);
      while (keypad.getKey())
        ;
    }
  }


  // Send status updates to the Serial Monitor every second
  static unsigned long lastSerialSend = 0;
  if (millis() - lastSerialSend >= 1000) {
    sendStatus();
    lastSerialSend = millis();
  }


  // Handle serial commands from Java
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();

    if (cmd.length() == 0) return;

    // Changes the PIN to unlock the door
    if (cmd.startsWith("SETPIN:")) {
      String newPin = cmd.substring(7);
      if (newPin.length() != 4) {
        Serial.println("PIN_CHANGED_FAIL");
        lcd.clear();
        lcd.print("Error: PIN length");
        lcd.setCursor(0, 1);
        lcd.print("Must be 4 digits");
        delay(2000);
        resetPinEntry();

        // Ensures that the new PIN only contains a 4-digit number
      } else if (!isNumeric(newPin)) {
        Serial.println("PIN_CHANGED_FAIL");
        lcd.clear();
        lcd.print("Error: digits only");
        delay(2000);
        resetPinEntry();
      } else {
        strcpy(correctCode, newPin.c_str());
        lcd.clear();
        lcd.print("PIN changed to");
        lcd.setCursor(0, 1);
        lcd.print(newPin);
        delay(2000);
        lcd.clear();
        lcd.print("Door Locked");
        Serial.println("PIN_CHANGED_OK");
      }
    } else if (cmd == "UNLOCK") {
      setLockState(false);
      lcd.clear();
      lcd.print("Door is unlocked");
      delay(1000);
    } else if (cmd == "LOCK") {
      setLockState(true);
      activateAlarm(false);
      lcd.clear();
      lcd.print("Door Locked");
      delay(1000);
    } else {
      Serial.println("ERROR: Unknown command");
    }
  }
}