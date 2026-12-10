# Compila o mod (.nrm) e a DLL nativa e instala na pasta do Recomp.
# Uso:  powershell -ExecutionPolicy Bypass -File .\build.ps1 [-NoInstall]
param(
    [string]$GameDir = "C:\Recomp Library\Star Fox 64 Recompiled",
    [switch]$NoInstall
)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$modDir = Join-Path $root "mod"
$toolsDir = Join-Path $root "tools"

foreach ($t in "clang", "ld.lld", "make", "zig") {
    if (-not (Get-Command $t -ErrorAction SilentlyContinue)) {
        throw "Ferramenta '$t' nao encontrada no PATH. Veja o README.md (secao Ferramentas)."
    }
}

# --- RecompModTool (baixado uma vez dos releases do N64Recomp) ---
$modTool = Get-ChildItem $toolsDir -Recurse -Filter "RecompModTool.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $modTool) {
    New-Item -ItemType Directory -Force $toolsDir | Out-Null
    $rel = Invoke-RestMethod "https://api.github.com/repos/N64Recomp/N64Recomp/releases/latest"
    $asset = $rel.assets | Where-Object { $_.name -eq "RecompModTool.exe" } | Select-Object -First 1
    if (-not $asset) { throw "Nao achei RecompModTool.exe no release $($rel.tag_name). Baixe manualmente para .\tools" }
    Write-Host "Baixando $($asset.name) ($($rel.tag_name))..."
    Invoke-WebRequest $asset.browser_download_url -OutFile (Join-Path $toolsDir $asset.name)
    $modTool = Get-ChildItem $toolsDir -Recurse -Filter "RecompModTool.exe" | Select-Object -First 1
}

# --- 1. Codigo do mod (MIPS) ---
Push-Location $modDir
try {
    make
    if ($LASTEXITCODE) { throw "make falhou" }
    & $modTool.FullName mod.toml build
    if ($LASTEXITCODE) { throw "RecompModTool falhou" }
} finally { Pop-Location }

# --- 1b. Mod separado "Radio no DualSense" (depende do sf64_dualsense; usa a decomp de mod\) ---
$radioDir = Join-Path $root "radio"
Push-Location $radioDir
try {
    make
    if ($LASTEXITCODE) { throw "make (radio) falhou" }
    & $modTool.FullName mod.toml build
    if ($LASTEXITCODE) { throw "RecompModTool (radio) falhou" }
} finally { Pop-Location }

# --- 2. DLL nativa (x64 Windows) ---
$outDll = Join-Path $modDir "build\n64recomp_dualsense.dll"
zig cc -shared -O2 -target x86_64-windows-gnu -o $outDll (Join-Path $root "native\n64recomp_dualsense.c")
if ($LASTEXITCODE) { throw "Compilacao da DLL falhou" }

$nrm = Join-Path $modDir "build\sf64_dualsense.nrm"
$radioNrm = Join-Path $radioDir "build\sf64_dualsense_radio.nrm"
Write-Host "OK: $nrm"
Write-Host "OK: $radioNrm"
Write-Host "OK: $outDll"

# --- 3. Instalar ---
if (-not $NoInstall) {
    $mods = Join-Path $GameDir "mods"
    New-Item -ItemType Directory -Force $mods | Out-Null
    if (Get-Process Starfox64Recompiled -ErrorAction SilentlyContinue) { throw "Feche o jogo antes de instalar (a DLL fica travada enquanto ele roda)." }
    Remove-Item (Join-Path $mods "sf64_dualsense.dll") -ErrorAction SilentlyContinue  # nome antigo da DLL (v0.1)
    Copy-Item $nrm, $radioNrm, $outDll $mods -Force
    Write-Host "Instalado em $mods"
}
