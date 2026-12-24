# Building AUX Modulation

> For current development, use the [SDK 2 source and host checks](../sdk2/README.md). The packaging and device instructions below refer to earlier releases. For the 1.46 build, start from the [matching source](https://github.com/erhenius/OP-XY-AUX-Modulation/tree/85ff845bc61ed738d9233b967d3bcd6e08111fc3).

To build with the Open-XY CLI, start with the AUX Modulation source folder, Git and Python 3.11 or newer. The commands below prepare a private SDK checkout and build firmware containing this extension on its own. If your XY already runs other community machines or extensions, include them in the same build and supply your previous layout as described in the pinned SDK build guide.

From the root of AUX Modulation, run the following in one shell. Pick an unused path for the SDK checkout and build output.

```sh
aux_repo="$PWD"
git clone https://github.com/etcetc000/open-xy.git ../open-xy-aux-sdk
cd ../open-xy-aux-sdk
git checkout --detach 2c4c7f426c7e9ca7e0c123f6551c1a3f0d4053ae
git apply "$aux_repo/integration/aux-lfo-service.patch"
```

SDK 1.46 supports extension-only collections. The patch wires the selected AUX service into that build. The extension ID is `aux_lfo`. The stock OS remains an input even for measuring the extension because the build prepares Duck’s kernel from the owner’s image.

Run the host checks without a device or firmware image with `python3.12 "$aux_repo/verification/run_checks.py" --sdk "$PWD" --host-only`. The full suite below also checks the stock tables and screen bindings.

Set `stock_os` below to the path of your original OP-XY 1.2.1 image. Use the pinned SDK’s [toolchain instructions](https://github.com/etcetc000/open-xy/blob/2c4c7f426c7e9ca7e0c123f6551c1a3f0d4053ae/docs/build.md) for your host. On a supported download host, install the SDK toolchain with `python3 sdk.py toolchain fetch`.

```sh
stock_os="/absolute/path/to/stock.os.ldr"
python3 "$aux_repo/verification/run_checks.py" --sdk "$PWD" --stock "$stock_os"
python3 sdk.py build --extension "$aux_repo/extension/aux_lfo" --stock-os "$stock_os" --profiling off --out ../aux-modulation-build
```

The checks exercise the four source families, alternate trigger and waveform choices, GUI and audio parameter routing, project save and restore, and selection across both FX sends and Morph. They require a C++17 host compiler with undefined-behavior sanitizer support. Device playback and native build verification are separate from the host fixtures.

## Install with the Open-XY CLI

After a successful build, follow [Install in the pinned Open-XY guide](https://github.com/etcetc000/open-xy/blob/2c4c7f426c7e9ca7e0c123f6551c1a3f0d4053ae/docs/build.md#5-install) for the USB setup and the device-side installation. From the same SDK checkout, `python3 sdk.py device push ../aux-modulation-build/candidate` stages the candidate on the connected XY. Complete installation on the XY as described in that guide.

## Packaging

From the AUX Modulation repository root, run `python3 tools/package_release.py` to regenerate the TE Builder ZIP under `release/`. Run `python3 tools/package_release.py --check` to check its contents against the source tree and validate the patch digests. For Git imports, keep the manifest and the integration patch together at the root layout shown in this repository.
