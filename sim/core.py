import ctypes
import math
import os
from pathlib import Path

LIB = Path(os.environ.get("AIRQ_LIB", Path(__file__).resolve().parents[1] / "test/unit/build/libairq.so"))
_c = ctypes.CDLL(str(LIB))

_c.aq_scale_init.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_float]
_c.aq_scale_update.argtypes = [ctypes.c_void_p, ctypes.c_float]
_c.aq_scale_update.restype = ctypes.c_int
_c.aq_worst.argtypes = [ctypes.c_int, ctypes.c_int]
_c.aq_worst.restype = ctypes.c_int
_c.aq_conc_level.argtypes = [ctypes.c_int]
_c.aq_conc_level.restype = ctypes.c_int
_c.median3_push.argtypes = [ctypes.c_void_p, ctypes.c_float]
_c.median3_push.restype = ctypes.c_float
_c.scd4x_crc.argtypes = [ctypes.c_char_p, ctypes.c_size_t]
_c.scd4x_crc.restype = ctypes.c_uint8
_c.scd4x_parse_measurement.argtypes = [ctypes.c_char_p, ctypes.c_void_p]
_c.scd4x_parse_measurement.restype = ctypes.c_int
_c.pms_rx_reset.argtypes = [ctypes.c_void_p]
_c.pms_rx_push.argtypes = [ctypes.c_void_p, ctypes.c_uint8, ctypes.c_void_p]
_c.pms_rx_push.restype = ctypes.c_bool
_c.pms_sched_init.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_bool, ctypes.c_uint32]
_c.pms_sched_tick.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
_c.pms_sched_tick.restype = ctypes.c_int
_c.pms_sched_sample.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32]
_c.pms_sched_take.argtypes = [ctypes.c_void_p] + [ctypes.POINTER(ctypes.c_float)] * 3
_c.pms_sched_take.restype = ctypes.c_int

LEVELS = ["unknown", "good", "fair", "moderate", "poor", "very poor", "extremely poor"]
ACT_NONE, ACT_WAKE, ACT_SLEEP, ACT_READ = range(4)
RESULT_NONE, RESULT_OK, RESULT_FAULT = range(3)


class SCD4xMeasurement(ctypes.Structure):
    _fields_ = [("co2_ppm", ctypes.c_uint16), ("temp_c", ctypes.c_float), ("rh", ctypes.c_float)]


def _bounds(name):
    return (ctypes.c_float * 5).in_dll(_c, name)


class Scale:
    def __init__(self, bounds_name, hysteresis):
        self._buf = ctypes.create_string_buffer(64)
        _c.aq_scale_init(self._buf, _bounds(bounds_name), hysteresis)
        self.level = 0

    def update(self, value):
        self.level = _c.aq_scale_update(self._buf, math.nan if value is None else value)
        return self.level


class Median3:
    def __init__(self):
        self._buf = ctypes.create_string_buffer(32)

    def push(self, v):
        return _c.median3_push(self._buf, v)


class PmsRx:
    def __init__(self):
        self._buf = ctypes.create_string_buffer(64)
        self.sample = ctypes.create_string_buffer(32)
        _c.pms_rx_reset(self._buf)

    def push(self, data):
        got = False
        for b in data:
            got |= _c.pms_rx_push(self._buf, b, self.sample)
        return got


class PmsSched:
    def __init__(self, period_ms, continuous, now_ms):
        self._buf = ctypes.create_string_buffer(128)
        _c.pms_sched_init(self._buf, period_ms, continuous, now_ms)

    def tick(self, now_ms):
        return _c.pms_sched_tick(self._buf, now_ms)

    def sample(self, rx, now_ms):
        _c.pms_sched_sample(self._buf, rx.sample, now_ms)

    def take(self):
        v = [ctypes.c_float() for _ in range(3)]
        r = _c.pms_sched_take(self._buf, *[ctypes.byref(x) for x in v])
        return r, tuple(x.value for x in v)


def scd4x_crc(data):
    return _c.scd4x_crc(bytes(data), len(data))


def scd4x_parse(frame):
    m = SCD4xMeasurement()
    rc = _c.scd4x_parse_measurement(bytes(frame), ctypes.byref(m))
    return rc, m


def worst(*levels):
    out = 0
    for level in levels:
        out = _c.aq_worst(out, level)
    return out


def conc_level(level):
    return _c.aq_conc_level(level)
