README – Smart Door Alarm System
================================ 

This project implements an integrated hardware–software door alarm system using a Raspberry Pi Pico (or any RP2040 board), an ultrasonic sensor, a servo motor, a buzzer, a 4x4 keypad, an I2C LCD, and a Java GUI for remote monitoring and control. The system locks/unlocks a simulated door (servo angle), sounds an alarm when a person approaches too close while locked, and allows PIN-based unlocking.


PROJECT STRUCTURE
----------------- 
door-alarm-system/
├── Pico Firmware/                  # Embedded code for Pico
│   └── pico_alarm_system.ino
├── src/                  # Java GUI application
│   ├── DoorAlarmGUI.java
│   └── jSerialComm-2.11.0.jar   (download separately)
├── README.md             # This file


HARDWARE SETUP
-------------- 
Components Required:
- Raspberry Pi Pico (or Pico W) : 1
- HC-SR04 Ultrasonic sensor    : 1
- SG90 Servo motor              : 1
- Passive buzzer                : 1
- 4x4 Matrix keypad             : 1
- Push button                   : 1
- I2C LCD (16x2, address 0x27) : 1
- 10 kOhm resistor              : 1
- Breadboard & jumper wires     : as needed


Wiring Table:
Component               	 					         | Pico Pin
--------------------------------------------------------------------------------------|----------
Ultrasonic TRIG                                                                             | GP2
Ultrasonic ECHO                                                                           | GP3
Servo signal                                                                                   | GP15
Buzzer (+)                   					        | GP17
Buzzer (-)                   						        | GND
Keypad rows                					        | GP13, GP12, GP11, GP10
Keypad columns           					        | GP9, GP8, GP7, GP6
Push button (one leg)   					        | GP16
Push button (other leg) 					      | 5V
10k resistor (connected to the push button leg that has GP16)  |  GND (pull-down)
LCD SDA                                                                                     | GP4
LCD SCL                      					      | GP5
Built-in LED                   			                              | GP25 (onboard)

Power: Connect Pico to PC via USB. Servo and other components power from VBUS (5V).

A circuit diagram is included in the project report.


DEPENDENCIES & LIBRARIES
------------------------ 
Firmware (Arduino-Pico core):
- Install Arduino-Pico core via Boards Manager:
  URL: https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json

- Required libraries (install via Library Manager):
* LiquidCrystal I2C by Frank de Brabander (or LiquidCrystal_PCF8574)
* Keypad by Mark Stanley, Alexander Brevig
* Servo (built-in)

Java Application:
- Java JDK 8 or higher (download from Adoptium)
- jSerialComm library – download jSerialComm-2.11.0.jar from fazecast.github.io/jSerialComm
- No other external dependencies (Swing is built into Java).


BUILD & RUN INSTRUCTIONS
------------------------ 
Upload Firmware to Pico:
Install Arduino IDE with the Arduino-Pico core.
Open firmware/pico_alarm_system.ino.
Select board: Raspberry Pi Pico.
Compile and upload:
Hold BOOTSEL button on Pico.
Connect Pico to PC via USB.
Release BOOTSEL – the Pico appears as a mass storage drive (RPI-RP2).
Click Upload in Arduino IDE (or manually drag the generated .uf2 file to the drive).
Open Serial Monitor (115200 baud). You should see "READY" after a few seconds.
Run Java GUI:
Place jSerialComm-2.11.0.jar in the java-app/ folder.
Compile: javac -cp "jSerialComm-2.11.0.jar;." DoorAlarmGUI.java
Run: java -cp "jSerialComm-2.11.0.jar;." DoorAlarmGUI
When the GUI starts, a dropdown dialog appears listing all available serial ports. Select the port where your Pico is connected (e.g., COM5 on Windows, /dev/ttyACM0 on Linux).


HOW TO USE
---------- 
On the Pico (local operation):
Lock button (physical): Press to lock the door (servo -> 0°).
Keypad:
Enter 4-digit PIN (default 1234) and press # to unlock.
Press * to clear current entry.
After 3 wrong attempts, the system locks out for 5 seconds.
Ultrasonic: When door is locked and a person is within 30 cm, the LCD shows “Person Detected” then “Enter PIN: >”.
If no valid PIN is entered within 10 seconds, the alarm sounds. The LCD shows “PEOPLE DETECTED / ALARM ACTIVE”, the buzzer beeps, and the built‑in LED lights. The Java GUI logs “[ALARM] People detected! Alarm active.”
Alarm stops automatically when the door is unlocked (via keypad or Java command).

On the Java GUI:
The GUI shows:
Current door status (LOCKED / UNLOCKED)
Distance from ultrasonic (cm)
Alarm state (ACTIVE / OFF)
Event log
Buttons:
LOCK – remotely locks the door.
UNLOCK – remotely unlocks the door and cancels alarm.
Set PIN – changes the unlock code (must be exactly 4 digits). The new PIN is stored in RAM (lost on power cycle).


TROUBLESHOOTING
--------------- 

Problem: Pico not detected by Java
Likely Fix: Check USB cable (must support data). On Windows, use Zadig to install USB Serial (CDC) driver.

Problem: LCD shows nothing
Likely Fix: Verify I2C address (use I2C scanner sketch). Ensure SDA/SCL are connected to GP0/GP1.

Problem: Keypad not responding
Likely Fix: Check row/column pins match the code. Add while(keypad.getKey()); in setup() to flush initial keys.

Problem: Servo jitters
Likely Fix: Provide separate 5V power for servo (VBUS). Do not power from 3.3V.

Problem: Alarm beeps continuously
Likely Fix: The activateAlarm() function in early versions may conflict. Use the final code provided.

Problem: Java "Port not found"
Likely Fix: Manually set port name in setupSerial() after listing available ports (uncomment the System.out.println).


ADDITIONAL INFORMATION
----------------------
- The PIN is stored in RAM only (future improvement: EEPROM).
- The built‑in LED indicates the door lock state: ON when locked, OFF when unlocked.
- Port selection uses a dropdown dialog (avoids COM1 auto‑detection issues).
- Java logs only door state changes and alarm state changes.


AUTHORS
------- 
Yunke Chen & Hailey Tam
Project submitted as part of EECS1021 April 24, 2026


LICENSE
------- 
This project is for educational purposes only. Feel free to use and modify for learning.
