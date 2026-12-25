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
  <a href="README.md">English</a> |
  <a href="README_spa.md">Español</a> |
  <b>Deutsch</b> |
  <a href="README_fra.md">Français</a> |
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

### IP-Audio zu Stereo-MPX und RDS

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-0284c7.svg" alt="License">
  <img src="https://img.shields.io/badge/Version-0.0.6-1d4ed8.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-94a3b8.svg" alt="Maturity">
</p>

---

**Stand:** Version 0.0.6. Bisher gibt es die ersten Teile der Audiokette, nur mit automatischen Tests und in der Simulation erprobt; die übrigen unten beschriebenen Funktionen sind geplant. Nichts wurde auf echter Hardware erprobt.

| | |
|---|---|
| Tests | 41 (`ctest`, `unittest`) |

## Überblick

NEXUSWAVE ist eine modulare Plattform aus Knoten, Teilsystemen und Werkzeugen, um analogen UKW-Rundfunk zu erzeugen, zu verarbeiten, zu verteilen, zu überwachen und zu steuern. Sie arbeitet mit MPX im Basisband; sie erzeugt und verstärkt kein HF-Signal.

Der erste Knoten des Ökosystems: Er empfängt Audio über IP, verarbeitet es und gibt Stereo-MPX mit RDS an einem analogen Ausgang aus. Er erzeugt und verstärkt kein HF-Signal. Die Hardware ist nicht festgelegt, die Firmware lief noch auf keiner Platine. Heute gibt es, nur in der Simulation am PC erprobt: den Decoder für RTP-Audiopakete (L16 und L24), den Audioeingang aus dem Netzwerk mit einem Puffer, der der Taktabweichung folgt, eine gesperrte Kopie der Bibliothek AUDIO-DSP und den Herausgeber des Zustands der Audiokette über MQTT, mit dem tatsächlichen Zustand des Spitzenbegrenzers und dem gemessenen Pegel. Der Knoten und die Kette auf einem Rechner übernehmen die aus NEXUSWAVE-STUDIO gesendeten RDS-Einstellungen (den Befehl rds.apply) und wenden sie im Modulator an; mit Tests am PC und Ersatzobjekten erprobt, nicht auf einer Platine. Die ganze Kette kann auch auf einem Rechner laufen, standardmäßig simuliert und ohne Sender. Sie kann zwei Netzwerkpfade mit demselben Datenstrom zusammenführen, verspätete Pakete wieder einordnen und verlorene aus Paritätsdaten wiederherstellen (standardmäßig aus) und weist unsichere Netzwerkeinstellungen ab; nur in einer Simulation mit festem Startwert erprobt. Für die Platine Waveshare ESP32-P4-ETH enthält die Firmware außerdem das Netzwerk, die Einstellungen über den seriellen Anschluss und signierte Aktualisierungen (aus einem Paket oder von GitHub, beide standardmäßig aus); auf der Platine lief sie noch nicht. In Richtung AES67 liest der Eingang außerdem SDP-Beschreibungen und Multicast, folgt PTPv2 in Software und ergänzt einen Link-Offset, RTCP-Berichte und angekündigte Beschreibungen (SAP), jeweils mit eigenem Schalter, ab Werk leer. Zeitstempel in Software, nicht die Genauigkeit von Hardware-PTP; mit Tests am PC und über die Loopback-Schnittstelle erprobt, nicht auf einer Platine oder mit AES67-Geräten. Das Web-Panel des Knotens gruppiert die Einstellungen nach Bereichen (Knoten und Netzwerk, Panel und Updates sowie, wo der Knoten sie hat, Audio im Netzwerk und Senderleistung), mit Namen in acht Sprachen und einer Auswahlliste für alles, was ein- oder ausgeschaltet wird; am PC erprobt, nicht auf einer Platine. Seine RDS-Einstellungen nehmen außerdem Verkehrsmeldungen (TMC) und Notfallwarnungen (EWS) an, beide ab Werk ausgeschaltet; das Web-Panel schaltet sie ein und startet oder beendet eine Warnung erst nach einer Bestätigung, und ein Neustart stellt nie eine Warnung wieder her. Nur am PC erprobt, ohne Empfänger.

## Bildschirmfotos

<p align="center">
  <img src="docs/screenshots/ip-mpx-panel.png" alt="Die statische Panel-Seite in einem Browser. Sie ist ein Grundgerüst: Sie erhält keine Daten und die Firmware liefert sie noch nicht aus." width="50%">
</p>

<p align="center"><em>Die statische Panel-Seite in einem Browser. Sie ist ein Grundgerüst: Sie erhält keine Daten und die Firmware liefert sie noch nicht aus.</em></p>

## Projektstatus

🟢 Fertig und geprüft · 🟡 Funktioniert mit bekannten Grenzen · 🟠 Teilweise oder ungeprüft · 🔴 Nicht vorhanden

| Bereich | Stand | Bedeutung |
|---|---|---|
| Software | 🟠 | Teilweise geschrieben: der Zustand der Audiokette ist fertig und in der Simulation erprobt; die übrigen geplanten Funktionen fehlen. |
| Tests | 🟠 | Automatische Tests mit synthetischen Daten und Ersatzobjekten; keine echten Geräte, kein echter Broker und kein Browser. |
| Hardware | 🔴 | Nichts lief auf echter Hardware. |
| Dokumentation | 🟠 | Acht README und erste Notizen; wächst mit dem Code. |

## Geplanter Umfang

- IP-Audioempfang mit Quellenüberwachung
- Stereo-MPX und RDS aus den AUDIO-DSP-Engines
- Webpanel, HTTP, WebSocket und MQTT zum Server

## Architektur

<p align="center">
  <img src="images/architecture.svg" alt="NEXUSWAVE-NODE-IP-MPX - Architektur" width="100%">
</p>

Hauptbestandteile: Source supervision, Processing, MPX and RDS.

## Aufbau des Repositorys

<p align="center">
  <img src="images/repository-structure.svg" alt="NEXUSWAVE-NODE-IP-MPX - Aufbau des Repositorys" width="100%">
</p>

## Erste Schritte

Repository klonen, dann Prüfung und Tests ausführen (Python 3.11 oder neuer; die übrigen Werkzeuge hängen von der Sprache des Repositorys ab):

```bash
git clone https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX.git
cd NEXUSWAVE-NODE-IP-MPX
python tools/nexuswave_ci_validate.py
python tools/nexuswave_project_tool.py build-test .
```

## Grundregeln

- Nichts hier ist auf echter Hardware validiert; Ergebnisse stammen aus Dokumenten, Tests oder Simulatoren.
- Kritische Schutzfunktionen sind physisch oder in einer unabhängigen Steuerung; keine Rolle und kein Befehl setzt sie außer Kraft, und jeder Knoten bleibt eigenständig.
- Am Prüfstand mit Kunstlast oder ohne HF-Stufe arbeiten und die Gesetze des Landes einhalten.

## Verwandte Repositorys

**NEXUSWAVE** besteht aus unabhängigen Repositorys. Jedes hat seine eigene Version, eigene Tests und ein eigenes README; das ist die ganze Familie:

* **[NEXUSWAVE-DOCS](https://github.com/JuanenRac/NEXUSWAVE-DOCS)** - Dokumentation, Marke und README-Generator von NEXUSWAVE
* **[NEXUSWAVE-CORE](https://github.com/JuanenRac/NEXUSWAVE-CORE)** - Gemeinsame Verträge, Modelle und Schemata von NEXUSWAVE
* **[NEXUSWAVE-API](https://github.com/JuanenRac/NEXUSWAVE-API)** - Versionierter HTTP-, WebSocket- und MQTT-Vertrag von NEXUSWAVE
* **[NEXUSWAVE-SDK](https://github.com/JuanenRac/NEXUSWAVE-SDK)** - Client-Bibliotheken der NEXUSWAVE-API
* **[NEXUSWAVE-TEST](https://github.com/JuanenRac/NEXUSWAVE-TEST)** - Simulatoren, Konformitätsvektoren und Prüfstände von NEXUSWAVE
* **[NEXUSWAVE-AUDIO-DSP](https://github.com/JuanenRac/NEXUSWAVE-AUDIO-DSP)** - Wiederverwendbare DSP-Algorithmen sowie MPX- und RDS-Engine
* **[NEXUSWAVE-FIRMWARE](https://github.com/JuanenRac/NEXUSWAVE-FIRMWARE)** - Gemeinsame Embedded-Software der NEXUSWAVE-Knoten
* **NEXUSWAVE-NODE-IP-MPX** (dieses Repository) - IP-Audio zu Stereo-MPX und RDS
* **[NEXUSWAVE-NODE-RDS](https://github.com/JuanenRac/NEXUSWAVE-NODE-RDS)** - Knoten für die RDS-Erzeugung
* **[NEXUSWAVE-NODE-AUDIO-PROCESSOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-AUDIO-PROCESSOR)** - Knoten für Audioverarbeitung und Quellenredundanz
* **[NEXUSWAVE-NODE-MONITOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-MONITOR)** - Monitor und Analysator für Audio, MPX und RDS
* **[NEXUSWAVE-NODE-TRANSMITTER-CONTROL](https://github.com/JuanenRac/NEXUSWAVE-NODE-TRANSMITTER-CONTROL)** - Telemetrie, Alarme und autorisierte Steuerung von Sendern
* **[NEXUSWAVE-SERVER](https://github.com/JuanenRac/NEXUSWAVE-SERVER)** - API-Server von NEXUSWAVE
* **[NEXUSWAVE-NETWORK](https://github.com/JuanenRac/NEXUSWAVE-NETWORK)** - Transport, Erkennung und sichere Kommunikation
* **[NEXUSWAVE-MONITORING](https://github.com/JuanenRac/NEXUSWAVE-MONITORING)** - Telemetrie- und Alarmdienst des Servers
* **[NEXUSWAVE-UI](https://github.com/JuanenRac/NEXUSWAVE-UI)** - Gemeinsame Web-Komponenten und Designregeln
* **[NEXUSWAVE-STUDIO](https://github.com/JuanenRac/NEXUSWAVE-STUDIO)** - Webkonsole von NEXUSWAVE
* **[NEXUSWAVE-HMI-LOCAL](https://github.com/JuanenRac/NEXUSWAVE-HMI-LOCAL)** - Lokaler Touchscreen zur Bedienung
* **[NEXUSWAVE-HARDWARE](https://github.com/JuanenRac/NEXUSWAVE-HARDWARE)** - Elektronik, Mechanik und analoge MPX-Kette
* **[NEXUSWAVE-TOOLS](https://github.com/JuanenRac/NEXUSWAVE-TOOLS)** - Werkzeuge für Test, Diagnose und Wartung
* **[NEXUSWAVE-UPDATER](https://github.com/JuanenRac/NEXUSWAVE-UPDATER)** - Installiert und aktualisiert NEXUSWAVE auf einem Rechner
* **[NEXUSWAVE-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-ANDROID)** - Fernbedienung und Überwachung auf Android
* **[NEXUSWAVE-IOS](https://github.com/JuanenRac/NEXUSWAVE-IOS)** - Fernbedienung und Überwachung auf dem iPhone
* **[NEXUSWAVE-WATCH-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-WATCH-ANDROID)** - Zustand und Alarme auf einer Wear-OS-Uhr

## 👤 Autor

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## Lizenz

GPL-3.0-or-later. Siehe [LICENSE](LICENSE). Lizenzen von Drittcode vor der Wiederverwendung prüfen.
