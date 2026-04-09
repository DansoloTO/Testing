#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <vector>
#include <algorithm>

// --- PARDO SPECIFIC CONFIGURATION ---
const String NODE_ID = "P:";     // Identifier for Pardo (Basak/Poblacion)
const int STAGGER_DELAY = 4000;  // 4-second delay to prevent LoRa collisions
// ------------------------------------

// Hardware Pins for LilyGo T-LoRa32 v1.6.1
#define TRIG_PIN 13
#define ECHO_PIN 12
#define OLED_SDA 21
#define OLED_SCL 22
#define OLED_RST -1
#define SCK 5
#define MISO 19
#define MOSI 27
#define SS 18
#define RST 23
#define DIO0 26
#define BAND 915E6 

Adafruit_SSD1306 display(128, 64, &Wire, OLED_RST);

// Calibration Constants
const float SENSOR_HEIGHT_CM = 200.0; // Mounted 2 meters high
const float NOISE_TOLERANCE = 5.0;    
const int STABILITY_REQUIRED = 5;     

// State Variables
float confirmedWaterLevel = 0;
float pendingWaterLevel = 0;
int confidenceCount = 0;
bool isVariable = false;

// Median Filter Function
float getMedianDistance() {
    std::vector<float> samples;
    for(int i = 0; i < 5; i++) {
        digitalWrite(TRIG_PIN, LOW);
        delayMicroseconds(2);
        digitalWrite(TRIG_PIN, HIGH);
        delayMicroseconds(10);
        digitalWrite(TRIG_PIN, LOW);
        
        long duration = pulseIn(ECHO_PIN, HIGH, 30000); 
        float d = (duration == 0) ? SENSOR_HEIGHT_CM : (duration * 0.034 / 2);
        samples.push_back(d);
        delay(30);
    }
    std::sort(samples.begin(), samples.end());
    return samples[2]; 
}

void setup() {
    Serial.begin(115200);
    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);

    // Initial stagger delay for Pardo
    delay(STAGGER_DELAY);

    Wire.begin(OLED_SDA, OLED_SCL);
    display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
    
    display.clearDisplay();
    display.setTextColor(WHITE);
    display.setTextSize(1);
    display.setCursor(0,10);
    display.println("PARDO NODE ACTIVE");
    display.display();

    SPI.begin(SCK, MISO, MOSI, SS);
    LoRa.setPins(SS, RST, DIO0);
    if (!LoRa.begin(BAND)) {
        while (1);
    }
    Serial.println("Pardo Node Initialized.");
}

void loop() {
    float currentDist = getMedianDistance();
    float currentLevel = SENSOR_HEIGHT_CM - currentDist;
    if (currentLevel < 0) currentLevel = 0;

    // Filter Logic: Check for sudden "Variables" (People/Animals)
    if (abs(currentLevel - confirmedWaterLevel) > NOISE_TOLERANCE) {
        if (abs(currentLevel - pendingWaterLevel) < NOISE_TOLERANCE) {
            confidenceCount++;
        } else {
            pendingWaterLevel = currentLevel;
            confidenceCount = 0;
        }

        if (confidenceCount < STABILITY_REQUIRED) {
            isVariable = true;
        } else {
            confirmedWaterLevel = currentLevel;
            isVariable = false;
        }
    } else {
        isVariable = false;
        confidenceCount = 0; 
    }

    // --- Send to the Tabunoc Master Node ---
    LoRa.beginPacket();
    LoRa.print(NODE_ID); 
    if (isVariable) {
        LoRa.print("VARIABLE");
    } else {
        LoRa.print(confirmedWaterLevel, 1);
    }
    LoRa.endPacket();

    // Local Feedback on Pardo's OLED
    display.clearDisplay();
    display.setCursor(0, 0);
    display.setTextSize(1);
    display.print("SITE: PARDO");
    
    if (isVariable) {
        display.setTextSize(2);
        display.setCursor(15, 25);
        display.println("VARIABLE");
    } else {
        display.setTextSize(2);
        display.setCursor(0, 30);
        display.print(confirmedWaterLevel, 1);
        display.println(" cm");
    }
    display.display();

    delay(5000); // 5-second broadcast interval
}