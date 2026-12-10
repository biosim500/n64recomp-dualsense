# Gera thunderstore\icon.png (256x256): gatilhos, lightbar e ondas de vibracao.
# Arte original, sem logos de terceiros.
Add-Type -AssemblyName System.Drawing
$out = Join-Path $PSScriptRoot "icon.png"
$S = 256
$bmp = New-Object System.Drawing.Bitmap $S, $S
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias

function RoundRect([float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $p.AddArc($x, $y, $r * 2, $r * 2, 180, 90)
    $p.AddArc($x + $w - $r * 2, $y, $r * 2, $r * 2, 270, 90)
    $p.AddArc($x + $w - $r * 2, $y + $h - $r * 2, $r * 2, $r * 2, 0, 90)
    $p.AddArc($x, $y + $h - $r * 2, $r * 2, $r * 2, 90, 90)
    $p.CloseFigure()
    return $p
}

# Fundo: azul-noite com degrade
$bg = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Point 0, 0), (New-Object System.Drawing.Point 0, $S), ([System.Drawing.Color]::FromArgb(255, 18, 24, 58)), ([System.Drawing.Color]::FromArgb(255, 6, 8, 22))
$g.FillPath($bg, (RoundRect 0 0 $S $S 36))

# Gatilhos L2 / R2 (formas arredondadas no topo)
$trig = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Point 0, 30), (New-Object System.Drawing.Point 0, 110), ([System.Drawing.Color]::FromArgb(255, 245, 247, 255)), ([System.Drawing.Color]::FromArgb(255, 160, 170, 200))
$g.FillPath($trig, (RoundRect 26 34 70 74 26))
$g.FillPath($trig, (RoundRect 160 34 70 74 26))
$lbl = New-Object System.Drawing.Font "Segoe UI", 22, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
$dark = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 30, 36, 70))
$fmt = New-Object System.Drawing.StringFormat
$fmt.Alignment = [System.Drawing.StringAlignment]::Center
$fmt.LineAlignment = [System.Drawing.StringAlignment]::Center
$g.DrawString("L2", $lbl, $dark, (New-Object System.Drawing.RectangleF 26, 40, 70, 64), $fmt)
$g.DrawString("R2", $lbl, $dark, (New-Object System.Drawing.RectangleF 160, 40, 70, 64), $fmt)

# Lightbar: brilho + barra verde -> amarelo -> vermelho (escudo)
for ($i = 6; $i -ge 1; $i--) {
    $a = [int](18 * (7 - $i))
    $glow = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb($a, 60, 255, 140))
    $g.FillPath($glow, (RoundRect (40 - $i * 3) (138 - $i * 3) (176 + $i * 6) (18 + $i * 6) (9 + $i * 3)))
}
$barRect = New-Object System.Drawing.Rectangle 40, 138, 176, 18
$bar = New-Object System.Drawing.Drawing2D.LinearGradientBrush $barRect, ([System.Drawing.Color]::Lime), ([System.Drawing.Color]::Red), 0.0
$blend = New-Object System.Drawing.Drawing2D.ColorBlend 3
$blend.Colors = @([System.Drawing.Color]::FromArgb(255, 40, 255, 90), [System.Drawing.Color]::FromArgb(255, 255, 200, 0), [System.Drawing.Color]::FromArgb(255, 255, 50, 40))
$blend.Positions = @([single]0, [single]0.55, [single]1)
$bar.InterpolationColors = $blend
$g.FillPath($bar, (RoundRect 40 138 176 18 9))

# Ondas de vibracao (esquerda e direita)
$wave = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255, 120, 200, 255)), 7
$wave.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
$wave.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
foreach ($k in 0..2) {
    $r = 20 + $k * 15
    $alpha = 255 - $k * 70
    $wave.Color = [System.Drawing.Color]::FromArgb($alpha, 120, 200, 255)
    $g.DrawArc($wave, (100 - $r), (200 - $r), ($r * 2), ($r * 2), 135, 90)
    $g.DrawArc($wave, (156 - $r), (200 - $r), ($r * 2), ($r * 2), -45, 90)
}
$dot = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 245, 247, 255))
$g.FillEllipse($dot, 113, 185, 30, 30)

$g.Dispose()
$bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Host "OK: $out"
