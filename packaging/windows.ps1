$ErrorActionPreference = 'Stop'
$version = $env:VERSION
if ($version -notmatch '^\d+\.\d+\.\d+-pre-alpha\.\d+$') { throw 'Invalid version' }
New-Item -ItemType Directory -Force dist/release | Out-Null
$name = "dist/release/quickplayer-$version-windows-x86_64"
Compress-Archive dist/quickplayer-windows-x86_64 "$name.zip" -Force
& "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" "/DVersion=$version" packaging/quickplayer.iss
if ($LASTEXITCODE) { throw 'Installer compilation failed' }
function Invoke-Checked($file, $arguments) {
    $process = Start-Process $file -ArgumentList $arguments -PassThru -Wait
    if ($process.ExitCode) { throw "$file exited with $($process.ExitCode)" }
}
$env:SDL_VIDEODRIVER = 'dummy'
$test = Join-Path $env:RUNNER_TEMP "Quickplayer-$([guid]::NewGuid())"
Expand-Archive "$name.zip" $test
Invoke-Checked "$test/quickplayer-windows-x86_64/quickplayer.exe" '--self-test'
Invoke-Checked "$name-setup.exe" "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR=`"$test\installed`""
Invoke-Checked "$test/installed/quickplayer.exe" '--self-test'
Invoke-Checked "$test/installed/unins000.exe" '/VERYSILENT /NORESTART'
