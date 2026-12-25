#!/usr/bin/env python3
"""Render the headless bdmcs48se host, then analyze its WAV capture."""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from analyze_capture import analyze_capture

REPO_ROOT = Path(__file__).resolve().parents[2]
EVIDENCE_ROOT = REPO_ROOT / "docs" / "evidence" / "BDMCS48SE-DAW-01"
DEFAULT_BUILD_DIR = REPO_ROOT / "build"


def executable_candidates(build_dir: Path) -> list[Path]:
    return [
        build_dir / "Release" / "bdmcs48se.exe",
        build_dir / "bdmcs48se.exe",
        build_dir / "Release" / "bdmcs48se",
        build_dir / "bdmcs48se",
    ]


def find_executable(build_dir: Path) -> Path | None:
    for candidate in executable_candidates(build_dir):
        if candidate.is_file():
            return candidate
    return None


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, help="Existing bdmcs48se executable")
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD_DIR, help="Existing CMake build directory")
    parser.add_argument("--build-if-needed", action="store_true", help="Build bdmcs48se in Release before rendering")
    parser.add_argument("--package", type=Path, help="Firmware package to render; a demo package is generated if omitted")
    parser.add_argument("--output-wav", type=Path, default=EVIDENCE_ROOT / "headless" / "headless-demo.wav")
    parser.add_argument("--output-json", type=Path, default=EVIDENCE_ROOT / "headless" / "headless-demo.json")
    parser.add_argument("--context", type=Path, help="Optional context JSON; omit it for accurate headless-render metadata")
    parser.add_argument("--sample-rate", type=int, default=48_000)
    parser.add_argument("--duration", type=int, default=6, help="Seconds to render (whole seconds)")
    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    if args.sample_rate < 8_000 or args.duration <= 0:
        parser.error("sample rate or duration is outside its valid range")

    if args.build_if_needed:
        command = [
            "cmake", "--build", str(args.build_dir), "--config", "Release",
            "--target", "bdmcs48se",
        ]
        built = subprocess.run(command, cwd=REPO_ROOT, check=False)
        if built.returncode:
            print(f"[ERROR] bdmcs48se build failed ({built.returncode})", file=sys.stderr)
            return built.returncode

    executable = args.executable or find_executable(args.build_dir)
    if executable is None or not executable.is_file():
        print(f"[ERROR] bdmcs48se not found in {args.build_dir}", file=sys.stderr)
        print("Pass --executable <path> or build it with --build-if-needed --build-dir <cmake-dir>.",
              file=sys.stderr)
        return 1

    package = args.package
    if package is None:
        package = Path(tempfile.mkdtemp(prefix="bdmcs48se-demo-")) / "demo"
        demo = subprocess.run([str(executable), "demo", str(package)], cwd=REPO_ROOT, check=False)
        if demo.returncode:
            print(f"[ERROR] demo package generation failed ({demo.returncode})", file=sys.stderr)
            return demo.returncode
    elif not package.is_dir():
        print(f"[ERROR] firmware package not found: {package}", file=sys.stderr)
        return 1

    args.output_wav.parent.mkdir(parents=True, exist_ok=True)
    args.output_json.parent.mkdir(parents=True, exist_ok=True)
    render = subprocess.run(
        [
            str(executable), "render", str(package),
            "--salida", str(args.output_wav),
            "--segundos", str(args.duration),
            "--sample-rate", str(args.sample_rate),
        ],
        cwd=REPO_ROOT,
        check=False,
    )
    if render.returncode:
        print(f"[ERROR] headless capture render failed ({render.returncode}); WAV analysis was not started.",
              file=sys.stderr)
        return render.returncode

    try:
        context = json.loads(args.context.read_text(encoding="utf-8")) if args.context else {
            "host": {
                "daw": "bdmcs48se headless render (no DAW)",
                "pluginFormat": "CLI headless (core puro)",
            }
        }
        report = analyze_capture(args.output_wav, context)
        args.output_json.write_text(
            json.dumps(report, indent=2, sort_keys=True, ensure_ascii=False) + "\n",
            encoding="utf-8",
        )
    except (OSError, RuntimeError, ValueError) as error:
        print(f"[ERROR] {error}", file=sys.stderr)
        return 1

    print(f"[OK] WAV capturado: {args.output_wav}")
    print(f"[OK] informe escrito: {args.output_json}")
    print(f"[AUDIO] {report['audio']['sampleRate']} Hz, {report['audio']['channels']} ch, "
          f"{report['audio']['durationSeconds']:.3f} s, "
          f"peak {report['audio']['peakDbfs'] if report['audio']['peakDbfs'] is not None else '-inf'} dBFS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
