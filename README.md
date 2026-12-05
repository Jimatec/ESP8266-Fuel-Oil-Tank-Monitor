# ESP8266 Fuel Oil Tank Monitor

[English](README.md) | [Français](README_FR.md)

## Overview
Ultrasonic monitor for a rectangular domestic heating oil tank, using a Wemos D1, JSN-SR04T, MQTT Discovery and Home Assistant. The original PLA mount has been in service since approximately 2023 with no observed degradation after three years (author’s field experience, not formal qualification).

## Other applications

Although originally designed and tested for domestic heating oil tanks, this non-contact ultrasonic monitoring system can also be used for other compatible liquids, including:

- Rainwater harvesting tanks
- Water storage tanks
- Garden irrigation tanks
- Other compatible liquid storage tanks

Tank dimensions are configurable through the embedded web interface. The current firmware calculates the liquid volume for rectangular tanks. Other applications have not been tested by the author.

## Installation
Install Arduino IDE, the ESP8266 core, PubSubClient and ArduinoJson (v6 API). Select the Wemos D1 board matching your hardware. Open the sketch in `firmware/Jauge_Fioul_MQTT_V5/`, enter your Wi-Fi and MQTT credentials and adjust the example static IP, gateway, DNS and subnet. Upload over USB. Set internal tank dimensions and sensor offset in `/config` (cm). Default dimensions are prototype settings, not universal values. Enable MQTT Discovery in Home Assistant.

## Measurement
Five readings, at least two valid readings between 15 and 250 cm, median and offset, exponential smoothing with alpha 0.10. A distance decrease greater than 3 cm triggers refill confirmation over three cycles with 1.5 cm tolerance. Other deviations above 12 cm are rejected. Default interval: 120 s. Volume in litres = length × width × liquid height / 1000 (cm). Observe the actual sensor blind zone.

## Web interface
`/` status, `/json` data, `/config` EEPROM settings, `/update` browser firmware upload (.bin). Arduino OTA is also available. The sketch is named V5 and reports V5.1 at startup.

## Safety and limitations
Web and OTA access are unauthenticated; MQTT is unencrypted. Use only an isolated trusted local network; never expose to the Internet. Never publish real credentials. Retained MQTT readings may become stale after a failure. Not ATEX certified; do not install in a zone requiring certified equipment. Chemical compatibility, sealing and installation safety have not been formally qualified. Do not use as an overfill protection or safety device. Consult a qualified professional about applicable tank requirements.

## Hardware / Matériel
[Wiring / Câblage](hardware/README.md) · [STL](hardware/3D-printing/ultrasonic-sensor-mount.stl) · [MQTT](home-assistant/README.md)

## Photos
![Build 1](images/build-01.jpg)
![Build 2](images/build-02.jpg)
![Build 3](images/build-03.jpg)
![Build 4](images/build-04.jpg)
![Build 5](images/build-05.jpg)
![Build 6](images/build-06.jpg)

## License / Licence
Proposed MIT license for firmware; proposed CC BY 4.0 for original STL. Author approval required before publication.
