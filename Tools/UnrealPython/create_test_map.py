"""Builds the character test map /Game/Maps/Dev/L_CharacterTest (idempotent: rebuilt each run).

Content: ground, ramps at Istanbul-like gradients, stairs (regular and Kamondo-style steep),
an unwalkable slope for comparison, a sloped "street" corridor with walls, sun/sky/fog/clouds,
player start, and an interactable test lamp. Uses only engine basic shapes and our own
development materials (tracked as temporary development geometry).

Must run inside a full editor session (not a commandlet):
  UnrealEditor-Cmd.exe IstanbulLivingCity.uproject -ExecutePythonScript="<abs>/Tools/UnrealPython/create_test_map.py" -nullrhi -unattended
"""
import math
import unreal

MAP_PATH = "/Game/Maps/Dev/L_CharacterTest"
MAT_DIR = "/Game/Materials/Dev"
CUBE = "/Engine/BasicShapes/Cube.Cube"

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log_warning("ILC_MAP " + msg)


# ---------------------------------------------------------------- materials
def ensure_base_material():
    path = f"{MAT_DIR}/M_DevSurface"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.EditorAssetLibrary.load_asset(path)
    mat = tools.create_asset("M_DevSurface", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    color = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -400, 0)
    color.set_editor_property("parameter_name", "BaseColor")
    color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -400, 200)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.8)
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


def ensure_instance(name, base, rgb, roughness):
    path = f"{MAT_DIR}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = unreal.EditorAssetLibrary.load_asset(path)
    else:
        mi = tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", base)
    mel.set_material_instance_vector_parameter_value(mi, "BaseColor", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", roughness)
    unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi


# ---------------------------------------------------------------- helpers
cube_mesh = unreal.EditorAssetLibrary.load_asset(CUBE)


def box(label, center, size, rot=(0.0, 0.0, 0.0), material=None, folder="Geometry"):
    """size in cm (x, y, z); rot = (pitch, yaw, roll) in degrees."""
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*center),
                                       unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    comp = actor.static_mesh_component
    comp.set_static_mesh(cube_mesh)
    actor.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if material:
        comp.set_material(0, material)
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    return actor


def ramp(label, x0, y, angle_deg, length, width, material, thickness=40.0):
    """Ramp whose top surface starts at ground level at x0 and rises along +X, plus top landing."""
    a = math.radians(angle_deg)
    cx = x0 + 0.5 * length * math.cos(a) + 0.5 * thickness * math.sin(a)
    cz = 0.5 * length * math.sin(a) - 0.5 * thickness * math.cos(a)
    box(label, (cx, y, cz), (length, width, thickness), (angle_deg, 0.0, 0.0), material, "Ramps")
    top_x = x0 + length * math.cos(a)
    top_z = length * math.sin(a)
    landing = 300.0
    box(label + "_Landing", (top_x + landing * 0.5, y, top_z * 0.5), (landing, width, top_z), material=material, folder="Ramps")
    return top_z


def stairs(label, x0, y, steps, rise, run, width, material):
    for i in range(steps):
        h = rise * (i + 1)
        box(f"{label}_Step{i:02d}", (x0 + run * i + run * 0.5, y, h * 0.5), (run, width, h), material=material, folder="Stairs")
    top = rise * steps
    box(label + "_Landing", (x0 + run * steps + 150.0, y, top * 0.5), (300.0, width, top), material=material, folder="Stairs")


# ---------------------------------------------------------------- build
def main():
    base = ensure_base_material()
    m_ground = ensure_instance("MI_Dev_Asphalt", base, (0.06, 0.06, 0.065), 0.85)
    m_stone = ensure_instance("MI_Dev_Limestone", base, (0.55, 0.48, 0.38), 0.75)
    m_ramp = ensure_instance("MI_Dev_Cobble", base, (0.32, 0.27, 0.22), 0.9)
    m_stairs = ensure_instance("MI_Dev_StairStone", base, (0.62, 0.6, 0.56), 0.7)
    m_wall = ensure_instance("MI_Dev_Plaster", base, (0.72, 0.52, 0.36), 0.85)
    m_steep = ensure_instance("MI_Dev_Warning", base, (0.6, 0.12, 0.08), 0.8)

    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        unreal.EditorAssetLibrary.delete_asset(MAP_PATH)
    if not les.new_level(MAP_PATH):
        raise RuntimeError("new_level failed")
    log("level created")

    # Ground: 120 m x 120 m, top surface at Z=0.
    box("Ground", (2000.0, 0.0, -50.0), (12000.0, 12000.0, 100.0), material=m_ground)

    # Ramps (gradients: 5 deg ~ 9 %, 10 deg ~ 18 %, 15 deg ~ 27 %, 20 deg ~ 36 %; Istanbul streets reach ~ 30 %).
    y = -2500.0
    for angle in (5.0, 10.0, 15.0, 20.0, 30.0, 40.0):
        ramp(f"Ramp_{int(angle):02d}deg", 1000.0, y, angle, 1000.0, 300.0, m_ramp)
        y += 450.0
    # Unwalkable comparison slope (walkable floor angle is 46 deg).
    ramp("Ramp_55deg_Unwalkable", 1000.0, y, 55.0, 600.0, 300.0, m_steep)

    # Stairs: regular (17 x 29 cm) and Kamondo-style steep/narrow (19 x 26 cm).
    stairs("Stairs_Regular", 1000.0, 1100.0, 16, 17.0, 29.0, 300.0, m_stairs)
    stairs("Stairs_Steep", 1000.0, 1600.0, 20, 19.0, 26.0, 200.0, m_stairs)

    # Sloped street corridor: 60 m at ~ 12 % (6.8 deg) between 3 m-high walls, 5 m wide.
    street_angle = 6.8
    top = ramp("Street_Slope", 1000.0, 2600.0, street_angle, 6000.0, 500.0, m_ramp)
    a = math.radians(street_angle)
    for side, wy in (("L", 2600.0 - 300.0), ("R", 2600.0 + 300.0)):
        for i in range(6):
            seg = 1000.0
            sx = 1000.0 + (i + 0.5) * seg * math.cos(a)
            sz = (i + 0.5) * seg * math.sin(a) + 400.0
            box(f"Street_Wall_{side}{i}", (sx, wy, sz), (seg, 100.0, 1000.0), (street_angle, 0.0, 0.0), m_wall, "Street")
    log(f"street top height {top:.0f} cm")

    # A small plaza block for scale reference.
    box("Block_A", (-1500.0, -1500.0, 600.0), (800.0, 800.0, 1200.0), material=m_stone, folder="Blocks")
    box("Block_B", (-1500.0, 1500.0, 450.0), (800.0, 1000.0, 900.0), material=m_wall, folder="Blocks")

    # Lighting: low warm sun (~17:30 summer evening feel), sky, fog, clouds.
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(pitch=-18.0, yaw=-60.0, roll=0.0))
    sun.set_actor_label("Sun")
    sc = sun.get_component_by_class(unreal.DirectionalLightComponent)
    sc.set_editor_property("intensity", 8.0)
    sc.set_editor_property("light_color", unreal.Color(r=255, g=226, b=190, a=255))
    sc.set_editor_property("atmosphere_sun_light", True)
    sc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)

    eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("SkyAtmosphere")
    sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300))
    sky.set_actor_label("SkyLight")
    skc = sky.get_component_by_class(unreal.SkyLightComponent)
    skc.set_editor_property("real_time_capture", True)
    skc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
    fog.set_actor_label("HeightFog")
    fog.get_component_by_class(unreal.ExponentialHeightFogComponent).set_editor_property("fog_density", 0.008)
    eas.spawn_actor_from_class(unreal.VolumetricCloud, unreal.Vector(0, 0, 0)).set_actor_label("VolumetricCloud")
    for a_ in (sun, sky, fog):
        a_.set_folder_path("Lighting")

    # Player start and test interactable.
    ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0.0, 0.0, 100.0), unreal.Rotator(0, 0, 0))
    ps.set_actor_label("PlayerStart")
    lamp_class = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulTestLamp")
    lamp = eas.spawn_actor_from_class(lamp_class, unreal.Vector(400.0, -300.0, 150.0), unreal.Rotator(0, 0, 0))
    lamp.set_actor_label("TestLamp_Interactable")
    lamp.set_folder_path("Interaction")

    les.save_current_level()
    log("saved " + MAP_PATH)


try:
    main()
    log("DONE")
except Exception as exc:  # report and still quit so headless runs never hang
    unreal.log_error("ILC_MAP FAILED: " + repr(exc))
finally:
    unreal.SystemLibrary.quit_editor()
