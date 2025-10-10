#include <Arduino.h>

// ---------- PIN DEFINITIONS ----------
#define TDS_PIN 34
#define PH_PIN 35
#define TCS_OUT 22
#define TCS_S2 19
#define TCS_S3 21
#define LED_BUILTIN 2

// ---------- GLOBAL VARIABLES ----------
float phSlope = 1.0;
float phOffset = 0.0;
bool calibrationMode = false;
float calVoltage7 = 0.0;
float calVoltage4 = 0.0;

// ---------- READ FUNCTIONS ----------
int readTDS() {
  int adcValue = analogRead(TDS_PIN);
  float voltage = adcValue * (3.3 / 4095.0);
  float tdsValue = voltage * 500.0;
  return (int)tdsValue;
}

float readPH() {
  int adcValue = analogRead(PH_PIN);
  float voltage = adcValue * (3.3 / 4095.0);

  // pH = pH7 reference - ((V7 - measured voltage)/pH_step)
  float ph = 7.0 - ((calVoltage7 - voltage) / phSlope);
  return ph;
}

// ---------- COLOR SENSOR ----------
int readColorChannel(bool s2, bool s3) {
  digitalWrite(TCS_S2, s2);
  digitalWrite(TCS_S3, s3);
  int pulseWidth = pulseIn(TCS_OUT, LOW);
  if (pulseWidth == 0) return 0;
  int freq = 1000000 / pulseWidth;
  return freq;
}

void rgb2hsv(int r, int g, int b, float &h, float &s, float &v) {
  float rf = r / 255.0, gf = g / 255.0, bf = b / 255.0;
  float cmax = max(rf, max(gf, bf));
  float cmin = min(rf, min(gf, bf));
  float diff = cmax - cmin;

  if (diff == 0) h = 0;
  else if (cmax == rf) h = fmod((60 * ((gf - bf) / diff) + 360), 360);
  else if (cmax == gf) h = fmod((60 * ((bf - rf) / diff) + 120), 360);
  else h = fmod((60 * ((rf - gf) / diff) + 240), 360);

  s = (cmax == 0) ? 0 : (diff / cmax);
  v = cmax;
}

// ---------- COFFEE CLASSIFICATION ----------
int classifyCoffee(float h, float s, float v, int tds, float ph) {
    s *= 100.0;
    v *= 100.0;

    float err = 0.15;
    float vTarget   = (19 + 20) / 2.0;       // 19.5
    float sTarget   = (7 + 11) / 2.0;        // 9
    float tdsTarget = (1130 + 1150) / 2.0;   // 1140
    float phTarget  = (7.1 + 700.2) / 2.0;     // 7.15

    float vMin   = vTarget   * (1.0 - err);
    float vMax   = vTarget   * (1.0 + err);
    float sMin   = sTarget   * (1.0 - err);
    float sMax   = sTarget   * (1.0 + err);
    float tdsMin = tdsTarget * (1.0 - err);
    float tdsMax = tdsTarget * (1.0 + err);
    float phMin  = phTarget  * (1.0 - err);
    float phMax  = phTarget  * (1.0 + err);

    // Read raw voltage from PH4502C
    int adcValue = analogRead(PH_PIN);
    float phVoltage = adcValue * (3.3 / 4095.0);

    bool ok = true;

    if (!(v >= vMin && v <= vMax)) {
        Serial.print("❌ V out of range: expected ");
        Serial.print(vMin,1);
        Serial.print(" - ");
        Serial.print(vMax,1);
        Serial.print(", target ");
        Serial.print(vTarget,1);
        Serial.print(", got ");
        Serial.println(v,1);
        ok = false;
    }

    if (!(s >= sMin && s <= sMax)) {
        Serial.print("❌ S out of range: expected ");
        Serial.print(sMin,1);
        Serial.print(" - ");
        Serial.print(sMax,1);
        Serial.print(", target ");
        Serial.print(sTarget,1);
        Serial.print(", got ");
        Serial.println(s,1);
        ok = false;
    }

    if (!(tds >= tdsMin && tds <= tdsMax)) {
        Serial.print("❌ TDS out of range: expected ");
        Serial.print(tdsMin,1);
        Serial.print(" - ");
        Serial.print(tdsMax,1);
        Serial.print(", target ");
        Serial.print(tdsTarget,1);
        Serial.print(", got ");
        Serial.println(tds);
        ok = false;
    }

    // if (!(ph >= phMin && ph <= phMax)) {
    //     Serial.print("❌ pH out of range: expected ");
    //     Serial.print(phMin,2);
    //     Serial.print(" - ");
    //     Serial.print(phMax,2);
    //     Serial.print(", target ");
    //     Serial.print(phTarget,2);
    //     Serial.print(", got voltage ");
    //     Serial.println(phVoltage,3);  // <-- raw voltage instead of pH
    //     ok = false;
    // }
    // PH4502C SENSOR FOR ACIDITY(PH) ENCOUNTERED ISSUES, HENCE IT HAS BEEN TEMPORARILY SUSPENDED UNTIL FURTHER NOTICE

    return ok ? 1 : 0; // 1 = good, 0 = bad
}




// ---------- PH CALIBRATION ----------
void calibratePH() {
  Serial.println("\n--- pH Calibration Mode ---");
  Serial.println("1️⃣ Place probe in pH 7.00 buffer, type '7' then press Enter.");
  Serial.println("2️⃣ Place probe in pH 4.00 buffer, type '4' then press Enter.");
  Serial.println("Type 'exit' to quit calibration.\n");
  calibrationMode = true;
}

void handleCalibration(String input) {
  input.trim();
  if (input == "exit") {
    calibrationMode = false;
    Serial.println("Exiting calibration mode.");
  } 
  else if (input == "7") {
    int adcValue = analogRead(PH_PIN);
    calVoltage7 = adcValue * (3.3 / 4095.0);
    Serial.print("Voltage at pH7: "); Serial.println(calVoltage7, 3);
    Serial.println("Now place probe in pH 4.00 buffer and type '4'.");
  } 
  else if (input == "4") {
    int adcValue = analogRead(PH_PIN);
    calVoltage4 = adcValue * (3.3 / 4095.0);
    Serial.print("Voltage at pH4: "); Serial.println(calVoltage4, 3);

    // Calculate slope (V/pH)
    phSlope = (calVoltage7 - calVoltage4) / (7.0 - 4.0);
    phOffset = calVoltage7;  // Reference voltage at pH7

    Serial.println("\n✅ Calibration Done!");
    Serial.print("pH step (V/pH): "); Serial.println(phSlope, 4);
    Serial.print("Reference voltage at pH7: "); Serial.println(phOffset, 3);
    calibrationMode = false;
  }
  else {
    Serial.println("Invalid input. Type '7', '4', or 'exit'.");
  }
}

// ---------- SETUP ----------
void setup() {
  Serial.begin(115200);
  pinMode(TCS_OUT, INPUT);
  pinMode(TCS_S2, OUTPUT);
  pinMode(TCS_S3, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  Serial.println("ESP32: Coffee Quality Detection");
  Serial.println("Type 'calibrate' to start pH calibration.");
}

// ---------- LOOP ----------
void loop() {
  // Handle serial input
  if (Serial.available()) {
    String input = Serial.readStringUntil('\n');
    if (input == "calibrate") calibratePH();
    else if (calibrationMode) handleCalibration(input);
  }

  if (calibrationMode) return; // Skip sensor reading while calibrating

  // Read sensors every 2 seconds
  static unsigned long lastRead = 0;
  if (millis() - lastRead > 2000) {
    lastRead = millis();

    int tds = readTDS();
    float ph = readPH();

    int redFreq = readColorChannel(LOW, LOW);
    int blueFreq = readColorChannel(LOW, HIGH);
    int greenFreq = readColorChannel(HIGH, HIGH);

    int r = map(redFreq, 200, 20000, 0, 255);
    int g = map(greenFreq, 200, 20000, 0, 255);
    int b = map(blueFreq, 200, 20000, 0, 255);

    r = constrain(r, 0, 255);
    g = constrain(g, 0, 255);
    b = constrain(b, 0, 255);

    float h, s, v;
    rgb2hsv(r, g, b, h, s, v);

    int coffeeType = classifyCoffee(h, s, v, tds, ph);
    digitalWrite(LED_BUILTIN, coffeeType == 1 ? LOW : HIGH);

    Serial.print("TDS: "); Serial.print(tds);
    // Serial.print(" ppm\tpH: "); Serial.print(ph, 2);
    Serial.print("\tH: "); Serial.print(h, 1);
    Serial.print("\tS: "); Serial.print(s * 100, 1);
    Serial.print("%\tV: "); Serial.print(v * 100, 1);
    Serial.print("\tQuality: "); Serial.println(coffeeType == 1 ? "Good ✅" : "Bad ❌");
  }
}
