// NEXUSWAVE-NODE-IP-MPX - status of the audio chain that the node would publish.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The model of the status, its check and its JSON text are the ones of NEXUSWAVE-AUDIO-DSP (core/dsp/chain_status.hpp, a locked
// copy); they are only brought into this namespace here. What this file adds is what only the node knows: how the status is
// filled from the RTP counters, the speed correction of the stream buffer, the real peak limiter of the library and the level
// measured on the composite that the generator writes. Nothing here opens a socket or publishes a message.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "dsp/chain_status.hpp"
#include "dsp/levels.hpp"
#include "dsp/mpx_generator.hpp"
#include "rtp_receiver.hpp"

namespace nexuswave {

using dsp::ChainStatus;
using dsp::chain_node_id_is_valid;
using dsp::chain_status_is_valid;
using dsp::chain_status_to_json;
using dsp::kChainCounterMax;
using dsp::kSilenceDbfs;
using dsp::level_to_dbfs;

// The status of the node from what it counts: the packets handed to the audio input, those that were lost and those that came
// late (RtpCounters), the speed correction of the stream buffer as the clock drift, and the state of the limiter. The level is a
// linear peak or RMS value, 1.0 being full scale. The limiter cannot be active when it is off.
inline ChainStatus make_chain_status(const std::string& node_id, double level, const RtpCounters& rtp, double clock_drift_ppm,
                                     bool limiter_enabled, bool limiter_active, std::uint16_t programme_id,
                                     const std::string& programme_name, std::uint64_t now_ms) {
    static const char kDigits[] = "0123456789ABCDEF";
    ChainStatus status;
    status.node_id = node_id;
    status.level_dbfs = level_to_dbfs(level);
    status.clock_drift_ppm = clock_drift_ppm;
    status.rtp_received = rtp.packets;
    status.rtp_lost = rtp.lost;
    status.rtp_reordered = rtp.reordered;
    status.limiter_enabled = limiter_enabled;
    status.limiter_active = limiter_enabled && limiter_active;
    status.rds_pi = {kDigits[(programme_id >> 12) & 0xF], kDigits[(programme_id >> 8) & 0xF], kDigits[(programme_id >> 4) & 0xF],
                     kDigits[programme_id & 0xF]};
    status.rds_ps = programme_name;
    status.updated_ms = now_ms;
    return status;
}

// Measures the composite that the generator writes and turns what it counts into the status of the chain.
//   - The level is the highest absolute value of the composite since the last status (peak of levels.hpp, 1.0 is full scale).
//   - The limiter is enabled when its configuration says so, and active when the real PeakLimiter of the generator lowered the
//     gain for at least one sample since the last status (the counter limiter_reduced of the generator went up).
class ChainMeter {
public:
    // Takes a block of the composite exactly as the generator wrote it.
    void observe(const float* composite, std::size_t count) {
        const double block = static_cast<double>(dsp::peak(composite, count));
        if (block > peak_) {
            peak_ = block;
        }
    }

    // The status for now. The level and the limiter activity start again from this moment. When the generator was configured
    // again its counters start from zero: that is read as no reduction until the counter grows.
    ChainStatus snapshot(const std::string& node_id, const dsp::MpxCounters& counters, const dsp::LimiterConfig& limiter,
                         const RtpCounters& rtp, double clock_drift_ppm, std::uint16_t programme_id,
                         const std::string& programme_name, std::uint64_t now_ms) {
        const bool reducing = counters.limiter_reduced > reduced_seen_;
        reduced_seen_ = counters.limiter_reduced;
        const double level = peak_;
        peak_ = 0.0;
        return make_chain_status(node_id, level, rtp, clock_drift_ppm, limiter.enabled, reducing, programme_id, programme_name, now_ms);
    }

private:
    double peak_ = 0.0;
    std::uint64_t reduced_seen_ = 0;
};

}  // namespace nexuswave
