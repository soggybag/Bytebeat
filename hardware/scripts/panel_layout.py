"""Bytebeat panel geometry for the KiCad boards (main board and front panel).
The positions come from tools/make_panel.py (the single source of truth, shared with the VCV panel).
Panel coordinates: mm from the panel's top-left corner; KiCad coordinates = panel + ORIGIN."""
import importlib.util, os

_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
_spec = importlib.util.spec_from_file_location('make_panel', os.path.join(_ROOT, 'tools', 'make_panel.py'))
mp = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(mp)

ORIGIN = (100.0, 50.0)                  # where panel (0, 0) sits on the KiCad page
PANEL_W, PANEL_H = mp.HW_PANEL_W, mp.H  # Doepfer 12 HP: 60.6 x 128.5
HOLES_X, HOLES_Y = mp.HW_HOLES_X, mp.HW_HOLES_Y
RAIL = 10.0                             # rail zones, top and bottom
BOARD = (1.4, 10.5, 59.2, 118.0)        # PCB outline in panel coords: 57.8 x 107.5, inside the rail zones
FPLIB = '/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints/'

REF = {  # make_panel C++ name -> (schematic ref, footprint kind)
    'Algo': ('RV1', 'pot'), 'Pitch': ('RV2', 'pot'), 'Spread': ('RV3', 'pot'), 'A': ('RV4', 'pot'),
    'B': ('RV5', 'pot'), 'C': ('RV6', 'pot'), 'FxTime': ('RV7', 'pot'), 'FxAmount': ('RV8', 'pot'),
    'Algo8': ('D_LED1', 'led'), 'Algo4': ('D_LED2', 'led'), 'Algo2': ('D_LED3', 'led'), 'Algo1': ('D_LED4', 'led'),
    'FxDelay': ('D_LED5', 'led'), 'FxXmod': ('D_LED6', 'led'), 'FxCrush': ('D_LED7', 'led'), 'Status': ('D_LED8', 'led3'),
    'Fx': ('SW1', 'button'), 'Link': ('SW2', 'button'), 'Edit': ('SW3', 'button'),
    'AlgoCv': ('J1', 'jack'), 'ACv': ('J2', 'jack'), 'BCv': ('J3', 'jack'), 'CCv': ('J4', 'jack'),
    'PitchCv': ('J5', 'jack'), 'SpreadCv': ('J6', 'jack'), 'TimeCv': ('J7', 'jack'), 'FxCv': ('J8', 'jack'),
    'Reset': ('J9', 'jack'), 'Clock': ('J10', 'jack'), 'OutA': ('J11', 'jack'), 'OutB': ('J12', 'jack'),
}
LED_LABEL = {'Algo8': 'ALGO 8', 'Algo4': 'ALGO 4', 'Algo2': 'ALGO 2', 'Algo1': 'ALGO 1', 'Status': 'STATUS'}
PARTS = []   # ref, kind, label, panel x, panel y
for kind, name, x, y, label in mp.ITEMS:
    ref, fk = REF[name]
    PARTS.append((ref, fk, label or LED_LABEL[name], x, y))

FOOT = {  # kind: (library path, footprint, rotation, local point that lands on the panel x/y)
    'jack': (FPLIB + 'Connector_Audio.pretty', 'Jack_3.5mm_QingPu_WQP-PJ398SM_Vertical_CircularHoles', 0, (0, 6.48)),
    'pot': (FPLIB + 'Potentiometer_THT.pretty', 'Potentiometer_Alpha_RD901F-40-00D_Single_Vertical', 90, (7.5, 2.5)),
    'button': ('Bytebeat.pretty', 'SW_Push_Round_D12mm_P5.00mm_DAIER_TSL-A064', 0, (0, 0)),
    'led': (FPLIB + 'LED_THT.pretty', 'LED_D3.0mm', 0, (1.27, 0)),
    'led3': (FPLIB + 'LED_THT.pretty', 'LED_D3.0mm-3', 90, (2.54, 0)),   # pads in a vertical line: fits between the buttons
}
LIBNAME = {'jack': 'Connector_Audio', 'pot': 'Potentiometer_THT', 'button': 'Bytebeat', 'led': 'LED_THT', 'led3': 'LED_THT'}
