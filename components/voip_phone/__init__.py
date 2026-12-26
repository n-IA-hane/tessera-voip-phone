# From https://github.com/n-IA-hane/tessera-voip-phone
# If my work has helped you, please consider a donation.
# Your support helps me maintain this project and build new ones.
# https://github.com/sponsors/n-IA-hane

"""VoIP phone: the ESPHome side. The SIP phone itself is the voip_stack component of plugin.yaml; this component
draws it (contacts on a tile and a card, a call in a popup, the line in the top bar), takes the taps and rings.
register_plugin() reads the id, version, tile memory and the screen's texts from the manifest and translations/."""
from pathlib import Path

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import font, ldap_directory, smart_display, speaker, voip_stack
from esphome.const import CONF_ID

DEPENDENCIES = ["font", "ldap_directory", "smart_display", "voip_stack"]

CONF_DIRECTORY = "directory"
CONF_ICONS = "icons"
CONF_PHONE = "phone"
CONF_SPEAKER = "speaker"
RING = Path(__file__).parent / "sounds" / "ring.wav"

voip_phone_ns = cg.esphome_ns.namespace("voip_phone")
VoipPhone = voip_phone_ns.class_("VoipPhone", cg.Component)


def check_sounds(config):
    smart_display.read_sound(RING)
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(VoipPhone),
            cv.Required(CONF_PHONE): cv.use_id(voip_stack.VoipStack),
            cv.Required(CONF_DIRECTORY): cv.use_id(ldap_directory.LdapDirectory),
            cv.Required(CONF_ICONS): cv.use_id(font.Font),
            cv.Required(CONF_SPEAKER): cv.use_id(speaker.Speaker),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    check_sounds,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)
    cg.add(var.set_phone(await cg.get_variable(config[CONF_PHONE])))
    cg.add(var.set_directory(await cg.get_variable(config[CONF_DIRECTORY])))
    cg.add(var.set_icons(await cg.get_variable(config[CONF_ICONS])))
    cg.add(var.set_speaker(await cg.get_variable(config[CONF_SPEAKER])))
    cg.add(var.set_ring_sound(smart_display.sound(config[CONF_ID], "ring", RING)))
