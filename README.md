# CYD + RD-03D Radar Display

This project connects an Ai Thinker RD 03D mmWave radar module to an ESP32 2432S028R Cheap Yellow Display CYD and visualizes up to three tracked targets on a radar style screen. Touchscreen support uses the onboard XPT2046 via TFT eSPI.

The ESP32 reads RD 03D multi target frames over UART at 256000 baud, parses 30 byte packets, and displays X and Y position, velocity, and distance.

Hardware required
ESP32 2432S028R CYD
Ai Thinker RD 03D
4 jumper wires

Wiring
CYD 5V VIN to RD 03D VCC
CYD GND to RD 03D GND
CYD GPIO22 RX to RD 03D TX
CYD GPIO27 TX to RD 03D RX

Required libraries
TFT eSPI by Bodmer
Arduino core for ESP32 Espressif board package

Touchscreen
XPT2046 touch is supported via TFT eSPI. Define TOUCH_CS in TFT eSPI User Setup h with the correct pin for your CYD.

TFT eSPI configuration
TFT eSPI must be configured for the ILI9341 display and XPT2046 touch controller in User Setup h. The sketch assumes the common CYD backlight pin 21 and typical ILI9341 SPI pins. If your screen stays white or touch does not work, update your TFT eSPI User Setup h.

Windows guide for editing the config file
https://randomnerdtutorials.com/esp32-tft-touchscreen-display-2-8-ili9341-arduino/#config-file-windows-pc

Included in this repo is a reference config file you can copy from tftespi User Setup CYD 2432S028R h.

Arduino IDE upload settings
Board ESP32 Dev Module
CPU 240 MHz
Flash 4MB
Serial Monitor 115200

Notes
RD 03D UART runs on Serial2 at 256000 baud. If no targets appear, verify the UART wiring and baud rate.
