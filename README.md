# Talking Pulse Oximeter

**THIS IS MY COLLEGE FINAL YEAR PROECT**


A low-cost, voice-guided pulse oximeter for visually impaired and sighted users alike. Final year project, built for Thaaikarangal Charitable Trust (welfare of blind and visually impaired people). Build cost: under ₹1,500 (commercial ones sell for ₹2,000 to ₹5,000).

> Hobby and student project. **Not a medical device.** Do not use it for medical decisions.

![Working device](images/Working.png)

## Why
A visit to a visually impaired orphanage showed me that separate "special needs" products make users feel isolated. I wanted one device that sighted and visually impaired people can both use.

## How it works
It measures SpO₂ and heart rate, shows them on an OLED screen and announces them out loud. It runs by itself with no buttons: INIT → WAIT_FINGER → COUNTING → SHOWING.

## Parts
- **MCU:** Seeed Studio XIAO ESP32-S3
- **Sensor:** MAX30102 (red 660 nm and infrared 940 nm, reflective)
- **Display:** SH1106 128×64 OLED (U8g2 library)
- **Audio:** DFPlayer Mini + 3W speaker (pre-recorded WAV files)
- **Bus:** OLED and MAX30102 on I²C at 400 kHz, DFPlayer on UART1

## Testing
Tested on 18 healthy adults (ages 18 to 58). SpO₂ mean absolute error was 2.72 percentage points (MAPE 2.78%). Best-case heart rate was within ±1 BPM. Every subject finished a measurement using voice prompts alone.
Reference device used: [Noise Smart watch].
**COMPARISION**
![Comparison with smartwatch](images/v2/smartwatch-comparison.jpg)
**TESTING**
![Testing](images/v2/testing.jpg)
**CIRCUIT**
![Circuit](images/Circuit.png)

Demo video: [Soon launch in my YouTube]

## What went wrong (honest notes)
- Arduino Nano was too slow for the sensor, so I moved to ESP32-C3 and then ESP32-S3.
- The OLED needed the U8g2 library to work properly.
- The reflective sensor took a lot of trial and error. I burned 2 sensors and 1 MCU.
- The real development cost was higher than ₹1,500 because of those losses.

## Built with AI help
I chose the hardware, wired and tested everything, and fixed the problems. The firmware was written with Claude (AI) from my requirements.
## Version history

| Version | MCU | Result |
|---------|-----|--------|
| v1 | Arduino Nano | Could not handle the sensor's sampling rate |
| v2 | ESP32-C3 | Better, but not the final choice |
| v3 (final) | XIAO ESP32-S3 | Stable, working build |

![v1 with Arduino Nano](images/v1/arduino-nano1.jpg)
*v1: first test with Arduino Nano*
## Next steps
A custom KiCad PCB (Gerber files are in `hardware/`) and a 3D-printed FreeCAD enclosure.

## Contact
![LinkDn].(https://www.linkedin.com/in/s-abdullah741/) 
