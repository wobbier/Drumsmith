[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^(Game_Win64_(Debug|Release|Profile|Retail)|Editor_(Debug|Release|Retail))$')]
    [string]$Configuration,
    [Parameter(Mandatory)][string]$Destination
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$build = Join-Path $root ".build/$Configuration"
$editor = $Configuration.StartsWith('Editor_')
$exe = if ($editor) { 'Havana.exe' } else { 'Game_EntryPoint_x64.exe' }
$package = (New-Item -ItemType Directory -Path $Destination).FullName

function Export-TrackedFiles([string]$Repository, [string]$Target, [string[]]$Paths) {
    $archive = [IO.Path]::GetTempFileName()
    try {
        git -C $Repository archive --format=zip -0 "--output=$archive" HEAD -- $Paths
        if ($LASTEXITCODE) { throw "Cannot export $Repository" }
        # Windows tar can decode UTF-8 song names in the OEM code page.
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        [IO.Compression.ZipFile]::ExtractToDirectory($archive, $Target, [Text.Encoding]::UTF8)
    }
    finally {
        Remove-Item -LiteralPath $archive
    }
}

Copy-Item -LiteralPath "$build/$exe" -Destination $package
Copy-Item "$root/Engine/Source/Scripting/ScriptCore.runtimeconfig.json" $package
$required = @('rtmidi.dll', 'ScriptCore.dll', 'Game.Script.dll', 'nethost.dll')
$required += if ($Configuration.EndsWith('_Debug')) { 'SDL2d.dll' } else { 'SDL2.dll' }
if (!$Configuration.EndsWith('_Retail')) { $required += 'OptickCore.dll' }
$fmod = if ($Configuration -match '_(Retail|Profile)$') { 'fmod.dll' } else { 'fmodL.dll' }
if ((Test-Path "$root/Engine/ThirdParty/FMOD/api") -or (Test-Path "$build/$fmod")) {
    $required += $fmod
}
foreach ($dll in $required) {
    Copy-Item -LiteralPath "$build/$dll" -Destination $package
}

if ($Configuration.EndsWith('_Release')) {
    Export-TrackedFiles $root $package @('Assets', 'Mods/Campaign', 'Settings.json', 'Project/Game.meproj',
        'Project/Background.png', 'Project/Background.png.meta', 'Project/Title.png', 'Project/Title.png.meta')
    $engine = (New-Item -ItemType Directory -Path "$package/Engine").FullName
    Export-TrackedFiles "$root/Engine" $engine @('Assets', 'Tools/Win64/shaderc.exe', 'Tools/Win64/texturec.exe')
    $required += 'Project/Game.meproj', 'Assets/MainMenu.lvl', 'Assets/Example.lvl', 'Assets/Config/ProjectSettings.json',
        'Mods/Campaign/mod.json', 'Engine/Tools/Win64/shaderc.exe', 'Engine/Tools/Win64/texturec.exe'
}
foreach ($file in $required) {
    if (!(Test-Path -LiteralPath "$package/$file" -PathType Leaf)) { throw "Missing $file in $Configuration" }
}

$commit = git -C $root rev-parse HEAD
$engineCommit = git -C "$root/Engine" rev-parse HEAD
@{
    configuration = $Configuration
    executable = $exe
    commit = $commit
    engine = $engineCommit
    sha256 = (Get-FileHash "$package/$exe").Hash
    includesAssets = $Configuration.EndsWith('_Release')
    audio = Test-Path "$package/fmod*.dll"
} | ConvertTo-Json | Set-Content "$package/build.json" -Encoding utf8
