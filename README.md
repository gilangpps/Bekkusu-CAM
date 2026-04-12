<div align="center">
  <h1>ベックス-CAM (Bekkusu-CAM)</h1>
  <p><strong>A tiny ESP32-CAM powered camera with a built-in retro Web UI, client-side image processing, and a classic physical click.</strong></p>
  <p><i>"sculpt 7.386% of the world (?)"</i></p>
</div>

---

Bekkusu-CAM turns a simple AI-Thinker ESP32-CAM module into a full-fledged standalone digital camera. No internet, no cloud, no app install required. It creates its own WiFi hotspot and serves a pixel-perfect Web UI directly from the chip. Connect, snap, and apply stunning retro aesthetics right in your browser!

## Features

- **Self-Hosted WiFi AP**: The camera acts as its own hotspot (`bekkusu-cam`). Connect using any device and head to `http://192.168.4.1`.
- **Retro Web Interface**: A beautifully crafted, responsive "Press Start 2P" pixel-art UI served 100% locally from the ESP32.
- **Physical Shutter Button**: Tactile photo capturing! Press the hardware button (GPIO 13) and the Web UI auto-syncs via status polling.
- **Dynamic LED Flash**: Automated pre-warm double-flash (GPIO 4) for consistent exposure and lighting.
- **Browser-Side Processing Engine**: Zero back-end image manipulation delay; dual mode filters applied via Javascript `<canvas>`.
- **Timestamped Downloads**: Every masterpiece is saved with precise capture time metadata (e.g., `bekkusu_jpn_20260311_143052.jpg`).
- **Buffer Flush Architecture**: Automatically flushes stale frames from the OV2640 sensor buffer ensuring fresh, non-laggy captures.
- **Fail-Safe Captures & Memory Management**: Features "retry" to wipe the last memory block, giving you a fast fresh start.

---

## 🎨 Processing Modes

The Web UI features a mode switch letting you toggle between two carefully crafted visual aesthetics:

### JPN Mode

The default mode. Accent color: japan red `#BC002D`. The "artsy ><" pane shows a 4-level posterized duotone mapping shadows to red and highlights to cream.

<p align="center">
  <img src="docs/bekkusu-cam-jpn.png" alt="bekkusu-cam JPN mode UI" width="720">
</p>

### VTG Mode

Vintage mode. Accent color: warm brown `#8B6F47`. The "vintage ~" pane applies film-like adjustments — desaturation, slight contrast, lifted blacks, and a warm color shift — keeping the image close to the original.

<p align="center">
  <img src="docs/bekkusu-cam-vtg.png" alt="bekkusu-cam VTG mode UI" width="720">
</p>

---

## Output Samples

|                               JPN (Japan Red Duotone)                                |                                  VTG (Vintage Film)                                  |
| :----------------------------------------------------------------------------------: | :----------------------------------------------------------------------------------: |
| <img src="docs/bekkusu_jpn_20260311_053616.jpg" alt="JPN output sample" width="320"> | <img src="docs/bekkusu_vtg_20260311_053714.jpg" alt="VTG output sample" width="320"> |
|                          `bekkusu_jpn_20260311_053616.jpg`                           |                          `bekkusu_vtg_20260311_053714.jpg`                           |

---

## Quick Start

### 1. Flash the Board

Open `main_v3/main_v3.ino` in your Arduino IDE or PlatformIO. The default credentials are ready out-of-the-box:

```cpp
#define AP_SSID "bekkusu-cam"
#define AP_PASS "04012025"
```

_(Feel free to update these to custom values before flashing!)_

**Board Settings:**

- **Board:** `AI Thinker ESP32-CAM`
- **Upload Speed:** `115200`
- **Partition Scheme:** `Huge APP (3MB No OTA / 1MB SPIFFS)`

### 2. Connect & Shoot

1. Power up your ESP32-CAM module.
2. Connect your smartphone, tablet, or laptop to the `bekkusu-cam` WiFi network (password: `04012025`).
3. Open your favorite web browser and navigate to `http://192.168.4.1`.
4. Tap **cheese!** on the screen OR press the physical button wired to GPIO 13.
5. Toggle between **JPN** and **VTG** using the top header switch to find your style.
6. Hit **yeay^^** to save the processed image to your device.
7. Not happy? Hit **retry** to clear memory and take another!

---

## Hardware Specs

| Component          | Specification                          |
| ------------------ | -------------------------------------- |
| **Board**          | AI-Thinker ESP32-CAM                   |
| **Sensor**         | OV2640 (Resolutions up to UXGA)        |
| **Default Res**    | UXGA (1600x1200) Capture Quality       |
| **Flash LED**      | GPIO 4                                 |
| **Capture Button** | GPIO 13 (Active LOW, internal pull-up) |
| **WiFi**           | 802.11 b/g/n — Access Point Mode       |

> **Note:** The camera utilizes `FRAMESIZE_UXGA` ensuring high quality full-resolution source inputs for the UI processing engine!

### Pin Map (AI-Thinker)

```text
D0-D7    : 5, 18, 19, 21, 36, 39, 34, 35
XCLK     : 0       PCLK  : 22
VSYNC    : 25      HREF  : 23
SDA      : 26      SCL   : 27
PWDN     : 32      RESET : -1 (unused)
```

---

## Quick Start

### 1. Configure credentials

Open `main_v3/main_v3.ino` and set your own AP name and password:

```cpp
#define AP_SSID "your-ssid"
#define AP_PASS "your-pass"
```

### 2. Flash

- Board: **AI Thinker ESP32-CAM**
- Upload speed: 115200
- Partition scheme: Huge APP (3MB No OTA / 1MB SPIFFS)

Use Arduino IDE or PlatformIO. Make sure you have the [ESP32 board package](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html) installed.

### 3. Connect and shoot

1. Power on the ESP32-CAM
2. Connect your phone/laptop to the WiFi network you configured
3. Open `http://192.168.4.1` in any browser
4. Press **cheese!** on screen or press the physical button on GPIO 13
5. Switch between **JPN** / **VTG** modes with the toggle in the header
6. Press **yeay^^** to download the processed image (timestamped filename)
7. Press **retry** to clear and start over

---

## Repository Structure

```text
bekkusu-CAM/
├── assets/                          # UI screenshots and image samples
├── main_v1/
│   └── main_v1.ino                  # v1.0 — basic capture + JPN duotone
├── main_v2/
│   └── main_v2.ino                  # v2.0 — physical button polling integration
├── main_v3/
│   └── main_v3.ino                  # v3.0 — dual modes, dynamic double-flash, API upgrades
└── README.md                        # Documentation
```

---

## HTTP Endpoints

| Route       | Method | Description                                                                    |
| ----------- | ------ | ------------------------------------------------------------------------------ |
| `/`         | GET    | Serves the full web UI (HTML + CSS + JS)                                       |
| `/capture`  | GET    | Triggers flash + capture, stores JPEG in memory                                |
| `/last.jpg` | GET    | Returns the last captured JPEG                                                 |
| `/download` | GET    | Returns last JPEG as attachment (fallback download)                            |
| `/status`   | GET    | Returns `{"count": N}` — browser polls this to detect physical button captures |
| `/retry`    | GET    | Clears the stored image from memory                                            |

---

## Processing Modes

### JPN (Japan Red Duotone)

Maps each pixel's luminance through a 4-level posterization curve between two colors:

| Parameter        | Value                             |
| ---------------- | --------------------------------- |
| Dark tone        | `rgb(188, 0, 45)` — japan red     |
| Light tone       | `rgb(255, 250, 240)` — cream/milk |
| Posterize levels | 4                                 |

### VTG (Vintage Film)

Applies per-pixel adjustments that preserve natural colors with a film-like character:

| Parameter   | Value          | Effect                           |
| ----------- | -------------- | -------------------------------- |
| Saturation  | 0.65           | ~35% desaturation for faded look |
| Contrast    | 1.10           | Slight contrast bump             |
| Brightness  | +5             | Tiny exposure lift               |
| Lift blacks | +18            | Milky/faded blacks               |
| Warm shift  | R+8, G-2, B-10 | Subtle warm amber tint           |

---

## Version History

| Version | What changed                                                               |
| ------- | -------------------------------------------------------------------------- |
| **v1**  | Base: AP mode, web UI, JPN duotone, cheese/save/retry                      |
| **v2**  | Physical button capture now updates website via `/status` polling          |
| **v3**  | JPN/VTG mode switcher, vintage film filter, timestamped download filenames |

---

<p align="center"><b>ベックス-CAM</b></p>
