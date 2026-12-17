param([Parameter(Mandatory)][string]$Source, [string]$Game = $env:RAYMAN2_EXE)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path $Source).Path
$config = Join-Path $root 'local.json'
if (!$Game -and (Test-Path -LiteralPath $config)) {
    $Game = (Get-Content -LiteralPath $config -Raw | ConvertFrom-Json).gog
}
if (!$Game -or !(Test-Path -LiteralPath $Game -PathType Leaf)) {
    throw 'Pass -Game with the full path to your installed GOG Rayman2.exe.'
}
$Game = (Resolve-Path -LiteralPath $Game).Path
$vs = "$env:ProgramFiles\Microsoft Visual Studio\18\Community"
$bin = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake"
$logs = "$PSScriptRoot\buildlogs"
$tag = Split-Path $root -Leaf
New-Item -ItemType Directory -Force "$root\compat\VC98\Lib", $logs | Out-Null
$setup = "$vs\VC\Auxiliary\Build\vcvars32.bat"
cmd.exe /d /c "call `"$setup`" >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') }
}
$env:PATH = "$bin\CMake\bin;$bin\Ninja;$env:PATH"
Push-Location "$root\compat\VC98\Lib"
try {
    # Give LIB the decorated x86 signature for the undecorated DLL export.
    # Only the import library is linked. The helper object is never linked.
    "int __stdcall DirectInputCreateA(void *a,int b,void *c,void *d){return 0;}" | Set-Content stub.c -Encoding ASCII
    cl.exe /nologo /Zl /c stub.c
    if ($LASTEXITCODE) {throw 'Failed import signature'}
    "LIBRARY dinput.dll`r`nEXPORTS`r`nDirectInputCreateA" | Set-Content direct.def -Encoding ASCII
    lib.exe /nologo /machine:x86 /def:direct.def /out:direct.lib stub.obj
    if ($LASTEXITCODE) {throw 'Failed import lib'}
    lib.exe /nologo /machine:x86 /out:DINPUT.LIB direct.lib "$env:WindowsSdkDir\Lib\$env:WindowsSDKVersion\um\x86\dinput8.lib"
    if ($LASTEXITCODE) {throw 'Failed DirectInput library'}
} finally { Pop-Location }
@{vc6="$root\compat".Replace('\','/');gog=$Game.Replace('\','/')} | ConvertTo-Json -EscapeHandling EscapeNonAscii | Set-Content "$root\local.json" -Encoding ASCII
cmake.exe -S "$root" -B "$root\build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DR2_REGRESS=ON -DR2_USE_SDL=OFF *> "$logs\$tag-config.log"
if ($LASTEXITCODE) {throw 'Configure failed'}
cmake.exe --build "$root\build" --parallel 8 *> "$logs\$tag-build.log"
if ($LASTEXITCODE) {throw 'Build failed'}
