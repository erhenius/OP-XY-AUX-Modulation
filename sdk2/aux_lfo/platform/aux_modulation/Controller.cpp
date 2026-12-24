#include <opxy/experimental/aux_modulation/Service.hpp>

namespace aux_lfo::v2::gui {
namespace {
struct Lane {
    u32 pattern, epoch;
    Mode mode;
};
Bank bank{};
Picker picker{};
Project project{};
Lane state[lanes]{};
opxy::extensions::Motion motion{};

bool owns(const Context& c) {
    return !c.loading && project.matches({c.project, c.generation});
}
Edit edited(const Context& c, Edit edit) {
    if (edit == Edit::Changed) ++state[lane(c.target)].epoch;
    return edit;
}
}

void restore(Project owner, const u8* data, u32 count) {
    picker.cancel();
    motion = {};
    bank.restore(owner.id ? data : nullptr, count);
    project = owner;
    for (auto& s : state) {
        ++s.epoch;
        s.mode = Mode::Stock;
    }
}

bool save(Project owner, u8 (&bytes)[Bank::bytes]) {
    if (!project.matches(owner)) return false;
    bank.save(bytes);
    return true;
}

bool open(const Context& c) {
    picker.cancel();
    return owns(c) && picker.open(c);
}
void cancel() { picker.cancel(); }

Edit choose(const Context& c, Family choice) {
    if (!owns(c)) {
        cancel();
        return Edit::Pass;
    }
    return edited(c, picker.choose(bank, c, choice));
}

Edit click(const Context& c) {
    return owns(c) ? edited(c, c.click(bank)) : Edit::Pass;
}

Edit elementTurn(const Context& c, i32 detents) {
    return owns(c) ? edited(c, c.elementTurn(bank, detents)) : Edit::Pass;
}

void observe(const opxy::extensions::Motion& sample, const opxy::extensions::InputMonitor&,
             const opxy::extensions::MotionActions&) {
    motion = sample;
}

Published publish(const Context& c, bool enabled, Axis axis,
                  opxy::extensions::Time now, opxy::extensions::Time maxAge) {
    Published msg{project, c.target, c.pattern, 0, Mode::Stock, 0, false};
    const auto n = lane(c.target);
    if (n == lanes || !owns(c)) {
        msg.owner = {};
        return msg;
    }
    // Page visibility only gates edits. Playback continues on other pages.
    auto& s = state[n];
    const Mode mode = enabled ? c.current(bank) : Mode::Stock;
    if (mode != s.mode || c.pattern != s.pattern) {
        ++s.epoch;
        s.mode = mode;
        s.pattern = c.pattern;
    }
    msg.mode = mode;
    msg.epoch = s.epoch;
    if (mode == Mode::Gyro && motion.valid && now >= motion.time && now - motion.time <= maxAge) {
        switch (axis) {
        case Axis::X: msg.tilt = motion.x; break;
        case Axis::Y: msg.tilt = motion.y; break;
        case Axis::Z: msg.tilt = motion.z; break;
        default: return msg;
        }
        msg.hasTilt = true;
    }
    return msg;
}
} // namespace aux_lfo::v2::gui
