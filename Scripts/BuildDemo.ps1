[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Project,
    [Parameter(Mandatory)][ValidateSet('Materials','FX','Audio')][string]$Group,
    [ValidateSet('Bank','Water','Barrel','Curtain','Sky')][string[]]$Materials=@('Sky','Bank','Water','Curtain','Barrel')
)
# Authoring only. Close editors using this plugin before replacing generated packages.
$ErrorActionPreference='Stop'
$plugin=Split-Path $PSScriptRoot
$projectFile=(Get-Item -LiteralPath $Project).FullName
$root=Split-Path $projectFile
$editor=[IO.Path]::GetFullPath("$plugin\..\..\..\Binaries\Win64\UnrealEditor-Cmd.exe")
$work=Join-Path $root 'Saved\Experiments\DreamHydroLab'
$backup=Join-Path $work ("Publish-"+[guid]::NewGuid().ToString('N'))
$manifest=Join-Path $work 'Publish.json'
if(Test-Path -LiteralPath $manifest){throw "Previous publication pending: $manifest"}
$names=switch($Group){
    Materials { $Materials | Select-Object -Unique | ForEach-Object {"M_HydroLab$_"} }
    Audio { 'MS_hydro_dcoastline','MS_hydro_drunnels','MS_hydro_dshelf' }
    FX { 'NS_HydroLabMist' }
}
$entries=foreach($name in $names){
    $folder=if ($Group -eq 'Audio'){'Audio'}else{'Demo'}
    $stage=if ($Group -eq 'Audio'){'DreamSFX/Graphs'}else{'Experiments/DreamHydroLab'}
    $tmp="$root/Content/$stage/$name.uasset"
    $dest="$plugin/Content/$folder/$name.uasset"
    if(Test-Path -LiteralPath $tmp){throw "Refusing to replace existing host asset $tmp"}
    $file=$null
    if($Group -ne 'Audio'){
        $type=if ($Group -eq 'FX'){'FX'}else{'Shader'}
        $ext=if ($Group -eq 'FX'){'dfs'}else{'dss'}
        $file="$root/DreamSource/$type/Experiments/DreamHydroLab/$name.$ext"
        if(Test-Path -LiteralPath $file){throw "Refusing to overwrite existing source $file"}
    }
    [pscustomobject]@{name=$name;source="/Game/$stage/$name";destination="/DreamHydroLab/$folder/$name";
        tmp=$tmp;dest=$dest;file=$file;previous="$backup/$name.uasset"}
}
function Invoke-LabGenerator([string]$Name,[string[]]$Options){
    $log="$backup/$Name.log"
    & $editor $projectFile @Options '-EnablePlugins=DreamHydroLab' -unattended -nop4 -nosound -nullrhi "-abslog=$log" -stdout | Out-Null
    if($LASTEXITCODE){throw "Generation failed. See $log"}
}
New-Item -ItemType Directory -Path $backup | Out-Null
ConvertTo-Json -InputObject @($entries) | Set-Content -LiteralPath $manifest -Encoding utf8NoBOM
$removed=@()
$complete=$false
try {
    if ($Group -eq 'Audio') {
        Invoke-LabGenerator Audio @('-run=DreamSFXGraphAssets',"-SourceDir=$plugin\Authoring\Sound","-Report=$backup\Graph.json",'-Force')
        $report=Get-Content "$backup\Graph.json" -Raw | ConvertFrom-Json
        if(!$report.ok -or $report.results.Count -ne 3){throw 'DreamSFX generation incomplete'}
    } else {
        foreach($entry in $entries){
            New-Item -ItemType Directory -Force -Path (Split-Path $entry.file) | Out-Null
            Copy-Item -LiteralPath "$plugin/Authoring/$type/$(Split-Path $entry.file -Leaf)" -Destination $entry.file
            if($Group -eq 'FX'){
                Invoke-LabGenerator FX @('-run=DreamFX',"-File=$($entry.file)",'-Force')
            }else{
                Invoke-LabGenerator $entry.name @('-run=DreamShader','compile',"-Source=$($entry.file)",'-Force')
            }
        }
    }
    foreach($entry in $entries){
        if(!(Test-Path -LiteralPath $entry.tmp -PathType Leaf)){throw "Missing $($entry.tmp)"}
        if(Test-Path -LiteralPath $entry.dest){
            Move-Item -LiteralPath $entry.dest -Destination $entry.previous
        }
        $removed+=$entry
    }
    Invoke-LabGenerator Publish @('-run=pythonscript',"-script=$PSScriptRoot/Publish.py")
    if(!(Select-String -LiteralPath "$backup/Publish.log" -SimpleMatch 'HYDROLAB_PUBLISH_OK' -Quiet)){throw 'No publication receipt'}
    foreach($entry in $entries){
        if(!(Test-Path -LiteralPath $entry.dest -PathType Leaf)){throw "Missing $($entry.dest)"}
    }
    $complete=$true
} finally {
    if(!$complete){
        foreach($entry in $removed){
            if(Test-Path -LiteralPath $entry.dest){Move-Item -LiteralPath $entry.dest -Destination "$backup/failed-$($entry.name).uasset"}
            if(Test-Path -LiteralPath $entry.previous){Move-Item -LiteralPath $entry.previous -Destination $entry.dest}
        }
    }
    foreach($entry in $entries){
        foreach($item in $entry.tmp,$entry.file){
            if($item -and (Test-Path -LiteralPath $item -PathType Leaf)){
                Move-Item -LiteralPath $item -Destination "$backup/staged-$(Split-Path $item -Leaf)"
            }
        }
    }
    Move-Item -LiteralPath $manifest -Destination "$backup/Publish.json"
}
Write-Host "Published $Group. Backup and logs: $backup"
