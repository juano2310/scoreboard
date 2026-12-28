"""Shared part list for the scoreboard button board (schematic + PCB)."""
import uuid
NS = uuid.UUID('6b7a2c3e-5d1f-4e8a-9b0c-0123456789ab')
def U(name):            # deterministic UUIDs so regenerating keeps links stable
    return str(uuid.uuid5(NS, name))

PROJECT = 'scoreboard_buttons'
ROOT = U('root-sheet')

# ref: (lib_id, value, footprint, extra fields)
PARTS = {
    'U1':  ('Interface_Expansion:PCA9536D', 'PCA9536D', 'Package_SO:SOIC-8_3.9x4.9mm_P1.27mm',
            {'MPN': 'PCA9536D (NXP) or PCA9536DR (TI)'}),
    'C1':  ('Device:C', '100nF', 'Capacitor_SMD:C_0805_2012Metric', {}),
    'SW1': ('Switch:SW_Push', 'Left (12x12x7.3)', 'Button_Switch_THT:SW_PUSH-12mm', {}),
    'SW2': ('Switch:SW_Push', 'Bar left (12x12x7.3)', 'Button_Switch_THT:SW_PUSH-12mm', {}),
    'SW3': ('Switch:SW_Push', 'Bar right (12x12x7.3)', 'Button_Switch_THT:SW_PUSH-12mm', {}),
    'SW4': ('Switch:SW_Push', 'Right (12x12x7.3)', 'Button_Switch_THT:SW_PUSH-12mm', {}),
    'J1':  ('Connector_Generic:Conn_01x04', 'Solder pads (optional)', 'scoreboard:WirePads_1x04_P2.54mm', {}),
    'J2':  ('Connector_Generic_MountingPin:Conn_01x04_MountingPin', 'JST-SH 4P to driver GPIO',
            'Connector_JST:JST_SH_SM04B-SRSS-TB_1x04-1MP_P1.00mm_Horizontal',
            {'MPN': 'JST SM04B-SRSS-TB or any SH1.0 4P side-entry SMD'}),
}
# pin -> net, per part
NETS = {
    'U1': {'1': 'IO0', '2': 'IO1', '3': 'IO2', '4': 'GND', '5': 'IO3', '6': 'SCL', '7': 'SDA', '8': '+3V3'},
    'C1': {'1': '+3V3', '2': 'GND'},
    'SW1': {'1': 'IO0', '2': 'GND'},
    'SW2': {'1': 'IO1', '2': 'GND'},
    'SW3': {'1': 'IO2', '2': 'GND'},
    'SW4': {'1': 'IO3', '2': 'GND'},
    'J1': {'1': 'GND', '2': '+3V3', '3': 'SDA', '4': 'SCL'},
    # same order as the driver board's U8: 1 IO45, 2 IO46, 3 3V3, 4 GND -> pin-1-to-pin-1 cable
    'J2': {'1': 'SDA', '2': 'SCL', '3': '+3V3', '4': 'GND', 'MP': 'GND'},
}
