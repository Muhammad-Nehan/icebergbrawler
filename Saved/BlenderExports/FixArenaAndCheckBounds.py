import unreal

eal = unreal.EditorAssetLibrary

arena = eal.load_asset("/Game/Environment/Arena/SM_IcebergArena")
if arena:
    b = arena.get_bounds()
    unreal.log(f"ARENA_BOUNDS: origin={b.origin}, extent={b.box_extent}")
    bs = arena.get_editor_property("body_setup")
    if bs:
        bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        unreal.log("Set SM_IcebergArena collision to CTF_USE_COMPLEX_AS_SIMPLE")
    eal.save_asset("/Game/Environment/Arena/SM_IcebergArena")

skm = eal.load_asset("/Game/Animals/PolarBear/SKM_PolarBear")
if skm:
    b2 = skm.get_bounds()
    unreal.log(f"POLAR_BOUNDS: origin={b2.origin}, extent={b2.box_extent}")
