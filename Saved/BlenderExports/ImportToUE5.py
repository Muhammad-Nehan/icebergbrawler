import os
import unreal

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

ANIMALS = ["PolarBear", "GrizzlyBear", "ArcticWolf", "ArcticFox", "SnowLeopard"]
ANIM_NAMES = [
    "Idle", "Walk", "Run", "Sprint", "Jump",
    "Punch", "Kick", "Defend", "Dodge", "Fall",
    "Knockdown", "Recovery", "Elimination"
]
EXPORT_ROOT = r"d:/UE_5.3/projects/Dsa_sample_ag/Saved/BlenderExports"

def import_arena():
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
    unreal.log("Imported SM_IcebergArena")

def import_animal(name):
    src_dir = os.path.join(EXPORT_ROOT, "Animals", name)
    dest_dir = f"/Game/Animals/{name}"
    anim_dest = f"{dest_dir}/Animations"

    # 1. Import SkeletalMesh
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
    skm_opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    skm_task.options = skm_opts

    asset_tools.import_asset_tasks([skm_task])

    skel_path = f"{dest_dir}/SKM_{name}_Skeleton"
    skeleton = eal.load_asset(skel_path)
    if skeleton is None:
        unreal.log_error(f"Missing skeleton at {skel_path}")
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
    unreal.log(f"Imported {name} + {len(anim_tasks)} animations")

import_arena()
for animal in ANIMALS:
    import_animal(animal)

eal.save_directory("/Game/Animals", only_if_is_dirty=False, recursive=True)
eal.save_directory("/Game/Environment", only_if_is_dirty=False, recursive=True)
unreal.log("ALL ASSETS IMPORTED AND SAVED!")
