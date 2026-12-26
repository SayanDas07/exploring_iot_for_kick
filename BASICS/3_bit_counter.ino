
#include <Arduino.h>

// LED configuration
constexpr uint8_t LED_PIN = 2;

// Timing configuration
constexpr uint32_t BLINK_DURATION_MS = 300;
constexpr uint32_t BIT_GAP_MS = 200;
constexpr uint32_t NUMBER_GAP_MS = 2000;

// 3-bit counter
uint8_t counter = 0;

// Display one binary bit
void displayBit(bool bit) {
    if (bit) {
        digitalWrite(LED_PIN, HIGH);
        delay(BLINK_DURATION_MS);

        digitalWrite(LED_PIN, LOW);
    }

    delay(BIT_GAP_MS);
}

// Display a 3-bit binary number
void displayCounter(uint8_t value) {
    Serial.print("Decimal: ");
    Serial.print(value);

    Serial.print(" | Binary: ");

    // Read bits from MSB to LSB
    for (int8_t bit = 2; bit >= 0; bit--) {
        bool bitValue = (value >> bit) & 1U;

        Serial.print(bitValue);
        displayBit(bitValue);
    }

    Serial.println();

    // Wait before displaying the next number
    delay(NUMBER_GAP_MS);
}

void setup() {
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    Serial.begin(115200);

    Serial.println();
    Serial.println("==============================");
    Serial.println(" ESP32 3-BIT BINARY COUNTER");
    Serial.println("==============================");
}

void loop() {
    displayCounter(counter);

    // Increment and wrap around after 7
    counter = (counter + 1) % 8;
}
