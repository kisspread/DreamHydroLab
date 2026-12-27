"""Create the DreamHydroLab study level. Re-running preserves existing study settings."""
import unreal as u
root = '/DreamHydroLab/Demo'
path = root + '/L_DreamHydroLab'
lib = u.EditorAssetLibrary
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
for name in ['M_HydroLabSky', 'M_HydroLabBank', 'M_HydroLabWater', 'M_HydroLabCurtain', 'M_HydroLabBarrel', 'NS_HydroLabMist']:
    asset = root + '/' + name
    assert lib.does_asset_exist(asset) and lib.load_asset(asset), asset
if lib.does_asset_exist(path):
    assert levels.load_level(path)
else:
    assert levels.new_level(path)
world = editor.get_editor_world()
world.get_world_settings().set_editor_property("default_game_mode", u.HydroLabMode.static_class())
study = next((a for a in actors.get_all_level_actors() if isinstance(a,u.HydroLabStudy)), None)
if study is None:
    study = actors.spawn_actor_from_class(u.HydroLabStudy, u.Vector(0,0,0))
if study.get_actor_label() in ("DreamHydro Lab  |  Play to explore 1-6", "HydroLabStudy"):
    study.set_actor_label("DreamHydro Lab  |  Play to explore")
if not any(isinstance(a, u.PlayerStart) for a in actors.get_all_level_actors()):
    actors.spawn_actor_from_class(u.PlayerStart,u.Vector(-600,0,150))
editor.set_level_viewport_camera_info(u.Vector(-600,0,82),u.Rotator(0,-6.1,0))
assert levels.save_current_level()
u.log("HYDROLAB_MAP_SAVED " + world.get_path_name())
