#include "reset_button.h"
#include "config_manager.h"
#include <Arduino.h>

void setupResetButton() {
    pinMode(RESET_BUTTON_PIN, INPUT_PULLUP);

    int initialState = digitalRead(RESET_BUTTON_PIN);

    Serial.printf("Reset button configured on pin %d\n", RESET_BUTTON_PIN);
    Serial.printf("Hold BOOT for %d ms to factory reset\n", LONG_PRESS_TIME);
    Serial.printf("Initial button state: %s\n",
                  initialState == HIGH ? "HIGH (not pressed)" : "LOW (pressed)");
}

void checkResetButton() {
    static bool wasPressed = false;
    static bool resetTriggered = false;
    static unsigned long pressStart = 0;

    bool pressed = digitalRead(RESET_BUTTON_PIN) == LOW;
    unsigned long now = millis();

    if (pressed && !wasPressed) {
        wasPressed = true;
        resetTriggered = false;
        pressStart = now;
        Serial.println("BOOT button pressed, waiting for long press...");
    }

    if (!pressed && wasPressed) {
        wasPressed = false;
        resetTriggered = false;
        Serial.println("BOOT button released");
    }

    if (pressed && wasPressed && !resetTriggered) {
        if (now - pressStart >= LONG_PRESS_TIME) {
            resetTriggered = true;

            Serial.println("=== LONG PRESS DETECTED ===");
            Serial.println("=== FACTORY RESET TRIGGERED ===");
            Serial.println("Clearing configuration...");

            clearConfig();

            Serial.println("Restarting in AP mode...");
            delay(300);
            ESP.restart();
        }
    }
}