// Clean Air Clock
// Shows whether the air is cleaner or worse than usual, using live PM2.5 estimates.
//
// Wiring, one 220 ohm resistor per LED:
//   GPIO 25 -> 220 ohm -> green LED  -> GND
//   GPIO 26 -> 220 ohm -> yellow LED -> GND
//   GPIO 27 -> 220 ohm -> red LED    -> GND
//
// Wi-Fi: when the yellow LED blinks, join "CleanAirClock-Setup" on your phone and open
// http://192.168.4.1. Once connected, open http://cleanairclock.local to see the live data
// and choose a place. To change the Wi-Fi later, hold the BOOT button for 3 seconds.

#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>

#include "air_quality.h"
#include "location.h"
#include "wifi_setup.h"

constexpr uint8_t GREEN_PIN = 25;
constexpr uint8_t YELLOW_PIN = 26;
constexpr uint8_t RED_PIN = 27;
constexpr uint8_t SETUP_BUTTON_PIN = 0;

constexpr uint32_t UPDATE_MS = 15UL * 60UL * 1000UL;  // after a good update
constexpr uint32_t RETRY_MS = 30UL * 1000UL;          // after a failed one
constexpr uint32_t BLINK_MS = 400;
constexpr uint32_t CONNECT_LIMIT_MS = 45UL * 1000UL;  // then open the setup page
constexpr uint32_t HOLD_MS = 3000;
constexpr uint16_t TIMEOUT_MS = 10000;

// The two %.4f are filled in with the latitude and longitude.
constexpr char API_URL[] =
    "https://air-quality-api.open-meteo.com/v1/air-quality"
    "?latitude=%.4f&longitude=%.4f"
    "&current=pm2_5,us_aqi&hourly=pm2_5"
    "&past_hours=23&forecast_hours=25&timeformat=unixtime&timezone=auto";

AirData air;
Location place;
bool dataOk = false;      // did the last update work?
bool triedOnce = false;   // has any update been attempted yet?
uint32_t lastTryMs = 0;
uint32_t lastGoodMs = 0;
bool wasConnected = false;
bool everConnected = false;
bool setupMode = false;
uint32_t connectStartMs = 0;
uint32_t pressStartMs = 0;
bool pressed = false;

void setLeds(bool green, bool yellow, bool red) {
    digitalWrite(GREEN_PIN, green);
    digitalWrite(YELLOW_PIN, yellow);
    digitalWrite(RED_PIN, red);
}

// Lights each LED in turn, so you can check the wiring at every start.
void testLeds() {
    setLeds(true, false, false);
    delay(500);
    setLeds(false, true, false);
    delay(500);
    setLeds(false, false, true);
    delay(500);
    setLeds(false, false, false);
}

bool updateAirData() {
    NetworkClientSecure client;
    client.useBuiltinCACertBundle();  // check that the server is genuine

    HTTPClient https;
    https.setConnectTimeout(TIMEOUT_MS);
    https.setTimeout(TIMEOUT_MS);

    char url[300];
    snprintf(url, sizeof(url), API_URL, place.lat, place.lon);
    if (!https.begin(client, url)) {
        Serial.println("Could not start the request");
        return false;
    }

    int status = https.GET();
    if (status != HTTP_CODE_OK) {
        Serial.printf("Request failed: %d %s\n", status,
                      status < 0 ? HTTPClient::errorToString(status).c_str() : "");
        https.end();
        return false;
    }

    String body = https.getString();
    https.end();

    if (!parseAirData(body.c_str(), air)) {
        Serial.println("Could not read the reply");
        return false;
    }

    Serial.printf("PM2.5: %.1f ug/m3 | 24h average: %.1f | US AQI: %d | %s\n",
                  air.pm25, air.average, air.usAqi, levelName(classify(air)));
    lastGoodMs = millis();
    return true;
}

void showStatus() {
    if (WiFi.status() != WL_CONNECTED || !dataOk) {
        bool on = (millis() / BLINK_MS) % 2;  // all blinking: don't trust the light
        setLeds(on, on, on);
        return;
    }

    AirLevel level = classify(air);
    setLeds(level == AirLevel::Cleaner, level == AirLevel::Normal, level == AirLevel::Worse);
}

#include "live_page.h"

// True once the BOOT button has been held for 3 seconds.
bool bootButtonHeld() {
    bool down = digitalRead(SETUP_BUTTON_PIN) == LOW;
    if (down && !pressed) pressStartMs = millis();
    pressed = down;
    return down && millis() - pressStartMs >= HOLD_MS;
}

void enterSetup() {
    setLeds(false, true, false);
    startSetup();
    setupMode = true;
}

void setup() {
    Serial.begin(115200);
    pinMode(GREEN_PIN, OUTPUT);
    pinMode(YELLOW_PIN, OUTPUT);
    pinMode(RED_PIN, OUTPUT);
    pinMode(SETUP_BUTTON_PIN, INPUT_PULLUP);

    Serial.println("\nClean Air Clock");
    testLeds();

    if (!loadCredentials()) {
        enterSetup();
        return;
    }

    loadLocation();
    Serial.printf("Connecting to Wi-Fi: %s\n", savedSsid.c_str());
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(savedSsid.c_str(), savedPassword.c_str());
    connectStartMs = millis();
}

void loop() {
    if (setupMode) {
        runSetup();
        setLeds(false, (millis() / BLINK_MS) % 2, false);  // yellow blinking: setup page is open
        delay(2);
        return;
    }

    bool connected = WiFi.status() == WL_CONNECTED;
    if (connected != wasConnected) {
        wasConnected = connected;
        if (connected) {
            everConnected = true;
            Serial.print("Wi-Fi connected, IP address: ");
            Serial.println(WiFi.localIP());
            startLivePage();
        } else {
            Serial.println("Wi-Fi lost, reconnecting...");
        }
    }

    bool cannotConnect = !everConnected && millis() - connectStartMs > CONNECT_LIMIT_MS;
    if (cannotConnect || bootButtonHeld()) {
        stopLivePage();
        Serial.println(cannotConnect ? "Could not connect to the saved Wi-Fi" : "BOOT button held");
        enterSetup();
        return;
    }

    if (connected) server.handleClient();

    uint32_t waitMs = dataOk ? UPDATE_MS : RETRY_MS;
    if (connected && (!triedOnce || millis() - lastTryMs >= waitMs)) {
        dataOk = updateAirData();  // the LEDs pause for a few seconds here
        triedOnce = true;
        lastTryMs = millis();
    }

    showStatus();
    delay(10);
}
