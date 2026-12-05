import pytest

from core import LEVELS, RESULT_FAULT
from monitor import Monitor, run
from room import Room

GOOD, FAIR, MODERATE, POOR, VERY_POOR, EXTREMELY_POOR = range(1, 7)


def at(rows, hour):
    return rows[int(hour * 3600)]


@pytest.fixture(scope="module")
def day():
    return run(Room(), Monitor())


def test_closed_bedroom_overnight_is_reported_as_poor_air(day):
    t, co2, reported_co2, _, _, aq, co2_level, _, _ = at(day, 6.4)
    assert co2 > 1600
    assert abs(reported_co2 - co2) < 120
    assert co2_level >= POOR
    assert aq >= POOR


def test_opening_the_windows_brings_it_back_to_good(day):
    cleared = next(r[0] for r in day[int(7 * 3600):] if r[6] <= FAIR)
    assert cleared - 7 * 3600 < 30 * 60
    assert at(day, 7.9)[1] < 800


def test_dinner_smoke_is_caught_within_one_measurement_cycle(day):
    crossed = next(r[0] for r in day[int(19 * 3600):] if r[3] > 55.5)
    flagged = next(r[0] for r in day[crossed:] if r[7] >= POOR)
    assert flagged - crossed <= 300 + 40
    peak_level = max(r[7] for r in day[int(19 * 3600):int(21 * 3600)])
    assert peak_level >= VERY_POOR


def test_reported_pm_tracks_the_room(day):
    for hour in (3, 10, 15, 22):
        _, _, _, pm, reported, *_ = at(day, hour)
        assert reported is not None
        assert abs(reported - pm) < 0.15 * pm + 3


def test_particulate_sensor_sleeps_most_of_the_day(day):
    awake = sum(1 for r in day if r[8]) / len(day)
    assert 0.10 < awake < 0.18


def test_level_does_not_flap(day):
    changes = sum(1 for a, b in zip(day, day[1:]) if a[5] != b[5])
    assert changes < 30


def test_temperature_and_humidity_are_reported():
    room, m = Room(), Monitor()
    run(room, m, hours=0.05)
    temp, rh = room.climate(179)
    assert m.out.temp == pytest.approx(temp, abs=0.5)
    assert m.out.rh == pytest.approx(rh, abs=2)


def test_a_single_bad_co2_reading_is_ignored():
    room, m = Room(), Monitor()
    levels = run(room, m, hours=0.2, events={600: lambda r, mon: setattr(mon, "scd_glitch", 9000)})
    assert max(r[6] for r in levels[300:]) <= FAIR
    assert max(r[2] for r in levels[300:]) < 1000


def test_unplugged_sensors_report_unknown_then_recover():
    room, m = Room(), Monitor()

    def unplug(r, mon):
        mon.pms.unplugged = True
        mon.scd_unplugged = True

    def replug(r, mon):
        mon.pms.unplugged = False
        mon.scd_unplugged = False

    rows = run(room, m, hours=1.0, events={600: unplug, 1800: replug})
    assert rows[599][5] != 0
    assert rows[700][2] is None
    assert rows[1500][4] is None
    assert rows[1500][5] == 0
    assert m.pm_faults >= 1
    assert rows[-1][2] is not None and rows[-1][4] is not None
    assert rows[-1][5] != 0


def test_continuous_mode_reports_every_cycle():
    room, m = Room(), Monitor(pm_period_s=60, continuous=True)
    rows = run(room, m, hours=0.5)
    assert all(r[8] for r in rows)
    assert rows[-1][4] is not None


def test_names():
    assert LEVELS[VERY_POOR] == "very poor"
    assert RESULT_FAULT == 2
