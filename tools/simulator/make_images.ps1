# Builds the library natively, runs the tests and the simulator, then turns the
# frames into the README images with ImageMagick. Run from anywhere:
#   powershell -ExecutionPolicy Bypass -File tools/simulator/make_images.ps1
param([string]$OutputDirectory = '')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
if (!$OutputDirectory) { $OutputDirectory = Join-Path $root 'docs/images' }
$build = Join-Path $root 'build'
$frames = Join-Path $build 'frames'

cmake -S $root -B $build
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
cmake --build $build --config Release
if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
ctest --test-dir $build -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests failed.' }

if (Test-Path $frames) { Remove-Item -Recurse -Force $frames }
$sim = Join-Path $build 'tools/simulator/Release/faceexpressions_sim.exe'
if (!(Test-Path $sim)) { $sim = Join-Path $build 'tools/simulator/faceexpressions_sim' }
& $sim $frames
if ($LASTEXITCODE -ne 0) { throw 'Simulator failed.' }
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null

# GIFs at 30 fps: delays of 3, 3, 4 hundredths repeat 100 ms every 3 frames.
foreach ($clip in @('demo', 'morph')) {
    Push-Location (Join-Path $frames $clip)
    try {
        $files = @(Get-ChildItem -Filter '*.ppm' | Sort-Object Name)
        $magickArgs = @()
        for ($i = 0; $i -lt $files.Count; $i++) {
            $delay = if ($i % 3 -eq 2) { '4' } else { '3' }
            $magickArgs += @('-delay', $delay, $files[$i].Name)
        }
        $magickArgs += @('-colors', '96', '-loop', '0', '-layers', 'Optimize', (Join-Path $OutputDirectory "$clip.gif"))
        & magick @magickArgs
        if ($LASTEXITCODE -ne 0) { throw "GIF encoding failed: $clip" }
    } finally { Pop-Location }
}

# Gallery of all expressions.
$names = @('Neutral','Happy','Joy','Love','Shy','Wink','Surprised','Sad','Cry','Angry','Suspicious','Sleepy',
           'Kiss','Playful','Starstruck','Scared','Dizzy','Dead','Smug','Content','Cat','Confused','Flustered','Bored')
$montage = @()
foreach ($name in $names) { $montage += @('-label', $name, (Join-Path $frames "gallery/$name.ppm")) }
& magick montage @montage -font Arial -pointsize 15 -fill '#2b2834' -background '#ffffff' -geometry '240x135+8+8' -tile '4x' (Join-Path $OutputDirectory 'expressions.png')
if ($LASTEXITCODE -ne 0) { throw 'Gallery failed.' }

# Themes side by side.
$themes = @()
foreach ($t in @('paper','night','neon','candy')) { $themes += @('-label', $t, (Join-Path $frames "themes/$t.ppm")) }
& magick montage @themes -font Arial -pointsize 15 -fill '#2b2834' -background '#ffffff' -geometry '240x135+8+8' -tile '4x' (Join-Path $OutputDirectory 'themes.png')
if ($LASTEXITCODE -ne 0) { throw 'Themes failed.' }
Write-Host "Images written to $OutputDirectory"
