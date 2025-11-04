# Polaroid Timer - Implementation Details

## Project Overview

A temperature-compensated development timer for instant film photography, built on the Particle Argon platform with an Adafruit 3.5" TFT touchscreen (HX8357). This device helps photographers achieve consistent development results across different ambient temperatures.

## Architecture

### Hardware Stack

- **MCU**: Particle Argon (nRF52840 + ESP32)
  - ARM Cortex-M4F @ 64MHz
  - 1MB Flash, 256KB RAM
  - WiFi via ESP32 coprocessor
  - Particle Cloud connectivity

- **Display**: Adafruit HX8357 3.5" TFT (480x320)
  - ILI9341/HX8357 display controller
  - STMPE610 resistive touch controller
  - SPI communication
  - 16-bit color (RGB565)

### Pin Assignments

```
TFT_CS   -> D4  (SPI chip select for display)
TFT_DC   -> D5  (Data/Command select)
STMPE_CS -> D3  (SPI chip select for touch)
SCK      -> A3  (SPI clock)
MISO     -> A4  (SPI data in)
MOSI     -> A5  (SPI data out)
```

## Software Architecture

### Core Data Structures

#### FilmData Structure
```cpp
struct FilmData {
    const char* name;          // Display name
    uint16_t baseTime;         // Base development time in seconds at 21°C
    float tempCoefficient;     // Seconds adjustment per °C
    uint16_t color;            // RGB565 display color
};
```

The film database contains calibrated development times for 6 film types:
- FP-3000 (Fuji instant pack film)
- BW (Impossible Project/Polaroid Originals B&W)
- FP-100 (Fuji instant pack film color)
- 108 (Polaroid/Fuji pack film color)
- 669 (Polaroid pack film color)
- 55 (Polaroid Type 55 P/N)

#### FilmTimer Structure
```cpp
struct FilmTimer {
    FilmType type;              // Film type being developed
    uint32_t startTime;         // millis() timestamp when started
    uint32_t duration;          // Total duration in seconds
    bool active;                // Timer slot in use
    int16_t displayY;           // Y coordinate for display
    uint32_t lastDisplayedTime; // Cache for preventing unnecessary redraws
    int lastDotCount;           // Progress bar dot count
    bool finished;              // Timer completion flag
};
```

Up to 8 simultaneous timers can be active (MAX_TIMERS = 8).

### Temperature Compensation Algorithm

Development time is adjusted linearly based on temperature:

```
adjusted_time = base_time + (current_temp - 21°C) × temp_coefficient
```

Example:
- Film: FP-3000 (base: 90s, coefficient: -3.0s/°C)
- Temperature: 26.7°C (80°F)
- Adjustment: (26.7 - 21) × -3.0 = -17.1s
- Final time: 90 - 17.1 = 72.9s ≈ 73s

Temperature coefficients are negative because warmer temperatures accelerate chemical development.

### Display System

#### Screen Layout (Portrait 320x480)
```
+---------------------------+
| POLAROID TIMER    Temp: 80F |  (0-30px)
+---------------------------+
| [FP-3000] [BW] [FP-100]  |  (30-140px)
| [108]     [669] [55]     |
+---------------------------+
| Active Timers Box        |  (140-470px)
| - Timer 1 with progress  |
| - Timer 2 with progress  |
| ...                      |
+---------------------------+
```

#### UI Elements

**Film Selection Buttons** (src/polaroid-timer.ino:233-257)
- Grid: 3 columns × 2 rows
- Size: 100×50px each
- Rounded rectangles with film-specific colors
- Display film name and temperature-adjusted time

**Timer Display** (src/polaroid-timer.ino:407-492)
- 8 timer slots visible
- Each slot: 295×30px
- Shows film name, remaining time (MM:SS), and progress bar
- Progress bar: Dotted line (2px radius dots, 6px spacing)
- Completed timers flash RED and show "FINISHED"

### Touch Input Handling

Touch coordinates require mapping from raw ADC values to screen coordinates:

```cpp
mappedX = map(p.x, TS_MINX, TS_MAXX, 0, tft.width());
mappedY = map(p.y, TS_MINY, TS_MAXY, 0, tft.height());
```

Calibration constants (src/polaroid-timer.ino:111-114):
```cpp
#define TS_MINX 150
#define TS_MINY 130
#define TS_MAXX 3800
#define TS_MAXY 4000
```

**Debouncing Strategy**:
1. Clear touch buffer after each interaction (line 401-403)
2. 200ms delay prevents rapid re-triggering
3. Visual feedback confirms touch registration

### Timer State Machine

**Adding a Timer** (src/polaroid-timer.ino:499-524)
1. Find free timer slot (linear search)
2. Calculate temperature-adjusted duration
3. Record start time using `millis()`
4. Initialize display state (lastDisplayedTime, lastDotCount, finished)
5. Return timer index or -1 if all slots full

**Updating Timers** (src/polaroid-timer.ino:407-492)
- Called every frame in main loop
- Calculate elapsed time: `(millis() - startTime) / 1000`
- Remaining time: `duration - elapsed`
- Only redraw changed elements (time display, progress dots)

**Timer Completion**:
- When `remaining <= 0`, set `finished = true`
- Display "FINISHED" in white on red background
- Complete progress bar (all dots drawn)
- Timer remains on screen until user taps to remove
- Only finished timers can be removed (safety feature)

### Performance Optimizations

#### Selective Redrawing
- Only update time display when seconds change (line 463)
- Only draw new progress dots, not entire bar (line 484-486)
- Cache last displayed state to prevent unnecessary draws
- "Finished" timers draw once, then freeze

#### Display Update Strategy
```cpp
// Bad: Redraw entire screen
drawFilmSelection();  // Expensive!

// Good: Update only timer area
updateTimersDisplay();  // Fast!
```

Redrawing only the timer area prevents flicker and improves responsiveness.

### WiFi and Cloud Connectivity

**Connection Strategy** (src/polaroid-timer.ino:129-137, 606-670)
- System mode: SEMI_AUTOMATIC (device boots without waiting for cloud)
- Non-blocking WiFi connection in setup()
- Attempts multiple pre-configured networks sequentially
- Falls back to offline mode if all fail
- Device remains fully functional without WiFi

**Particle Variables**:
```cpp
Particle.variable("temperature", currentTemp);
```
Allows remote temperature monitoring/override via Particle Cloud API.

### Temperature Sensor Integration

**Current Implementation** (src/polaroid-timer.ino:545-595)
- Placeholder with fallback to 26.7°C (80°F)
- Periodic reading every 30 seconds (TEMP_READ_INTERVAL)
- Sensor status indicator (red asterisk if disconnected)

**Supported Sensors**:
1. DS18B20 (1-Wire digital)
2. DHT22 (Digital humidity/temp)
3. Analog thermistor (10K NTC recommended)
4. BME280 (I2C temp/humidity/pressure)

**Integration Points**:
- Implement `readTemperature()` function (line 545)
- Set `tempSensorConnected = true` on successful read
- Update `currentTemp` variable
- Validate reading range (-50°C to 100°C)

### Memory Management

**Flash Usage**:
- Film database: ~150 bytes (const, stored in flash)
- Display library: ~40KB
- User code: ~25KB
- Total: ~65KB / 1MB available

**RAM Usage**:
- Timer array: 8 × 32 bytes = 256 bytes
- Display framebuffer: None (direct SPI writes)
- Stack: ~4KB
- Heap: Minimal (String objects, ~500 bytes)
- Total: ~5KB / 256KB available

### Error Handling

**Touchscreen Initialization Failure** (src/polaroid-timer.ino:141-146)
```cpp
if (!ts.begin()) {
    Serial.println("ERROR: Couldn't start touchscreen controller");
    while (1) { delay(1000); }  // Halt execution
}
```

**Maximum Timers Reached** (src/polaroid-timer.ino:522)
- Returns -1 from `addTimer()`
- No visual feedback currently (could add toast notification)

**Temperature Sensor Failure**:
- Graceful degradation to fallback temperature
- Visual indicator (red asterisk) alerts user

## Development Workflow

### Build System

**Particle Workbench (VS Code)**:
```bash
# Compile
Ctrl+Shift+P -> "Particle: Compile application (local)"

# Flash via USB
Ctrl+Shift+P -> "Particle: Flash application (local)"

# Flash via Cloud
Ctrl+Shift+P -> "Particle: Cloud Flash"
```

**Particle CLI**:
```bash
# Compile for Argon
particle compile argon --saveTo firmware.bin

# Flash via USB
particle flash --usb firmware.bin

# Flash via Cloud
particle flash <device_name> firmware.bin
```

### Dependencies

From `project.properties`:
```
Adafruit_GFX_RK=1.11.12       # Core graphics library
Adafruit_HX8357_RK=1.0.10     # TFT display driver
Adafruit_STMPE610_RK=1.0.1    # Touch controller driver
```

These are Particle-compatible forks of Adafruit libraries (\_RK suffix).

### Debugging

**Serial Output**:
- Baud rate: 115200
- Touch coordinates logged (raw and mapped)
- Timer events (add/remove)
- Temperature readings
- WiFi connection status

**Particle Console**:
- View `temperature` variable in real-time
- Monitor device online/offline status
- View system diagnostics

## Calibration Procedures

### Touch Calibration

1. Run touch test sketch to find min/max values:
```cpp
void loop() {
    if (ts.touched()) {
        TS_Point p = ts.getPoint();
        Serial.print(p.x);
        Serial.print(" ");
        Serial.println(p.y);
    }
}
```

2. Touch corners and record values
3. Update constants in code:
```cpp
#define TS_MINX [min_x_value]
#define TS_MINY [min_y_value]
#define TS_MAXX [max_x_value]
#define TS_MAXY [max_y_value]
```

### Film Time Calibration

1. Test actual development at known temperature
2. Compare results with timer
3. Adjust `baseTime` or `tempCoefficient` in film database
4. Test across temperature range (15-30°C recommended)
5. Document batch-specific variations

**Calibration Log Format**:
```
Film: FP-3000, Batch: 2024-01, Temp: 21°C
Timer: 90s, Result: Slightly underexposed
Recommendation: Increase to 95s
```

## Potential Enhancements

### Hardware
- **Buzzer/Speaker**: Audible completion alerts (pin D7)
- **Vibration Motor**: Haptic feedback (pin D8)
- **SD Card**: Log development history (SPI)
- **External RTC**: Accurate timestamping without WiFi (I2C)
- **E-ink Display**: Lower power consumption for battery operation

### Software
- **EEPROM Storage**: Persistent custom film profiles
- **Timer Pause/Resume**: Handle interruptions
- **Timer Editing**: Adjust time mid-development
- **Statistics**: Track average times, success rates
- **Web Interface**: Configure via WiFi browser connection
- **Mobile App**: Bluetooth LE control and monitoring
- **Dark Mode**: Night-friendly interface
- **Landscape Orientation**: Alternative UI layout

### Algorithm Improvements
- **Non-linear Compensation**: Exponential temp curves for accuracy
- **Humidity Compensation**: Factor in relative humidity
- **Altitude Compensation**: Atmospheric pressure adjustment
- **Predictive Modeling**: ML-based time recommendations
- **Batch Tracking**: QR code scanning for film batches

## Testing Checklist

- [ ] Touch accuracy across entire screen
- [ ] All 6 film buttons responsive
- [ ] Maximum timer capacity (8 simultaneous)
- [ ] Timer removal (only when finished)
- [ ] Temperature compensation calculation
- [ ] Progress bar animation smooth
- [ ] Time display updates every second
- [ ] "FINISHED" state correct
- [ ] Serial debug output functional
- [ ] WiFi connection (online mode)
- [ ] Offline mode operation
- [ ] Temperature sensor integration
- [ ] Power consumption acceptable
- [ ] Display readability in various lighting

## Known Issues

1. **WiFi Credentials Hardcoded**: Security concern - should use provisioning
2. **No Timer Edit**: Cannot adjust running timer
3. **No Persistent Storage**: Settings lost on power cycle
4. **Touch Calibration**: May need adjustment per device
5. **No Audio Feedback**: Silent timer completion
6. **Limited Error Messages**: No on-screen error notifications

## File Structure

```
polaroid-timer/
├── src/
│   └── polaroid-timer.ino    # Main application code (671 lines)
├── project.properties         # Particle dependencies
├── README.md                  # User documentation
├── claude.md                  # This file - implementation details
├── firmware.bin              # Compiled binary
├── flash.bat                 # Windows flash script
└── .vscode/                  # VS Code configuration
```

## Contributing

When modifying the code:

1. **Test thoroughly** - Instant film is expensive
2. **Document calibration data** - Share timing results
3. **Preserve safety features** - Don't allow removing active timers
4. **Maintain display performance** - Avoid full screen redraws
5. **Consider battery life** - Minimize WiFi usage if not needed

## References

- [Particle Argon Documentation](https://docs.particle.io/argon/)
- [Adafruit HX8357 Guide](https://learn.adafruit.com/adafruit-3-5-tft-480x320-touch-shield)
- [Instant Film Development Guide](https://www.instantfilm.com)
- [RGB565 Color Picker](http://www.barth-dev.de/online/rgb565-color-picker/)

## License

MIT License - See LICENSE file for details
