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
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <b>简体中文</b> |
  <a href="README_por.md">Português</a>
</p>

### IP 音频到立体声 MPX 与 RDS

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-0284c7.svg" alt="License">
  <img src="https://img.shields.io/badge/Version-0.0.6-1d4ed8.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-94a3b8.svg" alt="Maturity">
</p>

---

**现状：** 0.0.6 版本。目前已有音频链的首批部分，仅通过自动化测试和仿真验证；下述其余功能均为计划内容。尚未在真实硬件上做任何试验。

| | |
|---|---|
| 测试 | 41 (`ctest`, `unittest`) |

## 概述

NEXUSWAVE 是用于生成、处理、分发、监测和控制模拟调频广播的模块化平台，由节点、子系统和工具组成。它处理 MPX 基带信号，不产生也不放大射频。

生态系统的首个节点：通过 IP 接收音频，处理后在模拟输出端给出带 RDS 的立体声 MPX。不产生也不放大射频。硬件尚未确定，固件从未在电路板上运行。 目前已有（仅在 PC 仿真中验证）：RTP 音频包（L16 与 L24）解码器、带时钟漂移跟随缓冲的网络音频输入、AUDIO-DSP 库的锁定副本，以及通过 MQTT 发布音频链状态的发布器（含峰值限幅器的真实状态和实测电平）。节点以及电脑上的链路接收 NEXUSWAVE-STUDIO 发来的 RDS 设置（命令 rds.apply）并在调制器中启用；用 PC 测试和替身验证过，未在电路板上试过。整条链路也可在电脑上运行，默认为仿真，不接发射机。它可以合并承载同一码流的两条网络路径、把迟到的数据包重新排序、用奇偶校验重建丢失的数据包（默认关闭），并拒绝不安全的网络设置；仅在固定种子的仿真中验证过。面向 Waveshare ESP32-P4-ETH 开发板的固件还包含网络、串口设置和签名更新（来自软件包或 GitHub，两者默认关闭）；尚未在开发板上运行。面向 AES67，该输入还可读取 SDP 描述和组播、以软件方式跟随 PTPv2，并支持链路偏移、RTCP 报告和通告的描述（SAP），每项都有开关，出厂为空。时间戳由软件产生，达不到硬件 PTP 的精度；仅通过 PC 测试和本地回环验证，未在电路板或 AES67 设备上试过。节点的网页面板按区域归类设置（节点与网络、面板与更新，以及节点具备时的网络音频和发射机功率），名称提供八种语言，所有开关项都从列表中选择；仅在 PC 上试过，未在电路板上试过。其 RDS 设置还支持交通信息（TMC）和紧急警报（EWS），两者出厂时均关闭；网页面板可开启它们，且只有在确认后才会启动或结束警报，重启绝不会恢复警报。仅在 PC 上试过，没有接收机。

## 界面截图

<p align="center">
  <img src="docs/screenshots/ip-mpx-panel.png" alt="在浏览器中打开的静态面板页面。它只是骨架：没有数据进入，固件也尚未提供该页面。" width="50%">
</p>

<p align="center"><em>在浏览器中打开的静态面板页面。它只是骨架：没有数据进入，固件也尚未提供该页面。</em></p>

## 项目状态

🟢 已完成并验证 · 🟡 可用但有已知限制 · 🟠 部分完成或未验证 · 🔴 未完成

| 领域 | 状态 | 含义 |
|---|---|---|
| 软件 | 🟠 | 部分已编写：音频链状态已完成并在仿真中验证；其余计划功能尚未编写。 |
| 测试 | 🟠 | 使用合成数据和替身的自动化测试；未使用真实设备、真实代理或浏览器。 |
| 硬件 | 🔴 | 尚未在真实硬件上运行。 |
| 文档 | 🟠 | 八种语言的 README 和初步说明，将随代码扩充。 |

## 计划范围

- 带音源监控的 IP 音频接收
- 由 AUDIO-DSP 引擎生成立体声 MPX 与 RDS
- 面向服务器的网页面板、HTTP、WebSocket 和 MQTT

## 架构

<p align="center">
  <img src="images/architecture.svg" alt="NEXUSWAVE-NODE-IP-MPX - 架构" width="100%">
</p>

主要组成部分: Source supervision, Processing, MPX and RDS.

## 仓库结构

<p align="center">
  <img src="images/repository-structure.svg" alt="NEXUSWAVE-NODE-IP-MPX - 仓库结构" width="100%">
</p>

## 快速开始

克隆仓库后运行检查和测试（需要 Python 3.11 或更高版本；其他工具取决于仓库所用语言）：

```bash
git clone https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX.git
cd NEXUSWAVE-NODE-IP-MPX
python tools/nexuswave_ci_validate.py
python tools/nexuswave_project_tool.py build-test .
```

## 基本规则

- 本仓库内容未在真实硬件上验证；结果来自文档、测试或模拟器。
- 关键保护由物理电路或独立控制器实现，任何角色或命令都不能取代；每个节点保持本地自治。
- 台架试验请使用假负载或不接射频级，并遵守所在国家的法律。

## 相关仓库

**NEXUSWAVE** 由相互独立的仓库组成。每个仓库有自己的版本、测试和 README，完整列表如下：

* **[NEXUSWAVE-DOCS](https://github.com/JuanenRac/NEXUSWAVE-DOCS)** - NEXUSWAVE 的文档、品牌与 README 生成器
* **[NEXUSWAVE-CORE](https://github.com/JuanenRac/NEXUSWAVE-CORE)** - NEXUSWAVE 的共享契约、模型与模式
* **[NEXUSWAVE-API](https://github.com/JuanenRac/NEXUSWAVE-API)** - NEXUSWAVE 带版本的 HTTP、WebSocket 与 MQTT 契约
* **[NEXUSWAVE-SDK](https://github.com/JuanenRac/NEXUSWAVE-SDK)** - NEXUSWAVE API 的客户端库
* **[NEXUSWAVE-TEST](https://github.com/JuanenRac/NEXUSWAVE-TEST)** - NEXUSWAVE 的模拟器、一致性向量与测试台
* **[NEXUSWAVE-AUDIO-DSP](https://github.com/JuanenRac/NEXUSWAVE-AUDIO-DSP)** - 可复用的 DSP 算法与 MPX、RDS 引擎
* **[NEXUSWAVE-FIRMWARE](https://github.com/JuanenRac/NEXUSWAVE-FIRMWARE)** - NEXUSWAVE 节点的通用嵌入式软件
* **NEXUSWAVE-NODE-IP-MPX** (本仓库) - IP 音频到立体声 MPX 与 RDS
* **[NEXUSWAVE-NODE-RDS](https://github.com/JuanenRac/NEXUSWAVE-NODE-RDS)** - RDS 生成节点
* **[NEXUSWAVE-NODE-AUDIO-PROCESSOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-AUDIO-PROCESSOR)** - 音频处理与音源冗余节点
* **[NEXUSWAVE-NODE-MONITOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-MONITOR)** - 音频、MPX 与 RDS 监测分析节点
* **[NEXUSWAVE-NODE-TRANSMITTER-CONTROL](https://github.com/JuanenRac/NEXUSWAVE-NODE-TRANSMITTER-CONTROL)** - 发射机遥测、告警与授权控制
* **[NEXUSWAVE-SERVER](https://github.com/JuanenRac/NEXUSWAVE-SERVER)** - NEXUSWAVE 的 API 服务器
* **[NEXUSWAVE-NETWORK](https://github.com/JuanenRac/NEXUSWAVE-NETWORK)** - 传输、发现与安全通信
* **[NEXUSWAVE-MONITORING](https://github.com/JuanenRac/NEXUSWAVE-MONITORING)** - 服务器的遥测与告警服务
* **[NEXUSWAVE-UI](https://github.com/JuanenRac/NEXUSWAVE-UI)** - 共享网页组件与设计规则
* **[NEXUSWAVE-STUDIO](https://github.com/JuanenRac/NEXUSWAVE-STUDIO)** - NEXUSWAVE 网页控制台
* **[NEXUSWAVE-HMI-LOCAL](https://github.com/JuanenRac/NEXUSWAVE-HMI-LOCAL)** - 本地操作触摸屏
* **[NEXUSWAVE-HARDWARE](https://github.com/JuanenRac/NEXUSWAVE-HARDWARE)** - 电子、结构与模拟 MPX 链路
* **[NEXUSWAVE-TOOLS](https://github.com/JuanenRac/NEXUSWAVE-TOOLS)** - 测试、诊断与维护工具
* **[NEXUSWAVE-UPDATER](https://github.com/JuanenRac/NEXUSWAVE-UPDATER)** - 在计算机上安装和更新 NEXUSWAVE
* **[NEXUSWAVE-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-ANDROID)** - Android 远程操作与监控
* **[NEXUSWAVE-IOS](https://github.com/JuanenRac/NEXUSWAVE-IOS)** - 在 iPhone 上远程操作和监控
* **[NEXUSWAVE-WATCH-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-WATCH-ANDROID)** - Wear OS 手表上的状态与告警

## 👤 作者

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 许可证

GPL-3.0-or-later。见 [LICENSE](LICENSE)。复用第三方代码前请检查其许可证。
