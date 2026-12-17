param(
    [string]$Source = (Split-Path -Parent $PSScriptRoot),
    [string]$Game = $env:RAYMAN2_EXE,
    [switch]$PrepareOnly
)
$ErrorActionPreference = 'Stop'
$revision = '0379c83877bb864177912c00306d3f8db1423332'
$repo = (Resolve-Path -LiteralPath $Source).Path.Replace('\','/')
if (!$PrepareOnly) {
    if (!$Game -or !(Test-Path -LiteralPath $Game -PathType Leaf)) {
        throw 'Pass -Game with the full path to your installed GOG Rayman2.exe.'
    }
    $Game = (Resolve-Path -LiteralPath $Game).Path
}
Push-Location -LiteralPath $PSScriptRoot
try {
    foreach ($item in @('base.tar','patched','client')) {
        if (Test-Path -LiteralPath $item) { throw "Use an empty kit extraction. Already present $item" }
    }
    git -C "$repo" archive --format=tar --output="$PSScriptRoot\base.tar" $revision
    if ($LASTEXITCODE) {throw "Unable to archive $revision"}
    foreach ($tree in @('patched','client')) {
        New-Item -ItemType Directory -Path $tree | Out-Null
        tar.exe -xf base.tar -C $tree
        if ($LASTEXITCODE) {throw "Failed to extract $tree"}
        if ($tree -eq 'patched') {
            python -B install.py patched --headless
        } else {
            python -B install.py client
            if ($LASTEXITCODE) {throw 'Failed to patch client'}
            python -B wgl/install.py client
        }
        if ($LASTEXITCODE) {throw "Failed to patch $tree"}
        if (!$PrepareOnly) { & "$PSScriptRoot\build.ps1" -Source $tree -Game $Game }
    }
} finally { Pop-Location }
