""""Remotes" page: learn, store and send infrared codes from the browser."""

import gzip
from pathlib import Path

import esphome.codegen as cg
from esphome.components import remote_base, web_server_base
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_RAW_DATA_ID

DEPENDENCIES = ["esp32", "web_server"]
AUTO_LOAD = ["web_server_base", "remote_base"]

ns = cg.esphome_ns.namespace("ir_remotes")
IrRemotes = ns.class_(
    "IrRemotes", cg.Component, remote_base.RemoteReceiverListener
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(IrRemotes),
            cv.GenerateID(CONF_RAW_DATA_ID): cv.declare_id(cg.uint8),
            cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(
                web_server_base.WebServerBase
            ),
            cv.GenerateID(remote_base.CONF_RECEIVER_ID): cv.use_id(
                remote_base.RemoteReceiverBase
            ),
            cv.GenerateID(remote_base.CONF_TRANSMITTER_ID): cv.use_id(
                remote_base.RemoteTransmitterBase
            ),
        }
    ).extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    html = (Path(__file__).parent / "page.html").read_bytes()
    data = gzip.compress(html, 9, mtime=0)
    page = cg.progmem_array(config[CONF_RAW_DATA_ID], list(data))

    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    base = await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    cg.add(var.set_base(base))
    cg.add(var.set_page(page, len(data)))
    cg.add(
        var.set_transmitter(
            await cg.get_variable(config[remote_base.CONF_TRANSMITTER_ID])
        )
    )
    await remote_base.register_listener(var, config)
