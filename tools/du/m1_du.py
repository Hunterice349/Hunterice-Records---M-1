#!/usr/bin/env python3
"""Offline M-1 four-stem separation adapter for a locally installed Demucs model.

This helper deliberately refuses to download weights. Install Demucs and place the
official htdemucs checkpoint in a local model directory before running it.
"""
from __future__ import annotations

import argparse
import json
import importlib.util
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import wave

MODEL_NAME = "htdemucs"
MODEL_CONFIG = {
    # Official Demucs v4 local checkpoint signatures from facebookresearch/demucs.
    "htdemucs": ("955717e8-8726e21a.th", ("drums", "bass", "other", "vocals")),
    "htdemucs_6s": ("5c90dfd2-34c22ccb.th",
                    ("drums", "bass", "other", "vocals", "guitar", "piano")),
}
STEMS = MODEL_CONFIG[MODEL_NAME][1]


class SeparationError(RuntimeError):
    pass


class SeparationCancelled(SeparationError):
    pass


def terminate_process_tree(process: subprocess.Popen) -> None:
    """Stop Demucs and descendants, even if the group leader exited first."""
    leader_running = process.poll() is None
    if os.name == "nt":
        # taskkill /T includes descendants. Try it even if the leader exited:
        # worker children can outlive their parent process.
        try:
            subprocess.run(
                ["taskkill", "/PID", str(process.pid), "/T", "/F"],
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                check=False, timeout=10,
            )
        except (OSError, subprocess.SubprocessError):
            if leader_running:
                try:
                    process.kill()
                except OSError:
                    pass
    else:
        # start_new_session creates a process group whose id is the leader PID.
        # Signal the group regardless of leader state so orphaned workers die too.
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            return
        except OSError:
            if leader_running:
                try:
                    process.terminate()
                except OSError:
                    pass
        # Give cooperative children a brief grace period, then kill any
        # remaining members of the process group even if its leader exited.
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline:
            try:
                os.killpg(process.pid, 0)
            except ProcessLookupError:
                break
            except OSError:
                break
            time.sleep(0.05)
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        except OSError:
            try:
                process.kill()
            except OSError:
                pass
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            pass


def validate_wav(path: Path) -> tuple[int, int, int]:
    if not path.is_file():
        raise SeparationError(f"Input audio does not exist: {path}")
    try:
        with wave.open(str(path), "rb") as wav:
            channels = wav.getnchannels()
            sample_rate = wav.getframerate()
            frames = wav.getnframes()
            sample_width = wav.getsampwidth()
    except (wave.Error, OSError) as exc:
        raise SeparationError(f"Input must be a readable PCM WAV file: {exc}") from exc
    if channels not in (1, 2):
        raise SeparationError("Input must be mono or stereo.")
    if sample_rate < 8000 or sample_rate > 192000:
        raise SeparationError("Sample rate must be between 8 kHz and 192 kHz.")
    if frames < 1:
        raise SeparationError("Input WAV contains no audio samples.")
    if sample_width not in (2, 3, 4):
        raise SeparationError("Input must use 16-, 24-, or 32-bit PCM.")
    return channels, sample_rate, frames


def validate_model_dir(model_dir: Path, model_name: str = MODEL_NAME) -> Path:
    if model_name not in MODEL_CONFIG:
        raise SeparationError(
            f"Unsupported Demucs model: {model_name}. "
            f"Choose one of: {', '.join(MODEL_CONFIG)}."
        )
    checkpoint_name, _ = MODEL_CONFIG[model_name]
    checkpoint = model_dir / checkpoint_name
    if not model_dir.is_dir() or not checkpoint.is_file():
        raise SeparationError(
            f"Offline {model_name} model was not found. Expected local checkpoint: "
            f"{checkpoint}. The helper will not download model weights."
        )
    if checkpoint.stat().st_size < 1024 * 1024:
        raise SeparationError("The htdemucs checkpoint appears incomplete or invalid.")
    return checkpoint


def validate_runtime_dependencies() -> None:
    """Fail early with actionable diagnostics when the local DU runtime is incomplete."""
    missing = []
    for module in ("torch", "torchaudio", "demucs"):
        try:
            available = importlib.util.find_spec(module) is not None
        except (ImportError, ValueError):
            available = False
        if not available:
            missing.append(module)
    if missing:
        raise SeparationError(
            "The selected Python environment is missing required package(s): "
            + ", ".join(missing)
            + ". Install them into this same Python environment; M-1 will not download packages or model weights."
        )


def validate_stem_set(stem_dir: Path, expected_duration_seconds: float | None = None,
                      stems: tuple[str, ...] = STEMS) -> dict:
    """Verify every selected model output is a readable PCM WAV with a matching timeline.

    Demucs may resample to the model's native rate, so compare duration rather
    than requiring the stem sample rate to equal the source sample rate.
    """
    reference = None
    for stem in stems:
        path = stem_dir / f"{stem}.wav"
        channels, sample_rate, frames = validate_wav(path)
        current = (channels, sample_rate, frames)
        if reference is None:
            reference = current
        elif current != reference:
            raise SeparationError(
                f"Stem format mismatch: {stem}.wav is {current}, expected {reference}."
            )
        if expected_duration_seconds is not None:
            duration = frames / sample_rate
            if abs(duration - expected_duration_seconds) > 0.1:
                raise SeparationError(
                    f"{stem}.wav duration is {duration:.3f} seconds; "
                    f"expected approximately {expected_duration_seconds:.3f} seconds."
                )
    return {"channels": reference[0], "sample_rate": reference[1], "frames": reference[2]}

def run_separation(input_wav: Path, output_dir: Path, model_dir: Path,
                   python_executable: str = sys.executable,
                   cancel_file: Path | None = None,
                   model_name: str = MODEL_NAME) -> dict:
    input_wav = input_wav.resolve()
    output_dir = output_dir.resolve()
    model_dir = model_dir.resolve()
    _, input_sample_rate, input_frames = validate_wav(input_wav)
    validate_model_dir(model_dir, model_name)
    stems = MODEL_CONFIG[model_name][1]

    executable = shutil.which(python_executable)
    if executable is None and not Path(python_executable).is_file():
        raise SeparationError(f"Python executable not found: {python_executable}")
    executable = str(Path(executable or python_executable).resolve())

    output_dir.mkdir(parents=True, exist_ok=True)
    final_dir = output_dir / input_wav.stem
    if final_dir.exists():
        raise SeparationError(
            f"Destination already exists; refusing to overwrite previous stems: {final_dir}"
        )

    # Build and verify the complete result in a private directory on the same
    # filesystem. A single directory rename publishes all stems together.
    with tempfile.TemporaryDirectory(prefix="m1-du-", dir=str(output_dir)) as staging:
        staging_dir = Path(staging)
        command = [
            executable, "-m", "demucs",
            "--repo", str(model_dir),
            "--name", model_name,
            "--device", "cpu",
            "--out", str(staging_dir),
            str(input_wav),
        ]
        env = os.environ.copy()
        env["HF_HUB_OFFLINE"] = "1"
        env["TRANSFORMERS_OFFLINE"] = "1"
        if cancel_file is not None and cancel_file.exists():
            raise SeparationCancelled("DU separation cancelled before Demucs started.")
        try:
            process = subprocess.Popen(
                command, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                text=True, env=env,
                start_new_session=(os.name != "nt"),
                creationflags=(subprocess.CREATE_NEW_PROCESS_GROUP if os.name == "nt" else 0),
            )
        except OSError as exc:
            raise SeparationError(f"Could not launch offline Demucs: {exc}") from exc

        # communicate(timeout) continues draining both pipes on every poll,
        # avoiding the pipe-capacity deadlock that a wait-only loop can cause.
        while True:
            try:
                stdout, stderr = process.communicate(timeout=0.25)
                break
            except subprocess.TimeoutExpired:
                if cancel_file is not None and cancel_file.exists():
                    terminate_process_tree(process)
                    stdout, stderr = process.communicate()
                    raise SeparationCancelled("DU separation cancelled; Demucs process tree stopped.")
        if process.returncode != 0:
            details = (stderr or stdout or "Demucs returned an error").strip()
            raise SeparationError(f"Demucs failed (exit {process.returncode}): {details[-4000:]}")

        source_stems = staging_dir / model_name / input_wav.stem
        missing = [stem for stem in stems if not (source_stems / f"{stem}.wav").is_file()]
        if missing:
            raise SeparationError("Separation finished without all expected stems: " + ", ".join(missing))
        validate_stem_set(
            source_stems,
            expected_duration_seconds=input_frames / input_sample_rate,
            stems=stems,
        )

        publish_dir = staging_dir / "publish"
        publish_dir.mkdir()
        final_paths = {
            stem: str(final_dir / f"{stem}.wav")
            for stem in stems
        }
        for stem in stems:
            shutil.copyfile(source_stems / f"{stem}.wav", publish_dir / f"{stem}.wav")

        manifest = {
            "engine": "Demucs",
            "model": model_name,
            "offline": True,
            "source_duration_seconds": input_frames / input_sample_rate,
            "available_stems": list(stems),
            "input": str(input_wav),
            "stems": final_paths,
        }
        (publish_dir / "manifest.json").write_text(
            json.dumps(manifest, indent=2), encoding="utf-8"
        )
        # os.rename fails rather than replacing an existing destination.
        try:
            os.rename(publish_dir, final_dir)
        except FileExistsError as exc:
            raise SeparationError(
                f"Destination appeared during processing; no files were replaced: {final_dir}"
            ) from exc

    return manifest

def main() -> int:
    parser = argparse.ArgumentParser(description="Offline M-1 four- or six-stem separation")
    parser.add_argument("--input", required=True, type=Path, help="PCM WAV source file")
    parser.add_argument("--output", required=True, type=Path, help="Destination directory")
    parser.add_argument("--model-dir", required=True, type=Path,
                        help="Directory containing the local htdemucs checkpoint")
    parser.add_argument("--model", choices=tuple(MODEL_CONFIG), default=MODEL_NAME,
                        help="Offline Demucs model: htdemucs (4 stems) or htdemucs_6s (adds guitar and piano)")
    parser.add_argument("--python", default=sys.executable,
                        help="Python executable with Demucs installed")
    parser.add_argument("--log-file", type=Path,
                        help="Optional file for concise failure diagnostics")
    parser.add_argument("--cancel-file", type=Path,
                        help="Optional marker file used to cancel Demucs and its child processes")
    args = parser.parse_args()
    try:
        validate_model_dir(args.model_dir, args.model)
        validate_runtime_dependencies()
        manifest = run_separation(args.input, args.output, args.model_dir, args.python,
                                  args.cancel_file, args.model)
    except SeparationCancelled as exc:
        message = f"M1-DU-CANCELLED: {exc}"
        if args.log_file is not None:
            try:
                args.log_file.write_text(message, encoding="utf-8")
            except OSError:
                pass
        return 3
    except SeparationError as exc:
        message = f"M1-DU-ERROR: {exc}"
        if args.log_file is not None:
            try:
                args.log_file.write_text(message, encoding="utf-8")
            except OSError:
                pass
        print(message, file=sys.stderr)
        return 2
    if args.log_file is not None:
        try:
            args.log_file.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
        except OSError:
            pass
    print(json.dumps(manifest, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
