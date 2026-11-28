import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
mat_factory = unreal.MaterialFactoryNew()

def make_ue_mat(folder, name, rgb, roughness=0.6, specular=0.4, emissive=None):
    if not eal.does_directory_exist(folder):
        eal.make_directory(folder)
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        mat = eal.load_asset(path)
    else:
        mat = asset_tools.create_asset(name, folder, unreal.Material, mat_factory)
    mel.delete_all_material_expressions(mat)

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

# 1. Arena Materials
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

# 2. Animal Materials
ANIMAL_SPECS = [
    ("PolarBear",   (0.95, 0.92, 0.85), (0.99, 0.97, 0.93)),
    ("GrizzlyBear", (0.38, 0.21, 0.11), (0.62, 0.42, 0.26)),
    ("ArcticWolf",  (0.68, 0.74, 0.82), (0.94, 0.96, 0.99)),
    ("ArcticFox",   (0.94, 0.48, 0.16), (0.98, 0.95, 0.90)),
    ("SnowLeopard", (0.76, 0.81, 0.86), (0.32, 0.38, 0.46)),
]

for name, fur_rgb, acc_rgb in ANIMAL_SPECS:
    m_folder = f"/Game/Animals/{name}/Materials"
    mats = {
        "Fur":        make_ue_mat(m_folder, f"M_{name}_Fur", fur_rgb, 0.72, 0.25),
        "NoseClaws":  make_ue_mat(m_folder, f"M_{name}_NoseClaws", (0.09, 0.08, 0.09), 0.35, 0.6),
        "EyeWhite":   make_ue_mat(m_folder, f"M_{name}_EyeWhite", (0.98, 0.98, 0.98), 0.2, 0.5),
        "EyeIris":    make_ue_mat(m_folder, f"M_{name}_EyeIris", (0.15, 0.09, 0.05), 0.15, 0.8),
        "Accent":     make_ue_mat(m_folder, f"M_{name}_Accent", acc_rgb, 0.72, 0.25),
    }
    skm = eal.load_asset(f"/Game/Animals/{name}/SKM_{name}")
    if skm:
        skm_mats = skm.materials
        for idx, sm in enumerate(skm_mats):
            sname = str(sm.material_slot_name)
            for k, mobj in mats.items():
                if k in sname:
                    sm.material_interface = mobj
                    break
        skm.materials = skm_mats
        eal.save_asset(f"/Game/Animals/{name}/SKM_{name}")

unreal.log("Materials applied and saved cleanly!")
