"""On-demand local acoustic loopback for UltimateSensor V2."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import microphone, speaker
from esphome.const import CONF_ID, CONF_MICROPHONE, CONF_SPEAKER

DEPENDENCIES = ["esp32", "microphone", "speaker"]
AcousticTest = cg.esphome_ns.namespace("shs_acoustic").class_("AcousticTest", cg.Component)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(AcousticTest),
    cv.Required(CONF_MICROPHONE): cv.use_id(microphone.Microphone),
    cv.Required(CONF_SPEAKER): cv.use_id(speaker.Speaker),
}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    mic = await cg.get_variable(config[CONF_MICROPHONE])
    output = await cg.get_variable(config[CONF_SPEAKER])
    var = cg.new_Pvariable(config[CONF_ID], mic, output)
    await cg.register_component(var, config)
