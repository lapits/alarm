$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$diagramPath = Join-Path $PSScriptRoot 'first-connection.png'
$bitmap = [System.Drawing.Bitmap]::new(1600, 1120)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
$graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$graphics.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
$graphics.Clear([System.Drawing.ColorTranslator]::FromHtml('#F5F7FA'))

function Brush([string]$color) { [System.Drawing.SolidBrush]::new([System.Drawing.ColorTranslator]::FromHtml($color)) }
function Pen([string]$color, [single]$width = 3) { [System.Drawing.Pen]::new([System.Drawing.ColorTranslator]::FromHtml($color), $width) }
function Box([single]$x, [single]$y, [single]$w, [single]$h, [string]$fill, [string]$border = '#D6DEE8') {
    $b = Brush $fill
    $p = Pen $border 3
    $graphics.FillRectangle($b, $x, $y, $w, $h)
    $graphics.DrawRectangle($p, $x, $y, $w, $h)
    $b.Dispose(); $p.Dispose()
}
function Label([string]$text, [single]$x, [single]$y, [single]$size = 26, [string]$color = '#172638', [bool]$bold = $false) {
    $style = if ($bold) { [System.Drawing.FontStyle]::Bold } else { [System.Drawing.FontStyle]::Regular }
    $font = [System.Drawing.Font]::new('Segoe UI', $size, $style, [System.Drawing.GraphicsUnit]::Pixel)
    $b = Brush $color
    $graphics.DrawString($text, $font, $b, $x, $y)
    $font.Dispose(); $b.Dispose()
}
function Line([single]$x1, [single]$y1, [single]$x2, [single]$y2, [string]$color, [single]$width = 6) {
    $p = Pen $color $width
    $graphics.DrawLine($p, $x1, $y1, $x2, $y2)
    $p.Dispose()
}
function Arrow([single]$x1, [single]$y1, [single]$x2, [single]$y2, [string]$color) {
    $p = Pen $color 6
    $cap = [System.Drawing.Drawing2D.AdjustableArrowCap]::new(5, 7)
    $p.CustomEndCap = $cap
    $graphics.DrawLine($p, $x1, $y1, $x2, $y2)
    $p.Dispose(); $cap.Dispose()
}
function Circle([single]$x, [single]$y, [single]$diameter, [string]$fill) {
    $b = Brush $fill
    $graphics.FillEllipse($b, $x, $y, $diameter, $diameter)
    $b.Dispose()
}

Label 'Первое подключение платы' 64 40 48 '#172638' $true
Label 'Два соединения: антенна и USB-кабель' 67 108 28 '#536276'

Box 64 180 1472 738 '#FFFFFF'

# This is a connection diagram, not a drawing of the PCB's physical layout.
Box 1030 225 450 625 '#EAF0F5' '#BCC9D6'
Label 'ТВОЯ ПЛАТА LILYGO' 1060 247 31 '#172638' $true
Label 'Разъёмы показаны условно' 1060 295 23 '#536276'

# Step 1: the LTE antenna, connected while the board is unpowered.
Circle 100 220 56 '#CB6B16'
Label '1' 118 224 34 '#FFFFFF' $true
Label 'Сначала — LTE-антенна' 175 226 33 '#9C4D0A' $true
Label 'Плата ещё не подключена к питанию' 175 278 26 '#536276'
Box 145 345 390 86 '#F7F6EF' '#BDBCB4'
Label 'LTE / 4G ANTENNA' 194 370 29 '#536276' $true
Line 535 388 698 388 '#A7AEB6' 6
Circle 691 375 26 '#C89D48'
Circle 699 383 10 '#FFFFFF'
Arrow 742 388 1045 388 '#CB6B16'
Box 1070 350 365 85 '#FFF4E9' '#CB6B16'
Circle 1092 372 39 '#C89D48'
Circle 1104 384 15 '#FFFFFF'
Label 'LTE' 1160 367 37 '#9C4D0A' $true
Label 'Маленький круглый штекер' 480 445 25 '#536276'
Label 'Соединяется ровно сверху,' 480 484 25 '#536276'
Label 'без перекоса и сильного нажима.' 480 521 25 '#536276'

# Step 2: standard USB-A to USB-C data cable, PC to ESP USB.
Circle 100 586 56 '#156DC3'
Label '2' 118 590 34 '#FFFFFF' $true
Label 'Затем — кабель к компьютеру' 175 592 33 '#125897' $true
Box 145 665 245 132 '#E9F3FE' '#8CA3B8'
Label 'КОМПЬЮТЕР' 174 702 27 '#172638' $true
Line 130 813 405 813 '#8CA3B8' 12
Box 425 708 67 43 '#C7CED6' '#8CA3B8'
Box 445 716 40 26 '#536276' '#536276'
Line 494 730 791 730 '#156DC3' 9
Box 790 713 67 34 '#C7CED6' '#8CA3B8'
Label 'USB-A' 420 768 25 '#125897' $true
Label 'USB-C' 779 768 25 '#125897' $true
Label 'Твой кабель UGREEN' 498 674 25 '#125897'
Arrow 879 730 1045 730 '#156DC3'
Box 1070 683 365 85 '#E9F3FE' '#156DC3'
Label 'ESP-USB' 1100 700 37 '#125897' $true
Label 'MODEM-USB сейчас не используем' 1057 804 23 '#69788A'

Label 'Смотри на надписи LTE и ESP-USB на самой плате.' 80 944 31 '#172638' $true
Label 'Эта схема показывает соединения, а не расположение деталей.' 80 994 27 '#536276'
Label 'SIM-карта и аккумулятор для первого USB-подключения не нужны.' 80 1044 27 '#536276'

$bitmap.Save($diagramPath, [System.Drawing.Imaging.ImageFormat]::Png)
$graphics.Dispose()
$bitmap.Dispose()
Write-Output $diagramPath
