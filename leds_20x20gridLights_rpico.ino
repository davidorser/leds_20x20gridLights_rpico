// 20x20 Light Grid Driver using RPICO with UDP Control and OTA Updates
//  OTA - Over the Air Firmware Updates
//         Requires Tools --> Flash Size --> >=1MB
//  UDP - Un-encrypted direct text control over TCP/IP
//         Requires Tools --> IP/BlueTooth Stack --> IPv4 Only

//  Version 1.0 - 20251126_RPICO_djoLightsGrid_v001
//  Version 2.0 - 20261121 - Known-issue fixes (see README.md Changelog):
//                credentials moved to secrets.h, hb bottom row, off-by-one
//                loops, millis() rollover, UDP command trimming, cchk
//                validation, cheapSin fix, leftover code removed.

// ToDo's -
//  * Add time on/off controls
//  * Add night and day brightness controls
//  * Test with high brightness

#include <WiFi.h>
#include <SimpleMDNS.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>
#include <Adafruit_NeoPixel.h>
#include "secrets.h"   // WIFI_SSID, WIFI_PASSWORD, OTA_PASSWORD (copy secrets.h.example)

const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;
const char* ota_dnsName = "djoLightsGrid";
const char* ota_password = OTA_PASSWORD;

WiFiUDP Udp;
const unsigned int LOCAL_PORT = 5005;
char rxBuf[1024] = "tree"; //"tree";

// Parameter 1 = number of pixels in strip
// Parameter 2 = Arduino pin number (most are valid)
// Parameter 3 = pixel type flags, add together as needed:
//   NEO_KHZ800  800 KHz bitstream (most NeoPixel products w/WS2812 LEDs)
//   NEO_KHZ400  400 KHz (classic 'v1' (not v2) FLORA pixels, WS2811 drivers)
//   NEO_GRB     Pixels are wired for GRB bitstream (most NeoPixel products)
//   NEO_RGB     Pixels are wired for RGB bitstream (v1 FLORA pixels, not v2)
//   NEO_RGBW    Pixels are wired for RGBW bitstream (NeoPixel RGBW products)

// Wiring Order and Organization of LED strips
// Just one Strip.  20x20 Pixels = 400 pixels, unknown organization and color order and protocol.
#define PIN 16   // Bottom RIGHT
#define WIDTH      20
#define HEIGHT     20
#define NUM_LEDS   (WIDTH * HEIGHT)
#define NUMPIXELS  NUM_LEDS
Adafruit_NeoPixel strip = Adafruit_NeoPixel(NUMPIXELS, PIN, NEO_RGB + NEO_KHZ800); // Unknown  

// IMPORTANT: To reduce NeoPixel burnout risk, add 1000 uF capacitor across
// pixel power leads, add 300 - 500 Ohm resistor on first pixel's data input
// and minimize distance between Arduino and first pixel.  Avoid connecting
// on a live circuit...if you must, connect GND first.

// Text color (R,G,B)
uint32_t textColor;

// Scroll speed (ms between frames)
const uint16_t FRAME_DELAY = 80;

// =====================
// 5x7 Font Definition (only needed characters)
// =====================

const uint8_t FONT_WIDTH  = 5;
const uint8_t FONT_HEIGHT = 7;

// Characters we support:
const uint8_t NUM_CHARS = 17;
const char FONT_CHARS[NUM_CHARS] PROGMEM = {
  ' ', '!', 'A', 'B', 'D', 'H', 'I', 'P', 'R', 'T', 'Y',
  'G', 'K', 'M', 'N', 'S', 'C'
};
// H*A*P*P*Y*C-H*R*I*S*T*M*A*S*

// Font bitmap: [character][row][col], 0 = off, 1 = on
// Each glyph is 5x7, drawn with row 0 at the top.
const uint8_t FONT_BITMAP[NUM_CHARS][FONT_HEIGHT][FONT_WIDTH] PROGMEM = {
  // ' ' (space)
  {
    {0,0,0,0,0},
    {0,0,0,0,0},
    {0,0,0,0,0},
    {0,0,0,0,0},
    {0,0,0,0,0},
    {0,0,0,0,0},
    {0,0,0,0,0}
  },
  // '!' 
  {
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,0,0,0},
    {0,0,1,0,0}
  },
  // 'A'
  {
    {0,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1}
  },
  // 'B'
  {
    {1,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,0}
  },
  // 'D'
  {
    {1,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,0}
  },
  // 'H'
  {
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1}
  },
  // 'I'
  {
    {1,1,1,1,1},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {1,1,1,1,1}
  },
  // 'P'
  {
    {1,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0}
  },
  // 'R'
  {
    {1,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,0},
    {1,0,1,0,0},
    {1,0,0,1,0},
    {1,0,0,0,1}
  },
  // 'T'
  {
    {1,1,1,1,1},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0}
  },
  // 'Y'
  {
    {1,0,0,0,1},
    {1,0,0,0,1},
    {0,1,0,1,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0}
  },
    // 'G'
  {
    {0,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,0},
    {1,0,1,1,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {0,1,1,1,0}
  },
  // 'K'
  {
    {1,0,0,0,1},
    {1,0,0,1,0},
    {1,0,1,0,0},
    {1,1,0,0,0},
    {1,0,1,0,0},
    {1,0,0,1,0},
    {1,0,0,0,1}
  },
  // 'M'
  {
    {1,0,0,0,1},
    {1,1,0,1,1},
    {1,0,1,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1}
  },
  // 'N'
  {
    {1,0,0,0,1},
    {1,1,0,0,1},
    {1,0,1,0,1},
    {1,0,0,1,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1}
  },
  // 'S'
  {
    {0,1,1,1,1},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {0,1,1,1,0},
    {0,0,0,0,1},
    {0,0,0,0,1},
    {1,1,1,1,0}
  },
  // 'C'
  {
    {0,1,1,1,1},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {0,1,1,1,1}
  }
};

// =====================
// Snowflake parameters
// =====================
#define MAX_FLAKES 12   // number of flakes on screen

int8_t flakeX[MAX_FLAKES];
int8_t flakeY[MAX_FLAKES];
bool   flakeActive[MAX_FLAKES];

uint32_t snowColor;

void drawFlakes() {
  // Update flake positions
  for (uint8_t i = 0; i < MAX_FLAKES; i++) {
    if (!flakeActive[i]) {
      // Random chance to spawn a new flake at the top
      if (random(0, 100) < 8) {   // ~8% chance per frame per slot
        flakeActive[i] = true;
        flakeX[i] = random(0, WIDTH);  // any column
        flakeY[i] = 0;                 // top row
      }
    } else {
      // Flake is active: move it down, with slight horizontal jitter
      int8_t newX = flakeX[i];
      int8_t newY = flakeY[i] + 1;

      // Horizontal drift: -1, 0, or +1
      int8_t dx = random(-1, 2);
      newX += dx;

      // Clamp to valid range
      if (newX < 0) newX = 0;
      if (newX >= WIDTH) newX = WIDTH - 1;

      // If it falls off the bottom, deactivate
      if (newY >= HEIGHT) {
        flakeActive[i] = false;
      } else {
        flakeX[i] = newX;
        flakeY[i] = newY;
      }
    }
  }

  // Draw all active flakes
  for (uint8_t i = 0; i < MAX_FLAKES; i++) {
    if (flakeActive[i]) {
      setPixel(flakeX[i], flakeY[i], snowColor);
    }
  }
}

// =====================
// Hardcoded Santa Hat Colors and Drawing
// =====================
uint32_t palette[4];
const uint8_t santaHat[14][14] PROGMEM = {
  {0,0,0,0,0,0,0,0,0,2,3,0,0,0},// Row 0
  {0,0,0,0,0,0,0,1,1,2,3,0,0,0},
  {0,0,0,0,0,0,0,0,1,2,3,0,0,0},
  {0,0,0,0,0,0,1,1,1,0,0,0,0,0},
  {0,0,0,0,0,1,1,1,1,1,0,0,0,0},
  {0,0,0,0,1,1,1,1,1,1,0,0,0,0},
  {0,0,0,1,1,1,1,1,1,1,0,0,0,0},
  {0,0,1,1,1,1,1,1,1,1,0,0,0,0},
  {0,1,1,1,1,1,1,1,1,1,1,0,0,0},
  {2,2,2,2,2,2,2,2,2,2,2,2,0,0},// Row 9 (brim top)
  {2,2,2,2,2,2,2,2,2,2,2,2,2,0},
  {0,0,2,2,2,2,2,2,2,2,2,2,0,0},
  {0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,0,0,0,0,0,0,0,0,0,0,0,0} // Row13
};

void drawSantaHat(int16_t x0, int16_t y0) {
  for (uint8_t y = 0; y < 14; y++) {
    for (uint8_t x = 0; x < 14; x++) {
      uint8_t idx = pgm_read_byte(&santaHat[y][x]);
      if (idx == 0) continue; // leave background as-is
      uint32_t c = palette[idx];
      setPixel(x0 + x, y0 + y, c);
    }
  }
}

const char MESSAGE[] = "HAPPY CHRISTMAS!";   // Only uses defined chars

// =====================
// Christmas Tree ("tree" command)
// =====================
// Layout (y = 0 at top):
//   rows 0-2   : gold star (pulses, occasional side sparkle)
//   rows 3-16  : three stacked green tiers, centered between columns 9 and 10
//   rows 17-18 : red pot (no brown -- it renders poorly on LEDs)
//   row  19    : snowy ground
// Snow falls behind the tree (reuses drawFlakes()), ornaments twinkle.

const uint8_t TREE_TOP_ROW = 3;
const uint8_t TREE_ROWS = 14;
// Width of each tree row (all even so the tree is symmetric about x = 9.5)
const uint8_t TREE_WIDTHS[TREE_ROWS] = {2, 4, 6, 8,   6, 8, 10, 12,   8, 10, 12, 14, 16, 18};

#define MAX_ORNAMENTS 40
uint8_t ornX[MAX_ORNAMENTS], ornY[MAX_ORNAMENTS], ornColorIdx[MAX_ORNAMENTS];
float   ornPhase[MAX_ORNAMENTS];
uint8_t numOrnaments = 0;

const uint8_t ORN_COLORS[5][3] = {
  {255,   0,   0},   // red
  {255, 170,   0},   // gold
  {  0,  80, 255},   // blue
  {255,   0, 160},   // magenta
  {255, 255, 255}    // white
};

// Scale an (r,g,b) color by k (0.0 - 1.0)
uint32_t scaledColor(uint8_t r, uint8_t g, uint8_t b, float k) {
  if (k < 0) k = 0;
  if (k > 1) k = 1;
  return strip.Color((uint8_t)(r * k), (uint8_t)(g * k), (uint8_t)(b * k));
}

// Pick ornament positions once: a scattered diagonal pattern inside the
// tree (skipping the 2-wide top row), cycling through the 5 colors, each
// with a random twinkle phase so they don't pulse in unison.
void initOrnaments() {
  numOrnaments = 0;
  for (uint8_t i = 1; i < TREE_ROWS; i++) {
    uint8_t y = TREE_TOP_ROW + i;
    uint8_t w = TREE_WIDTHS[i];
    uint8_t x0 = (WIDTH - w) / 2;
    for (uint8_t x = x0; x < x0 + w; x++) {
      if ((x * 7 + y * 5) % 9 == 0 && numOrnaments < MAX_ORNAMENTS) {
        ornX[numOrnaments] = x;
        ornY[numOrnaments] = y;
        ornColorIdx[numOrnaments] = numOrnaments % 5;
        ornPhase[numOrnaments] = random(0, 628) / 100.0;   // 0 - 2*pi
        numOrnaments++;
      }
    }
  }
}

// Draw one frame of the tree. t = frame counter (increments every FRAME_DELAY).
void drawTree(uint32_t t) {
  static bool ornamentsReady = false;
  if (!ornamentsReady) { initOrnaments(); ornamentsReady = true; }

  strip.clear();

  // Snow first so the tree, pot and ground draw over it (snow falls "behind")
  drawFlakes();

  // Snowy ground
  uint32_t ground = strip.Color(110, 130, 160);
  for (uint8_t x = 0; x < WIDTH; x++) setPixel(x, HEIGHT - 1, ground);

  // Tree body
  uint32_t green = strip.Color(0, 110, 10);
  for (uint8_t i = 0; i < TREE_ROWS; i++) {
    uint8_t w = TREE_WIDTHS[i];
    uint8_t x0 = (WIDTH - w) / 2;
    for (uint8_t x = x0; x < x0 + w; x++) setPixel(x, TREE_TOP_ROW + i, green);
  }

  // Red pot (rows 17-18, 4 wide)
  uint32_t pot = strip.Color(150, 0, 0);
  for (uint8_t x = 8; x < 12; x++) { setPixel(x, 17, pot); setPixel(x, 18, pot); }

  // Twinkling ornaments: brightness 45% - 100%
  for (uint8_t n = 0; n < numOrnaments; n++) {
    float s = sinf(t * 0.25f + ornPhase[n]);
    float k = 0.45f + 0.55f * (s > 0 ? s : 0);
    const uint8_t *c = ORN_COLORS[ornColorIdx[n]];
    setPixel(ornX[n], ornY[n], scaledColor(c[0], c[1], c[2], k));
  }

  // Pulsing star (70% - 100%) with a sparkle at the peak of each pulse
  float starWave = sinf(t * 0.3f);
  uint32_t star = scaledColor(255, 200, 0, 0.7f + 0.3f * starWave);
  const int8_t STAR_PIX[8][2] = {{9,0},{10,0},{8,1},{9,1},{10,1},{11,1},{9,2},{10,2}};
  for (uint8_t i = 0; i < 8; i++) setPixel(STAR_PIX[i][0], STAR_PIX[i][1], star);
  if (starWave > 0.9f) {
    uint32_t sparkle = strip.Color(255, 255, 200);
    setPixel(7, 1, sparkle);
    setPixel(12, 1, sparkle);
  }
}

// =====================
// Helper Functions
// =====================

// Map (x,y) to LED index for a 20x20 serpentine matrix
uint16_t XY(uint8_t x, uint8_t y) {
  if (x >= WIDTH || y >= HEIGHT) return 0;  // safety
  // Physical order:
  // Each column runs from top→bottom without zig-zag.
  //
  // LED index = column * HEIGHT + row
  return x * HEIGHT + y;
}
// OLD
// uint16_t XY(uint8_t x, uint8_t y) {
//   if (x >= WIDTH || y >= HEIGHT) return 0;  // safety

//   // Column-major, starting at upper-right (x = WIDTH-1, y = 0),
//   // going down each column, then moving left.
//   //
//   // Index 0 -> (x = WIDTH-1, y = 0)
//   // Index 1 -> (x = WIDTH-1, y = 1)
//   // ...
//   // Index HEIGHT-1 -> (x = WIDTH-1, y = HEIGHT-1)
//   // Index HEIGHT   -> (x = WIDTH-2, y = 0), etc.
//   return (WIDTH - 1 - x) * HEIGHT + y;
// }
// OLD2
// uint16_t XY(uint8_t x, uint8_t y) {
//   if (x >= WIDTH || y >= HEIGHT) return 0;  // safety
//   if (y % 2 == 0) {
//     // Even row: left to right
//     return y * WIDTH + x;
//   } else {
//     // Odd row: right to left
//     return y * WIDTH + (WIDTH - 1 - x);
//   }
// }

// Set a pixel (x,y) if it's inside the matrix
void setPixel(int16_t x, int16_t y, uint32_t color) {
  if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) return;
  strip.setPixelColor(XY(x, y), color);
}

// Find index of character in FONT_CHARS
int8_t getCharIndex(char c) {
  for (uint8_t i = 0; i < NUM_CHARS; i++) {
    if (c == (char)pgm_read_byte(&FONT_CHARS[i])) {
      return i;
    }
  }
  // Default to space if not found
  return 0;
}

// Draw a character with its top-left corner at (x0, y0)
void drawCharAt(int16_t x0, int16_t y0, char c, uint32_t color) {
  int8_t idx = getCharIndex(c);
  for (uint8_t row = 0; row < FONT_HEIGHT; row++) {
    for (uint8_t col = 0; col < FONT_WIDTH; col++) {
      uint8_t val = pgm_read_byte(&FONT_BITMAP[idx][row][col]);
      if (val) {
        setPixel(x0 + col, y0 + row, color);
      }
    }
  }
}

// Compute the total pixel width of the message (each char: 5 + 1 spacing)
int16_t messagePixelWidth(const char *msg) {
  int16_t len = 0;
  for (const char *p = msg; *p; p++) {
    len += FONT_WIDTH + 1;  // 5 pixels char + 1 pixel space
  }
  return len;
}

// Draw entire message at horizontal offset scrollX
void drawMessage(int16_t offsetX) {
  // Center vertically
  int16_t y0 = (HEIGHT - FONT_HEIGHT) / 2;

  int16_t x = offsetX;
  for (const char *p = MESSAGE; *p; p++) {
    drawCharAt(x, y0, *p, textColor);
    x += FONT_WIDTH + 1;
  }
}


// Parse exactly 3 ASCII digits (000-255) into *out. Returns false if any
// character is not a digit or the value exceeds 255.
bool parse3Digits(const char *s, uint8_t *out) {
  int v = 0;
  for (uint8_t i = 0; i < 3; i++) {
    if (s[i] < '0' || s[i] > '9') return false;
    v = v * 10 + (s[i] - '0');
  }
  if (v > 255) return false;
  *out = (uint8_t)v;
  return true;
}

uint32_t Wheel(byte WheelPos);
void setupWifi();
void udpHandler();

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("Booting");
  setupWifi();

  if (Udp.begin(LOCAL_PORT)) {
    Serial.print("UDP listening on port "); Serial.println(LOCAL_PORT);
  } else {
    Serial.println("UDP begin failed!");
  }
  
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);

  strip.begin();
  strip.setBrightness(60);
  strip.clear();
  strip.show(); // Initialize all pixels to 'off'

    // Nice warm yellow-ish color
  textColor = strip.Color(255, 180, 50);

  // Snow color (cool white / blue-ish)
  snowColor = strip.Color(180, 220, 255);

  // Initialize flakes
  for (uint8_t i = 0; i < MAX_FLAKES; i++) {
    flakeActive[i] = false;
    flakeX[i] = 0;
    flakeY[i] = 0;
  }

  // Seed RNG for randomness
  randomSeed(analogRead(A0));   // or any floating analog pin
}

void loop() {
  static int16_t scrollX = WIDTH;   // Current scroll position (in pixels)
                                    // Start scrolling from the right edge

  ArduinoOTA.handle();  // must be called each loop and at least once every ~20ms 
  udpHandler();

  static unsigned long lastFrameTime = 0; // all times in milliseconds

  // Subtraction form is rollover-safe (millis() wraps every ~49.7 days)
  if (millis() - lastFrameTime >= FRAME_DELAY) {  //if(time to act)
    lastFrameTime = millis();

    if(strcmp(rxBuf, "redgrn")==0) {
      uint32_t Cred = strip.Color(100,0,0);
      uint32_t Cgreen = strip.Color(0,100,0);
      for (uint16_t i = 0; i < NUMPIXELS; i++) {
        strip.setPixelColor(i, (i % 2 == 0) ? Cred : Cgreen);
      }

    } else if (strncmp(rxBuf, "cchk", 4)==0) {
      // "cchk" = default color; "cchkRRRGGGBBB" = custom (each 000-255).
      // Anything malformed falls back to the default color.
      uint8_t temp_red = 90, temp_grn = 5, temp_blu = 10;
      if (strlen(rxBuf) == 13) {
        uint8_t r, g, b;
        if (parse3Digits(&rxBuf[4], &r) && parse3Digits(&rxBuf[7], &g) && parse3Digits(&rxBuf[10], &b)) {
          temp_red = r; temp_grn = g; temp_blu = b;
        }
      }
      strip.fill(strip.Color(temp_red, temp_grn, temp_blu));

    } else if (strcmp(rxBuf, "hb")==0) {
      strip.clear();
      uint32_t bgB = strip.Color(60,  0, 0);   // deep cranberry
      uint32_t bgA = strip.Color(60, 20, 0);  // golden yellow

      // // t cycles 0→255
      // uint8_t t = (millis() >> 4) & 0xFF;

      // uint8_t rr = map(t, 0, 255, 180, 255);
      // uint8_t gg = map(t, 0, 255, 20, 190);
      // uint8_t bb = map(t, 0, 255, 50, 60);

      // uint32_t bg = strip.Color(rr, gg, bb);

      // fill screen: gold bands on rows 0-3 and 16-19, cranberry rows 4-15
      const int BAND = 4;
      for (int x = 0; x < WIDTH; x++) {
        for (int y = 0; y < HEIGHT; y++) {
          bool gold = (y < BAND) || (y >= HEIGHT - BAND);
          setPixel(x, y, gold ? bgA : bgB);
        }
      }

      drawMessage(scrollX);
      scrollX--;   // Move text one pixel left

      int16_t totalWidth = messagePixelWidth(MESSAGE);

      // When message has fully scrolled off the left side, reset to the right
      if (scrollX < -totalWidth) { scrollX = WIDTH; }

    } else if (strcmp(rxBuf, "loc")==0) {
      static uint16_t location = 0;
      strip.clear();
      strip.setPixelColor(location, 0, 0, 40);
      location = (location + 1) % NUMPIXELS;

    } else if (strcmp(rxBuf, "santaHat")==0) {
      palette[0] = strip.Color(0, 0, 0);         // background
      palette[1] = strip.Color(220, 10, 15);     // red
      palette[2] = strip.Color(255, 255, 255);   // white
      palette[3] = strip.Color(180, 180, 180);   // light gray (pom/brim shading)

      strip.clear();
      uint32_t Cred = strip.Color(100,0,0);
      uint32_t Cgreen = strip.Color(0,100,0);
      for (uint16_t i = 0; i < NUMPIXELS; i++) {
        strip.setPixelColor(i, (i % 4 < 2) ? Cred : Cgreen);   // 2 red, 2 green
      }
      drawSantaHat(3, 3);
      drawFlakes();

    } else if (strcmp(rxBuf, "tree")==0) {
      static uint32_t treeFrame = 0;
      drawTree(treeFrame++);

    } else {
      strip.clear();
    }

    strip.show();
  } // end if(time to act)

  //Heart Beat LED
  if(millis() % 1000 > 500) {
    digitalWrite(LED_BUILTIN, HIGH);
  } else {
    digitalWrite(LED_BUILTIN, LOW);
  }
} // end loop()


void setupWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  while (WiFi.waitForConnectResult() != WL_CONNECTED) {
    Serial.println("Connection Failed! Rebooting...");
    delay(5000);
    rp2040.restart();
  }

  // Port defaults to 2040
  // ArduinoOTA.setPort(2040);

  // Hostname defaults to pico-[ChipID]
  ArduinoOTA.setHostname(ota_dnsName);

  // No authentication by default
  ArduinoOTA.setPassword(ota_password);

  // Password can be set with it's md5 value as well
  // MD5(admin) = 21232f297a57a5a743894a0e4a801fc3
  // ArduinoOTA.setPasswordHash("21232f297a57a5a743894a0e4a801fc3");

  ArduinoOTA.onStart([]() {
    String type;
    if (ArduinoOTA.getCommand() == U_FLASH) {
      type = "sketch";
    } else {  // U_FS
      type = "filesystem";
    }

    // NOTE: if updating FS this would be the place to unmount FS using FS.end()
    Serial.println("Start updating " + type);
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) {
      Serial.println("Auth Failed");
    } else if (error == OTA_BEGIN_ERROR) {
      Serial.println("Begin Failed");
    } else if (error == OTA_CONNECT_ERROR) {
      Serial.println("Connect Failed");
    } else if (error == OTA_RECEIVE_ERROR) {
      Serial.println("Receive Failed");
    } else if (error == OTA_END_ERROR) {
      Serial.println("End Failed");
    }
  });
  ArduinoOTA.begin();
  Serial.println("Ready");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

void rainbowNF() {
  static uint16_t j=0; 
  for (uint16_t i = 0; i < NUMPIXELS; i++) {
    strip.setPixelColor(i, Wheel((i + j) & 255));
  }
  j = j + 1;
  if (j>=256) {j=0;}
}

// Triangle wave: 0 -> max -> 0 over a period of 2*max. Always 0..max.
int cheapSin(int x, int max) {
  x = x % (max*2);
  if (x < 0) x += max*2;
  if(x<=max) {
    return x;
  } else {
    return 2*max - x;
  }
}

// Input a value 0 to 255 to get a color value.
// The colours are a transition r - g - b - back to r.
uint32_t Wheel(byte WheelPos)
{
  WheelPos = 255 - WheelPos;
  if (WheelPos < 85)
  {
    return strip.Color(255 - WheelPos * 3, 0, WheelPos * 3);
  }
  if (WheelPos < 170)
  {
    WheelPos -= 85;
    return strip.Color(0, WheelPos * 3, 255 - WheelPos * 3);
  }
  WheelPos -= 170;
  return strip.Color(WheelPos * 3, 255 - WheelPos * 3, 0);
}

void udpHandler() {
  int packetSize = Udp.parsePacket();
  if (packetSize <= 0) return;

  int len = Udp.read(rxBuf, sizeof(rxBuf) - 1);
  if (len < 0) return;
  rxBuf[len] = '\0';

  // Trim leading/trailing whitespace (spaces, tabs, CR, LF) so commands sent
  // with a trailing newline (e.g. from netcat or echo) still match.
  while (len > 0 && isspace((unsigned char)rxBuf[len - 1])) rxBuf[--len] = '\0';
  int start = 0;
  while (start < len && isspace((unsigned char)rxBuf[start])) start++;
  if (start > 0) {
    memmove(rxBuf, rxBuf + start, len - start + 1);   // +1 moves the '\0'
    len -= start;
  }

  IPAddress rip = Udp.remoteIP();
  uint16_t rport = Udp.remotePort();

  Serial.print("RX "); Serial.print(packetSize);
  Serial.print("B from "); Serial.print(rip);
  Serial.print(":"); Serial.println(rport);
  Serial.print("Data: "); Serial.println(rxBuf);

  // Confirmation reply (echo with a small prefix)
  Udp.beginPacket(rip, rport);
  Udp.print("OK: ");
  Udp.write((const uint8_t*)rxBuf, len);
  Udp.endPacket();
}

