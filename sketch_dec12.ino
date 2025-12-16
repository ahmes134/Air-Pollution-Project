#include <Adafruit_DotStar.h>
#include <SoftwareSerial.h>

// --- LED strip setup ---
#define NUMPIXELS 180
#define DATAPIN    6
#define CLOCKPIN   7
Adafruit_DotStar strip(NUMPIXELS, DATAPIN, CLOCKPIN, DOTSTAR_BGR);

// --- SDS011 sensor setup ---
#define RX_PIN 2   // Arduino listens here (connect to SDS011 TX)
#define TX_PIN 3   // Not used in this project
SoftwareSerial sdsSerial(RX_PIN, TX_PIN);

float pm25Smooth = 0;  // latest PM2.5 reading (raw for now)

// --- density mapping ---
#define MIN_SPARKS  10
#define MAX_SPARKS 150
#define BRIGHTNESS  80

// ---- helper: pack RGB ----
uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

// ---- map PM → traffic-light colour ----
uint32_t colorFromPM(float pm) {
  if (pm < 0) pm = 0;
  if (pm > 150) pm = 150;
  float t = pm / 150.0f;  // normalize

  uint8_t r, g, b = 0;
  if (t <= 0.5f) {
    // green → yellow (0–75 µg/m³)
    float k = t / 0.5f;
    r = (uint8_t)(255 * k);
    g = 255;
  } else {
    // yellow → red (75–150 µg/m³)
    float k = (t - 0.5f) / 0.5f;
    r = 255;
    g = (uint8_t)(255 * (1.0f - k));
  }
  return rgb(r, g, b);
}

// ---- read PM2.5 from SDS011 ----
bool readSDS011(float &pm25) {
  byte b[10];
  if (sdsSerial.available() >= 10 && sdsSerial.read() == 0xAA) {
    b[0] = 0xAA;
    for (int i = 1; i < 10; i++) b[i] = sdsSerial.read();

    if (b[1] == 0xC0 && b[9] == 0xAB) {
      uint8_t sum = 0;
      for (int i = 2; i <= 7; i++) sum += b[i];
      if (sum == b[8]) {
        int pm25raw = (b[3] << 8) | b[2];
        pm25 = pm25raw / 10.0f;
        return true;
      }
    }
  }
  return false;
}

// ---- LED painter ----
void paintWithPM(float pmVal) {
  int sparks = map((int)constrain(pmVal, 0, 150), 0, 150, MIN_SPARKS, MAX_SPARKS);

  strip.clear();
  uint32_t col = colorFromPM(pmVal);

  for (int i = 0; i < sparks; i++) {
    int idx = random(NUMPIXELS);
    strip.setPixelColor(idx, col);
  }

  strip.show();
  delay(50);
}

// -------------------------------
void setup() {
  strip.begin();
  strip.setBrightness(BRIGHTNESS);
  strip.clear();
  strip.show();

  sdsSerial.begin(9600);  // SDS011 default baud
  Serial.begin(9600);     // debug output
  randomSeed(analogRead(A0));

  Serial.println("SDS011 + LED Painter started...");
}

void loop() {
  float reading;
  if (readSDS011(reading)) {
    pm25Smooth = reading;  // keep last good reading
    Serial.print("PM2.5 = ");
    Serial.print(pm25Smooth, 1);
    Serial.println(" µg/m³");
  }

  paintWithPM(pm25Smooth);
}
