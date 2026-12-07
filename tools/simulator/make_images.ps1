param([string]$OutputDirectory = '')
$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
if (!$OutputDirectory) { $OutputDirectory = Join-Path $projectRoot 'docs/images' }
$OutputDirectory = [IO.Path]::GetFullPath($OutputDirectory)
$buildDirectory = Join-Path $projectRoot 'build'
$frameDirectory = Join-Path $buildDirectory 'frames'
cmake -S $projectRoot -B $buildDirectory
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
cmake --build $buildDirectory --config Release
if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
ctest --test-dir $buildDirectory -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests failed.' }
$exe = Join-Path $buildDirectory 'tools/simulator/Release/face3_sim.exe'
if (!(Test-Path -LiteralPath $exe)) { $exe = Join-Path $buildDirectory 'tools/simulator/face3_sim' }
& $exe $frameDirectory
if ($LASTEXITCODE -ne 0) { throw 'Simulator failed.' }
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
foreach ($clip in @('demo','interruptions','blink')) {
    # 3, 3, 4 centiseconds repeats exactly 30 frames per second in GIF's 10 ms clock.
    $frameFiles = @(Get-ChildItem -LiteralPath (Join-Path $frameDirectory $clip) -Filter '*.ppm' | Sort-Object Name)
    $magickArgs = @('-limit','memory','1GiB','-limit','map','2GiB')
    for ($i=0; $i -lt $frameFiles.Count; $i++) {
        $frameDelay = if ($i % 3 -eq 2) { '4' } else { '3' }
        $magickArgs += @('-delay', $frameDelay, $frameFiles[$i].Name)
    }
    $magickArgs += @('-colors','96','-loop','0','-layers','Optimize', (Join-Path $OutputDirectory "$clip.gif"))
    # Short relative frame names avoid Windows' command-line length limit.
    Push-Location (Join-Path $frameDirectory $clip)
    try { & magick @magickArgs } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw "GIF encoding failed: $clip" }
}
$emotions = @('Neutral','Happy','Laugh','Love','Shy','Wink','Surprised','Sad','Cry','Angry','Suspicious','Sleepy','Kiss','Playful','Excited','Scared')
$montageArgs = @()
foreach ($emotion in $emotions) {
    $source = Join-Path $frameDirectory "gallery/$emotion.ppm"
    & magick $source (Join-Path $OutputDirectory "$($emotion.ToLower()).png")
    if ($LASTEXITCODE -ne 0) { throw "PNG encoding failed: $emotion" }
    $montageArgs += @('-label',$emotion,$source)
}
& magick montage @montageArgs -font Arial -pointsize 15 -fill '#252c37' -background '#fff9f0' -geometry '240x135+10+12' -tile '4x4' (Join-Path $OutputDirectory 'expressions.png')
if ($LASTEXITCODE -ne 0) { throw 'Gallery encoding failed.' }
& magick (Join-Path $frameDirectory 'small.ppm') -filter point -resize '300%' (Join-Path $OutputDirectory 'small.png')
if ($LASTEXITCODE -ne 0) { throw 'Small preview encoding failed.' }
