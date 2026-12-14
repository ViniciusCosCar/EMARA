# EMARA Tracker

## Overview

This branch contains the ground station implementation of the tracking system.

Its purpose is to receive telemetry from the boat through LoRa, process GNSS coordinates, and make the boat's position available through a local web application.

## Hardware

- **M5Stack Core2:** Main controller, Wi-Fi access point and web server.
- **M5Stack LoRa868 v2:** Receives telemetry from the boat over LoRa.

## Current Features

- Wi-Fi SoftAP and Station connectivity.
- HTTP server for telemetry access.
- LoRa point-to-point communication.
- Telemetry packet reception and deserialization.
- Real-time GNSS coordinate updates.
- Web dashboard featuring:
  - Leaflet map with OpenStreetMap tiles.
  - Current boat position.
  - Waypoint history.
  - Latitude and longitude graphs.
  - CSV history export.

## Architecture

```mermaid
flowchart LR

    BOAT[ESP32-boat]

    LORA1[M5Stack LoRa868 v2]
    LORA2[M5Stack LoRa868 v2]

    TRACKER[ESP32 Tracker<br/>M5Stack Core2]

    WEB[Web Dashboard]
    USER[User Browser]
    OSM[OpenStreetMap]

    BOAT -->|Telemetry| LORA1
    LORA1 -. LoRa .-> LORA2
    LORA2 --> TRACKER

    TRACKER -->|HTTP GET /telemetry| WEB
    WEB --> USER
    OSM -->|Map Tiles| USER
```

## Implementation Notes

- The current implementation uses polling to receive LoRa packets.
- Received packets are deserialized and processed by the main application task.
- The latest telemetry is exposed through the `/telemetry` HTTP endpoint.
- The web dashboard periodically requests updated telemetry.
- The project uses FreeRTOS and ESP-IDF, with Arduino compatibility for the M5Stack LoRa library.

## Future Improvements

- Investigate interrupt-driven LoRa reception using FreeRTOS queues or task notifications.
- Improve synchronization when sharing telemetry between application and HTTP tasks.
- Add communication reliability mechanisms, including acknowledgements and retransmissions.
- Improve telemetry history management and error handling.

## Build

### Requirements

- [ESP-IDF](https://github.com/espressif/esp-idf) v6.0.2
- Python and the ESP-IDF development environment properly configured.

### Instructions

From the project directory, run:

```bash
idf.py reconfigure
idf.py build
```

And this command to modify anything needed, like flash size (4mb recommended), Wi-Fi credentials and etc:
```bash
idf.py menuconfig
```
