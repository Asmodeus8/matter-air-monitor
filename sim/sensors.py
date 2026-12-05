import random

from core import scd4x_crc


def _word(v):
    w = [(v >> 8) & 0xFF, v & 0xFF]
    return w + [scd4x_crc(w)]


def scd41_frame(co2_ppm, temp_c, rh):
    co2 = max(0, min(40000, round(co2_ppm)))
    t = max(0, min(65535, round((temp_c + 45) * 65535 / 175)))
    h = max(0, min(65535, round(rh * 65535 / 100)))
    return bytes(_word(co2) + _word(t) + _word(h))


def pms_frame(pm1, pm25, pm10):
    pm1, pm25, pm10 = (max(0, min(999, round(v))) for v in (pm1, pm25, pm10))
    pm1 = min(pm1, pm25)
    pm10 = max(pm10, pm25)
    words = [pm1, pm25, pm10, pm1, pm25, pm10, pm25 * 60, pm25 * 18, pm25 * 4, pm25, pm10 // 4, pm10 // 10, 0]
    f = [0x42, 0x4D, 0, 28]
    for w in words:
        f += [(w >> 8) & 0xFF, w & 0xFF]
    s = sum(f) & 0xFFFF
    return bytes(f + [s >> 8, s & 0xFF])


class SCD41:
    def __init__(self, seed=1):
        self.rng = random.Random(seed)

    def read(self, co2, temp_c, rh):
        noise = self.rng.gauss(0, 6 + 0.006 * co2)
        return scd41_frame(co2 + noise, temp_c + self.rng.gauss(0, 0.1), rh + self.rng.gauss(0, 0.5))


class PMS5003:
    def __init__(self, seed=2):
        self.rng = random.Random(seed)
        self.awake = True
        self.unplugged = False

    def command(self, cmd, data, pm):
        if self.unplugged:
            return b""
        if cmd == 0xE4:
            self.awake = bool(data)
            return b""
        if cmd == 0xE2 and self.awake:
            pm1, pm25, pm10 = (max(0.0, v * (1 + self.rng.gauss(0, 0.08)) + self.rng.gauss(0, 1)) for v in pm)
            return pms_frame(pm1, pm25, pm10)
        return b""
