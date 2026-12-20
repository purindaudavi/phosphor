# Rebuild the optional multi-size Windows icon from the instrument's orbit mark.
Add-Type -AssemblyName System.Drawing
$stream = [System.IO.MemoryStream]::new()
$writer = [System.IO.BinaryWriter]::new($stream)
$sizes = @(16, 24, 32, 48, 64, 128, 256)
$writer.Write([uint16]0)
$writer.Write([uint16]1)
$writer.Write([uint16]$sizes.Length)
$offset = [int](6 + $sizes.Length * 16)
$images = [System.Collections.Generic.List[byte[]]]::new()
foreach ($size in $sizes) {
    $bmp = [System.Drawing.Bitmap]::new($size, $size)
    $draw = [System.Drawing.Graphics]::FromImage($bmp)
    $draw.SmoothingMode = 'AntiAlias'
    $draw.ScaleTransform($size / 256.0, $size / 256.0)
    $background = [System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(255, 12, 27, 29))
    $draw.FillEllipse($background, 0, 0, 256, 256)
    $draw.TranslateTransform(128, 128)
    $draw.RotateTransform(-48)
    $pen = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(255, 84, 249, 207), [single]$(if ($size -le 24) {14} else {10}))
    foreach ($orbit in 1..3) {
        $draw.DrawEllipse($pen, -103, -34, 206, 68)
        $draw.RotateTransform(48)
    }
    $mem = [System.IO.MemoryStream]::new()
    $bmp.Save($mem,[System.Drawing.Imaging.ImageFormat]::Png)
    $images.Add($mem.ToArray())
    $writer.Write([byte]($size % 256))
    $writer.Write([byte]($size % 256))
    $writer.Write([uint16]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]32)
    $writer.Write([int]$mem.Length)
    $writer.Write([int]$offset)
    $offset += $mem.Length
    $mem.Dispose()
    $pen.Dispose()
    $background.Dispose()
    $draw.Dispose()
    $bmp.Dispose()
}
foreach ($img in $images) { $writer.Write($img) }
$writer.Flush()
[System.IO.File]::WriteAllBytes((Join-Path $PSScriptRoot '..\Phosphor.ico'),$stream.ToArray())
$writer.Dispose()
$stream.Dispose()
