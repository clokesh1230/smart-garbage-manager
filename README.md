# Smart Garbage Manager System

An ESP32 smart dustbin. The lid opens automatically when a person comes near, closes after the waste is thrown, weighs the garbage, shows the weight on a display and alerts the collector on a web page when the bin is full.

## How it works
1. The HC-SR04 ultrasonic sensor detects a person closer than 30 cm and the servo opens the lid.
2. When the person moves away, the lid closes after 3 seconds.
3. After the garbage settles, the HX711 load cell measures the weight.
4. The 16x2 LCD shows the weight and the filled percentage.
5. When the weight reaches the limit, the bin is FULL: the lid stays closed, the buzzer sounds and the web page shows a red "BIN FULL" alert.
6. When the bin is emptied, the alert clears automatically.

## Components
- ESP32 development board
- HC-SR04 ultrasonic sensor (with a voltage divider on ECHO)
- SG90 servo motor (lid)
- Load cell with HX711 amplifier
- 16x2 LCD with I2C module
- Buzzer and LED

## Pin connections
| Part | ESP32 pin |
|------|-----------|
| HC-SR04 TRIG | GPIO 5 |
| HC-SR04 ECHO | GPIO 18 (through voltage divider) |
| Servo signal | GPIO 13 |
| HX711 DT | GPIO 16 |
| HX711 SCK | GPIO 17 |
| LCD SDA / SCL | GPIO 21 / GPIO 22 |
| Buzzer | GPIO 4 |
| LED | GPIO 2 |

## Libraries
ESP32Servo, HX711 (Bogdan Necula), LiquidCrystal I2C (Frank de Brabander).

## Setup
1. Enter your Wi-Fi name and password in the code.
2. Calibrate the load cell: put a known weight on it and adjust `CALIBRATION_FACTOR` until the Serial Monitor shows the correct kg.
3. Power on with the bin empty (the scale zeroes itself at start).
4. Set `FULL_WEIGHT_KG` for your bin.
5. Open the Serial Monitor at 115200 baud, note the IP address and open `http://<that IP>` on the collector's phone (same Wi-Fi).

## Future improvements
- Send an alert to the collector's phone with Telegram or SMS
- Show the bin location on a map
- Use a second ultrasonic sensor to measure fill height

## Author
Lokeshwaran C, ECE, KPR Institute of Engineering and Technology, Coimbatore
