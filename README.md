# Talking Pulse Oximeter

A **DIY, educational voice-enabled pulse oximeter prototype** built for visually impaired, elderly, and low-light users. It estimates SpO₂ and heart rate non-invasively, displays status on an OLED screen, and announces readings aloud without requiring caregiver assistance.

> **Disclaimer:** This is a DIY academic/educational prototype—**not a certified medical device**. Do not use it for medical diagnosis or treatment. Prototype readings were informally benchmarked against a commercial smartwatch.

## Key Features
- **Automated State Machine:** Finger detection (`IR >= 5000`) → 30-second sampling window → voice & OLED output → auto-reset.
- **Voice Announcements:** DFPlayer Mini plays 36 pre-recorded WAV prompts from microSD over Hardware UART1 (9600 baud).
- **Visual Feedback:** SH1106 128×64 OLED (I²C `0x3C`) shows countdown, progress, and readings.
- **Low-Cost & Accessible:** Built with off-the-shelf components (`< ₹1500` BOM).

## Hardware Used
- **MCU:** Seeed Studio XIAO ESP32-S3 (240 MHz dual-core, 8 MB Flash + 8 MB PSRAM, BLE/Wi-Fi)
- **PPG Sensor:** MAX30102 (I²C `0x57`, 400 Hz sampling, Red 660 nm / IR 940 nm)
- **Display:** SH1106 128×64 OLED (`U8g2`)
- **Audio:** DFPlayer Mini + microSD (FAT32) + speaker + `1kΩ` TX protection resistor
- **Power:** Li-Po / USB 5V with 3.3V regulation

## Firmware & AI Attribution
- **AI-Generated Code:** The firmware in this repository was generated with **Claude**; the author has not independently audited or verified the low-level implementation details.
- **Intended Behavior (from project notes):** Polls MAX30102 FIFO (`particleSensor.check()`), detects peaks with `checkForBeat()`, computes instantaneous BPM (`60000 / IBI`) with `40–200 BPM` filtering and a 6-sample moving average, and estimates SpO₂ via `constrain(110 - 25 * (Red / IR), 85, 100)` over a 30-second window using non-blocking `millis()` timers.

## DIY Prototype Benchmark (vs. Smartwatch)
- Benchmarked on a small test group as a student project (not clinical validation).
- **SpO₂:** MAE `2.72 %pts`, MAPE `2.78%`, Bias `-3.8 %pts`, Pearson `r ≈ 0.71` (motion caused larger errors).
- **Heart Rate:** Reference mean `80.2 BPM` vs. prototype mean `75.8 BPM` (best `±1 BPM`, worst `28 BPM` off under motion).

## Repository Contents
- `firmware/` — Claude-generated ESP32-S3 source code (unverified by author)
- `hardware/` — KiCad schematic/PCB and FreeCAD enclosure files
- `docs/` — Presentation (`TalkingPulseOximeter.pptx`), report, and prototype photos

## Future Scope
- Manual code review and hardware/pin audit
- Custom KiCad PCB & enclosure revision
- Multilingual voice packs (Tamil, Hindi, English)
- BLE data logging and on-device trend analytics
