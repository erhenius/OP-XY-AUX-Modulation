/// SDK 2 control-rate processing. The caller owns input, storage and delivery.
#pragma once
#include <opxy/hardware/Track.hpp>
#include <opxy/math/Q31.hpp>
#include "ValueRandom.hpp"
#include "Element.hpp"

namespace aux_lfo::v2 {
using opxy::i32;
using opxy::u32;
using opxy::u8;
using Target = opxy::hardware::AuxId;

/// IDs match the original AUX source bank. Never renumber existing entries.
enum class Mode : u8 {
    Stock = 0, Gyro = 1, Mic = 2, Duck = 3, Sine = 4, Square = 5,
    Falling = 6, Rising = 7, Random = 8, DuckNote = 9
};

constexpr unsigned patterns = 16;
constexpr unsigned lanes = 3;

/// The CV slot belongs to Morph only while that controller owns it.
constexpr unsigned lane(Target t) {
    switch (t) {
    case Target::ExternalCv: return 0;
    case Target::FxI: return 1;
    case Target::FxII: return 2;
    default: return lanes;
    }
}

constexpr bool valid(Mode mode) { return static_cast<u8>(mode) <= static_cast<u8>(Mode::DuckNote); }

/// Value-initialize with Bank{}. One project, in CV / FX I / FX II order. Access only on the control side.
struct Bank {
    Mode saved[lanes][patterns];
    static constexpr unsigned bytes = lanes * patterns;

    /// Decoded lfoModes payload. Only call after checking the project identity.
    /// A missing or truncated bank clears the previous project's choices.
    void restore(const u8* data, u32 count) {
        const bool present = data && count == bytes;
        for (unsigned n = 0; n < lanes; ++n) {
            for (unsigned p = 0; p < patterns; ++p) {
                const auto mode = present ? static_cast<Mode>(data[n * patterns + p]) : Mode::Stock;
                saved[n][p] = valid(mode) ? mode : Mode::Stock;
            }
        }
    }

    void save(u8 (&data)[bytes]) const {
        for (unsigned n = 0; n < lanes; ++n)
            for (unsigned p = 0; p < patterns; ++p)
                data[n * patterns + p] = static_cast<u8>(saved[n][p]);
    }

    bool set(Target t, u32 pattern, Mode mode, bool morphOwnsCv = false) {
        const auto n = lane(t);
        if (n == lanes || pattern >= patterns || !valid(mode) || (!n && !morphOwnsCv))
            return false;
        saved[n][pattern] = mode;
        return true;
    }

    Mode get(Target t, u32 pattern, bool morphOwnsCv = false) const {
        const auto n = lane(t);
        if (n == lanes || pattern >= patterns || (!n && !morphOwnsCv)) return Mode::Stock;
        const Mode mode = saved[n][pattern];
        return valid(mode) ? mode : Mode::Stock;
    }
};
static_assert(sizeof(Bank) == 48);

/// Snapshot for one enabled modulation tick. Pass a copy from the control side.
/// generation changes on project replacement or discontinuous reactivation.
/// rate and base are Q31, tempoStep is the stock phase increment per tick.
struct Tick {
    Target target;
    u32 pattern;
    Mode mode;
    u32 generation;
    i32 rate, base;
    u32 tempoStep;
    bool enabled, morphOwnsCv;
};

/// The optional detector supplies negative Q31 attenuation with amount already
/// applied. The caller keeps each detector independent and supplies the selected
/// audio or note source. Sine requires a complete 8192-sample signed table.
struct Inputs {
    const opxy::i16* sine = nullptr;
    u32 sineCount = 0;
    opxy::i16 tilt = 0;
    i32 mic = 0;
    i32 audioDuck = 0, noteDuck = 0;
    bool hasTilt = false, hasMic = false, hasAudioDuck = false, hasNoteDuck = false;
};

/// Values are signed Q31. Normal sources retain the caller's slot and depth.
struct Output {
    i32 wave, depth;
    u32 slot;
};

/// Control side. Publish the result by value at a control/audio boundary.
inline Tick snapshot(const Bank& bank, Tick t) {
    t.mode = bank.get(t.target, t.pattern, t.morphOwnsCv);
    return t;
}

/// Value-initialize with Sources{} once per audio owner. No allocation, I/O, locks or UI calls.
class Sources {
    struct Voice {
        ValueRandomState oscillator;
        u32 generation, pattern;
        Mode mode;
    };
    Voice voices[lanes];

public:
    /// False leaves the entire stock result untouched, including destination.
    bool tick(const Tick& t, const Inputs& in, Output& out) {
        const unsigned n = lane(t.target);
        if (n == lanes) return false;
        Voice& v = voices[n];
        if (!t.enabled || t.pattern >= patterns || !valid(t.mode) ||
            t.mode == Mode::Stock || (!n && !t.morphOwnsCv)) {
            v.mode = Mode::Stock;
            return false;
        }
        if (v.mode != t.mode || v.pattern != t.pattern || v.generation != t.generation) {
            v.mode = t.mode;
            v.pattern = t.pattern;
            v.generation = t.generation;
            reset_value_random(v.oscillator, 0x9e3779b9u * (n + 1u));
        }
        switch (t.mode) {
        case Mode::Sine:
        case Mode::Square:
        case Mode::Falling:
        case Mode::Rising: {
            if (t.mode == Mode::Sine && (!in.sine || in.sineCount < 8192)) return false;
            const auto shape = static_cast<u32>(t.mode) - static_cast<u32>(Mode::Sine);
            out.wave = value_wave(v.oscillator, value_random_increment(t.rate, t.tempoStep),
                                  shape, in.sine);
            return true;
        }
        case Mode::Random:
            out.wave = random_wave(v.oscillator, value_random_increment(t.rate, t.tempoStep));
            return true;
        case Mode::Gyro:
            if (!in.hasTilt) return false;
            out.wave = gyro_q31(in.tilt);
            return true;
        case Mode::Mic:
            if (!in.hasMic) return false;
            out.wave = in.mic;
            return true;
        case Mode::Duck:
        case Mode::DuckNote: {
            const bool note = t.mode == Mode::DuckNote;
            if (!(note ? in.hasNoteDuck : in.hasAudioDuck)) return false;
            const i32 attenuation = note ? in.noteDuck : in.audioDuck;
            out.wave = t.base > 0 && attenuation < 0 ? opxy::q31::multiply(t.base, attenuation) : 0;
            out.depth = opxy::q31::maximum;
            out.slot = n == 0 ? 3u : 41u;
            return true;
        }
        default: return false;
        }
    }
};
// The loader clears BSS and never runs constructors.
static_assert(__is_trivial(Bank) && __is_trivial(Sources), "AUX state must support zero initialization");
} // namespace aux_lfo::v2
