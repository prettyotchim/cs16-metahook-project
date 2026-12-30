param(
    [switch]$NoPause,
    [switch]$NoShortcuts,
    [switch]$NoRegistry,
    [string]$TargetDir = "",
    [ValidateSet("auto", "en", "ru")]
    [string]$Lang = "auto"
)

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

$ModVersion = "1.1.0"
$AppDisplayName = "CS 1.6 MetaHook Mod"
$StartMenuFolderName = "CS 1.6 MetaHook"
$DesktopShortcutName = "CS 1.6 MetaHook.lnk"
$RegistryKeyPath = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\CS16MetaHook"
$ManifestDirName = "metahook_uninstall"
$RepoUrl = "https://github.com/prettyotchim/cs16-metahook-project"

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

$scriptDir = $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($scriptDir)) {
    $scriptDir = (Get-Location).Path
}
$scriptDir = $scriptDir.TrimEnd('\', '/')

Write-Host "================================================================" -ForegroundColor Cyan
Write-Host (Msg "   Counter-Strike 1.6 MetaHook - Installer v$ModVersion" "   Counter-Strike 1.6 MetaHook - Установщик v$ModVersion") -ForegroundColor Cyan
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host ""

function Test-ValidHalfLifeDir([string]$path) {
    if ([string]::IsNullOrWhiteSpace($path)) { return $false }
    return (Test-Path -LiteralPath (Join-Path $path "hl.exe")) -and
           (Test-Path -LiteralPath (Join-Path $path "hw.dll")) -and
           (Test-Path -LiteralPath (Join-Path $path "cstrike"))
}

function Find-SteamHalfLife {
    $steamPaths = New-Object System.Collections.Generic.List[string]
    foreach ($reg in @(
        @{ Path = "HKCU:\Software\Valve\Steam"; Name = "SteamPath" },
        @{ Path = "HKLM:\SOFTWARE\WOW6432Node\Valve\Steam"; Name = "InstallPath" },
        @{ Path = "HKLM:\SOFTWARE\Valve\Steam"; Name = "InstallPath" }
    )) {
        try {
            $val = (Get-ItemProperty -Path $reg.Path -Name $reg.Name -ErrorAction SilentlyContinue).($reg.Name)
            if ($val) {
                $norm = ($val -replace '/', '\').TrimEnd('\')
                if (-not $steamPaths.Contains($norm)) { $steamPaths.Add($norm) }
            }
        } catch {}
    }

    $libraries = New-Object System.Collections.Generic.List[string]
    foreach ($sp in $steamPaths) {
        if (-not $libraries.Contains($sp)) { $libraries.Add($sp) }
        $vdf = Join-Path $sp "steamapps\libraryfolders.vdf"
        if (Test-Path -LiteralPath $vdf) {
            try {
                $content = Get-Content -LiteralPath $vdf -Raw -ErrorAction SilentlyContinue
                foreach ($m in [regex]::Matches($content, '"path"\s+"([^"]+)"')) {
                    $libPath = ($m.Groups[1].Value -replace '\\\\', '\').TrimEnd('\')
                    if ($libPath -and -not $libraries.Contains($libPath)) {
                        $libraries.Add($libPath)
                    }
                }
            } catch {}
        }
    }

    foreach ($fallback in @(
        "C:\Program Files (x86)\Steam",
        "C:\Steam",
        "D:\Steam",
        "D:\SteamLibrary",
        "E:\SteamLibrary"
    )) {
        if (-not $libraries.Contains($fallback)) { $libraries.Add($fallback) }
    }

    foreach ($lib in $libraries) {
        $candidate = Join-Path $lib "steamapps\common\Half-Life"
        if (Test-ValidHalfLifeDir $candidate) {
            return $candidate
        }
    }
    return $null
}

function Select-HalfLifeFolder {
    try {
        Add-Type -AssemblyName System.Windows.Forms -ErrorAction Stop
        $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
        $dlg.Description = Msg "Select your Steam Half-Life folder (the one containing hl.exe)" "Выберите папку Steam Half-Life (где находится hl.exe)"
        $dlg.ShowNewFolderButton = $false
        if ($dlg.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
            return $dlg.SelectedPath
        }
    } catch {}
    $typed = Read-Host (Msg "Paste full path to your Half-Life folder (or leave empty to exit)" "Вставьте полный путь к папке Half-Life (или Enter для выхода)")
    return ($typed.Trim().Trim('"'))
}

function Add-Unique([System.Collections.Generic.HashSet[string]]$set, [string]$val) {
    if (-not [string]::IsNullOrWhiteSpace($val)) {
        [void]$set.Add($val)
    }
}

function Normalize-RelPath([string]$rel) {
    return ($rel -replace '/', '\').TrimStart('\')
}

function Track-CreatedDirs([string]$targetFile, [string]$baseDir, [System.Collections.Generic.HashSet[string]]$createdDirs) {
    $baseFull = $baseDir.TrimEnd('\', '/') + '\'
    $dir = Split-Path -Parent $targetFile
    while ($dir -and $dir.Length -gt $baseDir.Length -and $dir.StartsWith($baseFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        if (-not (Test-Path -LiteralPath $dir)) {
            $rel = Normalize-RelPath ($dir.Substring($baseFull.Length))
            Add-Unique $createdDirs $rel
            $dir = Split-Path -Parent $dir
        } else {
            break
        }
    }
}

function Backup-IfReplaced(
    [string]$dstDir,
    [string]$rel,
    [string]$backupRoot,
    [System.Collections.Generic.HashSet[string]]$addedFiles,
    [System.Collections.Generic.HashSet[string]]$replacedFiles
) {
    $relNorm = Normalize-RelPath $rel
    $target = Join-Path $dstDir $relNorm
    if (Test-Path -LiteralPath $target -PathType Leaf) {
        # Only back up if this file wasn't originally added by our mod
        # and hasn't already been backed up in a previous install
        if (-not $addedFiles.Contains($relNorm)) {
            $backupPath = Join-Path $backupRoot $relNorm
            if (-not (Test-Path -LiteralPath $backupPath)) {
                $backupDir = Split-Path -Parent $backupPath
                if (-not (Test-Path -LiteralPath $backupDir)) {
                    New-Item -ItemType Directory -Force -Path $backupDir | Out-Null
                }
                Copy-Item -LiteralPath $target -Destination $backupPath -Force
            }
            Add-Unique $replacedFiles $relNorm
        }
    } else {
        Add-Unique $addedFiles $relNorm
    }
}

function Load-ExistingManifest([string]$manifestPath) {
    if (Test-Path -LiteralPath $manifestPath) {
        try {
            return (Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json)
        } catch {
            return $null
        }
    }
    return $null
}

function Save-Manifest([string]$manifestPath, [hashtable]$data) {
    $dir = Split-Path -Parent $manifestPath
    if (-not (Test-Path -LiteralPath $dir)) {
        New-Item -ItemType Directory -Force -Path $dir | Out-Null
    }
    $json = $data | ConvertTo-Json -Depth 6
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    [IO.File]::WriteAllText($manifestPath, $json, $utf8NoBom)
}

function Copy-ModFilesToHalfLife(
    [string]$srcDir,
    [string]$dstDir,
    [string]$backupRoot,
    [System.Collections.Generic.HashSet[string]]$addedFiles,
    [System.Collections.Generic.HashSet[string]]$replacedFiles,
    [System.Collections.Generic.HashSet[string]]$createdDirs
) {
    Write-Host ""
    Write-Host (Msg "Copying mod files to: $dstDir" "Копирование файлов мода в: $dstDir") -ForegroundColor Cyan
    Write-Host (Msg "(Steam files & personal configs are preserved; replaced files are backed up for clean uninstall.)" "(Файлы Steam и личные конфиги защищены; заменяемые файлы сохраняются в резервную копию для чистого удаления.)")
    Write-Host ""

    # Never overwrite these relative paths when they already exist at destination
    $preserveIfExists = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($rel in @(
        "cstrike\config.cfg",
        "cstrike\userconfig.cfg",
        "cstrike\csdm_user.cfg",
        "cstrike\cl_dlls\client_orig.dll",
        "cstrike\cl_dlls\client.dll",
        "server_ip.txt",
        "cstrike\metahook\configs\master_menu.ini",
        "cstrike\metahook\configs\world_mod.ini",
        "cstrike\metahook\configs\map_menu.ini",
        "cstrike\crosshair.cfg",
        "cstrike\spec_xray.cfg",
        "cstrike\addons\amxmodx\configs\bot_ai.cfg",
        "cstrike\addons\amxmodx\configs\mode_timelimits.cfg"
    )) {
        [void]$preserveIfExists.Add($rel)
    }

    # Never copy these root files over Steam's HL25 binaries
    $neverOverwriteRoot = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($name in @("hl.exe", "hw.dll", "steam_api.dll", "cs16-assets-v1.zip")) {
        [void]$neverOverwriteRoot.Add($name)
    }

    $srcRoot = $srcDir.TrimEnd('\', '/') + '\'
    $allFiles = Get-ChildItem -LiteralPath $srcDir -Recurse -File -Force -ErrorAction Stop
    $total = $allFiles.Count
    $copied = 0
    $skipped = 0
    $i = 0

    foreach ($file in $allFiles) {
        $i++
        $rel = Normalize-RelPath ($file.FullName.Substring($srcRoot.Length))

        # Skip git metadata, uninstall state, and local junction targets if accidentally present
        if ($rel -like ".git\*" -or $rel -eq ".git") { $skipped++; continue }
        if ($rel -like "$ManifestDirName\*" -or $rel -eq $ManifestDirName) { $skipped++; continue }
        if ($neverOverwriteRoot.Contains($rel)) { $skipped++; continue }

        $target = Join-Path $dstDir $rel
        if ($preserveIfExists.Contains($rel) -and (Test-Path -LiteralPath $target)) {
            $skipped++
            continue
        }

        Track-CreatedDirs -targetFile $target -baseDir $dstDir -createdDirs $createdDirs
        Backup-IfReplaced -dstDir $dstDir -rel $rel -backupRoot $backupRoot -addedFiles $addedFiles -replacedFiles $replacedFiles

        $targetDir = Split-Path -Parent $target
        if (-not (Test-Path -LiteralPath $targetDir)) {
            New-Item -ItemType Directory -Force -Path $targetDir | Out-Null
        }
        Copy-Item -LiteralPath $file.FullName -Destination $target -Force
        $copied++

        if (($i % 250) -eq 0 -or $i -eq $total) {
            Write-Host ("  -> {0}: {1}/{2}" -f (Msg "Progress" "Прогресс"), $i, $total)
        }
    }

    Write-Host ("  -> " + (Msg "Copied $copied files ($skipped preserved/skipped)." "Скопировано файлов: $copied (сохранено/пропущено: $skipped).")) -ForegroundColor Green
}

function Extract-ZipTracked(
    [string]$zipFile,
    [string]$dstDir,
    [string]$backupRoot,
    [System.Collections.Generic.HashSet[string]]$addedFiles,
    [System.Collections.Generic.HashSet[string]]$replacedFiles,
    [System.Collections.Generic.HashSet[string]]$createdDirs
) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [System.IO.Compression.ZipFile]::OpenRead($zipFile)
    try {
        $total = $zip.Entries.Count
        $i = 0
        foreach ($entry in $zip.Entries) {
            $i++
            if ([string]::IsNullOrEmpty($entry.Name)) { continue }
            $rel = Normalize-RelPath $entry.FullName
            if ($rel -in @("hl.exe", "hw.dll", "steam_api.dll")) { continue }

            $target = Join-Path $dstDir $rel
            Track-CreatedDirs -targetFile $target -baseDir $dstDir -createdDirs $createdDirs
            Backup-IfReplaced -dstDir $dstDir -rel $rel -backupRoot $backupRoot -addedFiles $addedFiles -replacedFiles $replacedFiles

            $targetDir = Split-Path -Parent $target
            if (-not (Test-Path -LiteralPath $targetDir)) {
                New-Item -ItemType Directory -Force -Path $targetDir | Out-Null
            }
            [System.IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $target, $true)
            if (($i % 250) -eq 0 -or $i -eq $total) {
                Write-Host ("  -> {0}: {1}/{2}" -f (Msg "Extracting" "Распаковка"), $i, $total)
            }
        }
    } finally {
        $zip.Dispose()
    }
}

function Get-InstalledSizeKB([string]$hlDir, [System.Collections.Generic.HashSet[string]]$addedFiles, [System.Collections.Generic.HashSet[string]]$replacedFiles) {
    $totalBytes = [int64]0
    $seen = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($rel in $addedFiles) {
        if ($seen.Add($rel)) {
            $p = Join-Path $hlDir $rel
            if (Test-Path -LiteralPath $p -PathType Leaf) {
                try { $totalBytes += (Get-Item -LiteralPath $p -Force).Length } catch {}
            }
        }
    }
    foreach ($rel in $replacedFiles) {
        if ($seen.Add($rel)) {
            $p = Join-Path $hlDir $rel
            if (Test-Path -LiteralPath $p -PathType Leaf) {
                try { $totalBytes += (Get-Item -LiteralPath $p -Force).Length } catch {}
            }
        }
    }
    $kb = [int][math]::Ceiling($totalBytes / 1024.0)
    if ($kb -lt 1) { $kb = 1024 }
    return $kb
}

# 1. Locate Half-Life folder (explicit -TargetDir, in-place, or auto-detect Steam folder)
$inPlace = Test-Path -LiteralPath (Join-Path $scriptDir "hl.exe")
$hlDir = $scriptDir

if (-not [string]::IsNullOrWhiteSpace($TargetDir)) {
    $hlDir = $TargetDir.Trim().Trim('"').TrimEnd('\', '/')
    $inPlace = ($hlDir -ieq $scriptDir)
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hl.exe"))) {
        Write-Host (Msg "[ERROR] hl.exe was not found in '$hlDir'." "[ОШИБКА] Файл hl.exe не найден в '$hlDir'.") -ForegroundColor Red
        if (-not $NoPause) { Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода") }
        exit 1
    }
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hw.dll"))) {
        Write-Host (Msg "[ERROR] hw.dll not found! Make sure Steam CS 1.6 (default HL25 version, NOT steam_legacy) is installed." "[ОШИБКА] Файл hw.dll не найден! Убедитесь, что установлена обычная версия Steam CS 1.6 (НЕ steam_legacy).") -ForegroundColor Red
        if (-not $NoPause) { Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода") }
        exit 1
    }
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "cstrike"))) {
        Write-Host (Msg "[ERROR] cstrike folder not found! Launch Counter-Strike 1.6 once via Steam first." "[ОШИБКА] Папка cstrike не найдена! Сначала один раз запустите Counter-Strike 1.6 через Steam.") -ForegroundColor Red
        if (-not $NoPause) { Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода") }
        exit 1
    }
} elseif (-not $inPlace) {
    if ($NoPause) {
        Write-Host (Msg "[ERROR] Run install_windows.bat from the Half-Life root directory (next to hl.exe)!" "[ОШИБКА] Запустите install_windows.bat из корневой папки Half-Life (рядом с hl.exe)!") -ForegroundColor Red
        exit 1
    }

    Write-Host (Msg "Searching for your Steam Counter-Strike 1.6 folder..." "Поиск установленной Counter-Strike 1.6 в Steam...")
    $detected = Find-SteamHalfLife

    if ($detected) {
        Write-Host ""
        Write-Host (Msg "Found Steam Counter-Strike 1.6 here:" "Найдена Counter-Strike 1.6 в Steam:") -ForegroundColor Green
        Write-Host "  $detected" -ForegroundColor White
        Write-Host ""
        $choice = Read-Host (Msg "Install here? [Y = Yes (default), B = Browse other folder, N = Exit]" "Установить сюда? [Y = Да (по умолчанию), B = Выбрать другую папку, N = Выход]")
        if ($choice -match '^[NnНн]') {
            exit 0
        } elseif ($choice -match '^[BbИи]') {
            $hlDir = Select-HalfLifeFolder
        } else {
            $hlDir = $detected
        }
    } else {
        Write-Host (Msg "Could not auto-detect Steam Counter-Strike 1.6." "Не удалось автоматически найти Steam Counter-Strike 1.6.") -ForegroundColor Yellow
        $hlDir = Select-HalfLifeFolder
    }

    if ([string]::IsNullOrWhiteSpace($hlDir)) {
        Write-Host (Msg "Cancelled." "Отменено.") -ForegroundColor Yellow
        Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода")
        exit 0
    }
    $hlDir = $hlDir.TrimEnd('\', '/')

    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hl.exe"))) {
        Write-Host (Msg "[ERROR] hl.exe was not found in '$hlDir'." "[ОШИБКА] Файл hl.exe не найден в '$hlDir'.") -ForegroundColor Red
        Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода")
        exit 1
    }
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hw.dll"))) {
        Write-Host (Msg "[ERROR] hw.dll not found! Make sure Steam CS 1.6 (default HL25 version, NOT steam_legacy) is installed." "[ОШИБКА] Файл hw.dll не найден! Убедитесь, что установлена обычная версия Steam CS 1.6 (НЕ steam_legacy).") -ForegroundColor Red
        Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода")
        exit 1
    }
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "cstrike"))) {
        Write-Host (Msg "[ERROR] cstrike folder not found! Launch Counter-Strike 1.6 once via Steam first." "[ОШИБКА] Папка cstrike не найдена! Сначала один раз запустите Counter-Strike 1.6 через Steam.") -ForegroundColor Red
        Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода")
        exit 1
    }
} else {
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hw.dll"))) {
        Write-Host (Msg "[ERROR] hw.dll not found! Make sure Steam CS 1.6 (default HL25 version, NOT steam_legacy) is installed." "[ОШИБКА] Файл hw.dll не найден! Убедитесь, что установлена обычная версия Steam CS 1.6 (НЕ steam_legacy).") -ForegroundColor Red
        if (-not $NoPause) { Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода") }
        exit 1
    }
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "cstrike"))) {
        Write-Host (Msg "[ERROR] cstrike directory not found!" "[ОШИБКА] Папка cstrike не найдена!") -ForegroundColor Red
        if (-not $NoPause) { Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода") }
        exit 1
    }
}

# Check if game or server is currently running from this Half-Life folder
$hlPrefix = $hlDir.TrimEnd('\', '/') + '\'
$running = @(Get-Process -Name "hl", "metahook", "hlds" -ErrorAction SilentlyContinue | Where-Object {
    $procPath = $null
    try { $procPath = $_.Path } catch {}
    if ([string]::IsNullOrWhiteSpace($procPath)) { return $true }
    return $procPath.StartsWith($hlPrefix, [System.StringComparison]::OrdinalIgnoreCase)
})
if ($running.Count -gt 0) {
    Write-Host (Msg "[ERROR] Please close Counter-Strike 1.6 (and hlds.exe) before installing!" "[ОШИБКА] Пожалуйста, закройте Counter-Strike 1.6 (и hlds.exe) перед установкой!") -ForegroundColor Red
    if (-not $NoPause) { Read-Host (Msg "Press Enter to exit" "Нажмите Enter для выхода") }
    exit 1
}

# Initialize/load uninstall manifest state
$manifestDir = Join-Path $hlDir $ManifestDirName
$backupRoot = Join-Path $manifestDir "backup"
$manifestPath = Join-Path $manifestDir "manifest.json"
$existing = Load-ExistingManifest $manifestPath

$addedFiles = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$replacedFiles = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$createdDirs = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$junctionsList = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$shortcutsList = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$clientOrigCreatedByMod = $false
$hadInPlaceInstall = $inPlace
$csldrInstalled = $false

if ($existing) {
    if ($existing.added_files) { foreach ($f in $existing.added_files) { Add-Unique $addedFiles (Normalize-RelPath $f) } }
    if ($existing.replaced_files) { foreach ($f in $existing.replaced_files) { Add-Unique $replacedFiles (Normalize-RelPath $f) } }
    if ($existing.created_dirs) { foreach ($d in $existing.created_dirs) { Add-Unique $createdDirs (Normalize-RelPath $d) } }
    if ($existing.junctions) { foreach ($j in $existing.junctions) { Add-Unique $junctionsList (Normalize-RelPath $j) } }
    if ($existing.shortcuts) { foreach ($s in $existing.shortcuts) { Add-Unique $shortcutsList $s } }
    if ($existing.client_orig_created_by_mod) { $clientOrigCreatedByMod = $true }
    if ($null -ne $existing.in_place) { $hadInPlaceInstall = ([bool]$existing.in_place) -and $inPlace }
    if ($existing.csldr_installed) { $csldrInstalled = $true }
    Write-Host ""
    Write-Host (Msg "Existing installation detected — updating while preserving original Steam backups." "Обнаружена предыдущая установка — обновляем с сохранением оригинальных бэкапов Steam.") -ForegroundColor Yellow
}

if (-not $inPlace) {
    Copy-ModFilesToHalfLife -srcDir $scriptDir -dstDir $hlDir -backupRoot $backupRoot -addedFiles $addedFiles -replacedFiles $replacedFiles -createdDirs $createdDirs
}

Write-Host ""
Write-Host (Msg "Configuring game in: $hlDir" "Настройка игры в: $hlDir") -ForegroundColor Cyan

# 2. Safe CSLDR client.dll installation (backup Valve client.dll -> client_orig.dll)
Write-Host (Msg "[1/6] Checking and installing CSLDR (studio_fastpath)..." "[1/6] Проверка и установка CSLDR (studio_fastpath)...")
$csldrSrc = Join-Path $hlDir "extras\csldr\client.dll"
$curClient = Join-Path $hlDir "cstrike\cl_dlls\client.dll"
$origClient = Join-Path $hlDir "cstrike\cl_dlls\client_orig.dll"

if (Test-Path -LiteralPath $csldrSrc) {
    if (Test-Path -LiteralPath $curClient) {
        $bytes = [IO.File]::ReadAllBytes($curClient)
        $txt = [Text.Encoding]::ASCII.GetString($bytes)
        if (-not $txt.Contains("csldr")) {
            Write-Host (Msg "  -> Backing up original Valve client.dll to client_orig.dll..." "  -> Резервная копия оригинального client.dll -> client_orig.dll...")
            if (-not (Test-Path -LiteralPath $origClient)) {
                $clientOrigCreatedByMod = $true
            }
            Copy-Item -LiteralPath $curClient -Destination $origClient -Force
        }
    }
    if (Test-Path -LiteralPath $origClient) {
        Copy-Item -LiteralPath $csldrSrc -Destination $curClient -Force
        $csldrInstalled = $true
        Write-Host (Msg "  -> CSLDR installed (client_orig.dll preserved)." "  -> CSLDR установлен (client_orig.dll сохранён).") -ForegroundColor Green
    } else {
        Write-Warning (Msg "  -> client_orig.dll not found; skipped CSLDR install to keep client safe." "  -> client_orig.dll не найден; установка CSLDR пропущена ради безопасности.")
    }
} else {
    Write-Host (Msg "  -> extras\csldr\client.dll not present, skipping." "  -> extras\csldr\client.dll отсутствует, пропуск.")
}

# 3. Check / download / extract heavy asset pack (only needed if not using the Full Release zip)
Write-Host (Msg "[2/6] Checking maps, skins & sound assets..." "[2/6] Проверка карт, скинов и звуков...")
$skinsDir = Join-Path $hlDir "cstrike\models\custom_skins"
$zipPath = Join-Path $hlDir "cs16-assets-v1.zip"
$scriptZip = Join-Path $scriptDir "cs16-assets-v1.zip"
if ((-not (Test-Path -LiteralPath $zipPath)) -and (Test-Path -LiteralPath $scriptZip)) {
    $zipPath = $scriptZip
}

if (-not (Test-Path -LiteralPath $skinsDir)) {
    if (-not (Test-Path -LiteralPath $zipPath)) {
        $assetUrl = "https://github.com/prettyotchim/cs16-metahook-project/releases/download/v1.0.0/cs16-assets-v1.zip"
        if (Get-Command gh -ErrorAction SilentlyContinue) {
            Write-Host (Msg "  -> Downloading cs16-assets-v1.zip from GitHub Releases via gh..." "  -> Скачивание cs16-assets-v1.zip из GitHub Releases через gh...")
            & gh release download v1.0.0 -R prettyotchim/cs16-metahook-project -p "cs16-assets-v1.zip" --dir $hlDir --clobber
        }
        if (-not (Test-Path -LiteralPath $zipPath)) {
            Write-Host (Msg "  -> Downloading cs16-assets-v1.zip directly from GitHub Releases..." "  -> Скачивание cs16-assets-v1.zip напрямую из GitHub Releases...")
            if (Get-Command curl.exe -ErrorAction SilentlyContinue) {
                & curl.exe -fL --progress-bar -o $zipPath $assetUrl
            } else {
                Invoke-WebRequest -Uri $assetUrl -OutFile $zipPath -UseBasicParsing
            }
        }
    }
    if (Test-Path -LiteralPath $zipPath) {
        Write-Host (Msg "  -> Extracting cs16-assets-v1.zip..." "  -> Распаковка cs16-assets-v1.zip...")
        Extract-ZipTracked -zipFile $zipPath -dstDir $hlDir -backupRoot $backupRoot -addedFiles $addedFiles -replacedFiles $replacedFiles -createdDirs $createdDirs
        Write-Host (Msg "  -> Asset pack extracted." "  -> Пакет ассетов распакован.") -ForegroundColor Green
    } else {
        Write-Warning (Msg "  -> Asset pack download failed. Download the full release zip from:" "  -> Не удалось скачать пакет ассетов. Скачайте полный архив релиза:")
        Write-Warning "     $RepoUrl/releases/latest"
    }
} else {
    Write-Host (Msg "  -> Assets already installed." "  -> Ассеты уже установлены.") -ForegroundColor Green
}

# 4. Create NTFS junctions for local dual-process ReHLDS
Write-Host (Msg "[3/6] Configuring local ReHLDS server links..." "[3/6] Настройка локального сервера ReHLDS...")
$srvDir = Join-Path $hlDir "rehlds_server"
if (Test-Path -LiteralPath $srvDir) {
    $jCstrike = Join-Path $srvDir "cstrike"
    $jValve = Join-Path $srvDir "valve"
    $tCstrike = Join-Path $hlDir "cstrike"
    $tValve = Join-Path $hlDir "valve"
    if (-not (Test-Path -LiteralPath $jCstrike)) {
        cmd /c mklink /J "`"$jCstrike`"" "`"$tCstrike`"" | Out-Null
        Add-Unique $junctionsList "rehlds_server\cstrike"
    } else {
        $item = Get-Item -LiteralPath $jCstrike -Force -ErrorAction SilentlyContinue
        if ($item -and ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            Add-Unique $junctionsList "rehlds_server\cstrike"
        }
    }
    if (-not (Test-Path -LiteralPath $jValve) -and (Test-Path -LiteralPath $tValve)) {
        cmd /c mklink /J "`"$jValve`"" "`"$tValve`"" | Out-Null
        Add-Unique $junctionsList "rehlds_server\valve"
    } elseif (Test-Path -LiteralPath $jValve) {
        $item = Get-Item -LiteralPath $jValve -Force -ErrorAction SilentlyContinue
        if ($item -and ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            Add-Unique $junctionsList "rehlds_server\valve"
        }
    }
    $srvAppId = Join-Path $srvDir "steam_appid.txt"
    if (-not (Test-Path -LiteralPath $srvAppId)) {
        [IO.File]::WriteAllText($srvAppId, "10")
        Add-Unique $addedFiles "rehlds_server\steam_appid.txt"
    }
    Write-Host (Msg "  -> rehlds_server ready." "  -> rehlds_server готов.") -ForegroundColor Green
} else {
    Write-Warning (Msg "  -> rehlds_server directory not found." "  -> Папка rehlds_server не найдена.")
}

# 5. Default server_ip.txt if absent
Write-Host (Msg "[4/6] Checking server_ip.txt..." "[4/6] Проверка server_ip.txt...")
$ipFile = Join-Path $hlDir "server_ip.txt"
$ipEx = Join-Path $hlDir "server_ip.example.txt"
if (-not (Test-Path -LiteralPath $ipFile)) {
    if (Test-Path -LiteralPath $ipEx) {
        Copy-Item -LiteralPath $ipEx -Destination $ipFile -Force
    } else {
        [IO.File]::WriteAllText($ipFile, "127.0.0.1:27016`r`n")
    }
    Add-Unique $addedFiles "server_ip.txt"
    Write-Host (Msg "  -> Created server_ip.txt (127.0.0.1:27016)." "  -> Создан server_ip.txt (127.0.0.1:27016).") -ForegroundColor Green
} else {
    Write-Host (Msg "  -> server_ip.txt already exists." "  -> server_ip.txt уже существует.")
}

# 6. Strip NTFS Zone.Identifier (MOTW) from binaries and scripts
Write-Host (Msg "[5/6] Unblocking downloaded binaries & scripts (Unblock-File)..." "[5/6] Снятие блокировки Windows со скачанных файлов (Unblock-File)...")
Get-ChildItem -LiteralPath $hlDir -File -ErrorAction SilentlyContinue |
    Where-Object { $_.Extension -in ".dll", ".exe", ".bat", ".vbs", ".ps1" } |
    Unblock-File -ErrorAction SilentlyContinue
foreach ($sub in @("cstrike\cl_dlls", "cstrike\dlls", "cstrike\metahook", "cstrike\addons", "rehlds_server")) {
    $sp = Join-Path $hlDir $sub
    if (Test-Path -LiteralPath $sp) {
        Get-ChildItem -LiteralPath $sp -Recurse -File -ErrorAction SilentlyContinue |
            Where-Object { $_.Extension -in ".dll", ".exe" } |
            Unblock-File -ErrorAction SilentlyContinue
    }
}

# 7. Shortcuts (Desktop + Start Menu) and Windows Apps Uninstall entry
Write-Host (Msg "[6/6] Creating shortcuts & uninstall entry..." "[6/6] Создание ярлыков и записи удаления в Windows...")

$vbsPath = Join-Path $hlDir "run_game.vbs"
$batLauncherPath = Join-Path $hlDir "start_game.bat"
$uninstallBatPath = Join-Path $hlDir "uninstall_windows.bat"
$uninstallPs1Path = Join-Path $hlDir "uninstall_windows.ps1"
$icoPath = Join-Path $hlDir "metahook.exe"

$startMenuDir = Join-Path ([Environment]::GetFolderPath("Programs")) $StartMenuFolderName
$createdDesktopShortcut = $null
$createdStartMenu = $false
$registeredInApps = $false

$doShortcuts = (-not $NoShortcuts)
if ($doShortcuts) {
    $createDesktop = $true
    if (-not $NoPause) {
        Write-Host ""
        $mkShortcut = Read-Host (Msg "Create Desktop shortcut & Start Menu folder (Play / Join Friend / Uninstall)? [Y = Yes (default), N = Start Menu only]" "Создать ярлык на рабочем столе и папку в меню Пуск (Играть / К другу / Удалить)? [Y = Да (по умолчанию), N = Только в Пуске]")
        if ($mkShortcut -match '^[NnНн]') {
            $createDesktop = $false
        }
    }

    try {
        $wsh = New-Object -ComObject WScript.Shell

        # Desktop shortcut
        if ($createDesktop -and (Test-Path -LiteralPath $vbsPath)) {
            $desktop = [Environment]::GetFolderPath("Desktop")
            $lnkPath = Join-Path $desktop $DesktopShortcutName
            $sc = $wsh.CreateShortcut($lnkPath)
            $sc.TargetPath = "wscript.exe"
            $sc.Arguments = "`"$vbsPath`""
            $sc.WorkingDirectory = $hlDir
            if (Test-Path -LiteralPath $icoPath) { $sc.IconLocation = "$icoPath,0" }
            $sc.Description = Msg "Launch CS 1.6 MetaHook (Solo with bots)" "Запустить CS 1.6 MetaHook (соло с ботами)"
            $sc.Save()
            Add-Unique $shortcutsList $lnkPath
            $createdDesktopShortcut = $lnkPath
            Write-Host (Msg "  -> Desktop shortcut created: $lnkPath" "  -> Ярлык на рабочем столе создан: $lnkPath") -ForegroundColor Green
        }

        # Start Menu folder (Play, Join Friend / Launcher, Uninstall)
        if (-not (Test-Path -LiteralPath $startMenuDir)) {
            New-Item -ItemType Directory -Force -Path $startMenuDir | Out-Null
        }

        if (Test-Path -LiteralPath $vbsPath) {
            $playName = Msg "CS 1.6 MetaHook (Play).lnk" "CS 1.6 MetaHook (Играть).lnk"
            $playLnk = Join-Path $startMenuDir $playName
            $sc = $wsh.CreateShortcut($playLnk)
            $sc.TargetPath = "wscript.exe"
            $sc.Arguments = "`"$vbsPath`""
            $sc.WorkingDirectory = $hlDir
            if (Test-Path -LiteralPath $icoPath) { $sc.IconLocation = "$icoPath,0" }
            $sc.Description = Msg "Play CS 1.6 MetaHook solo with bots" "Играть в CS 1.6 MetaHook соло с ботами"
            $sc.Save()
            Add-Unique $shortcutsList $playLnk
        }

        if (Test-Path -LiteralPath $batLauncherPath) {
            $joinName = Msg "CS 1.6 MetaHook (Join Friend).lnk" "CS 1.6 MetaHook (Лаунчер и к другу).lnk"
            $joinLnk = Join-Path $startMenuDir $joinName
            $sc = $wsh.CreateShortcut($joinLnk)
            $sc.TargetPath = $batLauncherPath
            $sc.WorkingDirectory = $hlDir
            if (Test-Path -LiteralPath $icoPath) { $sc.IconLocation = "$icoPath,0" }
            $sc.Description = Msg "Open launcher / connect to a friend's server" "Открыть лаунчер / подключиться к серверу друга"
            $sc.Save()
            Add-Unique $shortcutsList $joinLnk
        }

        if (Test-Path -LiteralPath $uninstallBatPath) {
            $unName = Msg "Uninstall CS 1.6 MetaHook.lnk" "Удалить CS 1.6 MetaHook.lnk"
            $unLnk = Join-Path $startMenuDir $unName
            $sc = $wsh.CreateShortcut($unLnk)
            $sc.TargetPath = $uninstallBatPath
            $sc.WorkingDirectory = $hlDir
            $sc.IconLocation = "$env:SystemRoot\System32\shell32.dll,31"
            $sc.Description = Msg "Cleanly uninstall CS 1.6 MetaHook Mod" "Полностью удалить мод CS 1.6 MetaHook"
            $sc.Save()
            Add-Unique $shortcutsList $unLnk
        }

        $createdStartMenu = $true
        Write-Host (Msg "  -> Start Menu folder created: $startMenuDir" "  -> Папка в меню Пуск создана: $startMenuDir") -ForegroundColor Green
    } catch {
        Write-Warning (Msg "  -> Could not create shortcuts: $_" "  -> Не удалось создать ярлыки: $_")
    }
} else {
    Write-Host (Msg "  -> Shortcuts skipped (-NoShortcuts)." "  -> Создание ярлыков пропущено (-NoShortcuts).")
}

# Register in Windows Installed Apps (per-user HKCU, no admin needed, no custom exe)
if ((-not $NoRegistry) -and (Test-Path -LiteralPath $uninstallPs1Path)) {
    try {
        if (-not (Test-Path -LiteralPath $RegistryKeyPath)) {
            New-Item -Path $RegistryKeyPath -Force | Out-Null
        }
        $sizeKB = Get-InstalledSizeKB -hlDir $hlDir -addedFiles $addedFiles -replacedFiles $replacedFiles
        Set-ItemProperty -Path $RegistryKeyPath -Name "DisplayName" -Value $AppDisplayName -Type String
        Set-ItemProperty -Path $RegistryKeyPath -Name "DisplayVersion" -Value $ModVersion -Type String
        Set-ItemProperty -Path $RegistryKeyPath -Name "Publisher" -Value "cs16-metahook-project" -Type String
        Set-ItemProperty -Path $RegistryKeyPath -Name "InstallLocation" -Value $hlDir -Type String
        if (Test-Path -LiteralPath $icoPath) {
            Set-ItemProperty -Path $RegistryKeyPath -Name "DisplayIcon" -Value "$icoPath,0" -Type String
        }
        Set-ItemProperty -Path $RegistryKeyPath -Name "UninstallString" -Value "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$uninstallPs1Path`"" -Type String
        Set-ItemProperty -Path $RegistryKeyPath -Name "QuietUninstallString" -Value "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$uninstallPs1Path`" -Silent" -Type String
        Set-ItemProperty -Path $RegistryKeyPath -Name "URLInfoAbout" -Value $RepoUrl -Type String
        Set-ItemProperty -Path $RegistryKeyPath -Name "NoModify" -Value 1 -Type DWord
        Set-ItemProperty -Path $RegistryKeyPath -Name "NoRepair" -Value 1 -Type DWord
        Set-ItemProperty -Path $RegistryKeyPath -Name "EstimatedSize" -Value $sizeKB -Type DWord
        $registeredInApps = $true
        Write-Host (Msg "  -> Registered in Windows Settings -> Apps -> Installed apps." "  -> Добавлено в Windows: Параметры -> Приложения -> Установленные приложения.") -ForegroundColor Green
    } catch {
        Write-Warning (Msg "  -> Could not register uninstall entry: $_" "  -> Не удалось добавить запись в «Приложения»: $_")
    }
}

# Save manifest.json so uninstall knows exactly what to remove/restore
$manifestData = @{
    schema_version             = 1
    app_name                   = $AppDisplayName
    version                    = $ModVersion
    installed_at               = (Get-Date).ToUniversalTime().ToString("o")
    install_dir                = $hlDir
    in_place                   = $hadInPlaceInstall
    added_files                = @($addedFiles | Sort-Object)
    replaced_files             = @($replacedFiles | Sort-Object)
    created_dirs               = @($createdDirs | Sort-Object)
    junctions                  = @($junctionsList | Sort-Object)
    shortcuts                  = @($shortcutsList | Sort-Object)
    start_menu_dir             = if ($createdStartMenu) { $startMenuDir } elseif ($existing -and $existing.start_menu_dir) { [string]$existing.start_menu_dir } else { "" }
    registry_key               = if ($registeredInApps) { $RegistryKeyPath } elseif ($existing -and $existing.registry_key) { [string]$existing.registry_key } else { "" }
    csldr_installed            = $csldrInstalled
    client_orig_created_by_mod = $clientOrigCreatedByMod
}
Save-Manifest -manifestPath $manifestPath -data $manifestData

Write-Host ""
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host (Msg "  DONE! CS 1.6 MetaHook v$ModVersion is ready to play." "  ГОТОВО! CS 1.6 MetaHook v$ModVersion установлен.") -ForegroundColor Green
Write-Host "----------------------------------------------------------------" -ForegroundColor Cyan
Write-Host (Msg "  Play solo with bots : " "  Играть с ботами     : ") -NoNewline
Write-Host (Msg "Desktop icon 'CS 1.6 MetaHook' (or Start Menu)" "Ярлык 'CS 1.6 MetaHook' на рабочем столе (или в Пуске)") -ForegroundColor White
Write-Host (Msg "  Join a friend       : " "  К серверу друга     : ") -NoNewline
Write-Host (Msg "Start Menu -> CS 1.6 MetaHook -> Join Friend" "Пуск -> CS 1.6 MetaHook -> Лаунчер и к другу") -ForegroundColor White
Write-Host (Msg "  In-game mod menu    : " "  Меню в игре         : ") -NoNewline
Write-Host (Msg "Press 'L'" "Клавиша 'L'") -ForegroundColor White
Write-Host (Msg "  How to uninstall    : " "  Как удалить мод     : ") -NoNewline
Write-Host (Msg "Settings -> Apps -> CS 1.6 MetaHook Mod" "Параметры -> Приложения -> CS 1.6 MetaHook Mod") -ForegroundColor Yellow
Write-Host (Msg "                        or Start Menu -> CS 1.6 MetaHook -> Uninstall" "                        или Пуск -> CS 1.6 MetaHook -> Удалить") -ForegroundColor Yellow
if (-not $inPlace) {
    Write-Host ""
    Write-Host (Msg "  Tip: You can now safely delete this downloaded archive folder!" "  Совет: скачанную папку с архивом теперь можно спокойно удалить!") -ForegroundColor Gray
}
Write-Host "================================================================" -ForegroundColor Cyan

if (-not $NoPause) {
    Write-Host ""
    $launch = Read-Host (Msg "Launch the game now? [Y = Yes, Enter = Exit]" "Запустить игру прямо сейчас? [Y = Да, Enter = Выход]")
    if ($launch -match '^[YyДд]') {
        if (Test-Path -LiteralPath $vbsPath) {
            Start-Process -FilePath "wscript.exe" -ArgumentList "`"$vbsPath`"" -WorkingDirectory $hlDir
        }
    }
}
exit 0
