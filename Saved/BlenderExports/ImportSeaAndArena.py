import os
import math
import unreal

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
mat_factory = unreal.MaterialFactoryNew()

if "__file__" in globals():
    EXPORT_ROOT = os.path.dirname(os.path.abspath(__file__))
else:
    EXPORT_ROOT = os.path.join(
        unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
        "BlenderExports",
    )

ARENA_DIR = "/Game/Environment/Arena"
MAT_DIR = "/Game/Environment/Arena/Materials"
TEX_DIR = "/Game/Environment/Arena/Textures"


def connect_expr(src_node, src_pin, dst_node, dst_pin):
    ok = mel.connect_material_expressions(src_node, src_pin, dst_node, dst_pin)
    if not ok:
        unreal.log_error(f"Failed to connect {src_node.get_name()}.{src_pin} -> {dst_node.get_name()}.{dst_pin}")
    return ok


def connect_prop(src_node, src_pin, prop):
    ok = mel.connect_material_property(src_node, src_pin, prop)
    if not ok:
        unreal.log_error(f"Failed to connect {src_node.get_name()}.{src_pin} -> {prop}")
    return ok


def import_seascape_textures():
    """Import seamless ocean and sculpted glacier PBR textures."""
    if not eal.does_directory_exist(TEX_DIR):
        eal.make_directory(TEX_DIR)

    # (name, is_normal, is_srgb)
    tex_specs = [
        ("T_ArcticOcean_NormalA", True, False),
        ("T_ArcticOcean_NormalB", True, False),
        ("T_ArcticOcean_FoamMask", False, False),
        ("T_ArcticIce_Diffuse", False, True),
        ("T_ArcticIce_Normal", True, False),
        ("T_ArcticSnow_Diffuse", False, True),
        ("T_ArcticSnow_Normal", True, False),
        ("T_ArcticCloud_Noise", False, False),
        ("T_Ocean_Caustics", False, False),
        ("T_FX_SnowPuff", False, True),
    ]
    loaded = {}
    for name, is_normal, is_srgb in tex_specs:
        src_png = os.path.join(EXPORT_ROOT, "Arena", "Textures", f"{name}.png")
        asset_path = f"{TEX_DIR}/{name}"
        if os.path.exists(src_png):
            t = unreal.AssetImportTask()
            t.filename = src_png
            t.destination_path = TEX_DIR
            t.destination_name = name
            t.replace_existing = True
            t.automated = True
            t.save = True
            asset_tools.import_asset_tasks([t])

        tex = eal.load_asset(asset_path)
        if tex:
            if is_normal:
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            else:
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("srgb", is_srgb)
            try:
                tex.post_edit_change()
            except Exception:
                pass
            actual_srgb = tex.get_editor_property("srgb")
            if actual_srgb != is_srgb:
                unreal.log_error(f"Texture {asset_path} sRGB mismatch: expected {is_srgb}, got {actual_srgb}")
            eal.save_asset(asset_path)
            loaded[name] = tex
            unreal.log(f"Imported seascape texture {asset_path} (normal={is_normal}, srgb={actual_srgb})")
    return loaded


def make_ue_mat(folder, name, rgb, roughness=0.6, specular=0.4, emissive=None):
    """Load existing Arena material safely or create a new PBR material if missing."""
    if not eal.does_directory_exist(folder):
        eal.make_directory(folder)
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        # Never call DeleteAllMaterialExpressions on existing assets (crashes UE 5.5 !IsRooted)
        return eal.load_asset(path)

    mat = asset_tools.create_asset(name, folder, unreal.Material, mat_factory)

    col = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, -100)
    col.set_editor_property("constant", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    r = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 60)
    r.set_editor_property("r", roughness)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)

    s = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 140)
    s.set_editor_property("r", specular)
    mel.connect_material_property(s, "", unreal.MaterialProperty.MP_SPECULAR)

    if emissive is not None:
        em = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, 240)
        em.set_editor_property("constant", unreal.LinearColor(emissive[0], emissive[1], emissive[2], 1.0))
        mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(mat)
    eal.save_asset(path)
    return mat


def ensure_arena_materials():
    return {
        "M_Arena_Snow":       make_ue_mat(MAT_DIR, "M_Arena_Snow", (0.94, 0.96, 0.99), 0.78, 0.2),
        "M_Arena_IceRing":    make_ue_mat(MAT_DIR, "M_Arena_IceRing", (0.42, 0.80, 0.96), 0.16, 0.85),
        "M_Arena_IceCliff":   make_ue_mat(MAT_DIR, "M_Arena_IceCliff", (0.09, 0.52, 0.68), 0.28, 0.75),
        "M_Arena_Wood":       make_ue_mat(MAT_DIR, "M_Arena_Wood", (0.36, 0.20, 0.11), 0.82, 0.15),
        "M_Arena_Rope":       make_ue_mat(MAT_DIR, "M_Arena_Rope", (0.70, 0.56, 0.34), 0.88, 0.1),
        "M_Arena_TorchFlame": make_ue_mat(MAT_DIR, "M_Arena_TorchFlame", (1.0, 0.55, 0.12), 0.2, 0.5, emissive=(3.5, 1.5, 0.2)),
        "M_Arena_BannerRed":  make_ue_mat(MAT_DIR, "M_Arena_BannerRed", (0.76, 0.16, 0.18), 0.75, 0.2),
        "M_Arena_BannerCyan": make_ue_mat(MAT_DIR, "M_Arena_BannerCyan", (0.14, 0.62, 0.78), 0.75, 0.2),
        "M_Arena_BannerGold": make_ue_mat(MAT_DIR, "M_Arena_BannerGold", (0.85, 0.68, 0.22), 0.75, 0.2),
    }


def build_glacier_materials(textures):
    """Build textured dual-scale PBR snow, ice, and cliff materials for both bergs and arena."""
    if not eal.does_directory_exist(MAT_DIR):
        eal.make_directory(MAT_DIR)

    mesh_paths = [
        f"{ARENA_DIR}/SM_IcebergArena",
        f"{ARENA_DIR}/SM_AntarcticBerg_Spire",
        f"{ARENA_DIR}/SM_AntarcticBerg_Tabular",
        f"{ARENA_DIR}/SM_AntarcticBerg_Ridge",
        f"{ARENA_DIR}/SM_IceFloe",
    ]
    glacier_names = (
        "M_Glacier_Snow",
        "M_Glacier_Ice",
        "M_Glacier_Cliff",
        "M_Arena_Snow",
        "M_Arena_IceRing",
        "M_Arena_IceCliff",
    )
    for bpath in mesh_paths:
        if eal.does_asset_exist(bpath):
            bm = eal.load_asset(bpath)
            if bm:
                for i in range(len(bm.static_materials)):
                    slot_mat = bm.static_materials[i].material_interface
                    slot_name = str(bm.static_materials[i].material_slot_name)
                    if slot_mat is None or any(g in slot_name for g in ("Glacier", "Snow", "IceRing", "IceCliff")):
                        bm.set_material(i, None)
                eal.save_asset(bpath)

    for gname in glacier_names:
        gpath = f"{MAT_DIR}/{gname}"
        if eal.does_asset_exist(gpath):
            eal.delete_asset(gpath)

    def make_glacier_shader(name, tex_diff, tex_norm, tint, rough_low, rough_high, spec_val, sss_rgb, norm_detail_gain, macro_scale, detail_scale):
        mat = asset_tools.create_asset(name, MAT_DIR, unreal.Material, mat_factory)
        path = f"{MAT_DIR}/{name}"

        def c1(v, x, y):
            n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
            n.set_editor_property("r", float(v))
            return n

        def c3(r, g, b, x, y):
            n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, x, y)
            n.set_editor_property("constant", unreal.LinearColor(float(r), float(g), float(b), 1.0))
            return n

        def op(cls, a, b, x, y):
            n = mel.create_material_expression(mat, cls, x, y)
            connect_expr(a, "", n, "A")
            connect_expr(b, "", n, "B")
            return n

        def lerp(a, b, alpha, x, y):
            n = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
            connect_expr(a, "", n, "A")
            connect_expr(b, "", n, "B")
            connect_expr(alpha, "", n, "Alpha")
            return n

        def samp(tex, is_norm, uv_expr, x, y):
            ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, x, y)
            if tex:
                ts.set_editor_property("texture", tex)
            ts.set_editor_property(
                "sampler_type",
                unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if is_norm else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
            )
            connect_expr(uv_expr, "", ts, "")
            return ts

        def mask_rg(vec, x, y):
            m = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
            m.set_editor_property("r", True)
            m.set_editor_property("g", True)
            m.set_editor_property("b", False)
            m.set_editor_property("a", False)
            connect_expr(vec, "", m, "")
            return m

        def mask_r(vec, x, y):
            m = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
            m.set_editor_property("r", True)
            m.set_editor_property("g", False)
            m.set_editor_property("b", False)
            m.set_editor_property("a", False)
            connect_expr(vec, "", m, "")
            return m

        uv_raw = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1100, -100)
        uv_macro = op(unreal.MaterialExpressionMultiply, uv_raw, c1(macro_scale, -1100, 0), -900, -140)
        uv_detail = op(unreal.MaterialExpressionMultiply, uv_raw, c1(detail_scale, -1100, 120), -900, 100)

        diff_m = samp(tex_diff, False, uv_macro, -680, -280)
        diff_d = samp(tex_diff, False, uv_detail, -680, -80)
        diff_blend = lerp(diff_m, diff_d, c1(0.35, -500, -120), -380, -200)
        base_col = op(unreal.MaterialExpressionMultiply, diff_blend, c3(tint[0], tint[1], tint[2], -380, -340), -180, -240)
        connect_prop(base_col, "", unreal.MaterialProperty.MP_BASE_COLOR)

        norm_m = samp(tex_norm, True, uv_macro, -680, 140)
        norm_d = samp(tex_norm, True, uv_detail, -680, 340)
        n_sum = op(
            unreal.MaterialExpressionAdd,
            op(unreal.MaterialExpressionMultiply, mask_rg(norm_m, -460, 140), c1(0.82, -460, 220), -300, 160),
            op(unreal.MaterialExpressionMultiply, mask_rg(norm_d, -460, 340), c1(norm_detail_gain, -460, 420), -300, 360),
            -120, 240,
        )
        n_vec3 = op(unreal.MaterialExpressionAppendVector, n_sum, c1(1.0, -120, 340), 40, 240)
        n_norm = mel.create_material_expression(mat, unreal.MaterialExpressionNormalize, 200, 240)
        connect_expr(n_vec3, "", n_norm, "VectorInput")
        connect_prop(n_norm, "", unreal.MaterialProperty.MP_NORMAL)

        # Roughness rises smoothly on frosted seams/highlights vs smooth blue ice planes
        diff_r = mask_r(diff_blend, -180, -20)
        r_adj = op(unreal.MaterialExpressionMultiply, op(unreal.MaterialExpressionSubtract, diff_r, c1(0.28, -40, 40), -40, -20), c1(1.85, 80, 40), 100, -20)
        r_clamped = mel.create_material_expression(mat, unreal.MaterialExpressionClamp, 240, -20)
        connect_expr(r_adj, "", r_clamped, "")
        final_rough = lerp(c1(rough_low, 240, 80), c1(rough_high, 240, 140), r_clamped, 400, 40)
        connect_prop(final_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
        connect_prop(c1(spec_val, 400, 160), "", unreal.MaterialProperty.MP_SPECULAR)

        if sss_rgb is not None:
            fres = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, 100, 420)
            fres.set_editor_property("exponent", 3.0)
            fres_glow = op(unreal.MaterialExpressionMultiply, c3(sss_rgb[0], sss_rgb[1], sss_rgb[2], 100, 520), fres, 320, 460)
            ambient_ice = op(unreal.MaterialExpressionMultiply, base_col, c1(0.11, 100, 620), 320, 600)
            em = op(unreal.MaterialExpressionAdd, fres_glow, ambient_ice, 500, 520)
            connect_prop(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

        mel.recompile_material(mat)
        eal.save_asset(path)
        unreal.log(f"Built textured glacier material: {path}")
        return mat

    tex_ice_d = textures.get("T_ArcticIce_Diffuse")
    tex_ice_n = textures.get("T_ArcticIce_Normal")
    tex_snow_d = textures.get("T_ArcticSnow_Diffuse")
    tex_snow_n = textures.get("T_ArcticSnow_Normal")

    return {
        "M_Glacier_Snow":  make_glacier_shader("M_Glacier_Snow",  tex_snow_d, tex_snow_n, (0.99, 0.995, 1.00), 0.58, 0.76, 0.48, (0.015, 0.035, 0.055), 0.42, 1.0, 2.7),
        "M_Glacier_Ice":   make_glacier_shader("M_Glacier_Ice",   tex_ice_d,  tex_ice_n,  (0.92, 0.985, 1.00), 0.14, 0.36, 0.86, (0.075, 0.260, 0.360), 0.52, 0.85, 2.45),
        "M_Glacier_Cliff": make_glacier_shader("M_Glacier_Cliff", tex_ice_d,  tex_ice_n,  (0.62, 0.880, 0.99), 0.10, 0.26, 0.88, (0.050, 0.220, 0.320), 0.55, 0.90, 2.50),
        "M_Arena_Snow":     make_glacier_shader("M_Arena_Snow",     tex_snow_d, tex_snow_n, (0.98, 0.995, 1.00), 0.62, 0.80, 0.32, (0.015, 0.038, 0.055), 0.35, 0.75, 2.40),
        "M_Arena_IceRing":  make_glacier_shader("M_Arena_IceRing",  tex_ice_d,  tex_ice_n,  (0.68, 0.920, 1.00), 0.10, 0.26, 0.88, (0.060, 0.250, 0.350), 0.45, 0.75, 2.30),
        "M_Arena_IceCliff": make_glacier_shader("M_Arena_IceCliff", tex_ice_d,  tex_ice_n,  (0.46, 0.840, 0.98), 0.12, 0.28, 0.86, (0.045, 0.220, 0.320), 0.55, 0.85, 2.40),
    }


def build_arctic_cloud_dome_material(textures):
    """Build ultra-fast Opaque Unlit sky + perspective polar clouds dome shader (~0.15ms GPU, reflects in water!)."""
    if not eal.does_directory_exist(MAT_DIR):
        eal.make_directory(MAT_DIR)

    name = "M_ArcticCloudDome"
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)

    mat = asset_tools.create_asset(name, MAT_DIR, unreal.Material, mat_factory)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", True)
    try:
        mat.set_editor_property("is_sky", True)
    except Exception:
        pass

    def c1(v, x, y):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
        n.set_editor_property("r", float(v))
        return n

    def c3(r, g, b, x, y):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, x, y)
        n.set_editor_property("constant", unreal.LinearColor(float(r), float(g), float(b), 1.0))
        return n

    def op(cls, a, b, x, y):
        n = mel.create_material_expression(mat, cls, x, y)
        connect_expr(a, "", n, "A")
        connect_expr(b, "", n, "B")
        return n

    def lerp(a, b, alpha, x, y):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
        connect_expr(a, "", n, "A")
        connect_expr(b, "", n, "B")
        connect_expr(alpha, "", n, "Alpha")
        return n

    def clamp01(val, x, y):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionClamp, x, y)
        connect_expr(val, "", n, "")
        return n

    def smoothstep(edge0, edge1, val, x, y):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionSmoothStep, x, y)
        n.set_editor_property("const_min", float(edge0))
        n.set_editor_property("const_max", float(edge1))
        connect_expr(val, "", n, "Value")
        return n

    def power(val, exp_val, x, y):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionPower, x, y)
        n.set_editor_property("const_exponent", float(exp_val))
        connect_expr(val, "", n, "Base")
        return n

    def mask_ch(vec, ch, x, y):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
        n.set_editor_property("r", ch == "r")
        n.set_editor_property("g", ch == "g")
        n.set_editor_property("b", ch == "b")
        n.set_editor_property("a", False)
        connect_expr(vec, "", n, "")
        return n

    def mask_rg(vec, x, y):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
        n.set_editor_property("r", True)
        n.set_editor_property("g", True)
        n.set_editor_property("b", False)
        n.set_editor_property("a", False)
        connect_expr(vec, "", n, "")
        return n

    wpos = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, 0)
    cam_pos = mel.create_material_expression(mat, unreal.MaterialExpressionCameraPositionWS, -1400, 120)
    ray_ws = op(unreal.MaterialExpressionSubtract, wpos, cam_pos, -1200, 40)
    ray_dir = mel.create_material_expression(mat, unreal.MaterialExpressionNormalize, -1040, 40)
    connect_expr(ray_ws, "", ray_dir, "VectorInput")

    dir_z = clamp01(mask_ch(ray_dir, "b", -880, 40), -740, 40)
    dir_xy = mask_rg(ray_dir, -880, 200)

    # Clear Polar Sky Dome Gradient: bright ice-white horizon -> clear glacial blue -> deep Antarctic azure zenith
    sky_low = lerp(c3(0.78, 0.90, 0.99, -600, -180), c3(0.32, 0.65, 0.94, -600, -100), smoothstep(0.0, 0.24, dir_z, -580, -20), -420, -140)
    sky_col = lerp(sky_low, c3(0.08, 0.29, 0.68, -600, -20), smoothstep(0.20, 0.85, dir_z, -580, 60), -260, -100)

    # Crisp afternoon sun disc & icy aureole aligned to Polar Sun (-0.510, 0.653, 0.559)
    sun_dot = clamp01(op(unreal.MaterialExpressionDotProduct, ray_dir, c3(-0.510, 0.653, 0.559, -600, 180), -440, 160), -300, 160)
    sun_disc = op(unreal.MaterialExpressionMultiply, power(sun_dot, 950.0, -140, 140), c3(4.5, 4.2, 3.8, -140, 220), 20, 160)
    sun_halo = op(unreal.MaterialExpressionMultiply, power(sun_dot, 18.0, -140, 300), c3(0.28, 0.34, 0.38, -140, 380), 20, 320)
    sky_with_sun = op(unreal.MaterialExpressionAdd, sky_col, op(unreal.MaterialExpressionAdd, sun_disc, sun_halo, 180, 220), 320, 40)

    # Perspective cloud deck projected smoothly across curved sky ray_dir.xy / (dir_z + 0.16)
    cloud_denom = op(unreal.MaterialExpressionAdd, dir_z, c1(0.16, -740, 300), -600, 260)
    cloud_proj = op(unreal.MaterialExpressionDivide, dir_xy, cloud_denom, -440, 260)

    # 1. Main billowing cumulus layer + directional sun-offset sample for 3D puff relief
    uv1_scaled = op(unreal.MaterialExpressionMultiply, cloud_proj, c1(0.22, -300, 400), -180, 380)
    pan1 = mel.create_material_expression(mat, unreal.MaterialExpressionPanner, -40, 380)
    pan1.set_editor_property("speed_x", 0.0036)
    pan1.set_editor_property("speed_y", 0.0018)
    connect_expr(uv1_scaled, "", pan1, "Coordinate")

    # Directional UV offset toward the sun for bright sunlit tops & cool silver undersides
    sun_uv_off = mel.create_material_expression(mat, unreal.MaterialExpressionConstant2Vector, -40, 460)
    sun_uv_off.set_editor_property("r", -0.012)
    sun_uv_off.set_editor_property("g", 0.015)
    pan1_sun = op(unreal.MaterialExpressionAdd, pan1, sun_uv_off, 100, 440)

    # High-altitude delicate cirrus wisp UV
    uv_cirrus = op(unreal.MaterialExpressionMultiply, cloud_proj, c1(0.32, -300, 560), -180, 540)
    pan_cirrus = mel.create_material_expression(mat, unreal.MaterialExpressionPanner, -40, 540)
    pan_cirrus.set_editor_property("speed_x", 0.0020)
    pan_cirrus.set_editor_property("speed_y", -0.0012)
    connect_expr(uv_cirrus, "", pan_cirrus, "Coordinate")

    tex_cl = textures.get("T_ArcticCloud_Noise") or textures.get("T_ArcticOcean_FoamMask")
    s_base = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, 220, 320)
    s_sun = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, 220, 460)
    s_cirrus = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, 220, 600)
    for sx, uv_node in ((s_base, pan1), (s_sun, pan1_sun), (s_cirrus, pan_cirrus)):
        if tex_cl:
            sx.set_editor_property("texture", tex_cl)
        sx.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        connect_expr(uv_node, "", sx, "")

    c_macro = mask_ch(s_base, "r", 400, 300)
    c_puff = mask_ch(s_base, "g", 400, 380)
    c_macro_sun = mask_ch(s_sun, "r", 400, 460)
    c_cirrus = mask_ch(s_cirrus, "b", 400, 600)

    horiz_fade = smoothstep(0.02, 0.22, dir_z, 880, 620)
    cirrus_alpha = op(unreal.MaterialExpressionMultiply, op(unreal.MaterialExpressionMultiply, smoothstep(0.56, 0.88, c_cirrus, 600, 600), c1(0.40, 600, 680), 760, 600), horiz_fade, 920, 600)
    sky_with_cirrus = lerp(sky_with_sun, c3(1.04, 1.07, 1.12, 760, 120), cirrus_alpha, 960, 160)

    c_raw = clamp01(op(unreal.MaterialExpressionAdd, op(unreal.MaterialExpressionMultiply, c_macro, c1(0.76, 460, 360), 560, 320), op(unreal.MaterialExpressionMultiply, c_puff, c1(0.32, 460, 420), 560, 400), 700, 360), 820, 360)
    c_alpha = smoothstep(0.45, 0.77, c_raw, 940, 360)
    final_cloud_alpha = op(unreal.MaterialExpressionMultiply, c_alpha, horiz_fade, 1080, 380)

    # 3D directional self-shadowing: bright snow-white sunlit puffs vs soft cool icy-silver shade
    light_diff = clamp01(op(unreal.MaterialExpressionAdd, op(unreal.MaterialExpressionMultiply, op(unreal.MaterialExpressionSubtract, c_macro, c_macro_sun, 560, 500), c1(3.8, 560, 560), 700, 500), c1(0.52, 700, 560), 840, 500), 960, 500)
    cloud_lit = lerp(c3(0.76, 0.85, 0.94, 840, 220), c3(1.26, 1.28, 1.32, 840, 280), light_diff, 1080, 240)
    sky_final = lerp(sky_with_cirrus, cloud_lit, final_cloud_alpha, 1240, 200)
    connect_prop(sky_final, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(mat)
    eal.save_asset(path)
    unreal.log(f"Built fast Antarctic sky + cloud dome material: {path}")
    return mat


def bind_slots_by_name(sm_asset, mat_map):
    if sm_asset is None:
        return
    for idx, slot in enumerate(sm_asset.static_materials):
        slot_name = str(slot.material_slot_name)
        if slot_name in mat_map:
            sm_asset.set_material(idx, mat_map[slot_name])
            continue
        for key, mat_obj in mat_map.items():
            if key in slot_name or key.replace("M_Arena_", "").replace("M_Glacier_", "") in slot_name:
                sm_asset.set_material(idx, mat_obj)
                break


def build_arctic_ocean_material(ocean_textures):
    """
    Build the Antarctic Ocean shader using 100% native UE5 material nodes:
      - Curved 6-wave multi-directional rolling Gerstner swells (WorldPositionOffset)
      - Analytical macro swell slope + 3 rotated world-space normal layers (Normal)
      - Cold abyssal navy -> Prussian teal -> glacial turquoise SSS -> polar sky Fresnel ->
        lacy whitecaps & warped organic shoreline surf (BaseColor & dynamic Roughness)
    """
    if not eal.does_directory_exist(MAT_DIR):
        eal.make_directory(MAT_DIR)

    name = "M_ArcticOcean_Antarctic"
    path = f"{MAT_DIR}/{name}"

    if eal.does_asset_exist(path):
        sea_path = f"{ARENA_DIR}/SM_ArcticSea"
        if eal.does_asset_exist(sea_path):
            sea_sm = eal.load_asset(sea_path)
            if sea_sm and len(sea_sm.static_materials) > 0:
                sea_sm.set_material(0, None)
                eal.save_asset(sea_path)
        eal.delete_asset(path)

    mat = asset_tools.create_asset(name, MAT_DIR, unreal.Material, mat_factory)

    # Helper factories for clean graph wiring
    def c1(val, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
        n.set_editor_property("r", float(val))
        return n

    def scalar_param(param_name, default_val, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
        n.set_editor_property("parameter_name", param_name)
        n.set_editor_property("default_value", float(default_val))
        return n

    def c2(vx, vy, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant2Vector, x, y)
        n.set_editor_property("r", float(vx))
        n.set_editor_property("g", float(vy))
        return n

    def c3(r, g, b, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, x, y)
        n.set_editor_property("constant", unreal.LinearColor(float(r), float(g), float(b), 1.0))
        return n

    def bin_op(cls, a, b, x=0, y=0):
        n = mel.create_material_expression(mat, cls, x, y)
        connect_expr(a, "", n, "A")
        connect_expr(b, "", n, "B")
        return n

    def add(a, b, x=0, y=0): return bin_op(unreal.MaterialExpressionAdd, a, b, x, y)
    def sub(a, b, x=0, y=0): return bin_op(unreal.MaterialExpressionSubtract, a, b, x, y)
    def mul(a, b, x=0, y=0): return bin_op(unreal.MaterialExpressionMultiply, a, b, x, y)
    def dot(a, b, x=0, y=0): return bin_op(unreal.MaterialExpressionDotProduct, a, b, x, y)
    def append2(a, b, x=0, y=0): return bin_op(unreal.MaterialExpressionAppendVector, a, b, x, y)
    def vmax(a, b, x=0, y=0): return bin_op(unreal.MaterialExpressionMax, a, b, x, y)

    def lerp(a, b, alpha, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
        connect_expr(a, "", n, "A")
        connect_expr(b, "", n, "B")
        connect_expr(alpha, "", n, "Alpha")
        return n

    def smoothstep(edge0, edge1, val, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionSmoothStep, x, y)
        n.set_editor_property("const_min", float(edge0))
        n.set_editor_property("const_max", float(edge1))
        connect_expr(val, "", n, "Value")
        return n

    def clamp01(val, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionClamp, x, y)
        connect_expr(val, "", n, "")
        return n

    def oneminus(val, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionOneMinus, x, y)
        connect_expr(val, "", n, "")
        return n

    def sine(val, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionSine, x, y)
        connect_expr(val, "", n, "")
        return n

    def cosine(val, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionCosine, x, y)
        connect_expr(val, "", n, "")
        return n

    def abs_node(val, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionAbs, x, y)
        connect_expr(val, "", n, "")
        return n

    def power(val, exp_val, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionPower, x, y)
        n.set_editor_property("const_exponent", float(exp_val))
        connect_expr(val, "", n, "Base")
        return n

    def mask_rg(vec, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
        n.set_editor_property("r", True)
        n.set_editor_property("g", True)
        n.set_editor_property("b", False)
        n.set_editor_property("a", False)
        connect_expr(vec, "", n, "")
        return n

    def mask_ch(vec, ch, x=0, y=0):
        n = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
        n.set_editor_property("r", ch == "r")
        n.set_editor_property("g", ch == "g")
        n.set_editor_property("b", ch == "b")
        n.set_editor_property("a", ch == "a")
        connect_expr(vec, "", n, "")
        return n

    # -------------------------------------------------------------------------
    # Arena-centered world XY (LWC-safe float3 minus float3, excluding WPO)
    # -------------------------------------------------------------------------
    wpos = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -2400, 0)
    wpos.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    actor_pos = mel.create_material_expression(mat, unreal.MaterialExpressionActorPositionWS, -2400, 120)
    rel_pos = sub(wpos, actor_pos, -2180, 40)
    rel_xy = mask_rg(rel_pos, -2000, 40)
    raw_time = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -2380, 240)
    wave_speed_param = scalar_param("WaveSpeedScale", 1.0, -2380, 320)
    wave_height_param = scalar_param("WaveHeightScale", 1.0, 460, 340)
    time_node = mul(raw_time, wave_speed_param, -2180, 240)

    zero_xy = c2(0.0, 0.0, -2000, -180)
    arena_dist = bin_op(unreal.MaterialExpressionDistance, rel_xy, zero_xy, -1780, -140)
    cliff_mask = smoothstep(1180.0, 1440.0, arena_dist, -1620, -240)
    open_ocean_boost = lerp(c1(0.62, -1620, -160), c1(1.0, -1620, -100), smoothstep(1440.0, 2050.0, arena_dist, -1780, -220), -1480, -180)
    near_z_fade = mul(cliff_mask, open_ocean_boost, -1340, -210)
    near_h_fade = smoothstep(1420.0, 2100.0, arena_dist, -1520, -100)
    far_fade = oneminus(smoothstep(18500.0, 32500.0, arena_dist, -1520, 0), -1340, 0)

    # Gentle organic spatial domain warp on rel_xy so wave fronts meander smoothly across the sea
    rel_x = mask_ch(rel_xy, "r", -1820, 160)
    rel_y = mask_ch(rel_xy, "g", -1820, 240)
    warp_px = add(mul(rel_y, c1(0.000085, -1720, 120), -1620, 160), mul(time_node, c1(0.028, -1720, 200), -1620, 200), -1480, 170)
    warp_py = sub(mul(rel_x, c1(0.000078, -1720, 280), -1620, 280), mul(time_node, c1(0.022, -1720, 340), -1620, 340), -1480, 300)
    warp_xy = append2(mul(sine(warp_px, -1340, 170), c1(140.0), -1200, 170), mul(cosine(warp_py, -1340, 300), c1(140.0), -1200, 300), -1040, 230)
    warped_xy = add(rel_xy, warp_xy, -880, 160)

    # -------------------------------------------------------------------------
    # 1. Six randomized-direction curved Gerstner Ocean Swells (Cycles Period=1.0)
    # -------------------------------------------------------------------------
    # Balanced realistic Antarctic swells (kept mirrored in IcebergArenaActor::EvaluateOceanWave)
    # (angle_deg, wavelength_cm, amplitude_cm, speed_cps, steepness_q_ratio, phase_cycles)
    wave_specs = [
        (22.0,  640.0,  7.5,  0.34, 0.48, 0.11),
        (79.0,  1120.0, 13.5, 0.26, 0.50, 0.37),
        (141.0, 1780.0, 19.5, 0.20, 0.48, 0.63),
        (207.0, 2680.0, 25.0, 0.15, 0.44, 0.24),
        (274.0, 4100.0, 27.5, 0.11, 0.38, 0.81),
        (331.0, 6200.0, 21.0, 0.08, 0.32, 0.49),
    ]

    sum_dxy = None
    sum_dz = None
    sum_slope_xy = None

    for idx, (ang_deg, wl, amp, speed_cps, steep_q, phase0) in enumerate(wave_specs):
        wy = 420 + idx * 170
        rad = math.radians(ang_deg)
        dx = math.cos(rad)
        dy = math.sin(rad)

        freq_vec = c2(dx / wl, dy / wl, -900, wy)
        dot_pos = dot(warped_xy, freq_vec, -720, wy)
        t_term = mul(time_node, c1(speed_cps, -720, wy + 70), -580, wy + 50)
        ph_shift = add(sub(dot_pos, t_term, -440, wy), c1(phase0, -440, wy + 70), -300, wy)

        s_wave = sine(ph_shift, -150, wy - 20)
        c_wave = cosine(ph_shift, -150, wy + 60)

        dz_i = mul(s_wave, c1(amp, -20, wy - 20), 110, wy - 20)
        q_amp = (steep_q * wl) / (2.0 * math.pi * 6.0)
        q_amp = min(q_amp, amp * 1.15)
        horiz_scale = mul(c_wave, c2(q_amp * dx, q_amp * dy, -20, wy + 60), 110, wy + 60)

        # Strong analytical swell slope contribution so lighting carves troughs & crests clearly
        slope_mag = -(2.0 * math.pi * amp / wl) * 1.85
        slope_i = mul(c_wave, c2(slope_mag * dx, slope_mag * dy, -20, wy + 120), 110, wy + 120)

        sum_dz = dz_i if sum_dz is None else add(sum_dz, dz_i, 280, wy - 20)
        sum_dxy = horiz_scale if sum_dxy is None else add(sum_dxy, horiz_scale, 280, wy + 60)
        sum_slope_xy = slope_i if sum_slope_xy is None else add(sum_slope_xy, slope_i, 280, wy + 120)

    final_dxy = mul(mul(sum_dxy, wave_height_param, 460, 580), mul(near_h_fade, far_fade, 460, 520), 660, 560)
    final_dz = mul(mul(sum_dz, wave_height_param, 460, 410), mul(near_z_fade, far_fade, 460, 460), 660, 440)
    wpo_vec = append2(final_dxy, final_dz, 840, 480)
    if hasattr(unreal.MaterialProperty, "MP_WORLD_POSITION_OFFSET"):
        connect_prop(wpo_vec, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    elif hasattr(unreal, "IcebergArenaActor") and hasattr(unreal.IcebergArenaActor, "connect_material_world_position_offset"):
        if not unreal.IcebergArenaActor.connect_material_world_position_offset(mat, wpo_vec):
            unreal.log_error("Failed to connect WorldPositionOffset via IcebergArenaActor bridge")
    else:
        unreal.log_warning("Compile C++ (Ctrl+Alt+F11) first, then re-run ImportSeaAndArena.py to wire 3D Gerstner WorldPositionOffset.")

    # Normalized wave crest factor [0..1] calibrated for natural rolling Antarctic swells
    crest_raw = mul(add(sum_dz, c1(34.0, 450, 260), 600, 260), c1(1.0 / 92.0, 600, 320), 750, 260)
    crest_factor = clamp01(crest_raw, 900, 260)

    # -------------------------------------------------------------------------
    # 2. Rotated cross-scrolling World-Space UVs & Ocean Textures
    # -------------------------------------------------------------------------
    def make_rotated_uv(scale_cm, angle_deg, speed_x, speed_y, ux, uy):
        rad = math.radians(angle_deg)
        c = math.cos(rad) / scale_cm
        s = math.sin(rad) / scale_cm
        u_proj = dot(rel_xy, c2(c, -s, ux, uy), ux + 170, uy)
        v_proj = dot(rel_xy, c2(s, c, ux, uy + 60), ux + 170, uy + 60)
        rot_uv = append2(u_proj, v_proj, ux + 330, uy + 20)
        pan = mel.create_material_expression(mat, unreal.MaterialExpressionPanner, ux + 490, uy + 20)
        pan.set_editor_property("speed_x", float(speed_x))
        pan.set_editor_property("speed_y", float(speed_y))
        connect_expr(rot_uv, "", pan, "Coordinate")
        return pan

    tex_na = ocean_textures.get("T_ArcticOcean_NormalA")
    tex_nb = ocean_textures.get("T_ArcticOcean_NormalB")
    tex_fm = ocean_textures.get("T_ArcticOcean_FoamMask")
    tex_caus = ocean_textures.get("T_Ocean_Caustics")

    def sample_tex(tex_obj, is_normal, param_name, uv_expr, sx, sy):
        if param_name:
            ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, sx, sy)
            ts.set_editor_property("parameter_name", param_name)
        else:
            ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, sx, sy)
        if tex_obj:
            ts.set_editor_property("texture", tex_obj)
        ts.set_editor_property(
            "sampler_type",
            unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if is_normal else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
        )
        connect_expr(uv_expr, "", ts, "")
        return ts

    uv_na1 = make_rotated_uv(2400.0, 18.0, 0.030, 0.018, -1700, -560)
    uv_na2 = make_rotated_uv(1150.0, -52.0, -0.040, 0.032, -1700, -420)
    uv_nb1 = make_rotated_uv(440.0, 37.0, 0.068, -0.052, -1700, -280)
    uv_fm1 = make_rotated_uv(3100.0, 11.0, 0.016, 0.012, -1700, -860)
    uv_fm2 = make_rotated_uv(840.0, -41.0, -0.032, 0.026, -1700, -720)
    uv_c1 = make_rotated_uv(420.0, 14.0, 0.022, 0.015, -1700, -1140)
    uv_c2 = make_rotated_uv(660.0, -37.0, -0.017, 0.019, -1700, -1000)

    samp_na1 = sample_tex(tex_na, True, "OceanNormalA", uv_na1, -1040, -560)
    samp_na2 = sample_tex(tex_na, True, "", uv_na2, -1040, -420)
    samp_nb1 = sample_tex(tex_nb, True, "OceanNormalB", uv_nb1, -1040, -280)
    samp_fm1 = sample_tex(tex_fm, False, "", uv_fm1, -1040, -860)
    samp_fm2 = sample_tex(tex_fm, False, "FoamMask", uv_fm2, -1040, -720)
    samp_c1 = sample_tex(tex_caus or tex_fm, False, "OceanCausticsA", uv_c1, -1040, -1140)
    samp_c2 = sample_tex(tex_caus or tex_fm, False, "", uv_c2, -1040, -1000)

    # Combine real rolling Gerstner swell slope + lively 3-layer liquid surface ripples
    chop_fade = oneminus(smoothstep(9500.0, 26000.0, arena_dist, -600, -140), -420, -140)
    swell_xy = mul(mul(sum_slope_xy, far_fade, 460, 740), c2(1.25, 1.25, 460, 820), 620, 740)
    raw_chop_xy = add(
        mul(mask_rg(samp_na1, -820, -560), c2(0.24, 0.24, -820, -490), -640, -540),
        add(
            mul(mask_rg(samp_na2, -820, -420), c2(0.18, 0.18, -820, -350), -640, -400),
            mul(mask_rg(samp_nb1, -820, -280), c2(0.11, 0.11, -820, -210), -640, -260),
            -440, -340,
        ),
        -260, -420,
    )
    chop_xy = mul(raw_chop_xy, chop_fade, 500, -280)
    total_norm_xy = add(chop_xy, swell_xy, 760, -200)
    final_norm = mel.create_material_expression(mat, unreal.MaterialExpressionNormalize, 1040, -200)
    connect_expr(append2(total_norm_xy, c1(1.0, 760, -100), 900, -200), "", final_norm, "VectorInput")
    connect_prop(final_norm, "", unreal.MaterialProperty.MP_NORMAL)

    # -------------------------------------------------------------------------
    # 3. Photorealistic Physically-Based Ocean Palette (Linear-Space, ZERO Neon Emissive Wash)
    # -------------------------------------------------------------------------
    col_trough = c3(0.005, 0.088, 0.145, 420, -760)
    col_mid = c3(0.015, 0.245, 0.340, 420, -680)
    col_crest = c3(0.045, 0.420, 0.485, 420, -600)
    col_deep = c3(0.004, 0.068, 0.205, 420, -520)
    col_foam = c3(0.880, 0.940, 0.980, 420, -440)

    # Rich trough-to-crest absorption depth + subtle translucent rim near iceberg cliff
    far_band = smoothstep(5000.0, 19500.0, arena_dist, 420, -840)
    wave_body = lerp(col_trough, col_mid, smoothstep(0.18, 0.72, crest_factor, 560, -720), 700, -740)
    crest_sss_alpha = clamp01(add(
        mul(power(smoothstep(0.42, 0.92, crest_factor, 560, -640), 1.5, 680, -640), c1(0.75, 680, -580), 800, -640),
        mul(oneminus(smoothstep(1380.0, 2600.0, arena_dist, 560, -820), 700, -820), c1(0.42, 700, -880), 820, -840),
        920, -740), 1040, -740)
    near_water = lerp(wave_body, col_crest, crest_sss_alpha, 1140, -720)
    water_body = lerp(near_water, col_deep, far_band, 1280, -700)

    # Whisper-subtle natural underwater sunlight refraction inside BaseColor only (no glowing grid!)
    ca_r = mask_ch(samp_c1, "r", -820, -1140)
    ca_g = mask_ch(samp_c2, "g", -820, -1040)
    ca_raw = mul(ca_r, ca_g, -540, -1080)
    caustic_web = power(clamp01(mul(ca_raw, c1(1.35, -360, -1080), -200, -1080), 60, -1080), 1.6, 220, -1080)

    fres_clear = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, 1180, -400)
    fres_clear.set_editor_property("exponent", 4.2)
    downward_clarity = mul(oneminus(fres_clear, 1340, -400), oneminus(smoothstep(1800.0, 5200.0, arena_dist, 1180, -320), 1340, -320), 1500, -360)
    caustic_subtle = clamp01(mul(caustic_web, mul(downward_clarity, c1(0.14, 1500, -440), 1660, -440), 1800, -520), 1900, -520)
    water_lit = lerp(water_body, c3(0.085, 0.540, 0.590, 1640, -640), caustic_subtle, 1940, -680)

    # Organic lacy seafoam at steep wave peaks and natural shoreline lapping against the iceberg cliff
    fm1_g = mask_ch(samp_fm1, "g", -820, -860)
    fm2_r = mask_ch(samp_fm2, "r", -820, -720)
    lacy_foam = clamp01(mul(fm2_r, add(c1(0.36), mul(fm1_g, c1(0.68), -560, -860), -420, -840), -260, -780), -100, -780)
    crest_wc = mul(mul(smoothstep(0.62, 0.90, crest_factor, 120, -860), power(smoothstep(0.28, 0.78, lacy_foam, 120, -760), 1.35, 220, -760), 340, -820), c1(0.72), 480, -820)

    shore_warp = add(
        mul(sub(fm1_g, c1(0.5), -260, -960), c1(190.0), -100, -960),
        mul(sub(crest_factor, c1(0.45), -260, -1040), c1(110.0), -100, -1040),
        60, -1000,
    )
    shore_dist = add(arena_dist, shore_warp, 220, -1000)
    shore_band = mul(
        oneminus(smoothstep(1370.0, 1590.0, shore_dist, 380, -1020), 540, -1020),
        smoothstep(1150.0, 1360.0, arena_dist, 380, -920),
        700, -970,
    )
    shore_foam = clamp01(mul(shore_band, add(c1(0.38), mul(fm2_r, c1(0.70), 540, -880), 700, -880), 880, -930), 1040, -930)
    total_foam = clamp01(vmax(crest_wc, shore_foam, 1220, -880), 1380, -880)
    final_color = lerp(water_lit, col_foam, total_foam, 2060, -720)

    # Dynamic physical ocean roughness (0.016 mirror troughs -> 0.052 wind ripples -> 0.78 seafoam)
    chop_var = clamp01(mul(abs_node(mask_ch(chop_xy, "r", 1360, -800), 1480, -800), c1(2.8), 1600, -800), 1700, -800)
    water_rough = lerp(c1(0.016, 1580, -940), c1(0.052, 1580, -880), chop_var, 1700, -900)
    final_rough = lerp(water_rough, c1(0.78, 1580, -760), total_foam, 1860, -840)

    connect_prop(final_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_prop(final_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    connect_prop(c1(0.88, 1860, -560), "", unreal.MaterialProperty.MP_SPECULAR)

    # Restrained grazing-angle sky reflection + razor-sharp sunlit water diamonds + tiny crest translucency
    refl = mel.create_material_expression(mat, unreal.MaterialExpressionReflectionVectorWS, 1100, -480)
    refl_z = clamp01(mask_ch(refl, "b", 1260, -480), 1380, -480)
    horiz_glow = power(oneminus(refl_z, 1500, -480), 2.8, 1620, -480)
    sky_grad = lerp(c3(0.140, 0.360, 0.620, 1500, -600), c3(0.520, 0.720, 0.880, 1500, -540), horiz_glow, 1760, -520)
    fres = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, 1500, -400)
    fres.set_editor_property("exponent", 5.4)
    sky_sheen = mul(sky_grad, mul(fres, c1(0.15, 1640, -340), 1760, -380), 1900, -460)

    sun_dir = c3(-0.510, 0.653, 0.559, 1260, -320)
    sun_dot = clamp01(dot(refl, sun_dir, 1420, -320), 1560, -320)
    sun_core = mul(power(sun_dot, 720.0, 1700, -320), c1(2.40, 1700, -260), 1840, -300)
    sun_glint = mul(c3(1.0, 0.97, 0.90, 1840, -80), sun_core, 2100, -200)

    crest_trans = mul(c3(0.010, 0.110, 0.135, 1900, -140), power(crest_factor, 2.2, 1900, -80), 2160, -100)
    non_foam = oneminus(total_foam, 1900, -680)
    refl_emissive = mul(add(add(sky_sheen, sun_glint, 2240, -360), crest_trans, 2320, -280), non_foam, 2440, -340)
    connect_prop(refl_emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(mat)
    eal.save_asset(path)
    unreal.log(f"Built native-node multi-wave Antarctic ocean material: {path}")
    return mat


def import_static_mesh(fbx_path, dest_name, generate_collision=False):
    if not os.path.exists(fbx_path):
        unreal.log_warning(f"Missing FBX: {fbx_path}")
        return None
    dest_asset = f"{ARENA_DIR}/{dest_name}"
    if eal.does_asset_exist(dest_asset):
        existing = eal.load_asset(dest_asset)
        if existing is not None:
            imp = existing.get_editor_property("asset_import_data")
            if imp is not None and hasattr(imp, "set_editor_property"):
                try:
                    imp.set_editor_property("convert_scene_unit", True)
                except Exception:
                    pass
    t = unreal.AssetImportTask()
    t.filename = fbx_path
    t.destination_path = ARENA_DIR
    t.destination_name = dest_name
    t.replace_existing = True
    t.replace_existing_settings = True
    t.automated = True
    t.save = False
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_as_skeletal = False
    o.import_materials = False
    o.import_textures = False
    o.static_mesh_import_data.combine_meshes = True
    o.static_mesh_import_data.auto_generate_collision = generate_collision
    o.static_mesh_import_data.convert_scene_unit = True
    t.options = o
    asset_tools.import_asset_tasks([t])
    return eal.load_asset(dest_asset)


def import_arena(arena_mats):
    fbx_path = os.path.join(EXPORT_ROOT, "Arena", "SM_IcebergArena.fbx")
    arena_sm = import_static_mesh(fbx_path, "SM_IcebergArena", generate_collision=True)
    if arena_sm:
        bind_slots_by_name(arena_sm, arena_mats)
        bs = arena_sm.get_editor_property("body_setup")
        if bs is not None:
            bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        eal.save_asset(f"{ARENA_DIR}/SM_IcebergArena")
        unreal.log("Imported & bound SM_IcebergArena")

    rope_mat = arena_mats.get("M_Arena_Rope")
    for span_idx in range(4):
        rname = f"SM_ArenaRope_{span_idx}"
        rfbx = os.path.join(EXPORT_ROOT, "Arena", f"{rname}.fbx")
        r_sm = import_static_mesh(rfbx, rname, generate_collision=False)
        if r_sm and rope_mat:
            r_sm.set_material(0, rope_mat)
            eal.save_asset(f"{ARENA_DIR}/{rname}")
            unreal.log(f"Imported & bound breakable {rname}")


def build_snow_mist_material(textures):
    """Build soft translucent powder-snow mist material with animated OpacityFade scalar."""
    path = f"{MAT_DIR}/M_FX_SnowMist"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)

    mat = asset_tools.create_asset("M_FX_SnowMist", MAT_DIR, unreal.Material, mat_factory)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    em = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, -140)
    em.set_editor_property("constant", unreal.LinearColor(0.86, 0.94, 1.0, 1.0))
    connect_prop(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -480, 60)
    if textures.get("T_FX_SnowPuff"):
        ts.set_editor_property("texture", textures["T_FX_SnowPuff"])
    ts.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)

    fade = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -480, 260)
    fade.set_editor_property("parameter_name", "OpacityFade")
    fade.set_editor_property("default_value", 0.58)

    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 120)
    connect_expr(ts, "A", mul, "A")
    connect_expr(fade, "", mul, "B")
    connect_prop(mul, "", unreal.MaterialProperty.MP_OPACITY)

    mel.recompile_material(mat)
    eal.save_asset(path)
    unreal.log("Built soft translucent M_FX_SnowMist")
    return mat


def import_sea_and_bergs(arena_mats=None, textures=None, glacier_mats=None):
    """Import ocean & glacier textures, PBR shaders, SM_ArcticSea, and all 4 sculpted icebergs/floes."""
    if arena_mats is None:
        arena_mats = ensure_arena_materials()

    if textures is None:
        textures = import_seascape_textures()
    ocean_mat = build_arctic_ocean_material(textures)
    if glacier_mats is None:
        glacier_mats = build_glacier_materials(textures)
    build_snow_mist_material(textures)
    build_arctic_cloud_dome_material(textures)
    combined_mats = dict(arena_mats)
    combined_mats.update(glacier_mats)

    sea_sm = import_static_mesh(os.path.join(EXPORT_ROOT, "Arena", "SM_ArcticSea.fbx"), "SM_ArcticSea")
    if sea_sm and ocean_mat:
        sea_sm.set_material(0, ocean_mat)
        eal.save_asset(f"{ARENA_DIR}/SM_ArcticSea")
        unreal.log("Imported SM_ArcticSea + bound M_ArcticOcean_Antarctic")

    berg_names = [
        "SM_AntarcticBerg_Spire",
        "SM_AntarcticBerg_Tabular",
        "SM_AntarcticBerg_Ridge",
        "SM_IceFloe",
    ]
    for bname in berg_names:
        bm = import_static_mesh(os.path.join(EXPORT_ROOT, "Arena", f"{bname}.fbx"), bname)
        if bm:
            bind_slots_by_name(bm, combined_mats)
            eal.save_asset(f"{ARENA_DIR}/{bname}")
            unreal.log(f"Imported {bname} with textured glacier shaders")


def run_sea_and_arena(include_arena=False):
    unreal.log(f"ImportSeaAndArena EXPORT_ROOT: {EXPORT_ROOT}")
    arena_mats = ensure_arena_materials()
    textures = import_seascape_textures()
    glacier_mats = build_glacier_materials(textures)
    combined_mats = dict(arena_mats)
    combined_mats.update(glacier_mats)
    if include_arena:
        import_arena(combined_mats)
    import_sea_and_bergs(arena_mats, textures=textures, glacier_mats=glacier_mats)
    eal.save_directory("/Game/Environment", only_if_is_dirty=False, recursive=True)
    unreal.log("ANTARCTIC SEA & ICEBERGS IMPORTED AND SAVED!")


if __name__ == "__main__":
    run_sea_and_arena(include_arena=False)
