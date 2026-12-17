import tempfile
import unittest
import subprocess
import wave
from pathlib import Path
from unittest.mock import patch
from types import SimpleNamespace

from m1_du import (SeparationCancelled, SeparationError, run_separation,
                   validate_model_dir, validate_runtime_dependencies,
                   validate_stem_set, validate_wav)


class DUValidationTests(unittest.TestCase):
    def make_wav(self, path, frames=128, sample_rate=44100):
        with wave.open(str(path), "wb") as wav:
            wav.setnchannels(2)
            wav.setsampwidth(2)
            wav.setframerate(sample_rate)
            wav.writeframes(bytes(4 * frames))

    def test_rejects_missing_input(self):
        with self.assertRaises(SeparationError):
            validate_wav(Path("definitely-not-an-audio-file.wav"))

    def test_accepts_pcm_stereo_wav(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "source.wav"
            self.make_wav(path)
            self.assertEqual(validate_wav(path), (2, 44100, 128))

    def test_reports_missing_runtime_packages(self):
        with patch("m1_du.importlib.util.find_spec", side_effect=lambda name: None if name == "demucs" else object()):
            with self.assertRaisesRegex(SeparationError, "missing required package.*demucs"):
                validate_runtime_dependencies()

    def test_accepts_complete_runtime_packages(self):
        with patch("m1_du.importlib.util.find_spec", return_value=object()):
            validate_runtime_dependencies()

    def test_rejects_missing_offline_checkpoint(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaises(SeparationError):
                validate_model_dir(Path(temp))

    def test_publishes_all_stems_as_one_result_folder(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "song.wav"
            output = root / "results"
            model = root / "models"
            model.mkdir()
            (model / "955717e8-8726e21a.th").write_bytes(b"x" * (1024 * 1024))
            self.make_wav(source)

            class FakeDemucsProcess:
                pid = 12345
                returncode = 0

                def communicate(self, timeout=None):
                    args = command_holder[0]
                    staging = Path(args[args.index("--out") + 1])
                    stem_dir = staging / "htdemucs" / "song"
                    stem_dir.mkdir(parents=True)
                    for name in ("drums", "bass", "other", "vocals"):
                        self_outer.make_wav(stem_dir / f"{name}.wav")
                    return "", ""

                def poll(self):
                    return self.returncode

            self_outer = self

            def fake_popen(args, **kwargs):
                command_holder[0] = args
                return FakeDemucsProcess()

            command_holder = [None]
            with patch("m1_du.subprocess.Popen", side_effect=fake_popen):
                manifest = run_separation(source, output, model)

            result_dir = output / "song"
            self.assertEqual(set(manifest["stems"]), {"drums", "bass", "other", "vocals"})
            for name in ("drums", "bass", "other", "vocals"):
                self.assertTrue((result_dir / f"{name}.wav").is_file())
            self.assertTrue((result_dir / "manifest.json").is_file())
            self.assertTrue(source.is_file())


    def test_cancel_marker_prevents_demucs_launch(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "song.wav"
            output = root / "results"
            model = root / "models"
            model.mkdir()
            (model / "955717e8-8726e21a.th").write_bytes(b"x" * (1024 * 1024))
            self.make_wav(source)
            cancel = root / "cancel.request"
            cancel.write_text("cancel", encoding="utf-8")

            with patch("m1_du.subprocess.Popen") as demucs:
                with self.assertRaises(SeparationCancelled):
                    run_separation(source, output, model, cancel_file=cancel)
                demucs.assert_not_called()

    def test_cancel_marker_stops_running_demucs_before_result_publish(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "song.wav"
            output = root / "results"
            model = root / "models"
            model.mkdir()
            (model / "955717e8-8726e21a.th").write_bytes(b"x" * (1024 * 1024))
            self.make_wav(source)
            cancel = root / "cancel.request"

            class RunningDemucsProcess:
                pid = 12345
                returncode = None

                def __init__(self):
                    self.communicate_calls = 0

                def communicate(self, timeout=None):
                    self.communicate_calls += 1
                    if self.communicate_calls == 1:
                        cancel.write_text("cancel", encoding="utf-8")
                        raise subprocess.TimeoutExpired("demucs", timeout)
                    self.returncode = -9
                    return "", ""

                def poll(self):
                    return self.returncode

            process = RunningDemucsProcess()
            with patch("m1_du.subprocess.Popen", return_value=process):
                with patch("m1_du.terminate_process_tree") as terminate:
                    with self.assertRaisesRegex(SeparationCancelled, "process tree stopped"):
                        run_separation(source, output, model, cancel_file=cancel)

            terminate.assert_called_once_with(process)
            self.assertFalse((output / "song").exists())
            self.assertEqual(process.communicate_calls, 2)

    def test_rejects_stems_with_different_lengths(self):
        with tempfile.TemporaryDirectory() as temp:
            stem_dir = Path(temp)
            for name in ("drums", "bass", "other"):
                self.make_wav(stem_dir / f"{name}.wav", frames=128)
            self.make_wav(stem_dir / "vocals.wav", frames=127)
            with self.assertRaisesRegex(SeparationError, "format mismatch"):
                validate_stem_set(stem_dir)

    def test_rejects_stems_that_do_not_match_source_duration(self):
        with tempfile.TemporaryDirectory() as temp:
            stem_dir = Path(temp)
            for name in ("drums", "bass", "other", "vocals"):
                self.make_wav(stem_dir / f"{name}.wav", frames=128)
            with self.assertRaisesRegex(SeparationError, "duration"):
                validate_stem_set(stem_dir, expected_duration_seconds=1.0)

    def test_existing_results_are_never_overwritten(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "song.wav"
            output = root / "results"
            model = root / "models"
            model.mkdir()
            (model / "955717e8-8726e21a.th").write_bytes(b"x" * (1024 * 1024))
            self.make_wav(source)
            previous = output / "song"
            previous.mkdir(parents=True)
            sentinel = previous / "keep.txt"
            sentinel.write_text("preserve", encoding="utf-8")

            with patch("m1_du.subprocess.run") as demucs:
                with self.assertRaises(SeparationError):
                    run_separation(source, output, model)
                demucs.assert_not_called()
            self.assertEqual(sentinel.read_text(encoding="utf-8"), "preserve")


    def test_publishes_six_stems_for_offline_htdemucs_6s(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "song.wav"
            output = root / "results"
            model = root / "models"
            model.mkdir()
            (model / "5c90dfd2-34c22ccb.th").write_bytes(b"x" * (1024 * 1024))
            self.make_wav(source)

            class FakeSixStemProcess:
                pid = 12346
                returncode = 0

                def communicate(self, timeout=None):
                    args = command_holder[0]
                    self.assert_model = args[args.index("--name") + 1]
                    staging = Path(args[args.index("--out") + 1])
                    stem_dir = staging / "htdemucs_6s" / "song"
                    stem_dir.mkdir(parents=True)
                    for name in ("drums", "bass", "other", "vocals", "guitar", "piano"):
                        self_outer.make_wav(stem_dir / f"{name}.wav")
                    return "", ""

                def poll(self):
                    return self.returncode

            self_outer = self
            command_holder = [None]

            def fake_popen(args, **kwargs):
                command_holder[0] = args
                return FakeSixStemProcess()

            with patch("m1_du.subprocess.Popen", side_effect=fake_popen):
                manifest = run_separation(
                    source, output, model, model_name="htdemucs_6s"
                )

            result_dir = output / "song"
            expected = {"drums", "bass", "other", "vocals", "guitar", "piano"}
            self.assertEqual(set(manifest["stems"]), expected)
            self.assertEqual(set(manifest["available_stems"]), expected)
            self.assertEqual(manifest["model"], "htdemucs_6s")
            self.assertAlmostEqual(manifest["source_duration_seconds"], 128 / 44100)
            for name in expected:
                self.assertTrue((result_dir / f"{name}.wav").is_file())
            self.assertTrue(source.is_file())

    def test_six_stem_model_requires_its_own_local_checkpoint(self):
        with tempfile.TemporaryDirectory() as temp:
            model = Path(temp)
            (model / "955717e8-8726e21a.th").write_bytes(b"x" * (1024 * 1024))
            with self.assertRaisesRegex(SeparationError, "5c90dfd2-34c22ccb.th"):
                validate_model_dir(model, "htdemucs_6s")


if __name__ == "__main__":
    unittest.main()
