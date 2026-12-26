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
  <a href="README_deu.md">Deutsch</a> |
  <a href="README_fra.md">Français</a> |
  <b>Italiano</b> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

### Audio IP in MPX stereo e RDS

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-0284c7.svg" alt="License">
  <img src="https://img.shields.io/badge/Version-0.0.7-1d4ed8.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-94a3b8.svg" alt="Maturity">
</p>

---

**A che punto è:** versione 0.0.7. Finora ci sono i primi pezzi della catena audio, provati solo con test automatici e in simulazione; le altre funzioni descritte sotto sono previste. Nulla è stato provato su hardware reale.

| | |
|---|---|
| Test | 41 (`ctest`, `unittest`) |

## Panoramica

NEXUSWAVE è una piattaforma modulare di nodi, sottosistemi e strumenti per generare, elaborare, distribuire, sorvegliare e controllare la radiodiffusione FM analogica. Lavora con MPX in banda base; non genera né amplifica RF.

Il primo nodo dell'ecosistema: riceve audio via IP, lo elabora e fornisce MPX stereo con RDS su un'uscita analogica. Non genera né amplifica RF. L'hardware non è deciso e il firmware non è mai stato eseguito su una scheda. Oggi ci sono, provati solo in simulazione su PC: il decodificatore dei pacchetti audio RTP (L16 e L24), l'ingresso audio di rete con un buffer che segue la deriva del clock, una copia bloccata della libreria AUDIO-DSP e il publisher dello stato della catena audio via MQTT, con lo stato reale del limitatore di picco e il livello misurato. Il nodo e la catena su un computer accettano le impostazioni RDS inviate da NEXUSWAVE-STUDIO (il comando rds.apply) e le mettono in uso nel modulatore; provato con test su PC e sostituti, non su una scheda. L'intera catena può anche funzionare su un computer, simulata per impostazione predefinita e senza trasmettitore. Può unire due percorsi di rete che portano lo stesso flusso, rimettere in ordine i pacchetti in ritardo e ricostruire quelli persi dalla parità (disattivato per impostazione predefinita), e rifiuta impostazioni di rete non sicure; provato solo in una simulazione con seme fisso. Per la scheda Waveshare ESP32-P4-ETH il firmware ha anche la rete, le impostazioni dalla porta seriale e gli aggiornamenti firmati (da un pacchetto o da GitHub, entrambi disattivati per impostazione predefinita); non è stato eseguito sulla scheda. Verso AES67, l'ingresso legge anche le descrizioni SDP e il multicast, segue PTPv2 in software e aggiunge un link offset, rapporti RTCP e descrizioni annunciate (SAP), ciascuno con il proprio interruttore, vuoto alla consegna. Marcature temporali software, senza la precisione del PTP hardware; provato con test su PC e in loopback, non su una scheda né con apparecchi AES67. Il pannello web del nodo raggruppa le impostazioni per aree (nodo e rete, pannello e aggiornamenti e, dove il nodo le ha, audio in rete e potenza del trasmettitore), con nomi in otto lingue e un elenco per tutto ciò che si attiva o disattiva; provato su un PC, non su una scheda. Le sue impostazioni RDS accettano anche i messaggi sul traffico (TMC) e gli avvisi di emergenza (EWS), entrambi disattivati di fabbrica; il pannello web li attiva e avvia o termina un avviso solo dopo una conferma, e un riavvio non ripristina mai un avviso. Provato solo su un PC, senza ricevitore.

## Schermate

<p align="center">
  <img src="docs/screenshots/ip-mpx-panel.png" alt="La pagina statica del pannello aperta in un browser. È una prima versione statica: non riceve dati e il firmware non la serve ancora." width="50%">
</p>

<p align="center"><em>La pagina statica del pannello aperta in un browser. È una prima versione statica: non riceve dati e il firmware non la serve ancora.</em></p>

## Stato del progetto

🟢 Fatto e verificato · 🟡 Funziona con limiti noti · 🟠 Parziale o non verificato · 🔴 Non fatto

| Area | Stato | Cosa significa |
|---|---|---|
| Software | 🟠 | Scritto in parte: lo stato della catena audio è fatto e provato in simulazione; le altre funzioni previste non sono scritte. |
| Test | 🟠 | Test automatici con dati sintetici e sostituti; nessun apparecchio reale, nessun broker reale e nessun browser. |
| Hardware | 🔴 | Nulla è stato eseguito su hardware reale. |
| Documentazione | 🟠 | Otto README e prime note; crescerà con il codice. |

## Ambito previsto

- Ricezione audio IP con supervisione delle sorgenti
- MPX stereo e RDS dai motori di AUDIO-DSP
- Pannello web, HTTP, WebSocket e MQTT verso il server

## Architettura

<p align="center">
  <img src="images/architecture.svg" alt="NEXUSWAVE-NODE-IP-MPX - Architettura" width="100%">
</p>

Parti principali: Source supervision, Processing, MPX and RDS.

## Struttura del repository

<p align="center">
  <img src="images/repository-structure.svg" alt="NEXUSWAVE-NODE-IP-MPX - Struttura del repository" width="100%">
</p>

## Per iniziare

Clona il repository ed esegui il controllo e i test (Python 3.11 o superiore; gli altri strumenti dipendono dal linguaggio del repository):

```bash
git clone https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX.git
cd NEXUSWAVE-NODE-IP-MPX
python tools/nexuswave_ci_validate.py
python tools/nexuswave_project_tool.py build-test .
```

## Regole di base

- Qui nulla è validato su hardware reale; i risultati vengono da documenti, test o simulatori.
- Le protezioni critiche sono fisiche o in un controllore indipendente; nessun ruolo o comando le esclude e ogni nodo resta autonomo.
- Al banco usa un carico fittizio o nessuno stadio RF e rispetta la legge del tuo paese.

## Repository collegati

**NEXUSWAVE** è formato da repository indipendenti. Ognuno ha la sua versione, i suoi test e il suo README; questa è l'intera famiglia:

* **[NEXUSWAVE-DOCS](https://github.com/JuanenRac/NEXUSWAVE-DOCS)** - Documentazione, marchio e generatore di README di NEXUSWAVE
* **[NEXUSWAVE-CORE](https://github.com/JuanenRac/NEXUSWAVE-CORE)** - Contratti, modelli e schemi condivisi di NEXUSWAVE
* **[NEXUSWAVE-API](https://github.com/JuanenRac/NEXUSWAVE-API)** - Contratto HTTP, WebSocket e MQTT versionato di NEXUSWAVE
* **[NEXUSWAVE-SDK](https://github.com/JuanenRac/NEXUSWAVE-SDK)** - Librerie client dell'API di NEXUSWAVE
* **[NEXUSWAVE-TEST](https://github.com/JuanenRac/NEXUSWAVE-TEST)** - Simulatori, vettori di conformità e banchi di NEXUSWAVE
* **[NEXUSWAVE-AUDIO-DSP](https://github.com/JuanenRac/NEXUSWAVE-AUDIO-DSP)** - Algoritmi DSP riutilizzabili e motori MPX e RDS
* **[NEXUSWAVE-FIRMWARE](https://github.com/JuanenRac/NEXUSWAVE-FIRMWARE)** - Software embedded comune dei nodi NEXUSWAVE
* **NEXUSWAVE-NODE-IP-MPX** (questo repository) - Audio IP in MPX stereo e RDS
* **[NEXUSWAVE-NODE-RDS](https://github.com/JuanenRac/NEXUSWAVE-NODE-RDS)** - Nodo di generazione RDS
* **[NEXUSWAVE-NODE-AUDIO-PROCESSOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-AUDIO-PROCESSOR)** - Nodo di elaborazione audio e ridondanza delle sorgenti
* **[NEXUSWAVE-NODE-MONITOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-MONITOR)** - Monitor e analizzatore di audio, MPX e RDS
* **[NEXUSWAVE-NODE-TRANSMITTER-CONTROL](https://github.com/JuanenRac/NEXUSWAVE-NODE-TRANSMITTER-CONTROL)** - Telemetria, allarmi e controllo autorizzato dei trasmettitori
* **[NEXUSWAVE-SERVER](https://github.com/JuanenRac/NEXUSWAVE-SERVER)** - Server API di NEXUSWAVE
* **[NEXUSWAVE-NETWORK](https://github.com/JuanenRac/NEXUSWAVE-NETWORK)** - Trasporto, rilevamento e comunicazione sicura
* **[NEXUSWAVE-MONITORING](https://github.com/JuanenRac/NEXUSWAVE-MONITORING)** - Servizio di telemetria e allarmi del server
* **[NEXUSWAVE-UI](https://github.com/JuanenRac/NEXUSWAVE-UI)** - Componenti web condivisi e regole di design
* **[NEXUSWAVE-STUDIO](https://github.com/JuanenRac/NEXUSWAVE-STUDIO)** - Console web di NEXUSWAVE
* **[NEXUSWAVE-HMI-LOCAL](https://github.com/JuanenRac/NEXUSWAVE-HMI-LOCAL)** - Schermo tattile locale di esercizio
* **[NEXUSWAVE-HARDWARE](https://github.com/JuanenRac/NEXUSWAVE-HARDWARE)** - Elettronica, meccanica e catena MPX analogica
* **[NEXUSWAVE-TOOLS](https://github.com/JuanenRac/NEXUSWAVE-TOOLS)** - Utilità di prova, diagnostica e manutenzione
* **[NEXUSWAVE-UPDATER](https://github.com/JuanenRac/NEXUSWAVE-UPDATER)** - Installa e aggiorna NEXUSWAVE su un computer
* **[NEXUSWAVE-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-ANDROID)** - Controllo remoto e supervisione su Android
* **[NEXUSWAVE-IOS](https://github.com/JuanenRac/NEXUSWAVE-IOS)** - Gestione e monitoraggio remoti su iPhone
* **[NEXUSWAVE-WATCH-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-WATCH-ANDROID)** - Stato e allarmi su un orologio Wear OS

## 👤 Autore

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## Licenza

GPL-3.0-or-later. Vedi [LICENSE](LICENSE). Controlla le licenze del codice di terzi prima di riutilizzarlo.
