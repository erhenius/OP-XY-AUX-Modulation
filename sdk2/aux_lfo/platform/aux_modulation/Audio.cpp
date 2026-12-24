#include <opxy/experimental/aux_modulation/Service.hpp>

namespace aux_lfo::v2::audio {
namespace {
Sources sources{};
ElementMic mic{};
}

void reset() {
    sources = {};
    mic = {};
}

void observeMic(const i32* stereo, bool internal, CaptureStamp stamp) {
    mic_observe(mic, stereo, internal, stamp);
}

void readMic(Inputs& in, CaptureStamp current) {
    in.hasMic = mic.active && current.low == mic.captured.low && current.high == mic.captured.high;
    in.mic = mic_read(mic, current);
}

bool render(Project current, const Published& msg, Tick t, Inputs in, Output& out) {
    if (!current.matches(msg.owner) || t.target != msg.target || t.pattern != msg.pattern)
        return false;
    t.generation = msg.epoch;
    t.mode = msg.mode;
    in.tilt = msg.tilt;
    in.hasTilt = msg.hasTilt;
    return sources.tick(t, in, out);
}
} // namespace aux_lfo::v2::audio
