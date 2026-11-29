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


def import_ocean_textures():
    """Import seamless ocean normal maps and organic foam mask textures."""
    if not eal.does_directory_exist(TEX_DIR):
        eal.make_directory(TEX_DIR)

    tex_specs = [
        ("T_ArcticOcean_NormalA", True),
        ("T_ArcticOcean_NormalB", True),
        ("T_ArcticOcean_FoamMask", False),
    ]
    loaded = {}
    for name, is_normal in tex_specs:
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
            tex.set_editor_property("srgb", False)
            if is_normal:
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            else:
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            eal.save_asset(asset_path)
            loaded[name] = tex
            unreal.log(f"Imported ocean texture {asset_path} (normal={is_normal})")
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


def bind_slots_by_name(sm_asset, mat_map):
    if sm_asset is None:
        return
    for idx, slot in enumerate(sm_asset.static_materials):
        slot_name = str(slot.material_slot_name)
        for key, mat_obj in mat_map.items():
            if key in slot_name or key.replace("M_Arena_", "") in slot_name:
                sm_asset.set_material(idx, mat_obj)
                break


def build_arctic_ocean_material(ocean_textures):
    """
    Build the Antarctic Ocean shader using 100% native UE5 material nodes:
      - Curved 6-wave multi-directional Gerstner swells (WorldPositionOffset)
      - Analytical macro swell slope + 3 rotated world-space normal layers (Normal)
      - Cold abyssal navy -> Prussian teal -> glacial turquoise SSS -> polar sky Fresnel ->
        lacy whitecaps & warped organic shoreline surf (BaseColor & dynamic Roughness)
    """
    if not eal.does_directory_exist(MAT_DIR):
        eal.make_directory(MAT_DIR)

    name = "M_ArcticOcean_Live"
    path = f"{MAT_DIR}/{name}"

    if eal.does_asset_exist(path):
        existing = eal.load_asset(path)
        has_wpo = (
            hasattr(unreal, "IcebergArenaActor")
            and hasattr(unreal.IcebergArenaActor, "has_material_world_position_offset")
            and unreal.IcebergArenaActor.has_material_world_position_offset(existing)
        )
        if existing and len(mel.get_used_textures(existing)) >= 3 and has_wpo:
            return existing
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
    time_node = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -2180, 220)

    zero_xy = c2(0.0, 0.0, -2000, -180)
    arena_dist = bin_op(unreal.MaterialExpressionDistance, rel_xy, zero_xy, -1780, -140)
    near_z_fade = smoothstep(1150.0, 1460.0, arena_dist, -1520, -200)
    near_h_fade = smoothstep(1380.0, 1850.0, arena_dist, -1520, -100)
    far_fade = oneminus(smoothstep(18500.0, 32500.0, arena_dist, -1520, 0), -1340, 0)

    # Slow organic spatial domain warp on rel_xy so swells meander instead of forming straight bands
    rel_x = mask_ch(rel_xy, "r", -1820, 160)
    rel_y = mask_ch(rel_xy, "g", -1820, 240)
    warp_px = add(mul(rel_y, c1(0.000072, -1720, 120), -1620, 160), mul(time_node, c1(0.022, -1720, 200), -1620, 200), -1480, 170)
    warp_py = sub(mul(rel_x, c1(0.000065, -1720, 280), -1620, 280), mul(time_node, c1(0.017, -1720, 340), -1620, 340), -1480, 300)
    warp_xy = append2(mul(sine(warp_px, -1340, 170), c1(175.0), -1200, 170), mul(cosine(warp_py, -1340, 300), c1(175.0), -1200, 300), -1040, 230)
    warped_xy = add(rel_xy, warp_xy, -880, 160)

    # -------------------------------------------------------------------------
    # 1. Six randomized-direction curved Gerstner Ocean Swells (Cycles Period=1.0)
    # -------------------------------------------------------------------------
    # (angle_deg, wavelength_cm, amplitude_cm, speed_cps, steepness_q_ratio, phase_cycles)
    wave_specs = [
        (19.0,  560.0,  4.5, 0.27, 0.46, 0.11),
        (74.0,  980.0,  7.5, 0.19, 0.42, 0.37),
        (137.0, 1650.0, 11.5, 0.14, 0.36, 0.63),
        (203.0, 2750.0, 16.0, 0.10, 0.30, 0.24),
        (268.0, 4400.0, 20.5, 0.075, 0.24, 0.81),
        (329.0, 7200.0, 17.5, 0.055, 0.18, 0.49),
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
        # Keep horizontal Gerstner pinch bounded cleanly relative to amplitude
        q_amp = min(q_amp, amp * 1.15)
        horiz_scale = mul(c_wave, c2(q_amp * dx, q_amp * dy, -20, wy + 60), 110, wy + 60)

        # Analytical swell slope contribution: -(2*PI*amp/wl)*cos(ph)*dir
        slope_mag = -(2.0 * math.pi * amp / wl) * 1.45
        slope_i = mul(c_wave, c2(slope_mag * dx, slope_mag * dy, -20, wy + 120), 110, wy + 120)

        sum_dz = dz_i if sum_dz is None else add(sum_dz, dz_i, 280, wy - 20)
        sum_dxy = horiz_scale if sum_dxy is None else add(sum_dxy, horiz_scale, 280, wy + 60)
        sum_slope_xy = slope_i if sum_slope_xy is None else add(sum_slope_xy, slope_i, 280, wy + 120)

    final_dxy = mul(sum_dxy, mul(near_h_fade, far_fade, 460, 520), 620, 560)
    final_dz = mul(sum_dz, mul(near_z_fade, far_fade, 460, 440), 620, 440)
    wpo_vec = append2(final_dxy, final_dz, 800, 480)
    if hasattr(unreal.MaterialProperty, "MP_WORLD_POSITION_OFFSET"):
        connect_prop(wpo_vec, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    elif hasattr(unreal, "IcebergArenaActor") and hasattr(unreal.IcebergArenaActor, "connect_material_world_position_offset"):
        if not unreal.IcebergArenaActor.connect_material_world_position_offset(mat, wpo_vec):
            unreal.log_error("Failed to connect WorldPositionOffset via IcebergArenaActor bridge")
    else:
        unreal.log_warning("Compile C++ (Ctrl+Alt+F11) first, then re-run ImportSeaAndArena.py to wire 3D Gerstner WorldPositionOffset.")

    # Normalized wave crest factor [0..1] for foam + subsurface scatter
    crest_raw = mul(add(sum_dz, c1(22.0, 450, 260), 600, 260), c1(1.0 / 86.0, 600, 320), 750, 260)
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
        connect_expr(uv_expr, "", ts, "Coordinates")
        return ts

    uv_na1 = make_rotated_uv(2600.0, 18.0, 0.022, 0.014, -1700, -560)
    uv_na2 = make_rotated_uv(1380.0, -52.0, -0.029, 0.024, -1700, -420)
    uv_nb1 = make_rotated_uv(560.0, 37.0, 0.052, -0.039, -1700, -280)
    uv_fm1 = make_rotated_uv(3100.0, 11.0, 0.011, 0.008, -1700, -860)
    uv_fm2 = make_rotated_uv(840.0, -41.0, -0.022, 0.018, -1700, -720)

    samp_na1 = sample_tex(tex_na, True, "OceanNormalA", uv_na1, -1040, -560)
    samp_na2 = sample_tex(tex_na, True, "", uv_na2, -1040, -420)
    samp_nb1 = sample_tex(tex_nb, True, "OceanNormalB", uv_nb1, -1040, -280)
    samp_fm1 = sample_tex(tex_fm, False, "", uv_fm1, -1040, -860)
    samp_fm2 = sample_tex(tex_fm, False, "FoamMask", uv_fm2, -1040, -720)

    # Combine macro swell slope + 3 cross-scrolling tangent normal layers -> MP_NORMAL
    swell_xy = mul(mul(sum_slope_xy, far_fade, 460, 740), c2(0.75, 0.75, 460, 820), 620, 740)
    chop_xy = add(
        mul(mask_rg(samp_na1, -820, -560), c2(0.54, 0.54, -820, -490), -640, -540),
        add(
            mul(mask_rg(samp_na2, -820, -420), c2(0.45, 0.45, -820, -350), -640, -400),
            mul(mask_rg(samp_nb1, -820, -280), c2(0.36, 0.36, -820, -210), -640, -260),
            -440, -340,
        ),
        -260, -420,
    )
    total_norm_xy = add(chop_xy, swell_xy, 760, -200)
    final_norm = mel.create_material_expression(mat, unreal.MaterialExpressionNormalize, 1040, -200)
    connect_expr(append2(total_norm_xy, c1(1.0, 760, -100), 900, -200), "", final_norm, "VectorInput")
    connect_prop(final_norm, "", unreal.MaterialProperty.MP_NORMAL)

    # -------------------------------------------------------------------------
    # 3. Antarctic Depth Palette, Subsurface Crest Glow, Fresnel & Organic Foam
    # -------------------------------------------------------------------------
    col_abyss = c3(0.004, 0.020, 0.052, 420, -760)
    col_mid = c3(0.011, 0.088, 0.168, 420, -680)
    col_sss = c3(0.036, 0.285, 0.345, 420, -600)
    col_sky = c3(0.140, 0.320, 0.470, 420, -520)
    col_foam = c3(0.860, 0.935, 0.985, 420, -440)

    mid_alpha = smoothstep(0.18, 0.68, crest_factor, 560, -640)
    water_depth = lerp(col_abyss, col_mid, mid_alpha, 720, -700)

    sss_crest = mul(power(clamp01(mul(sub(crest_factor, c1(0.34), 480, -380), c1(1.45), 620, -380), 760, -380), 1.35, 900, -380), c1(0.72), 1040, -380)
    rim_shelf = mul(oneminus(smoothstep(1380.0, 2100.0, arena_dist, 760, -280), 920, -280), c1(0.42), 1040, -280)
    sss_alpha = clamp01(add(sss_crest, rim_shelf, 1180, -320), 1320, -320)
    water_sss = lerp(water_depth, col_sss, sss_alpha, 1320, -640)

    fres = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, 1180, -520)
    fres.set_editor_property("exponent", 4.6)
    fres_alpha = clamp01(mul(fres, c1(0.78), 1320, -520), 1460, -520)
    water_sky = lerp(water_sss, col_sky, fres_alpha, 1580, -620)

    # Organic lacy foam mask (Foam1 macro G + Foam2 fine R)
    fm1_g = mask_ch(samp_fm1, "g", -820, -860)
    fm2_r = mask_ch(samp_fm2, "r", -820, -720)
    lacy_foam = clamp01(mul(fm2_r, add(c1(0.42), mul(fm1_g, c1(0.72), -560, -860), -420, -840), -260, -780), -100, -780)

    crest_wc = mul(mul(smoothstep(0.56, 0.88, crest_factor, 120, -860), smoothstep(0.18, 0.72, lacy_foam, 120, -760), 300, -820), c1(0.88), 460, -820)

    # Turbulent shoreline surf wrapping the arena cliff rim (r ~ 1340..1720 cm)
    shore_warp = add(
        mul(sub(fm1_g, c1(0.5), -260, -960), c1(260.0), -100, -960),
        mul(sub(crest_factor, c1(0.45), -260, -1040), c1(150.0), -100, -1040),
        60, -1000,
    )
    shore_dist = add(arena_dist, shore_warp, 220, -1000)
    shore_band = mul(
        oneminus(smoothstep(1370.0, 1720.0, shore_dist, 380, -1020), 540, -1020),
        smoothstep(1120.0, 1360.0, arena_dist, 380, -920),
        700, -970,
    )
    shore_foam = clamp01(mul(shore_band, add(c1(0.48), mul(fm2_r, c1(0.65), 540, -880), 700, -880), 880, -930), 1040, -930)

    total_foam = clamp01(vmax(crest_wc, shore_foam, 1220, -880), 1380, -880)
    final_color = lerp(water_sky, col_foam, total_foam, 1760, -720)
    final_rough = lerp(c1(0.048, 1580, -880), c1(0.72, 1580, -800), total_foam, 1760, -860)

    connect_prop(final_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_prop(final_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    connect_prop(c1(0.94, 1760, -520), "", unreal.MaterialProperty.MP_SPECULAR)

    mel.recompile_material(mat)
    eal.save_asset(path)
    unreal.log(f"Built native-node multi-wave Antarctic ocean material: {path}")
    return mat


def import_static_mesh(fbx_path, dest_name, generate_collision=False):
    if not os.path.exists(fbx_path):
        unreal.log_warning(f"Missing FBX: {fbx_path}")
        return None
    t = unreal.AssetImportTask()
    t.filename = fbx_path
    t.destination_path = ARENA_DIR
    t.destination_name = dest_name
    t.replace_existing = True
    t.automated = True
    t.save = True
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_as_skeletal = False
    o.import_materials = False
    o.import_textures = False
    o.static_mesh_import_data.combine_meshes = True
    o.static_mesh_import_data.auto_generate_collision = generate_collision
    t.options = o
    asset_tools.import_asset_tasks([t])
    return eal.load_asset(f"{ARENA_DIR}/{dest_name}")


def import_arena(arena_mats):
    fbx_path = os.path.join(EXPORT_ROOT, "Arena", "SM_IcebergArena.fbx")
    arena_sm = import_static_mesh(fbx_path, "SM_IcebergArena", generate_collision=True)
    if arena_sm:
        bind_slots_by_name(arena_sm, arena_mats)
        eal.save_asset(f"{ARENA_DIR}/SM_IcebergArena")
        unreal.log("Imported & bound SM_IcebergArena")


def import_sea_and_bergs(arena_mats=None):
    """Import ocean textures, M_ArcticOcean_Live shader, SM_ArcticSea, and all 4 sculpted icebergs/floes."""
    if arena_mats is None:
        arena_mats = ensure_arena_materials()

    ocean_textures = import_ocean_textures()
    ocean_mat = build_arctic_ocean_material(ocean_textures)

    sea_sm = import_static_mesh(os.path.join(EXPORT_ROOT, "Arena", "SM_ArcticSea.fbx"), "SM_ArcticSea")
    if sea_sm and ocean_mat:
        sea_sm.set_material(0, ocean_mat)
        eal.save_asset(f"{ARENA_DIR}/SM_ArcticSea")
        unreal.log("Imported SM_ArcticSea + bound M_ArcticOcean_Live")

    berg_names = [
        "SM_AntarcticBerg_Spire",
        "SM_AntarcticBerg_Tabular",
        "SM_AntarcticBerg_Ridge",
        "SM_IceFloe",
    ]
    for bname in berg_names:
        bm = import_static_mesh(os.path.join(EXPORT_ROOT, "Arena", f"{bname}.fbx"), bname)
        if bm:
            bind_slots_by_name(bm, arena_mats)
            eal.save_asset(f"{ARENA_DIR}/{bname}")
            unreal.log(f"Imported {bname}")


def run_sea_and_arena(include_arena=False):
    unreal.log(f"ImportSeaAndArena EXPORT_ROOT: {EXPORT_ROOT}")
    arena_mats = ensure_arena_materials()
    if include_arena:
        import_arena(arena_mats)
    import_sea_and_bergs(arena_mats)
    eal.save_directory("/Game/Environment", only_if_is_dirty=False, recursive=True)
    unreal.log("ANTARCTIC SEA & ICEBERGS IMPORTED AND SAVED!")


if __name__ == "__main__":
    run_sea_and_arena(include_arena=False)
