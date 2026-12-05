import os
import unreal

EXPORT_ROOT = os.path.dirname(os.path.abspath(__file__))
UI_TEX_DIR = os.path.join(EXPORT_ROOT, "UI")
UE_UI_TEX_PATH = "/Game/UI/Textures"


def import_ui_texture(filename: str, asset_name: str, srgb: bool = True):
    filepath = os.path.join(UI_TEX_DIR, filename)
    if not os.path.exists(filepath):
        unreal.log_warning(f"UI texture missing: {filepath}")
        return None

    task = unreal.AssetImportTask()
    task.filename = filepath
    task.destination_path = UE_UI_TEX_PATH
    task.destination_name = asset_name
    task.automated = True
    task.replace_existing = True
    task.save = True

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    asset_path = f"{UE_UI_TEX_PATH}/{asset_name}"
    tex = unreal.EditorAssetLibrary.load_asset(asset_path)
    if tex is not None:
        tex.set_editor_property(
            "compression_settings",
            unreal.TextureCompressionSettings.TC_DEFAULT if srgb else unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        )
        tex.set_editor_property("srgb", srgb)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        try:
            tex.post_edit_change()
        except Exception:
            pass
        unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)
        unreal.log(f"Imported crisp UI texture: {asset_path}")
    return tex


def import_all_ui():
    if not unreal.EditorAssetLibrary.does_directory_exist(UE_UI_TEX_PATH):
        unreal.EditorAssetLibrary.make_directory(UE_UI_TEX_PATH)

    textures = [
        ("T_UI_MenuBackdrop.png", "T_UI_MenuBackdrop"),
        ("T_UI_MenuVignette.png", "T_UI_MenuVignette"),
        ("T_UI_Plate_Glass.png", "T_UI_Plate_Glass"),
        ("T_UI_Plate_Sub.png", "T_UI_Plate_Sub"),
        ("T_UI_Plate_GoldActive.png", "T_UI_Plate_GoldActive"),
        ("T_UI_Btn_Brass.png", "T_UI_Btn_Brass"),
        ("T_UI_Btn_BrassHover.png", "T_UI_Btn_BrassHover"),
        ("T_UI_Btn_Slate.png", "T_UI_Btn_Slate"),
        ("T_UI_Btn_SlateHover.png", "T_UI_Btn_SlateHover"),
        ("T_UI_Input_Normal.png", "T_UI_Input_Normal"),
        ("T_UI_Input_Focus.png", "T_UI_Input_Focus"),
        ("T_Icon_Crown.png", "T_Icon_Crown"),
        ("T_Icon_Skull.png", "T_Icon_Skull"),
        ("T_Icon_Strike.png", "T_Icon_Strike"),
        ("T_Icon_Rope.png", "T_Icon_Rope"),
    ]
    for animal in ("PolarBear", "GrizzlyBear", "ArcticWolf", "ArcticFox", "SnowLeopard"):
        textures.append((f"T_Portrait_{animal}.png", f"T_Portrait_{animal}"))

    for fname, aname in textures:
        import_ui_texture(fname, aname, srgb=True)

    unreal.EditorAssetLibrary.save_directory("/Game/UI", only_if_is_dirty=False, recursive=True)
    unreal.log("ALL UI TEXTURES IMPORTED AND SAVED!")


if __name__ == "__main__":
    import_all_ui()
