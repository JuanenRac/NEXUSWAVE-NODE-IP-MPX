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
  <b>日本語</b> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

### IP音声からステレオMPXとRDSへ

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-0284c7.svg" alt="License">
  <img src="https://img.shields.io/badge/Version-0.0.6-1d4ed8.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-94a3b8.svg" alt="Maturity">
</p>

---

**現状:** バージョン0.0.6。現時点では、オーディオチェーンの最初の部分があり、自動テストとシミュレーションでのみ確認しています。以下のその他の機能は予定です。実機では何も試していません。

| | |
|---|---|
| テスト | 41 (`ctest`, `unittest`) |

## 概要

NEXUSWAVEは、アナログFM放送を生成、処理、配信、監視、制御するためのノード、サブシステム、ツールからなるモジュール式プラットフォームです。MPXベースバンドを扱い、RFの生成や増幅は行いません。

エコシステム最初のノードです。IPで音声を受信して処理し、RDS付きステレオMPXをアナログ出力します。RFの生成や増幅は行いません。ハードウェアは未決定で、ファームウェアは基板で動かしたことがありません。 現在あるもの（PC上のシミュレーションでのみ確認）: RTP音声パケット（L16とL24）のデコーダー、クロックのずれに追従するバッファを備えたネットワーク音声入力、AUDIO-DSPライブラリのロック付きコピー、そしてピークリミッターの実際の状態と測定レベルを含むオーディオチェーン状態のMQTT送信部。ノードとコンピューター上のチェーンは、NEXUSWAVE-STUDIO から送られた RDS 設定（命令 rds.apply）を受け取り、変調器に適用します。PC 上のテストと代替オブジェクトで確認しており、基板では試していません。チェーン全体はコンピューター上でも実行でき、既定はシミュレーションで、送信機は使いません。同じストリームを運ぶ 2 つのネットワーク経路を統合し、遅れたパケットを並べ直し、失われたパケットをパリティから復元できます（既定で無効）。安全でないネットワーク設定は拒否します。シード固定のシミュレーションでのみ確認しています。Waveshare ESP32-P4-ETH ボード向けのファームウェアには、ネットワーク、シリアルポートからの設定、署名付き更新（パッケージまたは GitHub から。どちらも既定で無効）もあります。ボード上では実行していません。AES67 に向けて、入力は SDP 記述とマルチキャストも読み取り、PTPv2 にソフトウェアで追従し、リンクオフセット、RTCP レポート、告知された記述（SAP）にも対応します。それぞれにスイッチがあり、出荷時は空です。ソフトウェアのタイムスタンプのため、ハードウェア PTP の精度はありません。PC 上のテストとループバックで確認しており、基板や AES67 機器では試していません。ノードのWebパネルは、設定を分野ごと（ノードとネットワーク、パネルと更新、ノードにある場合はネットワーク音声と送信機の出力）にまとめ、項目名は8言語で、オン・オフする項目はすべて一覧から選びます。PCで確認したもので、基板では未確認です。RDS設定は交通情報（TMC）と緊急警報（EWS）にも対応し、どちらも出荷時はオフです。Webパネルで切り替え、警報の開始と終了は確認の後にだけ行われ、再起動で警報が復活することはありません。PCでのみ確認し、受信機では確認していません。

## スクリーンショット

<p align="center">
  <img src="docs/screenshots/ip-mpx-panel.png" alt="ブラウザーで開いた静的なパネルページ。骨組みだけで、データは届かず、ファームウェアもまだ配信しません。" width="50%">
</p>

<p align="center"><em>ブラウザーで開いた静的なパネルページ。骨組みだけで、データは届かず、ファームウェアもまだ配信しません。</em></p>

## プロジェクトの状況

🟢 完了・検証済み · 🟡 既知の制限付きで動作 · 🟠 一部のみ、または未検証 · 🔴 未対応

| 項目 | 状態 | 意味 |
|---|---|---|
| ソフトウェア | 🟠 | 一部実装済み。オーディオチェーンの状態はシミュレーションで確認済みで、その他の予定機能は未実装です。 |
| テスト | 🟠 | 合成データと代替オブジェクトによる自動テスト。実機、実際のブローカー、ブラウザーでは未確認です。 |
| ハードウェア | 🔴 | 実機では何も動かしていません。 |
| ドキュメント | 🟠 | 8言語のREADMEと初期メモ。コードとともに拡充します。 |

## 予定する範囲

- 音源監視付きのIP音声受信
- AUDIO-DSPエンジンによるステレオMPXとRDS
- サーバー向けのWebパネル、HTTP、WebSocket、MQTT

## アーキテクチャ

<p align="center">
  <img src="images/architecture.svg" alt="NEXUSWAVE-NODE-IP-MPX - アーキテクチャ" width="100%">
</p>

主な構成要素: Source supervision, Processing, MPX and RDS.

## リポジトリの構成

<p align="center">
  <img src="images/repository-structure.svg" alt="NEXUSWAVE-NODE-IP-MPX - リポジトリの構成" width="100%">
</p>

## 使い始める

リポジトリをクローンし、検査とテストを実行します（Python 3.11以降。その他のツールはリポジトリの言語によります）。

```bash
git clone https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX.git
cd NEXUSWAVE-NODE-IP-MPX
python tools/nexuswave_ci_validate.py
python tools/nexuswave_project_tool.py build-test .
```

## 基本ルール

- ここにあるものは実機で検証していません。結果は文書、テスト、シミュレーターによるものです。
- 重要な保護は物理回路か独立した制御器が担い、どの権限やコマンドでも無効にできません。各ノードは自律性を保ちます。
- ベンチではダミーロードを使うかRF段を接続せず、国の法令を守ってください。

## 関連リポジトリ

**NEXUSWAVE** は独立したリポジトリで構成されています。それぞれに固有のバージョン、テスト、README があります。全体は次のとおりです。

* **[NEXUSWAVE-DOCS](https://github.com/JuanenRac/NEXUSWAVE-DOCS)** - NEXUSWAVEのドキュメント、ブランド、README生成ツール
* **[NEXUSWAVE-CORE](https://github.com/JuanenRac/NEXUSWAVE-CORE)** - NEXUSWAVEの共有コントラクト、モデル、スキーマ
* **[NEXUSWAVE-API](https://github.com/JuanenRac/NEXUSWAVE-API)** - NEXUSWAVEのバージョン管理されたHTTP、WebSocket、MQTTの契約
* **[NEXUSWAVE-SDK](https://github.com/JuanenRac/NEXUSWAVE-SDK)** - NEXUSWAVE APIのクライアントライブラリ
* **[NEXUSWAVE-TEST](https://github.com/JuanenRac/NEXUSWAVE-TEST)** - NEXUSWAVEのシミュレーター、適合ベクトル、試験ベンチ
* **[NEXUSWAVE-AUDIO-DSP](https://github.com/JuanenRac/NEXUSWAVE-AUDIO-DSP)** - 再利用可能なDSPアルゴリズムとMPX・RDSエンジン
* **[NEXUSWAVE-FIRMWARE](https://github.com/JuanenRac/NEXUSWAVE-FIRMWARE)** - NEXUSWAVEノード共通の組み込みソフトウェア
* **NEXUSWAVE-NODE-IP-MPX** (このリポジトリ) - IP音声からステレオMPXとRDSへ
* **[NEXUSWAVE-NODE-RDS](https://github.com/JuanenRac/NEXUSWAVE-NODE-RDS)** - RDS生成ノード
* **[NEXUSWAVE-NODE-AUDIO-PROCESSOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-AUDIO-PROCESSOR)** - 音声処理と音源冗長化のノード
* **[NEXUSWAVE-NODE-MONITOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-MONITOR)** - 音声・MPX・RDSのモニター兼アナライザー
* **[NEXUSWAVE-NODE-TRANSMITTER-CONTROL](https://github.com/JuanenRac/NEXUSWAVE-NODE-TRANSMITTER-CONTROL)** - 送信機のテレメトリ、アラーム、権限付き制御
* **[NEXUSWAVE-SERVER](https://github.com/JuanenRac/NEXUSWAVE-SERVER)** - NEXUSWAVEのAPIサーバー
* **[NEXUSWAVE-NETWORK](https://github.com/JuanenRac/NEXUSWAVE-NETWORK)** - 転送、検出、安全な通信
* **[NEXUSWAVE-MONITORING](https://github.com/JuanenRac/NEXUSWAVE-MONITORING)** - サーバーのテレメトリ・アラームサービス
* **[NEXUSWAVE-UI](https://github.com/JuanenRac/NEXUSWAVE-UI)** - 共有Webコンポーネントとデザイン規則
* **[NEXUSWAVE-STUDIO](https://github.com/JuanenRac/NEXUSWAVE-STUDIO)** - NEXUSWAVEのWebコンソール
* **[NEXUSWAVE-HMI-LOCAL](https://github.com/JuanenRac/NEXUSWAVE-HMI-LOCAL)** - 操作用のローカルタッチスクリーン
* **[NEXUSWAVE-HARDWARE](https://github.com/JuanenRac/NEXUSWAVE-HARDWARE)** - 電子回路、機構、アナログMPX系
* **[NEXUSWAVE-TOOLS](https://github.com/JuanenRac/NEXUSWAVE-TOOLS)** - 試験・診断・保守のユーティリティ
* **[NEXUSWAVE-UPDATER](https://github.com/JuanenRac/NEXUSWAVE-UPDATER)** - コンピューターで NEXUSWAVE を導入・更新
* **[NEXUSWAVE-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-ANDROID)** - Androidでの遠隔操作と監視
* **[NEXUSWAVE-IOS](https://github.com/JuanenRac/NEXUSWAVE-IOS)** - iPhone での遠隔操作と監視
* **[NEXUSWAVE-WATCH-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-WATCH-ANDROID)** - Wear OSウォッチでの状態とアラーム

## 👤 作者

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## ライセンス

GPL-3.0-or-later。[LICENSE](LICENSE)を参照。第三者のコードを再利用する前にライセンスを確認してください。
