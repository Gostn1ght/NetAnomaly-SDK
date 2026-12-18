[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$EditorData,
    [Parameter(Mandatory)][string]$GameData,
    [Parameter(Mandatory)][string]$EditorShaders,
    [string]$ExtraTextures,
    [string]$SoundFallback,
    [string]$MenuFallback,
    [string]$Configuration = 'RelWithDebInfo',
    [switch]$StageOnly
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$bin = "$root/build/x64/Editors-Windows/bin/$Configuration"
$lib = "$root/build/x64/Editors-Windows/lib/$Configuration"
$stage = "$root/build/NativeRelease"
$EditorData = (Resolve-Path -LiteralPath $EditorData).Path
$GameData = (Resolve-Path -LiteralPath $GameData).Path
function Copy-Tree([string]$from, [string]$to) {
    if (!(Test-Path -LiteralPath $from -PathType Container)) {throw "Missing directory: $from"}
    & robocopy $from $to /E /XJ /R:1 /W:1 /NFL /NDL /NJH /NJS /NP /XF mod_system_ixray.ltx mod_script_ixray.ltx *.exe *.bat *.ps1 *.cmd *.dll
    if ($LASTEXITCODE -ge 8) {throw "Cannot copy $from"}
}
function Adapt-LocalEditorScripts([string]$stage) {
    $file = Join-Path $stage 'gamedata/scripts/se_item.script'
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { return }
    # Preserve the original CP1251 bytes while wrapping this optional Lost Zone class.
    $encoding = [Text.Encoding]::Latin1
    $lua = [IO.File]::ReadAllText($file, $encoding)
    $start = 'class "se_walkie" (cse_alife_item_walkietalkie)'
    $guard = 'if cse_alife_item_walkietalkie ~= nil then'
    $from = $lua.IndexOf($start,[StringComparison]::Ordinal)
    if ($from -lt 0 -or $lua.Contains($guard)) { return }
    $nl = if ($lua.Contains("`r`n")) { "`r`n" } else { "`n" }
    $marker = ('-' * 80) + $nl + 'function stats()'
    $end = $lua.IndexOf($marker,$from,[StringComparison]::Ordinal)
    if ($end -le $from -or $lua.LastIndexOf($start) -ne $from -or !$lua.Substring($from,$end-$from).TrimEnd().EndsWith('end')) {
        throw 'Unexpected optional walkietalkie script layout; no rewrite performed'
    }
    $lua = $lua.Insert($end, 'end -- optional Lost Zone engine class' + $nl + $nl).Insert($from, $guard + $nl)
    [IO.File]::WriteAllText($file, $lua, $encoding)
}
if (Test-Path $stage) {throw "Choose a clean output directory. Existing data in $stage will not be overwritten."}
& {
    New-Item -ItemType Directory -Path $stage | Out-Null
    Copy-Tree "$EditorData/rawdata" "$stage/rawdata"
    Copy-Tree "$EditorData/gamedata" "$stage/gamedata"
    foreach ($dir in 'configs','scripts','anims','ai') {
        Copy-Tree "$GameData/$dir" "$stage/gamedata/$dir"
    }
    Copy-Tree $EditorShaders "$stage/gamedata/shaders/editor"
    Copy-Tree "$GameData/meshes/dm" "$stage/gamedata/meshes/dm"
    Adapt-LocalEditorScripts $stage
    $menu = Join-Path "$stage/gamedata/configs/ui" 'message_box.xml'
    if (!(Test-Path -LiteralPath $menu -PathType Leaf)) {
        if (!$MenuFallback) { throw 'Missing configs/ui/message_box.xml; supply -MenuFallback from a compatible local gamedata.' }
        $menuSource = (Resolve-Path -LiteralPath $MenuFallback).Path
        [xml]$menuDocument = Get-Content -LiteralPath $menuSource -Raw
        if (!$menuDocument.SelectSingleNode('/w/message_box_invalid_pass') -or !$menuDocument.SelectSingleNode('/w/message_box_download_level')) { throw 'Incompatible message-box templates' }
        Copy-Item -LiteralPath $menuSource -Destination $menu
    }
    if ($ExtraTextures) { Copy-Tree $ExtraTextures "$stage/gamedata/textures" }
    Copy-Item "$EditorData/gamedata/configs/fonts.ltx" "$stage/gamedata/configs" -Force
    Copy-Item "$GameData/*.xr" "$stage/gamedata"
    $stagedFallback = Join-Path "$stage/gamedata/sounds" '$no_sound.ogg'
    if ($SoundFallback) {
        $fallback = (Resolve-Path -LiteralPath $SoundFallback).Path
    } elseif (Test-Path -LiteralPath (Join-Path "$GameData/sounds" '$no_sound.ogg') -PathType Leaf) {
        $fallback = Join-Path "$GameData/sounds" '$no_sound.ogg'
    } else {
        $fallback = $stagedFallback
    }
    if (!(Test-Path -LiteralPath $fallback -PathType Leaf)) { throw 'Missing $no_sound.ogg; supply -SoundFallback from your local gamedata.' }
    $bytes = [IO.File]::ReadAllBytes($fallback)
    if ($bytes.Length -lt 100 -or [Text.Encoding]::ASCII.GetString($bytes, 0, 4) -ne 'OggS' -or [Text.Encoding]::ASCII.GetString($bytes).IndexOf('vorbis') -lt 0) {
        throw 'Invalid fallback Ogg Vorbis file'
    }
    if ($fallback -ne $stagedFallback) {
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $stagedFallback) | Out-Null
        Copy-Item -LiteralPath $fallback -Destination $stagedFallback -Force
    }
    $xml = "$stage/gamedata/configs/text/rus/ui_st_mm.xml"
    if (Test-Path $xml) {
        $encoding = [Text.Encoding]::Latin1
        $text = [IO.File]::ReadAllText($xml,$encoding)
        $text = $text.Replace(':;<=>',':;&lt;=&gt;').Replace("#$&'", "#$&amp;'")
        [IO.File]::WriteAllText($xml,$text,$encoding)
    }
    foreach ($dir in 'rawdata/levels','rawdata/groups','logs','temp','import','_appdata_studio_') {
        New-Item -ItemType Directory -Force -Path "$stage/$dir" | Out-Null
    }
    Copy-Item "$root/ActorEditorLevel.cform","$root/fsfactory.ltx","$root/fsgame.ltx","$root/LICENSE.md" $stage
    (Get-Content "$root/fs.ltx" -Raw).Replace('_appdata_ixray_', '_appdata_studio_') | Set-Content "$stage/fs.ltx" -Encoding ascii
}
foreach ($file in 'fs.ltx','gamedata/configs/system.ltx','gamedata/configs/game.ltx','gamedata/configs/defines.ltx','gamedata/shaders.xr','gamedata/shaders_xrlc.xr','gamedata/gamemtl.xr','gamedata/particles.xr','gamedata/meshes/dm/rain.dm','rawdata/default_shortcuts.json') {
    if (!(Test-Path "$stage/$file" -PathType Leaf)) {throw "Missing data: $file"}
}
if ($StageOnly) {return}
$hostName = 'NetAnomaly Studio.exe'
$modules = 'LevelEditor','ActorEditor','ParticlesEditor','ShaderEditor','TerrainEditor' | ForEach-Object {"Studio.$_.dll"}
foreach ($name in @($hostName,'xrCore.dll','xrECore.dll','xrGame.dll','xrSE_Factory.dll','xrDXT.dll','xrRender_R4.dll','SDL3.dll')) {
    if (!(Test-Path -LiteralPath "$bin/$name" -PathType Leaf)) {throw "Missing runtime build output: $name"}
}
foreach ($name in $modules) {
    if (!(Test-Path -LiteralPath "$bin/$name" -PathType Leaf) -and !(Test-Path -LiteralPath "$lib/$name" -PathType Leaf)) {throw "Missing editor module: $name"}
}
Copy-Item "$bin/$hostName","$bin/*.dll","$bin/*.ini" $stage -Force
foreach ($name in $modules) {
    if (!(Test-Path -LiteralPath "$bin/$name" -PathType Leaf)) {
        Copy-Item -LiteralPath "$lib/$name" -Destination $stage -Force
    }
}
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -property installationPath
$crt = Get-ChildItem "$vs/VC/Redist/MSVC/*/x64/Microsoft.VC143.CRT" -Directory | Sort-Object FullName -Descending | Select-Object -First 1
if (!$crt) {throw 'VC143 runtime missing'}
Copy-Item "$($crt.FullName)/*.dll" $stage -Force
if (@(Get-ChildItem $stage -Recurse -Filter *.exe).Count -ne 1) {throw 'Unexpected additional executable'}
Compress-Archive -Path "$stage/*" -DestinationPath "$root/build/NetAnomaly-Studio-Native-x64.zip" -CompressionLevel Fastest -Force
