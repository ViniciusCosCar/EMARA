# EMARA

<img width="1254" height="1254" alt="Emblema EMARA_ Estação Aquática" src="https://github.com/user-attachments/assets/f22b142a-7376-4df2-b7e2-14f6463b9cbc" />

> [!WARNING]
> **Project scope and architecture are changing**
>
> This repository was originally developed as part of an autonomous boat project. Its purpose was to provide the boat with positioning and telemetry capabilities, supporting the acquisition and transmission of GNSS data.
>
> The project is now being refocused exclusively on the **tracker**.
>
> The autonomous boat application and its associated functionalities will be developed separately, in a different repository. This repository will concentrate on developing a reusable tracking framework, decoupled from specific hardware components and vendor libraries wherever possible.
>
> The goal is to support different GNSS receivers, radio transceivers, and other hardware through interchangeable implementations. ESP32 and ESP-IDF will remain the initial development platform, with the possibility of supporting other microcontrollers in the future.
>
> **Development is ongoing.** The architecture, APIs, project structure, and hardware interfaces are subject to significant changes. The current implementation should be considered the original project version, not necessarily representative of the framework's final design.

## Overview

The main idea of this project is to develop a cheap and lightweight application for an autonomous boat, with remote trajectory setting over a web application and real-time visualization.

## Implemented
For now, only the tracker is implemented. For more informations, go to [Simple Tracker md](https://github.com/ViniciusCosCar/EMARA/blob/main/tracker.md).

## Plan

```mermaid
flowchart LR

    USER[User Browser]

    WEB[ESP32-web<br/>Dashboard + Web Server]

    OSM[OpenStreetMap]

    LORA1[M5Stack LoRa868 v2]
    LORA2[M5Stack LoRa868 v2]

    BOAT[ESP32-boat]

    GNSS[M5Stack GNSS Module]
    IMU[9-Axis IMU]

    MOTORS[Motor Controller]

    USER -->|Define Trajectory| WEB

    OSM -->|Map Tiles| WEB

    WEB -->|Trajectory JSON + Mode| LORA1

    LORA1 -. LoRa .-> LORA2

    LORA2 -->|Trajectory| BOAT

    GNSS -->|Position| BOAT
    IMU -->|Orientation| BOAT

    BOAT -->|Motor Commands| MOTORS

    BOAT -->|Telemetry| LORA2
    LORA2 -. LoRa .-> LORA1
    LORA1 -->|GNSS Data| WEB

    WEB -->|Real-Time Visualization| USER
```

The web application will run over an M5Stack Core2 on the ground, which will be called ESP32-web from now on, acting as both softAP and station, which means that it will both create a local network, as it will connect to an existing AP with internet access, then route this internet to all devices connected to EMARA's network [1]. The reason behind routing the internet is because the ESP32-web doesn’t load pre-installed tiles to the leaflet map, but instead retrieve them from openstreetmap in real time (https://tile.openstreetmap.org/{z}/{x}/{y}.png), thus requiring internet access. Once a trajectory has being defined, the client can press a “send trajectory” button and send a post request to the server containing the JSON object, including the initial position as a waypoint [2].

Once the ESP32-web receives the trajectory, the array of waypoints and the trajectory following mode [3], it starts sending it to the M5Stack Core2 on the boat, ESP32-boat, through LoRa P2P communication over a M5Stack LoRa868 v2 module.

Once the trajectory is received by the ESP32-boat, which is also connected via SPI to another M5Stack LoRa868 v2 module, it first start by downloading the trajectory to the flash memory and freeing the communication channel to start sending GNSS data once again. After the trajectory has being fully read, ESP32-boat must control its motors as to follow it, based on its current position (M5Stack GNSS Module) and overall orientation (IMU 9-axis, https://wiki.seeedstudio.com/Grove-IMU_9DOF_v2.0/), until a new a trajectory is received.

>[!NOTE]
>1. Currently, both the SSID and password of the ESP32-web network will be printed to the serial monitor, but this behaviour might be removed in future versions.
>2. Whether or not the initial position should be included is currently under discussion, which means that this position might be excluded in future versions.
>3. See the Trajectory Following Modes sub-section.

### Trajectory Following Modes

- **Patrol:**  
  If ESP32-boat is in Patrol mode, it will go back and forth between the first and the last coordinate.

- **Hold:**  
  If ESP32-boat is in Hold mode, it will follow the trajectory until the last coordinate and hold the position.

- **Move:**  
  If ESP32-boat is in Move mode, it will follow the trajectory until the last coordinate, but not hold the position, meaning that no reaction will be made against water drag.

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

And this command to modify anything needed, like flash size (4mb recommended), Wi-Fi credentials, and enable NAPT and IP forwarding:
```bash
idf.py menuconfig
```
