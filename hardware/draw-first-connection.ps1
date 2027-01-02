# Build both English guides from vector shapes. No photographs or external assets are required.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$ink = '#132E42'
$muted = '#465F71'
$orange = '#A44208'
$blue = '#085CAE'
$white = '#FFFFFF'
$gold = '#E7B859'
$gray = '#BAC9D2'
$board = '#1E3443'

function New-DiagramBrush([string]$Color) {
    [System.Drawing.SolidBrush]::new([System.Drawing.ColorTranslator]::FromHtml($Color))
}

function New-DiagramPen([string]$Color, [single]$Width) {
    [System.Drawing.Pen]::new([System.Drawing.ColorTranslator]::FromHtml($Color), $Width)
}

function Draw-DiagramBox($X, $Y, $W, $H, $Fill, $Border = $null, $Thickness = 2) {
    $brush = New-DiagramBrush $Fill
    $graphics.FillRectangle($brush, $X, $Y, $W, $H)
    $brush.Dispose()
    if ($Border) {
        $pen = New-DiagramPen $Border $Thickness
        $graphics.DrawRectangle($pen, $X, $Y, $W, $H)
        $pen.Dispose()
    }
}

function Draw-DiagramText($Text, $X, $Y, $Size = 26, $Color = $ink, $Bold = $false) {
    $style = if ($Bold) { [System.Drawing.FontStyle]::Bold } else { [System.Drawing.FontStyle]::Regular }
    $font = [System.Drawing.Font]::new('Segoe UI', $Size, $style, [System.Drawing.GraphicsUnit]::Pixel)
    $brush = New-DiagramBrush $Color
    $graphics.DrawString($Text, $font, $brush, [single]$X, [single]$Y)
    $font.Dispose()
    $brush.Dispose()
}

function Draw-DiagramLine($X1, $Y1, $X2, $Y2, $Color, $Width = 4) {
    $pen = New-DiagramPen $Color $Width
    $graphics.DrawLine($pen, $X1, $Y1, $X2, $Y2)
    $pen.Dispose()
}

function Draw-DiagramDot($X, $Y, $Radius, $Fill) {
    $brush = New-DiagramBrush $Fill
    $graphics.FillEllipse($brush, ($X - $Radius), ($Y - $Radius), (2 * $Radius), (2 * $Radius))
    $brush.Dispose()
}

function Draw-DiagramCoax($X, $Y) {
    Draw-DiagramDot $X $Y 16 $gold
    Draw-DiagramDot $X $Y 11 '#775222'
    Draw-DiagramDot $X $Y 8 '#FFF5DA'
    Draw-DiagramDot $X $Y 4 '#765221'
}

function Draw-DiagramStep($Number, $X, $Y, $Color) {
    Draw-DiagramDot $X $Y 30 $Color
    Draw-DiagramText $Number ($X - 12) ($Y - 25) 35 $white $true
}

function Draw-GuideHeader($Width, $Title, $Subtitle) {
    Draw-DiagramBox 0 0 $Width 204 $ink
    Draw-DiagramText 'ALARM    /    LILYGO T-A7670E-S3-Standard' 60 29 24 '#B6DBEE' $true
    Draw-DiagramText $Title 56 64 55 $white $true
    Draw-DiagramText $Subtitle 60 143 27 '#DFEAF1'
}

function Draw-ConnectionSteps {
    Draw-GuideHeader 1600 'First bench connection' 'Leave the SIM slot and battery holder empty for this USB check.'
    Draw-DiagramBox 56 252 1488 360 $white '#D9E4EB'
    Draw-DiagramStep 1 120 315 $orange
    Draw-DiagramText 'Attach the LTE antenna' 173 285 39 $orange $true
    Draw-DiagramText 'Keep the board unpowered.' 176 353 29
    Draw-DiagramText 'Center the round plug over the LTE socket.' 176 402 29
    Draw-DiagramText 'Press straight down. If it resists, stop' 176 451 29
    Draw-DiagramText 'and check the alignment.' 176 493 29

    # Side view showing the coaxial plug above its socket.
    Draw-DiagramBox 880 320 319 94 '#FFF8EC' '#DBB991'
    Draw-DiagramText 'LTE / 4G antenna' 919 347 29 $orange $true
    Draw-DiagramLine 1200 366 1347 366 '#798D9D' 11
    Draw-DiagramBox 1318 346 58 33 $gold '#98692F'
    Draw-DiagramBox 1326 379 42 13 '#C18A3B'
    Draw-DiagramLine 1347 410 1347 459 $orange 6
    Draw-DiagramLine 1331 442 1347 459 $orange 6
    Draw-DiagramLine 1363 442 1347 459 $orange 6
    Draw-DiagramBox 1322 477 50 20 $gold '#98692F'
    Draw-DiagramBox 924 498 552 64 $board
    Draw-DiagramText 'LTE' 1319 508 30 '#FFE6BB' $true
    Draw-DiagramText 'Board edge' 950 512 25 $white

    Draw-DiagramBox 56 642 1488 360 $white '#D9E4EB'
    Draw-DiagramStep 2 120 705 $blue
    Draw-DiagramText 'Connect the computer' 173 675 39 $blue $true
    Draw-DiagramText 'Use a USB data cable.' 176 743 29
    Draw-DiagramText 'Plug the USB-C end into ESP-USB.' 176 792 29
    Draw-DiagramText 'Connect the other end to the computer.' 176 841 29
    Draw-DiagramText 'Leave MODEM-USB empty.' 176 890 29

    # A USB-A to USB-C data cable is shown as an example.
    Draw-DiagramBox 882 740 181 134 '#D8E8F5' $board 6
    Draw-DiagramText 'PC' 946 776 38 $ink $true
    Draw-DiagramLine 863 894 1081 894 $board 13
    Draw-DiagramLine 1064 807 1343 807 $blue 11
    Draw-DiagramBox 1064 785 41 44 '#749DC1' $ink
    Draw-DiagramBox 1306 791 38 32 '#749DC1' $ink
    Draw-DiagramBox 1345 708 133 199 $board
    Draw-DiagramBox 1340 776 68 62 $gray $white
    Draw-DiagramText 'USB-A' 1080 730 24 $blue $true
    Draw-DiagramText 'USB-C' 1256 730 24 $blue $true
    Draw-DiagramText 'ESP-USB' 1356 856 25 $white $true
    Draw-DiagramText 'For exact socket locations, see the board connector map.' 59 1036 28 $muted
}

function Draw-BoardMap {
    Draw-GuideHeader 1320 'Board connector map' 'Component side up. Place the ESP32 at the top and the two USB-C ports on the right.'
    Draw-DiagramBox 56 255 476 1154 $white '#D9E4EB'
    Draw-DiagramBox 128 277 320 1110 $board
    foreach ($x in 154, 422) {
        foreach ($y in 304, 1361) {
            Draw-DiagramDot $x $y 19 $gold
            Draw-DiagramDot $x $y 11 $white
        }
        foreach ($n in 0..14) {
            $y = 339 + 23 * $n
            Draw-DiagramDot $x $y 7 $gold
            Draw-DiagramDot $x $y 4 $board
        }
    }
    # Front-side landmarks are simplified for orientation.
    Draw-DiagramBox 198 299 180 38 '#11212A' '#51697A'
    Draw-DiagramBox 198 339 180 174 '#D7E0E6' '#879AAA'
    Draw-DiagramText 'ESP32' 231 382 33 $ink $true
    Draw-DiagramText 'S3' 267 431 28 $muted $true
    Draw-DiagramBox 201 561 174 25 '#E0D7BC'
    Draw-DiagramBox 201 571 174 7 '#867B65'
    Draw-DiagramBox 226 618 124 61 $gray '#91A4B1'
    Draw-DiagramText 'TF card' 243 630 24 $ink $true
    Draw-DiagramBox 128 740 49 77 '#B2C0C9'
    Draw-DiagramBox 123 763 26 31 '#0D171E'
    Draw-DiagramBox 135 837 50 44 '#E0D7BC'
    foreach ($x in 233, 286) {
        Draw-DiagramBox $x 745 44 68 '#D5A14A'
        Draw-DiagramBox $x 737 44 10 $gray
    }
    Draw-DiagramBox 142 917 113 76 $gray '#91A4B1'
    Draw-DiagramText 'SIM' 170 933 26 $ink $true

    # Both USB-C connectors open to the right. The upper one belongs to the ESP32.
    foreach ($y in 792, 901) {
        Draw-DiagramBox 380 ($y - 38) 86 76 $gray '#879AAA'
        Draw-DiagramBox 436 ($y - 32) 24 64 '#344955'
        Draw-DiagramBox 446 ($y - 24) 5 48 '#C9D5DC'
    }
    $pen = New-DiagramPen $blue 5
    $graphics.DrawRectangle($pen, 371, 745, 104, 94)
    $pen.Dispose()
    Draw-DiagramCoax 420 990
    Draw-DiagramBox 175 1058 226 245 '#D7E0E6' '#879AAA'
    Draw-DiagramText 'A7670E' 222 1133 33 $ink $true
    Draw-DiagramText 'Modem' 240 1185 26 $muted
    Draw-DiagramCoax 289 1356
    $pen = New-DiagramPen '#FFAC5B' 5
    $graphics.DrawEllipse($pen, 263, 1330, 52, 52)
    $pen.Dispose()

    Draw-DiagramText 'Connection order' 591 277 38 $ink $true
    Draw-DiagramStep 1 624 390 $orange
    Draw-DiagramText 'LTE antenna' 676 359 34 $orange $true
    Draw-DiagramText 'Connect it before applying power.' 677 416 28
    Draw-DiagramText 'Align the plug directly over the socket.' 677 456 28
    Draw-DiagramStep 2 624 563 $blue
    Draw-DiagramText 'USB data cable' 676 531 34 $blue $true
    Draw-DiagramText 'Use ESP-USB for the PC connection.' 677 588 28
    Draw-DiagramText 'Leave the lower USB port empty.' 677 628 28

    # Each guide line starts at the edge of the matching connector or highlight ring.
    Draw-DiagramLine 477 792 600 792 $blue 5
    Draw-DiagramDot 602 792 7 $blue
    Draw-DiagramText 'ESP-USB' 628 760 37 $blue $true
    Draw-DiagramText 'Upper USB-C port' 630 814 26
    Draw-DiagramLine 466 901 600 901 $muted 3
    Draw-DiagramText 'MODEM-USB' 630 879 28 $muted $true
    Draw-DiagramText 'Leave empty' 888 881 26 $muted
    Draw-DiagramLine 440 990 600 990 $muted 3
    Draw-DiagramText 'GNSS' 630 968 28 $muted $true
    Draw-DiagramText 'Leave empty' 888 970 26 $muted

    Draw-DiagramLine 313 1342 354 1319 $orange 5
    Draw-DiagramLine 353 1319 600 1319 $orange 5
    Draw-DiagramDot 602 1319 7 $orange
    Draw-DiagramText 'LTE' 629 1287 37 $orange $true
    Draw-DiagramText 'Small round socket below the modem,' 630 1341 28
    Draw-DiagramText 'between the two lower mounting holes.' 630 1380 28
    Draw-DiagramText 'Simplified layout. Check the printed labels on your board before connecting.' 56 1445 26 $muted
}

function Save-Diagram($Name, $Width, $Height, [scriptblock]$Draw) {
    $path = Join-Path $PSScriptRoot $Name
    $bitmap = [System.Drawing.Bitmap]::new($Width, $Height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
        $graphics.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
        $graphics.Clear([System.Drawing.ColorTranslator]::FromHtml('#F3F7FA'))
        & $Draw
        $bitmap.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    } finally {
        $graphics.Dispose()
        $bitmap.Dispose()
    }
    Write-Output $path
}

Save-Diagram 'first-connection.png' 1600 1120 { Draw-ConnectionSteps }
Save-Diagram 'first-connection-annotated.png' 1320 1520 { Draw-BoardMap }
