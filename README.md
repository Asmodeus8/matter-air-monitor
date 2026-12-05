# Matter air monitor

[![ci](https://github.com/Asmodeus8/matter-air-monitor/actions/workflows/ci.yml/badge.svg)](https://github.com/Asmodeus8/matter-air-monitor/actions/workflows/ci.yml)

ESP32-C6 firmware for an indoor air-quality monitor that joins any Matter smart home: Apple Home, Google Home, Home Assistant or SmartThings, over Wi-Fi 6 or Thread.

It measures CO₂, temperature and humidity with a Sensirion SCD41, and PM1, PM2.5 and PM10 with a Plantower PMS5003. It publishes them as the standard Matter **Air Quality Sensor** device type, with an overall air-quality rating that home automations can act on, for example turning on an extractor fan or opening a window actuator. An RGB LED on the board shows the same rating.

![A simulated day](docs/simulated-day.png)

*From the simulation suite: the firmware's own drivers and classifier, fed byte-accurate SCD41 and PMS5003 output through a day in a small bedroom. CO₂ climbs overnight with the door closed, clears when the windows open, and frying spikes the particulates.*

## What it does

| | |
|---|---|
| **CO₂** | SCD41 periodic mode every 5 s. Temperature offset and altitude compensation are configured at boot, every word is CRC-checked, and a 3-sample median removes single bad readings. After 15 s of silence the sensor is reported as unavailable and re-initialised. |
| **Particulates** | PMS5003 in passive mode with a duty cycle: it wakes, warms up for 30 s, averages 10 readings over 10 s, then sleeps, every 5 min by default. The fan and laser run about 13 % of the time, which greatly stretches their working life. Frames are checksum-checked and resynchronised after line noise. A silent sensor is reported as unavailable. |
| **Rating** | CO₂, PM2.5 and PM10 are each graded on Matter's six-level scale, and the overall rating is the worst of the three. PM2.5 bands follow the 2024 US EPA breakpoints (9 / 35.4 / 55.4 / 125.4 / 225.4 µg/m³). CO₂ bands are 800 / 1000 / 1400 / 2000 / 5000 ppm. A rating goes up immediately but only drops once the value is clearly below the boundary (5 % for CO₂, 10 % for particulates), so it doesn't flicker when the reading sits on a boundary. |
| **Matter** | Commissioned over BLE. Endpoint 1 is an Air Quality Sensor with these clusters: Air Quality, CO₂ / PM1 / PM2.5 / PM10 Concentration Measurement (numeric value plus low / medium / high / critical level), Temperature Measurement, Relative Humidity Measurement and Identify. When a sensor stops answering, its values become null instead of stale. OTA updates come from any Matter OTA provider. |
| **On the device** | The RGB LED shows the rating from green to purple and flashes white when a controller asks it to identify itself. Holding the BOOT button for 5 s does a factory reset. |

## How it's built

```
components/airq   portable C11: scd4x.c · pms5003.c · airq.c · pms_sched.c  (no ESP-IDF or OS calls)
firmware/         ESP-IDF v6 + esp-matter 1.6 app: Matter data model, I²C and UART tasks, LED, reset button
sim/              room model (CO₂ and particle mass balance), SCD41 and PMS5003 byte emulators
test/unit         Unity tests for the core, run with ASan + UBSan
test/sim          system tests: a full day and fault scenarios through the real core
tools/            renders the chart above
```

The sensor protocols, classification and duty-cycle scheduling all live in `airq`, which takes time as an argument. The firmware is a thin layer: one task reads the SCD41, one drives the PMS5003 scheduler, and both hand their results to the Matter thread, which owns all of the classification state and attribute updates. So there are no locks around the data model.

![Wiring](docs/wiring.svg)

## Tests

**26 unit tests** (`make -C test/unit test`, built with `-Wall -Wextra -Werror -Wconversion` and AddressSanitizer + UBSan):

- SCD41: the CRC-8 example from the datasheet, exact command bytes, temperature-offset encoding, parsing the datasheet's example measurement, bad CRC, the zero-CO₂ "not ready" reading, data-ready bits
- PMS5003: exact command bytes from the datasheet, frame parsing, bad checksum, wrong length, impossible values, resync through garbage and a corrupted frame, a fake start sequence inside noise
- Rating: every PM2.5 and CO₂ breakpoint, rising immediately, falling with hysteresis, no flapping around a boundary over 200 noisy samples, big drops skipping levels, unknown and recovery, the overall worst-of rating, the median filter
- Scheduler: exact wake / read / sleep timing, window averaging, a silent sensor as a fault, samples outside the window ignored, continuous mode, 32-bit millisecond counter wraparound

**11 system tests** (`pytest test/sim`) build the core as a shared library and run a whole day second by second. The room model is a mass balance: CO₂ from the people in it (asleep or awake), particles from cooking, outdoor air mixed in at the ventilation rate, and particle deposition. The sensor emulators turn the true values into the exact bytes the SCD41 and PMS5003 send, with realistic noise, and the core parses them as the firmware does.

| Scenario | Checks |
|---|---|
| Closed bedroom overnight | CO₂ passes 1600 ppm, the reading stays within 120 ppm of the room, the rating reaches poor |
| Windows opened | the CO₂ rating drops to fair within 30 min |
| Dinner smoke | flagged poor within one measurement cycle of crossing the line, peaks at very poor or worse |
| Particulate accuracy | the reported PM2.5 is within 15 % of the room at four times of day |
| Sensor life | the PMS5003 is awake 10–18 % of the day |
| Stability | fewer than 30 rating changes across the whole day |
| Climate | temperature and humidity match the room |
| CO₂ glitch | a single 9000 ppm reading doesn't change the rating |
| Sensors unplugged | values go null and the rating unknown, then both recover when they're reconnected |
| Continuous mode | the PMS5003 never sleeps and still reports |

CI runs both suites and builds the firmware for the ESP32-C6 twice: once for Matter over Wi-Fi and once for Matter over Thread. It uploads the flashable binaries.

## Build, flash and commission

With [esp-matter](https://github.com/espressif/esp-matter) 1.6 set up (or the `espressif/esp-matter` Docker image):

```sh
cd firmware
idf.py set-target esp32c6
idf.py menuconfig                  # Air monitor: pins, PM period, temperature offset, altitude
idf.py build flash monitor
```

For Matter over Thread, build with `-DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.thread"` and use a Thread border router, such as a HomePod mini, a Nest Hub or an OpenThread border router.

Development builds use the Matter test setup code `20202021`, discriminator `3840`:

```sh
chip-tool pairing ble-wifi 1 <ssid> <password> 20202021 3840
chip-tool airquality read air-quality 1 1
chip-tool carbondioxideconcentrationmeasurement read measured-value 1 1
```

Run the tests locally:

```sh
make -C test/unit test
make -C test/unit lib && pip install -r sim/requirements.txt && pytest test/sim
python tools/plot_day.py
```

## License

MIT
