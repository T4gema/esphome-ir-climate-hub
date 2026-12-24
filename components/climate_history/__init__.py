"""Temperature and humidity history for the chart on the web page: GET /climate_history/data."""

import esphome.codegen as cg
from esphome.components import sensor, time, web_server_base
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import CONF_HUMIDITY, CONF_ID, CONF_TEMPERATURE, CONF_TIME_ID

DEPENDENCIES = ["esp32", "web_server"]
AUTO_LOAD = ["web_server_base"]

ns = cg.esphome_ns.namespace("climate_history")
ClimateHistory = ns.class_("ClimateHistory", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(ClimateHistory),
        cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(web_server_base.WebServerBase),
        cv.GenerateID(CONF_TIME_ID): cv.use_id(time.RealTimeClock),
        cv.Required(CONF_TEMPERATURE): cv.use_id(sensor.Sensor),
        cv.Required(CONF_HUMIDITY): cv.use_id(sensor.Sensor),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_base(await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])))
    cg.add(var.set_clock(await cg.get_variable(config[CONF_TIME_ID])))
    cg.add(var.set_temperature(await cg.get_variable(config[CONF_TEMPERATURE])))
    cg.add(var.set_humidity(await cg.get_variable(config[CONF_HUMIDITY])))
