#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <HTTPClient.h>

#define BLYNK_TEMPLATE_ID "UTEMPLATE_ID" //replace with your Blynk Template ID
#define BLYNK_TEMPLATE_NAME "user_template_name" //replace with your Blynk Template Name
#define BLYNK_AUTH_TOKEN "user_auth_token" //replace with your Blynk Auth Token
#include <BlynkSimpleEsp32.h>

char ssid[] = "***"; //change based on your WiFi credentials
char pass[] = "***"; //change based on your WiFi credentials

// ------------------- SENSOR PINS -------------------
#define TDS_PIN 34
#define PH_PIN 35
#define TCS_OUT 22
#define TCS_S2 19
#define TCS_S3 21
#define LED_BUILTIN 2

// ------------------- TFLITE HEADERS -------------------
#include "coffee_model.h"
#include "tensorflow/lite/c/common.h"
#include "tensorflow/lite/schema/schema_generated.h"

#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"

#include "tensorflow/lite/micro/kernels/micro_ops.h"
// #include "tensorflow/lite/version.h"

// ------------------- TFLITE MEMORY -------------------
constexpr int kTensorArenaSize = 8 * 1024;
uint8_t tensor_arena[kTensorArenaSize];

const tflite::Model* model;
tflite::MicroMutableOpResolver<10> resolver;
tflite::MicroInterpreter* interpreter;
float* inputTensor;
float* outputTensor;

unsigned long badQualityStartTime = 0;
bool eventLogged = false;


// ------------------- SCALER VALUES (from your StandardScaler) -------------------
float feature_means[4] = {
    228.481485,
    17.58606766,
    30.00151184,
    1049.09936812
};

float feature_stds[4] = {
    74.78009361,
    5.49632163,
    8.60278255,
    202.28609846
};

// ------------------- pH Calibration Vars -------------------
float phSlope = 1.0;
float phOffset = 0.0;
bool calibrationMode = false;
float calVoltage7 = 0.0;
float calVoltage4 = 0.0;

// ------------------- SENSOR FUNCTIONS -------------------
int readTDS() {
  int adcValue = analogRead(TDS_PIN);
  float voltage = adcValue * (3.3 / 4095.0);
  float tdsValue = voltage * 500.0;
  return (int)tdsValue;
}

float readPH() {
  int adcValue = analogRead(PH_PIN);
  float voltage = adcValue * (3.3 / 4095.0);
  float ph = 7.0 - ((phOffset - voltage) / phSlope);
  return ph;
}

int readColorChannel(bool s2, bool s3) {
  digitalWrite(TCS_S2, s2);
  digitalWrite(TCS_S3, s3);
  int pulseWidth = pulseIn(TCS_OUT, LOW);
  if (pulseWidth == 0) return 0;
  return 1000000 / pulseWidth;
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

// ------------------- NN COFFEE CLASSIFIER -------------------
int classifyCoffee(float h, float s, float v, int tds, float ph) {

  // Convert S and V to same scale used during training (your df used percentages)
  s *= 100.0;
  v *= 100.0;

  float raw_input[4] = { h, s, v, (float)tds};

  // Apply StandardScaler normalization
  for (int i = 0; i < 4 ; i++) {
    inputTensor[i] = (raw_input[i] - feature_means[i]) / feature_stds[i];
  }

  interpreter->Invoke();

  float bad  = outputTensor[0];
  float good = outputTensor[1];

  Serial.print("NN → Good: ");
  Serial.print(good, 3);
  Serial.print(" | Bad: ");
  Serial.println(bad, 3);

  return (good > bad) ? 1 : 0;
}

// ------------------- SETUP -------------------
void setup() {

  Serial.begin(115200);
  pinMode(TCS_OUT, INPUT);
  pinMode(TCS_S2, OUTPUT);
  pinMode(TCS_S3, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);

  Serial.println("ESP32: Coffee Quality Detection Using Neural Network");

  model = tflite::GetModel(coffee_model_tflite);
  resolver.AddFullyConnected();
  resolver.AddRelu();
  resolver.AddSoftmax();
  interpreter = new tflite::MicroInterpreter(model, resolver, tensor_arena, kTensorArenaSize);
  interpreter->AllocateTensors();
  inputTensor = interpreter->input(0)->data.f;
  outputTensor = interpreter->output(0)->data.f;
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  // Blynk.logEvent("bad_quality_alert", String("Bad Coffee Quality"));

}


// ------------------- LOOP -------------------
void loop() {
  Blynk.run();
  static unsigned long lastRead = 0;
  if (millis() - lastRead > 2000) {
    lastRead = millis();

    // ----------------- READ SENSORS -----------------
    int tds = readTDS();
    float ph = readPH();

    int redFreq = readColorChannel(LOW, LOW);
    int blueFreq = readColorChannel(LOW, HIGH);
    int greenFreq = readColorChannel(HIGH, HIGH);

    int r = constrain(map(redFreq, 200, 20000, 0, 255), 0, 255);
    int g = constrain(map(greenFreq, 200, 20000, 0, 255), 0, 255);
    int b = constrain(map(blueFreq, 200, 20000, 0, 255), 0, 255);

    float h, s, v;
    rgb2hsv(r, g, b, h, s, v);

    int coffeeType = classifyCoffee(h, s, v, tds, ph);
    digitalWrite(LED_BUILTIN, coffeeType == 1 ? LOW : HIGH);

    float S_percent = s * 100.0;
    float V_percent = v * 100.0;

    // ----------------- BLYNK -----------------
    if (coffeeType == 0) {
      if (badQualityStartTime == 0) {
          badQualityStartTime = millis();
        } else {
          if (!eventLogged && millis() - badQualityStartTime >= 5000) {
            // Log the Blynk event
            Blynk.logEvent("bad_quality_alert", "Bad Coffee Quality");
            Serial.println("BAD QUALITY ALERT FOR 5 SECS");
            Serial.println("BAD QUALITY ALERT FOR 5 SECS");
            Serial.println("BAD QUALITY ALERT FOR 5 SECS");
            Serial.println("BAD QUALITY ALERT FOR 5 SECS");
            Serial.println("BAD QUALITY ALERT FOR 5 SECS");
            eventLogged = true; // Avoid logging repeatedly
          }
      }
    } else {
      // badQualityStartTime = 0;
      // eventLogged = false;
    }
    Blynk.virtualWrite(V0, h);
    Blynk.virtualWrite(V1, S_percent);
    Blynk.virtualWrite(V2, V_percent);
    Blynk.virtualWrite(V3, tds);
    Blynk.virtualWrite(V4, ph);
    Blynk.virtualWrite(V5, coffeeType);

    // ----------------- SERIAL -----------------
    auto passFail = [](bool cond){ return cond ? "OK" : "X"; };
    Serial.print("TDS: "); Serial.print(tds); Serial.print(" ("); Serial.print(passFail(tds >= 1003.5 && tds <= 1255.1)); Serial.print(")");
    Serial.print("\tH: "); Serial.print(h,1); Serial.print(" ("); Serial.print(passFail(h >= 224.4 && h <= 379.5)); Serial.print(")");
    Serial.print("\tS: "); Serial.print(S_percent,1); Serial.print("% ("); Serial.print(passFail(S_percent >= 12.24 && S_percent <= 24.97)); Serial.print(")");
    Serial.print("\tV: "); Serial.print(V_percent,1); Serial.print(" ("); Serial.print(passFail(V_percent >= 20.79 && V_percent <= 37.95)); Serial.print(")");
    Serial.print("\tQuality: "); Serial.println(coffeeType==1?"Good ✅":"Bad ❌");

    // ----------------- POST TO GOOGLE SHEETS -----------------
    if (WiFi.status() == WL_CONNECTED) {
      HTTPClient http;
      String url = "https://script.google.com/macros/s/AKfycbxr62FKokV5Bo0as0xGBYKapT6hs2KBbA78peF6EjLtHaHg5egYesU2h-Dwoasu7Fg/exec"; // replace
      http.begin(url);
      http.addHeader("Content-Type", "application/json");

      String jsonPayload = "{";
      jsonPayload += "\"h\":" + String(h, 1) + ",";
      jsonPayload += "\"s\":" + String(S_percent, 1) + ",";
      jsonPayload += "\"v\":" + String(V_percent, 1) + ",";
      jsonPayload += "\"tds\":" + String(tds) + ",";
      jsonPayload += "\"ph\":" + String(ph, 2) + ",";
      jsonPayload += "\"coffee\":" + String((int)coffeeType);
      jsonPayload += "}"; 

      int httpCode = http.POST(jsonPayload);
      if (httpCode > 0) Serial.println("GSheets response: " + http.getString());
      else Serial.println("Error posting to GSheets: " + String(httpCode));

      http.end();
    } else {
      Serial.println("WiFi not connected");
    }
  }
}