"""Writes Monkey's Audio files (version 3.99), for make_samples.py.

No free encoder can be installed with a package manager, so this is the
decoder's arithmetic (FFmpeg's libavcodec/apedec.c) turned around. It is slow
and compresses 16-bit mono or stereo sound only.
"""

import hashlib
import struct
import zlib

import numpy as np

VERSION = 3990
FILTERS = {1000: [], 2000: [(16, 11)], 3000: [(64, 11)], 4000: [(32, 10), (256, 13)]}
COUNTS = [0, 19578, 36160, 48417, 56323, 60899, 63265, 64435, 64971, 65232, 65351, 65416, 65447,
          65466, 65476, 65482, 65485, 65488, 65490, 65491, 65492, 65493]
ESCAPE = 63


def sign(value):
    """-1 for what is above zero, as the format has it."""
    return int(value < 0) - int(value > 0)


def int32(value):
    return (value + 0x80000000) % 0x100000000 - 0x80000000


class RangeCoder:
    TOP = 1 << 31
    BOTTOM = TOP >> 8
    SHIFT = 23

    def __init__(self):
        self.low, self.range, self.pending, self.byte, self.out = 0, self.TOP, 0, 0, bytearray()

    def _normalize(self):
        while self.range <= self.BOTTOM:
            if self.low < 0xFF << self.SHIFT:
                self._emit(0, 0xFF)
            elif self.low & self.TOP:
                self._emit(1, 0)
            else:
                self.pending += 1
            self.range <<= 8
            self.low = (self.low << 8) & (self.TOP - 1)

    def _emit(self, carry, filler):
        self.out.append(self.byte + carry)
        self.out.extend([filler] * self.pending)
        self.pending = 0
        self.byte = (self.low >> self.SHIFT) & 0xFF

    def encode(self, size, start, total):
        self._normalize()
        step = self.range // total
        self.low += step * start
        self.range = step * size

    def finish(self):
        self._normalize()
        last = (self.low >> self.SHIFT) + 1
        carry = int(last > 0xFF)
        self.out.append(self.byte + carry)
        self.out.extend([0 if carry else 0xFF] * self.pending)
        self.out.extend([last & 0xFF] + [0] * 8)
        return bytes(self.out)


class Rice:
    def __init__(self):
        self.k, self.sum = 10, (1 << 10) * 16

    def encode(self, coder, value):
        x = 2 * value - 1 if value > 0 else -2 * value
        pivot = max(self.sum >> 5, 1)
        assert pivot < 0x10000
        overflow, base = divmod(x, pivot)
        if overflow < 21:
            coder.encode(COUNTS[overflow + 1] - COUNTS[overflow], COUNTS[overflow], 1 << 16)
        elif overflow < ESCAPE:
            coder.encode(1, overflow + 65535 - ESCAPE, 1 << 16)
        else:
            coder.encode(1, 65535, 1 << 16)
            coder.encode(1, overflow >> 16, 1 << 16)
            coder.encode(1, overflow & 0xFFFF, 1 << 16)
        coder.encode(1, base, pivot)

        self.sum += (x + 1) // 2 - ((self.sum + 16) >> 5)
        if self.sum < ((1 << (self.k + 4)) if self.k else 0):
            self.k -= 1
        elif self.sum >= 1 << (self.k + 5) and self.k < 24:
            self.k += 1


class Filter:
    """One of the adaptive filters of the levels above fast."""

    def __init__(self, order, shift, length):
        self.order, self.shift, self.at, self.average = order, shift, 0, 0
        self.weights = np.zeros(order, np.int16)
        self.delay = np.zeros(length + order, np.int16)
        self.adapt = np.zeros(length + order, np.int16)

    def residual(self, value):
        past = slice(self.at, self.at + self.order)
        product = int32(int(np.dot(self.weights.astype(np.int64), self.delay[past].astype(np.int64))))
        result = value - ((product + (1 << (self.shift - 1))) >> self.shift)
        with np.errstate(over="ignore"):
            self.weights += self.adapt[past] * np.int16(sign(result))

        now = self.at + self.order
        self.delay[now] = max(-32768, min(32767, value))
        size = abs(value)
        if size:
            loud = int(size > self.average * 3) + int(size > self.average + self.average // 3)
            self.adapt[now] = sign(value) * (8 << loud)
        difference = size - self.average
        self.average += abs(difference) // 16 * (1 if difference >= 0 else -1)
        for back in (1, 2, 8):
            self.adapt[now - back] >>= 1
        self.at += 1
        return result


class Predictor:
    """The last step of decoding: two channels that also predict each other."""
    DELAY_A, ADAPT_A = (50, 34), (18, 14)
    DELAY_B, ADAPT_B = (42, 26), (10, 5)

    def __init__(self, length):
        self.buf = [0] * (length + 60)
        self.at = 0
        self.last, self.filter_a, self.filter_b = [0, 0], [0, 0], [0, 0]
        self.weights_a = [[360, 317, -109, 98], [360, 317, -109, 98]]
        self.weights_b = [[0] * 5, [0] * 5]

    def _place(self, delay, adapt, value):
        buf = self.buf
        delay += self.at
        adapt += self.at
        buf[delay] = value
        buf[adapt] = sign(value)
        buf[delay - 1] = value - buf[delay - 1]
        buf[adapt - 1] = sign(buf[delay - 1])

    def _predict(self, delay, weights):
        return sum(self.buf[self.at + delay - i] * weight for i, weight in enumerate(weights))

    def _learn(self, adapt, weights, residual):
        for i in range(len(weights)):
            weights[i] += self.buf[self.at + adapt - i] * sign(residual)

    def stereo_residual(self, channel, value):
        self._place(self.DELAY_A[channel], self.ADAPT_A[channel], self.last[channel])
        of_itself = int32(self._predict(self.DELAY_A[channel], self.weights_a[channel]))
        other = self.filter_a[channel ^ 1]
        self._place(self.DELAY_B[channel], self.ADAPT_B[channel], other - ((self.filter_b[channel] * 31) >> 5))
        self.filter_b[channel] = other
        of_other = int32(self._predict(self.DELAY_B[channel], self.weights_b[channel]))

        self.last[channel] = value - ((self.filter_a[channel] * 31) >> 5)
        self.filter_a[channel] = value
        residual = self.last[channel] - (int32(of_itself + (of_other >> 1)) >> 10)
        self._learn(self.ADAPT_A[channel], self.weights_a[channel], residual)
        self._learn(self.ADAPT_B[channel], self.weights_b[channel], residual)
        return residual

    def mono_residual(self, value):
        self._place(self.DELAY_A[0], self.ADAPT_A[0], self.last[0])
        prediction = int32(self._predict(self.DELAY_A[0], self.weights_a[0]))
        self.last[0] = value - ((self.filter_a[0] * 31) >> 5)
        self.filter_a[0] = value
        residual = self.last[0] - (prediction >> 10)
        self._learn(self.ADAPT_A[0], self.weights_a[0], residual)
        return residual


def encode_frame(sound, level):
    """`sound`: 16-bit samples, one row per moment and one column per channel."""
    length, channels = sound.shape
    predictor = Predictor(length)
    # Decoding applies them in order, so encoding starts with the last.
    filters = [[Filter(order, shift, length) for order, shift in reversed(FILTERS[level])] for _ in range(channels)]
    rices = [Rice() for _ in range(channels)]
    coder = RangeCoder()
    for moment in sound.tolist():
        if channels == 1:
            residuals = [predictor.mono_residual(moment[0])]
        else:
            side = moment[1] - moment[0]
            middle = moment[0] + int(side / 2)
            residuals = [predictor.stereo_residual(0, side), predictor.stereo_residual(1, middle)]
        predictor.at += 1
        for channel, residual in enumerate(residuals):
            for stage in filters[channel]:
                residual = stage.residual(residual)
            rices[channel].encode(coder, residual)

    checksum = zlib.crc32(sound.astype("<i2").tobytes()) >> 1
    data = struct.pack(">I", checksum) + coder.finish()
    data += bytes(-len(data) % 4)
    return b"".join(data[i:i + 4][::-1] for i in range(0, len(data), 4))


def encode(sound, rate, level, blocks_per_frame):
    pieces = [sound[i:i + blocks_per_frame] for i in range(0, len(sound), blocks_per_frame)]
    frames = [encode_frame(piece, level) for piece in pieces]
    descriptor_size, header_size = 52, 24
    start = descriptor_size + header_size + 4 * len(frames)
    places = [start + sum(map(len, frames[:i])) for i in range(len(frames))]

    table = struct.pack(f"<{len(frames)}I", *places)
    header = struct.pack("<HHIIIHHI", level, 0x20, blocks_per_frame, len(pieces[-1]), len(frames), 16,
                         sound.shape[1], rate)
    audio = b"".join(frames)
    checksum = hashlib.md5(audio + header + table).digest()
    descriptor = struct.pack("<4sHHIIIIIII", b"MAC ", VERSION, 0, descriptor_size, header_size, len(table), 0,
                             len(audio), 0, 0) + checksum
    return descriptor + header + table + audio
