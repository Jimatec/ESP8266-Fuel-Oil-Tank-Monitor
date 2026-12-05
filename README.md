# ESP8266 Fuel Oil Tank Monitor

[English](README.md) | [Français](README_FR.md)

## Overview

Ultrasonic monitor for a rectangular domestic heating oil tank, using a Wemos D1, JSN-SR04T, MQTT Discovery and Home Assistant.

The original PLA mount has been in service since approximately 2023 with no observed degradation after three years (author's field experience, not formal qualification).

## Main features

- Non-contact ultrasonic level measurement
- ESP8266 Wemos D1 controller
- JSN-SR04T ultrasonic sensor
- Advanced measurement filtering
- Automatic refill detection
- Liquid volume in litres
- Tank filling percentage
- Wi-Fi and MQTT communication
- Home Assistant MQTT Discovery
- Embedded web interface
- Configurable tank dimensions
- EEPROM configuration storage
- OTA firmware updates
- Original 3D-printed sensor mount
- Three years of real-world operation

## Other applications

Although originally designed and tested for domestic heating oil tanks, this non-contact ultrasonic monitoring system can also be used for other compatible liquids, including:

- Rainwater harvesting tanks
- Water storage tanks
- Garden irrigation tanks
- Other compatible liquid storage tanks

Tank dimensions are configurable through the embedded web interface.

The current firmware calculates the liquid volume for rectangular tanks. Other applications have not been tested by the author.

## Installation

Install Arduino IDE, the ESP8266 core, PubSubClient and ArduinoJson (v6 API).

Select the Wemos D1 board matching your hardware.

Open the sketch in `firmware/Jauge_Fioul_MQTT_V5/`, enter your Wi-Fi and MQTT credentials and adjust the example static IP, gateway, DNS and subnet.

Upload over USB.

Set internal tank dimensions and sensor offset in `/config` (cm).

Default dimensions are prototype settings, not universal values.

Enable MQTT Discovery in Home Assistant.

## Measurement

Five readings, at least two valid readings between 15 and 250 cm, median and offset, exponential smoothing with alpha 0.10.

A distance decrease greater than 3 cm triggers refill confirmation over three cycles with 1.5 cm tolerance.

Other deviations above 12 cm are rejected.

Default interval: 120 s.

Volume in litres = length × width × liquid height / 1000 (cm).

Observe the actual sensor blind zone.

## Web interface

| URL | Function |
| --- | --- |
| `/` | Current status |
| `/json` | JSON data |
| `/config` | EEPROM settings |
| `/update` | Browser firmware upload (.bin) |

Arduino OTA is also available.

The sketch is named V5 and reports V5.1 at startup.

<p align="center">
  <img src="images/web-interface.jpg" width="500" alt="Embedded web interface">
</p>

## Hardware

| Component | Description |
| --- | --- |
| Microcontroller | Wemos D1 ESP8266 |
| Ultrasonic sensor | JSN-SR04T |
| Prototype board | Arduino Uno Prototype Shield |
| Level adaptation | 5 V to 3.3 V voltage divider |
| Power supply | 9 V DC |
| Enclosure | Electrical junction box |
| Sensor mount | Custom 3D-printed PLA design |

[Wiring documentation](hardware/README.md)

## 3D-printed sensor mount

The ultrasonic sensor mount is an original design created by the author and printed in PLA.

The STL file is provided for reproduction and adaptation.

The mount has been installed on a domestic heating oil tank since approximately 2023.

After three years of operation, no visible degradation, deformation, cracking or embrittlement has been observed.

This field experience does not constitute formal material qualification.

[Download the STL file](hardware/3D-printing/ultrasonic-sensor-mount.stl)

## Project photos

<p align="center">
  <img src="images/build-01.jpg" width="220" alt="Project photo 1">
  <img src="images/build-02.jpg" width="220" alt="Project photo 2">
  <img src="images/build-03.jpg" width="220" alt="Project photo 3">
</p>

<p align="center">
  <img src="images/build-04.jpg" width="220" alt="Project photo 4">
  <img src="images/build-05.jpg" width="220" alt="Project photo 5">
  <img src="images/build-06.jpg" width="220" alt="Project photo 6">
</p>

## Home Assistant integration

The system uses MQTT Discovery to automatically expose measurements to Home Assistant.

Available measurements include:

- Ultrasonic distance
- Liquid height
- Remaining volume in litres
- Tank filling percentage
- Wi-Fi signal strength (RSSI) is also available in the MQTT JSON payload.

[MQTT and Home Assistant documentation](home-assistant/README.md)

<p align="center">
  <img src="images/home-assistant.jpg" width="420" alt="Home Assistant fuel oil monitoring dashboard">
</p>

## Safety and limitations

- Web and OTA access are unauthenticated.
- MQTT communication is unencrypted.
- Use only an isolated trusted local network.
- Never expose the device to the Internet.
- Never publish real credentials.
- Retained MQTT readings may become stale after a failure.
- The device is not ATEX certified.
- Do not install in a zone requiring certified equipment.
- Chemical compatibility, sealing and installation safety have not been formally qualified.
- Do not use as an overfill protection or safety device.

Consult a qualified professional about applicable tank requirements.

## License

- Firmware: [MIT License](LICENSE).
- Original 3D design (STL): [CC BY 4.0](LICENSE-CC-BY-4.0.md).
- Documentation and photographs: [CC BY 4.0](LICENSE-CC-BY-4.0.md).

Reuse, modification and commercial use are permitted
under the terms of the respective licenses.

Please retain the original author attribution.

Copyright (c) 2026 JIMATEC

## Support the project

If you find this project useful, consider giving it a star on GitHub.

Your support helps encourage the development and publication of further open-source IoT and Home Assistant projects.
