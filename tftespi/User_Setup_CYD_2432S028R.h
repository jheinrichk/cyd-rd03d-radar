// TFT_eSPI reference User_Setup for ESP32-2432S028R (CYD) ILI9341 + XPT2046
// Copy the relevant defines into your TFT_eSPI User_Setup.h
// Typical location (Windows):
// Documents\Arduino\libraries\TFT_eSPI\User_Setup.h

#define USER_SETUP_INFO "CYD_2432S028R_ILI9341_XPT2046"

#define ILI9341_DRIVER

#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST  -1

#define TFT_BL   21
#define TFT_BACKLIGHT_ON HIGH

// Touch controller chip select pin for XPT2046
// Many CYD boards use 33. If your touch does not respond, confirm the pin on your board.
#define TOUCH_CS 33

#define SPI_FREQUENCY  40000000
#define SPI_READ_FREQUENCY  20000000
#define SPI_TOUCH_FREQUENCY  2500000

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_GFXFF
#define SMOOTH_FONT
