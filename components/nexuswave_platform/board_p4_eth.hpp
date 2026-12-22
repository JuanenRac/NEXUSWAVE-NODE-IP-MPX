// NEXUSWAVE-FIRMWARE - the Waveshare ESP32-P4-ETH: ESP32-P4 with an IP101 Ethernet PHY on RMII. Not yet run on the board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The pins are read from the schematic that the manufacturer publishes for this board.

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

// Chips of revision 1.x and 3.x need different images, so the two have different board names and refuse each other's updates.
#if CONFIG_ESP32P4_SELECTS_REV_LESS_V3
constexpr const char* kBoardId = "p4ethv1";
#else
constexpr const char* kBoardId = "p4eth";
#endif

}  // namespace nexuswave::esp::board
