"""Check AUX modulation against the SDK 2 headers and the standalone dispatch fixture."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PIN = "87794526be0cb18f8de28b8b303408a2c9d74066"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--cxx", default="c++")
    parser.add_argument("--sanitize", action="store_true")
    parser.add_argument("--with-bar", type=Path, help="Optional SDK 2 bar_controls folder for composition checks")
    args = parser.parse_args()
    sdk = args.sdk.resolve(strict=True)
    if subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=sdk, text=True).strip() != PIN:
        raise SystemExit("Expected Open-XY " + PIN)
    subprocess.run([sys.executable, "-B", "sdk.py", "test", "--extension", ROOT/"extension/aux_lfo",
                    "--host-cxx", args.cxx, "--no-cpu"], cwd=sdk, check=True, timeout=180)
    local = ROOT/"sdk2/aux_lfo"
    for src, name in (("value-random/aux_value_random.hpp", "ValueRandom.hpp"),
                      ("element/element.hpp", "Element.hpp")):
        path = local/"platform/aux_modulation/include/opxy/experimental/aux_modulation"/name
        expected = (ROOT/"verification"/src).read_text().replace("<opxy/q31.hpp>", "<opxy/math/Q31.hpp>")
        if path.read_text().strip() != expected.strip():
            raise SystemExit(f"SDK 2 reference drift in {name}")
    check = [sys.executable, "-B", "sdk.py", "test", "--extension", local,
             "--allow-local-platform-extensions", "--host-cxx", args.cxx, "--no-cpu"]
    subprocess.run(check, cwd=sdk, check=True, timeout=180)
    if args.with_bar:
        subprocess.run([*check, "--extension", args.with_bar.resolve(strict=True)],
                       cwd=sdk, check=True, timeout=180)
    flags = ["-std=c++17", "-Wall", "-Wextra", "-Werror", "-O2"]
    if args.sanitize:
        flags.extend(["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-fno-sanitize-recover=all"])
        if sys.platform.startswith("linux"):
            flags.append("-no-pie")
    sys.path.insert(0, str(sdk))
    from tooling import local_platform
    from tooling.extensions import extension_at, generate_collection, generate_extension, check_collection
    def exercise(roots):
        entries = [{"extension": str(p)} for p in roots]
        with tempfile.TemporaryDirectory(prefix="aux-links-") as work, local_platform.session(entries, True) as stage:
            build = Path(work)
            subjects = [extension_at(p) for p in roots]
            check_collection(subjects)
            collection = generate_collection(build, subjects, input_features=True)
            generated = [generate_extension(build, subject) for subject in subjects]
            includes = [sdk/"sdk/include", sdk/"sdk/platform/common/extension"]
            includes.extend(header for p in roots for header in local_platform.headers(p))
            units = [source for source, _ in stage.units.values()]
            binary = build/"composition"
            subprocess.run([args.cxx, *flags, "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics",
                            *("-I"+str(p) for p in includes), "-DOWNERS="+str(len(roots)),
                            ROOT/"sdk2/tests/composition.cpp", *generated, *units, collection,
                            "-o", binary], check=True, timeout=120)
            subprocess.run([binary], check=True, timeout=40)
            stage.verify()
            print("PASS generated collection", " + ".join(e.id for e in subjects), flush=True)
    exercise([local])
    if args.with_bar:
        bar = args.with_bar.resolve(strict=True)
        exercise([bar, local])
        exercise([local, bar])
    cases = (
        ("sdk2", ["tests/independence.cpp"]),
        ("verification/value-random", ["test_value_random.cpp"]),
        ("verification/element", ["element_stock.cpp", "tests/test_element.cpp"]),
        ("verification/duck", ["test_duck.cpp"]),
    )
    with tempfile.TemporaryDirectory(prefix="aux-sdk2-") as work:
        for folder, sources in cases:
            source = ROOT/folder
            exe = Path(work)/source.name
            subprocess.run([args.cxx, *flags, "-I"+str(source/"tests/mock"),
                            "-I"+str(source), "-I"+str(sdk/"sdk/include"),
                            *(source/f for f in sources), "-o", exe], check=True, timeout=120)
            subprocess.run([exe], cwd=work, check=True, timeout=30)
            print("PASS", folder, flush=True)


if __name__ == "__main__":
    main()
