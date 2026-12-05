import importlib
import json
import math
import os
import sys
import unreal

if "__file__" in globals():
    EXPORT_ROOT = os.path.dirname(os.path.abspath(__file__))
else:
    EXPORT_ROOT = os.path.join(
        unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
        "BlenderExports",
    )

if EXPORT_ROOT not in sys.path:
    sys.path.insert(0, EXPORT_ROOT)

import ImportSeaAndArena
importlib.reload(ImportSeaAndArena)

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
mat_factory = unreal.MaterialFactoryNew()

ANIMALS = ["PolarBear", "GrizzlyBear", "ArcticWolf", "ArcticFox", "SnowLeopard"]
ANIM_NAMES = [
    "Idle", "Walk", "Run", "Sprint", "Jump",
    "Punch", "Kick", "Defend", "Dodge", "Fall",
    "Knockdown", "Recovery", "Elimination",
]


def _safe_name(s):
    return "".join(ch if ch.isalnum() or ch == "_" else "_" for ch in s)


def apply_animal_materials(name):
    """Build native UE5 PBR materials & textures for SKM_<Name> from materials_manifest.json."""
    src_dir = os.path.join(EXPORT_ROOT, "Animals", name)
    tex_src_dir = os.path.join(src_dir, "Textures")
    manifest_path = os.path.join(src_dir, "materials_manifest.json")
    dest_dir = f"/Game/Animals/{name}"
    tex_ue_dir = f"{dest_dir}/Textures"
    mat_ue_dir = f"{dest_dir}/Materials"
    skm_path = f"{dest_dir}/SKM_{name}"

    if not os.path.exists(manifest_path) or not eal.does_asset_exist(skm_path):
        unreal.log_warning(f"Skipping animal material restore for {name}: missing manifest or SKM")
        return

    with open(manifest_path, "r", encoding="utf-8") as f:
        manifest = json.load(f)

    if not eal.does_directory_exist(tex_ue_dir):
        eal.make_directory(tex_ue_dir)
    if not eal.does_directory_exist(mat_ue_dir):
        eal.make_directory(mat_ue_dir)

    # 1. Import all needed textures from local Saved/BlenderExports/Animals/<Name>/Textures
    tex_cache = {}

    def ensure_tex(raw_tex_path, is_orm=False):
        if not raw_tex_path:
            return None
        base = os.path.basename(raw_tex_path)
        local_png = os.path.join(tex_src_dir, base)
        if not os.path.exists(local_png):
            return None
        if base in tex_cache:
            return tex_cache[base]

        tname = _safe_name(os.path.splitext(base)[0])
        ue_path = f"{tex_ue_dir}/{tname}"
        t = unreal.AssetImportTask()
        t.filename = local_png
        t.destination_path = tex_ue_dir
        t.destination_name = tname
        t.replace_existing = True
        t.automated = True
        t.save = True
        asset_tools.import_asset_tasks([t])

        imported_paths = list(t.get_editor_property("imported_object_paths") or [])
        resolved_path = imported_paths[0] if imported_paths else ue_path
        tex_obj = eal.load_asset(resolved_path) or eal.load_asset(ue_path)
        if tex_obj:
            tex_obj.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            tex_obj.set_editor_property("srgb", not is_orm)
            try:
                tex_obj.post_edit_change()
            except Exception:
                pass
            eal.save_loaded_asset(tex_obj, only_if_is_dirty=False)
            tex_cache[base] = tex_obj
        else:
            unreal.log_warning(f"Failed to load imported texture {local_png} at {resolved_path}")
        return tex_obj

    skm = eal.load_asset(skm_path)
    if skm is None:
        return

    # Clear current SKM material pointers first so UE 5.5 never hits !IsRooted when recreating materials
    cur_mats = list(skm.get_editor_property("materials"))
    for sm in cur_mats:
        sm.set_editor_property("material_interface", None)
    skm.set_editor_property("materials", cur_mats)
    eal.save_asset(skm_path)

    def create_translucent_rim_material(mat_asset_name, col, em, opacity):
        mat_path = f"{mat_ue_dir}/{mat_asset_name}"
        if eal.does_asset_exist(mat_path):
            eal.delete_asset(mat_path)
        mat = asset_tools.create_asset(mat_asset_name, mat_ue_dir, unreal.Material, mat_factory)
        mat.set_editor_property("used_with_skeletal_mesh", True)
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        c_node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, -100)
        c_node.set_editor_property("constant", unreal.LinearColor(col[0], col[1], col[2], 1.0))
        mel.connect_material_property(c_node, "", unreal.MaterialProperty.MP_BASE_COLOR)
        e_node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, 60)
        e_node.set_editor_property("constant", unreal.LinearColor(em[0], em[1], em[2], 1.0))
        mel.connect_material_property(e_node, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        o_node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 200)
        o_node.set_editor_property("r", float(opacity))
        mel.connect_material_property(o_node, "", unreal.MaterialProperty.MP_OPACITY)
        mel.recompile_material(mat)
        eal.save_asset(mat_path)
        return mat

    # 2. Build clean PBR shader per manifest entry
    built_by_name = {}
    built_by_slot = {}
    for entry in manifest:
        slot_idx = int(entry.get("slot", -1))
        raw_slot_name = str(entry.get("name", f"Slot_{slot_idx}"))
        norm_slot_name = raw_slot_name.replace(".", "_")
        mat_asset_name = f"M_{name}_{_safe_name(norm_slot_name)}"
        mat_path = f"{mat_ue_dir}/{mat_asset_name}"
        entry_type = entry.get("type", "pbr")

        if entry_type == "translucent_rim":
            mat = create_translucent_rim_material(
                mat_asset_name,
                entry.get("color", [1.0, 1.0, 1.0]),
                entry.get("emissive", [0.15, 0.15, 0.15]),
                float(entry.get("opacity", 0.12)),
            )
        else:
            if eal.does_asset_exist(mat_path):
                eal.delete_asset(mat_path)

            mat = asset_tools.create_asset(mat_asset_name, mat_ue_dir, unreal.Material, mat_factory)
            mat.set_editor_property("used_with_skeletal_mesh", True)
            col = entry.get("color", [0.8, 0.8, 0.8])
            rough = float(entry.get("roughness", 0.55))
            metal = float(entry.get("metallic", 0.0))
            em = entry.get("emissive", [0.0, 0.0, 0.0])
            tex_mode = entry.get("tex_mode", "multiply")
            c_tex = ensure_tex(entry.get("color_tex"), is_orm=False)
            o_tex = ensure_tex(entry.get("orm_tex"), is_orm=True)

            const_col = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -520, -240)
            const_col.set_editor_property("constant", unreal.LinearColor(col[0], col[1], col[2], 1.0))

            if c_tex is not None:
                ts_c = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -780, -80)
                ts_c.set_editor_property("texture", c_tex)
                ts_c.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)

                if tex_mode == "direct":
                    # Blend direct painted RGBA over base color by texture output pin "A"
                    lerp_bc = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -260, -140)
                    mel.connect_material_expressions(const_col, "", lerp_bc, "A")
                    mel.connect_material_expressions(ts_c, "", lerp_bc, "B")
                    mel.connect_material_expressions(ts_c, "A", lerp_bc, "Alpha")
                    mel.connect_material_property(lerp_bc, "", unreal.MaterialProperty.MP_BASE_COLOR)
                else:
                    # Overlay detail texture over white via output pin "A", then multiply by tint color
                    white_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -520, 40)
                    white_c.set_editor_property("constant", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
                    lerp_tex = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -320, -20)
                    mel.connect_material_expressions(white_c, "", lerp_tex, "A")
                    mel.connect_material_expressions(ts_c, "", lerp_tex, "B")
                    mel.connect_material_expressions(ts_c, "A", lerp_tex, "Alpha")
                    mul_bc = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -120, -140)
                    mel.connect_material_expressions(const_col, "", mul_bc, "A")
                    mel.connect_material_expressions(lerp_tex, "", mul_bc, "B")
                    mel.connect_material_property(mul_bc, "", unreal.MaterialProperty.MP_BASE_COLOR)
            else:
                mel.connect_material_property(const_col, "", unreal.MaterialProperty.MP_BASE_COLOR)

            if o_tex is not None:
                ts_o = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -520, 220)
                ts_o.set_editor_property("texture", o_tex)
                ts_o.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
                mel.connect_material_property(ts_o, "G", unreal.MaterialProperty.MP_ROUGHNESS)
                m_const = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -520, 320)
                m_const.set_editor_property("r", metal)
                mul_m = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -280, 280)
                mel.connect_material_expressions(m_const, "", mul_m, "A")
                mel.connect_material_expressions(ts_o, "B", mul_m, "B")
                mel.connect_material_property(mul_m, "", unreal.MaterialProperty.MP_METALLIC)
            else:
                r_node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 180)
                r_node.set_editor_property("r", rough)
                mel.connect_material_property(r_node, "", unreal.MaterialProperty.MP_ROUGHNESS)
                m_node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 260)
                m_node.set_editor_property("r", metal)
                mel.connect_material_property(m_node, "", unreal.MaterialProperty.MP_METALLIC)

            if (em[0] + em[1] + em[2]) > 0.001:
                em_node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, 360)
                em_node.set_editor_property("constant", unreal.LinearColor(em[0], em[1], em[2], 1.0))
                mel.connect_material_property(em_node, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

            mel.recompile_material(mat)
            eal.save_asset(mat_path)

        built_by_name[raw_slot_name] = mat
        built_by_name[norm_slot_name] = mat
        built_by_slot[slot_idx] = mat

    # 3. Assign newly built materials onto SKM_<Name> (and fill any manifest-omitted slots such as Material_8)
    cur_mats = list(skm.get_editor_property("materials"))
    for i, sm in enumerate(cur_mats):
        sname = str(sm.get_editor_property("material_slot_name"))
        m_obj = built_by_name.get(sname) or built_by_name.get(sname.replace(".", "_")) or built_by_slot.get(i)
        if m_obj is None:
            fallback_name = f"M_{name}_{_safe_name(sname.replace('.', '_'))}"
            m_obj = create_translucent_rim_material(fallback_name, [1.0, 1.0, 1.0], [0.15, 0.15, 0.15], 0.12)
            unreal.log(f"Created fallback translucent_rim material {fallback_name} for {name} slot {i} ({sname})")
        sm.set_editor_property("material_interface", m_obj)
    skm.set_editor_property("materials", cur_mats)
    eal.save_asset(skm_path)
    unreal.log(f"Applied {len(cur_mats)} colored PBR materials + textures onto {skm_path}")


def restore_all_animal_materials():
    for animal in ANIMALS:
        apply_animal_materials(animal)
    eal.save_directory("/Game/Animals", only_if_is_dirty=False, recursive=True)
    unreal.log("ALL 5 ANIMAL MATERIALS RESTORED AND SAVED!")


def fix_animation_root_scale(name):
    """Ensure bone 0 animated scale matches SKM_<Name> ref-pose scale across all 13 animations."""
    dest_dir = f"/Game/Animals/{name}"
    anim_dest = f"{dest_dir}/Animations"
    skm_obj = eal.load_asset(f"{dest_dir}/SKM_{name}")
    if skm_obj is None:
        return

    mod = unreal.SkeletonModifier()
    mod.set_skeletal_mesh(skm_obj)
    bnames = mod.get_all_bone_names()
    if not bnames:
        return
    bone0 = str(bnames[0])
    ref_scale = mod.get_bone_transform(bone0, False).scale3d

    for anim_name in ANIM_NAMES:
        anim_path = f"{anim_dest}/A_{name}_{anim_name}"
        seq = eal.load_asset(anim_path)
        if seq is None:
            continue
        nf = unreal.AnimationLibrary.get_num_frames(seq)
        if nf <= 0:
            continue
        p0 = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, bone0, 0, False)
        hips_p0 = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, "Hips", 0, False)
        anim_scale = p0.scale3d
        if abs(anim_scale.x - ref_scale.x) > 0.5 or abs(anim_scale.y - ref_scale.y) > 0.5 or abs(anim_scale.z - ref_scale.z) > 0.5:
            pos_keys = []
            rot_keys = []
            scl_keys = []
            for f in range(nf):
                pf = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, bone0, f, False)
                pos_keys.append(pf.translation)
                rot_keys.append(pf.rotation)
                scl_keys.append(ref_scale)
            ctrl = seq.controller
            ctrl.open_bracket("FixRootScale", False)
            ctrl.set_bone_track_keys(bone0, pos_keys, rot_keys, scl_keys, False)
            ctrl.close_bracket(False)
            eal.save_asset(anim_path)
            p_after = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, bone0, 0, False)
            unreal.log(
                f"Fixed {name}_{anim_name} {bone0} scale: {anim_scale.x:.3f} -> {p_after.scale3d.x:.3f} "
                f"(ref={ref_scale.x:.3f}, Hips.y={hips_p0.translation.y:.3f})"
            )
        else:
            unreal.log(
                f"Verified {name}_{anim_name} {bone0}.s={anim_scale.x:.3f} "
                f"(ref={ref_scale.x:.3f}, Hips.y={hips_p0.translation.y:.3f})"
            )


def _q_inv(q):
    return unreal.Quat(-q.x, -q.y, -q.z, q.w)


def _eval_chain(mod, seq, frame, chain, overrides=None):
    tf = unreal.Transform()
    for b in chain:
        if overrides and b in overrides:
            ltf = overrides[b]
        elif seq is None:
            ltf = mod.get_bone_transform(b, False)
        else:
            ltf = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, b, frame, False)
        tf = ltf * tf
    return tf


def _write_bone_track(seq, bone_name, transforms):
    pos_keys = [tf.translation for tf in transforms]
    rot_keys = [tf.rotation for tf in transforms]
    scl_keys = [tf.scale3d for tf in transforms]
    ctrl = seq.controller
    ctrl.open_bracket("FixTiltedFoot", False)
    ctrl.set_bone_track_keys(bone_name, pos_keys, rot_keys, scl_keys, False)
    ctrl.close_bracket(False)


def fix_tilted_foot_animations(name):
    """Straighten the twisted/tilted right leg/foot in Idle/Defend/Dodge/Jump and level sole roll in Punch."""
    dest_dir = f"/Game/Animals/{name}"
    anim_dest = f"{dest_dir}/Animations"
    skm_obj = eal.load_asset(f"{dest_dir}/SKM_{name}")
    if skm_obj is None:
        return

    mod = unreal.SkeletonModifier()
    mod.set_skeletal_mesh(skm_obj)
    bnames = mod.get_all_bone_names()
    if not bnames:
        return
    bone0 = str(bnames[0])

    chain_L = [bone0, "Root", "Hips", "Thigh_L", "Shin_L", "Foot_L"]
    chain_R = [bone0, "Root", "Hips", "Thigh_R", "Shin_R", "Foot_R"]
    q_foot_ref_w = _eval_chain(mod, None, 0, chain_R).rotation

    for anim_name in ("Idle", "Defend", "Dodge", "Jump"):
        anim_path = f"{anim_dest}/A_{name}_{anim_name}"
        seq = eal.load_asset(anim_path)
        if seq is None:
            continue
        nf = unreal.AnimationLibrary.get_num_frames(seq)
        if nf <= 0:
            continue

        thR_tfs, shR_tfs, ftR_tfs = [], [], []
        for f in range(nf):
            hips_r = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, "Hips", f, False).rotation.rotator()
            thL_r = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, "Thigh_L", f, False).rotation.rotator()
            shL_r = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, "Shin_L", f, False).rotation.rotator()

            thR_orig = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, "Thigh_R", f, False)
            shR_orig = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, "Shin_R", f, False)
            ftR_orig = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, "Foot_R", f, False)

            thR_tf = unreal.Transform(
                thR_orig.translation,
                unreal.Rotator(pitch=-hips_r.pitch, yaw=0.0, roll=thL_r.roll),
                thR_orig.scale3d,
            )
            shR_tf = unreal.Transform(
                shR_orig.translation,
                unreal.Rotator(pitch=0.0, yaw=0.0, roll=shL_r.roll),
                shR_orig.scale3d,
            )
            q_shin_w = _eval_chain(
                mod, seq, f, chain_R[:-1], overrides={"Thigh_R": thR_tf, "Shin_R": shR_tf}
            ).rotation
            q_ftR_loc = _q_inv(q_shin_w) * q_foot_ref_w
            ftR_tf = unreal.Transform(ftR_orig.translation, q_ftR_loc.rotator(), ftR_orig.scale3d)

            thR_tfs.append(thR_tf)
            shR_tfs.append(shR_tf)
            ftR_tfs.append(ftR_tf)

        _write_bone_track(seq, "Thigh_R", thR_tfs)
        _write_bone_track(seq, "Shin_R", shR_tfs)
        _write_bone_track(seq, "Foot_R", ftR_tfs)
        eal.save_asset(anim_path)
        unreal.log(f"Fixed tilted right foot/leg on {name}_{anim_name} ({nf} frames)")

    # Level sideways sole roll on both feet in Punch while preserving world yaw
    punch_path = f"{anim_dest}/A_{name}_Punch"
    punch_seq = eal.load_asset(punch_path)
    if punch_seq is not None:
        nf = unreal.AnimationLibrary.get_num_frames(punch_seq)
        if nf > 0:
            ftL_tfs, ftR_tfs = [], []
            for f in range(nf):
                for chain_side, foot_bone, out_list in ((chain_L, "Foot_L", ftL_tfs), (chain_R, "Foot_R", ftR_tfs)):
                    ft_orig = unreal.AnimationLibrary.get_bone_pose_for_frame(punch_seq, foot_bone, f, False)
                    tf_foot_w = _eval_chain(mod, punch_seq, f, chain_side)
                    q_shin_w = _eval_chain(mod, punch_seq, f, chain_side[:-1]).rotation
                    y_axis = tf_foot_w.rotation.get_axis_y()
                    yaw_deg = math.degrees(math.atan2(y_axis.x, -y_axis.y))
                    q_target = unreal.Rotator(pitch=0.0, yaw=yaw_deg, roll=0.0).quaternion() * q_foot_ref_w
                    q_loc = _q_inv(q_shin_w) * q_target
                    out_list.append(unreal.Transform(ft_orig.translation, q_loc.rotator(), ft_orig.scale3d))
            _write_bone_track(punch_seq, "Foot_L", ftL_tfs)
            _write_bone_track(punch_seq, "Foot_R", ftR_tfs)
            eal.save_asset(punch_path)
            unreal.log(f"Leveled foot sole roll on {name}_Punch ({nf} frames)")


def import_animal(name):
    """Wipe stale skeleton/mesh folder and cleanly import SkeletalMesh, textures, and 13 animations."""
    src_dir = os.path.join(EXPORT_ROOT, "Animals", name)
    dest_dir = f"/Game/Animals/{name}"
    anim_dest = f"{dest_dir}/Animations"

    if eal.does_directory_exist(dest_dir):
        for asset_path in eal.list_assets(dest_dir, recursive=True, include_folder=False):
            eal.delete_asset(asset_path)
        eal.delete_directory(dest_dir)

    skm_task = unreal.AssetImportTask()
    skm_task.filename = os.path.join(src_dir, f"SKM_{name}.fbx")
    skm_task.destination_path = dest_dir
    skm_task.destination_name = f"SKM_{name}"
    skm_task.replace_existing = True
    skm_task.automated = True
    skm_task.save = True

    skm_opts = unreal.FbxImportUI()
    skm_opts.import_mesh = True
    skm_opts.import_as_skeletal = True
    skm_opts.import_animations = False
    skm_opts.import_materials = True
    skm_opts.import_textures = False
    skm_opts.create_physics_asset = True
    skm_opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    skm_opts.skeletal_mesh_import_data.convert_scene_unit = True
    skm_task.options = skm_opts

    asset_tools.import_asset_tasks([skm_task])

    skel_path = f"{dest_dir}/SKM_{name}_Skeleton"
    skeleton = eal.load_asset(skel_path) if eal.does_asset_exist(skel_path) else None
    if skeleton is None:
        for asset_path in eal.list_assets(dest_dir, recursive=True, include_folder=False):
            obj = eal.load_asset(asset_path)
            if isinstance(obj, unreal.Skeleton):
                skeleton = obj
                break
    if skeleton is None:
        unreal.log_error(f"Missing skeleton in {dest_dir}")
        return

    anim_tasks = []
    for anim_name in ANIM_NAMES:
        t = unreal.AssetImportTask()
        t.filename = os.path.join(src_dir, f"A_{name}_{anim_name}.fbx")
        t.destination_path = anim_dest
        t.destination_name = f"A_{name}_{anim_name}"
        t.replace_existing = True
        t.automated = True
        t.save = True

        a_opts = unreal.FbxImportUI()
        a_opts.import_mesh = False
        a_opts.import_as_skeletal = True
        a_opts.import_animations = True
        a_opts.import_materials = False
        a_opts.import_textures = False
        a_opts.skeleton = skeleton
        a_opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
        a_opts.anim_sequence_import_data.convert_scene_unit = True
        t.options = a_opts
        anim_tasks.append(t)

    asset_tools.import_asset_tasks(anim_tasks)
    fix_animation_root_scale(name)
    fix_tilted_foot_animations(name)
    apply_animal_materials(name)
    unreal.log(f"Imported {name} + textures/materials + {len(anim_tasks)} animations")


if __name__ == "__main__":
    unreal.log(f"ImportToUE5 EXPORT_ROOT: {EXPORT_ROOT}")
    ImportSeaAndArena.run_sea_and_arena(include_arena=True)
    for animal in ANIMALS:
        import_animal(animal)

    eal.save_directory("/Game/Animals", only_if_is_dirty=False, recursive=True)
    eal.save_directory("/Game/Environment", only_if_is_dirty=False, recursive=True)
    unreal.log("ALL ASSETS IMPORTED AND SAVED!")
