# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Optional combined camera for AI Thinker ESP32-CAM."""
import esphome.codegen as cg
from esphome.components import binary_sensor
from esphome.components.esp32 import add_idf_component, add_idf_sdkconfig_option
import esphome.config_validation as cv
from esphome.const import CONF_ID, DEVICE_CLASS_MOTION
from esphome.core.entity_helpers import setup_entity

AUTO_LOAD = ["camera", "binary_sensor"]
Camera = cg.esphome_ns.namespace("deltamotion").class_("MotionCamera", cg.Component, cg.EntityBase)


def validate(config):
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
        cv.Optional("threshold", default=4): cv.int_range(min=1, max=784),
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
    add_idf_component(name="espressif/esp32-camera", ref="2.1.7")
    add_idf_sdkconfig_option("CONFIG_SCCB_HARDWARE_I2C_DRIVER_NEW", True)
    add_idf_sdkconfig_option("CONFIG_SCCB_HARDWARE_I2C_DRIVER_LEGACY", False)
    var = cg.new_Pvariable(config[CONF_ID])
    await setup_entity(var, config, "camera")
    await cg.register_component(var, config)
    motion = await binary_sensor.new_binary_sensor(config["motion"])
    cg.add(var.configure(motion, config["idle_interval"].total_milliseconds,
                         config["confirm_interval"].total_milliseconds,
                         config["threshold"], config["draw_boxes"], config["quality"], config["color"]))
