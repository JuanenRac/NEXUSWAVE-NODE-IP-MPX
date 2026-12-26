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
  <b>Español</b> |
  <a href="README_deu.md">Deutsch</a> |
  <a href="README_fra.md">Français</a> |
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

### Audio IP a MPX estéreo y RDS

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-0284c7.svg" alt="License">
  <img src="https://img.shields.io/badge/Version-0.0.7-1d4ed8.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-94a3b8.svg" alt="Maturity">
</p>

---

**Dónde está:** versión 0.0.7. Por ahora hay las primeras piezas de la cadena de audio, probadas solo con pruebas automáticas y en simulación; el resto de las funciones de abajo están previstas. Nada se ha probado en hardware real.

| | |
|---|---|
| Pruebas | 41 (`ctest`, `unittest`) |

## Resumen

NEXUSWAVE es una plataforma modular de nodos, subsistemas y herramientas para generar, procesar, distribuir, supervisar y controlar radiodifusión FM analógica. Trabaja con MPX en banda base; no genera ni amplifica RF.

El primer nodo del ecosistema: recibe audio por IP, lo procesa y entrega MPX estéreo con RDS en una salida analógica. No genera ni amplifica RF. El hardware no está decidido y el firmware nunca ha funcionado en una placa. Hoy tiene, probado solo en simulación en un PC: el decodificador de paquetes de audio RTP (L16 y L24), la entrada de audio de red con un búfer que sigue la deriva del reloj, una copia bloqueada de la librería AUDIO-DSP y el publicador del estado de la cadena de audio por MQTT, con el estado real del limitador de picos y el nivel medido. El nodo y la cadena en un ordenador aceptan los ajustes RDS enviados desde NEXUSWAVE-STUDIO (la orden rds.apply) y los ponen en uso en el modulador; probado con pruebas en el PC y dobles, no en una placa. La cadena completa puede además funcionar en un ordenador, simulada de fábrica y sin transmisor. Puede unir dos caminos de red que llevan el mismo flujo, reordenar los paquetes retrasados y reconstruir los perdidos con paridad (apagado por defecto), y rechaza ajustes de red inseguros; probado solo en una simulación con semilla. Para la placa Waveshare ESP32-P4-ETH su firmware tiene además la red, los ajustes por el puerto serie y las actualizaciones firmadas (desde un paquete o desde GitHub, las dos apagadas por defecto); no se ha ejecutado en la placa. Hacia AES67, la entrada lee además descripciones SDP y multidifusión, sigue PTPv2 por software y añade un desfase de enlace, informes RTCP y descripciones anunciadas (SAP), cada cosa con su interruptor, vacío de fábrica. Marcas de tiempo por software, sin la precisión del PTP por hardware; probado con pruebas en el PC y en bucle local, no en una placa ni con equipos AES67. El panel web del nodo agrupa los ajustes por áreas (nodo y red, panel y actualizaciones y, donde el nodo los tiene, audio en la red y potencia del transmisor), con nombres en ocho idiomas y una lista para todo lo que se activa o desactiva; probado en un PC, no en una placa. Sus ajustes RDS admiten además mensajes de tráfico (TMC) y avisos de emergencia (EWS), ambos apagados de fábrica; el panel web los activa y solo inicia o termina un aviso tras una confirmación, y un reinicio nunca recupera un aviso. Probado solo en un PC, sin receptor.

## Capturas de pantalla

<p align="center">
  <img src="docs/screenshots/ip-mpx-panel.png" alt="La página estática del panel abierta en un navegador. Es una primera versión estática: no le llegan datos y el firmware todavía no la sirve." width="50%">
</p>

<p align="center"><em>La página estática del panel abierta en un navegador. Es una primera versión estática: no le llegan datos y el firmware todavía no la sirve.</em></p>

## Estado del proyecto

🟢 Hecho y verificado · 🟡 Funciona, con límites conocidos · 🟠 Hecho en parte o sin verificar · 🔴 Sin hacer

| Área | Estado | Qué significa aquí |
|---|---|---|
| Software | 🟠 | Escrito en parte: el estado de la cadena de audio está hecho y probado en simulación; el resto de las funciones previstas no está escrito. |
| Pruebas | 🟠 | Pruebas automáticas con datos sintéticos y dobles; sin equipos reales, sin broker real y sin navegador. |
| Hardware | 🔴 | Nada ha funcionado en hardware real. |
| Documentación | 🟠 | Ocho README y primeras notas; crecerá con el código. |

## Alcance previsto

- Recepción de audio IP con supervisión de fuentes
- MPX estéreo y RDS con los motores de AUDIO-DSP
- Panel web, HTTP, WebSocket y MQTT hacia el servidor

## Arquitectura

<p align="center">
  <img src="images/architecture.svg" alt="NEXUSWAVE-NODE-IP-MPX - Arquitectura" width="100%">
</p>

Partes principales: Source supervision, Processing, MPX and RDS.

## Estructura del repositorio

<p align="center">
  <img src="images/repository-structure.svg" alt="NEXUSWAVE-NODE-IP-MPX - Estructura del repositorio" width="100%">
</p>

## Primeros pasos

Clona el repositorio y ejecuta la comprobación y las pruebas (Python 3.11 o superior; el resto de herramientas depende del lenguaje del repositorio):

```bash
git clone https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX.git
cd NEXUSWAVE-NODE-IP-MPX
python tools/nexuswave_ci_validate.py
python tools/nexuswave_project_tool.py build-test .
```

## Reglas básicas

- Nada de aquí está validado en hardware real; los resultados proceden de documentos, pruebas o simuladores.
- Las protecciones críticas son físicas o de un controlador independiente; ningún rol ni comando las anula y cada nodo conserva autonomía local.
- En el banco, usa carga ficticia o ninguna etapa de RF y cumple la ley de tu país.

## Repositorios relacionados

**NEXUSWAVE** está formado por repositorios independientes. Cada uno tiene su versión, sus pruebas y su README; esta es la familia completa:

* **[NEXUSWAVE-DOCS](https://github.com/JuanenRac/NEXUSWAVE-DOCS)** - Documentación, marca y generador de README de NEXUSWAVE
* **[NEXUSWAVE-CORE](https://github.com/JuanenRac/NEXUSWAVE-CORE)** - Contratos, modelos y esquemas compartidos de NEXUSWAVE
* **[NEXUSWAVE-API](https://github.com/JuanenRac/NEXUSWAVE-API)** - Contrato HTTP, WebSocket y MQTT versionado de NEXUSWAVE
* **[NEXUSWAVE-SDK](https://github.com/JuanenRac/NEXUSWAVE-SDK)** - Librerías cliente del API de NEXUSWAVE
* **[NEXUSWAVE-TEST](https://github.com/JuanenRac/NEXUSWAVE-TEST)** - Simuladores, vectores de conformidad y bancos de NEXUSWAVE
* **[NEXUSWAVE-AUDIO-DSP](https://github.com/JuanenRac/NEXUSWAVE-AUDIO-DSP)** - Algoritmos DSP reutilizables y motores MPX y RDS
* **[NEXUSWAVE-FIRMWARE](https://github.com/JuanenRac/NEXUSWAVE-FIRMWARE)** - Software embebido común de los nodos NEXUSWAVE
* **NEXUSWAVE-NODE-IP-MPX** (este repositorio) - Audio IP a MPX estéreo y RDS
* **[NEXUSWAVE-NODE-RDS](https://github.com/JuanenRac/NEXUSWAVE-NODE-RDS)** - Nodo de generación RDS
* **[NEXUSWAVE-NODE-AUDIO-PROCESSOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-AUDIO-PROCESSOR)** - Nodo de procesado de audio y redundancia de fuentes
* **[NEXUSWAVE-NODE-MONITOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-MONITOR)** - Monitor y analizador de audio, MPX y RDS
* **[NEXUSWAVE-NODE-TRANSMITTER-CONTROL](https://github.com/JuanenRac/NEXUSWAVE-NODE-TRANSMITTER-CONTROL)** - Telemetría, alarmas y control autorizado de transmisores
* **[NEXUSWAVE-SERVER](https://github.com/JuanenRac/NEXUSWAVE-SERVER)** - Servidor del API de NEXUSWAVE
* **[NEXUSWAVE-NETWORK](https://github.com/JuanenRac/NEXUSWAVE-NETWORK)** - Transporte, descubrimiento y comunicación segura
* **[NEXUSWAVE-MONITORING](https://github.com/JuanenRac/NEXUSWAVE-MONITORING)** - Servicio de telemetría y alarmas del servidor
* **[NEXUSWAVE-UI](https://github.com/JuanenRac/NEXUSWAVE-UI)** - Componentes web compartidos y reglas de diseño
* **[NEXUSWAVE-STUDIO](https://github.com/JuanenRac/NEXUSWAVE-STUDIO)** - Consola web de NEXUSWAVE
* **[NEXUSWAVE-HMI-LOCAL](https://github.com/JuanenRac/NEXUSWAVE-HMI-LOCAL)** - Pantalla táctil local de operación
* **[NEXUSWAVE-HARDWARE](https://github.com/JuanenRac/NEXUSWAVE-HARDWARE)** - Electrónica, mecánica y cadena MPX analógica
* **[NEXUSWAVE-TOOLS](https://github.com/JuanenRac/NEXUSWAVE-TOOLS)** - Utilidades de prueba, diagnóstico y mantenimiento
* **[NEXUSWAVE-UPDATER](https://github.com/JuanenRac/NEXUSWAVE-UPDATER)** - Instala y actualiza NEXUSWAVE en un ordenador
* **[NEXUSWAVE-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-ANDROID)** - Operación remota y supervisión en Android
* **[NEXUSWAVE-IOS](https://github.com/JuanenRac/NEXUSWAVE-IOS)** - Operación remota y supervisión en iPhone
* **[NEXUSWAVE-WATCH-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-WATCH-ANDROID)** - Estado y alarmas en un reloj Wear OS

## 👤 Autor

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## Licencia

GPL-3.0-or-later. Ver [LICENSE](LICENSE). Revisa las licencias del código de terceros antes de reutilizarlo.
