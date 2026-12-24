#include <opxy/extension/Extension.hpp>
#include <opxy/experimental/aux_modulation/Service.hpp>

namespace opxy::extensions::aux_lfo {
extern constexpr Hooks hooks = Hooks();
static void captureMotion(const Motion& sample, const InputMonitor& monitor, const MotionActions& actions) {
    ::aux_lfo::v2::gui::observe(sample, monitor, actions);
}
extern constexpr MotionHooks motion_hooks = {captureMotion, nullptr};
}
