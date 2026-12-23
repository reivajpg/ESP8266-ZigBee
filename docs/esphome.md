# Radio154 as an ESPHome external component (experimental)

Goal: let ESPHome own the sensor logic (template, BME280, SHT3x, DHT...)
while Radio154 owns the radio, so an ESP8266 NodeMCU/D1 mini can report
to Zigbee2MQTT or ZHA as an emulated Xiaomi WSDCGQ01LM
(`lumi.sensor_ht`) with no extra 802.15.4 hardware.

Example: [`examples/esphome-virtual-temp.yaml`](../examples/esphome-virtual-temp.yaml)
compiles a virtual temperature/humidity sensor and reports it over
Zigbee every 60 s, polling the parent every 1 s.

## How it fits together

- `esphome/components/radio154_zigbee/` is a normal ESPHome external
  component. Its Python codegen stages the upstream sources from
  `ESP8266-ZigBeeV1/ESP8266v1/src` (except `Protocol.h`, the serial
  console protocol ESPHome replaces) next to the component, so the
  sketch sources stay the single source of truth.
- The C++ wrapper calls `Radio154::begin()` / `ZigDevice::begin()` in
  `setup()`, subscribes to the configured temperature/humidity sensors,
  polls the parent on an interval and sends reports with
  `ZigDevice::setReadings()` + `ZigDevice::reportReadings()`.
- Pairing is triggered by `join()` (example: FLASH button short press,
  or `auto_join: true` for one boot) with `channel`, `pan_id` and
  `extended_pan_id` from the YAML. Long press calls `forget()`.

## Hard constraints

- **No Wi-Fi / API / OTA.** One radio: while Radio154 speaks 802.15.4,
  ESPHome networking cannot run. Flash over USB; Home Assistant sees the
  device through Zigbee2MQTT/ZHA, not the ESPHome integration.
- **Build settings are mandatory**: `board_build.f_cpu: 160000000L`,
  `-DPIO_FRAMEWORK_ARDUINO_MMU_CACHE16_IRAM48` and
  `board_build.ldscript: eagle.flash.4m2m.ld`. The upstream credential
  journal checks the 4M2M linker symbols and refuses other layouts.
  ESPHome's recommended ESP8266 framework is Arduino core 3.1.2, the
  same version the sketch targets.
- **320 MHz clock lab**: join/poll/report use the upstream experimental
  overclock windows. Same warnings as the sketch README apply; use a
  dedicated test board.
- **Blocking calls**: upstream join/poll/report are synchronous. Join
  can block the ESPHome loop for tens of seconds; poll/report block for
  milliseconds to seconds. Watchdog and loop-timing warnings are
  expected during pairing.
- **Sleepy end device**: the parent forgets the child after ~4 minutes
  without polling, so `poll_interval` must stay well below that. Deep
  sleep is not supported by this design yet.
- **Identity**: reports use the emulated Xiaomi profile (temperature
  `0x0402`, humidity `0x0405`, battery via Basic `0xFF01`). Generic
  cluster mapping for arbitrary ESPHome entities is future work.

## Status

Compile-verified in CI (`.github/workflows/esphome.yml`) is the first
milestone. Hardware verification still needs: flash the example, open
permit join on the coordinator, press FLASH, confirm the interview in
Zigbee2MQTT and watch the virtual values change in *Exposes*.
