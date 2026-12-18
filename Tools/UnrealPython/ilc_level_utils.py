"""Shared helpers for editor-side level generation scripts (development geometry)."""
import math
import unreal

MAT_DIR = "/Game/Materials/Dev"
CUBE = "/Engine/BasicShapes/Cube.Cube"
PLANE = "/Engine/BasicShapes/Plane.Plane"

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log_warning("ILC_MAP " + msg)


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


_cube = None


def cube_mesh():
    global _cube
    if _cube is None:
        _cube = unreal.EditorAssetLibrary.load_asset(CUBE)
    return _cube


def box(label, center, size, rot=(0.0, 0.0, 0.0), material=None, folder="Geometry", tags=None):
    """Axis box from the engine cube. size in cm (x, y, z); rot = (pitch, yaw, roll) degrees."""
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*center),
                                       unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    comp = actor.static_mesh_component
    comp.set_static_mesh(cube_mesh())
    actor.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if material:
        comp.set_material(0, material)
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    if tags:
        actor.set_editor_property("tags", [unreal.Name(t) for t in tags])
    return actor


def box_minmax(label, mn, mx, material=None, folder="Geometry", tags=None):
    center = tuple((a + b) * 0.5 for a, b in zip(mn, mx))
    size = tuple(b - a for a, b in zip(mn, mx))
    return box(label, center, size, material=material, folder=folder, tags=tags)


def sloped_slab(label, start, length, width, angle_deg, material, thickness=40.0, folder="Geometry"):
    """Slab whose top surface starts at `start` (x, y, z) and runs along +X with the given pitch
    (positive = up, negative = down)."""
    a = math.radians(angle_deg)
    cx = start[0] + 0.5 * length * math.cos(a) + 0.5 * thickness * math.sin(a)
    cz = start[2] + 0.5 * length * math.sin(a) - 0.5 * thickness * math.cos(a)
    return box(label, (cx, start[1], cz), (length, width, thickness), (angle_deg, 0.0, 0.0), material, folder)


def add_sky_lighting(sun_pitch=-18.0, sun_yaw=-60.0):
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000),
                                     unreal.Rotator(pitch=sun_pitch, yaw=sun_yaw, roll=0.0))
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
    clouds = eas.spawn_actor_from_class(unreal.VolumetricCloud, unreal.Vector(0, 0, 0))
    clouds.set_actor_label("VolumetricCloud")
    for a_ in (sun, sky, fog, clouds):
        a_.set_folder_path("Lighting")


WATER_PARENT = "/Water/Materials/WaterSurface/Water_Material_CustomMesh"
WATER_DIR = "/Game/Materials/Water"

# Bosphorus look: deep blue / green-blue / grey, not tropical turquoise.
# "Absorption" in the Water plugin material is a per-channel travel distance (cm) before light is absorbed:
# shorter distances = darker, murkier water; blue still travels furthest. "Scattering" tints the body colour.
BOSPHORUS_WATER = {
    "Absorption": (6.0, 45.0, 80.0, 8.0),
    "Scattering": (0.12, 0.20, 0.24, 0.5),
    "Water Albedo": (0.35, 0.45, 0.50, 0.5),
}


def ensure_bosphorus_water_material():
    """Material instance of the Water plugin's custom-mesh water with Bosphorus colours (or None)."""
    parent = unreal.EditorAssetLibrary.load_asset(WATER_PARENT)
    if parent is None:
        return None
    path = f"{WATER_DIR}/MI_Water_Bosphorus"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = unreal.EditorAssetLibrary.load_asset(path)
    else:
        mi = tools.create_asset("MI_Water_Bosphorus", WATER_DIR, unreal.MaterialInstanceConstant,
                                unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", parent)
    for name, v in BOSPHORUS_WATER.items():
        mel.set_material_instance_vector_parameter_value(mi, name, unreal.LinearColor(*v))
    unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi


def apply_water_material(water_body_actor):
    mi = ensure_bosphorus_water_material()
    if mi is None:
        log("Bosphorus water material unavailable; keeping plugin default")
        return False
    try:
        water_body_actor.set_water_material(mi)
    except Exception:
        comp = water_body_actor.get_component_by_class(unreal.WaterBodyComponent)
        comp.set_editor_property("water_material", mi)
    log("water material: MI_Water_Bosphorus")
    return True
