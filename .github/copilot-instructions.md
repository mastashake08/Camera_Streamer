# Copilot Instructions - Camera Streamer Project

## Project Overview
PlatformIO-based embedded project for **Seeed XIAO ESP32S3 Sense** (with camera and microphone) that streams video/audio over WiFi to an existing network. Uses Arduino framework on ESP32 platform.

## Hardware Platform
**Target:** `seeed_xiao_esp32s3` (ESP32-S3 with camera, PDM mic, MicroSD)
- See `README` for complete GPIO pin mappings
- Camera pins: GPIO 10-18, 38-40, 47-48 (DVP interface)
- PDM Microphone: GPIO 41 (DATA), GPIO 42 (CLK)
- MicroSD SPI: GPIO 7-9, 21

## Development Workflow

### Building and Uploading
```bash
# Build project
pio run

# Upload to board (auto-detects USB port)
pio run --target upload

# Build + Upload + Monitor serial output
pio run --target upload --target monitor

# Clean build artifacts
pio run --target clean
```

### Serial Monitoring
```bash
# Monitor serial output (default 115200 baud)
pio device monitor

# Exit monitor: Ctrl+C
```

## Code Conventions

### File Organization
- `src/main.cpp`: Entry point with `setup()` and `loop()` functions (Arduino pattern)
- `include/`: Header files for custom libraries
- `lib/`: Project-specific libraries (each in own subfolder)
- `platformio.ini`: Build configuration, dependencies, board settings

### Arduino Framework Patterns
- Use `setup()` for initialization (runs once)
- Use `loop()` for continuous execution
- Include `<Arduino.h>` in all source files
- Function declarations before `setup()`, definitions after `loop()`

## Dependencies & Libraries
Add libraries to `platformio.ini` under `[env:seeed_xiao_esp32s3]`:
```ini
lib_deps = 
    Library Name
    owner/repo-name  # For Git-hosted libraries
```

## Common Tasks

### Adding Camera Functionality
Reference Seeed documentation: https://wiki.seeedstudio.com/xiao_esp32s3_camera_usage/
- Use ESP32 Camera library for DVP interface
- Camera I2C: SCL (GPIO 39), SDA (GPIO 40)

### WiFi Network Connection
Include `<WiFi.h>` for network connectivity (required for streaming goal)

### Debugging
- Serial output via `Serial.println()` (must call `Serial.begin(115200)` in setup)
- Check `.pio/build/seeed_xiao_esp32s3/` for compiled artifacts
- Review PlatformIO build output for compilation errors
