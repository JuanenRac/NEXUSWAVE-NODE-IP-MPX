// NEXUSWAVE-FIRMWARE - signature vectors made with a key that was thrown away after making them.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
// The image is 5000 bytes, byte i being (i * 7) mod 256.

#pragma once

constexpr const char* kTestKeyHex =
    R"(53d6654e0ef520c02fa3ea3c85dc45b167452da5dd20fb6668d64ddc4a5aefeb)";
constexpr const char* kGood =
    R"({"schema":"nexuswave-fw-update/1","component":"nexuswave-test","board":"sim","version":"0.2.0","size":5000,"sha256":"b0abe1fc3221488396cb845b73dad2a0838923837dfd67247b06e596fff3f2c3","signature":"72a260141db3ea0bfa255bbf17d77ba441b2902a93c87cd1886f24528a26ce1e202e855953946438b6a619fc05610a072cc62a102efb218c2812764d25e95001"})";
constexpr const char* kOlder =
    R"({"schema":"nexuswave-fw-update/1","component":"nexuswave-test","board":"sim","version":"0.0.9","size":5000,"sha256":"b0abe1fc3221488396cb845b73dad2a0838923837dfd67247b06e596fff3f2c3","signature":"302b32981b9743f4079511ba8461e0637ba1bffe5dae1918bab16ccb40e037dde9ec30fcee20438a31d25ea4f98b42d936768d7e40697a513b6cbbcd001cb60d"})";
constexpr const char* kOtherComponent =
    R"({"schema":"nexuswave-fw-update/1","component":"nexuswave-other","board":"sim","version":"0.2.0","size":5000,"sha256":"b0abe1fc3221488396cb845b73dad2a0838923837dfd67247b06e596fff3f2c3","signature":"f289f417d0550f52c7239242401452e2694d11b633894586c4eaef72c72b6fd69374f5c9afab4b3301b688ba53f5d18c454d7b9781e63df3414bca9817332e05"})";
constexpr const char* kOtherBoard =
    R"({"schema":"nexuswave-fw-update/1","component":"nexuswave-test","board":"other","version":"0.2.0","size":5000,"sha256":"b0abe1fc3221488396cb845b73dad2a0838923837dfd67247b06e596fff3f2c3","signature":"94f0038bcfa3643346d5fb773c6f031c985ab4e043fc09ec22aa3b93bf4989edd1c1f1204e839fd7d97be42d3bda464c0e5fd63de1081c0382e8508ab69b6f0c"})";
