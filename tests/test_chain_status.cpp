// NEXUSWAVE-NODE-IP-MPX - tests of the status of the audio chain and its JSON text.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// With a folder as the first argument the program also writes the statuses it builds, one file each, so that
// tests/test_chain_contract.py can check them against the schema of the server.

#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "../core/chain_status.hpp"

using namespace nexuswave;

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

static ChainStatus sample() {
    ChainStatus status;
    status.node_id = "ip-mpx-1";
    status.level_dbfs = -12.5;
    status.clock_drift_ppm = 3.2;
    status.rtp_received = 100;
    status.rtp_lost = 1;
    status.rtp_reordered = 2;
    status.limiter_enabled = true;
    status.limiter_active = false;
    status.rds_pi = "C0DE";
    status.rds_ps = "NEXUS";
    status.updated_ms = 1700000000000ULL;
    return status;
}

static void write(const char* folder, const std::string& name, const std::string& text) {
    const std::string path = std::string(folder) + "/" + name + ".json";
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        std::printf("FAIL cannot write %s\n", path.c_str());
        ++failures;
        return;
    }
    std::fwrite(text.data(), 1, text.size(), file);
    std::fclose(file);
}

int main(int argc, char** argv) {
    std::string json;

    CHECK(chain_status_to_json(sample(), json));
    CHECK(json ==
          "{\"node_id\":\"ip-mpx-1\",\"level_dbfs\":-12.50,\"clock_drift_ppm\":3.20,\"rtp\":{\"received\":100,\"lost\":1,"
          "\"reordered\":2},\"peak_limiter\":{\"enabled\":true,\"active\":false},\"rds\":{\"pi\":\"C0DE\",\"ps\":\"NEXUS\"},"
          "\"updated_ms\":1700000000000}");

    std::vector<std::pair<std::string, ChainStatus>> good;
    good.emplace_back("typical", sample());
    ChainStatus quiet;
    quiet.node_id = "a";
    quiet.rds_pi = "0000";
    good.emplace_back("quiet", quiet);
    ChainStatus busy = sample();
    busy.level_dbfs = 0.0;
    busy.clock_drift_ppm = -499.994;
    busy.limiter_active = true;
    busy.rds_ps = "A\"B\\C D";
    busy.rtp_received = kChainCounterMax;
    good.emplace_back("busy", busy);
    for (const auto& item : good) {
        std::string text;
        CHECK(chain_status_to_json(item.second, text));
        if (argc > 1) {
            write(argv[1], item.first, text);
        }
    }

    // Numbers are written the same way whatever the locale: two decimals, a point, no negative zero.
    ChainStatus zero = sample();
    zero.level_dbfs = -0.004;
    zero.clock_drift_ppm = -0.004;
    CHECK(chain_status_to_json(zero, json));
    CHECK(json.find("\"level_dbfs\":0.00,\"clock_drift_ppm\":0.00") != std::string::npos);
    busy.clock_drift_ppm = -499.994;
    CHECK(chain_status_to_json(busy, json));
    CHECK(json.find("\"clock_drift_ppm\":-499.99") != std::string::npos);
    CHECK(json.find("\"ps\":\"A\\\"B\\\\C D\"") != std::string::npos);

    // Anything the contract would refuse is not written, and the text that was there stays.
    std::vector<ChainStatus> bad;
    for (int variant = 0; variant < 14; ++variant) {
        ChainStatus status = sample();
        switch (variant) {
            case 0: status.node_id = ""; break;
            case 1: status.node_id = "Bad Node"; break;
            case 2: status.node_id = "-start"; break;
            case 3: status.node_id = std::string(64, 'a'); break;
            case 4: status.level_dbfs = 0.5; break;
            case 5: status.level_dbfs = std::numeric_limits<double>::quiet_NaN(); break;
            case 6: status.clock_drift_ppm = std::numeric_limits<double>::infinity(); break;
            case 7: status.rtp_lost = kChainCounterMax + 1; break;
            case 8: status.limiter_enabled = false; status.limiter_active = true; break;
            case 9: status.rds_pi = "c0de"; break;
            case 10: status.rds_pi = "C0D"; break;
            case 11: status.rds_ps = "NINECHARS"; break;
            case 12: status.rds_ps = "a\nb"; break;
            default: status.updated_ms = kChainCounterMax + 1; break;
        }
        bad.push_back(status);
    }
    for (const ChainStatus& status : bad) {
        std::string text = "kept";
        CHECK(!chain_status_is_valid(status));
        CHECK(!chain_status_to_json(status, text));
        CHECK(text == "kept");
    }

    // The status of the node from what it counts.
    RtpCounters counters;
    counters.packets = 500;
    counters.lost = 3;
    counters.reordered = 4;
    counters.duplicates = 9;  // not part of the status
    ChainStatus made = make_chain_status("ip-mpx-2", 0.25, counters, -12.34, true, true, 0xBEEF, "NEXUS FM", 42);
    CHECK(chain_status_is_valid(made));
    CHECK(made.rtp_received == 500 && made.rtp_lost == 3 && made.rtp_reordered == 4);
    CHECK(made.rds_pi == "BEEF" && made.rds_ps == "NEXUS FM" && made.limiter_active && made.updated_ms == 42);
    CHECK(made.level_dbfs < -12.0 && made.level_dbfs > -12.1);
    CHECK(chain_status_to_json(made, json));
    CHECK(json.find("\"rtp\":{\"received\":500,\"lost\":3,\"reordered\":4}") != std::string::npos);
    if (argc > 1) {
        write(argv[1], "from_counters", json);
    }
    ChainStatus off = make_chain_status("ip-mpx-2", 0.0, counters, 0.0, false, true, 0x0001, "", 0);
    CHECK(!off.limiter_enabled && !off.limiter_active);
    CHECK(off.rds_pi == "0001" && off.level_dbfs == kSilenceDbfs);
    CHECK(chain_status_is_valid(off));

    CHECK(level_to_dbfs(1.0) == 0.0);
    CHECK(level_to_dbfs(2.0) == 0.0);
    CHECK(level_to_dbfs(0.0) == kSilenceDbfs);
    CHECK(level_to_dbfs(-0.5) == kSilenceDbfs);
    CHECK(level_to_dbfs(std::numeric_limits<double>::quiet_NaN()) == kSilenceDbfs);
    CHECK(level_to_dbfs(1.0e-9) == kSilenceDbfs);
    CHECK(level_to_dbfs(0.5) < -6.0 && level_to_dbfs(0.5) > -6.03);

    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
