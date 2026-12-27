"""Publish staged generator output into the plugin using UE package APIs."""
import json
import unreal as ue
from pathlib import Path

manifest = Path(ue.Paths.project_saved_dir()) / 'Experiments/DreamHydroLab/Publish.json'
entries = json.loads(manifest.read_text(encoding='utf-8-sig'))
assets = ue.EditorAssetLibrary
for item in entries:
    source = item["source"]
    destination = item["destination"]
    assert source.startswith(("/Game/Experiments/DreamHydroLab/", "/Game/DreamSFX/Graphs/MS_hydro_d"))
    assert destination.startswith(("/DreamHydroLab/Audio/", "/DreamHydroLab/Demo/"))
    assert not assets.does_asset_exist(destination), destination
    asset = assets.duplicate_asset(source, destination)
    assert asset and assets.save_loaded_asset(asset, False), destination
    assert asset.get_path_name().split('.')[0] == destination
    ue.log("HYDROLAB_PUBLISHED " + destination)
ue.log("HYDROLAB_PUBLISH_OK")
