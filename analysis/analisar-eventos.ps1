# Le o CSV do gravador de eventos (opcao "Registrar eventos" do mod) e gera um relatorio legivel:
#  - por fase: os sons mais frequentes, com nome (NA_SE_*), quantas vezes tocaram perto da camera
#  - cada marcador (Start apertado) com os eventos dos 2,5 s anteriores
# Uso: powershell -ExecutionPolicy Bypass -File .\analysis\analisar-eventos.ps1 [-Csv caminho] [-Top 25]
param(
    [string]$Csv = "C:\Recomp Library\Star Fox 64 Recompiled\mods\n64recomp_dualsense_events.csv",
    [int]$Top = 25,
    [int]$Perto = 600   # "distancia" (maior eixo relativo a camera) abaixo da qual o som conta como perto
)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$inc = Join-Path $root "mod\sf64\include"
if (-not (Test-Path $Csv)) { throw "CSV nao encontrado: $Csv (ligue 'Registrar eventos' no menu do mod e jogue)" }

# Nomes dos sons a partir da decomp
$sfx = @{}
foreach ($l in Get-Content (Join-Path $inc "sfx.h")) {
    if ($l -match '^#define\s+(NA_SE_\w+)\s+(0x[0-9A-Fa-f]+)') { $sfx[[Convert]::ToUInt32($Matches[2], 16)] = $Matches[1] }
}
$levels = @{ 0='Corneria'; 1='Meteo'; 2='Sector X'; 3='Area 6'; 5='Sector Y'; 6='Venom 1'; 7='Solar'; 8='Zoness';
             9='Venom (Andross)'; 10='Treino'; 11='Macbeth'; 12='Titania'; 13='Aquas'; 14='Fortuna'; 16='Katina';
             17='Bolse'; 18='Sector Z'; 19='Venom 2'; 20='Versus'; 77='Warp' }
$forms = @{ 0='Arwing'; 1='Landmaster'; 2='Blue Marine'; 3='a pe' }
# Sons que o mod ja transforma em vibracao (para separar o que e novo)
$jaVibra = @('NA_SE_ROLLING_REFLECT', 'NA_SE_LOCK_ON', 'NA_SE_LOCK_ON_LASER', 'NA_SE_GOLD_RING', 'NA_SE_SHIELD_UPGRADE',
              'NA_SE_SHIELD_RING', 'NA_SE_SHIELD_RING_M', 'NA_SE_BOMB_GET', 'NA_SE_ONE_UP', 'NA_SE_WING_OPEN',
              'NA_SE_EN_STAR_EXPLOSION', 'NA_SE_EN_EXPLOSION_L', 'NA_SE_PASS', 'NA_SE_WARP_HOLE', 'NA_SE_OB_ROCK_CRASH',
              'NA_SE_WARP_RING_1', 'NA_SE_WARP_RING_2', 'NA_SE_WARP_RING_3', 'NA_SE_WARP_RING_4', 'NA_SE_WARP_RING_5',
              'NA_SE_WARP_RING_6', 'NA_SE_WARP_RING_7')

function Get-Name([uint32]$id) { if ($sfx.ContainsKey($id)) { $sfx[$id] } else { ('0x{0:X8}' -f $id) } }
function Get-Ctx([int]$a) {
    $lv = $a -band 0xFF; $fm = ($a -shr 8) -band 0xFF
    $lvName = if ($levels.ContainsKey($lv)) { $levels[$lv] } else { "fase $lv" }
    $fmName = if ($forms.ContainsKey($fm)) { $forms[$fm] } else { "forma $fm" }
    "$lvName / $fmName"
}
function Describe($e) {
    switch ($e.kind) {
        1 { $d = [int]$e.b -shr 8; $w = if ($d -eq 0) { "sem posicao" } else { "dist $d" }; "som  $(Get-Name $e.id)  ($w)" }
        2 { "DANO $($e.id) (direcao $($e.b))" }
        3 { "ASA  dano $($e.id) (lado $($e.b))" }
        4 { "BOMBA (restam $($e.b))" }
        5 { "MARCADOR" }
        6 { "tela/fase mudou (estado $($e.id), play $($e.b))" }
        default { "tipo $($e.kind)" }
    }
}

$rows = Import-Csv $Csv | Where-Object { $_.ms -notlike '#*' } | ForEach-Object {
    [pscustomobject]@{ ms = [uint32]$_.ms; kind = [int]$_.kind; id = [Convert]::ToUInt32($_.id.Substring(2), 16);
                       a = [int]$_.a; b = [int]$_.b }
}
$out = New-Object System.Collections.Generic.List[string]
$t0 = $rows[0].ms
$out.Add("Relatorio de eventos - $($rows.Count) eventos, $([math]::Round(($rows[-1].ms - $t0) / 60000, 1)) min de jogo")
$out.Add("Arquivo: $Csv")
$out.Add("")

# Resumo por fase/forma
foreach ($g in ($rows | Where-Object kind -eq 1 | Group-Object { Get-Ctx $_.a })) {
    $out.Add("=== $($g.Name) ===")
    $out.Add(("{0,6} {1,6}  {2}" -f "vezes", "perto", "som"))
    $g.Group | Group-Object id | Sort-Object Count -Descending | Select-Object -First $Top | ForEach-Object {
        $name = Get-Name ([uint32]$_.Name)
        # dist 0 = som sem posicao no mundo (interface, voz, som "global"): nao conta como perto
        $near = @($_.Group | Where-Object { $d = $_.b -shr 8; ($d -gt 0) -and ($d -lt $Perto) }).Count
        $tag = if ($jaVibra -contains $name) { "  [ja vibra]" } else { "" }
        $out.Add(("{0,6} {1,6}  {2}{3}" -f $_.Count, $near, $name, $tag))
    }
    $out.Add("")
}

$other = $rows | Where-Object { $_.kind -in 2, 3, 4 } | Group-Object kind
foreach ($o in $other) { $out.Add("Eventos tipo $($o.Name) ($(Describe $o.Group[0] | % { $_.Split(' ')[0] })): $($o.Count)") }
$out.Add("")

# Marcadores
$markers = @($rows | Where-Object kind -eq 5)
$out.Add("=== Marcadores (Start apertado): $($markers.Count) ===")
foreach ($m in $markers) {
    $tm = [TimeSpan]::FromMilliseconds($m.ms - $t0).ToString("mm\:ss")
    $out.Add("")
    $out.Add("[$tm] $(Get-Ctx $m.a), escudo $($m.b)%")
    $rows | Where-Object { $_.ms -ge ($m.ms - 2500) -and $_.ms -lt $m.ms -and $_.kind -ne 5 } | ForEach-Object {
        $out.Add(("   -{0,5} ms  {1}" -f ($m.ms - $_.ms), (Describe $_)))
    }
}

$report = [IO.Path]::ChangeExtension($Csv, ".relatorio.txt")
[IO.File]::WriteAllLines($report, $out, (New-Object System.Text.UTF8Encoding $false))
Write-Host "OK: $report"
