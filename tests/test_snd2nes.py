"""Exercise the DMC converter with generated 16-bit PCM files."""

from pathlib import Path
import re
import struct
import subprocess
import tempfile
import unittest
import wave


BIN = Path(__file__).resolve().parents[1] / "snd2nes"
UNITY = ("--note-delta=0", "--hertz-delta=0")


class SoundTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.cwd = Path(tmp.name)
        self.src = self.cwd / "input.wav"
        self.write_wave([0] * 1024)

    def write_wave(self, samples, channels=1):
        with wave.open(str(self.src), "wb") as wav:
            wav.setparams((channels, 2, 22050, 0, "NONE", "uncompressed"))
            wav.writeframes(struct.pack(f"<{len(samples)}h", *samples))

    def cli(self, *args, success=True):
        result = subprocess.run([BIN, *args], cwd=self.cwd, capture_output=True, timeout=5)
        if success:
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stderr, b"")
        else:
            self.assertGreater(result.returncode, 0, result.stderr)
            self.assertIn(b"snd2nes:", result.stderr)
        return result.stdout

    def sample(self, *args):
        output = self.cli(*args, self.src)
        self.assertTrue(output.startswith(b"sample0:\n"))
        data, registers = output.split(b"; values to write")
        return bytes(int(x, 16) for x in re.findall(rb"\$([0-9A-F]{2})", data)), registers

    def test_silence(self):
        data, registers = self.sample(*UNITY)
        self.assertEqual(data, bytes([0x55]) * 128)
        self.assertIn(b".db $0F,$80,(sample0-$C000)/64,$07", registers)

    def test_bit_order_and_zero_padding(self):
        self.write_wave([100, 200, 50, -20, 0])
        data, _ = self.sample(*UNITY)
        self.assertEqual(data, b"\x13" + bytes(63))

    def test_first_stereo_channel(self):
        self.write_wave([-32768, 20, 0, -10, 32767, -30], channels=2)
        data, registers = self.sample(*UNITY)
        self.assertEqual(data, b"\x06" + bytes(63))
        self.assertIn(b"$0F,$00,", registers)

    def test_sample_size_boundaries(self):
        for frames in (1, 511, 512, 513, 8192, 8193):
            with self.subTest(frames=frames):
                self.write_wave([0] * frames)
                data, _ = self.sample(*UNITY)
                self.assertEqual(len(data), (frames + 511) // 512 * 64)
                self.assertEqual(data[:frames // 8], b"\x55" * (frames // 8))

    def test_octave_shift(self):
        data, _ = self.sample("--note-delta=12", "--hertz-delta=0")
        self.assertEqual(data, b"\x55" * 64)

    def test_multi(self):
        output = self.cli("--multi", self.src)
        self.assertEqual(re.findall(rb"^sample(\d+):", output, re.M), b"0 1 2 3 4 5".split())
        table = output.split(b"\ndmc_sample_table:\n")[1]
        self.assertEqual(len(table.splitlines()), 42)

    def test_verbose_and_output(self):
        expected = self.cli(self.src)
        stdout = self.cli("--verbose", "--output=music.asm", self.src)
        self.assertIn(b"1024", stdout)
        self.assertEqual((self.cwd / "music.asm").read_bytes(), expected)

    def test_invalid_arguments(self):
        self.cli(success=False)
        self.cli(self.src, self.src, success=False)
        for opt in ("--multiXYZ", "--unknown", "--note-delta=", "--hertz-delta=2x",
                    "--note-delta=999999999999999999999", "--note-delta=2147483647",
                    "--hertz-delta=-5000", "--note-delta=-10000"):
            with self.subTest(opt=opt):
                self.cli(opt, self.src, success=False)

    def test_bad_input_preserves_output(self):
        output = self.cwd / "music.asm"
        output.write_bytes(b"existing")
        self.cli("--output=music.asm", "missing", success=False)
        self.src.write_bytes(b"invalid")
        self.cli("--output=music.asm", self.src, success=False)
        self.write_wave([])
        self.cli("--output=music.asm", self.src, success=False)
        self.assertEqual(output.read_bytes(), b"existing")

    def test_output_errors(self):
        original = self.src.read_bytes()
        self.cli("--output=missing/music.asm", self.src, success=False)
        self.cli("--output=./input.wav", self.src, success=False)
        self.assertEqual(self.src.read_bytes(), original)

    @unittest.skipUnless(Path("/dev/full").exists(), "requires /dev/full")
    def test_write_error(self):
        self.cli("--output=/dev/full", self.src, success=False)

    def test_info_options(self):
        for opt in ("--help", "--version", "--usage"):
            self.assertIn(b"snd2nes", self.cli(opt))


if __name__ == "__main__":
    unittest.main()
