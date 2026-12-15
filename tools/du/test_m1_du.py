import tempfile
import unittest
import wave
from pathlib import Path
from unittest.mock import patch
from types import SimpleNamespace

from m1_du import SeparationError, run_separation, validate_model_dir, validate_stem_set, validate_wav


class DUValidationTests(unittest.TestCase):
    def make_wav(self, path, frames=128, sample_rate=44100):
        with wave.open(str(path), "wb") as wav:
            wav.setnchannels(2)
            wav.setsampwidth(2)
            wav.setframerate(44100)
            wav.writeframes(b"\x00\x00\x00\x00" * 128)

    def test_rejects_missing_input(self):
        with self.assertRaises(SeparationError):
            validate_wav(Path("definitely-not-an-audio-file.wav"))

    def test_accepts_pcm_stereo_wav(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "source.wav"
            self.make_wav(path)
            self.assertEqual(validate_wav(path), (2, 44100, 128))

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

            def fake_demucs(command, **kwargs):
                staging = Path(command[command.index("--out") + 1])
                stem_dir = staging / "htdemucs" / "song"
                stem_dir.mkdir(parents=True)
                for name in ("drums", "bass", "other", "vocals"):
                    self.make_wav(stem_dir / f"{name}.wav")
                return SimpleNamespace(returncode=0, stdout="", stderr="")

            with patch("m1_du.subprocess.run", side_effect=fake_demucs):
                manifest = run_separation(source, output, model)

            result_dir = output / "song"
            self.assertEqual(set(manifest["stems"]), {"drums", "bass", "other", "vocals"})
            for name in ("drums", "bass", "other", "vocals"):
                self.assertTrue((result_dir / f"{name}.wav").is_file())
            self.assertTrue((result_dir / "manifest.json").is_file())
            self.assertTrue(source.is_file())

    def test_rejects_stems_with_different_lengths(self):
        with tempfile.TemporaryDirectory() as temp:
            stem_dir = Path(temp)
            for name in ("drums", "bass", "other"):
                self.make_wav(stem_dir / f"{name}.wav", frames=128)
            self.make_wav(stem_dir / "vocals.wav", frames=127)
            with self.assertRaisesRegex(SeparationError, "format mismatch"):
                validate_stem_set(stem_dir)

    def test_rejects_stems_that_do_not_match_source_timeline(self):
        with tempfile.TemporaryDirectory() as temp:
            stem_dir = Path(temp)
            for name in ("drums", "bass", "other", "vocals"):
                self.make_wav(stem_dir / f"{name}.wav", frames=128)
            with self.assertRaisesRegex(SeparationError, "expected 129"):
                validate_stem_set(stem_dir, expected_sample_rate=44100, expected_frames=129)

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


if __name__ == "__main__":
    unittest.main()
