// NEXUSWAVE-NODE-IP-MPX - host tests of the readings for level meters.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../core/chain_meters.hpp"
#include "../core/dsp/mpx_generator.hpp"
#include "../core/mpx_analyzer.hpp"

static int failures = 0;
#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                   \
        }                                                                 \
    } while (false)

using nexuswave::dsp::StereoFrame;

int main() {
    nexuswave::StereoMeter meter;
    CHECK(!meter.take(-60.0).has_value());  // no audio is not silence

    std::vector<StereoFrame> frames(48000);
    for (std::size_t i = 0; i < frames.size(); ++i) {
        frames[i].left = static_cast<float>(0.5 * std::sin(6.283185307179586 * 1000.0 * static_cast<double>(i) / 48000.0));
        frames[i].right = 0.0F;
    }
    meter.add(frames.data(), frames.size());
    auto levels = meter.take(-60.0);
    CHECK(levels.has_value());
    CHECK(std::fabs(levels->left.peak_dbfs + 6.02) < 0.05);
    CHECK(std::fabs(levels->left.rms_dbfs + 9.03) < 0.05);
    CHECK(levels->right.peak_dbfs == -120.0);
    CHECK(!levels->silence);
    CHECK(levels->clipped_samples == 0);

    const StereoFrame full[2] = {{1.0F, -1.0F}, {0.0001F, 0.0F}};
    meter.add(full, 2);
    CHECK(meter.take(-60.0)->clipped_samples == 2);
    meter.add(full + 1, 1);
    CHECK(meter.take(-60.0)->silence);

    // The composite of the generator, read back by the analyser: the pilot and the RDS are measured, not taken from the settings.
    nexuswave::dsp::MpxGenerator generator;
    nexuswave::dsp::RdsConfig rds;
    rds.pi = 0xE123;
    rds.ps = "NEXUSSIM";
    CHECK(generator.rds().set_config(rds).empty());
    nexuswave::MpxAnalyzer analyzer;
    CHECK(analyzer.configure(192000));
    std::vector<float> composite(19200);
    std::vector<StereoFrame> block(composite.size());
    nexuswave::MpxReport report;
    for (int i = 0; i < 20; ++i) {
        generator.process(block.data(), composite.data(), composite.size());
        analyzer.process(composite.data(), composite.size());
        report = analyzer.finish_window();
    }
    CHECK(report.pilot_percent && std::fabs(*report.pilot_percent - 9.0F) < 0.3F);
    CHECK(report.rds_percent && *report.rds_percent > 1.5F);
    CHECK(report.deviation_khz && *report.deviation_khz > 5.0F && *report.deviation_khz < 20.0F);

    nexuswave::ChainMeterReadings readings;
    std::string out;
    CHECK(nexuswave::chain_status_with_meters("{\"a\":1}", true, readings, out));
    CHECK(out == "{\"a\":1,\"simulated\":true,\"meters\":{\"window_ms\":500}}");
    readings.input = levels;
    readings.mpx = nexuswave::MpxLevels{41.0F, {}, 2.5F, 3};
    CHECK(nexuswave::chain_status_with_meters("{\"a\":1}", true, readings, out));
    CHECK(out.find("\"left\":{\"peak_dbfs\":-6.02,\"rms_dbfs\":-9.03}") != std::string::npos);
    CHECK(out.find("\"mpx\":{\"deviation_khz\":41.00,\"rds_percent\":2.50,\"clipped_samples\":3}") != std::string::npos);
    CHECK(out.find("pilot_percent") == std::string::npos);
    readings.window_ms = 0;
    CHECK(!nexuswave::chain_status_with_meters("{\"a\":1}", true, readings, out));
    readings.window_ms = 500;
    CHECK(!nexuswave::chain_status_with_meters("text", true, readings, out));

    std::printf(failures == 0 ? "OK\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
