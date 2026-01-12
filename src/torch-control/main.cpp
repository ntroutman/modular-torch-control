#include <NeoPixelBus.h>
#include <esp_sleep.h>
#include <driver/gpio.h>

// DEBUG MODE - Set to true to disable deep sleep (easier USB debugging)
const bool DEBUG_MODE = true;

const uint16_t PixelCount = 16;
const uint8_t PixelPin = D10;
const uint8_t ReedSwitchPin = D9;  // Reed switch: closed=LOW (power on), open=HIGH (power off)
const uint8_t OnboardLED = LED_BUILTIN;

NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod> strip(PixelCount, PixelPin);

// Power management
bool reedSwitchWasClosed = false;  // Track previous state
bool ledsActive = true;  // Track if LEDs should be on or off

// Animation state
unsigned long lastFlashTime = 0;
int flashStep = 0;
int chasePosition = 0;
unsigned long lastChaseTime = 0;

// Gesture detection
unsigned long switchOpenedTime = 0;    // When switch last opened
bool waitingForGesture = false;        // Are we in the gesture detection window?
const unsigned long CLICK_TIMEOUT = 750;  // ms to detect click vs turn-off

// Debouncing
unsigned long lastStateChangeTime = 0;
const unsigned long DEBOUNCE_TIME = 50;  // ms to ignore bounces

// Forward declarations for animations
// void lightChase();
void lightChaseFadingBlue();
void lightChaseFadingRed();
void solidWhite();

// Animation system
typedef void (*AnimationFunc)();
AnimationFunc animations[] = {
    lightChaseFadingBlue,
    lightChaseFadingRed,
    solidWhite
};
const int NUM_ANIMATIONS = sizeof(animations) / sizeof(animations[0]);
int currentAnimation = 0;

void nextAnimation() {
    currentAnimation = (currentAnimation + 1) % NUM_ANIMATIONS;
    Serial.print("Switched to animation ");
    Serial.println(currentAnimation);
}

// Debug output
unsigned long lastDebugPrint = 0;

void turnOffLEDs() {
    Serial.println("Reed switch opened - turning off LEDs");

    // Turn off all LEDs
    for (int i = 0; i < PixelCount; i++) {
        strip.SetPixelColor(i, RgbColor(0));
    }
    strip.Show();

    // Turn off onboard LED (active-low: HIGH = OFF)
    digitalWrite(OnboardLED, HIGH);

    ledsActive = false;
}

void turnOnLEDs() {
    Serial.println("Reed switch closed - turning on LEDs");
    ledsActive = true;
}

void enterDeepSleep() {
    Serial.println("Reed switch opened - entering deep sleep mode...");

    // Turn off all LEDs
    for (int i = 0; i < PixelCount; i++) {
        strip.SetPixelColor(i, RgbColor(0));
    }
    strip.Show();

    // Turn off onboard LED (active-low: HIGH = OFF)
    digitalWrite(OnboardLED, HIGH);

    // Small delay to ensure serial output
    delay(100);

    // Configure GPIO wake-up for reed switch (wake on LOW when switch closes)
    // D9 maps to GPIO20 on XIAO ESP32-C6 (not GPIO9!)
    gpio_num_t wakeup_gpio = GPIO_NUM_20;

    // Enable deep sleep wake-up on this GPIO (wake when LOW - switch pulled to GND)
    uint64_t gpio_mask = (1ULL << wakeup_gpio);
    esp_deep_sleep_enable_gpio_wakeup(gpio_mask, ESP_GPIO_WAKEUP_GPIO_LOW);

    // Enter deep sleep
    esp_deep_sleep_start();
}

void checkReedSwitchState() {
    bool reedSwitchClosed = digitalRead(ReedSwitchPin) == HIGH;
    unsigned long now = millis();

    // Check for gesture timeout (switch stayed open too long = turn off)
    if (waitingForGesture && !reedSwitchClosed && (now - switchOpenedTime >= CLICK_TIMEOUT)) {
        waitingForGesture = false;
        Serial.println("Gesture timeout - turning off");
        if (DEBUG_MODE) {
            turnOffLEDs();
        } else {
            enterDeepSleep();
        }
    }

    // Debounce: ignore state changes within DEBOUNCE_TIME of last change
    if (reedSwitchClosed != reedSwitchWasClosed) {
        if (now - lastStateChangeTime < DEBOUNCE_TIME) {
            // Too soon, ignore this bounce
            return;
        }
        lastStateChangeTime = now;

        // Detect state changes
        if (reedSwitchWasClosed && !reedSwitchClosed) {
            // Switch opened
            if (ledsActive) {
                // Start gesture detection window
                switchOpenedTime = now;
                waitingForGesture = true;
                Serial.println("Switch opened - waiting for gesture...");
            }
        } else if (!reedSwitchWasClosed && reedSwitchClosed) {
            // Switch closed
            if (waitingForGesture) {
                // Quick close within timeout = click = next animation
                waitingForGesture = false;
                Serial.println("Click detected - next animation");
                nextAnimation();
            } else if (!ledsActive) {
                // Was off, now turning on
                turnOnLEDs();
            }
        }

        reedSwitchWasClosed = reedSwitchClosed;
    }
}

void setup() {
    Serial.begin(115200);

    // Wait for serial monitor to connect (useful for debugging)
    // Remove this delay in production if not using serial
    delay(2000);

    Serial.println("\n\n=== ESP32-C6 Torch Control Starting ===");

    if (DEBUG_MODE) {
        Serial.println("=== DEBUG MODE ENABLED - Deep sleep disabled ===");
    }

    // Configure reed switch with pull-up (closed = LOW, open = HIGH)
    pinMode(ReedSwitchPin, INPUT_PULLUP);

    // Read initial reed switch state (LOW = closed, pulled to GND)
    bool reedSwitchClosed = digitalRead(ReedSwitchPin) == LOW;
    reedSwitchWasClosed = reedSwitchClosed;

    // Check wake-up reason
    esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();

    switch(wakeup_reason) {
        case ESP_SLEEP_WAKEUP_GPIO:
            Serial.println("Woke up from deep sleep via GPIO (reed switch closed)");
            break;
        default:
            Serial.println("Power on reset or normal boot");
            break;
    }

    // Initialize LED strip
    strip.Begin();
    strip.Show();
    pinMode(OnboardLED, OUTPUT);

    // In debug mode, handle open switch differently
    if (!reedSwitchClosed) {
        if (DEBUG_MODE) {
            Serial.println("Reed switch is open - LEDs will remain off");
            ledsActive = false;
        } else {
            Serial.println("Reed switch is open - entering deep sleep immediately");
            delay(100);
            enterDeepSleep();
        }
    } else {
        Serial.println("Reed switch is closed - system active");
        ledsActive = true;
    }
}

void updateOnboardLED() {
    // Use ledsActive state (already debounced) instead of re-reading pin
    // Note: LED is active-low (LOW = ON, HIGH = OFF)
    if (ledsActive) {
        // System ON - LED solid ON
        digitalWrite(OnboardLED, LOW);
    } else {
        // System OFF - LED blinks
        unsigned long now = millis();
        if (now - lastFlashTime >= 500) {
            digitalWrite(OnboardLED, !digitalRead(OnboardLED));  // Toggle
            lastFlashTime = now;
        }
    }
}


// void lightChase() {
//     unsigned long now = millis();
//     if (now - lastChaseTime >= 100) {
//         for (int i = 0; i < PixelCount; i++) {
//             strip.SetPixelColor(i, RgbColor(0));
//         }
//         strip.SetPixelColor(chasePosition, RgbColor(255, 0, 0));
//         chasePosition = (chasePosition + 1) % PixelCount;
//         lastChaseTime = now;
//     }
// }

void lightChaseFadingRed() {
    unsigned long now = millis();
    if (now - lastChaseTime >= 100) {
        int fadeLength = (PixelCount * 3) / 4;
        for (int i = 0; i < PixelCount; i++) {
            int offset = (i - chasePosition + PixelCount) % PixelCount;
            if (offset < fadeLength) {
                uint8_t brightness = 255 - (255 * offset / fadeLength);
                strip.SetPixelColor(i, RgbColor(brightness, 0, 0));
            } else {
                strip.SetPixelColor(i, RgbColor(0));
            }
        }
        chasePosition = (chasePosition + 1) % PixelCount;
        lastChaseTime = now;
    }
}

void lightChaseFadingBlue() {
    unsigned long now = millis();
    if (now - lastChaseTime >= 100) {
        int fadeLength = (PixelCount * 3) / 4;
        for (int i = 0; i < PixelCount; i++) {
            int offset = (i - chasePosition + PixelCount) % PixelCount;
            if (offset < fadeLength) {
                uint8_t brightness = 255 - (255 * offset / fadeLength);
                strip.SetPixelColor(i, RgbColor(0, 0, brightness));
            } else {
                strip.SetPixelColor(i, RgbColor(0));
            }
        }
        chasePosition = (chasePosition + 1) % PixelCount;
        lastChaseTime = now;
    }
}

void solidWhite() {
    for (int i = 0; i < PixelCount; i++) {
        strip.SetPixelColor(i, RgbColor(255, 255, 255));
    }
}

void loop() {
    // Always update onboard LED to show reed switch state
    updateOnboardLED();

    // Check reed switch state every loop
    checkReedSwitchState();

    // Only run animations if LEDs are active
    if (ledsActive) {
        animations[currentAnimation]();
        strip.Show();
    }

    // Debug: Print status every 2 seconds in debug mode
    if (DEBUG_MODE) {
        unsigned long now = millis();
        if (now - lastDebugPrint >= 2000) {
            bool switchClosed = digitalRead(ReedSwitchPin) == LOW;
            Serial.print("Status: switch=");
            Serial.print(switchClosed ? "CLOSED" : "OPEN");
            Serial.print(", LEDs=");
            Serial.print(ledsActive ? "ON" : "OFF");
            Serial.print(", anim=");
            Serial.print(currentAnimation);
            Serial.print(", waiting=");
            Serial.println(waitingForGesture ? "yes" : "no");
            lastDebugPrint = now;
        }
    }

    delay(10);
}