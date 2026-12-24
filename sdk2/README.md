# AUX Modulation on SDK 2

**Status** · The control and modulation code runs against SDK 2 on the host. The [standalone release](../docs/BUILD.md) still uses SDK 1.46.

## Independent sends

[Picker.hpp](Picker.hpp) models the M4 selector. Shift + M4 opens the choice of Stock, Duck, Element, Random or Value. Re-selecting a family retains the chosen type. K1 cycles the four Value shapes, switches Duck between audio and note input, or selects gyro and mic by turning in Element. Apply the result only when the caller still owns the original project, generation, track, pattern and page. Mark the project dirty only on `Edit::Changed`.

[AuxModulation.hpp](AuxModulation.hpp) keeps three lanes. FX I and FX II run independently. The third lane is available only while Morph owns external CV. Both sends can work without Morph.

- On the control side, `Bank` reads and writes the decoded 48-byte `lfoModes` payload in CV, FX I, FX II order with 16 patterns per lane. Validate project identity before restoring. Clear stale state on a new project and increment the generation on reload. Preserve valid entries when one ID is unknown.
- Publish a coherent `snapshot` by value to the audio owner. Keep one `Sources` instance for that owner. Give each enabled target its own tick, current rate, tempo increment and original output. Pass a disabled or Stock tick on deactivation, or change the generation on reactivation.
- Value, Random and Element retain the caller’s depth and destination. Duck expects an independent, amount-scaled negative Q31 envelope and applies it once. A missing input, disabled lane or unsupported target leaves all three output fields untouched.

## Device integration

[Open-XY #669](https://github.com/etcetc000/open-xy/issues/669) tracks the missing AUX modulation service. The [extension API](https://github.com/etcetc000/open-xy/blob/87794526be0cb18f8de28b8b303408a2c9d74066/sdk/include/opxy/extension/Extension.hpp) still needs a provider for the enabled per-target AUX tick and output. The M4 screen and input binding, data handoff, project companion I/O, sensor values, sine table and per-target Duck detector also need wiring. The portable picker and payload codec do not open a device menu or write a project. No additional callbacks are registered by the standalone dispatch fixture.

### Run the checks

Use a C++17 compiler, Git and Python 3.12. Run these commands from the extension repository root with an unused sibling directory named `open-xy`.

```sh
git clone --no-checkout https://github.com/etcetc000/open-xy.git ../open-xy
git -C ../open-xy checkout --detach 87794526be0cb18f8de28b8b303408a2c9d74066
python3.12 -IB tools/check_sdk2.py ../open-xy --sanitize
```

The check uses temporary build files. It needs no stock OS, project, other extension or connected instrument. The SDK pin matches [Open-XY staging at 8779452](https://github.com/etcetc000/open-xy/blob/87794526be0cb18f8de28b8b303408a2c9d74066/docs/extensions.md). The optional sanitizer flag enables AddressSanitizer and UndefinedBehaviorSanitizer on the C++ fixtures built by the checker.

### What passes on the host

The independent-send test runs 65,536 ticks with Value on one send and Random on the other, then swaps them. It compares the Random output at every tick against an isolated reference while the other send changes pattern, switches to Stock and resumes. CV activity is interleaved. The fixture checks destination and depth on every ordinary source.

Additional tests cover picker expiry, the 48-byte round trip, missing inputs, unsupported targets, CV ownership, gyro and microphone values, and Duck attenuation. The original waveform, Element and Duck reference checks run alongside the new cases. A test double supplies the Duck kernel. Hardware timing, live sensors and project save/reload still need device tests.
