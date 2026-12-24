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
    args = parser.parse_args()
    sdk = args.sdk.resolve(strict=True)
    if subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=sdk, text=True).strip() != PIN:
        raise SystemExit("Expected Open-XY " + PIN)
    subprocess.run([sys.executable, "-B", "sdk.py", "test", "--extension", ROOT/"extension/aux_lfo",
                    "--host-cxx", args.cxx, "--no-cpu"], cwd=sdk, check=True, timeout=180)
    flags = ["-std=c++17", "-Wall", "-Wextra", "-Werror", "-O2"]
    if args.sanitize:
        flags.extend(["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-fno-sanitize-recover=all"])
        if sys.platform.startswith("linux"):
            flags.append("-no-pie")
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
