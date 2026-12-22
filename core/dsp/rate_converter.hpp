// NEXUSWAVE-AUDIO-DSP - sample rate conversion of a 44.1, 48, 88.2 or 96 kHz source up to the rate of the composite.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "audio_source.hpp"
#include "kaiser.hpp"

namespace nexuswave::dsp {

// Polyphase low-pass interpolator, linear phase. Flat up to 15 kHz; everything from half the input rate up, where the images
// of the input start, is about 96 dB down, and from 24 kHz for the 88.2 and 96 kHz sources, so that their ultrasonic content
// does not reach the pre-emphasis. The position of each output sample is counted with integers, so any pair of rates keeps its
// exact ratio however long it runs. It follows the nominal rates: it does not follow a second clock.
class RateConverter {
public:
    static constexpr double kPassHz = 15000.0;
    // Highest frequency where the stop band may start.
    static constexpr double kHighestStopHz = 24000.0;
    static constexpr double kAttenuationDb = 96.0;
    // Filters tabulated between two input samples; the ones in between are interpolated in a straight line.
    static constexpr std::size_t kPhases = 512;
    static constexpr std::uint32_t kMaximumOutputRate = 768000;

    static bool rates_are_supported(std::uint32_t input_rate, std::uint32_t output_rate) {
        const bool input = input_rate == 44100 || input_rate == 48000 || input_rate == 88200 || input_rate == 96000;
        return input && output_rate >= input_rate && output_rate <= kMaximumOutputRate;
    }

    // Designs the filter and restarts. Unsupported rates are refused and nothing changes. It allocates memory.
    bool configure(std::uint32_t input_rate, std::uint32_t output_rate) {
        if (!rates_are_supported(input_rate, output_rate)) {
            return false;
        }
        constexpr double pi = 3.14159265358979323846;
        const double rate = static_cast<double>(input_rate);
        const double stop = rate / 2.0 < kHighestStopHz ? rate / 2.0 : kHighestStopHz;
        length_ = kaiser_order(kAttenuationDb, 2.0 * pi * (stop - kPassHz) / rate);
        const double cutoff = (kPassHz + stop) / 2.0 / rate;
        const double half = static_cast<double>(length_) / 2.0;
        const double beta = kaiser_beta(kAttenuationDb);
        table_.assign((kPhases + 1) * length_, 0.0F);
        std::vector<double> row(length_);
        for (std::size_t phase = 0; phase <= kPhases; ++phase) {
            double total = 0.0;
            for (std::size_t j = 0; j < length_; ++j) {
                const double offset = static_cast<double>(j) - half + static_cast<double>(phase) / static_cast<double>(kPhases);
                const double sinc = offset == 0.0 ? 2.0 * cutoff : std::sin(2.0 * pi * cutoff * offset) / (pi * offset);
                row[j] = sinc * kaiser_window(offset / half, beta);
                total += row[j];
            }
            for (std::size_t j = 0; j < length_; ++j) {
                table_[phase * length_ + j] = static_cast<float>(row[j] / total);
            }
        }
        input_rate_ = input_rate;
        output_rate_ = output_rate;
        reset();
        return true;
    }

    // Forgets the input already seen and starts again from silence.
    void reset() {
        history_.assign(2 * length_, StereoFrame{});
        newest_ = 0;
        remainder_ = 0;
        due_ = 1;
        invalid_input_ = 0;
    }

    // Delay through the converter, in output samples. It is not a whole number for most pairs of rates.
    double delay() const {
        return input_rate_ == 0 ? 0.0 : static_cast<double>(length_ / 2) * output_rate_ / input_rate_;
    }

    // Input samples that were not finite numbers, taken as silence.
    std::uint64_t invalid_input() const { return invalid_input_; }

    // Input frames that process() needs to write count more output frames.
    std::size_t needed(std::size_t count) const {
        if (count == 0 || output_rate_ == 0) {
            return 0;
        }
        return static_cast<std::size_t>(due_ + (remainder_ + static_cast<std::uint64_t>(count - 1) * input_rate_) / output_rate_);
    }

    // Writes up to capacity frames from up to available input frames. Returns how many it wrote and leaves in used how many
    // input frames it took. It does not allocate memory.
    std::size_t process(const StereoFrame* input, std::size_t available, StereoFrame* output, std::size_t capacity,
                        std::size_t& used) {
        used = 0;
        if (output_rate_ == 0) {
            return 0;
        }
        std::size_t written = 0;
        while (written < capacity) {
            while (due_ > 0 && used < available) {
                push(input[used++]);
                --due_;
            }
            if (due_ > 0) {
                break;
            }
            output[written++] = filtered();
            remainder_ += input_rate_;
            due_ = remainder_ / output_rate_;
            remainder_ %= output_rate_;
        }
        return written;
    }

private:
    float finite(float value) {
        if (std::isfinite(value)) {
            return value;
        }
        ++invalid_input_;
        return 0.0F;
    }

    // The history is written twice, length_ apart, so the newest length_ frames are always in one piece, newest first.
    void push(const StereoFrame& frame) {
        newest_ = newest_ == 0 ? length_ - 1 : newest_ - 1;
        const StereoFrame clean{finite(frame.left), finite(frame.right)};
        history_[newest_] = clean;
        history_[newest_ + length_] = clean;
    }

    StereoFrame filtered() const {
        const std::uint64_t scaled = remainder_ * kPhases;
        const std::size_t phase = static_cast<std::size_t>(scaled / output_rate_);
        const double between = static_cast<double>(scaled % output_rate_) / output_rate_;
        const float* low = table_.data() + phase * length_;
        const float* high = low + length_;
        const StereoFrame* frames = history_.data() + newest_;
        double left = 0.0;
        double right = 0.0;
        for (std::size_t j = 0; j < length_; ++j) {
            const double tap = low[j] + between * (static_cast<double>(high[j]) - low[j]);
            left += tap * frames[j].left;
            right += tap * frames[j].right;
        }
        return StereoFrame{static_cast<float>(left), static_cast<float>(right)};
    }

    std::vector<float> table_;
    std::vector<StereoFrame> history_;
    std::size_t length_ = 0;
    std::size_t newest_ = 0;
    std::uint32_t input_rate_ = 0;
    std::uint32_t output_rate_ = 0;
    std::uint64_t remainder_ = 0;  // position between two input samples, in parts of output_rate_
    std::uint64_t due_ = 0;        // input frames to take before the next output one
    std::uint64_t invalid_input_ = 0;
};

// Puts a source that runs at 44.1, 48, 88.2 or 96 kHz at the rate of the generator. A source already at that rate passes through.
// It takes from the source only the frames it needs, so it adds no buffering beyond the delay of the filter.
class RateConvertingSource : public AudioSource {
public:
    // The source must outlive this object and keep its sample rate. The constructor allocates memory; read() does not.
    RateConvertingSource(AudioSource& source, std::uint32_t output_rate)
        : source_(source), input_rate_(source.sample_rate()), output_rate_(output_rate), direct_(input_rate_ == output_rate) {
        valid_ = output_rate != 0 && (direct_ || converter_.configure(input_rate_, output_rate));
    }

    // False when the pair of rates is not supported: then sample_rate() is 0, so a generator refuses this source.
    bool valid() const { return valid_; }

    std::uint32_t sample_rate() const override { return valid_ ? output_rate_ : 0; }

    double delay() const { return direct_ ? 0.0 : converter_.delay(); }

    // Counts only what the converter replaced; a source that passes through is left to the generator.
    std::uint64_t invalid_input() const { return converter_.invalid_input(); }

    std::size_t read(StereoFrame* frames, std::size_t count) override {
        // A source that changed its rate would be played at the wrong speed, so it is taken as silent.
        if (!valid_ || source_.sample_rate() != input_rate_) {
            return 0;
        }
        if (direct_) {
            return source_.read(frames, count);
        }
        StereoFrame block[kBlock];
        std::size_t done = 0;
        while (done < count) {
            std::size_t wanted = converter_.needed(count - done);
            wanted = wanted > kBlock ? kBlock : wanted;
            std::size_t got = wanted > 0 ? source_.read(block, wanted) : 0;
            got = got > wanted ? wanted : got;
            std::size_t used = 0;
            done += converter_.process(block, got, frames + done, count - done, used);
            if (got < wanted) {
                break;
            }
        }
        return done;
    }

private:
    static constexpr std::size_t kBlock = 64;

    AudioSource& source_;
    std::uint32_t input_rate_;
    std::uint32_t output_rate_;
    bool direct_;
    bool valid_ = false;
    RateConverter converter_;
};

}  // namespace nexuswave::dsp
