# Modular Torch Control

A NeoPixel LED torch controller powered by ESP32-C6 with magnetic reed switch control and swappable animation effects.

## Features

- **Reed Switch Control**: Magnetic on/off control with gesture detection
- **Multiple Animations**: Easily swap between different LED effects
- **Click to Cycle**: Quick open-close gesture advances to next animation
- **Deep Sleep**: Ultra-low power mode when torch is off
- **Debug Mode**: Development-friendly mode that disables deep sleep

## Hardware

- **MCU**: Seeed Studio XIAO ESP32-C6
- **LEDs**: 16-pixel WS2812B NeoPixel strip
- **Control**: Reed switch (normally open)

### Wiring

| Component | Pin |
|-----------|-----|
| NeoPixel Data | D10 |
| Reed Switch | D9 (to GND when closed) |
| Onboard LED | LED_BUILTIN (GPIO15) |

**Reed Switch**: Connect one side to D9, other side to GND. Internal pull-up is enabled.

## Animations

1. **Blue Chase** - Fading blue pixel chasing around the strip
2. **Red Chase** - Fading red pixel chasing around the strip
3. **Solid White** - All pixels solid white

## Usage

### Gestures

| Action | Result |
|--------|--------|
| Close reed switch (magnet near) | Turn ON |
| Open switch for >750ms | Turn OFF |
| Quick open-close (<750ms) | Next animation |

### Status Indicator

The onboard LED shows system state:
- **Solid**: System ON, LEDs active
- **Blinking**: System OFF, LEDs inactive

## Building

Requires [PlatformIO](https://platformio.org/).

```bash
# Build
pio run -e torch-control

# Upload
pio run -e torch-control --target upload

# Serial monitor
pio device monitor -e torch-control
```

## Configuration

### Debug Mode

Set `DEBUG_MODE` in `main.cpp` to control deep sleep behavior:

```cpp
const bool DEBUG_MODE = true;   // Disable deep sleep (for development)
const bool DEBUG_MODE = false;  // Enable deep sleep (for production)
```

### Timing Constants

```cpp
const unsigned long CLICK_TIMEOUT = 750;  // ms - gesture detection window
const unsigned long DEBOUNCE_TIME = 50;   // ms - switch debounce
```

## Adding Animations

1. Create a new animation function:
```cpp
void myAnimation() {
    // Update strip pixels
    // Use millis() for timing, not delay()
}
```

2. Add forward declaration at top of file
3. Add to animations array:
```cpp
AnimationFunc animations[] = {
    lightChaseFadingBlue,
    lightChaseFadingRed,
    solidWhite,
    myAnimation,  // Add here
};
```

## Project Structure

```
modular-torch-control/
├── src/
│   └── torch-control/
│       └── main.cpp          # Main application
├── platformio.ini            # PlatformIO config
├── CLAUDE.md                 # AI assistant context
└── README.md                 # This file
```

## License

MIT
