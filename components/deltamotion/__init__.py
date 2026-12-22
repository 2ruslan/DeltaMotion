# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Optional combined camera for parallel ESP32 and ESP32-S3 cameras."""
import esphome.codegen as cg
from esphome import pins
from esphome.components.esp32 import get_esp32_variant
from esphome.components.esp32.const import VARIANT_ESP32, VARIANT_ESP32S3
from esphome.components import binary_sensor
from esphome.components.esp32 import add_idf_component, add_idf_sdkconfig_option
import esphome.config_validation as cv
from esphome.const import CONF_ID, DEVICE_CLASS_MOTION
from esphome.core.entity_helpers import setup_entity

AUTO_LOAD = ["camera", "binary_sensor"]
Camera = cg.esphome_ns.namespace("deltamotion").class_("MotionCamera", cg.Component, cg.EntityBase)


def validate_zone(zone):
    if zone["x"] + zone["width"] > 28 or zone["y"] + zone["height"] > 28:
        raise cv.Invalid("Exclusion exceeds the 28x28 grid")
    return zone


ZONE_OPTIONS = {
    cv.GenerateID("exclusion_mask_id"): cv.declare_id(cg.uint8),
    cv.Optional("exclude_zones", default=[]): cv.ensure_list(cv.All(cv.Schema({
        cv.Required("x"): cv.int_range(min=0, max=27),
        cv.Required("y"): cv.int_range(min=0, max=27),
        cv.Required("width"): cv.int_range(min=1, max=28),
        cv.Required("height"): cv.int_range(min=1, max=28),
    }), validate_zone)),
}


def configure_zones(var, config):
    if not config["exclude_zones"]:
        return
    mask = [0] * 98
    for zone in config["exclude_zones"]:
        for row in range(zone["y"], zone["y"] + zone["height"]):
            for col in range(zone["x"], zone["x"] + zone["width"]):
                i = row * 28 + col
                mask[i >> 3] |= 1 << (i & 7)
    cg.add(var.set_excluded(cg.static_const_array(config["exclusion_mask_id"], mask)))


AI_THINKER = {
    "data_pins": [5, 18, 19, 21, 36, 39, 34, 35],
    "vsync": 25, "href": 23, "pclk": 22,
    "xclk": 0, "sda": 26, "scl": 27, "power_down": 32,
}

CAMERA_PINS = cv.Schema({
    cv.Required("data_pins"): cv.All(
        [pins.internal_gpio_input_pin_number], cv.Length(min=8, max=8)
    ),
    **{cv.Required(k): pins.internal_gpio_input_pin_number for k in ("vsync", "href", "pclk")},
    **{cv.Required(k): pins.internal_gpio_output_pin_number for k in ("xclk", "sda", "scl")},
    **{cv.Optional(k): pins.internal_gpio_output_pin_number for k in ("power_down", "reset")},
})


def validate(config):
    variant = get_esp32_variant()
    if variant not in (VARIANT_ESP32, VARIANT_ESP32S3):
        raise cv.Invalid("DeltaMotion preview requires ESP32 or ESP32-S3")
    if "camera_pins" not in config:
        if variant != VARIANT_ESP32:
            raise cv.Invalid("Set camera_pins for your ESP32-S3 board")
        config["camera_pins"] = CAMERA_PINS(AI_THINKER)
    mapping = config["camera_pins"]
    numbers = mapping["data_pins"] + [v for k, v in mapping.items() if k != "data_pins"]
    if len(set(numbers)) != len(numbers):
        raise cv.Invalid("Each camera GPIO must be unique", path=["camera_pins"])
    if config["confirm_interval"] > config["idle_interval"]:
        raise cv.Invalid("confirm_interval must not exceed idle_interval")
    return config


def interval(value):
    duration = cv.positive_time_period_milliseconds(value)
    if not 100 <= duration.total_milliseconds <= 2000:
        raise cv.Invalid("Use an interval between 100ms and 2s")
    return duration


CONFIG_SCHEMA = cv.All(
    cv.ENTITY_BASE_SCHEMA.extend({
        cv.GenerateID(): cv.declare_id(Camera),
        cv.Required("motion"): binary_sensor.binary_sensor_schema(device_class=DEVICE_CLASS_MOTION),
        cv.Optional("idle_interval", default="400ms"): interval,
        cv.Optional("confirm_interval", default="100ms"): interval,
        **ZONE_OPTIONS,
        cv.Optional("threshold", default=4): cv.int_range(min=1, max=784),
        cv.Optional("camera_pins"): CAMERA_PINS,
        cv.Optional("color", default=False): cv.boolean,
        cv.Optional("draw_boxes", default=True): cv.boolean,
        cv.Optional("quality", default=70): cv.int_range(min=30, max=90),
    }).extend(cv.COMPONENT_SCHEMA),
    cv.only_on_esp32, cv.requires_component("psram"),
    validate,
)


def final_validate(config):
    from esphome.core import CORE
    if "esp32_camera" in CORE.loaded_integrations:
        raise cv.Invalid("Combined DeltaMotion owns the camera. Remove esp32_camera.")
    return config


FINAL_VALIDATE_SCHEMA = final_validate


async def to_code(config):
    cg.add_define("USE_CAMERA")
    cg.add_define("USE_DM_PREVIEW")
    mapping = config["camera_pins"]
    for i, number in enumerate(mapping["data_pins"]):
        cg.add_define(f"DM_PIN_D{i}", number)
    for key in ("vsync", "href", "pclk", "xclk", "sda", "scl", "power_down", "reset"):
        cg.add_define(f"DM_PIN_{key.upper()}", mapping.get(key, -1))
    add_idf_component(name="espressif/esp32-camera", ref="2.1.7")
    add_idf_sdkconfig_option("CONFIG_SCCB_HARDWARE_I2C_DRIVER_NEW", True)
    add_idf_sdkconfig_option("CONFIG_SCCB_HARDWARE_I2C_DRIVER_LEGACY", False)
    var = cg.new_Pvariable(config[CONF_ID])
    await setup_entity(var, config, "camera")
    await cg.register_component(var, config)
    motion = await binary_sensor.new_binary_sensor(config["motion"])
    configure_zones(var, config)
    cg.add(var.configure(motion, config["idle_interval"].total_milliseconds,
                         config["confirm_interval"].total_milliseconds,
                         config["threshold"], config["draw_boxes"], config["quality"], config["color"]))
