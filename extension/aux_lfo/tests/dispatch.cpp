// The native service handles the AUX controller. Registering a second callback
// here would also deliver the event through the generic extension dispatcher.
#include "extension.cpp"
#include <cassert>

int main() {
    const auto& hooks = opxy::extensions::aux_lfo::hooks;
    assert(!hooks.context && !hooks.recordable_note_on && !hooks.selected_note_off);
    assert(!hooks.recording_tick && !hooks.input_activity && !hooks.queued_control);
    assert(!hooks.usb_host_ready);
}
