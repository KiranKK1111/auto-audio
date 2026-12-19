param([string]$Build = (Join-Path (Split-Path -Parent $PSScriptRoot) 'build'))
# Builds AutoAudio_<version>.exe: packs the three VST3 bundles of the given build folder into one
# zip, draws the program's icon and compiles Installer.cs with the C# compiler that is part of
# Windows (.NET Framework 4.x). The result is written next to START_HERE.txt.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$version = [regex]::Match((Get-Content (Join-Path $root 'CMakeLists.txt') -Raw), 'project\(AutoAudio VERSION ([0-9.]+)').Groups[1].Value
if (-not $version) { throw 'The version could not be read from CMakeLists.txt.' }
$obj = Join-Path $PSScriptRoot 'obj'
New-Item -ItemType Directory -Force -Path $obj | Out-Null
# ---- the payload: three bundles in one zip, with forward slashes in the entry names
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$zipPath = Join-Path $obj 'payload.zip'
Remove-Item $zipPath -ErrorAction SilentlyContinue
$bundles = [ordered]@{ 'Auto Mixer' = 'AutoMixer'; 'Auto Master' = 'AutoMaster'; 'Auto Compose' = 'AutoCompose' }
$zip = [System.IO.Compression.ZipFile]::Open($zipPath, 'Create')
try {
  foreach ($name in $bundles.Keys) {
    $bundle = Join-Path $Build "$($bundles[$name])_artefacts\Release\VST3\$name.vst3"
    if (-not (Test-Path (Join-Path $bundle "Contents\x86_64-win\$name.vst3"))) { throw "$name has not been built: $bundle" }
    Get-ChildItem $bundle -Recurse -File | ForEach-Object {
      $entry = "$name.vst3/" + $_.FullName.Substring($bundle.Length + 1).Replace('\', '/')
      [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $_.FullName, $entry, 'Optimal') | Out-Null
    }
  }
} finally { $zip.Dispose() }
# ---- the icon: the suite's mark (five levels, light on a graphite tile; UI/src/system/tokens.css),
#      256 px, stored as PNG inside the .ico
Add-Type -AssemblyName System.Drawing
$bmp = New-Object System.Drawing.Bitmap 256, 256
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = 'AntiAlias'
$g.Clear([System.Drawing.Color]::Transparent)
function Add-Round($graphics, $brush, [single]$x, [single]$y, [single]$w, [single]$h, [single]$r) {
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath
  $d = 2 * $r
  $path.AddArc($x, $y, $d, $d, 180, 90); $path.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
  $path.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90); $path.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
  $path.CloseFigure(); $graphics.FillPath($brush, $path); $path.Dispose()
}
$tile = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 27, 30, 34))
$bar = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 237, 238, 240))
Add-Round $g $tile 8 8 240 240 56
$heights = 64, 128, 176, 112, 48
for ($i = 0; $i -lt 5; $i++) { Add-Round $g $bar (58 + $i * 30) (128 - $heights[$i] / 2) 18 $heights[$i] 9 }
$g.Dispose()
$png = New-Object System.IO.MemoryStream
$bmp.Save($png, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
$ico = Join-Path $obj 'app.ico'
$out = [System.IO.File]::Create($ico)
$w = New-Object System.IO.BinaryWriter $out
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]1)          # header: icon, one image
$w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0) # 256 x 256, no palette
$w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$png.Length); $w.Write([uint32]22)
$w.Write($png.ToArray()); $w.Dispose(); $out.Dispose()
# ---- compile
Set-Content -Path (Join-Path $obj 'version.cs') -Encoding utf8 -Value "[assembly: System.Reflection.AssemblyVersion(`"$version.0`")]`r`n[assembly: System.Reflection.AssemblyFileVersion(`"$version.0`")]`r`n[assembly: System.Reflection.AssemblyInformationalVersion(`"$version`")]"
$fw = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319'
$exe = Join-Path (Split-Path -Parent $root) "AutoAudio_$version.exe"
$refs = 'WPF\PresentationFramework.dll', 'WPF\PresentationCore.dll', 'WPF\WindowsBase.dll', 'System.Xaml.dll', 'System.IO.Compression.dll', 'System.Windows.Forms.dll', 'System.Drawing.dll', 'System.Core.dll', 'System.dll' | ForEach-Object { "/reference:$(Join-Path $fw $_)" }
& (Join-Path $fw 'csc.exe') /nologo /target:winexe /platform:x64 /optimize+ /warn:3 "/out:$exe" "/win32manifest:$(Join-Path $PSScriptRoot 'app.manifest')" "/win32icon:$ico" "/resource:$zipPath,payload.zip" @refs (Join-Path $PSScriptRoot 'Installer.cs') (Join-Path $obj 'version.cs')
if ($LASTEXITCODE -ne 0) { throw 'The installer did not compile.' }
$item = Get-Item $exe
"{0}  {1:N1} MB" -f $item.FullName, ($item.Length / 1MB)
