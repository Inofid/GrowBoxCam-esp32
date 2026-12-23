<#
    Автозапуск сервера таймлапса "Цветок" через Планировщик заданий Windows.

    Обычно запускается через bat-обёртки в этой же папке:
        autostart_install.bat   — включить автозапуск (при входе в Windows)
        autostart_remove.bat    — выключить автозапуск
        autostart_status.bat    — проверить состояние

    Напрямую:
        powershell -NoProfile -ExecutionPolicy Bypass -File autostart.ps1 -Action install
        powershell -NoProfile -ExecutionPolicy Bypass -File autostart.ps1 -Action install -AtStartup  (нужен админ)
        powershell -NoProfile -ExecutionPolicy Bypass -File autostart.ps1 -Action remove
        powershell -NoProfile -ExecutionPolicy Bypass -File autostart.ps1 -Action status
        powershell -NoProfile -ExecutionPolicy Bypass -File autostart.ps1 -Action start
        powershell -NoProfile -ExecutionPolicy Bypass -File autostart.ps1 -Action stop
#>
[CmdletBinding()]
param(
    [ValidateSet('install', 'remove', 'status', 'start', 'stop', 'firewall')]
    [string]$Action = 'install',

    # По умолчанию: запуск при входе пользователя в Windows.
    # С ключом -AtStartup: запуск при загрузке ПК, до входа в систему (требуются права администратора).
    [switch]$AtStartup,

    [int]$Port = 8080
)

$ErrorActionPreference = 'Stop'
# Кодировку вывода не переопределяем: используется текущая кодовая страница консоли
# (bat-обёртки выставляют chcp 65001, поэтому кириллица отображается корректно).

$TaskName   = 'FlowerTimeLapse'
$ProjectDir = $PSScriptRoot
$ScriptPath = Join-Path $ProjectDir 'time_lapse.py'
$LogPath    = Join-Path $ProjectDir 'time_lapse.log'
$User       = "$env:USERDOMAIN\$env:USERNAME"

function Get-Target {
    # Предпочитаем собранный exe: тогда в Диспетчере задач видно понятное имя,
    # а не "Python". Если exe нет — запускаем pythonw + time_lapse.py.
    $candidates = @(
        (Join-Path $ProjectDir 'FlowerTimeLapse\FlowerTimeLapse.exe'),
        (Join-Path $ProjectDir 'FlowerTimeLapse.exe'),
        (Join-Path $ProjectDir 'dist\FlowerTimeLapse.exe')
    )
    foreach ($exe in $candidates) {
        if (Test-Path -LiteralPath $exe) {
            return [pscustomobject]@{
                Program   = $exe
                Arguments = ''
                Kind      = $exe
            }
        }
    }
    $pythonw = Get-Command 'pythonw.exe' -ErrorAction SilentlyContinue
    if (-not $pythonw) {
        throw "Не найден ни FlowerTimeLapse.exe, ни pythonw.exe. Сначала соберите exe: build_exe.bat"
    }
    return [pscustomobject]@{
        Program   = $pythonw.Source
        Arguments = '"' + $ScriptPath + '"'
        Kind      = "pythonw.exe $ScriptPath"
    }
}

function Test-Admin {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($identity)
    return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

function Invoke-Elevated {
    # Перезапускает этот же скрипт с правами администратора (появится запрос UAC)
    $arguments = @(
        '-NoProfile', '-ExecutionPolicy', 'Bypass', '-NoExit',
        '-File', ('"' + $PSCommandPath + '"'),
        '-Action', $Action,
        '-Port', $Port
    )
    if ($AtStartup) { $arguments += '-AtStartup' }
    Start-Process -FilePath 'powershell' -ArgumentList $arguments -Verb RunAs
}

function Stop-Server {
    $task = Get-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue
    if ($task) {
        Stop-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue
    }

    $procs = @()
    $procs += Get-CimInstance Win32_Process -Filter "Name='FlowerTimeLapse.exe'" -ErrorAction SilentlyContinue
    $procs += Get-CimInstance Win32_Process -Filter "Name='pythonw.exe' OR Name='python.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -and $_.CommandLine -like '*time_lapse.py*' }

    foreach ($p in $procs) {
        Write-Host ("Останавливаю уже запущенный экземпляр: PID {0} ({1})" -f $p.ProcessId, $p.Name)
        Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue
    }
    if ($procs) { Start-Sleep -Seconds 1 }
}

function Show-Status {
    Write-Host "Задача в Планировщике: $TaskName"
    $task = Get-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue
    if (-not $task) {
        Write-Host '  не зарегистрирована — автозапуск выключен' -ForegroundColor Yellow
    } else {
        $info = Get-ScheduledTaskInfo -TaskName $TaskName
        Write-Host ("  состояние: {0}" -f $task.State)
        Write-Host ("  последний запуск: {0}" -f $info.LastRunTime)
        Write-Host ("  код результата: 0x{0:X}" -f $info.LastTaskResult)
        Write-Host ("  команда: {0} {1}" -f $task.Actions[0].Execute, $task.Actions[0].Arguments)
        Write-Host ("  рабочая папка: {0}" -f $task.Actions[0].WorkingDirectory)
    }

    $proc = Get-CimInstance Win32_Process -Filter "Name='FlowerTimeLapse.exe'" -ErrorAction SilentlyContinue
    if ($proc) {
        Write-Host ("Процесс FlowerTimeLapse.exe запущен, PID: {0}" -f ($proc.ProcessId -join ', ')) -ForegroundColor Green
    } else {
        Write-Host 'Процесс FlowerTimeLapse.exe не запущен' -ForegroundColor Yellow
    }

    $listen = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
    if ($listen) {
        Write-Host ("Порт {0} слушается, PID: {1}" -f $Port, ($listen.OwningProcess -join ', ')) -ForegroundColor Green
        try {
            $resp = Invoke-WebRequest -Uri "http://localhost:$Port/" -UseBasicParsing -TimeoutSec 5
            Write-Host ("Ответ сервера: {0}" -f $resp.Content.Trim())
        } catch {
            Write-Host ("Порт открыт, но HTTP-ответа нет: {0}" -f $_.Exception.Message) -ForegroundColor Yellow
        }
    } else {
        Write-Host ("Порт {0} свободен" -f $Port) -ForegroundColor Yellow
    }

    $fwRule = Get-NetFirewallRule -DisplayName ('FlowerTimeLapse (TCP {0})' -f $Port) -ErrorAction SilentlyContinue
    if ($fwRule) {
        Write-Host ("Брандмауэр: правило для TCP {0} есть (enabled={1})" -f $Port, $fwRule.Enabled) -ForegroundColor Green
    } else {
        Write-Host ("Брандмауэр: правила для TCP {0} нет (обычно не требуется; если кадры не приходят — firewall_allow.bat)" -f $Port) -ForegroundColor Yellow
    }

    if (Test-Path -LiteralPath $LogPath) {
        Write-Host ''
        Write-Host 'Последние строки time_lapse.log:'
        Get-Content -LiteralPath $LogPath -Tail 10 -Encoding UTF8 | ForEach-Object { "  $_" }
    } else {
        Write-Host 'Файл time_lapse.log ещё не создан'
    }
}

function Install-FirewallRule {
    if (-not (Test-Admin)) {
        Write-Host 'Нужны права администратора — запускаю этот скрипт с повышением прав (подтвердите запрос UAC)...' -ForegroundColor Yellow
        Invoke-Elevated
        return
    }

    $target = Get-Target
    $rulePort = 'FlowerTimeLapse (TCP {0})' -f $Port
    $ruleApp = 'FlowerTimeLapse (программа)'

    foreach ($name in @($rulePort, $ruleApp)) {
        Get-NetFirewallRule -DisplayName $name -ErrorAction SilentlyContinue | Remove-NetFirewallRule -ErrorAction SilentlyContinue
    }

    New-NetFirewallRule -DisplayName $rulePort -Direction Inbound -Protocol TCP -LocalPort $Port `
        -Action Allow -Profile Any `
        -Description 'Входящие кадры от ESP32-CAM на сервер таймлапса' | Out-Null

    New-NetFirewallRule -DisplayName $ruleApp -Direction Inbound -Program $target.Program `
        -Action Allow -Profile Any `
        -Description 'FlowerTimeLapse: приём кадров от ESP32-CAM' | Out-Null

    Write-Host 'Правила брандмауэра добавлены.' -ForegroundColor Green
    Write-Host ("  порт: TCP {0} (входящие), все профили" -f $Port)
    Write-Host ("  программа: {0}" -f $target.Program)
    Write-Host ''
    Write-Host 'Проверка: нажмите «сделать снимок» в WebUI ESP32-CAM (192.168.100.4) —'
    Write-Host 'в time_lapse.log должна появиться строка «Сохранено ...».'
}

function Install-Task {
    if ($AtStartup -and -not (Test-Admin)) {
        throw 'Автозапуск при загрузке ПК требует прав администратора: откройте PowerShell от имени администратора и повторите команду с ключом -AtStartup.'
    }

    $target = Get-Target
    Stop-Server

    $actionParams = @{ Execute = $target.Program; WorkingDirectory = $ProjectDir }
    if ($target.Arguments) { $actionParams['Argument'] = $target.Arguments }
    $action = New-ScheduledTaskAction @actionParams

    if ($AtStartup) {
        $trigger   = New-ScheduledTaskTrigger -AtStartup
        $principal = New-ScheduledTaskPrincipal -UserId $User -LogonType S4U -RunLevel Highest
        $when      = 'при загрузке ПК (до входа в Windows)'
    } else {
        $trigger = New-ScheduledTaskTrigger -AtLogOn -User $User
        $trigger.Delay = 'PT20S'   # небольшая задержка, чтобы сеть успела подняться
        $principal = New-ScheduledTaskPrincipal -UserId $User -LogonType Interactive -RunLevel Limited
        $when = 'при входе пользователя в Windows'
    }

    $settings = New-ScheduledTaskSettingsSet `
        -AllowStartIfOnBatteries `
        -DontStopIfGoingOnBatteries `
        -StartWhenAvailable `
        -MultipleInstances IgnoreNew `
        -ExecutionTimeLimit ([TimeSpan]::Zero) `
        -RestartCount 3 `
        -RestartInterval (New-TimeSpan -Minutes 1)

    Register-ScheduledTask -TaskName $TaskName -Action $action -Trigger $trigger `
        -Settings $settings -Principal $principal -Force `
        -Description 'Сервер таймлапса "Цветок": принимает кадры от камеры на порт 8080 и сохраняет их в папку captures.' | Out-Null

    Start-ScheduledTask -TaskName $TaskName
    Start-Sleep -Seconds 2

    Write-Host 'Автозапуск включён.' -ForegroundColor Green
    Write-Host ("  задача: {0} (запуск {1})" -f $TaskName, $when)
    Write-Host ("  запускается: {0}" -f $target.Kind)
    Write-Host ("  рабочая папка: {0}" -f $ProjectDir)
    Write-Host ("  лог: {0}" -f $LogPath)
    Write-Host ''
    Show-Status
}

function Remove-Task {
    Stop-Server
    $task = Get-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue
    if (-not $task) {
        Write-Host 'Задача не была зарегистрирована — автозапуск и так выключен.' -ForegroundColor Yellow
        return
    }
    Unregister-ScheduledTask -TaskName $TaskName -Confirm:$false
    Write-Host ('Задача {0} удалена — автозапуск выключен.' -f $TaskName) -ForegroundColor Green
}

switch ($Action) {
    'install' { Install-Task }
    'remove'  { Remove-Task }
    'firewall' { Install-FirewallRule }
    'start' {
        $task = Get-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue
        if (-not $task) { throw "Задача $TaskName не зарегистрирована. Сначала выполните: autostart_install.bat" }
        Stop-Server
        Start-ScheduledTask -TaskName $TaskName
        Write-Host 'Задача запущена.' -ForegroundColor Green
    }
    'stop' {
        Stop-Server
        Write-Host 'Сервер остановлен.' -ForegroundColor Green
    }
    'status' { Show-Status }
}
