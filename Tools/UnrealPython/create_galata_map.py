"""Builds /Game/Maps/L_Galata from the processed geodata (Tools/GIS/build_galata_dataset.py).

Contents: GeoReferencingSystem (UTM 35N, origin = Galata Tower, Z 0 = sea level), Landscape from the
Copernicus DEM, road / footway / stair ribbons and extruded building blocks from OpenStreetMap
(merged per tile into generated static meshes), Karakoy quay walls, Golden Horn water (Water plugin
surface + gameplay water volume), placeholder Galata Tower at its real position and size, player start
beside the tower, motorboat moored at the Karakoy quay, 17:30 summer sun, a tagged walking route
(tower -> Karakoy shore) for tests, and screenshot cameras.

Run inside a full editor session (needs the IstanbulLivingCity module for the landscape helper):
  UnrealEditor-Cmd.exe IstanbulLivingCity.uproject -ExecutePythonScript="<abs>/Tools/UnrealPython/create_galata_map.py" -nullrhi -unattended
Prerequisites: python Tools/GIS/fetch_osm.py, fetch_dem.py, build_galata_dataset.py
"""
import json
import math
import os
import sys

sys.path.append(os.path.dirname(os.path.abspath(__file__)))

import unreal  # noqa: E402
import ilc_level_utils as U  # noqa: E402

PROJECT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DATA = os.path.join(PROJECT, "Tools", "GIS", "data", "processed")
MAP_PATH = "/Game/Maps/L_Galata"
GEN_DIR = "/Game/Districts/Galata/Generated"
TILE_CM = 15000.0
CYLINDER = "/Engine/BasicShapes/Cylinder.Cylinder"
CONE = "/Engine/BasicShapes/Cone.Cone"

GS = unreal.GeometryScript_Primitives
EDITS = unreal.GeometryScript_MeshEdits
ASSET = unreal.GeometryScript_NewAssetUtils


def new_mesh():
    return unreal.DynamicMesh()


def save_static_mesh(mesh, name, materials, collision):
    path = f"{GEN_DIR}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    unreal.GeometryScript_Normals.recompute_normals(mesh, unreal.GeometryScriptCalculateNormalsOptions())
    opts = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    opts.set_editor_property("enable_recompute_normals", False)
    opts.set_editor_property("enable_recompute_tangents", True)
    opts.set_editor_property("enable_collision", collision)
    if collision:
        opts.set_editor_property("collision_mode", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    sm, outcome = ASSET.create_new_static_mesh_asset_from_mesh(mesh, path, opts)
    if sm is None:
        raise RuntimeError(f"static mesh creation failed for {path}: {outcome}")
    for i, m in enumerate(materials):
        sm.set_material(i, m)
    unreal.EditorAssetLibrary.save_loaded_asset(sm, only_if_is_dirty=False)
    return sm


def place_mesh(sm, label, folder, collision=True):
    a = U.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
    a.static_mesh_component.set_static_mesh(sm)
    a.set_actor_label(label)
    a.set_folder_path(folder)
    if not collision:
        a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return a


def signed_area(poly):
    return 0.5 * sum(x0 * y1 - x1 * y0 for (x0, y0), (x1, y1) in zip(poly, poly[1:] + poly[:1]))


def build_buildings(data, plaster_mats):
    tiles = {}
    for b in data["buildings"]:
        cx = sum(p[0] for p in b["poly"]) / len(b["poly"])
        cy = sum(p[1] for p in b["poly"]) / len(b["poly"])
        tiles.setdefault((int(math.floor(cx / TILE_CM)), int(math.floor(cy / TILE_CM))), []).append(b)
    count = 0
    for (tx, ty), blds in sorted(tiles.items()):
        mesh = new_mesh()
        for b in blds:
            poly = [(p[0], p[1]) for p in b["poly"]]
            if signed_area(poly) < 0:
                poly = poly[::-1]
            opts = unreal.GeometryScriptPrimitiveOptions()
            opts.set_editor_property("material_id", b["id"] % len(plaster_mats))
            xf = unreal.Transform(location=unreal.Vector(0, 0, b["base"]))
            verts = [unreal.Vector2D(x, y) for x, y in poly]
            GS.append_simple_extrude_polygon(mesh, opts, xf, verts, b["top"] - b["base"], 0, True)
            count += 1
        box = unreal.Transform(scale=unreal.Vector(4.0, 4.0, 4.0))
        unreal.GeometryScript_UVs.set_mesh_u_vs_from_box_projection(mesh, 0, box, unreal.GeometryScriptMeshSelection())
        name = f"SM_Galata_Buildings_{tx + 50:02d}_{ty + 50:02d}"
        sm = save_static_mesh(mesh, name, plaster_mats, collision=True)
        place_mesh(sm, name, "Buildings")
    U.log(f"buildings: {count} in {len(tiles)} tile meshes")


def build_roads(data, materials):
    order = ["asphalt", "cobble", "pedestrian", "steps"]
    for mat_name in order:
        ribbons = [r for r in data["roads"] if r["material"] == mat_name]
        if not ribbons:
            continue
        mesh = new_mesh()
        pos = []
        tri = []
        for r in ribbons:
            base = len(pos)
            for left, right in r["rows"]:
                pos.append(unreal.Vector(*left))
                pos.append(unreal.Vector(*right))
            for i in range(len(r["rows"]) - 1):
                a, b, c, d = base + 2 * i, base + 2 * i + 1, base + 2 * i + 2, base + 2 * i + 3
                for t in ((a, c, b), (b, c, d)):
                    p0, p1, p2 = (r["rows"][(k - base) // 2][(k - base) % 2] for k in t)
                    nz = (p1[0] - p0[0]) * (p2[1] - p0[1]) - (p1[1] - p0[1]) * (p2[0] - p0[0])
                    tri.append(unreal.IntVector(t[0], t[1], t[2]) if nz < 0 else unreal.IntVector(t[0], t[2], t[1]))
        ids = [EDITS.add_vertex_to_mesh(mesh, p, True)[1] for p in pos]
        for t in tri:
            EDITS.add_triangle_to_mesh(mesh, unreal.IntVector(ids[t.x], ids[t.y], ids[t.z]), 0, True)
        plane = unreal.Transform(scale=unreal.Vector(4.0, 4.0, 1.0))
        unreal.GeometryScript_UVs.set_mesh_u_vs_from_planar_projection(mesh, 0, plane, unreal.GeometryScriptMeshSelection())
        name = f"SM_Galata_Roads_{mat_name}"
        sm = save_static_mesh(mesh, name, [materials[mat_name]], collision=False)
        place_mesh(sm, name, "Roads", collision=False)
        U.log(f"roads {mat_name}: {len(ribbons)} ribbons, {len(pos)} vertices, {len(tri)} triangles")


def build_tower(data, m_stone, m_roof, m_dark):
    t = data["tower"]
    ref = t["reference"]
    x, y, ground = t["location"]
    r = t["footprint_radius_m"] * 100.0
    base = ground - 150.0
    total = ref["height_m"] * 100.0
    body_top = ground + total * 0.70        # masonry shaft
    gallery_z = ground + total * 0.74       # observation gallery
    drum_top = ground + total * 0.82        # upper drum under the roof
    tip = ground + total
    cyl = unreal.EditorAssetLibrary.load_asset(CYLINDER)
    cone = unreal.EditorAssetLibrary.load_asset(CONE)

    def part(label, mesh, z0, z1, radius, mat, tags=None):
        a = U.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, (z0 + z1) * 0.5))
        a.static_mesh_component.set_static_mesh(mesh)
        a.set_actor_scale3d(unreal.Vector(radius / 50.0, radius / 50.0, (z1 - z0) / 100.0))
        a.static_mesh_component.set_material(0, mat)
        a.set_actor_label(label)
        a.set_folder_path("Landmarks/GalataTower")
        a.set_editor_property("tags", [unreal.Name("GalataTower")] + [unreal.Name(t_) for t_ in (tags or [])])
        return a

    part("GalataTower_Shaft", cyl, base, body_top, r, m_stone, ["GalataTowerShaft"])
    part("GalataTower_Corbel", cyl, body_top, gallery_z, r + 60.0, m_stone)
    part("GalataTower_Gallery", cyl, gallery_z, gallery_z + 20.0, r + 140.0, m_dark)
    part("GalataTower_Drum", cyl, gallery_z, drum_top, r - 40.0, m_stone)
    part("GalataTower_Roof", cone, drum_top, tip, r + 40.0, m_roof)
    part("GalataTower_Finial", cyl, tip, ground + ref["height_with_finial_m"] * 100.0, 25.0, m_dark)
    U.log(f"tower at ({x:.0f}, {y:.0f}), ground {ground / 100:.1f} m, radius {r / 100:.2f} m, tip {tip / 100:.1f} m")


def main():
    with open(os.path.join(DATA, "galata_level.json"), encoding="utf-8") as f:
        data = json.load(f)

    base = U.ensure_base_material()
    mats = {
        "ground": U.ensure_instance("MI_Dev_GalataGround", base, (0.20, 0.17, 0.13), 0.9),
        "asphalt": U.ensure_instance("MI_Dev_Asphalt", base, (0.06, 0.06, 0.065), 0.85),
        "cobble": U.ensure_instance("MI_Dev_Cobble", base, (0.32, 0.27, 0.22), 0.9),
        "pedestrian": U.ensure_instance("MI_Dev_Paving", base, (0.42, 0.40, 0.36), 0.8),
        "steps": U.ensure_instance("MI_Dev_StairStone", base, (0.62, 0.6, 0.56), 0.7),
    }
    plaster = [
        U.ensure_instance("MI_Dev_Plaster_Cream", base, (0.62, 0.55, 0.43), 0.85),
        U.ensure_instance("MI_Dev_Plaster_Ochre", base, (0.58, 0.42, 0.24), 0.85),
        U.ensure_instance("MI_Dev_Plaster_Rose", base, (0.55, 0.36, 0.30), 0.85),
        U.ensure_instance("MI_Dev_Plaster_Grey", base, (0.45, 0.44, 0.41), 0.85),
        U.ensure_instance("MI_Dev_Plaster_Sage", base, (0.42, 0.45, 0.36), 0.85),
        U.ensure_instance("MI_Dev_Stone_Weathered", base, (0.40, 0.36, 0.30), 0.9),
    ]
    m_tower = U.ensure_instance("MI_Dev_TowerStone", base, (0.42, 0.38, 0.32), 0.85)
    m_roof = U.ensure_instance("MI_Dev_RoofLead", base, (0.20, 0.24, 0.27), 0.5)
    m_dark = U.ensure_instance("MI_Dev_DarkMetal", base, (0.05, 0.05, 0.05), 0.5)
    m_quay = U.ensure_instance("MI_Dev_QuayStone", base, (0.36, 0.34, 0.30), 0.85)

    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/Maps", "/Game/Districts"], True)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        # Regenerate in place: open the existing map and remove everything this script places.
        if not U.les.load_level(MAP_PATH):
            raise RuntimeError("load_level failed")
        for actor in U.eas.get_all_level_actors():
            if not isinstance(actor, (unreal.WorldSettings, unreal.Brush)):
                U.eas.destroy_actor(actor)
    elif not U.les.new_level(MAP_PATH):
        raise RuntimeError("new_level failed")
    U.log("level created")

    # Georeferencing: UTM 35N, origin at the tower, altitude 0 -> engine Z 0 = sea level.
    g = data["georeference"]
    geo = U.eas.spawn_actor_from_class(unreal.GeoReferencingSystem, unreal.Vector(0, 0, 0))
    geo.set_editor_property("planet_shape", unreal.PlanetShape.FLAT_PLANET)
    geo.set_editor_property("projected_crs", g["projected_crs"])
    geo.set_editor_property("geographic_crs", g["geographic_crs"])
    geo.set_editor_property("origin_location_in_projected_crs", False)
    geo.set_editor_property("origin_latitude", g["origin_lat"])
    geo.set_editor_property("origin_longitude", g["origin_lon"])
    geo.set_editor_property("origin_altitude", g["origin_alt_m"])
    geo.set_actor_label("GeoReferencingSystem")
    geo.set_folder_path("Geo")

    # Landscape.
    la = data["landscape"]
    landscape = unreal.IstanbulGeoEditorLibrary.create_landscape_from_r16(
        geo, os.path.join(DATA, la["r16"]), la["size_x"], la["size_y"], la["quads_per_section"], la["sections_per_component"],
        unreal.Vector(*la["location"]), unreal.Vector(*la["scale"]), mats["ground"], "Landscape_Galata")
    if landscape is None:
        raise RuntimeError("landscape creation failed")
    landscape.set_folder_path("Terrain")
    U.log(f"landscape {la['size_x']}x{la['size_y']}")

    # Water: gameplay volume (top = sea level) + Water plugin surface.
    w = data["water"]
    (x0, y0), (x1, y1) = w["extent_min"], w["extent_max"]
    cx, cy = (x0 + x1) * 0.5, (y0 + y1) * 0.5
    depth = w["surface_z"] - (w["seabed_z"] - 300.0)
    vol_class = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulWaterVolume")
    vol = U.eas.spawn_actor_from_class(vol_class, unreal.Vector(cx, cy, w["surface_z"] - depth * 0.5))
    vol.set_actor_scale3d(unreal.Vector(abs(x1 - x0) / 100.0, abs(y1 - y0) / 100.0, depth / 100.0))
    vol.set_actor_label("WaterVolume_GoldenHorn")
    vol.set_folder_path("Water")
    wb = U.eas.spawn_actor_from_class(unreal.WaterBodyCustom, unreal.Vector(cx, cy, w["surface_z"]))
    comp = wb.get_component_by_class(unreal.WaterBodyCustomComponent)
    comp.set_editor_property("water_mesh_override", unreal.EditorAssetLibrary.load_asset(U.PLANE))
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    wb.set_actor_scale3d(unreal.Vector(600.0, 600.0, 1.0))  # 6 x 6 km, hidden under land
    U.apply_water_material(wb)
    # The Water plugin only renders water inside a WaterZone (default extent ~500 m): cover the whole area.
    zones = [a for a in U.eas.get_all_level_actors() if isinstance(a, unreal.WaterZone)]
    zone = zones[0] if zones else U.eas.spawn_actor_from_class(unreal.WaterZone, unreal.Vector(cx, cy, 0.0))
    zone.set_actor_location(unreal.Vector(cx, cy, 0.0), False, False)
    zone.set_editor_property("zone_extent", unreal.Vector2D(600000.0, 600000.0))
    zone.set_actor_label("WaterZone_GoldenHorn")
    zone.set_folder_path("Water")
    U.log(f"water zone extent 6 km ({len(zones)} existing)")
    wb.set_actor_label("WaterSurface_GoldenHorn")
    wb.set_folder_path("Water")

    # Quay walls along the coastline (tag Dock: boat exits land here).
    for i, q in enumerate(data["quay_walls"]):
        U.box(f"Quay_{i:03d}", q["center"], (q["length"], q["thickness"], q["height"]), (0.0, q["yaw"], 0.0), m_quay, "Quay", tags=["Dock"])
    U.log(f"quay walls: {len(data['quay_walls'])}")

    build_roads(data, mats)
    build_buildings(data, plaster)
    build_tower(data, m_tower, m_roof, m_dark)

    # Player start beside the tower, boat at the Karakoy quay.
    sp = data["spawn"]
    ps = U.eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(*sp["location"]), unreal.Rotator(roll=0.0, pitch=0.0, yaw=sp["yaw"]))
    ps.set_actor_label("PlayerStart_GalataTower")
    bt = data["boat"]
    boat_class = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulBoat")
    boat = U.eas.spawn_actor_from_class(boat_class, unreal.Vector(*bt["location"]), unreal.Rotator(roll=0.0, pitch=0.0, yaw=bt["yaw"]))
    boat.set_actor_label("Motorboat_Karakoy")
    boat.set_folder_path("Vehicles")

    # Walking route for automated tests (tower -> Karakoy shore).
    for i, p in enumerate(data["route"]):
        tp = U.eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(p[0], p[1], p[2] + 100.0))
        tp.set_actor_label(f"Route_{i:04d}")
        tp.set_folder_path("Test/Route")
        tp.set_editor_property("tags", [unreal.Name("GalataRoute"), unreal.Name(f"R{i:04d}")])
    shore = U.eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(*data["karakoy_shore"]))
    shore.set_actor_label("KarakoyShore")
    shore.set_folder_path("Test")
    lat, lon = data["karakoy_shore_ll"]
    shore.set_editor_property("tags", [unreal.Name("KarakoyShore"), unreal.Name(f"LatLon={lat:.8f},{lon:.8f}")])

    # Screenshot cameras.
    for v in data["views"]:
        cam = U.eas.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(*v["location"]),
                                           unreal.Rotator(pitch=v["rotation"][0], yaw=v["rotation"][1], roll=0.0))
        cam.camera_component.set_editor_property("field_of_view", v["fov"])
        cam.camera_component.set_editor_property("constrain_aspect_ratio", False)
        cam.set_actor_label(f"Shot_{v['name']}")
        cam.set_folder_path("Test/Shots")
        cam.set_editor_property("tags", [unreal.Name("IstanbulShot"), unreal.Name(v["name"])])

    s = data["sun"]
    U.add_sky_lighting(sun_pitch=s["pitch"], sun_yaw=s["yaw"])

    U.les.save_current_level()
    U.log(f"saved {MAP_PATH}")


try:
    main()
    U.log("DONE")
except Exception as exc:
    import traceback
    unreal.log_error("ILC_MAP FAILED: " + repr(exc) + "\n" + traceback.format_exc())
finally:
    unreal.SystemLibrary.quit_editor()
