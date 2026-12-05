import math
from dataclasses import dataclass

OUTDOOR_CO2 = 420.0


@dataclass
class Period:
    start_h: float
    end_h: float
    people: float = 0
    asleep: bool = False
    ach: float = 0.5
    pm_source_ug_s: float = 0.0


DAY = [
    Period(0.0, 6.5, people=2, asleep=True, ach=0.45),
    Period(6.5, 7.0, people=2, ach=0.6),
    Period(7.0, 8.0, people=2, ach=4.0),
    Period(8.0, 13.0, people=1, ach=0.8),
    Period(13.0, 13.33, people=1, ach=0.8, pm_source_ug_s=2.5),
    Period(13.33, 17.5, people=1, ach=0.8),
    Period(17.5, 19.0, people=0, ach=0.8),
    Period(19.0, 19.75, people=3, ach=1.5, pm_source_ug_s=4.5),
    Period(19.75, 22.5, people=3, ach=1.2),
    Period(22.5, 23.0, people=2, ach=0.6),
    Period(23.0, 24.0, people=2, asleep=True, ach=0.45),
]


class Room:
    def __init__(self, volume_m3=32.0, outdoor_pm25=30.0, schedule=DAY):
        self.volume = volume_m3
        self.outdoor_pm25 = outdoor_pm25
        self.schedule = schedule
        self.co2 = 650.0
        self.pm25 = outdoor_pm25 * 0.45
        self.extra_pm_source = 0.0

    def period(self, t_s):
        h = (t_s / 3600.0) % 24
        for p in self.schedule:
            if p.start_h <= h < p.end_h:
                return p
        return self.schedule[-1]

    def step(self, t_s, dt):
        p = self.period(t_s)
        ach = p.ach / 3600.0
        per_person_l_s = 0.0036 if p.asleep else 0.0052
        gen_ppm_s = p.people * per_person_l_s / (self.volume * 1000.0) * 1e6
        self.co2 += dt * (gen_ppm_s - ach * (self.co2 - OUTDOOR_CO2))
        deposition = 0.25 / 3600.0
        source = (p.pm_source_ug_s + self.extra_pm_source) / self.volume
        self.pm25 += dt * (source + ach * (0.55 * self.outdoor_pm25 - self.pm25) - deposition * self.pm25)

    @property
    def pm(self):
        return (0.72 * self.pm25, self.pm25, 1.35 * self.pm25 + 4)

    def climate(self, t_s):
        h = (t_s / 3600.0) % 24
        temp = 28.5 + 2.2 * math.sin((h - 9) / 24 * 2 * math.pi)
        rh = 68 - 8 * math.sin((h - 9) / 24 * 2 * math.pi)
        return temp, rh
