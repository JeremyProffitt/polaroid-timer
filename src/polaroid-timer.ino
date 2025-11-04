/*
 * Polaroid Film Development Timer
 * Hardware: Particle Argon + Adafruit 2.4" TFT LCD (PID 3315)
 *
 * Features:
 * - Temperature-compensated development times
 * - Multiple film types (3000, BW, 108, 669, 55)
 * - Simultaneous timer management
 * - Touch interface for film selection
 */

#include "Particle.h"
#include <SPI.h>
#include <Wire.h>      // this is needed even tho we aren't using it
#include "Adafruit_GFX_RK.h"
#include "Adafruit_HX8357_RK.h"
#include "Adafruit_STMPE610_RK.h"

// System mode
SYSTEM_MODE(SEMI_AUTOMATIC);

// WiFi credentials - add your networks here
struct MyWiFiNetwork {
    const char* ssid;
    const char* password;
};

const MyWiFiNetwork wifiNetworks[] = {
    {"TitanCell", "4343151386"},
    {"ImpossibleGirl", "4343151386"}
};

const int NUM_WIFI_NETWORKS = sizeof(wifiNetworks) / sizeof(wifiNetworks[0]);

// TFT and Touch pins for Particle Argon
#define TFT_CS   D4
#define TFT_DC   D5
#define TFT_RST  -1  // Use RST pin or set to -1 and connect to board's RESET
#define STMPE_CS D3

// Color definitions
#define BLACK    0x0000
#define BLUE     0x001F
#define RED      0xF800
#define GREEN    0x07E0
#define CYAN     0x07FF
#define MAGENTA  0xF81F
#define YELLOW   0xFFE0
#define WHITE    0xFFFF
#define ORANGE   0xFD20
#define GRAY     0x8410
#define DARKGRAY 0x4208

// Initialize display and touch
Adafruit_HX8357 tft = Adafruit_HX8357(TFT_CS, TFT_DC, TFT_RST);
Adafruit_STMPE610 ts = Adafruit_STMPE610(STMPE_CS);

// Film type definitions
enum FilmType {
    FILM_FP3000 = 0,
    FILM_BW,
    FILM_FP100,
    FILM_108,
    FILM_669,
    FILM_55,
    FILM_COUNT
};

// Film data structure
struct FilmData {
    const char* name;
    uint16_t baseTime;      // Base development time in seconds at 21°C (70°F)
    float tempCoefficient;  // Seconds adjustment per degree C
    uint16_t color;         // Display color
};

// Film database with development times and temperature coefficients
const FilmData filmDatabase[FILM_COUNT] = {
    // name,     baseTime, tempCoeff, color
    {"FP-3000",  90,       -3.0,      CYAN},      // Fuji FP-3000B
    {"BW",       120,      -2.5,      WHITE},     // Impossible Project/Polaroid Originals B&W
    {"FP-100",   60,       -2.0,      GREEN},     // Fuji FP-100C
    {"108",      60,       -2.0,      YELLOW},    // Polaroid/Fuji pack film color
    {"669",      90,       -2.0,      MAGENTA},   // Polaroid pack film color
    {"55",       15,       -0.5,      ORANGE}     // Polaroid Type 55 P/N
};

// Active timer structure
struct FilmTimer {
    FilmType type;
    uint32_t startTime;     // millis() when started
    uint32_t duration;      // Total duration in seconds
    bool active;
    int16_t displayY;       // Y position for display
    uint32_t lastDisplayedTime; // Last time displayed (to prevent redrawing)
    int lastDotCount;       // Last number of dots drawn
    bool finished;          // True when timer reached 0
};

#define MAX_TIMERS 8
FilmTimer timers[MAX_TIMERS];

// Temperature sensor (using built-in or external)
double currentTemp = 26.7;  // Default to 80°F (26.7°C)
bool tempSensorConnected = false;  // Track sensor connection status
uint32_t lastTempRead = 0;
const uint32_t TEMP_READ_INTERVAL = 30000;  // Read temp every 30 seconds
const double FALLBACK_TEMP_C = 26.7;  // 80°F fallback temperature

// Touch calibration (adjust for your specific screen)
#define TS_MINX 150
#define TS_MINY 130
#define TS_MAXX 3800
#define TS_MAXY 4000

// Function prototypes
void initializeTimers();
void drawFilmSelection();
void handleTouch();
void updateTimers();
void updateTimersDisplay();
int addTimer(FilmType type);
void removeTimer(int index);
uint32_t calculateAdjustedTime(FilmType type, float temp);
void readTemperature();
String formatTime(uint32_t seconds);
void connectToWiFi();

void setup() {
    Serial.begin(115200);
    delay(1000);  // Brief wait for serial

    Serial.println("Polaroid Timer Starting...");

    // Start WiFi connection in background (non-blocking)
    WiFi.on();
    WiFi.connect(WIFI_CONNECT_SKIP_LISTEN);

    // Initialize touch controller first
    Serial.println("Initializing touchscreen...");
    if (!ts.begin()) {
        Serial.println("ERROR: Couldn't start touchscreen controller");
        while (1) {
            delay(1000);
        }
    }
    Serial.println("Touchscreen started");

    // Initialize display
    Serial.println("Initializing TFT display...");
    tft.begin();
    tft.setRotation(0);  // Portrait mode for 320x480
    tft.fillScreen(BLACK);

    // Display startup message to verify LCD is working
    tft.setCursor(30, 100);
    tft.setTextColor(WHITE);
    tft.setTextSize(2);
    tft.println("Starting...");
    delay(500);

    Serial.println("TFT display initialized");

    // Initialize timers
    initializeTimers();

    // Read initial temperature
    readTemperature();

    // Draw initial UI
    drawFilmSelection();

    Serial.println("Polaroid Timer Ready!");
}

void loop() {
    // Handle touch input
    if (ts.bufferSize()) {
        handleTouch();
    }

    // Update timers
    updateTimers();

    // Periodic temperature reading
    if (millis() - lastTempRead > TEMP_READ_INTERVAL) {
        readTemperature();
        lastTempRead = millis();
    }

    delay(50);  // Small delay to prevent excessive CPU usage
}

void initializeTimers() {
    for (int i = 0; i < MAX_TIMERS; i++) {
        timers[i].active = false;
    }
}

void drawFilmSelection() {
    tft.fillScreen(BLACK);

    // Title
    tft.setTextSize(2);
    tft.setTextColor(WHITE);
    tft.setCursor(10, 5);
    tft.println("POLAROID TIMER");

    // Temperature display in Fahrenheit
    tft.setTextSize(1);
    tft.setCursor(200, 10);
    tft.setTextColor(YELLOW);
    double tempF = currentTemp * 9.0 / 5.0 + 32.0;
    tft.print("Temp: ");
    tft.print(tempF, 1);
    tft.print("F");

    // Show red asterisk if sensor disconnected
    if (!tempSensorConnected) {
        tft.setTextColor(RED);
        tft.print(" *");
    }

    // Film type buttons in 2 rows of 3
    int buttonHeight = 50;
    int buttonWidth = 100;
    int startX = 10;
    int startY = 30;
    int spacingX = 5;
    int spacingY = 5;
    int buttonsPerRow = 3;

    for (int i = 0; i < FILM_COUNT; i++) {
        int row = i / buttonsPerRow;
        int col = i % buttonsPerRow;
        int x = startX + col * (buttonWidth + spacingX);
        int y = startY + row * (buttonHeight + spacingY);

        // Button background
        tft.fillRoundRect(x, y, buttonWidth, buttonHeight, 5, filmDatabase[i].color);
        tft.drawRoundRect(x, y, buttonWidth, buttonHeight, 5, WHITE);

        // Film name
        tft.setTextSize(2);
        tft.setTextColor(BLACK);
        tft.setCursor(x + 5, y + 5);
        tft.println(filmDatabase[i].name);

        // Development time
        uint32_t adjTime = calculateAdjustedTime((FilmType)i, currentTemp);
        tft.setTextSize(1);
        tft.setCursor(x + 5, y + 32);
        tft.print(adjTime);
        tft.print("s @ ");
        tft.print(tempF, 0);
        tft.print("F");
    }

    // Timer display area (below buttons, no title)
    int timerAreaY = startY + 2 * (buttonHeight + spacingY) + 10;
    int timerBoxHeight = tft.height() - timerAreaY - 10;  // Calculate to fit on screen
    tft.drawRect(5, timerAreaY, 310, timerBoxHeight, WHITE);

    // Draw active timers
    updateTimersDisplay();
}

void handleTouch() {
    TS_Point p = ts.getPoint();

    // For rotation 0 (portrait), map coordinates directly
    int16_t mappedX = map(p.x, TS_MINX, TS_MAXX, 0, tft.width());
    int16_t mappedY = map(p.y, TS_MINY, TS_MAXY, 0, tft.height());

    // Debug output
    Serial.print("Touch RAW: X=");
    Serial.print(p.x);
    Serial.print(", Y=");
    Serial.print(p.y);
    Serial.print(" -> Mapped: X=");
    Serial.print(mappedX);
    Serial.print(", Y=");
    Serial.println(mappedY);

    // Use mapped coordinates
    p.x = mappedX;
    p.y = mappedY;

    // Check film type buttons (2 rows of 3)
    int buttonHeight = 50;
    int buttonWidth = 100;
    int startX = 10;
    int startY = 30;
    int spacingX = 5;
    int spacingY = 5;
    int buttonsPerRow = 3;

    for (int i = 0; i < FILM_COUNT; i++) {
        int row = i / buttonsPerRow;
        int col = i % buttonsPerRow;
        int x = startX + col * (buttonWidth + spacingX);
        int y = startY + row * (buttonHeight + spacingY);

        if (p.x >= x && p.x <= x + buttonWidth &&
            p.y >= y && p.y <= y + buttonHeight) {
            // Film type selected
            Serial.print("Film button ");
            Serial.print(i);
            Serial.println(" pressed!");

            // Visual feedback - invert button colors briefly
            tft.fillRoundRect(x, y, buttonWidth, buttonHeight, 5, WHITE);
            tft.drawRoundRect(x, y, buttonWidth, buttonHeight, 5, filmDatabase[i].color);
            tft.setTextSize(2);
            tft.setTextColor(filmDatabase[i].color);
            tft.setCursor(x + 5, y + 5);
            tft.println(filmDatabase[i].name);
            delay(150);  // Brief flash

            int timerIndex = addTimer((FilmType)i);
            Serial.print("Timer index returned: ");
            Serial.println(timerIndex);

            if (timerIndex >= 0) {
                // Redraw only the button and timer area, not entire screen
                tft.fillRoundRect(x, y, buttonWidth, buttonHeight, 5, filmDatabase[i].color);
                tft.drawRoundRect(x, y, buttonWidth, buttonHeight, 5, WHITE);
                tft.setTextSize(2);
                tft.setTextColor(BLACK);
                tft.setCursor(x + 5, y + 5);
                tft.println(filmDatabase[i].name);

                double tempF = currentTemp * 9.0 / 5.0 + 32.0;
                uint32_t adjTime = calculateAdjustedTime((FilmType)i, currentTemp);
                tft.setTextSize(1);
                tft.setCursor(x + 5, y + 32);
                tft.print(adjTime);
                tft.print("s @ ");
                tft.print(tempF, 0);
                tft.print("F");

                // Just update timer display area
                updateTimersDisplay();
            }
            break;
        }
    }

    // Check timer tap to remove (timer area below buttons) - only if finished
    int timerAreaY = 30 + 2 * (50 + 5) + 10;
    int timerX = 10;
    int timerY = timerAreaY + 10;
    int timerHeight = 30;
    int timerSpacing = 5;

    int displayIndex = 0;
    for (int i = 0; i < MAX_TIMERS; i++) {
        if (timers[i].active) {
            int y = timerY + displayIndex * (timerHeight + timerSpacing);
            if (p.x >= timerX && p.x <= 305 && p.y >= y && p.y <= y + timerHeight) {
                // Only allow removal if timer is finished
                if (timers[i].finished) {
                    // Visual feedback - flash red before removing
                    tft.fillRoundRect(timerX, y, 295, timerHeight, 3, RED);
                    tft.setTextSize(2);
                    tft.setTextColor(WHITE);
                    tft.setCursor(timerX + 5, y + 8);
                    tft.print(filmDatabase[timers[i].type].name);
                    tft.print(" - REMOVED");
                    delay(300);  // Brief flash

                    removeTimer(i);
                    // Refresh only active timer area, not entire screen
                    int timerBoxY = 30 + 2 * (50 + 5) + 10;
                    int timerBoxHeight = tft.height() - timerBoxY - 10;
                    tft.fillRect(6, timerBoxY + 1, 308, timerBoxHeight - 2, BLACK);

                    // Reset state for all timers so they redraw from scratch once
                    for (int j = 0; j < MAX_TIMERS; j++) {
                        if (timers[j].active) {
                            timers[j].lastDotCount = 0;
                            // Reset finished flag so finished timers redraw once, then stop
                            if (timers[j].finished) {
                                timers[j].finished = false;
                            }
                        }
                    }

                    updateTimersDisplay();
                } else {
                    // Flash to indicate can't remove yet
                    Serial.println("Cannot remove - timer not finished!");
                }
                break;
            }
            displayIndex++;
        }
    }

    // Clear touch buffer
    while (ts.bufferSize()) {
        ts.getPoint();
    }
    delay(200);  // Debounce
}

void updateTimersDisplay() {
    // Display area for timers below buttons
    int timerAreaY = 30 + 2 * (50 + 5) + 10;
    int timerX = 10;
    int timerY = timerAreaY + 10;
    int timerWidth = 295;
    int timerHeight = 30;
    int spacing = 5;

    int displayIndex = 0;
    for (int i = 0; i < MAX_TIMERS; i++) {
        if (!timers[i].active) continue;

        uint32_t elapsed = (millis() - timers[i].startTime) / 1000;
        int32_t remaining = timers[i].duration - elapsed;

        int y = timerY + displayIndex * (timerHeight + spacing);
        uint16_t color = filmDatabase[timers[i].type].color;

        // Draw film type name (always draw on refresh)
        tft.setTextSize(2);
        tft.setTextColor(color);
        tft.setCursor(timerX + 5, y + 3);
        tft.println(filmDatabase[timers[i].type].name);

        if (remaining <= 0) {
            // Timer completed - show FINISHED once, then don't refresh
            if (!timers[i].finished) {
                timers[i].finished = true;

                // Overwrite time with black, then show FINISHED
                // Box width is 76 to end where progress bar ends (timerX + 286)
                // Progress bar: last dot at timerX + 284 + radius 2 = timerX + 286
                tft.fillRect(timerX + 210, y + 5, 76, 18, BLACK);
                tft.fillRect(timerX + 210, y + 5, 76, 18, RED);

                // Display "FINISHED"
                tft.setTextSize(1);
                tft.setTextColor(WHITE);
                tft.setCursor(timerX + 215, y + 10);
                tft.println("FINISHED");

                // Complete progress bar - redraw entire bar
                int dotCount = 285 / 6;  // Adjusted for new width
                for (int d = 0; d < dotCount; d++) {
                    tft.fillCircle(timerX + 8 + (d * 6), y + 25, 2, color);
                }
                timers[i].lastDotCount = dotCount;
            }
            // If already finished, don't redraw - prevents flickering

            displayIndex++;
            continue;
        }

        // Only update if time changed
        if (remaining != timers[i].lastDisplayedTime) {
            // Overwrite old time with black first to prevent ghosting
            tft.setTextSize(2);
            tft.setTextColor(DARKGRAY);
            tft.setCursor(timerX + 210, y + 5);
            tft.println(formatTime(timers[i].lastDisplayedTime));

            // Now draw new time in film color
            tft.setTextColor(color);
            tft.setCursor(timerX + 210, y + 5);
            tft.println(formatTime(remaining));

            timers[i].lastDisplayedTime = remaining;
        }

        // Update progress bar - only add NEW dots (unless it's a refresh)
        float progress = 1.0 - ((float)remaining / (float)timers[i].duration);
        int barWidth = (int)(285 * progress);  // Adjusted width
        int newDotCount = barWidth / 6;  // Dot every 6 pixels

        // Only draw new dots
        for (int d = timers[i].lastDotCount; d < newDotCount; d++) {
            tft.fillCircle(timerX + 8 + (d * 6), y + 25, 2, color);
        }
        timers[i].lastDotCount = newDotCount;

        displayIndex++;
        if (displayIndex >= 8) break;  // Max 8 timers visible
    }
}

void updateTimers() {
    // Update timers on main screen instead of separate view
    updateTimersDisplay();
}

int addTimer(FilmType type) {
    // Find free timer slot
    for (int i = 0; i < MAX_TIMERS; i++) {
        if (!timers[i].active) {
            timers[i].type = type;
            timers[i].startTime = millis();
            timers[i].duration = calculateAdjustedTime(type, currentTemp);
            timers[i].active = true;
            timers[i].lastDisplayedTime = 0;  // Initialize tracking
            timers[i].lastDotCount = 0;       // Initialize dot count
            timers[i].finished = false;       // Not finished yet

            Serial.print("Added timer for ");
            Serial.print(filmDatabase[type].name);
            Serial.print(": ");
            Serial.print(timers[i].duration);
            Serial.println("s");

            return i;
        }
    }

    // No free slots
    Serial.println("Maximum timers reached!");
    return -1;
}

void removeTimer(int index) {
    if (index >= 0 && index < MAX_TIMERS) {
        timers[index].active = false;
        Serial.print("Removed timer ");
        Serial.println(index);
    }
}

uint32_t calculateAdjustedTime(FilmType type, float temp) {
    // Base time at 21°C, adjusted by temperature coefficient
    float adjustment = (temp - 21.0) * filmDatabase[type].tempCoefficient;
    int32_t adjustedTime = filmDatabase[type].baseTime + (int32_t)adjustment;

    // Ensure minimum time of 5 seconds
    if (adjustedTime < 5) adjustedTime = 5;

    return (uint32_t)adjustedTime;
}

void readTemperature() {
    // Attempt to read temperature sensor
    // Replace this section with your actual sensor reading code

    // Option 1: Use external temperature sensor (e.g., DS18B20, DHT22, etc.)
    // Example:
    /*
    float tempReading = sensor.readTemperature();
    if (!isnan(tempReading) && tempReading > -50 && tempReading < 100) {
        currentTemp = tempReading;
        tempSensorConnected = true;
    } else {
        // Sensor read failed
        tempSensorConnected = false;
        currentTemp = FALLBACK_TEMP_C;  // Use 80°F fallback
    }
    */

    // Option 2: Use a simple analog thermistor on an analog pin
    // Example for thermistor on A0:
    /*
    int reading = analogRead(A0);
    if (reading > 0 && reading < 4095) {
        float voltage = reading * 3.3 / 4096.0;
        // Convert to temperature based on your thermistor's characteristics
        currentTemp = convertToTemperature(voltage);
        tempSensorConnected = true;
    } else {
        tempSensorConnected = false;
        currentTemp = FALLBACK_TEMP_C;  // Use 80°F fallback
    }
    */

    // For testing: If sensor is not implemented, use fallback
    // Remove this when you add your actual sensor code
    if (tempSensorConnected == false) {
        currentTemp = FALLBACK_TEMP_C;  // Use 80°F fallback
        Serial.println("Temperature sensor not found - using 80°F fallback");
    }

    // Expose as Particle variable for remote setting during development
    Particle.variable("temperature", currentTemp);

    // Log temperature reading
    Serial.print("Temperature: ");
    Serial.print(currentTemp);
    Serial.print("°C (");
    Serial.print(currentTemp * 9.0 / 5.0 + 32.0, 1);
    Serial.print("°F) - Sensor: ");
    Serial.println(tempSensorConnected ? "Connected" : "DISCONNECTED");
}

String formatTime(uint32_t seconds) {
    uint32_t mins = seconds / 60;
    uint32_t secs = seconds % 60;

    char buffer[12];
    sprintf(buffer, "%2lu:%02lu", mins, secs);
    return String(buffer);
}

void connectToWiFi() {
    Serial.println("\n===== WiFi Connection Setup =====");

    // Try each network in the list
    for (int i = 0; i < NUM_WIFI_NETWORKS; i++) {
        Serial.print("Attempting to connect to: ");
        Serial.println(wifiNetworks[i].ssid);

        // Set credentials
        WiFi.setCredentials(wifiNetworks[i].ssid, wifiNetworks[i].password);

        // Connect to WiFi
        WiFi.on();
        WiFi.connect();

        // Wait up to 15 seconds for connection
        int attempts = 0;
        while (!WiFi.ready() && attempts < 30) {
            delay(500);
            Serial.print(".");
            attempts++;
        }

        if (WiFi.ready()) {
            Serial.println("\nWiFi Connected!");
            Serial.print("Network: ");
            Serial.println(wifiNetworks[i].ssid);
            Serial.print("IP Address: ");
            Serial.println(WiFi.localIP());
            Serial.print("Signal Strength: ");
            Serial.print(WiFi.RSSI());
            Serial.println(" dBm");

            // Connect to Particle Cloud (optional)
            Particle.connect();

            int cloudAttempts = 0;
            while (!Particle.connected() && cloudAttempts < 20) {
                delay(500);
                Serial.print(".");
                cloudAttempts++;
            }

            if (Particle.connected()) {
                Serial.println("\nParticle Cloud Connected!");
            } else {
                Serial.println("\nParticle Cloud connection failed (device will work offline)");
            }

            Serial.println("=================================\n");
            return;  // Successfully connected, exit function
        } else {
            Serial.println("\nFailed to connect to this network");
            WiFi.off();
            delay(1000);
        }
    }

    // If we get here, none of the networks connected
    Serial.println("================================");
    Serial.println("WARNING: Could not connect to any WiFi network!");
    Serial.println("Device will operate in offline mode");
    Serial.println("================================\n");
    WiFi.off();
}
