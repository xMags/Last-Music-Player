"""Writes the simplest files of formats ffmpeg reads but cannot write: a 440 Hz tone each."""

import math
import struct

RATE = 16000


def _tone(rate, count, loudness):
    return [round(loudness * math.sin(2 * math.pi * 440 * n / rate)) for n in range(count)]


def playstation(seconds):
    """A VAG file: blocks of 28 samples, here without prediction."""
    data = b""
    samples = _tone(RATE, int(RATE * seconds) // 28 * 28, 14000)
    for start in range(0, len(samples), 28):
        codes = [round(sample / 2048) & 15 for sample in samples[start:start + 28]]
        data += b"\x01\x00" + bytes(low | high << 4 for low, high in zip(codes[::2], codes[1::2]))
    return struct.pack(">4sIIII12x16s16x", b"VAGp", 0x20, 0, len(data), RATE, b"tone") + data


def amiga(seconds, doubling=False):
    """An 8SVX file: each sample as one of sixteen steps from the last, of which there are two sets."""
    steps = [-34, -21, -13, -8, -5, -3, -2, -1, 0, 1, 2, 3, 5, 8, 13, 21]
    if doubling:
        steps = [-128, -64, -32, -16, -8, -4, -2, -1, 0, 1, 2, 4, 8, 16, 32, 64]
    last = 0
    codes = []
    for sample in _tone(RATE, int(RATE * seconds) // 2 * 2, 64):
        code = min(range(16), key=lambda step: abs(last + steps[step] - sample))
        last += steps[code]
        codes.append(code)
    body = b"\0\0" + bytes(high << 4 | low for high, low in zip(codes[::2], codes[1::2]))
    header = struct.pack(">IIIHBBI", len(codes), 0, 0, RATE, 1, 2 if doubling else 1, 0x10000)
    chunks = b"8SVX" + b"VHDR" + struct.pack(">I", len(header)) + header + b"BODY" + struct.pack(">I", len(body)) + body
    return b"FORM" + struct.pack(">I", len(chunks)) + chunks


def tracker():
    """A ProTracker module: one looped sample, played for thirteen rows of 0.12 seconds."""
    wave = bytes(value & 0xFF for value in (round(127 * math.sin(2 * math.pi * n / 32)) for n in range(32)))
    instrument = struct.pack(">22sHBBHH", b"tone", len(wave) // 2, 0, 64, 0, len(wave) // 2)
    empty = struct.pack(">22sHBBHH", b"", 0, 0, 0, 0, 1)
    period = 254  # A-2: 32 steps at 7093789.2 / (2 * 254) Hz, close to 440 Hz
    note = struct.pack(">HBB", period, 0x10, 0)
    rows = [bytes(16) for _ in range(64)]
    rows[0] = note * 4
    rows[12] = bytes(12) + b"\0\0\x0d\0"  # on to the next pattern, and there is none
    title = b"Paper boats".ljust(20, b"\0")
    return title + instrument + empty * 30 + bytes([1, 127]) + bytes(128) + b"M.K." + b"".join(rows) + wave


def console():
    """An NSF file: a program for the NES that starts a tone and never stops it."""
    timer = 126  # 1789773 / (32 * 127) Hz: 440 Hz on the triangle channel
    program = b""
    for register, value in ((0x4015, 0x04), (0x4008, 0xFF), (0x400A, timer), (0x400B, 0x08)):
        program += b"\xa9" + bytes([value]) + b"\x8d" + struct.pack("<H", register)
    start = 0x8000
    end = start + len(program)
    header = struct.pack("<5sBBBHHH32s32s32sH8sHBB4x", b"NESM\x1a", 1, 1, 1, start, start, end, b"Evening pier",
                         b"Mara Quill", b"2026", 16666, bytes(8), 20000, 0, 0)
    return header + program + b"\x60"
