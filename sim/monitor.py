from dataclasses import dataclass, field

from core import ACT_READ, ACT_SLEEP, ACT_WAKE, RESULT_FAULT, RESULT_OK, Median3, PmsRx, PmsSched, Scale, scd4x_parse, worst
from sensors import PMS5003, SCD41

SCD_INTERVAL_S = 5
SCD_MISSES_BEFORE_FAULT = 3


@dataclass
class Reported:
    co2: float | None = None
    temp: float | None = None
    rh: float | None = None
    pm1: float | None = None
    pm25: float | None = None
    pm10: float | None = None
    air_quality: int = 0
    co2_level: int = 0
    pm25_level: int = 0
    pm10_level: int = 0


@dataclass
class Monitor:
    pm_period_s: int = 300
    continuous: bool = False
    scd: SCD41 = field(default_factory=SCD41)
    pms: PMS5003 = field(default_factory=PMS5003)

    def __post_init__(self):
        self.co2_scale = Scale("AQ_CO2_BOUNDS", 0.05)
        self.pm25_scale = Scale("AQ_PM25_BOUNDS", 0.1)
        self.pm10_scale = Scale("AQ_PM10_BOUNDS", 0.1)
        self.median = Median3()
        self.rx = PmsRx()
        self.sched = PmsSched(self.pm_period_s * 1000, self.continuous, 0)
        self.out = Reported()
        self.scd_misses = 0
        self.scd_glitch = None
        self.scd_unplugged = False
        self.pms_awake_s = 0
        self.pm_faults = 0

    def _refresh(self):
        self.out.co2_level = self.co2_scale.level
        self.out.pm25_level = self.pm25_scale.level
        self.out.pm10_level = self.pm10_scale.level
        self.out.air_quality = worst(self.co2_scale.level, self.pm25_scale.level, self.pm10_scale.level)

    def _scd(self, room, t_s):
        if self.scd_unplugged:
            frame = None
        else:
            temp, rh = room.climate(t_s)
            co2 = self.scd_glitch if self.scd_glitch is not None else room.co2
            self.scd_glitch = None
            frame = self.scd.read(co2, temp, rh)
        rc, m = scd4x_parse(frame) if frame else (-1, None)
        if rc == 0:
            self.scd_misses = 0
            self.out.co2 = self.median.push(m.co2_ppm)
            self.out.temp, self.out.rh = m.temp_c, m.rh
            self.co2_scale.update(self.out.co2)
        else:
            self.scd_misses += 1
            if self.scd_misses == SCD_MISSES_BEFORE_FAULT:
                self.median = Median3()
                self.out.co2 = self.out.temp = self.out.rh = None
                self.co2_scale.update(None)

    def _pms(self, room, now_ms):
        act = self.sched.tick(now_ms)
        if act == ACT_WAKE:
            self.pms.command(0xE4, 1, room.pm)
            self.rx = PmsRx()
        elif act == ACT_SLEEP:
            self.pms.command(0xE4, 0, room.pm)
        elif act == ACT_READ:
            self.pms.command(0xE1, 0, room.pm)
            if self.rx.push(self.pms.command(0xE2, 0, room.pm)):
                self.sched.sample(self.rx, now_ms)
        if self.pms.awake and not self.pms.unplugged:
            self.pms_awake_s += 1
        result, (pm1, pm25, pm10) = self.sched.take()
        if result == RESULT_OK:
            self.out.pm1, self.out.pm25, self.out.pm10 = pm1, pm25, pm10
            self.pm25_scale.update(pm25)
            self.pm10_scale.update(pm10)
        elif result == RESULT_FAULT:
            self.pm_faults += 1
            self.out.pm1 = self.out.pm25 = self.out.pm10 = None
            self.pm25_scale.update(None)
            self.pm10_scale.update(None)

    def step(self, room, t_s):
        if t_s % SCD_INTERVAL_S == 0:
            self._scd(room, t_s)
        self._pms(room, t_s * 1000)
        self._refresh()


def run(room, monitor, hours=24.0, events=None):
    rows = []
    events = events or {}
    for t in range(int(hours * 3600)):
        if t in events:
            events[t](room, monitor)
        room.step(t, 1.0)
        monitor.step(room, t)
        o = monitor.out
        rows.append((t, room.co2, o.co2, room.pm25, o.pm25, o.air_quality, o.co2_level, o.pm25_level, monitor.pms.awake))
    return rows
