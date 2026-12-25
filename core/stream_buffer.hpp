// NEXUSWAVE-NODE-IP-MPX - buffer of the received audio that absorbs the drift between the clock of the source and the clock of
// the output.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nexuswave {

struct Frame {
    float left = 0.0F;
    float right = 0.0F;
};

struct StreamBufferConfig {
    std::uint32_t sample_rate = 48000;    // nominal rate of the source: 44100, 48000, 88200 or 96000
    std::uint32_t target_ms = 60;         // audio held right after a packet arrives; more than a packet plus its jitter
    std::uint32_t capacity_ms = 200;      // beyond this the oldest audio is dropped
    double max_correction_ppm = 500.0;    // largest speed change; 0 turns the correction off
    double loop_rate = 0.05;              // natural frequency of the correction, in radians per second
    double smoothing_s = 1.0;             // time constant that smooths the jitter of the arrivals
};

struct StreamBufferCounters {
    std::uint64_t underruns = 0;       // times the buffer ran dry and started to fill again
    std::uint64_t dropped = 0;         // frames thrown away because the buffer was full
    std::uint64_t invalid_input = 0;   // samples that were not finite numbers, taken as silence
};

// Frames go in as they arrive, at the pace of the source. They come out at the nominal rate of the source, paced by whoever
// calls pop(), that is by the clock of the output. The difference between the two clocks is followed by reading the buffer a
// little faster or slower, with a windowed-sinc interpolator that is flat up to 15 kHz. It is not thread safe.
class StreamBuffer {
public:
    static constexpr double kPassHz = 15000.0;
    static constexpr double kAttenuationDb = 96.0;
    static constexpr std::size_t kPhases = 512;
    static constexpr std::size_t kShortest = 18;  // taps

    static bool config_is_valid(const StreamBufferConfig& config) {
        const std::uint32_t rate = config.sample_rate;
        const bool known = rate == 44100 || rate == 48000 || rate == 88200 || rate == 96000;
        const bool sizes = config.target_ms >= 5 && config.capacity_ms >= 2 * config.target_ms && config.capacity_ms <= 2000;
        const bool loop = config.max_correction_ppm >= 0.0 && config.max_correction_ppm <= 5000.0 && config.loop_rate > 0.0 &&
                          config.loop_rate <= 1.0 && config.smoothing_s >= 0.0 && config.smoothing_s <= 60.0;
        return known && sizes && loop;
    }

    // An invalid configuration is refused and nothing changes. It allocates memory; push() and pop() do not.
    bool configure(const StreamBufferConfig& config) {
        if (!config_is_valid(config)) {
            return false;
        }
        config_ = config;
        design();
        target_ = static_cast<std::uint64_t>(config.sample_rate) * config.target_ms / 1000;
        capacity_ = static_cast<std::uint64_t>(config.sample_rate) * config.capacity_ms / 1000;
        ring_.assign(static_cast<std::size_t>(capacity_) + length_, Frame{});
        reset();
        return true;
    }

    // Empties the buffer and forgets the drift learnt so far.
    void reset() {
        ring_.assign(ring_.size(), Frame{});
        written_ = length_;  // the filter starts on silence
        index_ = length_;
        fraction_ = 0;
        playing_ = false;
        smoothed_ = 0.0;
        integral_ = 0.0;
        correct(0.0);
        counters_ = StreamBufferCounters{};
        batching_ = false;
        unmeasured_ = 0;
        played_ = 0;
        aligned_ = false;
    }

    // Changes the audio to hold after an arrival, between 5 ms and half the capacity, as a fixed link offset asks for. A
    // change of more than 5 ms is taken at once; a smaller one is followed by the speed correction.
    void set_target(std::uint64_t frames) {
        const std::uint64_t least = config_.sample_rate / 200;
        const std::uint64_t wanted = frames < least ? least : frames > capacity_ / 2 ? capacity_ / 2 : frames;
        const std::uint64_t change = wanted > target_ ? wanted - target_ : target_ - wanted;
        target_ = wanted;
        if (playing_ && !aligned_ && change > least && written_ - length_ >= target_) {
            jump_to_target();
        }
    }
    std::uint64_t target() const { return target_; }

    // Between begin_batch() and end_batch() the pushes are taken as one arrival: the fill, which steers the speed, is measured
    // once, at the end. For packets that are handed over together after having waited, whose fill in between says nothing
    // about the clock of the source.
    void begin_batch() { batching_ = true; }

    void end_batch() {
        batching_ = false;
        if (playing_ && !aligned_ && unmeasured_ > 0) {
            follow(static_cast<double>(unmeasured_) / config_.sample_rate);
        }
        unmeasured_ = 0;
    }

    void push(const Frame* frames, std::size_t count) {
        if (ring_.empty() || count == 0) {
            return;
        }
        for (std::size_t i = 0; i < count; ++i, ++written_) {
            ring_[static_cast<std::size_t>(written_ % ring_.size())] = Frame{finite(frames[i].left), finite(frames[i].right)};
        }
        if (!playing_) {
            if (written_ - length_ >= target_) {
                playing_ = true;
                jump_to_target();
            }
            return;
        }
        if (written_ - index_ > capacity_) {
            const std::uint64_t before = index_;
            jump_to_target();
            counters_.dropped += index_ - before;
            return;
        }
        if (aligned_) {
            return;  // align() steers the speed
        }
        if (batching_) {
            unmeasured_ += count;
            return;
        }
        follow(static_cast<double>(count) / config_.sample_rate);
    }

    // Writes count frames for the output clock. While the buffer fills, and after it has run dry, they are silence; the return
    // value is the number of frames that carry audio of the source.
    std::size_t pop(Frame* frames, std::size_t count) {
        std::size_t done = 0;
        while (playing_ && done < count) {
            if (index_ + length_ / 2 >= written_) {
                playing_ = false;
                ++counters_.underruns;
                break;
            }
            Frame frame = interpolated();
            // A short fade where the audio starts, jumps or runs out: an abrupt step would become a spike after the
            // pre-emphasis. In the middle of a stream the gain is 1 and nothing changes.
            const std::uint64_t ramp = config_.sample_rate / 1000;  // 1 ms
            const std::uint64_t ahead = written_ - index_ - length_ / 2;
            const std::uint64_t edge = ahead < played_ ? ahead : played_;
            if (edge < ramp) {
                const float gain = static_cast<float>(edge) / static_cast<float>(ramp);
                frame.left *= gain;
                frame.right *= gain;
            }
            ++played_;
            frames[done++] = frame;
            const std::uint64_t next = static_cast<std::uint64_t>(fraction_) + step_;
            index_ += next >> 32;
            fraction_ = static_cast<std::uint32_t>(next);
        }
        for (std::size_t i = done; i < count; ++i) {
            frames[i] = Frame{};
        }
        return done;
    }

    bool playing() const { return playing_; }

    // Steers by a playout time in place of the fill, for a receiver that shares a clock with the sender. `late` is how many
    // source frames the next pop() is behind where that time says it should be (negative: ahead). The first call after the
    // audio starts, and an error above 5 ms, move the read position at once; a smaller one is followed by the speed
    // correction. elapsed is the time since the last call, in seconds. False, and the fill steers again, when the buffer is
    // not playing or does not hold the audio of that moment.
    bool align(double late, double elapsed) {
        if (!playing_ || !std::isfinite(late)) {
            return false;
        }
        const double limit = config_.sample_rate * 0.005;
        if (!aligned_ || played_ == 0 || late > limit || late < -limit) {
            const double wanted = static_cast<double>(index_) + fraction() + late;
            const std::uint64_t held = written_ > capacity_ + length_ ? written_ - capacity_ : length_;
            if (wanted < static_cast<double>(held) || wanted + static_cast<double>(length_ / 2) + 1.0 >= static_cast<double>(written_)) {
                aligned_ = false;
                return false;
            }
            aligned_ = true;
            index_ = static_cast<std::uint64_t>(wanted);
            fraction_ = static_cast<std::uint32_t>((wanted - static_cast<double>(index_)) * 4294967296.0);
            smoothed_ = 0.0;
            if (late > limit || late < -limit) {
                played_ = 0;  // a jump that can be heard starts with the fade
            }
            correct(integral_);
            return true;
        }
        steer(late / config_.sample_rate, elapsed);
        return true;
    }
    // Back to steering by the fill, when the clock is lost.
    void release_alignment() { aligned_ = false; }
    bool aligned() const { return aligned_; }

    // Frames pushed since the start, the silence that replaced lost audio included.
    std::uint64_t pushed() const { return written_ - length_; }

    // How much faster than nominal the buffer is being read, in parts per million: the drift of the source once settled.
    double correction_ppm() const { return correction_ * 1.0e6; }

    // Frames waiting to be played.
    double fill() const { return static_cast<double>(written_ - index_) - fraction(); }

    // Source frame, counted from the first one pushed, that the next frame of pop() corresponds to.
    double position() const { return static_cast<double>(index_ - length_) + fraction(); }

    const StreamBufferCounters& counters() const { return counters_; }

private:
    static double bessel_i0(double x) {
        double term = 1.0;
        double sum = 1.0;
        for (int k = 1; k < 40; ++k) {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
        }
        return sum;
    }

    // Pass band up to 15 kHz, stop band from the sample rate less 15 kHz, where the first image of the pass band starts.
    void design() {
        constexpr double pi = 3.14159265358979323846;
        const double rate = static_cast<double>(config_.sample_rate);
        const double transition = 2.0 * pi * (rate - 2.0 * kPassHz) / rate;
        const std::size_t order = static_cast<std::size_t>(std::ceil((kAttenuationDb - 7.95) / (2.285 * transition)));
        // At 88.2 and 96 kHz the transition is so wide that the estimate gives a filter too short to reach the attenuation.
        length_ = order + order % 2 < kShortest ? kShortest : order + order % 2;
        const double half = static_cast<double>(length_) / 2.0;
        const double beta = 0.1102 * (kAttenuationDb - 8.7);
        table_.assign((kPhases + 1) * length_, 0.0F);
        std::vector<double> row(length_);
        for (std::size_t phase = 0; phase <= kPhases; ++phase) {
            double total = 0.0;
            for (std::size_t j = 0; j < length_; ++j) {
                const double offset = static_cast<double>(j) - half + static_cast<double>(phase) / static_cast<double>(kPhases);
                const double sinc = offset == 0.0 ? 1.0 : std::sin(pi * offset) / (pi * offset);
                const double inside = 1.0 - (offset / half) * (offset / half);
                row[j] = sinc * bessel_i0(beta * std::sqrt(inside > 0.0 ? inside : 0.0)) / bessel_i0(beta);
                total += row[j];
            }
            for (std::size_t j = 0; j < length_; ++j) {
                table_[phase * length_ + j] = static_cast<float>(row[j] / total);
            }
        }
    }

    float finite(float value) {
        if (std::isfinite(value)) {
            return value;
        }
        ++counters_.invalid_input;
        return 0.0F;
    }

    double fraction() const { return static_cast<double>(fraction_) / 4294967296.0; }

    void jump_to_target() {
        index_ = written_ - target_;
        fraction_ = 0;
        aligned_ = false;
        smoothed_ = 0.0;
        played_ = 0;
    }

    void correct(double value) {
        correction_ = value;
        step_ = static_cast<std::uint64_t>((1.0 + value) * 4294967296.0 + 0.5);
    }

    double limited(double value) const {
        const double limit = config_.max_correction_ppm * 1.0e-6;
        return value > limit ? limit : value < -limit ? -limit : value;
    }

    // Proportional and integral control of the fill, measured right after an arrival so that the size of the packets does not
    // show in it. Critically damped: the integral ends up holding the drift of the source.
    void follow(double elapsed) { steer((fill() - static_cast<double>(target_)) / config_.sample_rate, elapsed); }

    // error: seconds the reading is behind where it should be.
    void steer(double error, double elapsed) {
        smoothed_ += (error - smoothed_) * elapsed / (config_.smoothing_s + elapsed);
        integral_ = limited(integral_ + config_.loop_rate * config_.loop_rate * smoothed_ * elapsed);
        correct(limited(2.0 * config_.loop_rate * smoothed_ + integral_));
    }

    Frame interpolated() const {
        const std::uint64_t scaled = static_cast<std::uint64_t>(fraction_) * kPhases;
        const std::size_t phase = static_cast<std::size_t>(scaled >> 32);
        const double between = static_cast<double>(static_cast<std::uint32_t>(scaled)) / 4294967296.0;
        const float* low = table_.data() + phase * length_;
        const float* high = low + length_;
        std::size_t at = static_cast<std::size_t>((index_ + length_ / 2) % ring_.size());
        double left = 0.0;
        double right = 0.0;
        for (std::size_t j = 0; j < length_; ++j) {
            const double tap = low[j] + between * (static_cast<double>(high[j]) - low[j]);
            left += tap * ring_[at].left;
            right += tap * ring_[at].right;
            at = at == 0 ? ring_.size() - 1 : at - 1;
        }
        return Frame{static_cast<float>(left), static_cast<float>(right)};
    }

    StreamBufferConfig config_{};
    std::vector<float> table_;
    std::vector<Frame> ring_;
    std::size_t length_ = 0;
    std::uint64_t target_ = 0;
    std::uint64_t capacity_ = 0;
    std::uint64_t written_ = 0;   // frames written, counting the silence the filter starts on
    std::uint64_t index_ = 0;     // whole part of the read position
    std::uint32_t fraction_ = 0;  // and its fraction, in parts of 2^32
    std::uint64_t step_ = 1ULL << 32;
    bool playing_ = false;
    bool batching_ = false;
    bool aligned_ = false;  // steered by a playout time, not by the fill
    std::uint64_t unmeasured_ = 0;  // frames pushed in the open batch
    std::uint64_t played_ = 0;      // frames read since the audio started or jumped, for the fade
    double smoothed_ = 0.0;
    double integral_ = 0.0;
    double correction_ = 0.0;
    StreamBufferCounters counters_{};
};

}  // namespace nexuswave
