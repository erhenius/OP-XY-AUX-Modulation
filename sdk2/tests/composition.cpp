// Exercise the SDK-generated registry with the GUI and audio services
// compiled separately. Run with AUX alone, then in both extension orders.
#include <ExtensionRuntime.hpp>
#include <opxy/experimental/aux_modulation/Service.hpp>
#include <cassert>
#include <cstring>

using namespace aux_lfo::v2;

static void drive(Target a, Target b) {
    const Project owner{17, 7};
    Context x{owner.id, owner.generation, 1, a, true, false, false};
    Context y = x;
    y.target = b;
    gui::restore(owner, nullptr, 0);
    audio::reset();
    assert(gui::open(x) && gui::choose(x, Family::Value) == Edit::Changed);
    assert(gui::click(x) == Edit::Changed);
    assert(gui::open(y) && gui::choose(y, Family::Random) == Edit::Changed);
    y.m4 = false;
    Tick first{a, 1, Mode::Stock, 0, 0, 0, 0x12345678, true, false};
    Tick second = first;
    second.target = b;
    Sources isolated{};
    for (u32 i = 0; i < 65536; ++i) {
        if (i == 512) assert(gui::open(x) && gui::choose(x, Family::Stock) == Edit::Changed);
        if (i == 2048) assert(gui::open(x) && gui::choose(x, Family::Value) == Edit::Changed);
        if (i == 2048) assert(gui::click(x) == Edit::Changed);
        if (i == 4096) x.pattern = 2;
        if (i == 8192) x.pattern = 1;
        first.enabled = i % 23 != 0;
        first.pattern = x.pattern;
        auto fx = gui::publish(x, first.enabled, Axis::None, 0, 0);
        auto fy = gui::publish(y, true, Axis::None, 0, 0);
        Output left{10, 11, 12}, result{20, 21, 22}, expected = result;
        const bool active = first.enabled && (i < 512 || i >= 2048) && x.pattern == 1;
        assert(audio::render(owner, fx, first, {}, left) == active);
        assert(left.depth == 11 && left.slot == 12 && (active || left.wave == 10));
        second.mode = Mode::Random;
        assert(isolated.tick(second, {}, expected));
        assert(audio::render(owner, fy, second, {}, result));
        assert(result.wave == expected.wave && result.depth == expected.depth && result.slot == expected.slot);
    }
}

int main() {
    u32 count = 0, motionCount = 0, barCount = 0;
    const auto* entries = opxy::platform::extension_collection(count);
    assert(count == OWNERS);
    for (u32 n = 0; n < count; ++n) {
        const auto& e = entries[n];
        assert(e.hooks && !e.actions && !e.claims);
        if (std::strcmp(e.id, "aux_lfo") == 0) {
            assert(e.motion_hooks && e.motion_hooks->motion && !e.hooks->queued_control);
            e.motion_hooks->motion({1, 2, 3, 10, true}, {}, {});
            ++motionCount;
        } else {
            assert(std::strcmp(e.id, "bar_controls") == 0);
            assert(!e.motion_hooks && e.hooks->queued_control);
            e.hooks->queued_control({}, {25, false, true}, {});
            ++barCount;
        }
    }
    assert(motionCount == 1 && barCount == OWNERS - 1);
    drive(Target::FxI, Target::FxII);
    drive(Target::FxII, Target::FxI);
}
