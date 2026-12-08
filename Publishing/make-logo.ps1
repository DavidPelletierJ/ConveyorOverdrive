param([int]$Size, [string]$Out)
Add-Type -AssemblyName System.Drawing
$bmp = New-Object System.Drawing.Bitmap $Size, $Size
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = 'AntiAlias'
$g.ScaleTransform([float]($Size / 512.0), [float]($Size / 512.0))
function New-Col($a, $r, $gr, $b) { [System.Drawing.Color]::FromArgb($a, $r, $gr, $b) }
function New-Brush($a, $r, $gr, $b) { New-Object System.Drawing.SolidBrush (New-Col $a $r $gr $b) }
function New-Poly([float[]]$xy) {
    $pts = New-Object System.Collections.Generic.List[System.Drawing.PointF]
    for ($i = 0; $i -lt $xy.Length; $i += 2) { $pts.Add((New-Object System.Drawing.PointF $xy[$i], $xy[$i + 1])) }
    , $pts.ToArray()
}

# Background
$rect = New-Object System.Drawing.Rectangle 0, 0, 512, 512
$bg = New-Object System.Drawing.Drawing2D.LinearGradientBrush $rect, (New-Col 255 12 18 34), (New-Col 255 24 40 66), 60
$g.FillRectangle($bg, $rect)

# Everything else leans uphill, like a belt going up
$g.TranslateTransform(256, 256)
$g.RotateTransform(-24)
$g.TranslateTransform(-256, -256)

# Speed lines
foreach ($l in @(@(-60, 92, 190), @(40, 124, 120), @(-40, 404, 230), @(120, 438, 150))) {
    $g.FillRectangle((New-Brush 90 250 149 73), $l[0], $l[1], $l[2], 8)
}

# Belt: side rails and the dark strip between them
$g.FillRectangle((New-Brush 255 92 104 122), -120, 160, 760, 200)
$g.FillRectangle((New-Brush 255 250 149 73), -120, 160, 760, 14)
$g.FillRectangle((New-Brush 255 250 149 73), -120, 346, 760, 14)
$g.FillRectangle((New-Brush 255 30 34 44), -120, 188, 760, 144)

# Chevrons, brighter towards the front
$shades = @(60, 110, 170, 255)
for ($i = 0; $i -lt 4; $i++) {
    $x = 40 + $i * 106
    $poly = New-Poly @($x, 200, ($x + 48), 200, ($x + 106), 260, ($x + 48), 320, $x, 320, ($x + 58), 260)
    $g.FillPolygon((New-Brush $shades[$i] 255 176 92), $poly)
}

$g.Dispose()
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
