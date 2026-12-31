"""Writes sound files no encoder is left for, most of them from old games: a 440 Hz tone each.

Every function mirrors what the decoder of that format does, so the files hold real sound and not
only a valid header. The container of each is the smallest one ffmpeg reads.
"""

import heapq
import math
import struct
from collections import Counter

import numpy as np

RATE = 16000

IMA_STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88,
             97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
             724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
             4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
             18500, 20350, 22385, 24623, 27086, 29794, 32767]
IMA_CHANGES = [-1, -1, -1, -1, 2, 4, 6, 8]


def tone(rate, count, loudness=14000):
    return [round(loudness * math.sin(2 * math.pi * 440 * n / rate)) for n in range(count)]


def clip(value, low=-32768, high=32767):
    return max(low, min(high, value))


def follow(samples, state, codes, decode):
    """The codes that keep a decoder closest to the samples, and the state it ends in.

    `decode(state, code)` gives the next state; its first member is the sample that comes out.
    """
    chosen = []
    for sample in samples:
        code, state = min(((code, decode(state, code)) for code in codes),
                          key=lambda choice: abs(choice[1][0] - sample))
        chosen.append(code)
    return chosen, state


def low_first(nibbles):
    return bytes(low | high << 4 for low, high in zip(nibbles[::2], nibbles[1::2]))


def high_first(nibbles):
    return bytes(high << 4 | low for high, low in zip(nibbles[::2], nibbles[1::2]))


def blocks(samples, size):
    return [samples[start:start + size] for start in range(0, len(samples) - size + 1, size)]


class Bits:
    """Numbers of any size after one another, the highest bit of each first unless told otherwise."""

    def __init__(self, lowest_first=False):
        self.bits = []
        self.lowest_first = lowest_first

    def put(self, value, count):
        places = range(count) if self.lowest_first else reversed(range(count))
        self.bits += [value >> place & 1 for place in places]

    def rice(self, value, size):
        self.bits += [0] * (value >> size) + [1]
        self.put(value & (1 << size) - 1, size)

    def bytes(self, size=0):
        padded = self.bits + [0] * (-len(self.bits) % 8)
        order = -1 if self.lowest_first else 1
        packed = bytes(int("".join(map(str, padded[at:at + 8][::order])), 2) for at in range(0, len(padded), 8))
        assert not size or len(packed) <= size
        return packed.ljust(size, b"\0")


def fold(value):
    """Signed to unsigned: 0, -1, 1, -2, 2 and so on."""
    return value * 2 if value >= 0 else -value * 2 - 1


# Four bits a sample


def ima(state, code):
    sample, index = state
    change = ((code & 7) * 2 + 1) * IMA_STEPS[index] >> 3
    sample = clip(sample - change if code & 8 else sample + change)
    return sample, max(0, min(88, index + IMA_CHANGES[code & 7]))


def acorn(seconds):
    """ADPCM in an ARMovie file, whose header is 21 lines of text."""
    state = (0, 0)
    chunks = []
    for part in blocks(tone(RATE, int(RATE * seconds)), 4000):
        head = struct.pack("<hH", *state)
        codes, state = follow(part, state, range(16), ima)
        chunks.append(head + low_first(codes))

    def header(catalogue):
        lines = ["ARMovie", "Paper boats", "2026", "Mara Quill", "0 no video", "0", "0", "0", "25.0 frames per second",
                 "2 adpcm", f"{RATE} Hz", "1 channel", "4 bits", "1 frame per chunk", f"{len(chunks) - 1} last chunk",
                 "0", "0", f"{catalogue:08} chunk catalogue", "0", "0", "0"]
        return "".join(line + "\n" for line in lines).encode()

    start = len(header(0))
    catalogue = ""
    for chunk in chunks:
        catalogue += f"{start} , 0 ; {len(chunk)}\n"
        start += len(chunk)
    return header(start) + b"".join(chunks) + catalogue.encode()


def eurocom(seconds):
    """A MUSX file: blocks of 32 bytes, the first four left out by the decoder."""
    codes, _ = follow(tone(RATE, int(RATE * seconds)), (0, 0), range(16), ima)
    header = struct.pack("<4sIII4s44x4sIII", b"MUSX", 0, 10, 0, b"WII_", b"DAT4", 0, 1, RATE)
    return header.ljust(0x800, b"\0") + b"".join(bytes(4) + high_first(part) for part in blocks(codes, 56))


def framework(seconds):
    """An FWSE file."""
    changes = [8, 6, 4, 2, -1, -1, -1, -1, -1, -1, -1, -1, 2, 4, 6, 8]

    def decode(state, code):
        sample, index = state
        sample = clip(sample + IMA_STEPS[index] * (2 * code - 15) >> 4)
        return sample, max(0, min(88, index + changes[code]))

    samples = tone(RATE, int(RATE * seconds) // 2 * 2)
    codes, _ = follow(samples, (0, 0), range(16), decode)
    header = struct.pack("<4sIIIIII4x", b"FWSE", 2, 32 + len(codes) // 2, 32, 1, len(samples), RATE)
    return header + high_first(codes)


MTAF_STEPS = [15, 18, 21, 25, 30, 36, 43, 51, 61, 72, 86, 103, 122, 146, 174, 207, 246, 293, 349, 416, 496, 590, 703,
              838, 998, 1189, 1416, 1686, 2009, 2393, 2850, 3395]


def mtaf(seconds):
    """An MTAF file: always 48 kHz and stereo, 256 samples to a block."""
    def decode(state, code):
        sample, step = state
        change = MTAF_STEPS[step] * (2 * (code & 7) + 1) >> 3
        return clip(sample - change if code & 8 else sample + change), max(0, min(31, step + IMA_CHANGES[code & 7]))

    samples = tone(48000, int(48000 * seconds))
    state = (0, 0)
    data = b""
    for part in blocks(samples, 256):
        sample, step = state
        codes, state = follow(part, state, range(16), decode)
        data += struct.pack("<4xHHhxxhxx", step, step, sample, sample) + low_first(codes) * 2
    header = b"MTAF".ljust(0x40, b"\0") + b"HEAD"
    return (header.ljust(0x5C, b"\0") + struct.pack("<IBB", len(samples), 0, 1)).ljust(0x800, b"\0") + data


def xmd(seconds):
    """An XMD file: 32 samples to a block, each guessed from the two before it."""
    def decoder(scale):
        def decode(state, code):
            sample = (code - 16 if code & 8 else code) * scale + (state[0] * 3667 - state[1] * 1642 >> 11)
            return sample, state[0]
        return decode

    data = b""
    for part in blocks(tone(RATE, int(RATE * seconds)), 32):
        def miss(scale):
            state = (part[1], part[0])
            total = 0
            for sample in part[2:]:
                _, state = follow([sample], state, range(16), decoder(scale))
                total += abs(state[0] - sample)
            return total

        scale = min((16, 32, 64, 128, 256), key=miss)
        codes, _ = follow(part[2:], (part[1], part[0]), range(16), decoder(scale))
        data += struct.pack("<hhH", part[0], part[1], scale) + low_first(codes)
    return b"xmd" + struct.pack("<BHI7x", 1, RATE, len(data)) + data


def _aiffc(kind, frames, data):
    def chunk(name, content):
        return name + struct.pack(">I", len(content)) + content + bytes(len(content) % 2)

    exponent = RATE.bit_length() - 1
    rate = struct.pack(">HQ", 16383 + exponent, RATE << 63 - exponent)
    common = struct.pack(">hIh", 1, frames, 16) + rate + kind + b"\0\0"
    content = b"AIFC" + chunk(b"FVER", struct.pack(">I", 0xA2805140)) + chunk(b"COMM", common)
    return b"FORM" + struct.pack(">I", len(content) + 16 + len(data)) + content + chunk(b"SSND", bytes(8) + data)


def nintendo(seconds):
    """An AIFF-C file with N64 ADPCM, here without prediction."""
    samples = tone(RATE, int(RATE * seconds) // 16 * 16)
    data = b""
    for part in blocks(samples, 16):
        shift = next(shift for shift in range(13) if max(map(abs, part)) <= 7 << shift)
        data += bytes([shift << 4]) + high_first([round(sample / (1 << shift)) & 15 for sample in part])
    return _aiffc(b"VAPC", len(samples) // 16, data)


def agm(seconds):
    """A WAV file with the ADPCM of a phone recorder, told by its GUID."""
    growth = [0x39, 0x39, 0x39, 0x39, 0x4D, 0x66, 0x80, 0x99]

    def decode(state, code):
        sample, step = state
        change = ((code & 7) * 2 + 1) * step >> 3
        sample = clip(sample - change if code & 8 else sample + change, -32767)
        return sample, max(127, min(24576, step * growth[code & 7] >> 6))

    block = 512
    state = (0, 127)
    data = b""
    for part in blocks(tone(RATE, int(RATE * seconds)), (block - 4) * 2):
        head = struct.pack("<hh", *state)
        codes, state = follow(part, state, range(16), decode)
        data += head + low_first(codes)
    guid = bytes.fromhex("82EC1F6ACADB1945BDE756D3B3EF981D")
    return wave(0xFFFE, 1, RATE, RATE // 2, block, 4, struct.pack("<HI", 4, 4) + guid, data)


def wave(kind, channels, rate, byte_rate, block, bits, extra, data, count=None):
    form = struct.pack("<HHIIHHH", kind, channels, rate, byte_rate, block, bits, len(extra)) + extra
    content = b"WAVE" + b"fmt " + struct.pack("<I", len(form)) + form
    if count:
        content += b"fact" + struct.pack("<II", 4, count)
    content += b"data" + struct.pack("<I", len(data)) + data
    return b"RIFF" + struct.pack("<I", len(content)) + content


# A byte a sample


def _cube(code):
    code = code - 256 if code & 128 else code
    size = abs(code) ** 3 // 64
    return -size if code < 0 else size


def cuberoot(seconds):
    """An AIFF-C file in which every byte is the cube root of a change."""
    def decode(state, code):
        return ((state[0] if code & 1 else 0) + _cube(code),)

    codes, _ = follow(tone(RATE, int(RATE * seconds)), (0,), range(256), decode)
    return _aiffc(b"CBD2", len(codes), bytes(codes))


def derf(seconds):
    """A DERF file: always 22050 Hz."""
    steps = list(range(7)) + IMA_STEPS

    def decode(state, code):
        change = steps[code & 127]
        return (clip(state[0] - change if code & 128 else state[0] + change),)

    codes, _ = follow(tone(22050, int(22050 * seconds)), (0,), [*range(96), *range(128, 224)], decode)
    return struct.pack("<4sII", b"DERF", 1, len(codes)) + bytes(codes)


def wady(seconds):
    """A WADY file: a byte is a sample or a change."""
    steps = [0, 2, 4, 6, 8, 10, 12, 15, 18, 21, 24, 28, 32, 36, 40, 44, 49, 54, 59, 64, 70, 76, 82, 88, 95, 102, 109,
             116, 124, 132, 140, 148, 160, 170, 180, 190, 200, 210, 220, 230, 240, 255, 270, 285, 300, 320, 340, 360,
             380, 400, 425, 450, 475, 500, 525, 550, 580, 610, 650, 700, 750, 800, 900, 1000]
    scale = 5

    def decode(state, code):
        if code & 128:
            sample = (code & 127) << 9
            return (sample - 65536 if sample & 0x8000 else sample,)
        change = steps[code & 63] * scale
        return (state[0] - change if code & 64 else state[0] + change,)

    codes, _ = follow(tone(RATE, int(RATE * seconds)), (0,), range(256), decode)
    header = struct.pack("<4sBBHI4xI", b"WADY", 0, scale, 1, RATE, len(codes))
    return header.ljust(0x30, b"\0") + bytes(codes)


def odd_floats(seconds, bits):
    """A WAV file with floating point samples that reach the range of 16 or 24 bits."""
    samples = struct.pack(f"<{int(RATE * seconds)}f", *(sample * (1 << bits - 16) / 1.0
                                                         for sample in tone(RATE, int(RATE * seconds))))
    if bits == 24:
        return wave(1, 1, RATE, RATE * 4, 4, 24, b"", samples)
    return wave(1, 1, RATE, RATE * 4, 4, 32, struct.pack("<H", 1), samples)


def macintosh(seconds):
    """An HCOM file: the changes between 8-bit samples, Huffman coded."""
    samples = [128 + round(sample / 256) for sample in tone(22050, int(22050 * seconds))]
    changes = [(after - before) & 255 for before, after in zip([128, *samples], samples)]

    order = 0
    heap = []
    for change, count in sorted(Counter(changes).items()):
        heapq.heappush(heap, (count, order, change))
        order += 1
    while len(heap) > 1:
        first, second = heapq.heappop(heap), heapq.heappop(heap)
        heapq.heappush(heap, (first[0] + second[0], order, (first[2], second[2])))
        order += 1

    entries = []
    codes = {}

    def place(node, code):
        index = len(entries)
        entries.append(None)
        if isinstance(node, tuple):
            entries[index] = (place(node[0], code + "0"), place(node[1], code + "1"))
        else:
            codes[node] = code
            entries[index] = (-1, node)
        return index

    place(heap[0][2], "")
    stream = Bits()
    stream.bits = [int(bit) for change in changes for bit in codes[change]]
    data = stream.bytes()
    data += bytes(-len(data) % 4)
    fork = struct.pack(">4sIIIIH", b"HCOM", len(samples), 0, 1, 1, len(entries))
    fork += b"".join(struct.pack(">hh", *entry) for entry in entries) + bytes([0, 128]) + data
    header = (b"\0\x04tone".ljust(65, b"\0") + b"FSSD").ljust(83, b"\0") + struct.pack(">II", len(fork), 0)
    return header.ljust(128, b"\0") + fork


# MobiClip video files, here with sound only


def _moflex(codec, rate, packets):
    data = b""
    for index, packet in enumerate(packets):
        stream = struct.pack(">BBBB", 2, 6, 0, codec) + (rate - 1).to_bytes(3, "big") + b"\0" + b"\0\0"
        head = Bits()
        head.put(0b10, 2)  # stream 0
        head.put(0b1, 1)  # a whole packet
        head.put(0b1001, 4)  # its kind and its time, both nothing
        head.put(0, 28)
        head.put(len(packet) - 1, 13)
        body = stream + b"\0" + head.bytes() + packet + b"\0"
        size = 14 + len(body)
        data += struct.pack(">2sHQH", b"L2", 0, index, size - 1) + body
    return data


def moflex(seconds):
    state = (0, 0)
    packets = []
    for part in blocks(tone(RATE, int(RATE * seconds)), 1024):
        head = struct.pack("<Hh", state[1], state[0])
        codes, state = follow(part, state, range(16), ima)
        packets.append(head + low_first(codes))
    return _moflex(1, RATE, packets)


class FastAudio:
    """MobiClip's own codec: every third sample a pulse, sent through a lattice filter."""
    # Places in the decoder's tables that hold numbers closest to nothing.
    PLACES = [(6, 32), (6, 32), (5, 20), (5, 11), (4, 8), (0, 0), (3, 3), (3, 2)]
    REFLECTIONS = [2 * .34 / 3 - .2, 3 * .36 / 3 - .4, 5 * .2 / 3 - .3, 8 * .22 / 3 - .6, 0.0, 0.0, 0.0, 0.0]
    LAST_BITS = [0, 1, 0, 1]  # one for each subframe: place 5 for the third reflection
    GAIN = 47
    PULSE = 2.0 ** -5

    def __init__(self):
        self.memory = [0.0] * 8
        self.last = 0.0

    def _filter(self, pulse):
        for index, reflection in enumerate(self.REFLECTIONS):
            pulse -= reflection * self.memory[index]
            self.memory[index] += reflection * pulse
        self.memory = [*self.memory[1:], pulse]
        self.last = pulse + self.last * 0.86
        return self.last * 2

    def _offset(self):
        """What the filter gives without a pulse."""
        memory, last = self.memory, self.last
        self.memory = list(memory)
        sample = self._filter(0.0)
        self.memory, self.last = memory, last
        return sample

    def encode(self, samples):
        pulses = [[0] * 21 for _ in range(4)]
        for n, sample in enumerate(samples):
            subframe, place = divmod(n, 64)
            pulse = 0.0
            if place % 3 == 0 and place < 63:
                wanted = (sample - self._offset()) / 2
                code = max(0, min(7, round((wanted / self.PULSE + 7) / 2)))
                pulses[subframe][place // 3] = code
                pulse = self.PULSE * (2 * code - 7)
            self._filter(pulse)
        return self._pack(pulses)

    def _pack(self, pulses):
        stream = Bits()
        for size, place in self.PLACES:
            stream.put(place, size)
        for _ in range(4):
            stream.put(self.GAIN, 6)
        stream.put(0, 8)  # pulses start at the first sample
        for codes, last_bit in zip(pulses, self.LAST_BITS):
            rest = codes[20] << 1 | last_bit
            for start, bits in ((0, rest >> 2), (10, rest & 3)):
                for code in codes[start:start + 10]:
                    stream.put(code, 3)
                stream.put(bits, 2)
        data = stream.bytes()
        return b"".join(data[at:at + 4][::-1] for at in range(0, len(data), 4))


def fast_audio(seconds):
    encoder = FastAudio()
    samples = [sample / 32768 for sample in tone(RATE, int(RATE * seconds))]
    return _moflex(0, RATE, [encoder.encode(part) for part in blocks(samples, 256)])


# Lossless


def bonk(seconds):
    """A lossless Bonk file with a predictor of four steps."""
    samples = tone(RATE, int(RATE * seconds) // 1024 * 1024)
    predictor = [-1000, 0, 0, 0]
    stream = Bits(lowest_first=True)
    state = [0] * 4
    for part in blocks(samples, 1024):
        _bonk_list(stream, predictor, 0)
        _bonk_prepare(predictor, state)
        errors = [_bonk_error(predictor, state, sample) for sample in part]
        low = max(0, (sum(map(abs, errors)) // len(errors)).bit_length() - 1)
        stream.put(low, 4)
        _bonk_list(stream, errors, low)
        state = part[:-5:-1]
    header = struct.pack("<BIIBBBHBH", 0, len(samples), RATE, 1, 1, 0, 4, 1, 1024)
    return b"\0BONK" + header + stream.bytes() + bytes(64)


def _bonk_down(value):
    return (value >> 10) + (value < 0)


def _bonk_prepare(predictor, state):
    for i in range(len(state) - 2, -1, -1):
        x = state[i]
        for j, p in enumerate(range(i + 1, len(state))):
            after = x + _bonk_down(predictor[j] * state[p])
            state[p] += _bonk_down(predictor[j] * x)
            x = after


def _bonk_error(predictor, state, sample):
    """The error that makes the decoder come out at the sample. Moves the state along as it does."""
    error = sample + sum(_bonk_down(k * value) for k, value in zip(predictor, state))
    x = error - _bonk_down(predictor[-1] * state[-1])
    for i in range(len(state) - 2, -1, -1):
        x -= _bonk_down(predictor[i] * state[i])
        state[i + 1] = state[i] + _bonk_down(predictor[i] * x)
    state[0] = x
    return error


def _bonk_list(stream, values, low):
    sizes = [abs(value) for value in values]
    for size in sizes:
        stream.put(size & (1 << low) - 1, low)

    # Pass by pass, whether each number goes on past this level.
    levels = []
    left = [size >> low for size in sizes]
    level = 0
    while left:
        levels += [int(size > level) for size in left]
        left = [size for size in left if size > level]
        level += 1

    step, common, at = 256, 0, 0
    while at < len(levels):
        length = step >> 8
        run = 0
        while at + run < len(levels) and levels[at + run] == common and run < length:
            run += 1
        if run == length or at + run == len(levels):
            stream.put(0, 1)
            at += length
            step += step // 8
        else:
            stream.put(1, 1)
            _bonk_up_to(stream, run, length - 1)
            at += run + 1
            step -= step // 8
        if step < 256:
            step = 65536 // step
            common ^= 1

    for value in values:
        if value:
            stream.put(int(value < 0), 1)


def _bonk_up_to(stream, value, most):
    sent, bit = 0, 1
    while most and bit <= most - sent:
        stream.put(int(value & bit > 0), 1)
        sent += value & bit
        bit *= 2


def marian(seconds):
    """An APAC file of Marian's sound cards: the changes of the changes."""
    samples = tone(RATE, int(RATE * seconds) // 8 * 8)
    stream = Bits()
    last = change = 0
    for part in blocks(samples, 8):
        folded = []
        for sample in part:
            folded.append(fold(sample - last - change))
            change = sample - last
            last = sample
        size = max(value.bit_length() for value in folded)
        stream.put(0b110, 3)  # a new size follows
        stream.put(size, 5)
        for value in folded:
            stream.put(value, size)
    form = struct.pack("<2xHI2xH", 1, RATE, 16)
    header = b"APAC" + bytes(4) + b"PROFNAD " + bytes(4) + b"PFMT" + struct.pack("<I", len(form)) + form + b"PAD "
    return header + bytes(4) + stream.bytes()


def archiver(seconds):
    """A Waveform Archiver file: the differences between samples, taken twice."""
    samples = tone(RATE, int(RATE * seconds) // 256 * 256)
    stream = Bits()
    history = [0, 0]
    for part in blocks(samples, 256):
        folded = []
        for sample in part:
            folded.append(fold(sample - 2 * history[1] + history[0]))
            history = [history[1], sample]
        size = max(1, (sum(folded) // len(folded)).bit_length())
        stream.rice(2, 1)
        stream.rice(size - 1, 2)
        for value in folded:
            stream.rice(value, size)
    stream.rice(8, 1)
    data = stream.bytes()

    size = len(samples) * 2
    form = struct.pack("<HHIIHH", 1, 1, RATE, RATE * 2, 2, 16)
    head = struct.pack("<16s4sI4s4sI", struct.pack("<II", 0, len(data) + 52), b"RIFF", 36 + size, b"WAVE", b"fmt ",
                       len(form))
    name = b"tone.wav"
    return bytes([len(name)]) + name + b"\0" + b"1DIF" + head + form + b"data" + struct.pack("<I", size) + data


# Lossy


def interplay(seconds):
    """An Interplay ACM file: blocks of 7-bit samples, without the filter bank."""
    rows = 1024
    step = 256
    samples = tone(RATE, int(RATE * seconds) // rows * rows)
    stream = Bits(lowest_first=True)
    for part in blocks(samples, rows):
        stream.put(7, 4)
        stream.put(step, 16)
        stream.put(7, 5)
        for sample in part:
            stream.put(round(sample / step) + 64, 7)
    header = struct.pack("<IIHHH", 0x01032897, len(samples), 1, RATE, rows << 4)
    return header + stream.bytes() + bytes(rows)


def spectrum(samples, window):
    """The MDCT of overlapping blocks, ready for a decoder that overlaps them again."""
    size = len(window)
    shape = [*window, *reversed(window)]
    waves = [[math.cos(math.pi / size * (n + 0.5 + size / 2) * (k + 0.5)) for n in range(2 * size)]
             for k in range(size)]
    padded = [0] * size + samples + [0] * size
    for start in range(0, len(samples) + 1, size):
        part = [value * weight for value, weight in zip(padded[start:start + 2 * size], shape)]
        yield [2 / size * sum(map(float.__mul__, map(float, part), wave)) for wave in waves]


def _criware_window():
    """Close to the decoder's own window: a Kaiser-Bessel one, summed up."""
    curve = np.cumsum(np.i0(math.pi * 3.78 * np.sqrt(1 - (np.arange(129) / 64 - 1) ** 2)))
    return np.sqrt(curve[:128] / curve[128]).tolist()


def criware(seconds):
    """An HCA file without a key: eight MDCT blocks of 128 to a frame."""
    size = 1024
    samples = [sample / 4096 for sample in tone(RATE, int(RATE * seconds) // 1024 * 1024)]
    transforms = list(spectrum(samples, _criware_window()))
    data = b""
    for part in blocks(transforms, 8):
        stream = Bits()
        stream.put(0xFFFF, 16)
        stream.put(0, 16)
        stream.put(6, 3)
        scales = [_criware_scale(max(abs(block[band]) for block in part)) for band in range(128)]
        for scale in scales:
            stream.put(scale, 6)
        for block in part:
            for value, scale in zip(block, scales):
                _criware_number(stream, value, scale)
        data += stream.bytes(size)
    chunks = b"fmt\0" + b"\x01" + RATE.to_bytes(3, "big") + struct.pack(">IHH", len(data) // size, 0, 0)
    chunks += b"comp" + struct.pack(">H10B", size, 1, 15, 1, 0, 128, 128, 0, 0, 0, 0)
    chunks += b"ciph\0\0"
    header_size = 8 + len(chunks) + 2
    return b"HCA\0" + struct.pack(">HH", 0x200, header_size) + chunks + b"\0\0" + data


CRI_LARGEST = 11.3137  # what the top scale stands for; each one below is 2 ** (53 / 128) times smaller
CRI_BITS = 11


def _criware_size(scale):
    return CRI_LARGEST * 2 ** (-(63 - scale) * 53 / 128)


def _criware_scale(loudest):
    if loudest < 0.01:
        return 0
    return next(scale for scale in range(1, 64) if _criware_size(scale) >= loudest)


def _criware_number(stream, value, scale):
    if scale == 0:
        return
    number = clip(round(value / _criware_size(scale) * 2047.5), -2047, 2047)
    stream.put(abs(number), CRI_BITS)
    if number:
        stream.put(int(number < 0), 1)


def sony(seconds):
    """An ATRAC9 file: the lowest 24 numbers of blocks of 256 samples, four blocks to a packet."""
    rate = 48000
    size = 256
    packet = 4 * 48
    samples = [float(sample) for sample in tone(rate, int(rate * seconds) // 1024 * 1024)]
    rise = [math.sin(math.pi / 2 * (n + 0.5) / size) ** 2 for n in range(size)]

    data = b"".join(b"".join(_sony_block(block) for block in part).ljust(packet, b"\0")
                    for part in blocks(list(spectrum(samples, rise)), 4))
    config = 0xFE << 24 | 7 << 20 | 0 << 17 | 0 << 16 | packet // 4 - 1 << 5 | 2 << 3
    extra = struct.pack("<HI", 0, 4) + bytes.fromhex("D242E147BA368D4D88FC61654F8C836C")
    extra += struct.pack("<I", 1) + struct.pack(">I", config) + bytes(4)
    count = len(data) // packet * 1024
    return wave(0xFFFE, 1, rate, rate * packet // 1024, packet, 0, extra, data, count)


def _sony_block(numbers):
    starts = [0, 2, 4, 6, 8, 10, 12, 14, 16, 20, 24]
    floor = 16  # taken from every scale to get the number of bits
    stream = Bits()
    stream.put(0b00, 2)  # complete in itself
    stream.put(0, 4)  # three bands, the fewest there can be
    stream.put(0, 1)  # nothing made up above them
    for value, bits in ((0, 2), (30, 6), (30, 6), (floor, 5), (floor, 5), (0, 4), (0, 1)):
        stream.put(value, bits)
    stream.put(1, 2)  # scales as plain numbers
    stream.put(3, 2)  # of five bits

    units = [numbers[start:end] for start, end in zip(starts, starts[1:])]
    # From eight bits up, numbers are written as they are and not Huffman coded.
    scales = [max(floor + 7, min(31, math.frexp(max(map(abs, unit)))[1] + 15)) for unit in units]
    for scale in scales:
        stream.put(scale, 5)
    for unit, scale in zip(units, scales):
        bits = scale - floor
        step = 2 / (2 ** (bits + 1) - 1) * 2.0 ** (scale - 15)
        for value in unit:
            number = clip(round(value / step), -(1 << bits), (1 << bits) - 1)
            stream.put(number & (2 << bits) - 1, bits + 1)
    return stream.bytes()


# Files ffmpeg writes, wrapped as only one program ever did


def court_recorder(adts, rate):
    """A WAV file of FTR's recorders: AAC frames of one size, some bytes of each turned over."""
    frames = []
    while adts:
        size = (adts[3] & 3) << 11 | adts[4] << 3 | adts[5] >> 5
        frames.append(bytearray(adts[:size]))
        adts = adts[size:]

    block = max(max(map(len, frames)), 16)
    for frame in frames:
        frame += bytes(block - len(frame))
        frame[3] = frame[3] & 0xFC | 0x20 | block >> 11
        frame[4] = block >> 3 & 0xFF
        frame[5] = frame[5] & 0x1F | (block & 7) << 5
        for place in (9, 11, 12):
            frame[place] ^= 0xFF
        frame[8], frame[10] = frame[10] ^ 0xFF, frame[8] ^ 0xFF
    return wave(0x180, 1, rate, rate * block // 1024, block, 16, b"", b"".join(frames), len(frames) * 1024)


def ahx(layer2):
    """An AHX file: MPEG layer 2 frames of one size, without the zeros they end in."""
    frames = []
    while len(layer2) >= 1044:
        size = 1044 + (layer2[2] >> 1 & 1)
        frame = bytearray(layer2[:1044])
        frame[2] &= 0xFD
        frames.append(bytes(frame).rstrip(b"\0"))
        layer2 = layer2[size:]
    header = struct.pack(">HHBBBBII", 0x8000, 0x20, 16, 0, 0, 1, 22050, len(frames) * 1152)
    return header.ljust(0x20 - 2, b"\0") + b"(c)CRI" + b"".join(frames)


def arcade(seconds):
    """A GENH file with the sound of a Yamaha AICA chip."""
    growth = [230, 230, 230, 230, 307, 409, 512, 614]

    def decode(state, code):
        sample, step = state
        change = step * (2 * (code & 7) + 1) // 8
        return clip(sample - change if code & 8 else sample + change), clip(step * growth[code & 7] >> 8, 127, 24576)

    start = 0x800
    samples = tone(RATE, int(RATE * seconds) // 1024 * 1024)
    codes, _ = follow(samples, (0, 127), range(16), decode)
    header = b"GENH" + struct.pack("<8I", 1, 512, RATE, 0xFFFFFFFF, len(samples), 10, start, start)
    return header.ljust(start, b"\0") + low_first(codes)


# Bare packets: ffmpeg decodes these, but reads no file that holds them


def ima_by_parts(state, code):
    sample, index = state
    step = IMA_STEPS[index]
    change = (step >> 3) + (step if code & 4 else 0) + (step >> 1 if code & 2 else 0) + (step >> 2 if code & 1 else 0)
    sample = clip(sample - change if code & 8 else sample + change)
    return sample, max(0, min(88, index + IMA_CHANGES[code & 7]))


def circus(seconds):
    """A byte for every sample. 1000 to a packet."""
    def decode(state, code):
        sample, scale = state
        change = code - 256 if code & 128 else code
        if change == 0:
            after = scale - 1
        else:
            after = scale + (change in (127, -128))
        return clip(sample + change * (1 << scale)), max(0, min(8, after))

    codes, _ = follow(tone(RATE, int(RATE * seconds) // 1000 * 1000), (0, 0), range(256), decode)
    return bytes(codes)


def hvqm2(seconds):
    """Packets of 512 bytes."""
    codes, _ = follow(tone(RATE, int(RATE * seconds)), (0, 0), range(16), ima_by_parts)
    return b"".join(struct.pack(">HHH", 1, 0, 1012) + high_first(part) for part in blocks(codes, 1012))


def hvqm4(seconds):
    """Packets of 512 bytes."""
    codes, _ = follow(tone(RATE, int(RATE * seconds)), (0, 0), range(16), ima_by_parts)
    return b"".join(struct.pack(">HHH", 2, 0, 0) + low_first(part) for part in blocks(codes, 1012))


def pda(seconds):
    """Packets of 512 bytes."""
    state = (0, 0)
    data = b""
    for part in blocks(tone(RATE, int(RATE * seconds)), 1016):
        head = struct.pack("<hBx", *state)
        codes, state = follow(part, state, range(16), ima_by_parts)
        data += head + high_first(codes)
    return data


def magix(seconds):
    """Packets of 520 bytes, always stereo."""
    state = (0, 0)
    data = b""
    for part in blocks(tone(RATE, int(RATE * seconds)), 512):
        head = struct.pack("<hH", *state)
        codes, state = follow(part, state, range(16), ima)
        data += head * 2 + b"".join(low_first(eight) * 2 for eight in blocks(codes, 8))
    return data


def playstation_compact(seconds):
    """Packets of 17 bytes, each with a filter and a scale of its own."""
    def decoder(shift):
        def decode(state, code):
            scaled = (code - 16 if code & 8 else code) * 4096 >> shift
            sample = scaled + int((state[1] * 115 - state[2] * 52) / 64)
            return clip(sample), sample, state[1]
        return decode

    state = (0, 0, 0)
    data = b""
    for part in blocks(tone(RATE, int(RATE * seconds)), 32):
        def miss(shift):
            after = state
            total = 0
            for sample in part:
                _, after = follow([sample], after, range(16), decoder(shift))
                total += abs(after[0] - sample)
            return total

        shift = min(range(13), key=miss)
        codes, state = follow(part, state, range(16), decoder(shift))
        data += bytes([2 << 4 | shift]) + low_first(codes)
    return data
