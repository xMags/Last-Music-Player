"""Makes the sound files tests/core/tst_sound_file.cpp decodes.

    python make_samples.py

Needs numpy, and ffmpeg on the PATH for the formats it can write. The sound is
made up, by the same rule as in the test: at 8 kHz every sample says where it is.
"""

import pathlib
import struct
import subprocess

import numpy as np

import ape_encoder
import rare_encoders
import simple_encoders

FOLDER = pathlib.Path(__file__).parent
RATE = 8000
SECONDS = 2.5


def ramp():
    """The rule for the lossless files. The right channel is half as loud and upside down."""
    n = np.arange(int(RATE * SECONDS))
    left = (n % 400) * 20 - 4000 + n // 4
    return np.stack([left, -(left // 2)], axis=1).astype("<i2")


def ffmpeg(name, *options, rate=RATE, sound=None, codec="s16le", channels=2):
    data = ramp().tobytes() if sound is None else sound
    command = ["ffmpeg", "-v", "error", "-y", "-f", codec, "-ar", str(rate), "-ac", str(channels), "-i", "-"]
    subprocess.run([*command, *options, str(FOLDER / name)], input=data, check=True)


def tone(rate, channels=2, seconds=1.5):
    """440 Hz, half of full scale: for the files that only sound alike."""
    n = np.arange(int(rate * seconds))
    wave = np.round(np.sin(2 * np.pi * 440 * n / rate) * 16384)
    return np.repeat(wave[:, None], channels, axis=1).astype("<i2").tobytes()


class Shorten:
    """A plain Shorten file: every block as the difference from sample to sample."""
    BLOCK = 256

    def __init__(self):
        self.bits = []

    def number(self, value, size):
        self.bits += [0] * (value >> size) + [1]
        self.bits += [value >> bit & 1 for bit in reversed(range(size))]

    def header_number(self, value):
        size = value.bit_length()
        self.number(size, 2)
        self.number(value, size)

    def encode(self, sound, rate):
        channels = sound.shape[1]
        # 16-bit little endian; no prediction beyond differences.
        for value in (5, channels, self.BLOCK, 0, 0, 0):
            self.header_number(value)
        size = sound.size * 2
        wave = struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", 36 + size, b"WAVE", b"fmt ", 16, 1, channels, rate,
                           rate * channels * 2, channels * 2, 16, b"data", size)
        self.number(9, 2)
        self.number(len(wave), 5)
        for byte in wave:
            self.number(byte, 8)

        last = [0] * channels
        for start in range(0, len(sound), self.BLOCK):
            block = sound[start:start + self.BLOCK]
            if len(block) != self.BLOCK:
                self.number(5, 2)
                self.header_number(len(block))
            for channel in range(channels):
                self._block(block[:, channel].tolist(), last, channel)
        self.number(4, 2)
        self.bits += [0] * (-len(self.bits) % 32)
        return b"ajkg\x02" + np.packbits(self.bits).tobytes()

    def _block(self, samples, last, channel):
        size = 6
        self.number(1, 2)
        self.number(size, 3)
        for sample in samples:
            change = sample - last[channel]
            last[channel] = sample
            self.number(change * 2 if change >= 0 else -change * 2 - 1, size + 1)


def one_bit(rate, seconds):
    """440 Hz as Direct Stream Digital: a second-order modulator."""
    first = second = 0.0
    bits = np.empty(int(rate * seconds) // 32768 * 32768, np.uint8)
    for n, wanted in enumerate(0.5 * np.sin(2 * np.pi * 440 * np.arange(len(bits)) / rate)):
        bit = second >= 0
        out = 1.0 if bit else -1.0
        first += wanted - out
        second += first - 2 * out
        bits[n] = bit
    return bits


def dsf(bits, rate, highest_first=False):
    data = np.packbits(bits, bitorder="big" if highest_first else "little").tobytes()
    total = 28 + 52 + 12 + len(data)
    return (struct.pack("<4sQQQ", b"DSD ", 28, total, 0)
            + struct.pack("<4sQIIIIIIQII", b"fmt ", 52, 1, 0, 1, 1, rate, 8 if highest_first else 1, len(bits), 4096, 0)
            + struct.pack("<4sQ", b"data", 12 + len(data)) + data)


def dff(bits, rate):
    def chunk(name, content):
        return struct.pack(">4sQ", name, len(content)) + content + bytes(len(content) % 2)

    properties = b"SND " + chunk(b"FS  ", struct.pack(">I", rate)) + chunk(b"CHNL", struct.pack(">H4s", 1, b"C   "))
    properties += chunk(b"CMPR", b"DSD \x0enot compressed\x00")
    content = (b"DSD " + chunk(b"FVER", struct.pack(">I", 0x01050000)) + chunk(b"PROP", properties)
               + chunk(b"DSD ", np.packbits(bits).tobytes()))
    return chunk(b"FRM8", content)


def make_lossless():
    tags = ["-metadata", "title=Paper boats", "-metadata", "artist=Mara Quill", "-metadata", "album=Evening pier",
            "-metadata", "genre=Folk"]
    cover = FOLDER / "cover.png"
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "lavfi", "-i", "color=teal:size=16x16", "-frames:v", "1",
                    str(cover)], check=True)
    ffmpeg("tagged.aiff", "-i", str(cover), "-map", "0", "-map", "1", "-c:v", "copy", "-disposition:v",
           "attached_pic", "-write_id3v2", "1", *tags)
    cover.unlink()
    ffmpeg("tagged.wv", *tags)
    ffmpeg("ramp.tta", *tags)
    ffmpeg("ramp.caf", "-c:a", "alac")
    ffmpeg("ramp.mka", "-c:a", "flac")
    ffmpeg("ramp.w64")
    ffmpeg("ramp.au", "-c:a", "pcm_s16be")
    (FOLDER / "fast.ape").write_bytes(ape_encoder.encode(ramp(), RATE, 1000, 9000))
    (FOLDER / "normal.ape").write_bytes(ape_encoder.encode(ramp(), RATE, 2000, 9000))
    (FOLDER / "extra-high.ape").write_bytes(ape_encoder.encode(ramp()[:, :1], RATE, 4000, 9000))
    (FOLDER / "ramp.shn").write_bytes(Shorten().encode(ramp(), RATE))


def make_compressed():
    ffmpeg("surround.ac3", "-b:a", "192k", rate=48000, sound=tone(48000, 6), channels=6)
    ffmpeg("tone.eac3", "-b:a", "64k", rate=48000, sound=tone(48000))
    ffmpeg("tone.dts", "-strict", "-2", "-b:a", "768k", rate=48000, sound=tone(48000))
    ffmpeg("tone.thd", "-strict", "-2", rate=48000, sound=tone(48000))
    ffmpeg("tone.mp2", "-b:a", "64k", rate=48000, sound=tone(48000))
    ffmpeg("tone.oga", "-c:a", "libvorbis", rate=48000, sound=tone(48000))
    ffmpeg("tone.ogg", "-c:a", "libopus", rate=48000, sound=tone(48000))
    ffmpeg("tone.adx", rate=24000, sound=tone(24000))
    ffmpeg("tone.amr", "-c:a", "libopencore_amrnb", rate=8000, sound=tone(8000, 1), channels=1)
    ffmpeg("tone.voc", "-c:a", "pcm_u8", rate=8000, sound=tone(8000, 1), channels=1)
    rate = 2822400
    bits = one_bit(rate, 0.25)
    (FOLDER / "tone.dsf").write_bytes(dsf(bits, rate))
    (FOLDER / "tone.dff").write_bytes(dff(bits, rate))


def make_rare():
    ffmpeg("tone.sbc", rate=48000, sound=tone(48000))
    ffmpeg("tone.lc3", "-c:a", "liblc3", rate=48000, sound=tone(48000))
    # ffmpeg writes a length of one sample into it.
    lc3 = FOLDER / "tone.lc3"
    content = bytearray(lc3.read_bytes())
    struct.pack_into("<I", content, 14, 72000)
    lc3.write_bytes(content)
    (FOLDER / "tone.vag").write_bytes(simple_encoders.playstation(1.5))
    (FOLDER / "tone.8svx").write_bytes(simple_encoders.amiga(1.5))
    (FOLDER / "tone.mod").write_bytes(simple_encoders.tracker())
    (FOLDER / "tone.nsf").write_bytes(simple_encoders.console())


def make_forgotten():
    """Formats without an encoder anywhere: half a second of a tone in each."""
    folder = FOLDER / "rare"
    folder.mkdir(exist_ok=True)
    encoders = {
        "acorn.rpl": rare_encoders.acorn, "agm.wav": rare_encoders.agm, "arcade.genh": rare_encoders.arcade,
        "archiver.wa": rare_encoders.archiver,
        "bonk.bonk": rare_encoders.bonk, "criware.hca": rare_encoders.criware, "cuberoot.aifc": rare_encoders.cuberoot,
        "derf.adp": rare_encoders.derf, "eurocom.musx": rare_encoders.eurocom,
        "fastaudio.moflex": rare_encoders.fast_audio,
        "framework.fwse": rare_encoders.framework, "ima.moflex": rare_encoders.moflex,
        "interplay.acm": rare_encoders.interplay, "macintosh.hcom": rare_encoders.macintosh,
        "marian.apc": rare_encoders.marian, "mtaf.mtaf": rare_encoders.mtaf, "nintendo.aifc": rare_encoders.nintendo,
        "sony.at9": rare_encoders.sony, "wady.way": rare_encoders.wady, "xmd.xmd": rare_encoders.xmd,
        # Packets without a file around them.
        "circus.packets": rare_encoders.circus, "hvqm2.packets": rare_encoders.hvqm2,
        "hvqm4.packets": rare_encoders.hvqm4, "magix.packets": rare_encoders.magix, "pda.packets": rare_encoders.pda,
        "psxc.packets": rare_encoders.playstation_compact,
    }
    for name, encode in encoders.items():
        (folder / name).write_bytes(encode(0.5))
    (folder / "doubling.8svx").write_bytes(simple_encoders.amiga(0.5, doubling=True))
    for bits in (16, 24):
        (folder / f"float{bits}.wav").write_bytes(rare_encoders.odd_floats(0.5, bits))

    rate = 2822400
    bits = one_bit(rate, 0.25)
    (folder / "highest-first.dsf").write_bytes(dsf(bits, rate, highest_first=True))
    (folder / "lowest-first.packets").write_bytes(np.packbits(bits, bitorder="little").tobytes())

    def encoded(name, rate, seconds, *options):
        path = folder / name
        ffmpeg(f"rare/{name}", *options, rate=rate, sound=tone(rate, 1, seconds), channels=1)
        content = path.read_bytes()
        path.unlink()
        return content

    layer2 = encoded("layer.mp2", 22050, 0.5, "-c:a", "mp2", "-b:a", "160k")
    (folder / "criware.ahx").write_bytes(rare_encoders.ahx(layer2))
    aac = encoded("tone.aac", 16000, 1.5, "-c:a", "aac", "-b:a", "24k")
    (folder / "court.wav").write_bytes(rare_encoders.court_recorder(aac, 16000))
    # Frames that keep nothing for the next are what an ADU is.
    adu = encoded("tone.mp3", 32000, 0.5, "-c:a", "libmp3lame", "-b:a", "64k", "-reservoir", "0", "-write_xing", "0",
                  "-id3v2_version", "0")
    (folder / "adu.packets").write_bytes(adu)


if __name__ == "__main__":
    make_lossless()
    make_compressed()
    make_rare()
    make_forgotten()
