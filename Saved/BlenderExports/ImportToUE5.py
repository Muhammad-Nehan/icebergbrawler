import importlib
import json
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

        tname = "T_" + _safe_name(os.path.splitext(base)[0])
        ue_path = f"{tex_ue_dir}/{tname}"
        t = unreal.AssetImportTask()
        t.filename = local_png
        t.destination_path = tex_ue_dir
        t.destination_name = tname
        t.replace_existing = True
        t.automated = True
        t.save = True
        asset_tools.import_asset_tasks([t])

        tex_obj = eal.load_asset(ue_path)
        if tex_obj:
            tex_obj.set_editor_property("srgb", not is_orm)
            tex_obj.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            eal.save_asset(ue_path)
            tex_cache[base] = tex_obj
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

    # 2. Build clean PBR shader per manifest entry
    built_by_name = {}
    built_by_slot = {}
    for entry in manifest:
        slot_idx = int(entry.get("slot", -1))
        raw_slot_name = str(entry.get("name", f"Slot_{slot_idx}"))
        norm_slot_name = raw_slot_name.replace(".", "_")
        mat_asset_name = f"M_{name}_{_safe_name(norm_slot_name)}"
        mat_path = f"{mat_ue_dir}/{mat_asset_name}"

        if eal.does_asset_exist(mat_path):
            eal.delete_asset(mat_path)

        mat = asset_tools.create_asset(mat_asset_name, mat_ue_dir, unreal.Material, mat_factory)
        mat.set_editor_property("used_with_skeletal_mesh", True)
        entry_type = entry.get("type", "pbr")

        if entry_type == "translucent_rim":
            mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
            col = entry.get("color", [1.0, 1.0, 1.0])
            em = entry.get("emissive", [0.15, 0.15, 0.15])
            c_node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, -100)
            c_node.set_editor_property("constant", unreal.LinearColor(col[0], col[1], col[2], 1.0))
            mel.connect_material_property(c_node, "", unreal.MaterialProperty.MP_BASE_COLOR)
            e_node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, 60)
            e_node.set_editor_property("constant", unreal.LinearColor(em[0], em[1], em[2], 1.0))
            mel.connect_material_property(e_node, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            o_node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 200)
            o_node.set_editor_property("r", float(entry.get("opacity", 0.12)))
            mel.connect_material_property(o_node, "", unreal.MaterialProperty.MP_OPACITY)
        else:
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

    # 3. Assign newly built materials onto SKM_<Name>
    cur_mats = list(skm.get_editor_property("materials"))
    for i, sm in enumerate(cur_mats):
        sname = str(sm.get_editor_property("material_slot_name"))
        m_obj = built_by_name.get(sname) or built_by_name.get(sname.replace(".", "_")) or built_by_slot.get(i)
        if m_obj is not None:
            sm.set_editor_property("material_interface", m_obj)
    skm.set_editor_property("materials", cur_mats)
    eal.save_asset(skm_path)
    unreal.log(f"Applied {len(built_by_slot)} colored PBR materials + textures onto {skm_path}")


def restore_all_animal_materials():
    for animal in ANIMALS:
        apply_animal_materials(animal)
    eal.save_directory("/Game/Animals", only_if_is_dirty=False, recursive=True)
    unreal.log("ALL 5 ANIMAL MATERIALS RESTORED AND SAVED!")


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
    skm_opts.import_textures = True
    skm_opts.create_physics_asset = True
    skm_opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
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
        t.options = a_opts
        anim_tasks.append(t)

    asset_tools.import_asset_tasks(anim_tasks)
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
