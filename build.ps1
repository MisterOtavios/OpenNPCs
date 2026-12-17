# Compila o plugin gsp_path.dll (32 bits, MinGW-w64).
# Uso (no PowerShell, dentro desta pasta):  powershell -ExecutionPolicy Bypass -File .\build.ps1

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$src  = Join-Path $root "src"
$sdk  = Join-Path $root "sdk"
$out  = Join-Path $root "gsp_path.dll"

# 1) acha um g++ de 32 bits (i686)
$cxx = $null
foreach ($name in @("i686-w64-mingw32-g++", "g++")) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($null -eq $cmd) { continue }
    $machine = (& $cmd.Source -dumpmachine).Trim()
    if ($machine -like "i686*") { $cxx = $cmd.Source; break }
    Write-Host "Ignorando $name ($machine nao e 32 bits)"
}
if ($null -eq $cxx) {
    throw "Nao achei um g++ de 32 bits (i686). Instale o MinGW-w64 i686 (ex.: winlibs, versao i686) e coloque a pasta bin dele no PATH."
}
Write-Host "Compilador: $cxx"

# 2) fontes: tudo de src\ + o amxplugin.cpp do SDK
$sources = @(Get-ChildItem -Path $src -Filter *.cpp | ForEach-Object { $_.FullName })
$sources += (Join-Path $sdk "amxplugin.cpp")

$gppArgs = @(
    "-std=c++17", "-O2", "-s", "-shared", "-static",
    "-DWIN32", "-DHAVE_STDINT_H",
    "-Wno-attributes", "-Wno-unknown-pragmas",
    "-I$src", "-I$sdk", "-I$(Join-Path $sdk amx)"
) + $sources + @(
    (Join-Path $root "exports.def"),
    "-o", $out,
    "-Wl,--kill-at"
)

# 3) compila
if (Test-Path $out) { Remove-Item $out -Force }
& $cxx @gppArgs
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $out)) { throw "Falha na compilacao (veja os erros acima)." }

$kb = [math]::Round((Get-Item $out).Length / 1KB)
Write-Host ""
Write-Host "OK: $out ($kb KB)"

# 4) confere exports (se o objdump da mesma instalacao estiver disponivel)
$prefix  = if ((Split-Path $cxx -Leaf) -like "i686-w64-mingw32-*") { "i686-w64-mingw32-" } else { "" }
$objdump = Join-Path (Split-Path $cxx) "${prefix}objdump.exe"
if (Test-Path $objdump) {
    Write-Host "Exports (devem ser so estes 5: AmxLoad, AmxUnload, Load, Supports, Unload):"
    & $objdump -p $out | Select-String "^\s+\[\s*\d+\]\s+\w+" | ForEach-Object { "  " + $_.Line.Trim() }
}
