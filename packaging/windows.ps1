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
$test = Join-Path $env:RUNNER_TEMP "quickplayer-$([guid]::NewGuid())"
Expand-Archive "$name.zip" $test
Invoke-Checked "$test/quickplayer-windows-x86_64/quickplayer.exe" '--self-test'
Invoke-Checked "$name-setup.exe" "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR=`"$test\installed`""
if ((Get-Item "$test/installed/quickplayer.exe").VersionInfo.ProductName -cne 'quickplayer') {
    throw 'Incorrect application name'
}
$capabilities = Get-ItemPropertyValue 'HKCU:\Software\RegisteredApplications' quickplayer
if ((Get-ItemPropertyValue "HKCU:\$capabilities\FileAssociations" '.mp4') -ne 'quickplayer.Media') {
    throw 'Missing media player registration'
}
$open = (Get-Item 'HKCU:\Software\Classes\quickplayer.Media\shell\open\command').GetValue('')
if ($open -ne "`"$test\installed\quickplayer.exe`" `"%1`"") { throw 'Incorrect media open command' }
Invoke-Checked "$test/installed/quickplayer.exe" '--self-test'
Invoke-Checked "$test/installed/unins000.exe" '/VERYSILENT /NORESTART'
if (Test-Path 'HKCU:\Software\Classes\quickplayer.Media') { throw 'Stale quickplayer registration' }
