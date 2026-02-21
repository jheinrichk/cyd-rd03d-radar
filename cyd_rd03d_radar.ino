/*
  CYD (ESP32-2432S028R "Cheap Yellow Display") + Ai-Thinker RD-03D

  Wiring
    Power:     CYD 5V (VIN) → RD-03D VCC   |   CYD GND → RD-03D GND
    UART:      CYD GPIO22 (RX2) ← RD-03D TX|   CYD GPIO27 (TX2) → RD-03D RX

  Libraries
    TFT_eSPI by Bodmer (configured for ILI9341 + XPT2046)

  Serial
    USB Serial: 115200
    RD-03D UART: Serial2 @ 256000 8N1 on GPIO22/27
*/

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <math.h>  // lroundf

// ---------- RD-03D UART ----------
static const int RD03D_RX_PIN = 22;         // ESP32 RX  <- RD-03D TX
static const int RD03D_TX_PIN = 27;         // ESP32 TX  -> RD-03D RX
static const uint32_t RD03D_BAUD = 256000;  // Typical for RD-03D multi-target frames

// ---------- Display ----------
TFT_eSPI tft;
static const int16_t SCR_W = 320;
static const int16_t SCR_H = 240;

// Radar visualization settings
static const float   MM_PER_PIXEL = 30.0f;  // Smaller = zoom in
static const int16_t ORIGIN_X     = SCR_W / 2;
static const int16_t ORIGIN_Y     = SCR_H - 20;
static const int16_t RADAR_RADIUS = 110;

// ---------- RD-03D targets ----------
struct RD03DTarget {
  bool     valid     = false;
  int16_t  x_mm      = 0;
  int16_t  y_mm      = 0;
  int16_t  speed_cms = 0;
  uint16_t dist_mm   = 0;
};

// Optional: multi-target mode init command (may vary by firmware)
const uint8_t MULTI_TARGET_CMD[12] = {
  0xFD, 0xFC, 0xFB, 0xFA, 0x02, 0x00, 0x90, 0x00, 0x04, 0x03, 0x02, 0x01
};

// ---------- RD-03D frame parser ----------
class RD03DReader {
public:
  bool begin(HardwareSerial& s) {
    ser = &s;
    ser->begin(RD03D_BAUD, SERIAL_8N1, RD03D_RX_PIN, RD03D_TX_PIN);
    reset();
    return true;
  }

  void initMultiTarget() {
    if (!ser) return;
    ser->flush();
    ser->write(MULTI_TARGET_CMD, sizeof(MULTI_TARGET_CMD));
    delay(200);
  }

  // Call often. Returns true when a full valid frame is decoded.
  bool poll() {
    if (!ser) return false;
    while (ser->available() > 0) {
      uint8_t b = (uint8_t)ser->read();
      if (consumeByte(b)) {
        decodeFrame();
        return true;
      }
    }
    return false;
  }

  const RD03DTarget& target(uint8_t i) const { return tg[i]; }
  uint32_t getFrameCount() const { return frameCount; }

private:
  HardwareSerial* ser = nullptr;

  // Frame: AA FF 03 00 + 24 payload + 55 CC = 30 bytes
  static constexpr uint8_t FRAME_LEN = 30;
  uint8_t buf[FRAME_LEN];
  uint8_t idx = 0;

  RD03DTarget tg[3];
  uint32_t frameCount = 0;

  void reset() {
    idx = 0;
    memset(buf, 0, sizeof(buf));
  }

  static int16_t decodeSigned15(uint16_t raw) {
    // bit15 sign convention used by some RD docs: 1 positive, 0 negative
    int16_t mag = (int16_t)(raw & 0x7FFF);
    return (raw & 0x8000) ? mag : -mag;
  }

  bool consumeByte(uint8_t b) {
    // Header AA FF 03 00, fixed 30 byte frame, tail 55 CC
    switch (idx) {
      case 0:
        if (b == 0xAA) { buf[idx++] = b; }
        return false;

      case 1:
        if (b == 0xFF) { buf[idx++] = b; }
        else { idx = (b == 0xAA) ? 1 : 0; if (idx) buf[0] = 0xAA; }
        return false;

      case 2:
        if (b == 0x03) { buf[idx++] = b; }
        else { idx = 0; }
        return false;

      case 3:
        if (b == 0x00) { buf[idx++] = b; }
        else { idx = 0; }
        return false;

      default:
        buf[idx++] = b;
        if (idx >= FRAME_LEN) {
          bool ok = (buf[FRAME_LEN - 2] == 0x55) && (buf[FRAME_LEN - 1] == 0xCC);
          if (ok) frameCount++;
          idx = 0;
          return ok;
        }
        return false;
    }
  }

  void decodeFrame() {
    for (int i = 0; i < 3; i++) {
      int base = 4 + i * 8;
      uint16_t x_raw = (uint16_t)buf[base + 0] | ((uint16_t)buf[base + 1] << 8);
      uint16_t y_raw = (uint16_t)buf[base + 2] | ((uint16_t)buf[base + 3] << 8);
      uint16_t s_raw = (uint16_t)buf[base + 4] | ((uint16_t)buf[base + 5] << 8);
      uint16_t d_raw = (uint16_t)buf[base + 6] | ((uint16_t)buf[base + 7] << 8);

      RD03DTarget& t = tg[i];
      t.x_mm      = decodeSigned15(x_raw);
      t.y_mm      = decodeSigned15(y_raw);
      t.speed_cms = decodeSigned15(s_raw);
      t.dist_mm   = d_raw;

      t.valid = (d_raw != 0) || (x_raw != 0) || (y_raw != 0) || (s_raw != 0);
    }
  }
};

RD03DReader rd;

// ---------- Drawing helpers ----------
static int16_t clamp16(int32_t v, int16_t lo, int16_t hi) {
  return (v < lo) ? lo : (v > hi ? hi : (int16_t)v);
}

static void drawRadarBackground() {
  tft.fillScreen(TFT_BLACK);

  tft.drawCircle(ORIGIN_X, ORIGIN_Y, RADAR_RADIUS, TFT_DARKGREY);
  tft.drawCircle(ORIGIN_X, ORIGIN_Y, RADAR_RADIUS * 3 / 4, TFT_DARKGREY);
  tft.drawCircle(ORIGIN_X, ORIGIN_Y, RADAR_RADIUS / 2, TFT_DARKGREY);
  tft.drawCircle(ORIGIN_X, ORIGIN_Y, RADAR_RADIUS / 4, TFT_DARKGREY);

  tft.drawLine(ORIGIN_X - RADAR_RADIUS, ORIGIN_Y, ORIGIN_X + RADAR_RADIUS, ORIGIN_Y, TFT_DARKGREY);
  tft.drawLine(ORIGIN_X, ORIGIN_Y, ORIGIN_X, ORIGIN_Y - RADAR_RADIUS, TFT_DARKGREY);

  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  tft.setCursor(6, 6);
  tft.print("RD-03D Radar");

  tft.setTextSize(1);
  tft.setCursor(6, 30);
  tft.print("RX=22 TX=27 @256k");
  tft.setCursor(6, 45);
  tft.printf("Scale: %.0f mm/px", MM_PER_PIXEL);
}

static void drawTargetDot(int16_t x_mm, int16_t y_mm, uint16_t color) {
  float px = x_mm / MM_PER_PIXEL;
  float py = y_mm / MM_PER_PIXEL;

  int16_t x = ORIGIN_X + (int16_t)lroundf(px);
  int16_t y = ORIGIN_Y - (int16_t)lroundf(py);

  x = clamp16(x, 0, SCR_W - 1);
  y = clamp16(y, 0, SCR_H - 1);

  tft.fillCircle(x, y, 4, color);
  tft.drawCircle(x, y, 6, color);
}

static void clearOldDot(int16_t x_mm, int16_t y_mm) {
  float px = x_mm / MM_PER_PIXEL;
  float py = y_mm / MM_PER_PIXEL;

  int16_t x = ORIGIN_X + (int16_t)lroundf(px);
  int16_t y = ORIGIN_Y - (int16_t)lroundf(py);

  x = clamp16(x, 0, SCR_W - 1);
  y = clamp16(y, 0, SCR_H - 1);

  tft.fillCircle(x, y, 9, TFT_BLACK);
}

void setup() {
  Serial.begin(115200);
  delay(300);

  tft.init();
  tft.setRotation(1);
  drawRadarBackground();

  rd.begin(Serial2);

  // Optional: enable multi-target mode. Comment out if your module already streams.
  rd.initMultiTarget();
}

void loop() {
  static RD03DTarget prev[3];
  static uint32_t lastRedraw = 0;
  static uint32_t lastInfo = 0;

  bool gotFrame = rd.poll();

  if (millis() - lastRedraw > 7000) {
    drawRadarBackground();
    lastRedraw = millis();
    for (auto& p : prev) p.valid = false;
  }

  if (gotFrame) {
    for (int i = 0; i < 3; i++) {
      if (prev[i].valid) clearOldDot(prev[i].x_mm, prev[i].y_mm);
    }

    for (int i = 0; i < 3; i++) {
      const auto& t = rd.target(i);
      if (t.valid) {
        uint16_t c = (i == 0) ? TFT_GREEN : (i == 1 ? TFT_YELLOW : TFT_CYAN);
        drawTargetDot(t.x_mm, t.y_mm, c);
      }
      prev[i] = t;
    }
  }

  if (millis() - lastInfo > 400) {
    lastInfo = millis();

    tft.fillRect(170, 0, 150, 100, TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(1);

    int yPos = 6;
    for (int i = 0; i < 3; i++) {
      const auto& t = rd.target(i);
      tft.setCursor(180, yPos);
      tft.printf("T%d: %s", i + 1, t.valid ? "YES" : "NO");
      yPos += 12;

      if (t.valid) {
        tft.setCursor(180, yPos);
        tft.printf("x=%+5d y=%+5d", t.x_mm, t.y_mm);
        yPos += 12;

        tft.setCursor(180, yPos);
        tft.printf("v=%+5d d=%u", t.speed_cms, t.dist_mm);
        yPos += 14;
      }
    }
  }

  delay(5);
}
