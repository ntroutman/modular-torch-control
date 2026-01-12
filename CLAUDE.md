# Torch Control - ESP32-C6 NeoPixel Project

## Project Overview

This is an ESP32-C6 (Seeed XIAO) embedded project built with PlatformIO that controls a 16-pixel NeoPixel LED strip with various animation effects and deep sleep power management via a reed switch.

## Hardware Platform

- **Board**: Seeed Studio XIAO ESP32-C6
- **Framework**: Arduino
- **LED Controller**: NeoPixelBus library (16 WS2812B/SK6812 LEDs)
- **Input**: OneButton library for debounced reed switch control
- **Power Management**: ESP32-C6 deep sleep with GPIO wake-up

## PlatformIO Configuration

**Environment**: `torch-control`

**Platform Source**: Custom Seeed Studio platform
```
platform = https://github.com/Seeed-Studio/platform-seeedboards.git
board = seeed-xiao-esp32-c6
framework = arduino
```

**Build Configuration**:
- Upload speed: 921600 baud
- Monitor speed: 115200 baud
- USB CDC on boot enabled
- Core debug level: 0 (no debug output)

## Pin Configuration

```cpp
PixelPin = D10      // NeoPixel data line
PowerPin = D9       // Reed switch input (INPUT_PULLDOWN, GPIO9)
OnboardLED = LED_BUILTIN  // Status LED
```

**Reed Switch Wiring**:
- One side → D9/GPIO9
- Other side → 3.3V
- Internal pull-down enabled (switch closes → GPIO HIGH → toggles power state)

## Dependencies

Library dependencies are managed in [platformio.ini](platformio.ini):
- `makuna/NeoPixelBus@^2.8.0` - High-performance NeoPixel control
- `OneButton@^2.6.1` - Listed in platformio.ini but not currently used (code uses direct GPIO level detection)

## Current Features

### Power Management
- **Level-Based Control**: Reed switch state directly controls power (closed=ON, open=OFF)
- **Debug Mode**: `DEBUG_MODE` constant disables deep sleep for easier USB debugging
  - When enabled: Reed switch toggles LEDs on/off, ESP32 stays awake for serial monitoring
  - When disabled: Full deep sleep with GPIO wake-up (<10 µA power consumption)
- **Deep Sleep Mode**: Ultra-low power consumption when reed switch is open (when DEBUG_MODE=false)
- **Immediate Response**: System enters sleep when switch opens, wakes when switch closes
- **Boot State Check**: On boot, immediately sleeps if reed switch is open (or turns off LEDs in debug mode)
- **Clean Shutdown**: Turns off all LEDs before entering sleep mode
- **GPIO Wake Source**: Configured for HIGH-level trigger (switch closes to wake)

### LED Animation Modes
1. **Light Chase**: Single red pixel chasing around the strip (100ms per step)
2. **Light Chase Fading**: Red pixel with 3/4 strip fade trail (default animation)

### System Behavior
- **LED Strip**: 16 pixels, Neo800Kbps (WS2812B) timing via NeoPixelBus
- **Status LED**: Flashes in 2 short + 1 long pattern every 2 seconds when active
- **Power Control**: Reed switch held closed = system ON, switch opens = immediate sleep
- **State Detection**: Continuously monitors reed switch state in loop
- **Serial Output**: 115200 baud, reports wake-up reason and power state changes

## Code Organization

```
torch-control/
├── platformio.ini           # PlatformIO configuration
├── src/
│   └── torch-control/
│       └── main.cpp        # Main application code
├── .pio/                   # PlatformIO build artifacts
├── CLAUDE.md               # This file
└── README.md               # Project documentation
```

## Build & Upload Commands

```bash
# Build the project
pio run -e torch-control

# Upload to device
pio run -e torch-control --target upload

# Open serial monitor
pio device monitor -e torch-control

# Build and upload in one command
pio run -e torch-control --target upload && pio device monitor -e torch-control
```

## Debug Mode

**IMPORTANT**: For development and debugging, `DEBUG_MODE` is currently set to `true` in [src/torch-control/main.cpp](src/torch-control/main.cpp#L6).

### Debug Mode Behavior (DEBUG_MODE = true)
- ✅ ESP32 stays awake for USB serial monitoring
- ✅ Reed switch open: LEDs turn off, but serial stays active
- ✅ Reed switch closed: LEDs turn back on
- ✅ Easy to monitor switch state changes via serial output
- ❌ Higher power consumption (~40-80 mA idle)

### Production Mode (DEBUG_MODE = false)
- ✅ Ultra-low power consumption (<10 µA in sleep)
- ✅ Reed switch open: Full deep sleep, all peripherals off
- ✅ Reed switch closed: Wake from sleep, start animations
- ❌ USB serial disconnects during deep sleep
- ❌ Harder to debug without serial output

**To switch modes**: Edit line 6 in `main.cpp`:
```cpp
const bool DEBUG_MODE = false;  // Set to false for production
```

## Deep Sleep Implementation Details

### Power Management Flow

1. **Boot Sequence**:
   - System reads reed switch state immediately
   - If **closed (HIGH)**: Continue boot, start animations
   - If **open (LOW)**: Enter deep sleep immediately (no LEDs)

2. **While Running**:
   - Every loop iteration checks reed switch state
   - If switch transitions from **closed → open**: Enter deep sleep
   - Animations run continuously while switch is closed

3. **Deep Sleep Entry**:
   - All LEDs turned off
   - GPIO9 configured as wake source (HIGH level trigger)
   - `esp_deep_sleep_start()` called
   - Current draw drops to minimum (RTC + wake circuitry only)

4. **Wake from Sleep**:
   - Reed switch closes (D9 goes HIGH)
   - ESP32-C6 wakes from deep sleep
   - System boots, detects `ESP_SLEEP_WAKEUP_GPIO` reason
   - Checks reed switch state and continues if still closed

### Wake Source Configuration

```cpp
// GPIO9 wake-up configuration
gpio_num_t wakeup_gpio = GPIO_NUM_9;
uint64_t gpio_mask = (1ULL << wakeup_gpio);
esp_deep_sleep_enable_gpio_wakeup(gpio_mask, ESP_GPIO_WAKEUP_GPIO_HIGH);
```

### Power State Management

The system uses **level-based detection**:
- Continuously reads `digitalRead(ReedSwitchPin)` in loop
- Tracks previous state with `reedSwitchWasClosed` variable
- Detects **closed → open** transition to trigger sleep
- No debouncing needed for held reed switch position

## ESP32-C6 Specific Notes

The ESP32-C6 is a newer RISC-V based chip from Espressif with:
- WiFi 6 and Bluetooth 5 LE support
- Lower power consumption than ESP32-C3
- USB Serial/JTAG built-in (no external USB chip needed)
- Requires custom platform repository from Seeed Studio
- Enhanced deep sleep wake-up sources including GPIO

The build flags ensure USB CDC is enabled on boot for serial communication without external USB-to-serial converters.

### Deep Sleep Power Consumption

In deep sleep mode:
- CPUs powered off
- Most RAM powered off
- Digital peripherals powered off
- Only RTC controller and wake circuitry remain active
- Typical current: <10 µA (device specific)

## Development Guidelines

### When Modifying This Project

1. **Pin Assignments**: All GPIO pins should use the `D*` constants (D9, D10, etc.) which map to the Seeed XIAO ESP32-C6 pinout
2. **NeoPixel Timing**: Uses `Neo800KbpsMethod` - appropriate for WS2812B strips
3. **Reed Switch Detection**: Uses direct GPIO level reading, no debouncing library needed for held state
4. **Non-blocking Code**: Current implementation uses `millis()` for timing - maintain this pattern
5. **Memory Constraints**: ESP32-C6 has ample RAM, but keep large arrays and buffers in mind
6. **Deep Sleep**: Always configure wake sources before calling `esp_deep_sleep_start()`

### Adding New Animation Modes

Follow the pattern established in `lightChase()` and `lightChaseFading()`:
- Use `millis()` for timing, never `delay()` except in `loop()`
- Store animation state in global variables
- Update pixels first, then call `strip.Show()` once per loop iteration
- Animations run continuously - no need to check power state (sleep handles power-off)

### Testing Approach

1. Test hardware connections with simple solid colors first
2. Add serial debug output (`Serial.println()`) for state changes
3. Monitor serial output to verify wake-up reasons
4. Measure power consumption in deep sleep mode (should be <50 µA)
5. Test reed switch debouncing and response time
6. Verify animations pause/resume correctly with power cycling

## Usage Instructions

1. **Power On**: Connect USB or battery power with reed switch closed
   - If switch is open on boot, device immediately enters sleep
2. **Normal Operation**: Keep reed switch closed - LEDs animate with fading chase effect
3. **Enter Sleep**: Open reed switch (magnet moves away) - LEDs turn off immediately, device enters deep sleep
4. **Wake Up**: Close reed switch (magnet returns) - device wakes and resumes animations

## Future Development Considerations

- Add multiple animation modes with mode cycling
- Implement brightness control
- Add WiFi-based control or configuration
- Implement preferences storage for settings (last mode, brightness)
- Add low-battery detection if running on battery
- Consider timer-based auto-sleep after inactivity
- Add visual feedback for sleep/wake transitions
- Implement OTA (Over-The-Air) firmware updates
