# Monta o pacote do Thunderstore: manifest.json, icon.png, README.md e os mods na RAIZ do .zip.
# Uso:  powershell -ExecutionPolicy Bypass -File .\thunderstore\package.ps1 [-Tag v0.4.0]
# Os binarios vem da release do GitHub (os mesmos que foram testados), nao do build local.
param([string]$Tag = "v0.4.0")
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$root = Split-Path $here -Parent

$manifest = Get-Content (Join-Path $here "manifest.json") -Raw | ConvertFrom-Json
if ("v$($manifest.version_number)" -ne $Tag) {
    throw "manifest.json diz $($manifest.version_number), mas a tag e $Tag. Atualize o version_number."
}
if ($manifest.name -notmatch '^[A-Za-z0-9_]+$') { throw "name do manifest so pode ter letras, numeros e _" }
if ($manifest.description.Length -gt 250) { throw "description passa de 250 caracteres ($($manifest.description.Length))" }

Add-Type -AssemblyName System.Drawing
$img = [System.Drawing.Image]::FromFile((Join-Path $here "icon.png"))
$size = "$($img.Width)x$($img.Height)"
$img.Dispose()
if ($size -ne "256x256") { throw "icon.png precisa ter 256x256 (tem $size)" }

$stage = Join-Path $root "thunderstore\build\stage"
Remove-Item (Join-Path $root "thunderstore\build") -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $stage | Out-Null

gh release download $Tag --repo biosim500/n64recomp-dualsense --dir $stage --pattern "*.nrm" --pattern "*.dll"
if ($LASTEXITCODE) { throw "falha ao baixar a release $Tag" }

Copy-Item (Join-Path $here "manifest.json"), (Join-Path $here "icon.png"), (Join-Path $here "README.md") $stage

$zip = Join-Path $root "thunderstore\build\biosim-$($manifest.name)-$($manifest.version_number).zip"
# Compacta o CONTEUDO da pasta (nao a pasta), como o Thunderstore exige.
Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zip -Force
Write-Host "OK: $zip"
