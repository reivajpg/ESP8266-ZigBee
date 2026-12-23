"""Radio154 Zigbee end device for ESP8266 (experimental).

Wraps the upstream Radio154 / ZigDevice sources from
ESP8266-ZigBeeV1/ESP8266v1/src in this repository and exposes them as an
ESPHome component. The ESP8266 has a single radio: while this component
owns it for IEEE 802.15.4, Wi-Fi / API / OTA must stay disabled. Home
Assistant sees the device through Zigbee2MQTT or ZHA as an emulated
Xiaomi WSDCGQ01LM (lumi.sensor_ht), not through the ESPHome integration.
"""

import shutil
from pathlib import Path

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import CONF_ID

CODEOWNERS = ["@reivajpg"]
DEPENDENCIES = ["esp8266"]
AUTO_LOAD = ["sensor"]

CONF_TEMPERATURE_SENSOR = "temperature_sensor"
CONF_HUMIDITY_SENSOR = "humidity_sensor"
CONF_POLL_INTERVAL = "poll_interval"
CONF_REPORT_INTERVAL = "report_interval"
CONF_CHANNEL = "channel"
CONF_PAN_ID = "pan_id"
CONF_EXTENDED_PAN_ID = "extended_pan_id"
CONF_AUTO_JOIN = "auto_join"

radio154_zigbee_ns = cg.esphome_ns.namespace("radio154_zigbee")
Radio154ZigbeeComponent = radio154_zigbee_ns.class_(
    "Radio154ZigbeeComponent", cg.Component
)


def _validate_extended_pan_id(value):
    value = cv.string_strict(value).replace(":", "").replace("-", "")
    if len(value) != 16:
        raise cv.Invalid("extended_pan_id must be 16 hex digits")
    try:
        bytes.fromhex(value)
    except ValueError:
        raise cv.Invalid("extended_pan_id must be hexadecimal")
    return value.lower()


CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(Radio154ZigbeeComponent),
        cv.Required(CONF_TEMPERATURE_SENSOR): cv.use_id(sensor.Sensor),
        cv.Optional(CONF_HUMIDITY_SENSOR): cv.use_id(sensor.Sensor),
        cv.Optional(
            CONF_POLL_INTERVAL, default="1s"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(
            CONF_REPORT_INTERVAL, default="60s"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_CHANNEL): cv.int_range(min=11, max=26),
        cv.Optional(CONF_PAN_ID): cv.hex_uint16_t,
        cv.Optional(CONF_EXTENDED_PAN_ID): _validate_extended_pan_id,
        cv.Optional(CONF_AUTO_JOIN, default=False): cv.boolean,
    }
).extend(cv.COMPONENT_SCHEMA)


def _stage_upstream_sources():
    """Copy the upstream Radio154 sources next to this component.

    The sketch sources stay the single source of truth in
    ESP8266-ZigBeeV1/ESP8266v1/src; ESPHome only copies top-level files
    from the component directory into the build, so stage flat copies
    next to this file at codegen time (see .gitignore). Protocol.h is
    deliberately excluded: ESPHome replaces the serial console protocol.
    """
    component_dir = Path(__file__).resolve().parent
    repo_root = component_dir.parents[2]
    upstream = repo_root / "ESP8266-ZigBeeV1" / "ESP8266v1" / "src"
    if not upstream.is_dir():
        raise cv.Invalid(
            f"Upstream Radio154 sources not found at {upstream}. "
            "Use this component from a full checkout/fork of ESP8266-ZigBee."
        )
    for src in upstream.iterdir():
        if src.suffix not in (".h", ".cpp", ".S") or src.name == "Protocol.h":
            continue
        dst = component_dir / src.name
        if src.suffix == ".S":
            shutil.copyfile(src, dst)
            continue
        text = src.read_text()
        if src.suffix == ".h":
            # ESPHome's generated main.cpp includes every header in the
            # component directory. The upstream headers are not
            # self-contained (Boost154.h needs Hardware154.h's register
            # helpers first, etc.), so hide them unless the including
            # translation unit opts in with RADIO154_INTERNAL.
            text = (
                "#ifdef RADIO154_INTERNAL\n" + text + "\n#endif  // RADIO154_INTERNAL\n"
            )
        else:  # .cpp: upstream translation units opt in.
            text = "#define RADIO154_INTERNAL\n" + text
        dst.write_text(text)


async def to_code(config):
    _stage_upstream_sources()

    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    temp = await cg.get_variable(config[CONF_TEMPERATURE_SENSOR])
    cg.add(var.set_temperature_sensor(temp))

    if CONF_HUMIDITY_SENSOR in config:
        hum = await cg.get_variable(config[CONF_HUMIDITY_SENSOR])
        cg.add(var.set_humidity_sensor(hum))

    cg.add(var.set_poll_interval(config[CONF_POLL_INTERVAL].total_milliseconds))
    cg.add(
        var.set_report_interval(config[CONF_REPORT_INTERVAL].total_milliseconds)
    )

    if CONF_CHANNEL in config and CONF_PAN_ID in config and CONF_EXTENDED_PAN_ID in config:
        ext = bytes.fromhex(config[CONF_EXTENDED_PAN_ID])
        cg.add(
            var.set_join_target(
                config[CONF_CHANNEL],
                config[CONF_PAN_ID],
                cg.ArrayInitializer(*ext),
            )
        )
        cg.add(var.set_auto_join(config[CONF_AUTO_JOIN]))
