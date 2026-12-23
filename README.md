<a id="top"></a>

<p align="center">
  <img src="docs/images/banner.webp" alt="MedGuard: a medicine box that lights up the drawer you need" width="100%" />
</p>

<p align="center">
  <a href="https://github.com/MahmoudNagiubX/MedGuard/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/MahmoudNagiubX/MedGuard/ci.yml?branch=main&style=flat-square&label=checks&logo=githubactions&logoColor=white" alt="Check status" /></a>
  <img src="https://img.shields.io/badge/IEEE%20SSCS%20Arduino%20Contest-2026%20finalist-BE1820?style=flat-square" alt="2026 IEEE SSCS Arduino Contest finalist" />
  <img src="https://img.shields.io/badge/controller-ESP32-BE1820?style=flat-square&logo=espressif&logoColor=white" alt="Controller: ESP32" />
  <img src="https://img.shields.io/badge/code-Arduino-BE1820?style=flat-square&logo=arduino&logoColor=white" alt="Code: Arduino" />
</p>

<p align="center">
  <a href="#the-contest">The contest</a> &nbsp;·&nbsp; <a href="#how-it-works">How it works</a> &nbsp;·&nbsp; <a href="#hardware">Hardware</a> &nbsp;·&nbsp; <a href="#try-it">Try it</a> &nbsp;·&nbsp; <a href="#status">Status</a>
</p>

It's easy to take the wrong medicine, or forget whether you took it. MedGuard is a four-drawer box that sounds an alarm at the right time and lights the drawer to open.

- **Guides you.** A green light blinks on the right drawer until you open it.
- **Catches mistakes.** Opening the wrong drawer turns its light red and plays an error sound.
- **Keeps count.** You confirm how many you took, and it warns you when a drawer runs low.
- **Works alone.** It needs no phone and no internet.

> [!IMPORTANT]
> MedGuard is a student prototype, not a medical device. Don't rely on it for real medicine.

<p align="center">
  <img src="docs/images/medguard-desk.webp" alt="The finished MedGuard box on a desk between a laptop and a monitor that show the project" width="100%" /><br />
  <sub><b>The finished box, with its presentation on both screens</b></sub>
</p>

## The contest

**MedGuard was a finalist in the 2026 IEEE SSCS Arduino Contest**, in the post-secondary category.

<table>
  <tr>
    <td valign="middle" width="58%">
      <img src="docs/images/certificate.webp" alt="Certificate presented to Mahmoud Ahmed Nagiub for being selected as a finalist in the 2026 Post-Secondary IEEE SSCS Arduino Contest" width="100%" />
    </td>
    <td valign="middle" width="42%">
      The <a href="https://sscs.ieee.org/education/sscs-arduino-contest/">SSCS Arduino Contest</a> is a yearly worldwide competition for students, run by the IEEE Solid-State Circuits Society.<br /><br />
      The 2026 theme was <b>Smart Solutions to Daily Challenges</b>: projects that make daily life smoother, smarter and more sustainable.<br /><br />
      Each team sent a three-minute video with a live demo and one problem they had solved.
    </td>
  </tr>
</table>

## How it works

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/animated/reminder-dark.svg" />
    <img src="docs/animated/reminder-light.svg" alt="At 08:00 the alarm sounds, drawer 2 blinks green and opens, and the new count is saved." width="100%" />
  </picture>
</p>

<p align="center">
  <img src="docs/images/screens.webp" alt="Four MedGuard screens: medicine time, wrong drawer, enter quantity and dose complete" width="100%" /><br />
  <sub>The real screens, drawn by the firmware with sample names</sub>
</p>

1. **The alarm sounds** at the set time, and the right drawer's light blinks green.
2. **You open the drawer.** It has to stay open for 3 seconds, so a knock doesn't count.
3. **You close it and type the amount** on the keypad, then confirm.
4. **The count is saved,** and it survives a power cut.

If nobody answers within 2 minutes, the dose is marked as missed and the count stays the same.

## Hardware

<table>
  <tr>
    <td align="center" valign="top" width="42%">
      <img src="docs/images/medguard.webp" alt="The red and white MedGuard box with its screen, keypad and four drawers" width="100%" />
    </td>
    <td valign="top" width="58%">
      <b>ESP32 development board</b><br />Runs everything<br /><br />
      <b>1.3" SH1106 OLED</b><br />Shows the time, the next dose and what to do<br /><br />
      <b>4 × 3 keypad</b><br />For the time, the amount and the menus<br /><br />
      <b>4 push buttons</b><br />Sense whether each drawer is closed<br /><br />
      <b>4 two-colour lights</b><br />Green for the right drawer, red for a wrong one<br /><br />
      <b>Passive buzzer</b><br />Alarm and confirmation sounds<br /><br />
      <a href="docs/wiring.md">Wiring guide</a> &nbsp;·&nbsp; <a href="hardware/enclosure-drawing.pdf">Box drawing</a>
    </td>
  </tr>
</table>

## Try it

### 1. Install the tools

- Arduino IDE 2.x with the `esp32` boards by Espressif, version 3.x
- Libraries: U8g2 and Keypad

### 2. Upload

1. Clone this repository and open `firmware/MedGuard/MedGuard.ino`.
2. Choose the **ESP32 Dev Module** board and upload.
3. Type the time as four digits, such as `0730`, and press `#`.
4. Press `1` to try a reminder straight away.

The sample names, times and counts are near the top of the sketch.

<details>
<summary><b>All the keys</b></summary>
<br />

| Key | On the home screen | During a reminder |
| :---: | :--- | :--- |
| `1` to `4` | Start a test reminder for that drawer | |
| `5` | Show stock | |
| `6` | Show the next dose | |
| `9` | Reset stock | |
| `0` | Test the buzzer | |
| `#` | Set the time | Confirm the amount |
| `*` | | Mute the alarm, or clear the amount |

</details>

<details>
<summary><b>Run the tests</b></summary>
<br />

The tests run the real sketch on a computer with a pretend screen, keypad and drawers.

```bash
g++ -std=c++17 -Itests/stubs tests/test_medguard.cpp -o test_medguard && ./test_medguard
```

</details>

## Status

| | |
| :--- | :--- |
| **Box, screen and keypad** | Built, shown in the photos |
| **Reminders, stock and drawers** | Pass all 22 automated checks |
| **Not tested** | Reliability over days of use |

- **It forgets the time when unplugged.** You set the clock by hand after every power cut.
- **Two doses can't overlap.** If one comes due while you're answering another, or while a menu is open, it is skipped.
- **It knows the drawer moved, not what was taken.** The count relies on the number you type.
- **The schedule is fixed in the code.** Changing it means uploading again.

---

<p align="center">
  Built by <a href="https://github.com/MahmoudNagiubX"><b>Mahmoud Nagiub</b></a>, Software Engineering student at the Egyptian Chinese University
  <br />
  <a href="https://github.com/MahmoudNagiubX">GitHub</a> &nbsp;·&nbsp; <a href="https://www.linkedin.com/in/mahmoudnagiubb/">LinkedIn</a> &nbsp;·&nbsp; <a href="#top">Back to top</a>
</p>
