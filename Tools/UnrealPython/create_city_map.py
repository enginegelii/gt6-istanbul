"""Builds /Game/Maps/L_Istanbul from Tools/City output (run Tools/City/city.py and textures.py first).

Stages (env ILC_STAGE, comma separated, default all): textures, materials, meshes, map. Extra stage: cloth (only the clothing retint material).
Everything it creates lives under /Game/City (git-ignored: derived from OpenStreetMap / Poly Haven data).
"""
import glob
import json
import math
import os
import sys
import time

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ilc_level_utils as U  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "Tools", "City", "out")
TEX_SRC = os.path.join(ROOT, "Tools", "AssetPipeline", "data", "textures")
MAP_PATH = "/Game/Maps/L_Istanbul"
C = "/Game/City"
STAGES = [s for s in os.environ.get("ILC_STAGE", "textures,materials,meshes,map").split(",") if s]
eal = unreal.EditorAssetLibrary
mel = U.mel
MP = unreal.MaterialProperty
T0 = time.time()


def log(m):
    U.log(f"[{time.time() - T0:6.1f}s] {m}")


# ------------------------------------------------------------------------------------------------------------- textures
def import_textures():
    tasks = []
    files = sorted(glob.glob(os.path.join(TEX_SRC, "*.jpg"))) + sorted(glob.glob(os.path.join(OUT, "tex", "*.png")))
    for f in files:
        name = os.path.splitext(os.path.basename(f))[0]
        name = name if name.startswith("T_") else "T_" + name
        if eal.does_asset_exist(f"{C}/Textures/{name}") and "retex" not in STAGES:
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", f)
        t.set_editor_property("destination_path", f"{C}/Textures")
        t.set_editor_property("destination_name", name)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        tasks.append(t)
    if tasks:
        U.tools.import_asset_tasks(tasks)
    n = 0
    for f in files:
        name = os.path.splitext(os.path.basename(f))[0]
        name = name if name.startswith("T_") else "T_" + name
        tex = eal.load_asset(f"{C}/Textures/{name}")
        if tex is None:
            log(f"texture missing: {name}")
            continue
        if name.endswith("_n"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
        elif name.endswith("_arm") or name == "T_Noise":
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        eal.save_loaded_asset(tex, only_if_is_dirty=False)
        n += 1
    log(f"textures: {n}")


def tex(name):
    return eal.load_asset(f"{C}/Textures/T_{name}")


# ------------------------------------------------------------------------------------------------------------ materials
class Graph:
    def __init__(self, name, **props):
        path = f"{C}/Materials/{name}"
        if eal.does_asset_exist(path):
            eal.delete_asset(path)
        self.m = U.tools.create_asset(name, f"{C}/Materials", unreal.Material, unreal.MaterialFactoryNew())
        for k, v in {"used_with_nanite": True, "used_with_instanced_static_meshes": True, **props}.items():
            self.m.set_editor_property(k, v)
        self.y = 0

    def e(self, cls, **props):
        x = mel.create_material_expression(self.m, cls, -900, self.y)
        self.y += 140
        for k, v in props.items():
            x.set_editor_property(k, v)
        return x

    def c(self, a, b, inp, out=""):
        if not mel.connect_material_expressions(a, out, b, inp):
            raise RuntimeError(f"connect failed: {a.get_name()}.{out} -> {b.get_name()}.{inp}")

    def out(self, a, prop, out=""):
        if not mel.connect_material_property(a, out, prop):
            raise RuntimeError(f"property connect failed: {a.get_name()}.{out} -> {prop}")

    def custom(self, code, otype, **inputs):
        x = mel.create_material_expression(self.m, unreal.MaterialExpressionCustom, -400, self.y)
        self.y += 140
        ins = []
        for k in inputs:
            ci = unreal.CustomInput()
            ci.set_editor_property("input_name", k)
            ins.append(ci)
        x.set_editor_property("inputs", ins)
        x.set_editor_property("code", code)
        x.set_editor_property("output_type", {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 2: unreal.CustomMaterialOutputType.CMOT_FLOAT2,
                                               3: unreal.CustomMaterialOutputType.CMOT_FLOAT3, 4: unreal.CustomMaterialOutputType.CMOT_FLOAT4}[otype])
        for k, v in inputs.items():
            src, o = v if isinstance(v, tuple) else (v, "")
            self.c(src, x, k, o)
        return x

    def scalar(self, name, v):
        return self.e(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=v)

    def const(self, v):
        return self.e(unreal.MaterialExpressionConstant, r=v)

    def sample(self, name, texture, kind, uv=None):
        x = self.e(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=texture, sampler_type=kind)
        if uv is not None:
            self.c(uv, x, "UVs")
        return x

    def common(self):
        self.vc = self.e(unreal.MaterialExpressionVertexColor)
        self.it = self.e(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=0, const_default_value=unreal.LinearColor(1, 1, 1, 1))
        self.rnd = self.e(unreal.MaterialExpressionPerInstanceCustomData, data_index=3, const_default_value=0.0)
        self.wp = self.e(unreal.MaterialExpressionWorldPosition)
        self.uv = self.e(unreal.MaterialExpressionTextureCoordinate)
        mpc = eal.load_asset(f"{C}/Materials/MPC_City")
        self.night = self.e(unreal.MaterialExpressionCollectionParameter, collection=mpc, parameter_name="Night")
        self.wet = self.e(unreal.MaterialExpressionCollectionParameter, collection=mpc, parameter_name="Wet")
        muv = self.custom("return WP.xy * 0.00023;", 2, WP=self.wp)
        self.noise = self.e(unreal.MaterialExpressionTextureSample, texture=tex("Noise"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        self.c(muv, self.noise, "UVs")
        muv2 = self.custom("return WP.xy * 0.0031 + WP.z * 0.0017;", 2, WP=self.wp)
        self.noise2 = self.e(unreal.MaterialExpressionTextureSample, texture=tex("Noise"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        self.c(muv2, self.noise2, "UVs")

    def done(self):
        mel.layout_material_expressions(self.m)
        mel.recompile_material(self.m)
        eal.save_loaded_asset(self.m, only_if_is_dirty=False)
        return self.m


TINT = "float3 tint = VC * lerp(float3(1,1,1), IT, VA);\n"
ST = unreal.MaterialSamplerType


def ensure_mpc():
    path = f"{C}/Materials/MPC_City"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    mpc = U.tools.create_asset("MPC_City", f"{C}/Materials", unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    ps = []
    for n, v in (("Night", 0.0), ("Wet", 0.0)):
        p = unreal.CollectionScalarParameter()
        p.set_editor_property("parameter_name", n)
        p.set_editor_property("default_value", v)
        ps.append(p)
    mpc.set_editor_property("scalar_parameters", ps)
    eal.save_loaded_asset(mpc, only_if_is_dirty=False)
    return mpc


def m_surface():
    g = Graph("M_CitySurface")
    g.common()
    inv = g.scalar("InvSize", 0.5)
    uv = g.e(unreal.MaterialExpressionMultiply)
    g.c(g.uv, uv, "A")
    g.c(inv, uv, "B")
    d = g.sample("Diffuse", tex("plaster_d"), ST.SAMPLERTYPE_COLOR, uv)
    n = g.sample("Normal", tex("plaster_n"), ST.SAMPLERTYPE_NORMAL, uv)
    a = g.sample("ARM", tex("plaster_arm"), ST.SAMPLERTYPE_MASKS, uv)
    br = g.scalar("Brightness", 1.0)
    ms = g.scalar("MetalScale", 0.0)
    rs = g.scalar("RoughScale", 1.0)
    base = g.custom(TINT + "float m = lerp(0.78, 1.14, N1.r) * lerp(0.90, 1.08, N2.g);\nfloat streak = lerp(1.0, lerp(0.86, 1.04, N2.b), Dirt);\n"
                    "return D * tint * m * streak * Br * lerp(1.0, 0.6, Wet);", 3,
                    D=(d, "RGB"), VC=g.vc, VA=(g.vc, "A"), IT=g.it, N1=(g.noise, "RGB"), N2=(g.noise2, "RGB"), Br=br, Wet=g.wet, Dirt=g.scalar("Dirt", 1.0))
    g.out(base, MP.MP_BASE_COLOR)
    g.out(n, MP.MP_NORMAL, "RGB")
    g.out(g.custom("return lerp(saturate(A.g * Rs), 0.12, Wet * 0.8);", 1, A=(a, "RGB"), Rs=rs, Wet=g.wet), MP.MP_ROUGHNESS)
    g.out(g.custom("return A.b * Ms;", 1, A=(a, "RGB"), Ms=ms), MP.MP_METALLIC)
    g.out(a, MP.MP_AMBIENT_OCCLUSION, "R")
    return g.done()


def m_paint():
    g = Graph("M_CityPaint")
    g.common()
    g.out(g.custom(TINT + "return tint * lerp(0.86, 1.06, N2.g) * Br;", 3, VC=g.vc, VA=(g.vc, "A"), IT=g.it, N2=(g.noise2, "RGB"), Br=g.scalar("Brightness", 1.0)), MP.MP_BASE_COLOR)
    g.out(g.custom("return lerp(saturate(R * lerp(0.85, 1.15, N2.r)), 0.1, Wet * 0.6);", 1, R=g.scalar("Roughness", 0.55), N2=(g.noise2, "RGB"), Wet=g.wet), MP.MP_ROUGHNESS)
    g.out(g.scalar("Metallic", 0.0), MP.MP_METALLIC)
    g.out(g.custom(TINT + "return tint * (E0 + E1 * Night);", 3, VC=g.vc, VA=(g.vc, "A"), IT=g.it, E0=g.scalar("Emissive", 0.0), E1=g.scalar("EmissiveNight", 0.0), Night=g.night), MP.MP_EMISSIVE_COLOR)
    return g.done()


def m_carpaint():
    g = Graph("M_CarPaint")
    g.common()
    col = g.e(unreal.MaterialExpressionVectorParameter, parameter_name="Color", default_value=unreal.LinearColor(0.55, 0.06, 0.05, 1))
    g.out(g.custom("return C.rgb * VC * lerp(0.94, 1.03, N2.g);", 3, C=col, VC=g.vc, N2=(g.noise2, "RGB")), MP.MP_BASE_COLOR)
    g.out(g.custom("return lerp(R, 0.08, Wet * 0.5);", 1, R=g.scalar("Roughness", 0.24), Wet=g.wet), MP.MP_ROUGHNESS)
    g.out(g.scalar("Metallic", 0.35), MP.MP_METALLIC)
    return g.done()


HASH = "float h = frac(sin(dot(floor(WP.xyz / 170.0), float3(12.9898, 78.233, 37.719))) * 43758.5453);\nfloat r = R > 0.0001 ? frac(R * 7.31) : h;\n"


def m_glass():
    g = Graph("M_CityGlass")
    g.common()
    g.out(g.custom(HASH + "float2 uv = frac(UV);\nfloat3 c = Tint.rgb * lerp(0.75, 1.15, r);\nfloat blind = step(0.72, frac(r * 5.3)) * step(uv.y, 0.35 + 0.3 * frac(r * 9.1));\n"
                   "return lerp(c, float3(0.62, 0.58, 0.5), blind * 0.8);", 3, WP=g.wp, R=g.rnd, UV=g.uv,
                   Tint=g.e(unreal.MaterialExpressionVectorParameter, parameter_name="Tint", default_value=unreal.LinearColor(0.20, 0.24, 0.28, 1))), MP.MP_BASE_COLOR)
    g.out(g.custom(HASH + "float blind = step(0.72, frac(r * 5.3));\nreturn lerp(M, 0.0, blind);", 1, WP=g.wp, R=g.rnd, M=g.scalar("Metallic", 0.85)), MP.MP_METALLIC)
    g.out(g.scalar("Roughness", 0.07), MP.MP_ROUGHNESS)
    g.out(g.custom(HASH + "float2 uv = frac(UV);\nfloat lit = step(r, Share) * Night;\nfloat3 col = lerp(float3(1.0, 0.70, 0.40), float3(0.80, 0.88, 1.0), step(0.86, frac(r * 13.7)));\n"
                   "float shade = lerp(0.45, 1.0, smoothstep(0.0, 0.6, uv.y)) * lerp(0.7, 1.0, frac(r * 3.1));\nreturn col * lit * shade * Power;", 3,
                   WP=g.wp, R=g.rnd, UV=g.uv, Night=g.night, Share=g.scalar("LitShare", 0.4), Power=g.scalar("Power", 5.0)), MP.MP_EMISSIVE_COLOR)
    return g.done()


def m_facade():
    g = Graph("M_CityFacade")
    g.common()
    pre = ("float2 uv = float2(UV.x, -UV.y);\nfloat2 c = floor(uv);\nfloat2 f = frac(uv);\nfloat gf = step(uv.y, 0.0);\n"
           "float h = frac(sin(dot(c + floor(WP.xy / 700.0) * 3.0, float2(12.9898, 78.233))) * 43758.5453);\n"
           "float wx = smoothstep(0.21, 0.25, f.x) * (1.0 - smoothstep(0.75, 0.79, f.x));\nfloat wy = smoothstep(0.24, 0.28, f.y) * (1.0 - smoothstep(0.80, 0.84, f.y));\n"
           "float win = wx * wy * (1.0 - gf);\nfloat sx = smoothstep(0.06, 0.10, f.x) * (1.0 - smoothstep(0.90, 0.94, f.x));\nfloat shop = gf * sx * step(f.y, 0.86);\n")
    g.out(g.custom(pre + "float fx = smoothstep(0.17, 0.21, f.x) * (1.0 - smoothstep(0.79, 0.83, f.x));\nfloat fy = smoothstep(0.20, 0.24, f.y) * (1.0 - smoothstep(0.84, 0.88, f.y));\n"
                   "float frame = saturate(fx * fy - win) * (1.0 - gf);\nfloat3 wall = VC * lerp(0.80, 1.12, N1.r) * lerp(0.92, 1.06, N2.g) * lerp(1.0, 0.8, gf);\n"
                   "wall = lerp(wall, wall * 1.18 + 0.03, frame * step(VA, 0.6));\nfloat band = step(0.955, f.y) * (1.0 - gf);\nwall *= lerp(1.0, 0.86, band);\n"
                   "float3 glass = lerp(float3(0.05, 0.07, 0.09), float3(0.16, 0.20, 0.24), h);\nfloat3 shopc = lerp(float3(0.07, 0.07, 0.08), float3(0.30, 0.20, 0.12), step(0.5, h));\n"
                   "float mull = step(abs(f.x - 0.5), 0.012) + step(abs(f.y - 0.56), 0.012);\nglass = lerp(glass, wall * 1.1, saturate(mull) * 0.8);\n"
                   "return lerp(lerp(wall, glass, win), shopc, shop);", 3, UV=g.uv, WP=g.wp, VC=g.vc, VA=(g.vc, "A"), N1=(g.noise, "RGB"), N2=(g.noise2, "RGB")), MP.MP_BASE_COLOR)
    g.out(g.custom(pre + "return lerp(0.88, 0.12, saturate(win + shop));", 1, UV=g.uv, WP=g.wp), MP.MP_ROUGHNESS)
    g.out(g.custom(pre + "return saturate(win) * 0.6;", 1, UV=g.uv, WP=g.wp), MP.MP_METALLIC)
    g.out(g.custom(pre + "float lit = step(h, 0.38) * win + shop * step(frac(h * 7.7), 0.7);\nfloat3 col = lerp(float3(1.0, 0.70, 0.40), float3(0.80, 0.88, 1.0), step(0.85, frac(h * 13.7)));\n"
                   "return col * lit * Night * 4.0;", 3, UV=g.uv, WP=g.wp, Night=g.night), MP.MP_EMISSIVE_COLOR)
    return g.done()


def m_atlas(name, texture, cols, rows, two_sided=False, wave=False):
    g = Graph(name, two_sided=two_sided)
    g.common()
    uv = g.custom(f"float2 uv = frac(UV);\nfloat i = floor(frac(R * 0.9999) * {cols * rows}.0);\nfloat2 cell = float2(fmod(i, {cols}.0), floor(i / {cols}.0));\n"
                  f"return (cell + uv) / float2({cols}.0, {rows}.0);", 2, UV=g.uv, R=g.rnd)
    d = g.e(unreal.MaterialExpressionTextureSample, texture=texture, sampler_type=ST.SAMPLERTYPE_COLOR)
    g.c(uv, d, "UVs")
    g.out(g.custom("return D * lerp(0.85, 1.05, N2.g);", 3, D=(d, "RGB"), N2=(g.noise2, "RGB")), MP.MP_BASE_COLOR)
    g.out(g.scalar("Roughness", 0.6), MP.MP_ROUGHNESS)
    g.out(g.custom("return D * (E0 + E1 * Night);", 3, D=(d, "RGB"), E0=g.scalar("Emissive", 0.0), E1=g.scalar("EmissiveNight", 1.2), Night=g.night), MP.MP_EMISSIVE_COLOR)
    if wave:
        t = g.e(unreal.MaterialExpressionTime)
        g.out(g.custom("float2 uv = frac(UV);\nfloat a = uv.x * uv.x;\nreturn float3(0.0, sin(T * 3.1 + uv.x * 7.0) * 14.0 * a, sin(T * 2.3 + uv.x * 5.0) * 6.0 * a);", 3, UV=g.uv, T=t), MP.MP_WORLD_POSITION_OFFSET)
    return g.done()


def m_leaves():
    g = Graph("M_CityLeaves", two_sided=True, blend_mode=unreal.BlendMode.BLEND_MASKED, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    g.common()
    d = g.e(unreal.MaterialExpressionTextureSample, texture=tex("Leaves"), sampler_type=ST.SAMPLERTYPE_COLOR)
    g.c(g.uv, d, "UVs")
    col = g.custom("return D * VC * lerp(float3(1,1,1), IT, 0.6) * lerp(0.8, 1.1, N1.g) * 0.75;", 3, D=(d, "RGB"), VC=g.vc, IT=g.it, N1=(g.noise, "RGB"))
    g.out(col, MP.MP_BASE_COLOR)
    g.out(g.custom("return C * float3(0.9, 1.0, 0.45) * 0.85;", 3, C=col), MP.MP_SUBSURFACE_COLOR)
    g.out(d, MP.MP_OPACITY_MASK, "A")
    g.out(g.const(0.62), MP.MP_ROUGHNESS)
    return g.done()


def instance(name, parent, scalars=None, textures=None, vectors=None):
    path = f"{C}/Materials/{name}"
    mi = eal.load_asset(path) if eal.does_asset_exist(path) else U.tools.create_asset(name, f"{C}/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", parent)
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(mi, k, v)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
    eal.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi


def m_cloth():
    """Two-colour retint for clothing textures: saturated areas take TintA, neutral areas TintB. Used at run time on pedestrians' clothes."""
    g = Graph("M_ClothTint", used_with_skeletal_mesh=True, used_with_nanite=False, used_with_instanced_static_meshes=False)
    d = g.sample("BaseColor", tex("plaster_d"), ST.SAMPLERTYPE_COLOR)
    n = g.sample("Normal", tex("plaster_n"), ST.SAMPLERTYPE_NORMAL)
    ta = g.e(unreal.MaterialExpressionVectorParameter, parameter_name="TintA", default_value=unreal.LinearColor(0.3, 0.3, 0.3, 1))
    tb = g.e(unreal.MaterialExpressionVectorParameter, parameter_name="TintB", default_value=unreal.LinearColor(0.7, 0.7, 0.7, 1))
    g.out(g.custom("float mx = max(D.r, max(D.g, D.b));\nfloat mn = min(D.r, min(D.g, D.b));\nfloat sat = saturate((mx - mn) / max(mx, 0.02) * 1.6);\n"
                   "float lum = dot(D, float3(0.3, 0.59, 0.11));\nfloat v = saturate(lum * Gain + Lift);\nreturn lerp(D, lerp(TB.rgb, TA.rgb, sat) * v, Amount);", 3,
                   D=(d, "RGB"), TA=ta, TB=tb, Gain=g.scalar("Gain", 1.5), Lift=g.scalar("Lift", 0.05), Amount=g.scalar("Amount", 1.0)), MP.MP_BASE_COLOR)
    g.out(n, MP.MP_NORMAL, "RGB")
    g.out(g.scalar("Roughness", 0.86), MP.MP_ROUGHNESS)
    return g.done()


SURF = {"shutter": {"MetalScale": 1.0}, "corrugated": {"MetalScale": 1.0}, "asphalt": {"Brightness": 0.85, "Dirt": 0.6}, "grass": {"Dirt": 0.0, "Brightness": 0.9},
        "lead": {"RoughScale": 0.75, "Brightness": 1.0}, "marble": {"RoughScale": 0.8}, "roadpaint": {}}


def build_materials():
    ensure_mpc()
    surf, paint, glass, facade = m_surface(), m_paint(), m_glass(), m_facade()
    sign = m_atlas("M_CitySign", tex("Signs"), 8, 8)
    poster = m_atlas("M_CityPoster", tex("Posters"), 4, 2)
    flag = m_atlas("M_CityFlag", tex("Flag"), 1, 1, two_sided=True, wave=True)
    mel.set_material_instance_scalar_parameter_value  # noqa (keeps the API reference near its use below)
    leaves = m_leaves()
    with open(os.path.join(TEX_SRC, "textures.json"), encoding="utf-8") as f:
        info = json.load(f)
    for slot, t in info.items():
        instance(f"MI_{slot}", surf, {"InvSize": 1.0 / t["size_m"], **SURF.get(slot, {})},
                 {"Diffuse": tex(f"{slot}_d"), "Normal": tex(f"{slot}_n"), "ARM": tex(f"{slot}_arm")})
    instance("MI_carpaint", m_carpaint())
    instance("MI_paint", paint, {"Roughness": 0.5})
    instance("MI_metal", paint, {"Roughness": 0.38, "Metallic": 1.0})
    instance("MI_gold", paint, {"Roughness": 0.22, "Metallic": 1.0})
    instance("MI_fabric", paint, {"Roughness": 0.92})
    instance("MI_rubber", paint, {"Roughness": 0.8, "Brightness": 0.7})
    instance("MI_roadpaint", paint, {"Roughness": 0.65, "Brightness": 0.82})
    instance("MI_lampglass", paint, {"Roughness": 0.3, "Emissive": 0.05, "EmissiveNight": 60.0})
    instance("MI_siglight", paint, {"Roughness": 0.3, "Emissive": 0.35, "EmissiveNight": 5.0})
    instance("MI_glass_window", glass)
    instance("MI_glass_shop", glass, {"LitShare": 0.85, "Power": 7.0, "Metallic": 0.7}, vectors={"Tint": (0.10, 0.11, 0.12, 1)})
    instance("MI_glass_clear", glass, {"LitShare": 0.0}, vectors={"Tint": (0.30, 0.36, 0.40, 1)})
    instance("MI_farfacade", facade)
    instance("MI_sign", sign)
    instance("MI_poster", poster, {"EmissiveNight": 0.0})
    instance("MI_flag", flag, {"EmissiveNight": 0.3})
    instance("MI_leaves", leaves)
    log("materials built")


def material_map():
    out = {}
    for a in eal.list_assets(f"{C}/Materials", recursive=False):
        n = a.split("/")[-1].split(".")[0]
        if n.startswith("MI_"):
            out[n[3:]] = eal.load_asset(a.split(".")[0])
    return out


# --------------------------------------------------------------------------------------------------------------- meshes
NO_COLLISION_KIT = ("ST_catenary", "ST_fishrod", "ST_flag", "ST_umbrella", "ST_railing")


def import_meshes():
    mats = material_map()
    fallback = mats["paint"]
    lib = unreal.IstanbulGeoEditorLibrary
    files = sorted(glob.glob(os.path.join(OUT, "meshes", "*.ilcm")))
    only = [x for x in os.environ.get("ILC_MESH_FILTER", "").split(",") if x]  # e.g. Kit_CAR,Kit_BOAT: re-import just these
    if only:
        files = [f for f in files if any(os.path.basename(f).startswith(x) for x in only)]
    n = 0
    for i, f in enumerate(files):
        name = os.path.splitext(os.path.basename(f))[0]
        kit = name.startswith("Kit_")
        piece = name[4:]
        collide = (not kit and name not in ("Hero_BackdropCity", "Hero_BackdropLand", "Hero_BosphorusBridge", "Hero_MetroBridge")) or \
                  (kit and piece.startswith("ST_") and piece not in NO_COLLISION_KIT)
        exact = name.startswith("Ground_") or name in ("Hero_GalataBridge", "Hero_GalataTower", "Hero_MaidensTower") or kit
        sm = lib.import_city_mesh(f, f"{C}/Meshes/SM_{name}", mats, fallback, True, collide, exact)
        if sm is None:
            log(f"mesh failed: {name}")
            continue
        n += 1
        if i % 40 == 39:
            saved = lib.save_city_packages(C)
            log(f"meshes {i + 1}/{len(files)} (saved {saved})")
            unreal.SystemLibrary.collect_garbage()
    lib.save_city_packages(C)
    log(f"meshes: {n}")


# ------------------------------------------------------------------------------------------------------------------ map
def mesh(name):
    path = f"{C}/Meshes/SM_{name}"
    return eal.load_asset(path) if eal.does_asset_exist(path) else None


def place(name, label, folder, at=(0, 0, 0), yaw=0.0, shadow=True):
    sm = mesh(name)
    if sm is None:
        return None
    a = U.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*at), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    a.static_mesh_component.set_static_mesh(sm)
    a.static_mesh_component.set_editor_property("cast_shadow", shadow)
    a.set_actor_label(label)
    a.set_folder_path(folder)
    return a


def build_map():
    with open(os.path.join(OUT, "city.json"), encoding="utf-8") as f:
        city = json.load(f)
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/Maps", C], True)
    if eal.does_asset_exist(MAP_PATH):
        if not U.les.load_level(MAP_PATH):
            raise RuntimeError("load_level failed")
        for actor in U.eas.get_all_level_actors():
            if not isinstance(actor, (unreal.WorldSettings, unreal.Brush)):
                U.eas.destroy_actor(actor)
    elif not U.les.new_level(MAP_PATH):
        raise RuntimeError("new_level failed")

    geo = U.eas.spawn_actor_from_class(unreal.GeoReferencingSystem, unreal.Vector(0, 0, 0))
    geo.set_editor_property("planet_shape", unreal.PlanetShape.FLAT_PLANET)
    geo.set_editor_property("projected_crs", "EPSG:32635")
    geo.set_editor_property("geographic_crs", "EPSG:4326")
    geo.set_editor_property("origin_location_in_projected_crs", False)
    geo.set_editor_property("origin_latitude", 41.02563)
    geo.set_editor_property("origin_longitude", 28.97416)
    geo.set_editor_property("origin_altitude", 0.0)
    geo.set_actor_label("GeoReferencingSystem")
    geo.set_folder_path("Geo")

    n = 0
    for t in city["tiles"]:
        for kind in ("Ground", "Bldg"):
            if place(f"{kind}_{t['name']}", f"{kind}_{t['name']}", f"City/{kind}"):
                n += 1
    for h in city["hero"]:
        far = h["name"].startswith("Backdrop")
        if place(f"Hero_{h['name']}", h["name"], "City/Landmarks", h["at"], h["yaw"], shadow=h["name"] != "BackdropLand"):
            n += 1
    log(f"placed {n} mesh actors")

    owner = U.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
    owner.set_actor_label("CityProps")
    owner.set_folder_path("City")
    groups = {}
    for f in glob.glob(os.path.join(OUT, "inst", "*.bin")):
        groups.setdefault(os.path.basename(f)[:-4].split("__")[1], []).append(f)
    total = 0
    for piece, files in sorted(groups.items()):
        sm = mesh(f"Kit_{piece}")
        if sm is None:
            log(f"no mesh for instances of {piece}")
            continue
        small = piece.startswith(("W_", "P_", "S_"))
        collide = piece.startswith("ST_") and piece not in NO_COLLISION_KIT
        total += unreal.IstanbulGeoEditorLibrary.add_city_instances(owner, sm, files, f"ISM_{piece}", collide, 0.0, not piece.startswith("P_antenna"))
    log(f"instances: {total} in {len(groups)} components")

    # Water: gameplay volume + Water plugin surface over the whole Bosphorus / Golden Horn / Marmara view.
    w = city["water"]
    cx, cy = 150000.0, 80000.0
    depth = 3000.0
    vol_class = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulWaterVolume")
    vol = U.eas.spawn_actor_from_class(vol_class, unreal.Vector(cx, cy, -depth * 0.5))
    vol.set_actor_scale3d(unreal.Vector(30000.0, 30000.0, depth / 100.0))
    vol.set_actor_label("WaterVolume_Bosphorus")
    vol.set_folder_path("Water")
    wb = U.eas.spawn_actor_from_class(unreal.WaterBodyCustom, unreal.Vector(cx, cy, 0.0))
    comp = wb.get_component_by_class(unreal.WaterBodyCustomComponent)
    comp.set_editor_property("water_mesh_override", eal.load_asset(U.PLANE))
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    wb.set_actor_scale3d(unreal.Vector(40000.0, 40000.0, 1.0))
    mi = eal.load_asset(f"{U.WATER_DIR}/MI_Water_Bosphorus") or U.ensure_bosphorus_water_material()
    if mi:
        wb.set_water_material(mi)
    zones = [a for a in U.eas.get_all_level_actors() if isinstance(a, unreal.WaterZone)]
    zone = zones[0] if zones else U.eas.spawn_actor_from_class(unreal.WaterZone, unreal.Vector(cx, cy, 0.0))
    zone.set_actor_location(unreal.Vector(cx, cy, 0.0), False, False)
    zone.set_editor_property("zone_extent", unreal.Vector2D(4000000.0, 4000000.0))
    zone.set_actor_label("WaterZone_Bosphorus")
    zone.set_folder_path("Water")
    wb.set_actor_label("WaterSurface_Bosphorus")
    wb.set_folder_path("Water")

    sp = city["spawn"]
    ps = U.eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(*sp["at"]), unreal.Rotator(roll=0.0, pitch=0.0, yaw=sp["yaw"]))
    ps.set_actor_label("PlayerStart_KarakoySahil")
    bt = city["boat"]
    boat = U.eas.spawn_actor_from_class(unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulBoat"), unreal.Vector(*bt["at"]),
                                        unreal.Rotator(roll=0.0, pitch=0.0, yaw=bt["yaw"]))
    boat.set_actor_label("Motorboat_Karakoy")
    boat.set_folder_path("Vehicles")
    car_cls = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulCar")
    types = {"hatch": unreal.IstanbulCarType.HATCHBACK, "sedan": unreal.IstanbulCarType.SEDAN, "taxi": unreal.IstanbulCarType.TAXI, "suv": unreal.IstanbulCarType.SUV,
             "van": unreal.IstanbulCarType.VAN, "bus": unreal.IstanbulCarType.BUS, "moto": unreal.IstanbulCarType.MOTORCYCLE}
    for i, cr in enumerate(city.get("cars", [])):
        car = U.eas.spawn_actor_from_class(car_cls, unreal.Vector(*cr["at"]), unreal.Rotator(roll=0.0, pitch=0.0, yaw=cr["yaw"]))
        car.set_editor_property("car_type", types[cr["type"]])
        car.set_editor_property("paint", unreal.LinearColor(*cr["paint"], 1.0))
        car.set_actor_label(f"Car_{i}_{cr['type']}")
        car.set_folder_path("Vehicles")

    # Simit sellers stand behind their carts.
    import struct
    ped_cls = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulPedestrian")
    nv = 0
    for f in sorted(glob.glob(os.path.join(OUT, "inst", "*__ST_simit.bin"))):
        with open(f, "rb") as fh:
            raw = fh.read()
        for row in struct.iter_unpack("<11f", raw[:len(raw) // 44 * 44]):
            yaw = math.radians(float(row[3]))
            at = unreal.Vector(float(row[0]) - math.cos(yaw) * 115.0, float(row[1]) - math.sin(yaw) * 115.0, float(row[2]) + 100.0)
            v = U.eas.spawn_actor_from_class(ped_cls, at, unreal.Rotator(roll=0.0, pitch=0.0, yaw=float(row[3])))
            v.set_editor_property("ped_role", unreal.PedestrianRole.SIMIT_VENDOR)
            v.set_editor_property("stationary", True)
            v.set_actor_label(f"Simitci_{nv}")
            v.set_folder_path("People/Vendors")
            nv += 1
    log(f"vendors: {nv}")

    # Extra test views near the start: the parked cars and the closest busy street.
    views = list(city["views"])

    def look(name, frm, to, fov=75):
        d = [to[i] - frm[i] for i in range(3)]
        views.append({"name": name, "at": frm, "yaw": math.degrees(math.atan2(d[1], d[0])), "pitch": math.degrees(math.atan2(d[2], math.hypot(d[0], d[1]))), "fov": fov})
    if city.get("cars"):
        c0, c1 = city["cars"][0]["at"], city["cars"][min(2, len(city["cars"]) - 1)]["at"]
        look("Cars", [c0[0] + 700, c0[1] - 500, c0[2] + 130], [c1[0], c1[1], c1[2]])
    with open(os.path.join(OUT, "network.json"), encoding="utf-8") as f:
        net = json.load(f)
    spx, spy = sp["at"][0], sp["at"][1]
    best = None
    for ln in net["lanes"]:
        pts = ln["p"]
        ln_len = sum(math.dist(pts[i][:2], pts[i + 1][:2]) for i in range(len(pts) - 1))
        if ln_len < 9000 or not ln["n"]:
            continue
        d = math.dist(pts[0][:2], (spx, spy))
        if best is None or d < best[0]:
            best = (d, pts)
    if best:
        pts = best[1]
        a0, a1 = pts[0], pts[min(len(pts) - 1, 3)]
        look("Street", [a0[0] + 250, a0[1] + 250, a0[2] + 190], [a1[0], a1[1], a1[2] + 120], 80)
        city["street_view"] = [a0[0], a0[1], a0[2]]
    for v in views:
        cam = U.eas.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(*v["at"]), unreal.Rotator(pitch=v["pitch"], yaw=v["yaw"], roll=0.0))
        cam.camera_component.set_editor_property("field_of_view", v["fov"])
        cam.camera_component.set_editor_property("constrain_aspect_ratio", False)
        cam.set_actor_label(f"Shot_{v['name']}")
        cam.set_folder_path("Test/Shots")
        cam.set_editor_property("tags", [unreal.Name("IstanbulShot"), unreal.Name(v["name"])])

    # Clear summer evening: sun in the west, warm and fairly low (about an hour and a half before sunset).
    sun = U.eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(pitch=-31.0, yaw=14.0, roll=0.0))
    sun.set_actor_label("Sun")
    c = sun.get_component_by_class(unreal.DirectionalLightComponent)
    for k, v in (("mobility", unreal.ComponentMobility.MOVABLE), ("intensity", 9.0), ("light_color", unreal.Color(r=255, g=222, b=186, a=255)), ("atmosphere_sun_light", True),
                 ("dynamic_shadow_distance_movable_light", 80000.0), ("light_source_angle", 0.6)):
        c.set_editor_property(k, v)
    atmo = U.eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    atmo.set_actor_label("SkyAtmosphere")
    sky = U.eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300))
    sky.set_actor_label("SkyLight")
    c = sky.get_component_by_class(unreal.SkyLightComponent)
    for k, v in (("mobility", unreal.ComponentMobility.MOVABLE), ("real_time_capture", True), ("intensity", 5.0)):
        c.set_editor_property(k, v)
    fog = U.eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
    fog.set_actor_label("HeightFog")
    c = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    for k, v in (("fog_density", 0.006), ("fog_height_falloff", 0.06), ("start_distance", 6000.0)):
        c.set_editor_property(k, v)
    ppv = U.eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")
    for k, v in (("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM),
                 ("override_auto_exposure_min_brightness", True), ("auto_exposure_min_brightness", -4.0), ("override_auto_exposure_max_brightness", True), ("auto_exposure_max_brightness", 16.0),
                 ("override_auto_exposure_bias", True), ("auto_exposure_bias", 1.25), ("override_auto_exposure_speed_up", True), ("auto_exposure_speed_up", 20.0), ("override_bloom_intensity", True), ("bloom_intensity", 0.3)):
        s.set_editor_property(k, v)
    ppv.set_editor_property("settings", s)
    ppv.set_actor_label("PostProcess_City")
    for a in (sun, atmo, sky, fog, ppv):
        a.set_folder_path("Lighting")

    import shutil
    data_dir = os.path.join(ROOT, "Content", "City", "Data")
    os.makedirs(data_dir, exist_ok=True)
    for name in ("network.json", "city.json"):
        shutil.copyfile(os.path.join(OUT, name), os.path.join(data_dir, name))

    U.les.save_current_level()
    unreal.IstanbulGeoEditorLibrary.save_city_packages("/Game")
    log(f"saved {MAP_PATH}")


try:
    if "textures" in STAGES:
        import_textures()
    if "materials" in STAGES:
        build_materials()
    if "materials" in STAGES or "cloth" in STAGES:
        m_cloth()
        log("cloth material built")
    if "meshes" in STAGES:
        import_meshes()
    if "map" in STAGES:
        build_map()
    log("DONE")
except Exception as exc:
    import traceback
    unreal.log_error("ILC_MAP FAILED: " + repr(exc) + "\n" + traceback.format_exc())
finally:
    unreal.SystemLibrary.quit_editor()
