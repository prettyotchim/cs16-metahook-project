param(
    [switch]$Silent,
    [switch]$RemoveConfigs,
    [switch]$KeepSelf,
    [switch]$FromBat,
    [switch]$SkipSteamVerify,
    [ValidateSet("auto", "en", "ru")]
    [string]$Lang = "auto"
)

$ErrorActionPreference = "Continue"
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

$AppDisplayName = "CS 1.6 MetaHook Mod"
$ManifestDirName = "metahook_uninstall"
$DefaultRegistryKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\CS16MetaHook"
$DefaultStartMenuFolder = Join-Path ([Environment]::GetFolderPath("Programs")) "CS 1.6 MetaHook"
$DefaultDesktopShortcut = Join-Path ([Environment]::GetFolderPath("Desktop")) "CS 1.6 MetaHook.lnk"

# Resolve UI language
if ($Lang -eq "auto") {
    $uiLang = [System.Globalization.CultureInfo]::CurrentUICulture.TwoLetterISOLanguageName
    if ($uiLang -eq "ru") { $Lang = "ru" } else { $Lang = "en" }
}
$isRu = ($Lang -eq "ru")

function Msg([string]$en, [string]$ru) {
    if ($isRu) { return $ru }
    return $en
}

$hlDir = $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($hlDir)) {
    $hlDir = (Get-Location).Path
}
$hlDir = $hlDir.TrimEnd('\', '/')

$manifestDir = Join-Path $hlDir $ManifestDirName
$backupRoot = Join-Path $manifestDir "backup"
$manifestPath = Join-Path $manifestDir "manifest.json"
$manifest = $null
if (Test-Path -LiteralPath $manifestPath) {
    try {
        $manifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
    } catch {
        $manifest = $null
    }
}

Write-Host "================================================================" -ForegroundColor Cyan
Write-Host (Msg "   Counter-Strike 1.6 MetaHook - Uninstaller" "   Counter-Strike 1.6 MetaHook - Удаление мода") -ForegroundColor Cyan
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host ""
Write-Host ((Msg "Game folder: " "Папка игры: ") + $hlDir) -ForegroundColor White

if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hl.exe"))) {
    Write-Host (Msg "[ERROR] hl.exe was not found in '$hlDir'. Aborting for safety." "[ОШИБКА] Файл hl.exe не найден в '$hlDir'. Удаление отменено ради безопасности.") -ForegroundColor Red
    if (-not $Silent) { Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода") }
    exit 1
}

if (-not $Silent) {
    Write-Host ""
    Write-Host (Msg "This will remove the CS 1.6 MetaHook mod and restore clean Steam CS 1.6." "Мод CS 1.6 MetaHook будет удалён, а оригинальная Steam CS 1.6 — восстановлена.") -ForegroundColor Yellow
    Write-Host (Msg "Your Steam game, hl.exe, hw.dll, valve\ and config.cfg will NOT be touched." "Файлы Steam (hl.exe, hw.dll, valve\ и config.cfg) НЕ будут затронуты.") -ForegroundColor Gray
    Write-Host ""
    $confirm = Read-Host (Msg "Continue with uninstall? [Y = Yes, N = Cancel (default)]" "Продолжить удаление? [Y = Да, N = Отмена (по умолчанию)]")
    if (-not ($confirm -match '^[YyДд]')) {
        Write-Host (Msg "Cancelled." "Отменено.") -ForegroundColor Yellow
        exit 0
    }

    if (-not $RemoveConfigs) {
        Write-Host ""
        $cfgAnswer = Read-Host (Msg "Also delete personal mod settings (menu, skins, crosshair, keybinds)? [N = Keep (default), Y = Delete all]" "Удалить также личные настройки мода (меню, скины, прицел, бинды мода)? [N = Оставить (по умолчанию), Y = Удалить всё]")
        if ($cfgAnswer -match '^[YyДд]') {
            $RemoveConfigs = $true
        }
    }
}

# 1. Close running game/server processes belonging to this Half-Life folder
$hlPrefix = $hlDir.TrimEnd('\', '/') + '\'
$running = @(Get-Process -Name "hl", "metahook", "hlds" -ErrorAction SilentlyContinue | Where-Object {
    $procPath = $null
    try { $procPath = $_.Path } catch {}
    if ([string]::IsNullOrWhiteSpace($procPath)) { return $false }
    return $procPath.StartsWith($hlPrefix, [System.StringComparison]::OrdinalIgnoreCase)
})
if ($running.Count -gt 0) {
    if ($Silent) {
        $running | Stop-Process -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 800
    } else {
        Write-Host ""
        $killAns = Read-Host (Msg "CS 1.6 / hlds.exe is running. Close it now? [Y = Yes (default), N = Cancel]" "CS 1.6 / hlds.exe сейчас запущены. Закрыть их? [Y = Да (по умолчанию), N = Отмена]")
        if ($killAns -match '^[NnНн]') {
            Write-Host (Msg "Cancelled. Please close the game and try again." "Отменено. Закройте игру и повторите попытку.") -ForegroundColor Yellow
            exit 1
        }
        $running | Stop-Process -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 1000
    }
}

# Never delete core Steam files or Steam user config under any circumstance
$neverDelete = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($f in @(
    "hl.exe",
    "hw.dll",
    "steam_api.dll",
    "cstrike\config.cfg",
    "cstrike\userconfig.cfg"
)) {
    [void]$neverDelete.Add($f)
}

# Optional mod-specific personal settings
$modPersonalConfigs = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($f in @(
    "cstrike\csdm_user.cfg",
    "cstrike\metahook\configs\master_menu.ini",
    "cstrike\metahook\configs\world_mod.ini",
    "cstrike\metahook\configs\map_menu.ini",
    "cstrike\crosshair.cfg",
    "cstrike\spec_xray.cfg",
    "cstrike\addons\amxmodx\configs\bot_ai.cfg",
    "cstrike\addons\amxmodx\configs\mode_timelimits.cfg",
    "server_ip.txt"
)) {
    [void]$modPersonalConfigs.Add($f)
}

function Normalize-RelPath([string]$rel) {
    return ($rel -replace '/', '\').TrimStart('\')
}

function Remove-JunctionSafe([string]$path) {
    if (-not (Test-Path -LiteralPath $path)) { return $false }
    try {
        $item = Get-Item -LiteralPath $path -Force -ErrorAction Stop
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            # Use rmdir (non-recursive) so junction target files are NEVER touched
            cmd /c rmdir "`"$path`"" | Out-Null
            return $true
        }
    } catch {}
    return $false
}

function Remove-EmptyDirsUpward([string]$dirPath, [string]$stopAtDir) {
    $stopNorm = $stopAtDir.TrimEnd('\', '/')
    $cur = $dirPath.TrimEnd('\', '/')
    while ($cur -and $cur.Length -gt $stopNorm.Length -and $cur.StartsWith($stopNorm + '\', [System.StringComparison]::OrdinalIgnoreCase)) {
        if (-not (Test-Path -LiteralPath $cur)) {
            $cur = Split-Path -Parent $cur
            continue
        }
        try {
            $item = Get-Item -LiteralPath $cur -Force -ErrorAction Stop
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                break # Safety: never touch a reparse point here
            }
            $entries = @(Get-ChildItem -LiteralPath $cur -Force -ErrorAction Stop)
            if ($entries.Count -eq 0) {
                Remove-Item -LiteralPath $cur -Force -ErrorAction Stop
                $cur = Split-Path -Parent $cur
            } else {
                break
            }
        } catch {
            break
        }
    }
}

Write-Host ""
Write-Host (Msg "[1/5] Removing local server links (NTFS junctions)..." "[1/5] Удаление ссылок локального сервера (NTFS junctions)...")
# ALWAYS remove junctions FIRST before deleting anything in rehlds_server\
$junctionCandidates = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
[void]$junctionCandidates.Add("rehlds_server\cstrike")
[void]$junctionCandidates.Add("rehlds_server\valve")
if ($manifest -and $manifest.junctions) {
    foreach ($j in $manifest.junctions) {
        [void]$junctionCandidates.Add((Normalize-RelPath $j))
    }
}
foreach ($jRel in $junctionCandidates) {
    $jFull = Join-Path $hlDir $jRel
    if (Test-Path -LiteralPath $jFull) {
        $removed = Remove-JunctionSafe $jFull
        if ($removed) {
            Write-Host ("  -> " + (Msg "Removed link: $jRel" "Удалена ссылка: $jRel")) -ForegroundColor Green
        }
    }
}

# Safety double-check: refuse to delete rehlds_server contents if a junction still exists
$unsafeJunction = $false
foreach ($checkRel in @("rehlds_server\cstrike", "rehlds_server\valve")) {
    $cp = Join-Path $hlDir $checkRel
    if (Test-Path -LiteralPath $cp) {
        $item = Get-Item -LiteralPath $cp -Force -ErrorAction SilentlyContinue
        if ($item -and ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            Write-Warning (Msg "  -> Junction $checkRel could not be removed; skipping rehlds_server cleanup for safety." "  -> Не удалось удалить ссылку $checkRel; очистка rehlds_server пропущена ради безопасности.")
            $unsafeJunction = $true
        }
    }
}

Write-Host (Msg "[2/5] Restoring original Steam client.dll & backed-up files..." "[2/5] Восстановление оригинального client.dll и резервных копий Steam...")
# Restore CSLDR -> Valve client.dll
$curClient = Join-Path $hlDir "cstrike\cl_dlls\client.dll"
$origClient = Join-Path $hlDir "cstrike\cl_dlls\client_orig.dll"
if (Test-Path -LiteralPath $origClient) {
    $shouldRestoreClient = $true
    if (Test-Path -LiteralPath $curClient) {
        try {
            $bytes = [IO.File]::ReadAllBytes($curClient)
            $txt = [Text.Encoding]::ASCII.GetString($bytes)
            if (-not $txt.Contains("csldr") -and -not ($manifest -and $manifest.csldr_installed)) {
                $shouldRestoreClient = $false
            }
        } catch {}
    }
    if ($shouldRestoreClient) {
        Copy-Item -LiteralPath $origClient -Destination $curClient -Force
        Write-Host (Msg "  -> Restored original Valve cstrike\cl_dlls\client.dll." "  -> Восстановлен оригинальный cstrike\cl_dlls\client.dll.") -ForegroundColor Green
        if (-not $manifest -or $manifest.client_orig_created_by_mod) {
            Remove-Item -LiteralPath $origClient -Force -ErrorAction SilentlyContinue
        }
    }
}

$needsSteamVerify = $false
$restoredCount = 0
if ($manifest -and $manifest.replaced_files -and (Test-Path -LiteralPath $backupRoot)) {
    foreach ($relRaw in $manifest.replaced_files) {
        $rel = Normalize-RelPath $relRaw
        if ($neverDelete.Contains($rel)) { continue }
        $bkp = Join-Path $backupRoot $rel
        $dst = Join-Path $hlDir $rel
        if (Test-Path -LiteralPath $bkp -PathType Leaf) {
            $dstDir = Split-Path -Parent $dst
            if (-not (Test-Path -LiteralPath $dstDir)) {
                New-Item -ItemType Directory -Force -Path $dstDir | Out-Null
            }
            Copy-Item -LiteralPath $bkp -Destination $dst -Force
            $restoredCount++
        } else {
            $needsSteamVerify = $true
        }
    }
    Write-Host ("  -> " + (Msg "Restored $restoredCount original file(s) from backup." "Восстановлено оригинальных файлов из бэкапа: $restoredCount.")) -ForegroundColor Green
} else {
    $needsSteamVerify = $true
    Write-Host (Msg "  -> No pre-install backup found (in-place or older install). Steam verify recommended at the end." "  -> Резервная копия до установки не найдена (установка поверх или старая версия). В конце рекомендуется проверка файлов Steam.") -ForegroundColor Yellow
}

Write-Host (Msg "[3/5] Removing mod files..." "[3/5] Удаление файлов мода...")
$removedFiles = 0
$selfBat = Join-Path $hlDir "uninstall_windows.bat"
$selfPs1 = Join-Path $hlDir "uninstall_windows.ps1"

if ($manifest -and $manifest.added_files) {
    foreach ($relRaw in $manifest.added_files) {
        $rel = Normalize-RelPath $relRaw
        if ($neverDelete.Contains($rel)) { continue }
        if ($unsafeJunction -and ($rel -like "rehlds_server\*")) { continue }
        if ((-not $RemoveConfigs) -and $modPersonalConfigs.Contains($rel)) { continue }
        if ($KeepSelf -and ($rel -in @("uninstall_windows.bat", "uninstall_windows.ps1"))) { continue }
        if ($FromBat -and ($rel -eq "uninstall_windows.bat")) { continue }

        $full = Join-Path $hlDir $rel
        if (Test-Path -LiteralPath $full -PathType Leaf) {
            try {
                Remove-Item -LiteralPath $full -Force -ErrorAction Stop
                $removedFiles++
            } catch {}
        }
    }

    # Clean up empty created directories bottom-up
    if ($RemoveConfigs) {
        foreach ($cfgRel in $modPersonalConfigs) {
            $cfgFull = Join-Path $hlDir $cfgRel
            if (Test-Path -LiteralPath $cfgFull -PathType Leaf) {
                try {
                    Remove-Item -LiteralPath $cfgFull -Force -ErrorAction Stop
                    $removedFiles++
                } catch {}
            }
        }
    }
    if ($manifest.created_dirs) {
        $sortedDirs = @($manifest.created_dirs | ForEach-Object { Normalize-RelPath $_ } | Sort-Object Length -Descending)
        foreach ($dRel in $sortedDirs) {
            if ($unsafeJunction -and ($dRel -like "rehlds_server*" -or $dRel -eq "rehlds_server")) { continue }
            $dFull = Join-Path $hlDir $dRel
            Remove-EmptyDirsUpward -dirPath $dFull -stopAtDir $hlDir
        }
    }
    Write-Host ("  -> " + (Msg "Removed $removedFiles mod file(s)." "Удалено файлов мода: $removedFiles.")) -ForegroundColor Green
} else {
    # Fallback cleanup for in-place/legacy installs without a manifest
    $fallbackFiles = @(
        "metahook.exe", "cstrike.exe", "cs16_launcher.exe", "cs16_launcher.cpp",
        "run_game.vbs", "start_game.bat", "start_ultrakill.bat",
        "install_windows.bat", "install_windows.ps1",
        "setup_proton.sh", "launch_proton.sh", "cs_menu.sh",
        "server_ip.example.txt", "BUILD.md", "README.md", "README.ru.md",
        "steam_appid.txt"
    )
    foreach ($rel in $fallbackFiles) {
        $full = Join-Path $hlDir $rel
        if (Test-Path -LiteralPath $full -PathType Leaf) {
            Remove-Item -LiteralPath $full -Force -ErrorAction SilentlyContinue
            $removedFiles++
        }
    }
    if ($RemoveConfigs) {
        foreach ($rel in $modPersonalConfigs) {
            $full = Join-Path $hlDir $rel
            if (Test-Path -LiteralPath $full -PathType Leaf) {
                Remove-Item -LiteralPath $full -Force -ErrorAction SilentlyContinue
                $removedFiles++
            }
        }
    }
    $fallbackDirs = @("extras", "tools", "docs", "server_docker", "cstrike\fonts")
    if (-not $unsafeJunction) { $fallbackDirs += "rehlds_server" }
    if ($RemoveConfigs) {
        $fallbackDirs += @("cstrike\metahook", "cstrike\addons")
    } else {
        # Remove mod plugin binaries/assets while preserving config files
        foreach ($sub in @("cstrike\metahook", "cstrike\addons")) {
            $subFull = Join-Path $hlDir $sub
            if (Test-Path -LiteralPath $subFull) {
                Get-ChildItem -LiteralPath $subFull -Recurse -File -Force -ErrorAction SilentlyContinue | ForEach-Object {
                    $rel = Normalize-RelPath ($_.FullName.Substring($hlDir.Length + 1))
                    if (-not $modPersonalConfigs.Contains($rel)) {
                        Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue
                        $removedFiles++
                    }
                }
            }
        }
    }
    foreach ($dRel in $fallbackDirs) {
        $dFull = Join-Path $hlDir $dRel
        if (Test-Path -LiteralPath $dFull) {
            Remove-Item -LiteralPath $dFull -Recurse -Force -ErrorAction SilentlyContinue
        }
    }
    Write-Host ("  -> " + (Msg "Cleaned up mod folders and $removedFiles file(s)." "Очищены папки мода и удалено файлов: $removedFiles.")) -ForegroundColor Green
}

# Remove empty cstrike\metahook / cstrike\addons parents if nothing remains
foreach ($sub in @("cstrike\metahook\configs", "cstrike\metahook", "cstrike\addons\amxmodx\configs", "cstrike\addons", "rehlds_server")) {
    if ($unsafeJunction -and $sub -eq "rehlds_server") { continue }
    $sp = Join-Path $hlDir $sub
    if (Test-Path -LiteralPath $sp) {
        Remove-EmptyDirsUpward -dirPath $sp -stopAtDir $hlDir
    }
}

Write-Host (Msg "[4/5] Removing shortcuts & Windows Apps entry..." "[4/5] Удаление ярлыков и записи из списка программ Windows...")
$shortcutsToRemove = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
[void]$shortcutsToRemove.Add($DefaultDesktopShortcut)
if ($manifest -and $manifest.shortcuts) {
    foreach ($s in $manifest.shortcuts) {
        if (-not [string]::IsNullOrWhiteSpace($s)) { [void]$shortcutsToRemove.Add($s) }
    }
}
foreach ($lnk in $shortcutsToRemove) {
    if (Test-Path -LiteralPath $lnk) {
        Remove-Item -LiteralPath $lnk -Force -ErrorAction SilentlyContinue
    }
}

$startMenuDirs = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
[void]$startMenuDirs.Add($DefaultStartMenuFolder)
if ($manifest -and $manifest.start_menu_dir) {
    [void]$startMenuDirs.Add([string]$manifest.start_menu_dir)
}
foreach ($smDir in $startMenuDirs) {
    if (Test-Path -LiteralPath $smDir) {
        Remove-Item -LiteralPath $smDir -Recurse -Force -ErrorAction SilentlyContinue
    }
}

$regKey = $DefaultRegistryKey
if ($manifest -and $manifest.registry_key) {
    $regKey = [string]$manifest.registry_key
}
if (Test-Path -LiteralPath $regKey) {
    Remove-Item -Path $regKey -Recurse -Force -ErrorAction SilentlyContinue
}
Write-Host (Msg "  -> Shortcuts and Installed Apps entry removed." "  -> Ярлыки и запись в «Приложениях» удалены.") -ForegroundColor Green

Write-Host (Msg "[5/5] Cleaning up uninstall data..." "[5/5] Очистка служебных файлов деинсталлятора...")
if (Test-Path -LiteralPath $manifestDir) {
    Remove-Item -LiteralPath $manifestDir -Recurse -Force -ErrorAction SilentlyContinue
}
if (-not $KeepSelf) {
    if (Test-Path -LiteralPath $selfPs1) {
        Remove-Item -LiteralPath $selfPs1 -Force -ErrorAction SilentlyContinue
    }
    if ((-not $FromBat) -and (Test-Path -LiteralPath $selfBat)) {
        Remove-Item -LiteralPath $selfBat -Force -ErrorAction SilentlyContinue
    }
}

Write-Host ""
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host (Msg "  DONE! $AppDisplayName has been removed." "  ГОТОВО! $AppDisplayName успешно удалён.") -ForegroundColor Green
if (-not $RemoveConfigs) {
    Write-Host (Msg "  Personal mod settings were kept (if you reinstall later, they stay)." "  Личные настройки мода сохранены (при повторной установке они останутся).") -ForegroundColor Gray
}
if ($needsSteamVerify) {
    Write-Host ""
    Write-Host (Msg "  Recommended: verify game files in Steam to restore any remaining" "  Рекомендуется: проверить целостность файлов в Steam, чтобы вернуть") -ForegroundColor Yellow
    Write-Host (Msg "  vanilla files (SDL2/SDL3, mp.dll, liblist.gam)." "  оригинальные файлы (SDL2/SDL3, mp.dll, liblist.gam).") -ForegroundColor Yellow
}
Write-Host "================================================================" -ForegroundColor Cyan

if ((-not $Silent) -and (-not $SkipSteamVerify)) {
    Write-Host ""
    if ($needsSteamVerify) {
        $verAns = Read-Host (Msg "Open Steam file verification for CS 1.6 now? [Y = Yes (default), N = No]" "Открыть проверку файлов CS 1.6 в Steam сейчас? [Y = Да (по умолчанию), N = Нет]")
        if (-not ($verAns -match '^[NnНн]')) {
            Start-Process "steam://validate/10"
        }
    } else {
        Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода")
    }
}
exit 0
