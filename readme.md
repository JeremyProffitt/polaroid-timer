# Polaroid Film Development Timer

A professional-grade, temperature-compensated development timer for Polaroid and Fuji instant films. Built on the Particle Argon platform with an intuitive touchscreen interface.

![Platform](https://img.shields.io/badge/platform-Particle%20Argon-blue)
![License](https://img.shields.io/badge/license-MIT-green)

## Features

- **Temperature Compensation**: Automatically adjusts development times based on ambient temperature
- **Multi-Timer Support**: Track up to 8 simultaneous film sheets
- **6 Film Presets**: Pre-calibrated times for common instant film types
- **Touch Interface**: Easy-to-use color-coded film selection
- **Progress Tracking**: Visual progress bars with remaining time display
- **WiFi Enabled**: Optional cloud connectivity for remote monitoring
- **Portable**: Battery-powered operation for field use

## Hardware Requirements

### Core Components

- **Particle Argon** - WiFi-enabled microcontroller ([Buy](https://store.particle.io/products/argon))
- **Adafruit 3.5" TFT Touch Shield** (PID 3315) - HX8357 display with STMPE610 touch ([Buy](https://www.adafruit.com/product/3315))

### Optional Components

- **Temperature Sensor** (choose one):
  - DS18B20 waterproof digital sensor (recommended)
  - DHT22 temperature/humidity sensor
  - 10K NTC thermistor
- **LiPo Battery** (3.7V, 1000-2000mAh) for portable use
- **Piezo Buzzer** for audio alerts (future enhancement)

## Wiring

The Adafruit TFT shield uses SPI communication:

| TFT Shield Pin | Particle Argon Pin | Function |
|---------------|-------------------|----------|
| VIN           | 3.3V              | Power    |
| GND           | GND               | Ground   |
| CLK           | A3 (SCK)          | SPI Clock|
| MISO          | A4 (MISO)         | SPI Data In|
| MOSI          | A5 (MOSI)         | SPI Data Out|
| TFT_CS        | D4                | Display Chip Select|
| TFT_DC        | D5                | Display Data/Command|
| STMPE_CS      | D3                | Touch Chip Select|

**Note**: Pin assignments can be modified in `src/polaroid-timer.ino` (lines 36-39).

### Temperature Sensor Wiring (Optional)

**DS18B20 Digital Sensor**:
- Red (VDD) → 3.3V
- Black (GND) → GND
- Yellow (Data) → D2
- 4.7kΩ pull-up resistor between VDD and Data

## Installation

### Method 1: Particle Workbench (Recommended)

1. Install [Particle Workbench](https://www.particle.io/workbench/) extension for VS Code
2. Clone or download this repository
3. Open the project folder in VS Code
4. Connect your Particle Argon via USB
5. Select your device: `Ctrl+Shift+P` → "Particle: Configure Project for Device"
6. Flash firmware: `Ctrl+Shift+P` → "Particle: Flash application (local)"

### Method 2: Particle CLI

```bash
# Install Particle CLI (if not already installed)
npm install -g particle-cli

# Login to Particle account
particle login

# Navigate to project directory
cd polaroid-timer

# Compile firmware
particle compile argon --saveTo firmware.bin

# Flash via USB (device in DFU mode)
particle flash --usb firmware.bin

# OR flash via cloud (device online)
particle flash YOUR_DEVICE_NAME firmware.bin
```

### Method 3: Particle Web IDE

1. Go to [Particle Web IDE](https://build.particle.io)
2. Create a new project named "polaroid-timer"
3. Copy contents of `src/polaroid-timer.ino` to main file
4. Add libraries via Libraries panel:
   - Adafruit_GFX_RK (v1.11.12)
   - Adafruit_HX8357_RK (v1.0.10)
   - Adafruit_STMPE610_RK (v1.0.1)
5. Flash to your device

## Supported Film Types

The timer includes temperature-compensated development times for:

| Film Type | Base Time | Temp Coefficient | Color Code | Notes |
|-----------|-----------|------------------|------------|-------|
| **FP-3000** | 90s @ 21°C | -3.0s/°C | Cyan | Fuji FP-3000B pack film |
| **BW** | 120s @ 21°C | -2.5s/°C | White | Polaroid Originals B&W |
| **FP-100** | 60s @ 21°C | -2.0s/°C | Green | Fuji FP-100C pack film |
| **108** | 60s @ 21°C | -2.0s/°C | Yellow | Polaroid/Fuji color pack |
| **669** | 90s @ 21°C | -2.0s/°C | Magenta | Polaroid 669 color pack |
| **55** | 15s @ 21°C | -0.5s/°C | Orange | Polaroid Type 55 P/N |

**Important**: These are starting values based on manufacturer specifications. Always calibrate with test shots for your specific film batches and storage conditions.

## Usage Guide

### First Time Setup

1. **WiFi Configuration** (Optional):
   - Edit `src/polaroid-timer.ino` lines 28-31
   - Add your WiFi credentials to the `wifiNetworks` array
   - Re-flash firmware
   - Device works offline if WiFi unavailable

2. **Temperature Sensor Setup** (Optional):
   - Connect sensor as per wiring diagram
   - Edit `readTemperature()` function (line 545)
   - Uncomment sensor-specific code
   - Device uses 80°F (26.7°C) fallback if no sensor

3. **Touch Calibration** (If needed):
   - If touch is inaccurate, adjust constants (lines 111-114)
   - See [Calibration](#calibration) section below

### Operating the Timer

#### Film Selection Screen

1. **Select Film Type**: Tap a colored film button
   - Each button shows film name and temperature-adjusted time
   - Example: "FP-3000 / 73s @ 80F"

2. **Monitor Temperature**: Top-right corner displays current temperature
   - Red asterisk (*) indicates sensor disconnected (using fallback temp)

3. **Start Timer**: Tap any film button to start a new timer
   - Timer appears in the active timers area below
   - Up to 8 simultaneous timers supported

#### Active Timer Display

Each timer shows:
- **Film Name**: Color-coded identifier (left side)
- **Remaining Time**: Countdown in MM:SS format (right side)
- **Progress Bar**: Dotted line indicates development progress (bottom)
- **Completion**: Flashes RED with "FINISHED" when complete

#### Removing Timers

- **Only finished timers can be removed** (safety feature)
- Tap a completed timer to remove it
- Active timers cannot be removed to prevent accidents

### Temperature Compensation

Development times automatically adjust based on temperature:

**Example Calculation** (FP-3000 film):
- Manufacturer base: 90 seconds at 21°C (70°F)
- Current temperature: 26.7°C (80°F)
- Temperature difference: +5.7°C
- Coefficient: -3.0 seconds per °C
- Adjustment: 5.7 × -3.0 = -17.1 seconds
- **Final time: 73 seconds**

Warmer temperatures accelerate chemical development (negative coefficient).

## Calibration

### Touch Screen Calibration

If touch inputs are offset or inaccurate:

1. Run a touch diagnostic sketch to find min/max values
2. Touch all four corners and note raw X/Y values
3. Update calibration constants in `src/polaroid-timer.ino`:

```cpp
#define TS_MINX [your_min_x]    // Line 111
#define TS_MINY [your_min_y]    // Line 112
#define TS_MAXX [your_max_x]    // Line 113
#define TS_MAXY [your_max_y]    // Line 114
```

4. Re-flash firmware and test

### Film Time Calibration

To customize development times for your film batches:

1. **Test Development**:
   - Use timer with default settings
   - Note actual temperature
   - Evaluate result (under/over/correct exposure)

2. **Adjust Database**:
   - Edit `filmDatabase` array (lines 78-86)
   - Modify `baseTime` (base seconds at 21°C)
   - Modify `tempCoefficient` (adjustment per °C)

```cpp
const FilmData filmDatabase[FILM_COUNT] = {
    // name,      baseTime, tempCoeff, color
    {"FP-3000",   95,       -3.0,      CYAN},  // Increased from 90s
    // ... other films
};
```

3. **Test Across Temperatures**:
   - Verify adjustments at multiple temperatures
   - Record results in a calibration log
   - Share findings with community

### Adding Custom Film Types

1. Increase `FILM_COUNT` enum (line 66)
2. Add new film entry to `filmDatabase` array (line 78)
3. Choose unique RGB565 color code
4. Test and document results

## Power Options

### USB Power (Development)
- Connect Particle Argon to computer via USB-C
- Stable 5V power supply
- Serial debugging available

### Battery Power (Field Use)
- Connect 3.7V LiPo battery to JST connector on Argon
- Recommended capacity: 1000-2000mAh
- Runtime: 4-8 hours depending on usage
- Charges automatically when USB connected

### External Power
- VIN pin: 3.6V - 5.5V DC input
- Use regulated power supply
- Polarity: Center positive

## Troubleshooting

### Display Issues

| Problem | Solution |
|---------|----------|
| Black screen | Check TFT_CS (D4) connection, verify 3.3V power |
| White screen | Check TFT_DC (D5) connection, verify SPI pins |
| Garbled display | Check SPI connections (SCK, MOSI, MISO) |
| Colors wrong | Display may require rotation adjustment |

### Touch Issues

| Problem | Solution |
|---------|----------|
| No touch response | Check STMPE_CS (D3) connection |
| Touch offset | Calibrate touch constants (lines 111-114) |
| Multiple triggers | Reduce touch sensitivity, clean screen |

### Timer Issues

| Problem | Solution |
|---------|----------|
| Wrong development times | Verify temperature reading, check film database |
| Timer not starting | Check serial output for "Maximum timers reached" |
| Cannot remove timer | Only finished timers can be removed (safety) |

### WiFi Issues

| Problem | Solution |
|---------|----------|
| Won't connect | Verify SSID/password in code, check 2.4GHz network |
| Slow startup | WiFi connection is non-blocking, device works offline |
| Frequent disconnects | Move closer to router, reduce WiFi power consumption |

## Development

### Project Structure

```
polaroid-timer/
├── src/
│   └── polaroid-timer.ino    # Main application (671 lines)
├── project.properties         # Particle dependencies
├── README.md                  # This file
├── claude.md                  # Implementation details for developers
├── firmware.bin              # Compiled binary (created during build)
└── flash.bat                 # Windows batch script for flashing
```

### Serial Debugging

Connect via serial at 115200 baud to see:
- Touch coordinates (raw and mapped)
- Timer events (add, remove, update)
- Temperature readings
- WiFi connection status
- System diagnostics

```bash
# Windows (PowerShell)
particle serial monitor

# macOS/Linux
screen /dev/cu.usbmodemXXXX 115200

# Or use Particle Workbench Serial Monitor
```

### Contributing

Contributions welcome! Areas of interest:

- **Film Timing Data**: Share calibrated times for different films/batches
- **Temperature Sensor Implementations**: Code examples for various sensors
- **UI Improvements**: Alternative layouts, dark mode, accessibility
- **Features**: Timer pause/resume, custom profiles, statistics
- **Documentation**: Tutorials, photos, videos

Please submit pull requests or open issues on GitHub.

## Future Enhancements

### Planned Features
- [ ] Buzzer/audio alerts on timer completion
- [ ] Pause/resume timer functionality
- [ ] Custom film profiles stored in EEPROM
- [ ] Development log saved to SD card
- [ ] Web-based configuration interface
- [ ] Mobile app companion (Bluetooth LE)
- [ ] Dark mode / night-friendly UI
- [ ] Humidity compensation
- [ ] Statistics and analytics

### Community Requests
- [ ] Landscape orientation support
- [ ] Timer editing (adjust mid-development)
- [ ] QR code scanning for film batch tracking
- [ ] Export development data to CSV
- [ ] Multi-language support

## Photography Tips

### Getting Consistent Results

1. **Calibrate First**: Always test with actual film before important shoots
2. **Bracket Times**: Try ±10-15 seconds from recommended times
3. **Temperature Matters**: Keep timer near film storage location
4. **Record Results**: Document successful times for future reference
5. **Batch Variations**: Different production batches may need adjustments
6. **Expired Film**: Often requires +20-50% longer development

### Best Practices

- Develop film at consistent temperatures when possible
- Shield developing film from strong light sources
- Use timer in low-light environments to protect film
- Store film at recommended temperatures (refrigerate when possible)
- Let timer and film equilibrate to same temperature before shooting

### Film-Specific Notes

- **FP-3000B**: Very sensitive to temperature, accurate timing critical
- **Polaroid Originals B&W**: Longer development generally improves contrast
- **Type 55**: Extremely temperature-sensitive, use thermometer
- **Expired Pack Film**: Start with +30s and adjust based on results

## Resources

### Documentation
- [Particle Argon Docs](https://docs.particle.io/argon/)
- [Adafruit TFT Guide](https://learn.adafruit.com/adafruit-3-5-tft-480x320-touch-shield)
- [Implementation Details](claude.md) - Developer documentation

### Community
- [Instant Film Photography Reddit](https://www.reddit.com/r/polaroid)
- [Film Photography Project](https://filmphotographyproject.com)
- [Impossible Project Community](https://www.polaroid.com/community)

### Film Suppliers
- [Polaroid Originals](https://www.polaroid.com) - Current production i-Type and 600 film
- [The Impossible Project](https://www.the-impossible-project.com) - Archived information
- [Fuji Instax](https://instax.com) - Instax film (not pack film)

## License

MIT License

Copyright (c) 2024 Polaroid Timer Project

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Acknowledgments

- Adafruit Industries for excellent hardware and libraries
- Particle for the cloud-connected IoT platform
- Instant film photography community for timing data and feedback
- Film photographers who contributed calibration data

---

**Built with care for the instant film photography community**

*Questions? Issues? Contributions? Visit our GitHub repository*
