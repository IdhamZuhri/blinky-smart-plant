#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h> 
#include <DHT.h>

// --- Hardware Definitions ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C
Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

#define DHTPIN 4
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

#define SOIL_PIN 34
#define BUTTON_PIN 13       // Touch to cycle screens
#define BUTTON_CARESS 32    // Hold to make happy
#define BUTTON_VITALS 33    // Hold to show Plant Heartbeat ECG

// --- Touch Sensitivity ---
// Custom calibrated threshold for your specific environment!
const int TOUCH_THRESHOLD = 500; 

// --- System State Variables ---
int currentScreen = 0; // 0: Eyes, 1: Plant Data, 2: Timer
bool lastButtonState = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

// --- Sensor Data Variables ---
unsigned long lastSensorReadTime = 0;
const unsigned long sensorInterval = 2000;
float temperature = 0.0;
float humidity = 0.0;
int soilMoisture = 0;

// --- Timer Variables ---
long focusTimeSeconds = 25 * 60; 
unsigned long lastTimerTick = 0;
bool isTimerRunning = false;

// --- Eye Animation Variables ---
unsigned long lastBlinkTime = 0;
unsigned long nextBlinkDelay = 3000;
bool isBlinking = false;
unsigned long animationStartTime = 0; 

void setup() {
  Serial.begin(115200);

  // Initialize DHT Sensor
  dht.begin();

  // Initialize SH1106 OLED Display
  if(!display.begin(SCREEN_ADDRESS, true)) {
    Serial.println(F("SH1106 allocation failed"));
    for(;;);
  }
  
  display.setContrast(10); // Nice safe brightness

  display.clearDisplay();
  display.display();
  readSensors();
}

void loop() {
  handleButton();
  handleSensors();
  handleTimer();
  
  display.clearDisplay();
  
  // Intercept the screen if the Vitals wire is touched
  if (touchRead(BUTTON_VITALS) < TOUCH_THRESHOLD) {
    showVitalsECG();
  } 
  else {
    // Normal screen routing
    if (currentScreen == 0) {
      showEyes();
    } else if (currentScreen == 1) {
      showPlantData();
    } else if (currentScreen == 2) {
      showTimer();
    }
  }
  
  display.display();
}

// --- Screen Switching Logic ---
void handleButton() {
  static int buttonState = HIGH; 
  
  // Convert the touch reading into a standard HIGH/LOW button state
  int reading = (touchRead(BUTTON_PIN) < TOUCH_THRESHOLD) ? LOW : HIGH;
  
  if (reading != lastButtonState) lastDebounceTime = millis(); 
  
  if ((millis() - lastDebounceTime) > debounceDelay) {
    if (reading != buttonState) {
      buttonState = reading;
      if (buttonState == LOW) {
        currentScreen++;
        if (currentScreen > 2) currentScreen = 0;
        
        // Timer Reset Logic
        if (currentScreen == 2) {
          focusTimeSeconds = 25 * 60;
          isTimerRunning = true; 
          lastTimerTick = millis(); 
        } else {
          isTimerRunning = false;
          focusTimeSeconds = 25 * 60;
        }
      }
    }
  }
  lastButtonState = reading;
}

// --- Sensor Logic ---
void handleSensors() {
  if (millis() - lastSensorReadTime >= sensorInterval) {
    readSensors();
    lastSensorReadTime = millis();
  }
}

void readSensors() {
  float tempRead = dht.readTemperature();
  float humRead = dht.readHumidity();
  if (!isnan(tempRead)) temperature = tempRead;
  if (!isnan(humRead)) humidity = humRead;
  
  // 1. Read the raw signal from the soil sensor
  int rawPercent = map(analogRead(SOIL_PIN), 0, 4095, 0, 100);
  
  // 2. FLIP AND CALIBRATE: Translate 65 (Dry) to 0%, and 34 (Wet) to 100%
  soilMoisture = map(rawPercent, 65, 34, 0, 100);
  
  // 3. CONSTRAIN: Lock the percentage so it never goes below 0% or above 100%
  soilMoisture = constrain(soilMoisture, 0, 100);
}

// --- Focus Timer Logic ---
void handleTimer() {
  if (isTimerRunning && focusTimeSeconds > 0) {
    if (millis() - lastTimerTick >= 1000) {
      focusTimeSeconds--;
      lastTimerTick = millis();
    }
  } else if (focusTimeSeconds == 0) {
    isTimerRunning = false; 
  }
}

// --- DEFAULT: Cute Face Logic with Excited Mouth ---
void showEyes() {
  unsigned long currentMillis = millis();
  
  // Check if the Caress wire is being touched
  bool isCaressed = (touchRead(BUTTON_CARESS) < TOUCH_THRESHOLD);

  // 1. Handle Autonomous Blink
  if (!isBlinking && !isCaressed && (currentMillis - lastBlinkTime > nextBlinkDelay)) {
    isBlinking = true;
    animationStartTime = currentMillis;
  }

  // Cute Face Geometry Constants
  int eyeY = 28;
  int eyeRadius = 15;
  int leftEyeX = 30;
  int rightEyeX = 98;
  int eyeFlatBottomY = 34; 

  int mouthX = 64;
  int mouthY = 44;
  int mouthRadius = 10;
  int mouthThickness = 3;

  int maxLidDrop = eyeFlatBottomY - (eyeY - eyeRadius); 
  int lidDrop = 0;

  // Calculate Blink Animation Frame
  if (isBlinking) {
    unsigned long elapsed = currentMillis - animationStartTime;
    if (elapsed < 50)       lidDrop = map(elapsed, 0, 50, 0, maxLidDrop);
    else if (elapsed < 90)  lidDrop = maxLidDrop;
    else if (elapsed < 140) lidDrop = map(elapsed, 90, 140, maxLidDrop, 0);
    else {
      isBlinking = false;
      lastBlinkTime = currentMillis;
      nextBlinkDelay = random(2000, 5000); 
    }
  }

  // --- RENDERING ---
  if (isCaressed) {
    // Draw Happy ^ ^ eyes
    display.fillCircle(leftEyeX, eyeY + 4, eyeRadius, SH110X_WHITE);
    display.fillCircle(rightEyeX, eyeY + 4, eyeRadius, SH110X_WHITE);
    // Mask the bottoms to create crescents
    display.fillCircle(leftEyeX, eyeY + 9, eyeRadius + 2, SH110X_BLACK);
    display.fillCircle(rightEyeX, eyeY + 9, eyeRadius + 2, SH110X_BLACK);

    // --- EXCITED MOUTH ---
    int excitedMouthY = 38; 
    int excitedMouthRadius = 14; 

    display.fillCircle(mouthX, excitedMouthY, excitedMouthRadius, SH110X_WHITE);
    display.fillRect(mouthX - excitedMouthRadius, 0, (excitedMouthRadius * 2) + 1, excitedMouthY, SH110X_BLACK);
  } 
  else {
    // --- Draw the Default Cute Face ---
    
    // 1. Draw Dome Eyes
    display.fillCircle(leftEyeX, eyeY, eyeRadius, SH110X_WHITE);
    display.fillCircle(rightEyeX, eyeY, eyeRadius, SH110X_WHITE);
    display.fillRect(leftEyeX - eyeRadius, eyeFlatBottomY, eyeRadius * 2 + 1, eyeRadius + 2, SH110X_BLACK);
    display.fillRect(rightEyeX - eyeRadius, eyeFlatBottomY, eyeRadius * 2 + 1, eyeRadius + 2, SH110X_BLACK);

    // 2. Draw Gentle Smile 
    display.fillCircle(mouthX, mouthY, mouthRadius, SH110X_WHITE);
    display.fillCircle(mouthX, mouthY - mouthThickness, mouthRadius, SH110X_BLACK);
    display.fillRect(mouthX - mouthRadius, 0, mouthRadius * 2 + 1, mouthY - 2, SH110X_BLACK);

    // 3. Draw Blink Eyelid 
    if (lidDrop > 0) {
      display.fillRect(leftEyeX - eyeRadius, eyeY - eyeRadius, eyeRadius * 2 + 1, lidDrop, SH110X_BLACK);
      display.fillRect(rightEyeX - eyeRadius, eyeY - eyeRadius, eyeRadius * 2 + 1, lidDrop, SH110X_BLACK);
    }
  }
}

// --- Screen 1: Plant Data ---
void showPlantData() {
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  
  display.setCursor(0, 5); display.print(F("Temp:     ")); display.print(temperature, 1); display.print(F(" C"));
  display.setCursor(0, 25); display.print(F("Humidity: ")); display.print(humidity, 1); display.print(F(" %"));
  display.setCursor(0, 45); display.print(F("Soil:     ")); display.print(soilMoisture); display.print(F(" %"));
}

// --- Screen 2: Study Timer ---
void showTimer() {
  display.setTextSize(3);
  display.setTextColor(SH110X_WHITE);
  
  int mins = focusTimeSeconds / 60;
  int secs = focusTimeSeconds % 60;
  char timeStr[6];
  sprintf(timeStr, "%02d:%02d", mins, secs);
  
  int16_t x1, y1; uint16_t w, h;
  if (focusTimeSeconds > 0) {
    display.getTextBounds(timeStr, 0, 0, &x1, &y1, &w, &h);
    display.setCursor((SCREEN_WIDTH - w) / 2, 12); display.print(timeStr);
    
    display.setTextSize(1);
    display.getTextBounds("Focus Mode", 0, 0, &x1, &y1, &w, &h);
    display.setCursor((SCREEN_WIDTH - w) / 2, 45); display.print(F("Focus Mode"));
  } else {
    display.getTextBounds("00:00", 0, 0, &x1, &y1, &w, &h);
    display.setCursor((SCREEN_WIDTH - w) / 2, 12); display.print(F("00:00"));
    
    display.setTextSize(1);
    display.getTextBounds("Time's Up!", 0, 0, &x1, &y1, &w, &h);
    display.setCursor((SCREEN_WIDTH - w) / 2, 45); display.print(F("Time's Up!"));
  }
}

// --- INTERACTIVE SCREEN: Plant Vitals ECG ---
void showVitalsECG() {
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(0, 0);
  
  // The lower the moisture, the faster the heartbeat!
  int beatPeriod;
  if (soilMoisture < 30) {
    display.print(F("STATUS: THIRSTY!"));
    beatPeriod = 400; // Fast panic heartbeat
  } else {
    display.print(F("STATUS: HYDRATED"));
    beatPeriod = 1500; 
  }

  unsigned long t = millis();
  int lastX = 0;
  int lastY = 44; 

  for (int x = 0; x < 128; x++) {
    unsigned long pixelTime = t + (x * 6); 
    int cycleTime = pixelTime % beatPeriod;
    int y = 44; 

    if (cycleTime < 20) {
      y = 44 - cycleTime; 
    } else if (cycleTime < 50) {
      y = 24 + (cycleTime - 20) * 2; 
    } else if (cycleTime < 80) {
      y = 84 - (cycleTime - 50) * 1.33; 
    } else if (cycleTime > 150 && cycleTime < 190) {
      y = 44 - sin((cycleTime - 150) * 3.1415 / 40.0) * 5;
    }
   
    if (y < 12) y = 12;
    if (y > 63) y = 63;

    if (x > 0) {
      display.drawLine(lastX, lastY, x, y, SH110X_WHITE);
    }
    lastX = x;
    lastY = y;
  }
}