/// Control-side M4 picker. No GUI or project I/O.
#pragma once
#include "AuxModulation.hpp"

namespace aux_lfo::v2 {
enum class Family : u8 { Stock, Duck, Element, Random, Value };
enum class Edit : u8 { Pass, Unchanged, Changed };

constexpr Family family(Mode source) {
    switch (source) {
    case Mode::Duck:
    case Mode::DuckNote: return Family::Duck;
    case Mode::Gyro:
    case Mode::Mic: return Family::Element;
    case Mode::Random: return Family::Random;
    case Mode::Sine:
    case Mode::Square:
    case Mode::Falling:
    case Mode::Rising: return Family::Value;
    default: return Family::Stock;
    }
}

/// A nonzero project ID and a new generation on reload prevent a stale commit.
/// The pattern is zero-based. The caller reports whether the M4 page owns input.
struct Context {
    u32 project, generation, pattern;
    Target target;
    bool m4, loading, morphOwnsCv;

    bool ready() const {
        const auto n = lane(target);
        return project && m4 && !loading && pattern < patterns && n < lanes && (n || morphOwnsCv);
    }

    Mode current(const Bank& bank) const {
        return bank.get(target, pattern, morphOwnsCv);
    }

    Edit change(Bank& bank, Mode next) const {
        if (!ready() || !valid(next)) return Edit::Pass;
        if (next == current(bank)) return Edit::Unchanged;
        return bank.set(target, pattern, next, morphOwnsCv) ? Edit::Changed : Edit::Pass;
    }

    Edit click(Bank& bank) const {
        switch (current(bank)) {
        case Mode::Duck: return change(bank, Mode::DuckNote);
        case Mode::DuckNote: return change(bank, Mode::Duck);
        case Mode::Sine: return change(bank, Mode::Square);
        case Mode::Square: return change(bank, Mode::Falling);
        case Mode::Falling: return change(bank, Mode::Rising);
        case Mode::Rising: return change(bank, Mode::Sine);
        default: return Edit::Pass;
        }
    }

    Edit elementTurn(Bank& bank, i32 detents) const {
        if (!ready() || family(current(bank)) != Family::Element) return Edit::Pass;
        if (!detents) return Edit::Unchanged;
        return change(bank, detents > 0 ? Mode::Mic : Mode::Gyro);
    }
};

/// Value-initialize with Picker{} so there is no selection on startup.
class Picker {
    Context opened;

public:
    bool open(const Context& c) {
        opened = c.ready() ? c : Context{};
        return opened.project != 0;
    }
    void cancel() { opened = {}; }

    /// The caller marks the project dirty only on Changed. A stale selection
    /// expires here, even if the original track becomes current again.
    Edit choose(Bank& bank, const Context& now, Family choice) {
        const auto was = opened;
        cancel();
        if (!was.project || !now.ready() || now.project != was.project ||
            now.generation != was.generation || now.pattern != was.pattern ||
            now.target != was.target) return Edit::Pass;
        if (choice == family(now.current(bank))) return Edit::Unchanged;
        switch (choice) {
        case Family::Stock: return now.change(bank, Mode::Stock);
        case Family::Duck: return now.change(bank, Mode::Duck);
        case Family::Element: return now.change(bank, Mode::Gyro);
        case Family::Random: return now.change(bank, Mode::Random);
        case Family::Value: return now.change(bank, Mode::Sine);
        default: return Edit::Pass;
        }
    }
};
static_assert(__is_trivial(Picker), "AUX picker must support zero initialization");
} // namespace aux_lfo::v2
