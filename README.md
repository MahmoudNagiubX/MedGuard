<a id="top"></a>

<p align="center">
  <img src="docs/images/banner.webp" alt="MedGuard: a pill box that shows you which drawer to open" width="100%" />
</p>

<p align="center">
  <a href="https://github.com/MahmoudNagiubX/medguard/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/MahmoudNagiubX/medguard/ci.yml?branch=main&style=flat-square&label=checks&logo=githubactions&logoColor=white" alt="Check status" /></a>
  <img src="https://img.shields.io/badge/status-prototype-BE1820?style=flat-square" alt="status: prototype" />
  <img src="https://img.shields.io/badge/controller-ESP32-BE1820?style=flat-square&logo=espressif&logoColor=white" alt="controller: ESP32" />
  <img src="https://img.shields.io/badge/works-offline-BE1820?style=flat-square" alt="works offline" />
</p>

<p align="center">
  <a href="#overview"><b>Overview</b></a> &nbsp;•&nbsp; <a href="#features"><b>Features</b></a> &nbsp;•&nbsp; <a href="#how-it-works"><b>How it works</b></a> &nbsp;•&nbsp; <a href="#hardware"><b>Hardware</b></a> &nbsp;•&nbsp; <a href="#getting-started"><b>Getting started</b></a> &nbsp;•&nbsp; <a href="#limitations"><b>Limitations</b></a>
</p>

## Overview

It's easy to take the wrong medicine, or forget whether you took it. MedGuard is a four-drawer box that sounds an alarm at the right time and lights the drawer to open.

It warns you if you open the wrong one, asks how much you took, and keeps count of what's left. It runs by itself, with no phone or internet.

<table>
  <tr>
    <td align="center" width="42%">
      <img src="docs/images/medguard.webp" alt="Red and white wooden box with a small screen, a number keypad and four white drawers" width="100%" /><br />
      <sub><b>The finished box</b></sub>
    </td>
    <td align="center" width="58%">
      <img src="docs/images/front-panel.webp" alt="Front panel with the lit screen showing the time and next dose, beside a 12-key keypad" width="100%" /><br />
      <sub><b>Screen and keypad</b></sub>
    </td>
  </tr>
</table>

> [!IMPORTANT]
> MedGuard is a student prototype, not a medical device. Don't rely on it for real medicine.

## Features

| Feature | What it does |
| :--- | :--- |
| **Timed reminders** | Follows a daily schedule of six doses across four drawers |
| **Guided drawer** | Blinks a green light on the right drawer until you open it |
| **Wrong-drawer warning** | Turns that drawer's light red and plays an error sound |
| **Dose confirmation** | Asks how many you took, then asks you to confirm |
| **Stock count** | Tracks each drawer, warns at 3 or fewer, and survives a power cut |
| **Missed doses** | Stops after 2 minutes and leaves the stock unchanged |

## How it works

```mermaid
%%{init: {'theme':'base','themeVariables':{'primaryColor':'#fde6e7','primaryTextColor':'#1b1f24','primaryBorderColor':'#be1820','lineColor':'#be1820','edgeLabelBackground':'#ffffff'}}}%%
flowchart TD
  T[Dose time] --> A[Alarm and green light]
  A -->|right drawer opened| C[Close the drawer]
  A -->|wrong drawer opened| W[Red light and error sound]
  W --> A
  A -->|2 minutes pass| M[Marked as missed]
  C --> Q[Enter how many you took]
  Q --> K[Confirm]
  K --> S[Stock updated and saved]
```

A drawer has to stay open for 3 seconds to count, so a knock doesn't end the reminder.

### Keypad

| Key | On the home screen | During a reminder |
| :---: | :--- | :--- |
| `1` to `4` | Start a test reminder for that drawer | |
| `5` | Show stock | |
| `6` | Show the next dose | |
| `9` | Reset stock | |
| `0` | Test the buzzer | |
| `#` | Set the time | Confirm the amount |
| `*` | | Mute the alarm, or clear the amount |

## Hardware

| Part | Used for |
| :--- | :--- |
| ESP32 development board | Runs everything |
| 1.3" SH1106 OLED | Screen |
| 4 × 3 keypad | Time, amount and menus |
| 4 push buttons | Sense whether each drawer is closed |
| 4 two-colour drawer lights | Green for the right drawer, red for a wrong one |
| Passive buzzer | Alarm and confirmation sounds |

Pin connections are in the [wiring guide](docs/wiring.md), and the box measurements are in the [enclosure drawing](hardware/enclosure-drawing.pdf).

## Built with

<p align="center">
  <img src="https://img.shields.io/badge/ESP32-BE1820?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32" />
  <img src="https://img.shields.io/badge/Arduino-BE1820?style=for-the-badge&logo=arduino&logoColor=white" alt="Arduino" />
  <img src="https://img.shields.io/badge/C%2B%2B-BE1820?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++" />
</p>

## Getting started

### 1. Install the tools

| Tool | Version |
| :--- | :--- |
| Arduino IDE | 2.x |
| `esp32` boards by Espressif | 3.x |
| Libraries | U8g2, Keypad |

### 2. Upload

1. Clone this repository and open `firmware/MedGuard/MedGuard.ino`.
2. Choose the **ESP32 Dev Module** board and upload.
3. Type the time as four digits, such as `0730`, and press `#`.

The sample names, times and stock are near the top of the sketch. Press `1` to try a reminder straight away.

### Run the tests

The tests run the real sketch on a computer with a pretend screen, keypad and drawers.

```bash
g++ -std=c++17 -Itests/stubs tests/test_medguard.cpp -o test_medguard && ./test_medguard
```

## Status

| Part | State |
| :--- | :--- |
| Box, screen and keypad | Built, shown in the photos |
| Reminder, stock and drawer logic | Passes all 21 automated checks |
| Reliability over days of use | **Not tested** |

## Limitations

- **It forgets the time when unplugged.** You set the clock by hand after every power cut.
- **Two doses can't overlap.** If one comes due while you're answering another, or while a menu is open, its reminder is skipped.
- **It knows the drawer moved, not what was taken.** The stock count relies on the number you enter.
- **The schedule is fixed in the code.** Changing it means uploading again.

---

<p align="center">
  Built by <a href="https://github.com/MahmoudNagiubX"><b>Mahmoud Nagiub</b></a>, Software Engineering student at the Egyptian Chinese University
  <br />
  <a href="https://github.com/MahmoudNagiubX">GitHub</a> &nbsp;•&nbsp; <a href="https://www.linkedin.com/in/mahmoudnagiubb/">LinkedIn</a> &nbsp;•&nbsp; <a href="#top">Back to top</a>
</p>
