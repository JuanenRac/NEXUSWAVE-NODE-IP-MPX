<!-- =============================================================================
NEXUSWAVE-NODE-IP-MPX
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/NEXUSWAVE_BANNER.svg" alt="NEXUSWAVE-NODE-IP-MPX banner" width="100%">
</p>

# NEXUSWAVE-NODE-IP-MPX

<p align="center">
  <b>English</b> |
  <a href="README_spa.md">Español</a> |
  <a href="README_deu.md">Deutsch</a> |
  <a href="README_fra.md">Français</a> |
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

### IP audio to stereo MPX and RDS

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-0284c7.svg" alt="License">
  <img src="https://img.shields.io/badge/Version-0.0.7-1d4ed8.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-94a3b8.svg" alt="Maturity">
</p>

---

**Where it stands:** version 0.0.7. So far there are the first pieces of the audio chain, tried only with automated tests and in simulation; the rest of the features below are planned. Nothing has been tried on real hardware.

| | |
|---|---|
| Tests | 41 (`ctest`, `unittest`) |

## Overview

NEXUSWAVE is a modular platform of nodes, subsystems and tools to generate, process, distribute, monitor and control analog FM broadcast. It works with MPX baseband; it does not generate or amplify RF.

The first node of the ecosystem: it receives audio over IP, processes it and delivers stereo MPX with RDS on an analog output. It does not generate or amplify RF. The hardware is not decided and the firmware has never run on a board. Today it has, tried only in simulation on a PC: the decoder of RTP audio packets (L16 and L24), the audio input from the network with a buffer that follows the clock drift, a locked copy of the AUDIO-DSP library, and the publisher of the audio chain status over MQTT, with the real state of the peak limiter and the measured level. The node and the chain on a computer take the RDS settings sent from NEXUSWAVE-STUDIO (the order rds.apply) and put them in use in the modulator; tried with host tests and doubles, not on a board. The whole chain can also run on a computer, simulated by default, with no transmitter. It can merge two network paths that carry the same stream, put late packets back in order and rebuild lost ones from parity (off by default), and it refuses unsafe network settings; tried only in a seeded simulation. For the Waveshare ESP32-P4-ETH board its firmware also has the network, the settings on the serial port and signed updates (from a package or from GitHub, both off by default); it has not run on the board. Toward AES67 the input also reads SDP descriptions and multicast, follows PTPv2 in software and adds a link offset, RTCP reports and announced descriptions (SAP), each with its switch, empty as delivered. Software timestamps, not the accuracy of hardware PTP; tried with host tests and on the loopback, not on a board or with AES67 equipment. The node's web panel groups the settings by area (node and network, panel and updates and, where the node has them, network audio and transmitter power), with names in eight languages and a list for everything that is on or off; tried on a PC, not on a board. Its RDS settings also take traffic messages (TMC) and emergency warnings (EWS), both off as delivered; the web panel switches them and starts or ends a warning only after a confirmation, and a restart never brings a warning back. Tried on a PC only, with no receiver.

## Screenshots

<p align="center">
  <img src="docs/screenshots/ip-mpx-panel.png" alt="The static panel page opened in a browser. It is a first static version: no data reaches it and the firmware does not serve it yet." width="50%">
</p>

<p align="center"><em>The static panel page opened in a browser. It is a first static version: no data reaches it and the firmware does not serve it yet.</em></p>

## Project status

🟢 Done and verified · 🟡 Works, with known limits · 🟠 Partly done or not verified yet · 🔴 Not done

| Area | State | What it means here |
|---|---|---|
| Software | 🟠 | Partly written: the audio chain status is done and tried in simulation; the rest of the planned features are not written. |
| Tests | 🟠 | Automated tests with synthetic data and stand-ins; no real equipment, no real broker and no browser. |
| Hardware | 🔴 | Nothing has run on real hardware. |
| Documentation | 🟠 | Eight READMEs and first notes; it will grow with the code. |

## Planned scope

- IP audio reception with source supervision
- Stereo MPX and RDS built from the AUDIO-DSP engines
- Web panel, HTTP, WebSocket and MQTT towards the server

## Architecture

<p align="center">
  <img src="images/architecture.svg" alt="NEXUSWAVE-NODE-IP-MPX - Architecture" width="100%">
</p>

Main parts: Source supervision, Processing, MPX and RDS.

## Repository structure

<p align="center">
  <img src="images/repository-structure.svg" alt="NEXUSWAVE-NODE-IP-MPX - Repository structure" width="100%">
</p>

## Getting started

Clone the repository and run the check and the tests (Python 3.11 or newer; the other tools depend on the language of the repository):

```bash
git clone https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX.git
cd NEXUSWAVE-NODE-IP-MPX
python tools/nexuswave_ci_validate.py
python tools/nexuswave_project_tool.py build-test .
```

## Ground rules

- Nothing here is validated on real hardware; results come from documents, tests or simulators.
- Critical protections are physical or in an independent controller; no role or command overrides them, and every node keeps local autonomy.
- Use a dummy load or no RF stage on the bench and follow the law of your country.

## Related repositories

**NEXUSWAVE** is made of independent repositories. Each one has its own version, its own tests and its own README; this is the whole family:

* **[NEXUSWAVE-DOCS](https://github.com/JuanenRac/NEXUSWAVE-DOCS)** - Documentation, brand and README generator of NEXUSWAVE
* **[NEXUSWAVE-CORE](https://github.com/JuanenRac/NEXUSWAVE-CORE)** - Shared contracts, models and schemas of NEXUSWAVE
* **[NEXUSWAVE-API](https://github.com/JuanenRac/NEXUSWAVE-API)** - Versioned HTTP, WebSocket and MQTT contract of NEXUSWAVE
* **[NEXUSWAVE-SDK](https://github.com/JuanenRac/NEXUSWAVE-SDK)** - Client libraries of the NEXUSWAVE API
* **[NEXUSWAVE-TEST](https://github.com/JuanenRac/NEXUSWAVE-TEST)** - Simulators, conformance vectors and benches of NEXUSWAVE
* **[NEXUSWAVE-AUDIO-DSP](https://github.com/JuanenRac/NEXUSWAVE-AUDIO-DSP)** - Reusable DSP algorithms and the MPX and RDS engines
* **[NEXUSWAVE-FIRMWARE](https://github.com/JuanenRac/NEXUSWAVE-FIRMWARE)** - Common embedded software of the NEXUSWAVE nodes
* **NEXUSWAVE-NODE-IP-MPX** (this repository) - IP audio to stereo MPX and RDS
* **[NEXUSWAVE-NODE-RDS](https://github.com/JuanenRac/NEXUSWAVE-NODE-RDS)** - RDS generation node
* **[NEXUSWAVE-NODE-AUDIO-PROCESSOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-AUDIO-PROCESSOR)** - Audio processing and source redundancy node
* **[NEXUSWAVE-NODE-MONITOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-MONITOR)** - Audio, MPX and RDS monitor and analyser
* **[NEXUSWAVE-NODE-TRANSMITTER-CONTROL](https://github.com/JuanenRac/NEXUSWAVE-NODE-TRANSMITTER-CONTROL)** - Transmitter telemetry, alarms and authorised control
* **[NEXUSWAVE-SERVER](https://github.com/JuanenRac/NEXUSWAVE-SERVER)** - API server of NEXUSWAVE
* **[NEXUSWAVE-NETWORK](https://github.com/JuanenRac/NEXUSWAVE-NETWORK)** - Transport, discovery and secure communication
* **[NEXUSWAVE-MONITORING](https://github.com/JuanenRac/NEXUSWAVE-MONITORING)** - Telemetry and alarm service of the server
* **[NEXUSWAVE-UI](https://github.com/JuanenRac/NEXUSWAVE-UI)** - Shared web components and design rules
* **[NEXUSWAVE-STUDIO](https://github.com/JuanenRac/NEXUSWAVE-STUDIO)** - Web console of NEXUSWAVE
* **[NEXUSWAVE-HMI-LOCAL](https://github.com/JuanenRac/NEXUSWAVE-HMI-LOCAL)** - Local touch screen of operation
* **[NEXUSWAVE-HARDWARE](https://github.com/JuanenRac/NEXUSWAVE-HARDWARE)** - Electronics, mechanics and analog MPX chain
* **[NEXUSWAVE-TOOLS](https://github.com/JuanenRac/NEXUSWAVE-TOOLS)** - Test, diagnosis and maintenance utilities
* **[NEXUSWAVE-UPDATER](https://github.com/JuanenRac/NEXUSWAVE-UPDATER)** - Installs and updates NEXUSWAVE on a computer
* **[NEXUSWAVE-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-ANDROID)** - Remote operation and monitoring on Android
* **[NEXUSWAVE-IOS](https://github.com/JuanenRac/NEXUSWAVE-IOS)** - Remote operation and monitoring on iPhone
* **[NEXUSWAVE-WATCH-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-WATCH-ANDROID)** - State and alarms on a Wear OS watch

## 👤 Author

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## License

GPL-3.0-or-later. See [LICENSE](LICENSE). Check the licences of third-party code before reusing it.
