// NEXUSWAVE-FIRMWARE - the Waveshare ESP32-P4-ETH: ESP32-P4 with an IP101 Ethernet PHY on RMII. Not yet run on the board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The pins are read from the schematic and the documentation that the manufacturer publishes for this board. None has
// been confirmed on a board. The same map, with what uses each pin, is in pins_p4_eth.json.

#pragma once

#include "sdkconfig.h"

namespace nexuswave::esp::board {

constexpr int kEthMdc = 31;
constexpr int kEthMdio = 52;
constexpr int kEthPhyReset = 51;
constexpr int kEthRefClock = 50;  // the PHY gives the 50 MHz clock to the chip
constexpr int kEthTxEnable = 49;
constexpr int kEthTxd0 = 34;
constexpr int kEthTxd1 = 35;
constexpr int kEthCrsDv = 28;
constexpr int kEthRxd0 = 29;
constexpr int kEthRxd1 = 30;
constexpr int kEthPhyAddress = 1;  // PHY_AD0 pulled up, PHY_AD3 pulled down

// The audio codec (ES8311) and its amplifier, as the manufacturer documents them. No image drives these pins yet.
constexpr int kI2cSda = 7;
constexpr int kI2cScl = 8;
constexpr int kI2sDataOut = 9;  // to the codec
constexpr int kI2sWordSelect = 10;
constexpr int kI2sDataIn = 11;  // from the codec
constexpr int kI2sBitClock = 12;
constexpr int kI2sMasterClock = 13;
constexpr int kAmplifierEnable = 53;  // active high

// Chips of revision 1.x and 3.x need different images, so the two have different board names and refuse each other's updates.
#if CONFIG_ESP32P4_SELECTS_REV_LESS_V3
constexpr const char* kBoardId = "p4ethv1";
#else
constexpr const char* kBoardId = "p4eth";
#endif

}  // namespace nexuswave::esp::board
