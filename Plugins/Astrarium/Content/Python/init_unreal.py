# Executa uma vez após o carregamento do registro de recursos do editor.
import unreal
import make_astrarium

def _astrarium_is_editor():
    try:
        return str(unreal.SystemLibrary.get_engine_mode()).endswith('EDITOR')
    except Exception:
        return True

def _astrarium_startup(delta_seconds):
    if not _astrarium_is_editor():
        try:
            unreal.unregister_slate_post_tick_callback(_astrarium_handle)
        except Exception:
            pass
        return
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():return
    unreal.unregister_slate_post_tick_callback(_astrarium_handle)
    make_astrarium.run()

if not getattr(unreal, 'is_running_commandlet', lambda: False)() and _astrarium_is_editor():
    _astrarium_handle=unreal.register_slate_post_tick_callback(_astrarium_startup)
