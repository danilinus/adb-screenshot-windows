# Проверка установщика на чистой машине GitHub Actions: установка, обновление и удаление при запущенном приложении.
# Меняет реестр и ставит программу, поэтому на своём компьютере запускать не нужно.
$ErrorActionPreference = 'Stop'

$setup = Join-Path $PSScriptRoot '..\dist\ADB-Screenshot-Setup.exe'
$dir = Join-Path $env:LOCALAPPDATA 'Programs\ADB Screenshot'
$exe = Join-Path $dir 'AdbScreenshot.exe'
$link = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\ADB Screenshot.lnk'
$runKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$aumid = 'HKCU:\Software\Classes\AppUserModelId\danilinus.ADBScreenshot'

function Check($ok, $what) {
    if (-not $ok) { throw "FAIL $what" }
    Write-Host "ok   $what"
}

# Не Start-Process -Wait: тот ждал бы и приложение, которое установщик запускает снова.
function Invoke-Silent($file, [string[]]$more) {
    $arguments = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART') + $more
    $process = Start-Process $file -ArgumentList $arguments -PassThru
    $null = $process.Handle
    if (-not $process.WaitForExit(120000)) { throw "$file не завершился за две минуты" }
    if ($process.ExitCode -ne 0) { throw "$file завершился с кодом $($process.ExitCode)" }
}

function Get-App { Get-Process AdbScreenshot -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe } }
function Get-Autostart { (Get-ItemProperty $runKey -ErrorAction SilentlyContinue).'ADB Screenshot' }

Invoke-Silent $setup @('/TASKS=autostart')
Check (Test-Path $exe) 'приложение установлено'
Check (Test-Path $link) 'ярлык в меню «Пуск»'
Check ((Get-Autostart) -like "*$exe*--background") 'автозапуск включён по выбору'
Check (-not (Get-App)) 'тихая установка не запускает приложение'

Start-Process $exe -ArgumentList '--background'
Start-Sleep 5
$before = (Get-App).Id
Check $before 'приложение запущено'
Invoke-Silent $setup @()
Start-Sleep 5
$after = (Get-App).Id
Check $after 'после обновления приложение снова запущено'
Check ($after -ne $before) 'при обновлении прежний процесс закрыт'

Invoke-Silent (Join-Path $dir 'unins000.exe') @()
for ($i = 0; $i -lt 60 -and (Test-Path $dir); $i++) { Start-Sleep 1 }
Check (-not (Test-Path $exe)) 'удаление при запущенном приложении убирает exe'
Check (-not (Get-App)) 'приложение закрыто'
Check (-not (Test-Path $link)) 'ярлык удалён'
Check (-not (Get-Autostart)) 'автозапуск удалён'
Check (-not (Test-Path $aumid)) 'регистрация уведомлений удалена'
