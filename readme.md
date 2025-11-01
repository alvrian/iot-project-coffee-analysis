# Coffee Quality Detection with ESP32, TCS3200, TDS, pH Sensor, and TensorFlow Lite

This project uses an **ESP32** microcontroller to measure coffee quality in real time. The system reads **TDS**, **pH**, and **color (Hue, Saturation, Value)** parameters, processes them with a **TensorFlow Lite neural network** model, and sends the results to **Blynk** and **Google Sheets** for monitoring and logging.

---

## 🚀 Features

- Reads coffee characteristics from:
  - TDS Conductivity Sensor
  - Analog pH Sensor
  - TCS3200 Color Sensor (converted to HSV)
- Runs an **on-device machine learning model** using TensorFlow Lite
- Sends real-time data to **Blynk dashboard**
- Logs historical data to **Google Sheets**
- Triggers a **Blynk Alert Event** if coffee is detected as **bad quality** for at least 5 seconds
- LED indicator:
  - **ON** = Bad coffee
  - **OFF** = Good coffee

---

## 🛠 Hardware Requirements

| Component | Description |
|---------|-------------|
| ESP32 Dev Board | Main microcontroller |
| TDS Sensor | Measures dissolved solids in coffee |
| pH Sensor | Measures acidity level |
| TCS3200 Color Sensor | Measures RGB values of liquid |
| Jumper Wires + Breadboard | Connections |

---

## ⚙️ Pin Configuration

| Sensor / Module | Pin(s) Used |
|-----------------|------------|
| TDS Sensor | GPIO 34 (Analog) |
| pH Sensor | GPIO 35 (Analog) |
| TCS3200 Color Sensor OUT | GPIO 22 |
| TCS3200 S2 | GPIO 19 |
| TCS3200 S3 | GPIO 21 |
| LED Indicator | GPIO 2 (Onboard LED) |

---

## 📦 Software Requirements

Install the following libraries in Arduino IDE:
```
Blynk
WiFi
HTTPClient
TensorFlow Lite for Microcontrollers
```

Also include your generated model:
```
coffee_model.h
```

---

## 🔧 Setup

1. Replace WiFi SSID and password:
```cpp
char ssid[] = "***";
char pass[] = "***";
```

2. Insert your **Blynk Template and Auth Token**:
```cpp
#define BLYNK_TEMPLATE_ID "YOUR_ID"
#define BLYNK_TEMPLATE_NAME "YOUR_NAME"
#define BLYNK_AUTH_TOKEN "YOUR_TOKEN"
```

3. Upload code to ESP32.

4. Open Blynk dashboard and monitor values:
   - V0 = Hue  
   - V1 = Saturation  
   - V2 = Value  
   - V3 = TDS  
   - V4 = pH  
   - V5 = Coffee Quality (1 = Good, 0 = Bad)

---

## Neural Network Model

The classifier uses **standardized input values** using mean & std dev from the training dataset.

| Feature | Mean | Std |
|--------|------|------|
| Hue | 228.48 | 74.78 |
| Saturation (%) | 17.59 | 5.50 |
| Value (%) | 30.00 | 8.60 |
| TDS | 1049.10 | 202.29 |

Output:
- **1 = Good Coffee**
- **0 = Bad Coffee**

---

## ⏱ Bad Quality Alert Logic

The system triggers a Blynk alert if coffee is detected as **bad** for more than **5 seconds continuously**:

```cpp
if (coffeeType == 0) {
  if (badQualityStartTime == 0) badQualityStartTime = millis();
  else if (!eventLogged && millis() - badQualityStartTime >= 5000) {
    Blynk.logEvent("bad_quality_alert", "Bad Coffee Quality");
    eventLogged = true;
  }
}
```

---

## 🗂 Google Sheets Logging

Data is POSTed in JSON format to your published **Apps Script Web Endpoint**:
```json
{
  "h": 240.5,
  "s": 12.5,
  "v": 30.2,
  "tds": 950,
  "ph": 5.80,
  "coffee": 1
}
```

---

## Output Example

```
TDS: 734 (OK)  H: 255 (OK)  S: 16.7% (OK)  V: 28.6% (OK)  Quality: Good ✅
```

---

