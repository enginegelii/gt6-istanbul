"""Builds /Game/Maps/Dev/L_WaterTest: land, a beach sloping into a water basin, a quay wall,
a pier with steps down into the water, a gameplay water volume, a Water-plugin surface
(with a plain fallback surface if the plugin body cannot be created), a motorboat and a player start.

Layout (cm, water surface Z = -60):
  land        x [-4000, 0]   y [-4000, 4000]  top Z 0
  beach       y [-4000, 0]   from (0, 0) down to (1800, -360)
  quay wall   x = 0 for y > 0 (land block face, 60 cm freeboard)
  pier deck   x [0, 1200]    y [1350, 1650]   top Z 0   (tag "Dock")
  pier steps  x [1200, 1490] y [1400, 1600]   tops -17 ... -170
  basin       x [0, 10000]   y [-4000, 4000]  floor Z -400

Run inside a full editor session:
  UnrealEditor-Cmd.exe IstanbulLivingCity.uproject -ExecutePythonScript="<abs>/Tools/UnrealPython/create_water_map.py" -nullrhi -unattended
"""
import os
import sys

sys.path.append(os.path.dirname(os.path.abspath(__file__)))

import unreal  # noqa: E402
import ilc_level_utils as U  # noqa: E402

MAP_PATH = "/Game/Maps/Dev/L_WaterTest"
SURFACE_Z = -60.0
FLOOR_Z = -400.0


def water_surface_visual(m_water_fallback):
    """Tries a Water plugin custom water body; falls back to a plain plane with a dev material."""
    plane = unreal.EditorAssetLibrary.load_asset(U.PLANE)
    wb = None
    try:
        wb = U.eas.spawn_actor_from_class(unreal.WaterBodyCustom, unreal.Vector(5000.0, 0.0, SURFACE_Z))
        if wb is None:
            raise RuntimeError("spawn returned None")
        comp = wb.get_component_by_class(unreal.WaterBodyCustomComponent)
        comp.set_editor_property("water_mesh_override", plane)
        # Gameplay water (swimming/buoyancy) is handled by IstanbulWaterVolume; the plugin body is visual only.
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        wb.set_actor_scale3d(unreal.Vector(100.0, 80.0, 1.0))
        U.apply_water_material(wb)
        wb.set_actor_label("WaterSurface_WaterPlugin")
        wb.set_folder_path("Water")
        U.log("water surface: Water plugin WaterBodyCustom")
        return "water_plugin"
    except Exception as exc:  # plugin body unavailable in this context
        U.log("water plugin body failed (%r); using fallback surface" % (exc,))
        if wb is not None:
            U.eas.destroy_actor(wb)
    actor = U.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(5000.0, 0.0, SURFACE_Z))
    actor.static_mesh_component.set_static_mesh(plane)
    actor.static_mesh_component.set_material(0, m_water_fallback)
    actor.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    actor.set_actor_scale3d(unreal.Vector(100.0, 80.0, 1.0))
    actor.set_actor_label("WaterSurface_Fallback")
    actor.set_folder_path("Water")
    return "fallback"


def main():
    base = U.ensure_base_material()
    m_ground = U.ensure_instance("MI_Dev_Asphalt", base, (0.06, 0.06, 0.065), 0.85)
    m_stone = U.ensure_instance("MI_Dev_Limestone", base, (0.55, 0.48, 0.38), 0.75)
    m_sand = U.ensure_instance("MI_Dev_Sand", base, (0.45, 0.38, 0.27), 0.95)
    m_wood = U.ensure_instance("MI_Dev_Wood", base, (0.30, 0.20, 0.12), 0.8)
    m_seabed = U.ensure_instance("MI_Dev_Seabed", base, (0.08, 0.09, 0.07), 0.95)
    U.ensure_instance("MI_Dev_HullWhite", base, (0.80, 0.80, 0.78), 0.4)
    U.ensure_instance("MI_Dev_HullBlue", base, (0.03, 0.10, 0.25), 0.5)
    U.ensure_instance("MI_Dev_DarkGlass", base, (0.02, 0.025, 0.03), 0.08)
    m_water = U.ensure_instance("MI_Dev_WaterFallback", base, (0.02, 0.06, 0.07), 0.05)

    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        unreal.EditorAssetLibrary.delete_asset(MAP_PATH)
    if not U.les.new_level(MAP_PATH):
        raise RuntimeError("new_level failed")
    U.log("level created")

    # Land, quay and basin.
    U.box_minmax("Land", (-4000.0, -4000.0, FLOOR_Z), (0.0, 4000.0, 0.0), m_ground, "Land")
    U.box_minmax("Seabed", (0.0, -4200.0, FLOOR_Z - 100.0), (10200.0, 4200.0, FLOOR_Z), m_seabed, "Basin")
    U.box_minmax("Basin_Wall_Far", (10000.0, -4200.0, FLOOR_Z), (10200.0, 4200.0, 100.0), m_stone, "Basin")
    U.box_minmax("Basin_Wall_North", (0.0, 4000.0, FLOOR_Z), (10000.0, 4200.0, 100.0), m_stone, "Basin")
    U.box_minmax("Basin_Wall_South", (0.0, -4200.0, FLOOR_Z), (10000.0, -4000.0, 100.0), m_stone, "Basin")

    # Beach: 18 m long, 3.6 m drop (~11 deg) on the southern half.
    U.sloped_slab("Beach", (0.0, -2000.0, 0.0), 1835.0, 4000.0, -11.3, m_sand, thickness=60.0, folder="Shore")

    # Pier deck + piles + steps down into the water.
    U.box_minmax("Pier_Deck", (0.0, 1350.0, -40.0), (1200.0, 1650.0, 0.0), m_wood, "Pier", tags=["Dock"])
    for i, px in enumerate((300.0, 600.0, 900.0, 1170.0)):
        for py in (1365.0, 1635.0):
            U.box_minmax(f"Pier_Pile_{i}_{int(py)}", (px - 15.0, py - 15.0, FLOOR_Z), (px + 15.0, py + 15.0, -40.0), m_wood, "Pier")
    for i in range(10):
        top = -17.0 * (i + 1)
        x0 = 1200.0 + 29.0 * i
        U.box_minmax(f"Pier_Step_{i:02d}", (x0, 1400.0, FLOOR_Z), (x0 + 29.0, 1600.0, top), m_stone, "Pier")

    # Gameplay water volume (swimming + buoyancy): top face = surface.
    vol_class = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulWaterVolume")
    depth = SURFACE_Z - FLOOR_Z
    vol = U.eas.spawn_actor_from_class(vol_class, unreal.Vector(5000.0, 0.0, FLOOR_Z + depth * 0.5))
    vol.set_actor_scale3d(unreal.Vector(100.0, 80.0, depth / 100.0))
    vol.set_actor_label("WaterVolume_Basin")
    vol.set_folder_path("Water")

    mode = water_surface_visual(m_water)

    # Motorboat alongside the pier, bow toward open water.
    boat_class = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulBoat")
    boat = U.eas.spawn_actor_from_class(boat_class, unreal.Vector(700.0, 1790.0, SURFACE_Z + 30.0), unreal.Rotator(0, 0, 0))
    boat.set_actor_label("Motorboat")
    boat.set_folder_path("Vehicles")

    ps = U.eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-500.0, 1500.0, 100.0), unreal.Rotator(0, 0, 0))
    ps.set_actor_label("PlayerStart")

    lamp_class = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulTestLamp")
    lamp = U.eas.spawn_actor_from_class(lamp_class, unreal.Vector(-150.0, 1250.0, 150.0), unreal.Rotator(0, 0, 0))
    lamp.set_actor_label("PierLamp")

    U.add_sky_lighting(sun_pitch=-12.0, sun_yaw=-110.0)

    U.les.save_current_level()
    U.log("saved %s (water surface mode: %s)" % (MAP_PATH, mode))


try:
    main()
    U.log("DONE")
except Exception as exc:
    unreal.log_error("ILC_MAP FAILED: " + repr(exc))
finally:
    unreal.SystemLibrary.quit_editor()
