# Exercise the real per-user installer only on disposable CI runners.
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'Requires a disposable Actions runner' }
$setup = (Get-Item 'build/packages/*-setup.exe').FullName
$folder = Join-Path $env:RUNNER_TEMP 'Installed Studio'
$project = Join-Path $env:RUNNER_TEMP 'User project.c'
$verb = 'HKCU:\Software\Classes\SystemFileAssociations\.c\shell\CVMStudio\command'
$shortcut = Join-Path ([Environment]::GetFolderPath('DesktopDirectory')) 'CVM Studio.lnk'

function Invoke-StudioTestProcess($Program, $Options) {
    $child = Start-Process -FilePath $Program -ArgumentList $Options -Wait -PassThru
    if ($child.ExitCode -ne 0) { throw "$Program exited with $($child.ExitCode)" }
}

$flags = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART'
Set-Content $project 'int main(void) { return 42; }'
foreach ($pass in 1,2) {
    Invoke-StudioTestProcess $setup "$flags /DIR=""$folder"" /TASKS=desktopicon,openwith"
    if (!(Test-Path $shortcut) -or !(Test-Path $verb)) { throw 'Missing Explorer integration' }
    Invoke-StudioTestProcess (Join-Path $folder 'CVMStudio.exe') '--self-test'
    foreach ($uf2 in 'cvmmon-pico2-arm.uf2','cvmmon-pico2-riscv.uf2') {
        if ((Get-FileHash "$folder/sdk/bin/$uf2").Hash -ne (Get-FileHash "build/firmware/bin/$uf2").Hash) {
            throw 'Installed Pico 2 firmware differs from the release build'
        }
    }
}
Invoke-StudioTestProcess (Join-Path $folder 'unins000.exe') $flags
if ((Test-Path $verb) -or (Test-Path $shortcut) -or (Test-Path "$folder\CVMStudio.exe")) {
    throw 'Incomplete uninstall'
}
if ((Get-Content $project) -ne 'int main(void) { return 42; }') { throw 'Project changed' }
