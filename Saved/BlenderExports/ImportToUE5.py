import importlib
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

ANIMALS = ["PolarBear", "GrizzlyBear", "ArcticWolf", "ArcticFox", "SnowLeopard"]
ANIM_NAMES = [
    "Idle", "Walk", "Run", "Sprint", "Jump",
    "Punch", "Kick", "Defend", "Dodge", "Fall",
    "Knockdown", "Recovery", "Elimination",
]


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
    unreal.log(f"Imported {name} + textures/materials + {len(anim_tasks)} animations")


unreal.log(f"ImportToUE5 EXPORT_ROOT: {EXPORT_ROOT}")
ImportSeaAndArena.run_sea_and_arena(include_arena=True)
for animal in ANIMALS:
    import_animal(animal)

eal.save_directory("/Game/Animals", only_if_is_dirty=False, recursive=True)
eal.save_directory("/Game/Environment", only_if_is_dirty=False, recursive=True)
unreal.log("ALL ASSETS IMPORTED AND SAVED!")
