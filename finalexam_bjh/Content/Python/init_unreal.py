import unreal


def prepare_pulse_assets(_delta_time):
    unreal.unregister_slate_post_tick_callback(pulse_setup_handle)
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    for name in ('M_PulseSurface', 'M_PulseLight'):
        material = assets.load_asset(f'/Game/Pulse/Materials/{name}')
        if material and not material.get_editor_property('used_with_instanced_static_meshes'):
            material.set_editor_property('used_with_instanced_static_meshes', True)
            unreal.MaterialEditingLibrary.recompile_material(material)
            if assets.save_loaded_asset(material):
                unreal.log(f'PULSE: Instanced static mesh material saved: {name}')


pulse_setup_handle = unreal.register_slate_post_tick_callback(prepare_pulse_assets)
