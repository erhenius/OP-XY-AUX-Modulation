#include "Picker.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace aux_lfo::v2;

static Tick input(Target t, Mode m) {
    return {t, 0, m, 0, 0, 0x60000000, 0x12345678, true, false};
}

static constexpr Output initial{57, 91, 103};
static void stock(Sources& s, Tick t, const Inputs& in = {}) {
    Output out = initial;
    assert(!s.tick(t, in, out));
    assert(out.wave == initial.wave && out.depth == initial.depth && out.slot == initial.slot);
}

static i32 run(Sources& s, Tick t, const Inputs& in = {}) {
    Output out = initial;
    assert(s.tick(t, in, out));
    assert(out.depth == initial.depth && out.slot == initial.slot);
    return out.wave;
}

static void independence(Target a, Target b) {
    Sources reference{}, tested{};
    Tick value = input(a, Mode::Rising);
    Tick random = input(b, Mode::Random);
    Tick cv = input(Target::ExternalCv, Mode::Square);
    cv.morphOwnsCv = true;
    unsigned changes = 0;
    i32 previous = 0;
    for (u32 i = 0; i < 65536; ++i) {
        const auto expected = run(reference, random);
        if (i == 512) value.mode = Mode::Stock;
        if (i == 2048) value.mode = Mode::Falling;
        if (i % 173 == 0) ++value.generation;
        value.pattern = i / 1024 % 16;
        value.enabled = i % 521 != 0;
        if (value.mode == Mode::Stock || !value.enabled) stock(tested, value);
        else run(tested, value);
        if (i % 3 == 0) run(tested, cv);
        else if (i % 7 == 0) stock(tested, input(Target::ExternalCv, Mode::Random));
        const auto actual = run(tested, random);
        assert(expected == actual);
        changes += actual != previous;
        previous = actual;
    }
    assert(changes > 1000);
}

static void lifecycle() {
    Bank bank{};
    for (u32 i = 0; i < 16; ++i) {
        assert(bank.set(Target::FxI, i, static_cast<Mode>(i % 10)));
        assert(bank.set(Target::FxII, i, Mode::Random));
        assert(!bank.set(Target::ExternalCv, i, Mode::Falling));
        assert(bank.set(Target::ExternalCv, i, Mode::Rising, true));
    }
    assert(!bank.set(Target::Tape, 0, Mode::Sine));
    assert(!bank.set(Target::FxI, 16, Mode::Sine));
    assert(!bank.set(Target::FxI, 0, static_cast<Mode>(255)));
    for (u32 i = 0; i < 16; ++i) {
        assert(bank.get(Target::FxI, i) == static_cast<Mode>(i % 10));
        assert(bank.get(Target::FxII, i) == Mode::Random);
        assert(bank.get(Target::ExternalCv, i) == Mode::Stock);
        assert(bank.get(Target::ExternalCv, i, true) == Mode::Rising);
    }
    Sources s{};
    Tick a = input(Target::FxI, Mode::Rising);
    const auto first = run(s, a);
    assert(run(s, a) != first);
    ++a.pattern;
    assert(run(s, a) == first);
    ++a.generation;
    assert(run(s, a) == first);
    stock(s, input(Target::FxI, Mode::Stock));
    assert(run(s, a) == first);
    a.pattern = 16;
    stock(s, a);
    stock(s, input(Target::ExternalCv, Mode::Rising));
    stock(s, input(Target::Brain, Mode::Sine));
    stock(s, input(Target::FxI, static_cast<Mode>(255)));
}

static void sources() {
    Sources s{};
    Inputs in{};
    static opxy::i16 sine[8192] = {321};
    Tick t = input(Target::FxI, Mode::Sine);
    stock(s, t);
    in.sine = sine;
    in.sineCount = 8191;
    stock(s, t, in);
    in.sineCount = 8192;
    assert(run(s, t, in) == 321 * 65536);
    t.mode = Mode::Gyro;
    stock(s, t);
    in.hasTilt = true;
    in.tilt = -32768;
    assert(run(s, t, in) == 32767 * 65536);
    t.mode = Mode::Mic;
    stock(s, t);
    in.mic = 1000000;
    in.hasMic = true;
    assert(run(s, t, in) == in.mic);
    t.mode = Mode::Duck;
    stock(s, t);
    in.hasAudioDuck = true;
    in.audioDuck = -0x40000000;
    Output out = initial;
    assert(s.tick(t, in, out));
    assert(out.slot == 41 && out.wave == -0x30000000 && out.depth == opxy::q31::maximum);
    t.mode = Mode::DuckNote;
    stock(s, t, in);
    in.hasNoteDuck = true;
    in.noteDuck = -0x20000000;
    t.target = Target::ExternalCv;
    stock(s, t, in);
    t.morphOwnsCv = true;
    assert(s.tick(t, in, out) && out.slot == 3 && out.wave == -0x18000000);
    in.noteDuck = 1;
    assert(s.tick(t, in, out) && out.wave == 0);
}

static void picker() {
    Bank bank{};
    Picker picker{};
    Context c{1, 0, 7, Target::FxI, true, false, false};
    for (unsigned n = 0; n < 8; ++n) {
        Context now = c;
        assert(picker.open(c));
        switch (n) {
        case 0: ++now.project; break;
        case 1: ++now.generation; break;
        case 2: ++now.pattern; break;
        case 3: now.target = Target::FxII; break;
        case 4: now.m4 = false; break;
        case 5: now.loading = true; break;
        case 6: picker.cancel(); break;
        case 7: now.project = 0; break;
        }
        assert(picker.choose(bank, now, Family::Random) == Edit::Pass);
        assert(picker.choose(bank, c, Family::Random) == Edit::Pass);
        assert(c.current(bank) == Mode::Stock && now.current(bank) == Mode::Stock);
    }

    const auto choose = [&](Family f) {
        assert(picker.open(c));
        assert(picker.choose(bank, c, f) == Edit::Changed);
    };
    choose(Family::Value);
    assert(c.current(bank) == Mode::Sine);
    for (Mode shape : {Mode::Square, Mode::Falling, Mode::Rising, Mode::Sine}) {
        assert(c.click(bank) == Edit::Changed && c.current(bank) == shape);
        assert(picker.open(c) && picker.choose(bank, c, Family::Value) == Edit::Unchanged);
        assert(c.current(bank) == shape);
    }
    choose(Family::Duck);
    assert(c.click(bank) == Edit::Changed && c.current(bank) == Mode::DuckNote);
    assert(c.click(bank) == Edit::Changed && c.current(bank) == Mode::Duck);
    choose(Family::Element);
    assert(c.current(bank) == Mode::Gyro);
    assert(c.elementTurn(bank, 1) == Edit::Changed && c.current(bank) == Mode::Mic);
    assert(c.elementTurn(bank, 2) == Edit::Unchanged);
    assert(c.elementTurn(bank, -1) == Edit::Changed && c.current(bank) == Mode::Gyro);
    choose(Family::Random);
    assert(c.click(bank) == Edit::Pass && c.elementTurn(bank, 1) == Edit::Pass);
    choose(Family::Stock);
    assert(c.current(bank) == Mode::Stock);
    c.target = Target::ExternalCv;
    assert(!picker.open(c));
    c.morphOwnsCv = true;
    assert(picker.open(c));
    c.morphOwnsCv = false;
    assert(picker.choose(bank, c, Family::Value) == Edit::Pass);
}

static void companion() {
    Bank bank{};
    opxy::u8 bytes[Bank::bytes]{};
    for (unsigned n = 0; n < Bank::bytes; ++n) bytes[n] = n % 10;
    bank.restore(bytes, sizeof bytes);
    opxy::u8 encoded[Bank::bytes]{};
    bank.save(encoded);
    for (unsigned n = 0; n < Bank::bytes; ++n) assert(bytes[n] == encoded[n]);
    assert(bank.get(Target::ExternalCv, 7, true) == Mode::Rising);
    assert(bank.get(Target::FxI, 7) == Mode::Duck);
    assert(bank.get(Target::FxII, 7) == Mode::DuckNote);
    Tick t = input(Target::FxI, Mode::Random);
    t.pattern = 7;
    const auto copy = snapshot(bank, t);
    bytes[23] = 255;
    bank.restore(bytes, sizeof bytes);
    assert(copy.mode == Mode::Duck && snapshot(bank, t).mode == Mode::Stock);
    assert(bank.get(Target::FxII, 7) == Mode::DuckNote);
    bank.restore(bytes, sizeof bytes - 1);
    bank.save(encoded);
    for (auto v : encoded) assert(!v);
    bank.restore(bytes, sizeof bytes);
    bank.restore(nullptr, sizeof bytes);
    bank.save(encoded);
    for (auto v : encoded) assert(!v);
    std::puts("PASS M4 picker, stale choices, project bank round trip and invalid input");
}

int main() {
    picker();
    companion();
    independence(Target::FxI, Target::FxII);
    independence(Target::FxII, Target::FxI);
    lifecycle();
    sources();
    std::puts("PASS 131072 independent FX ticks, Stock, patterns, CV ownership, Element and Duck inputs");
}
