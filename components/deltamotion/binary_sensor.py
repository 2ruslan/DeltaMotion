# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import esphome.codegen as cg
from esphome.components import binary_sensor, esp32_camera
import esphome.config_validation as cv
from esphome.const import DEVICE_CLASS_MOTION
import esphome.final_validate as fv

from . import ZONE_OPTIONS, configure_zones

DEPENDENCIES = ["esp32_camera"]
DeltaMotion = cg.esphome_ns.namespace("deltamotion").class_(
    "DeltaMotion", binary_sensor.BinarySensor, cg.Component
)


def interval(value):
    duration = cv.positive_time_period_milliseconds(value)
    if not 20 <= duration.total_milliseconds <= 60000:
        raise cv.Invalid("Interval must be between 20ms and 60s")
    return duration


CONFIG_SCHEMA = binary_sensor.binary_sensor_schema(
    DeltaMotion, device_class=DEVICE_CLASS_MOTION
).extend({
    cv.Required("camera_id"): cv.use_id(esp32_camera.ESP32Camera),
    cv.Optional("idle_interval", default="400ms"): interval,
    cv.Optional("confirm_interval", default="100ms"): interval,
    **ZONE_OPTIONS,
    cv.Optional("threshold", default=4): cv.int_range(min=1, max=784),
}).extend(cv.COMPONENT_SCHEMA)


def validate_camera(config):
    cam = fv.get_declaring_config(config["camera_id"])
    if not cam.get("internal", False):
        raise cv.Invalid("Set internal: true on esp32_camera to keep raw frames off the API")
    if cam["pixel_format"] != "GRAYSCALE" or cam["jpeg_quality"] != 0:
        raise cv.Invalid("DeltaMotion requires pixel_format: grayscale and jpeg_quality: 0")
    if config["confirm_interval"] > config["idle_interval"]:
        raise cv.Invalid("confirm_interval must not exceed idle_interval")
    if cam["max_framerate"] < 1:
        raise cv.Invalid("Camera max_framerate must be at least 1 fps")
    if cam["max_framerate"] * config["confirm_interval"].total_milliseconds < 999.99:
        raise cv.Invalid("Increase camera max_framerate or confirm_interval")
    return config


FINAL_VALIDATE_SCHEMA = validate_camera


async def to_code(config):
    camera = await cg.get_variable(config["camera_id"])
    var = await binary_sensor.new_binary_sensor(config)
    await cg.register_component(var, config)
    configure_zones(var, config)
    cg.add(var.configure(camera, config["idle_interval"].total_milliseconds,
                         config["confirm_interval"].total_milliseconds, config["threshold"]))
