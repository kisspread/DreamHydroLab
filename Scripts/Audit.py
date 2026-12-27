import unreal as u
ar = u.AssetRegistryHelpers.get_asset_registry()
ar.wait_for_completion()
sub = u.get_editor_subsystem(u.ContentBrowserDataSubsystem)
sources = [str(x) for x in sub.get_active_data_sources()]
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
mode = world.get_world_settings().get_editor_property("default_game_mode")
assets = sorted(str(a.asset_name) for a in ar.get_assets_by_path('/DreamHydroLab/Demo',True))
u.log("HYDROLAB_AUDIT " + str([world.get_path_name(),str(mode),sources,assets]))
assert 'AssetData' in sources and 'HydroLabMode' in str(mode) and 'L_DreamHydroLab' in world.get_path_name()
assert {'M_HydroLabBank','M_HydroLabWater','M_HydroLabSky','M_HydroLabCurtain','M_HydroLabBarrel','L_DreamHydroLab','NS_HydroLabMist'} <= set(assets)
assert any(isinstance(a,u.HydroLabStudy) for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors())
assert u.find_object(None,'/Script/DreamWorldEditor.DreamWaterEdMode') is None
assert "DreamHydroLab" in u.PluginBlueprintLibrary.get_enabled_plugin_names()
assert ar.get_assets_by_path("/Game", True), "Host content disappeared"
packages = ar.get_assets_by_path("/DreamHydroLab", True)
expected = {"MS_hydro_dcoastline","MS_hydro_drunnels","MS_hydro_dshelf"}
assert expected <= {str(asset.asset_name) for asset in packages}
options = u.AssetRegistryDependencyOptions(include_soft_package_references=True,
    include_hard_package_references=True)
for asset in packages:
    refs = ar.get_dependencies(asset.package_name, options) or []
    host_refs = [str(path) for path in refs if str(path).startswith("/Game/")]
    assert not host_refs, (asset.package_name, host_refs)
u.log("HYDROLAB_AUDIT_OK plugin assets=" + str(len(packages)))
