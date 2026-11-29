import os
import unreal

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

if "__file__" in globals():
    EXPORT_ROOT = os.path.dirname(os.path.abspath(__file__))
else:
    EXPORT_ROOT = os.path.join(
        unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
        "BlenderExports",
    )


def make_ue_mat(folder, name, rgb, roughness=0.6, specular=0.4, emissive=None):
    """Load existing Arena material safely or create a new PBR material if missing."""
    if not eal.does_directory_exist(folder):
        eal.make_directory(folder)
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        # Return existing asset directly; DeleteAllMaterialExpressions asserts !IsRooted() in UE 5.5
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


def apply_arena_materials():
    """Create and bind the 9 arena PBR/emissive materials to SM_IcebergArena."""
    arena_mats = {
        "M_Arena_Snow":       make_ue_mat("/Game/Environment/Arena/Materials", "M_Arena_Snow", (0.94, 0.96, 0.99), 0.78, 0.2),
        "M_Arena_IceRing":    make_ue_mat("/Game/Environment/Arena/Materials", "M_Arena_IceRing", (0.42, 0.80, 0.96), 0.16, 0.85),
        "M_Arena_IceCliff":   make_ue_mat("/Game/Environment/Arena/Materials", "M_Arena_IceCliff", (0.09, 0.52, 0.68), 0.28, 0.75),
        "M_Arena_Wood":       make_ue_mat("/Game/Environment/Arena/Materials", "M_Arena_Wood", (0.36, 0.20, 0.11), 0.82, 0.15),
        "M_Arena_Rope":       make_ue_mat("/Game/Environment/Arena/Materials", "M_Arena_Rope", (0.70, 0.56, 0.34), 0.88, 0.1),
        "M_Arena_TorchFlame": make_ue_mat("/Game/Environment/Arena/Materials", "M_Arena_TorchFlame", (1.0, 0.55, 0.12), 0.2, 0.5, emissive=(3.5, 1.5, 0.2)),
        "M_Arena_BannerRed":  make_ue_mat("/Game/Environment/Arena/Materials", "M_Arena_BannerRed", (0.76, 0.16, 0.18), 0.75, 0.2),
        "M_Arena_BannerCyan": make_ue_mat("/Game/Environment/Arena/Materials", "M_Arena_BannerCyan", (0.14, 0.62, 0.78), 0.75, 0.2),
        "M_Arena_BannerGold": make_ue_mat("/Game/Environment/Arena/Materials", "M_Arena_BannerGold", (0.85, 0.68, 0.22), 0.75, 0.2),
    }

    arena_sm = eal.load_asset("/Game/Environment/Arena/SM_IcebergArena")
    if arena_sm:
        for idx, slot in enumerate(arena_sm.static_materials):
            slot_name = str(slot.material_slot_name)
            for key, mat_obj in arena_mats.items():
                if key in slot_name:
                    arena_sm.set_material(idx, mat_obj)
                    break
        bounds = arena_sm.get_bounds()
        unreal.log(f"SM_IcebergArena bounds extent: {bounds.box_extent}")
        eal.save_asset("/Game/Environment/Arena/SM_IcebergArena")


def import_arena():
    """Import SM_IcebergArena and assign arena materials."""
    fbx_path = os.path.join(EXPORT_ROOT, "Arena", "SM_IcebergArena.fbx")
    task = unreal.AssetImportTask()
    task.filename = fbx_path
    task.destination_path = "/Game/Environment/Arena"
    task.destination_name = "SM_IcebergArena"
    task.replace_existing = True
    task.automated = True
    task.save = True

    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = False
    opts.import_materials = True
    opts.import_textures = False
    opts.static_mesh_import_data.combine_meshes = True
    opts.static_mesh_import_data.auto_generate_collision = True
    task.options = opts

    asset_tools.import_asset_tasks([task])
    apply_arena_materials()
    unreal.log("Imported SM_IcebergArena + Arena Materials")


def import_animal(name):
    """Wipe stale skeleton/mesh folder and cleanly import SkeletalMesh, textures, and 13 animations."""
    src_dir = os.path.join(EXPORT_ROOT, "Animals", name)
    dest_dir = f"/Game/Animals/{name}"
    anim_dest = f"{dest_dir}/Animations"

    # Remove stale assets cleanly so old 21-bone skeletons never clash with the new 28-bone combat rigs
    if eal.does_directory_exist(dest_dir):
        for asset_path in eal.list_assets(dest_dir, recursive=True, include_folder=False):
            eal.delete_asset(asset_path)
        eal.delete_directory(dest_dir)

    # 1. Import SkeletalMesh + embedded textures/materials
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

    # 2. Import 13 Animations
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
    unreal.log(f"Imported {name} + textures/materials + {len(anim_tasks)} animations")


unreal.log(f"ImportToUE5 EXPORT_ROOT: {EXPORT_ROOT}")
import_arena()
for animal in ANIMALS:
    import_animal(animal)

eal.save_directory("/Game/Animals", only_if_is_dirty=False, recursive=True)
eal.save_directory("/Game/Environment", only_if_is_dirty=False, recursive=True)
unreal.log("ALL ASSETS IMPORTED AND SAVED!")
