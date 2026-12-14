# My First Virtual Pet (MFVP)

A toddler-oriented handheld virtual pet powered by an **ESP32-S3**, an LCD touch screen, an NFC reader, and a questionable amount of hand-soldered protoboard.

Read my [blog post](http://joshhummel.com/blog/mfvp/) for more background and non-technical details. 

> **Disclaimer:** This is not a step-by-step build guide, and I would actively argue against trying to replicate it 1:1. I started this with zero electronics experience, barely knew C, and scoped it way too large—essentially building a single-purpose Game Boy with NFC so my toddler could have a virtual pet without failure states or mobile app brainrot. Take it as inspiration (or a cautionary tale) rather than authority.

## Features & Gameplay

Designed around simple inputs, physical interaction, and zero fail states:

* **Touch Movement & Interaction:** Tap grid cells to move around single-screen levels or trigger environmental props (sirens, farm gates, etc.). Tap a character holding an item to use/consume it or toss toys to nearby NPCs.
* **6 Distinct Worlds:** Navigate between the **Park**, **Garden**, **Train Station**, **City**, **Construction Site**, and **Farm** via animated level transitions.
* **NFC Spawning:** Scan physical NFC cards or figurines over the built-in reader to spawn NPCs, food, and toys directly into the scene.
* **Hardware Controls & Cleanup:** Drop unwanted items into the in-game bin, or use physical buttons to clear the board or corral NPCs toward the player. Includes a physical volume potentiometer and a hardware switch (`SWITCH_A`) to toggle character cravings.
* **Autonomous Sandbox:** NPCs roam, eat, and play with toys on their own.

## Hardware

To keep the handheld compact without designing a custom PCB for my very first electronics project, I crammed everything into a **multi-layer protoboard sandwich** using male/female header pins. Building and debugging inside tight clearances was unnecessarily painful - I would strongly consider a custom PCB or modular connectors next time.

The enclosure is a basic hand-cut mix of plywood (back), masonite/hardboard (sides), and clear perspex (top).

### Bill of Materials & Peripherals

| Component | Interface / Bus | Role |
| :--- | :--- | :--- |
| **ESP32-S3 Dev Board** | — | Main microcontroller (cheap, poorly documented AliExpress special) |
| **3.5" TFT LCD (480x320)** | SPI (`SPI2_HOST`) | Primary display (`ILI9488`) |
| **Resistive Touch** | SPI (`SPI2_HOST`) | Touch input (`XPT2046`) |
| **Micro SD Card Reader** | Dedicated SPI (`SPI3_HOST`) | Stores game assets/data on a separate bus to avoid display contention |
| **PN532 NFC Reader** | I2C (`I2C_NUM_0`) | Reads physical toy figurines and cards |
| **MAX98357A Audio Amp** | I2S (`I2S_NUM_1`) | Speaker output |
| **DRV2605 Haptic Driver** | I2C (`I2C_NUM_0`) | ERM motor tactile feedback |
| **12x WS2812B RGB LEDs** | GPIO + High-side `AO3401` P-MOSFET | SMD ring around the NFC antenna, switched post-boot to avoid rail dip |
| **SN74HCT245** | — | 3.3V-to-5V level shifting for the LEDs and power switch |
| **TP4056** | — | LiPo battery charging and status LEDs |
| **MT3608 Boost Converter** | — | 5V rail from LiPo. *Note: The pre-built module didn't fit, so I desoldered the microscopic IC and mounted it directly onto header pins.* |
| **Physical Controls** | GPIO / ADC | 2 tactile buttons, 1 toggle switch, and 1 volume potentiometer |

### Pinout Reference

<details>
<summary>Click to expand GPIO mapping</summary>

| Peripheral | Signal | GPIO |
| :--- | :--- | :--- |
| **Display & Touch (`SPI2_HOST`)** | `MOSI` / `MISO` / `CLK` | `42` / `2` / `40` |
| | `TFT_CS` / `TFT_DC` / `TFT_RST` | `45` / `39` / `38` |
| | `TOUCH_CS` / `TOUCH_IRQ` | `41` / `1` |
| | `LCD_ACTIVATOR` | `47` |
| **SD Card (`SPI3_HOST`)** | `MOSI` / `MISO` / `CLK` / `CS` | `6` / `4` / `5` / `7` |
| **NFC & Haptics (`I2C_NUM_0`)** | `SDA` / `SCL` | `13` / `10` |
| | `NFC_IRQ` / `NFC_RST` | `11` / `12` |
| **Audio (`I2S_NUM_1`)** | `DIN` / `BCLK` / `LRC` | `17` / `16` / `15` |
| **WS2812B LED Ring** | `LED_DATA` / `LED_ACTIVATOR` | `18` / `8` |
| **Inputs** | `BTN_A` / `BTN_B` / `SWITCH_A` | `46` / `9` / `14` |
| | `POT_A` | `ADC1_CH2` (GPIO `3`) |

</details>

## Software & Architecture

Built on **ESP-IDF v5.5.1** and **LVGL v8.4.0**. Coming from full-stack web development, adapting to strict microcontroller RAM limits, manual memory management, and bidirectional multi-threading was a trial by fire—complete with plenty of late-night segfaults.

* **Graphics & UI (`LVGL`):** Used for out-of-the-box display/touch integration, partial screen refreshes, and image byte formats. Coercing a UI library into handling spritesheet-style game animations took some work, though it got the project off the ground fast.
* **Decoupled Multi-Threading & Event Bus:** Separates long-running graphics and gameplay loops, communicating across hardware drivers and game state via a central `event_bus` and event queues.
* **Memory Management:** Custom `sprite_manager` with reference-counted caching keeps graphics and audio buffers predictable within tight memory budgets.
* **Custom Audio Mixer (`sound`):** Lightweight custom I2S audio mixer written from scratch after existing ESP-IDF audio libraries proved too heavy or rigid.
* **Asset Pipeline:** Raw tilemaps exported from [Sprite Fusion](https://www.spritefusion.com/editor) are processed via scripts that convert JSON manifests/scenes into **CBOR** (`espressif/cbor`) and pack audio/image assets for fast SD card loading.

### Project Structure

```text
components/
├── button_input/     # Tactile button and hardware switch handling
├── datafiles/        # CBOR manifest and scene file parsing
├── display/          # ILI9488 LCD initialization and SPI driver setup
├── drv2605/          # I2C haptic motor driver
├── encoder_input/    # Rotary encoder support
├── event_bus/        # Central pub/sub event system across threads
├── game_state/       # Global state tracking
├── hw_i2c/           # Shared I2C bus initialization
├── hw_spi/           # Dual SPI host configuration (Display vs. SD)
├── ledstrip/         # WS2812B NeoPixel ring control
├── lvgl_fs/          # Custom LVGL filesystem bridge for SD assets
├── lvgl_port/        # LVGL tick, task loop, and display/touch bindings
├── nfc/              # PN532 tag polling and interrupt handling
├── pot_input/        # ADC potentiometer reading (volume control)
├── scene/            # Core game engine (pathfinding, entity logic, animations, rendering)
├── sound/            # Custom I2S audio mixer
├── sprite_manager/   # Reference-counted asset caching
├── storage/          # SD card SPI/MMC initialization
└── touch/            # XPT2046 resistive touch controller
```

### Dependencies

Managed via the ESP-IDF Component Manager (idf_component.yml):
* idf (5.5.1)
* lvgl/lvgl (8.4.0)
* atanisoft/esp_lcd_ili9488 (1.1.0)
* atanisoft/esp_lcd_touch_xpt2046 (1.0.6)
* espressif/cbor (0.6.1~4)
* garag/esp-idf-pn532 (0.2.0)
* zorxx/neopixel (1.0.10)

## Known Limitations & Future Ideas

I intentionally kept the scope capped so I could finish it before my kid outgrew it, leaving a few rough edges:
* 2.5D Depth & Pathfinding: Y-sorting is rudimentary, requiring clunky pathing blockers around objects like fences so characters don't walk weirdly through them. Directional blocking in scene_pathfinding would unlock much better level layouts.
* Datafile Duplication: Scene files are fairly barebones—placing multiple instances of complex entities (like sheep) currently requires duplicating their full definitions.
* Asset Tooling: Replacing the current script-based pipeline with a unified web UI for managing tilemaps, sprites, and entity manifests would make level creation far less tedious.
* Enclosure: Replacing the hand-cut wood/perspex box with a proper 3D-printed shell.