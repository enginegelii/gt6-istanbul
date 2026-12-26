"""Imports the generated audio (Tools/Audio/out/*.wav) into /Game/Audio/Generated and creates the street attenuation asset.

Run:  UnrealEditor-Cmd <uproject> -ExecutePythonScript=<abs>/Tools/UnrealPython/import_audio.py -nullrhi -unattended
"""
import glob
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "Tools", "Audio", "out")
DEST = "/Game/Audio/Generated"
LOOPS = ("MUS_", "AMB_", "SFX_Engine")


def log(*a):
    unreal.log_warning("ILC_AUDIO " + " ".join(str(x) for x in a))


tasks = []
for f in sorted(glob.glob(os.path.join(SRC, "*.wav"))):
    t = unreal.AssetImportTask()
    t.filename = f
    t.destination_path = DEST
    t.automated = True
    t.replace_existing = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
eal = unreal.EditorAssetLibrary
n = 0
for f in sorted(glob.glob(os.path.join(SRC, "*.wav"))):
    name = os.path.splitext(os.path.basename(f))[0]
    sw = eal.load_asset(f"{DEST}/{name}")
    if sw is None:
        log("FAILED", name)
        continue
    sw.set_editor_property("looping", name.startswith(LOOPS))
    eal.save_loaded_asset(sw)
    n += 1
att_path = f"{DEST}/ATT_Street"
att = eal.load_asset(att_path) if eal.does_asset_exist(att_path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset("ATT_Street", DEST, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
s = att.get_editor_property("attenuation")
s.set_editor_property("falloff_distance", 5500.0)
s.set_editor_property("attenuation_shape_extents", unreal.Vector(350.0, 0.0, 0.0))
att.set_editor_property("attenuation", s)
eal.save_loaded_asset(att)
log("imported", n, "sounds")

# Report tintable parameters of the MetaHuman clothing and hair (used for pedestrian variety), when that content is present.
mel = unreal.MaterialEditingLibrary
for p in ("/Game/MetaHumans/Common/Male/Medium/NormalWeight/Tops/Hoodie/Meshes/m_med_nrw_top_hoodie_nrm_High",
          "/Game/MetaHumans/Common/Male/Medium/NormalWeight/Bottoms/Cargopants/m_med_nrw_btm_cargopants_High",
          "/Game/MetaHumans/Common/Male/Medium/NormalWeight/Shoes/RunningShoes/m_med_nrw_shs_runningshoes_High",
          "/Game/MetaHumans/Kellan/Male/Medium/NormalWeight/Body/m_med_nrw_body", "/Game/MetaHumans/Kellan/Face/Kellan_FaceMesh"):
    if not eal.does_asset_exist(p):
        continue
    sk = eal.load_asset(p)
    for m in sk.get_editor_property("materials"):
        mi = m.get_editor_property("material_interface")
        if mi is None:
            continue
        vec = [str(x) for x in mel.get_vector_parameter_names(mi)] if isinstance(mi, unreal.MaterialInstanceConstant) or True else []
        sca = [str(x) for x in mel.get_scalar_parameter_names(mi)]
        log("MAT", p.split("/")[-1], m.get_editor_property("material_slot_name"), mi.get_name(), "VEC", vec[:40], "SCA", sca[:40])
for p in ("/Game/MetaHumans/Kellan/Materials/MI_Hair",):
    if eal.does_asset_exist(p):
        mi = eal.load_asset(p)
        log("MAT hair", [str(x) for x in mel.get_vector_parameter_names(mi)], [str(x) for x in mel.get_scalar_parameter_names(mi)])
