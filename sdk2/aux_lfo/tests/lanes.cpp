#include "extension.cpp"
#include "platform/aux_modulation/Controller.cpp"
#include "platform/aux_modulation/Audio.cpp"
#include <cassert>

using namespace aux_lfo::v2;

static Tick tick(const Context& c) {
    return {c.target, c.pattern, Mode::Stock, 0, 0, 1073741824, 17, true, c.morphOwnsCv};
}

int main() {
    const Project project{1, 2};
    Context a{1, 2, 4, Target::FxI, true, false, false};
    Context b = a;
    b.target = Target::FxII;
    assert(!gui::open(a));
    gui::restore(project, nullptr, 0);
    assert(gui::open(a) && gui::choose(a, Family::Element) == Edit::Changed);
    assert(gui::open(b) && gui::choose(b, Family::Random) == Edit::Changed);
    assert(gui::open(a) && gui::choose(b, Family::Value) == Edit::Pass);
    const auto observer = opxy::extensions::aux_lfo::motion_hooks.motion;
    assert(observer && !opxy::extensions::aux_lfo::hooks.queued_control);
    observer({4, -2, 3, 100, true}, {}, {});
    a.m4 = false;
    const auto msg = gui::publish(a, true, Axis::Y, 101, 10);
    assert(msg.hasTilt && msg.tilt == -2);
    assert(!gui::publish(a, true, Axis::None, 101, 10).hasTilt);
    assert(!gui::publish(a, true, Axis::Y, 111, 10).hasTilt);
    assert(!gui::publish(a, true, Axis::Y, 99, 10).hasTilt);
    Output out{42, 43, 44};
    assert(!audio::render(project, msg, tick(b), {}, out));
    assert(!audio::render({1, 3}, msg, tick(a), {}, out));
    assert(out.wave == 42 && out.depth == 43 && out.slot == 44);
    assert(audio::render(project, msg, tick(a), {}, out));
    assert(out.wave == 131072 && out.depth == 43 && out.slot == 44);
    assert(!gui::open(a) && gui::elementTurn(a, 1) == Edit::Pass);
    a.m4 = true;
    assert(gui::elementTurn(a, 1) == Edit::Changed);
    auto micMsg = gui::publish(a, true, Axis::None, 0, 0);
    Inputs in{};
    i32 pairs[128]{};
    for (auto& v : pairs) v = 1073741824;
    audio::observeMic(pairs, true, {9, 0});
    audio::readMic(in, {9, 0});
    assert(audio::render(project, micMsg, tick(a), in, out) && out.wave > 0);
    audio::readMic(in, {10, 0});
    assert(!audio::render(project, micMsg, tick(a), in, out));
    audio::observeMic(pairs, false, {11, 0});
    audio::readMic(in, {11, 0});
    assert(!in.hasMic);
    u8 bytes[Bank::bytes]{};
    assert(!gui::save({1, 3}, bytes));
    assert(gui::save(project, bytes));
    assert(bytes[20] == u8(Mode::Mic) && bytes[36] == u8(Mode::Random));
    assert(gui::open(a));
    gui::restore({1, 3}, bytes, Bank::bytes);
    assert(gui::choose(a, Family::Stock) == Edit::Pass);
    b.generation = 3;
    assert(gui::publish(b, true, Axis::None, 0, 0).mode == Mode::Random);
    assert(gui::publish(b, false, Axis::None, 0, 0).mode == Mode::Stock);
    audio::reset();
}
