"""Creates the Enhanced Input assets for on-foot play (idempotent).

Run headless:
  UnrealEditor-Cmd.exe IstanbulLivingCity.uproject -run=pythonscript -script=<abs>/Tools/UnrealPython/create_input_assets.py -nullrhi -unattended

Bindings follow CLAUDE.md section 20 (ON FOOT, BOAT) plus Xbox/PlayStation-style gamepad equivalents.
"""
import unreal

ACTIONS_DIR = "/Game/Input/Actions"
IMC_DIR = "/Game/Input"

VT = unreal.InputActionValueType
ACTIONS = {
    "IA_Move": VT.AXIS2D,
    "IA_Look": VT.AXIS2D,
    "IA_Sprint": VT.BOOLEAN,
    "IA_Jump": VT.BOOLEAN,
    "IA_Crouch": VT.BOOLEAN,
    "IA_Interact": VT.BOOLEAN,
    "IA_ToggleCamera": VT.BOOLEAN,
    "IA_LookBehind": VT.BOOLEAN,
    "IA_EnterVehicle": VT.BOOLEAN,
    # Boat (CLAUDE.md section 20, BOAT)
    "IA_BoatThrottle": VT.AXIS1D,
    "IA_BoatSteer": VT.AXIS1D,
    "IA_BoatNeutral": VT.BOOLEAN,
    "IA_ExitVehicle": VT.BOOLEAN,
    "IA_DockInteract": VT.BOOLEAN,
    "IA_Horn": VT.BOOLEAN,
    "IA_NavLights": VT.BOOLEAN,
    "IA_ToggleEngine": VT.BOOLEAN,
}

ONE = unreal.Vector(1.0, 1.0, 1.0)
# (action, key, dead_zone, swizzle_yxz, negate_x, negate_y, scale_by_dt, scalar)
ON_FOOT = [
    ("IA_Move", "W", False, True, False, False, False, ONE),
    ("IA_Move", "S", False, True, True, True, False, ONE),
    ("IA_Move", "D", False, False, False, False, False, ONE),
    ("IA_Move", "A", False, False, True, True, False, ONE),
    ("IA_Move", "Gamepad_Left2D", True, False, False, False, False, ONE),
    # Mouse: legacy input scales are disabled in DefaultInput.ini, so scale here (deg per count * 0.07 axis sensitivity).
    ("IA_Look", "Mouse2D", False, False, False, False, False, unreal.Vector(2.5, 2.5, 1.0)),
    # Gamepad: degrees per second.
    ("IA_Look", "Gamepad_Right2D", True, False, False, False, True, unreal.Vector(160.0, 110.0, 1.0)),
    ("IA_Sprint", "LeftShift", False, False, False, False, False, ONE),
    ("IA_Sprint", "Gamepad_LeftThumbstick", False, False, False, False, False, ONE),
    ("IA_Jump", "SpaceBar", False, False, False, False, False, ONE),
    ("IA_Jump", "Gamepad_FaceButton_Bottom", False, False, False, False, False, ONE),
    ("IA_Crouch", "LeftControl", False, False, False, False, False, ONE),
    ("IA_Crouch", "Gamepad_FaceButton_Right", False, False, False, False, False, ONE),
    ("IA_Interact", "E", False, False, False, False, False, ONE),
    ("IA_Interact", "Gamepad_FaceButton_Left", False, False, False, False, False, ONE),
    ("IA_ToggleCamera", "V", False, False, False, False, False, ONE),
    ("IA_ToggleCamera", "Gamepad_DPad_Up", False, False, False, False, False, ONE),
    ("IA_LookBehind", "C", False, False, False, False, False, ONE),
    ("IA_LookBehind", "Gamepad_RightThumbstick", False, False, False, False, False, ONE),
    ("IA_EnterVehicle", "F", False, False, False, False, False, ONE),
    ("IA_EnterVehicle", "Gamepad_FaceButton_Top", False, False, False, False, False, ONE),
]

BOAT = [
    ("IA_BoatThrottle", "W", False, False, False, False, False, ONE),
    ("IA_BoatThrottle", "S", False, False, True, False, False, ONE),
    ("IA_BoatThrottle", "Gamepad_RightTriggerAxis", True, False, False, False, False, ONE),
    ("IA_BoatThrottle", "Gamepad_LeftTriggerAxis", True, False, True, False, False, ONE),
    ("IA_BoatSteer", "D", False, False, False, False, False, ONE),
    ("IA_BoatSteer", "A", False, False, True, False, False, ONE),
    ("IA_BoatSteer", "Gamepad_LeftX", True, False, False, False, False, ONE),
    ("IA_BoatNeutral", "SpaceBar", False, False, False, False, False, ONE),
    ("IA_BoatNeutral", "Gamepad_FaceButton_Bottom", False, False, False, False, False, ONE),
    ("IA_ExitVehicle", "F", False, False, False, False, False, ONE),
    ("IA_ExitVehicle", "Gamepad_FaceButton_Top", False, False, False, False, False, ONE),
    ("IA_DockInteract", "E", False, False, False, False, False, ONE),
    ("IA_DockInteract", "Gamepad_FaceButton_Left", False, False, False, False, False, ONE),
    ("IA_ToggleCamera", "V", False, False, False, False, False, ONE),
    ("IA_ToggleCamera", "Gamepad_DPad_Up", False, False, False, False, False, ONE),
    ("IA_Look", "Mouse2D", False, False, False, False, False, unreal.Vector(2.5, 2.5, 1.0)),
    ("IA_Look", "Gamepad_Right2D", True, False, False, False, True, unreal.Vector(160.0, 110.0, 1.0)),
    ("IA_Horn", "H", False, False, False, False, False, ONE),
    ("IA_Horn", "Gamepad_LeftThumbstick", False, False, False, False, False, ONE),
    ("IA_NavLights", "L", False, False, False, False, False, ONE),
    ("IA_NavLights", "Gamepad_DPad_Down", False, False, False, False, False, ONE),
    ("IA_ToggleEngine", "R", False, False, False, False, False, ONE),
    ("IA_ToggleEngine", "Gamepad_DPad_Right", False, False, False, False, False, ONE),
    ("IA_LookBehind", "C", False, False, False, False, False, ONE),
    ("IA_LookBehind", "Gamepad_RightThumbstick", False, False, False, False, False, ONE),
]

CONTEXTS = {
    "IMC_OnFoot": ("Istanbul on-foot controls (yürüyüş)", ON_FOOT),
    "IMC_Boat": ("Istanbul boat controls (tekne)", BOAT),
}


def get_or_create(name, directory, asset_class, factory):
    path = f"{directory}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.EditorAssetLibrary.load_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset = tools.create_asset(name, directory, asset_class, factory)
    if asset is None:
        raise RuntimeError(f"Failed to create {path}")
    unreal.log(f"Created {path}")
    return asset


def main():
    actions = {}
    for name, value_type in ACTIONS.items():
        ia = get_or_create(name, ACTIONS_DIR, unreal.InputAction, unreal.InputAction_Factory())
        ia.set_editor_property("value_type", value_type)
        actions[name] = ia
        unreal.EditorAssetLibrary.save_loaded_asset(ia, only_if_is_dirty=False)

    lib = unreal.IstanbulInputSetupLibrary
    for imc_name, (description, mappings) in CONTEXTS.items():
        imc = get_or_create(imc_name, IMC_DIR, unreal.InputMappingContext, unreal.InputMappingContext_Factory())
        imc.set_editor_property("context_description", description)
        lib.clear_mappings(imc)
        for action, key, dz, swz, nx, ny, sdt, scalar in mappings:
            if not lib.add_key_mapping(imc, actions[action], key, dz, swz, nx, ny, sdt, scalar):
                raise RuntimeError(f"Mapping failed: {imc_name}: {action} <- {key}")
        unreal.EditorAssetLibrary.save_loaded_asset(imc, only_if_is_dirty=False)
        count = lib.get_mapping_count(imc)
        unreal.log_warning(f"ILC_INPUT {imc_name} actions={len(actions)} mappings={count} expected={len(mappings)}")
        if count != len(mappings):
            raise RuntimeError("Mapping count mismatch")


main()
