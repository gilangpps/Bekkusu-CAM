# ベックス-CAM

> *mini-cam that sculpt 7.386% of the world (?)*

A tiny ESP32-CAM powered camera with a built-in web UI, physical shutter button, LED flash, and client-side image processing — all served from a self-hosted WiFi access point. No internet, no cloud, no app install. Just connect and shoot.

---

## Features

- **Self-hosted WiFi AP** — ESP32-CAM creates its own hotspot; connect any phone/laptop and open `http://192.168.4.1`
- **Web UI** — retro pixel-font interface (Press Start 2P) with live preview panes, served directly from the chip
- **Physical capture button** (GPIO 13) — press the hardware button to snap a photo; the website auto-detects and displays it via status polling
- **LED flash** (GPIO 4) — automatic flash pre-warm on every capture for consistent exposure
- **Two processing modes** switchable from the UI:
  - **JPN** — japan-red duotone posterization (default)
  - **VTG** — vintage film-style adjustment (subtle desaturation, warm tint, lifted blacks, soft contrast)
- **Timestamped filenames** — every download is named with the capture time, e.g. `bekkusu_jpn_20260311_143052.jpg`
- **Frame flush before capture** — discards stale frames from the sensor buffer so you always get a fresh shot
- **Retry with memory clear** — "retry" button wipes the last capture from memory and resets the UI

---

## Web UI

### JPN Mode

The default mode. Accent color: japan red `#BC002D`. The "artsy ><" pane shows a 4-level posterized duotone mapping shadows to red and highlights to cream.

<p align="center">
  <img src="assets/bekkusu-cam-jpn.png" alt="bekkusu-cam JPN mode UI" width="720">
</p>

### VTG Mode

Vintage mode. Accent color: warm brown `#8B6F47`. The "vintage ~" pane applies film-like adjustments — desaturation, slight contrast, lifted blacks, and a warm color shift — keeping the image close to the original.

<p align="center">
  <img src="assets/bekkusu-cam-vtg.png" alt="bekkusu-cam VTG mode UI" width="720">
</p>

---

## Output Samples

| JPN | VTG |
|:---:|:---:|
| <img src="assets/bekkusu_jpn_20260311_143052.jpg" alt="JPN output sample" width="320"> | <img src="assets/bekkusu_vtg_20260311_143052.jpg" alt="VTG output sample" width="320"> |
| `bekkusu_jpn_20260311_143052.jpg` | `bekkusu_vtg_20260311_143052.jpg` |

---

## Hardware

| Component | Detail |
|---|---|
| Board | AI-Thinker ESP32-CAM |
| Sensor | OV2640 |
| Resolution | QVGA (320x240) |
| Flash LED | GPIO 4 |
| Capture button | GPIO 13 (active LOW, internal pull-up) |
| WiFi | 802.11 b/g/n — Access Point mode |

### Pin Map (AI-Thinker)

```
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

## Project Structure

```
bekkusu-CAM/
  assets/
    bekkusu-cam-jpn.png          # GUI screenshot — JPN mode
    bekkusu-cam-vtg.png          # GUI screenshot — VTG mode
    bekkusu_jpn_20260311_143052.jpg   # sample JPN output
    bekkusu_vtg_20260311_143052.jpg   # sample VTG output
  main_v1/
    main_v1.ino                  # v1 — basic capture + JPN duotone
  main_v2/
    main_v2.ino                  # v2 — physical button polling fix
  main_v3/
    main_v3.ino                  # v3 — JPN/VTG modes + timestamped files
  README.md
```

---

## HTTP Endpoints

| Route | Method | Description |
|---|---|---|
| `/` | GET | Serves the full web UI (HTML + CSS + JS) |
| `/capture` | GET | Triggers flash + capture, stores JPEG in memory |
| `/last.jpg` | GET | Returns the last captured JPEG |
| `/download` | GET | Returns last JPEG as attachment (fallback download) |
| `/status` | GET | Returns `{"count": N}` — browser polls this to detect physical button captures |
| `/retry` | GET | Clears the stored image from memory |

---

## Processing Modes

### JPN (Japan Red Duotone)

Maps each pixel's luminance through a 4-level posterization curve between two colors:

| Parameter | Value |
|---|---|
| Dark tone | `rgb(188, 0, 45)` — japan red |
| Light tone | `rgb(255, 250, 240)` — cream/milk |
| Posterize levels | 4 |

### VTG (Vintage Film)

Applies per-pixel adjustments that preserve natural colors with a film-like character:

| Parameter | Value | Effect |
|---|---|---|
| Saturation | 0.65 | ~35% desaturation for faded look |
| Contrast | 1.10 | Slight contrast bump |
| Brightness | +5 | Tiny exposure lift |
| Lift blacks | +18 | Milky/faded blacks |
| Warm shift | R+8, G-2, B-10 | Subtle warm amber tint |

---

## Version History

| Version | What changed |
|---|---|
| **v1** | Base: AP mode, web UI, JPN duotone, cheese/save/retry |
| **v2** | Physical button capture now updates website via `/status` polling |
| **v3** | JPN/VTG mode switcher, vintage film filter, timestamped download filenames |

---

<p align="center"><b>ベックス-CAM</b></p>
