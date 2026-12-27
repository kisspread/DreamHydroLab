[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Project,
    [ValidateRange(1,12)][int]$Scene=1,
    [switch]$Editor,
    [string[]]$Extra=@()
)
$ErrorActionPreference='Stop'
$projectFile=(Get-Item -LiteralPath $Project).FullName
if ([IO.Path]::GetExtension($projectFile) -ne '.uproject') { throw 'Expected a .uproject file' }
$exe=[IO.Path]::GetFullPath("$PSScriptRoot\..\..\..\..\Binaries\Win64\UnrealEditor.exe")
$options=@(('"' + $projectFile + '"'),'/DreamHydroLab/Demo/L_DreamHydroLab','-EnablePlugins=DreamHydroLab','-NoSplash')
if (!$Editor) { $options+=@('-game','-windowed','-ResX=1600','-ResY=900','-ForceRes',"-HydroLabScene=$Scene",'-ExecCmds="t.MaxFPS 90"') }
Start-Process -FilePath $exe -ArgumentList ($options+$Extra)
