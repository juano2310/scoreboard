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
    # the driver board pulls IO45 and IO46 down with 10 k each (its R59 and R60): these win against them,
    # 2.7 V on a free line, and still leave room for a second pair on the ESP32-C6
    'R1':  ('Device:R', '2.2k', 'Resistor_SMD:R_0805_2012Metric', {}),
    'R2':  ('Device:R', '2.2k', 'Resistor_SMD:R_0805_2012Metric', {}),
    'SW1': ('Switch:SW_Push', 'Left (12x12x7.3)', 'Button_Switch_THT:SW_PUSH-12mm', {}),
    'SW2': ('Switch:SW_Push', 'Bar left (12x12x7.3)', 'Button_Switch_THT:SW_PUSH-12mm', {}),
    'SW3': ('Switch:SW_Push', 'Bar right (12x12x7.3)', 'Button_Switch_THT:SW_PUSH-12mm', {}),
    'SW4': ('Switch:SW_Push', 'Right (12x12x7.3)', 'Button_Switch_THT:SW_PUSH-12mm', {}),
    'J1':  ('Connector_Generic:Conn_01x04', 'Driver board', 'scoreboard:PinHeader_1x04_P2.54mm_Side', {}),
    'J2':  ('Connector_Generic:Conn_01x04', 'ESP32-C6', 'scoreboard:PinHeader_1x04_P2.54mm_Side', {}),
}
# pin -> net, per part
NETS = {
    'U1': {'1': 'IO0', '2': 'IO1', '3': 'IO2', '4': 'GND', '5': 'IO3', '6': 'SCL', '7': 'SDA', '8': '+3V3'},
    'C1': {'1': '+3V3', '2': 'GND'},
    'R1': {'1': '+3V3', '2': 'SCL'},
    'R2': {'1': '+3V3', '2': 'SDA'},
    'SW1': {'1': 'IO0', '2': 'GND'},
    'SW2': {'1': 'IO1', '2': 'GND'},
    'SW3': {'1': 'IO2', '2': 'GND'},
    'SW4': {'1': 'IO3', '2': 'GND'},
    # one bus on two headers, so either board goes on either one. SCL SDA 3V3 GND is also the order of
    # the driver board's connector (IO45, IO46, 3V3, GND) and of the pins 19, 20, 3V3, GND on the ESP32-C6.
    # The two face away from each other, which is why the numbers run the other way on J1.
    'J1': {'1': 'SCL', '2': 'SDA', '3': '+3V3', '4': 'GND'},
    'J2': {'1': 'GND', '2': '+3V3', '3': 'SDA', '4': 'SCL'},
}
