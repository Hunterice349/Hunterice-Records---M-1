import tempfile
import unittest
import wave
from pathlib import Path

from m1_du import SeparationError, validate_model_dir, validate_wav


class DUValidationTests(unittest.TestCase):
    def test_rejects_missing_input(self):
        with self.assertRaises(SeparationError):
            validate_wav(Path("definitely-not-an-audio-file.wav"))

    def test_accepts_pcm_stereo_wav(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "source.wav"
            with wave.open(str(path), "wb") as wav:
                wav.setnchannels(2)
                wav.setsampwidth(2)
                wav.setframerate(44100)
                wav.writeframes(b"\x00\x00\x00\x00" * 128)
            self.assertEqual(validate_wav(path), (2, 44100, 128))

    def test_rejects_missing_offline_checkpoint(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaises(SeparationError):
                validate_model_dir(Path(temp))


if __name__ == "__main__":
    unittest.main()
