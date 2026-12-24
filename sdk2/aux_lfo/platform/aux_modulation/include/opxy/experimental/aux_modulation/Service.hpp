/// Experimental AUX control and audio contract. No borrowed pointers cross roles.
#pragma once
#include <opxy/extension/Extension.hpp>
#include "Picker.hpp"

namespace aux_lfo::v2 {
/// The host changes generation on each project load, even for the same project.
struct Project {
    u32 id, generation;
    bool matches(Project other) const {
        return id && other.id == id && other.generation == generation;
    }
};

enum class Axis : u8 { None, X, Y, Z };

/// Pass a copy through the platform's control-to-audio transport. A lane epoch
/// changes at each discontinuity, even if a Stock tick never reaches audio.
struct Published {
    Project owner;
    Target target;
    u32 pattern, epoch;
    Mode mode;
    opxy::i16 tilt;
    bool hasTilt;
};

namespace gui {
/// Begin a new project or restore a validated decoded lfoModes section.
/// An empty owner invalidates the GUI state during project replacement.
void restore(Project owner, const u8* bytes, u32 count);
[[nodiscard]] bool save(Project owner, u8 (&bytes)[Bank::bytes]);
/// M4 picker. Mark the project dirty only on Edit::Changed.
[[nodiscard]] bool open(const Context& context);
void cancel();
[[nodiscard]] Edit choose(const Context& context, Family family);
[[nodiscard]] Edit click(const Context& context);
[[nodiscard]] Edit elementTurn(const Context& context, i32 detents);
/// Raw SDK motion observer. Does not request live monitoring.
void observe(const opxy::extensions::Motion&, const opxy::extensions::InputMonitor&,
             const opxy::extensions::MotionActions&);
/// Call for each lane, including deactivation. Axis and maximum age in
/// microseconds are provided by the owner. None disables gyro substitution.
Published publish(const Context& c, bool enabled, Axis axis,
                  opxy::extensions::Time now, opxy::extensions::Time maxAge);
}

namespace audio {
/// Caller supplies contemporaneous transport and input values for one lane.
/// Tick::mode and Tick::generation come from the publication. False retains stock.
[[nodiscard]] bool render(Project current, const Published& message, Tick tick,
                          Inputs inputs, Output& output);
/// Observe a physical mic block once, independently of the number of sends.
/// Consume it only if the input block stamp is still current.
void observeMic(const i32* stereo, bool internal, CaptureStamp stamp);
void readMic(Inputs& inputs, CaptureStamp current);
/// Reset on audio owner teardown. Never call from the GUI.
void reset();
}
} // namespace aux_lfo::v2
