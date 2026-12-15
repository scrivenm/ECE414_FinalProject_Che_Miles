
# Tilt-Controlled Maze Game

**ECE 414: Embedded Systems | Lafayette College | Fall 2026**

**Developers:** Miles Scriven-Davis and Che Li

## Project Overview

The Tilt-Controlled Maze Game is a portable handheld gaming console built using the Raspberry Pi Pico. Players navigate a virtual ball through a randomly generated maze by physically tilting the device.

The system combines real-time motion sensing, physics simulation, collision detection, graphical rendering, and haptic feedback to recreate the experience of a traditional marble maze game.

## Features

- Real-time tilt-based movement using the MPU6050.
- Procedurally generated maze layouts.
- Six staggered maze barriers with randomized openings.
- Three moving obstacles.
- Physics-based movement and wall collision detection.
- Differential rendering to minimize screen flickering.
- Haptic feedback during collisions, victory, and defeat.
- Touchscreen functionality to restart the game.
- Portable battery-powered operation.
- Custom 3D-printed enclosure.

## Hardware Requirements

| Component | Quantity |
|---|---:|
| Raspberry Pi Pico (RP2040) | 1 |
| MPU6050 IMU | 1 |
| Adafruit 2.4-inch ILI9341 TFT Touchscreen | 1 |
| Adafruit DRV2605L Haptic Motor Controller | 1 |
| Coin Vibration Motor | 1 |
| 3xAA Battery Holder with Switch | 1 |
| AA Batteries | 3 |
| Breadboard | 1 |
| Jumper Wires | As needed |
| Micro-USB Data Cable | 1 |
| 3D-Printed Enclosure | 1 |

## Hardware Connections

| Pico GPIO | Signal | Connected Component |
|---|---|---|
| GP4 | SDA | MPU6050 and DRV2605L |
| GP5 | SCL | MPU6050 and DRV2605L |
| GP16 | LCD_DC | TFT LCD |
| GP17 | LCD_SCK | TFT LCD |
| GP18 | LCD_CS | TFT LCD |
| GP19 | LCD_MOSI | TFT LCD |
| GP20 | LCD_RESET | TFT LCD |
| GP21 | Y- | Touchscreen |
| GP22 | X+ | Touchscreen |
| GP26 | X- / ADC0 | Touchscreen |
| GP27 | Y+ / ADC1 | Touchscreen |
| VSYS | Power Input | Battery Power Circuit |
| GND | Ground | Common Ground |

The MPU6050 and DRV2605L share the I2C0 communication bus operating at 100 kHz.

- MPU6050 I2C address: `0x68`
- DRV2605L I2C address: `0x5A`

The vibration motor connects to the DRV2605L motor outputs rather than directly to the Raspberry Pi Pico.

Verify peripheral supply voltages and battery wiring before powering the system. Do not connect the battery directly to the Pico's 3V3 pin.

## Software Requirements

- Raspberry Pi Pico C/C++ SDK 2.3.1
- ARM GNU Embedded Toolchain
- CMake 3.13 or later
- Ninja
- Git
- Picotool 2.3.1
- Visual Studio Code (recommended)

The Raspberry Pi Pico extension for Visual Studio Code can be used to install and configure the required development tools.

## Build Instructions

### 1. Clone the Repository

```bash
git clone https://github.com/scrivenm/ECE414_FinalProject_Che_Miles.git
cd ECE414_FinalProject_Che_Miles/tilt_maze
```

### 2. Install the Pico SDK

If the Pico SDK is not already installed:

```bash
git clone --branch 2.3.1 https://github.com/raspberrypi/pico-sdk.git
cd pico-sdk
git submodule update --init --recursive
cd ..
```

### 3. Configure the Project

Replace `/path/to/pico-sdk` with the actual location of your Pico SDK.

```bash
cmake -S . -B build-local -G Ninja -DPICO_BOARD=pico -DPICO_SDK_PATH=/path/to/pico-sdk
```

### 4. Compile the Firmware

```bash
cmake --build build-local
```

The compiled firmware file will be located at:

```text
build-local/Lab5.uf2
```

The firmware retains the `Lab5` executable name from the original course project configuration.

## Flashing the Raspberry Pi Pico

1. Disconnect the battery power supply.
2. Hold down the BOOTSEL button on the Raspberry Pi Pico.
3. Connect the Pico to your computer using a Micro-USB data cable.
4. Release BOOTSEL once the `RPI-RP2` drive appears.
5. Copy `Lab5.uf2` onto the drive.
6. The Raspberry Pi Pico will automatically reboot and execute the firmware.

## Running the Game

1. Place the console on a flat, stationary surface.
2. Power on the device and allow the MPU6050 to complete its startup calibration.
3. Wait for the randomly generated maze to appear.
4. Tilt the console to control the red ball.
5. Navigate through the blue maze walls while avoiding moving yellow obstacles.
6. Reach the green goal to win.
7. Tap the touchscreen after winning or losing to generate a new maze.

For portable operation, disconnect the USB cable and connect the verified battery power circuit.

## Firmware Architecture

The firmware is organized around several primary functions:

- Motion sensing and accelerometer calibration.
- Procedural maze generation.
- Physics simulation and collision detection.
- Moving obstacle management.
- Graphical rendering.
- Haptic feedback.
- Finite-state machine control.

The physics engine uses a fixed 20 ms timestep. Actual loop frequency depends on sensor communication, processing, rendering, and scheduling overhead.

## Finite-State Machine

| State | Description |
|---|---|
| `GAME_INIT` | Generates a new maze and initializes game variables. |
| `GAME_PLAYING` | Processes motion data, physics, collisions, and graphics. |
| `GAME_OVER` | Displays the defeat screen after contact with a moving obstacle. |
| `GAME_WIN` | Displays the victory screen when the ball reaches the goal. |
| `GAME_RESET` | Returns the system to initialization to begin a new game. |

## Repository Structure

```text
ECE414_FinalProject_Che_Miles/
├── README.md
└── tilt_maze/
    ├── main.c
    ├── CMakeLists.txt
    ├── pico_sdk_import.cmake
    ├── TFTMaster.c
    ├── TFTMaster.h
    ├── TouchScreen.c
    ├── TouchScreen.h
    ├── ts_lcd.c
    ├── ts_lcd.h
    ├── glcdfont.c
    ├── SPIPIO.pio
    └── build/
```

| File | Purpose |
|---|---|
| `main.c` | Game logic, physics, maze generation, sensor communication, and haptic feedback. |
| `TFTMaster.c/.h` | LCD graphics and rendering functions. |
| `TouchScreen.c/.h` | Touchscreen input processing. |
| `ts_lcd.c/.h` | Touchscreen and display interface. |
| `SPIPIO.pio` | PIO-based SPI communication. |
| `glcdfont.c` | Character font data for the LCD. |
| `CMakeLists.txt` | Project build configuration. |
| `pico_sdk_import.cmake` | Raspberry Pi Pico SDK integration. |

## Troubleshooting

| Problem | Possible Solution |
|---|---|
| Ball moves while the console is flat | Restart the device on a level surface to recalibrate the MPU6050. |
| LCD does not display graphics | Verify SPI connections, power, reset, and backlight wiring. |
| Motion sensor does not respond | Check I2C connections and device address. |
| Vibration motor does not activate | Verify DRV2605L connections and motor wiring. |
| Firmware fails to compile | Verify SDK installation, toolchain configuration, and CMake paths. |
| Pico does not appear as a USB drive | Repeat the BOOTSEL procedure using a USB data cable. |

## Team Contributions

### Miles Scriven-Davis

- Repository and project initialization.
- MPU6050 integration.
- CMake configuration and firmware initialization.
- Original maze design.
- Procedural maze randomization and layout redesign.
- Collision detection modifications.
- Firmware testing and technical documentation.

### Che Li

- LCD graphics and differential rendering.
- Moving obstacle implementation.
- DRV2605L haptic feedback integration.
- Portable hardware assembly.
- 3D-printed enclosure development.
- System integration and testing.

## Demonstration Video

[Watch the Tilt-Controlled Maze Game demonstration](https://drive.google.com/file/d/1MqlxNLbIgiOAPNFrWVJBcEZNiuFRR5ta/view?usp=sharing)

## References and Acknowledgments

- [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk)
- [Adafruit DRV2605L Haptic Motor Controller](https://www.adafruit.com/product/2305)
- [Texas Instruments DRV2605L Documentation](https://www.ti.com/product/DRV2605L)
- ECE 414 course-provided LCD, SPI, and touchscreen drivers.

Developed as a final project for ECE 414: Embedded Systems at Lafayette College.
