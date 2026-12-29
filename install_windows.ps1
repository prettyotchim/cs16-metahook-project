param(
    [switch]$NoPause
)

$ErrorActionPreference = "Stop"
$scriptDir = $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($scriptDir)) {
    $scriptDir = (Get-Location).Path
}
$scriptDir = $scriptDir.TrimEnd('\', '/')

Write-Host "================================================================" -ForegroundColor Cyan
Write-Host "   Counter-Strike 1.6 MetaHook - Easy Installer (Windows)" -ForegroundColor Cyan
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
        $dlg.Description = "Select your Steam Half-Life folder (the one containing hl.exe)"
        $dlg.ShowNewFolderButton = $false
        if ($dlg.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
            return $dlg.SelectedPath
        }
    } catch {}
    $typed = Read-Host "Paste full path to your Half-Life folder (or leave empty to exit)"
    return ($typed.Trim().Trim('"'))
}

function Copy-ModFilesToHalfLife([string]$srcDir, [string]$dstDir) {
    Write-Host ""
    Write-Host "Copying mod files to: $dstDir" -ForegroundColor Cyan
    Write-Host "(Existing Steam files and personal configs are kept safe.)"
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
        $rel = $file.FullName.Substring($srcRoot.Length)

        # Skip git metadata and local vault/log folders if accidentally present
        if ($rel -like ".git\*" -or $rel -eq ".git") { $skipped++; continue }
        if ($neverOverwriteRoot.Contains($rel)) { $skipped++; continue }

        $target = Join-Path $dstDir $rel
        if ($preserveIfExists.Contains($rel) -and (Test-Path -LiteralPath $target)) {
            $skipped++
            continue
        }

        $targetDir = Split-Path -Parent $target
        if (-not (Test-Path -LiteralPath $targetDir)) {
            New-Item -ItemType Directory -Force -Path $targetDir | Out-Null
        }
        Copy-Item -LiteralPath $file.FullName -Destination $target -Force
        $copied++

        if (($i % 250) -eq 0 -or $i -eq $total) {
            Write-Host ("  -> Progress: {0}/{1} files..." -f $i, $total)
        }
    }

    Write-Host ("  -> Copied {0} files ({1} preserved/skipped)." -f $copied, $skipped) -ForegroundColor Green
}

# 1. Locate Half-Life folder (in-place or auto-detect Steam folder)
$inPlace = Test-Path -LiteralPath (Join-Path $scriptDir "hl.exe")
$hlDir = $scriptDir

if (-not $inPlace) {
    if ($NoPause) {
        Write-Host "[ERROR] Run install_windows.bat from the Half-Life root directory (next to hl.exe)!" -ForegroundColor Red
        exit 1
    }

    Write-Host "This folder does not contain hl.exe - looking for your Steam Half-Life folder..."
    $detected = Find-SteamHalfLife

    if ($detected) {
        Write-Host ""
        Write-Host "Found Steam Counter-Strike 1.6 here:" -ForegroundColor Green
        Write-Host "  $detected" -ForegroundColor White
        Write-Host ""
        $choice = Read-Host "Install here? [Y = Yes (default), B = Browse other folder, N = Exit]"
        if ($choice -match '^[Nn]') {
            exit 0
        } elseif ($choice -match '^[Bb]') {
            $hlDir = Select-HalfLifeFolder
        } else {
            $hlDir = $detected
        }
    } else {
        Write-Host "Could not auto-detect Steam Counter-Strike 1.6." -ForegroundColor Yellow
        $hlDir = Select-HalfLifeFolder
    }

    if ([string]::IsNullOrWhiteSpace($hlDir)) {
        Write-Host "Cancelled." -ForegroundColor Yellow
        Read-Host "Press Enter to exit"
        exit 0
    }
    $hlDir = $hlDir.TrimEnd('\', '/')

    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hl.exe"))) {
        Write-Host "[ERROR] hl.exe was not found in '$hlDir'." -ForegroundColor Red
        Read-Host "Press Enter to exit"
        exit 1
    }
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hw.dll"))) {
        Write-Host "[ERROR] hw.dll not found! Make sure Steam CS 1.6 (default HL25 version, NOT steam_legacy) is installed." -ForegroundColor Red
        Read-Host "Press Enter to exit"
        exit 1
    }
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "cstrike"))) {
        Write-Host "[ERROR] cstrike folder not found! Launch Counter-Strike 1.6 once via Steam first." -ForegroundColor Red
        Read-Host "Press Enter to exit"
        exit 1
    }

    # Warn if game/server is currently running
    $running = Get-Process -Name "hl", "metahook", "hlds" -ErrorAction SilentlyContinue
    if ($running) {
        Write-Host "[ERROR] Please close Counter-Strike 1.6 (and hlds.exe) before installing!" -ForegroundColor Red
        Read-Host "Press Enter to exit"
        exit 1
    }

    Copy-ModFilesToHalfLife -srcDir $scriptDir -dstDir $hlDir
} else {
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hw.dll"))) {
        Write-Host "[ERROR] hw.dll not found! Make sure Steam CS 1.6 (default HL25 version, NOT steam_legacy) is installed." -ForegroundColor Red
        if (-not $NoPause) { Read-Host "Press Enter to exit" }
        exit 1
    }
    if (-not (Test-Path -LiteralPath (Join-Path $hlDir "cstrike"))) {
        Write-Host "[ERROR] cstrike directory not found!" -ForegroundColor Red
        if (-not $NoPause) { Read-Host "Press Enter to exit" }
        exit 1
    }
}

Write-Host ""
Write-Host "Configuring game in: $hlDir" -ForegroundColor Cyan

# 2. Safe CSLDR client.dll installation (backup Valve client.dll -> client_orig.dll)
Write-Host "[1/5] Checking and installing CSLDR (studio_fastpath)..."
$csldrSrc = Join-Path $hlDir "extras\csldr\client.dll"
$curClient = Join-Path $hlDir "cstrike\cl_dlls\client.dll"
$origClient = Join-Path $hlDir "cstrike\cl_dlls\client_orig.dll"

if (Test-Path -LiteralPath $csldrSrc) {
    if (Test-Path -LiteralPath $curClient) {
        $bytes = [IO.File]::ReadAllBytes($curClient)
        $txt = [Text.Encoding]::ASCII.GetString($bytes)
        if (-not $txt.Contains("csldr")) {
            Write-Host "  -> Backing up original Valve client.dll to client_orig.dll..."
            Copy-Item -LiteralPath $curClient -Destination $origClient -Force
        }
    }
    if (Test-Path -LiteralPath $origClient) {
        Copy-Item -LiteralPath $csldrSrc -Destination $curClient -Force
        Write-Host "  -> CSLDR installed (client_orig.dll preserved)." -ForegroundColor Green
    } else {
        Write-Warning "  -> client_orig.dll not found; skipped CSLDR install to keep client safe."
    }
} else {
    Write-Host "  -> extras\csldr\client.dll not present, skipping."
}

# 3. Check / download / extract heavy asset pack (only needed if not using the Full Release zip)
Write-Host "[2/5] Checking maps, skins & sound assets..."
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
            Write-Host "  -> Downloading cs16-assets-v1.zip from GitHub Releases via gh..."
            & gh release download v1.0.0 -R prettyotchim/cs16-metahook-project -p "cs16-assets-v1.zip" --dir $hlDir --clobber
        }
        if (-not (Test-Path -LiteralPath $zipPath)) {
            Write-Host "  -> Downloading cs16-assets-v1.zip directly from GitHub Releases..."
            if (Get-Command curl.exe -ErrorAction SilentlyContinue) {
                & curl.exe -fL --progress-bar -o $zipPath $assetUrl
            } else {
                Invoke-WebRequest -Uri $assetUrl -OutFile $zipPath -UseBasicParsing
            }
        }
    }
    if (Test-Path -LiteralPath $zipPath) {
        Write-Host "  -> Extracting cs16-assets-v1.zip..."
        Expand-Archive -LiteralPath $zipPath -DestinationPath $hlDir -Force
        Write-Host "  -> Asset pack extracted." -ForegroundColor Green
    } else {
        Write-Warning "  -> Asset pack download failed. Download the full release zip from:"
        Write-Warning "     https://github.com/prettyotchim/cs16-metahook-project/releases/latest"
    }
} else {
    Write-Host "  -> Assets already installed." -ForegroundColor Green
}

# 4. Create NTFS junctions for local dual-process ReHLDS
Write-Host "[3/5] Configuring local ReHLDS server links..."
$srvDir = Join-Path $hlDir "rehlds_server"
if (Test-Path -LiteralPath $srvDir) {
    $jCstrike = Join-Path $srvDir "cstrike"
    $jValve = Join-Path $srvDir "valve"
    $tCstrike = Join-Path $hlDir "cstrike"
    $tValve = Join-Path $hlDir "valve"
    if (-not (Test-Path -LiteralPath $jCstrike)) {
        cmd /c mklink /J "`"$jCstrike`"" "`"$tCstrike`"" | Out-Null
    }
    if (-not (Test-Path -LiteralPath $jValve) -and (Test-Path -LiteralPath $tValve)) {
        cmd /c mklink /J "`"$jValve`"" "`"$tValve`"" | Out-Null
    }
    $srvAppId = Join-Path $srvDir "steam_appid.txt"
    if (-not (Test-Path -LiteralPath $srvAppId)) {
        [IO.File]::WriteAllText($srvAppId, "10")
    }
    Write-Host "  -> rehlds_server ready." -ForegroundColor Green
} else {
    Write-Warning "  -> rehlds_server directory not found."
}

# 5. Default server_ip.txt if absent
Write-Host "[4/5] Checking server_ip.txt..."
$ipFile = Join-Path $hlDir "server_ip.txt"
$ipEx = Join-Path $hlDir "server_ip.example.txt"
if (-not (Test-Path -LiteralPath $ipFile)) {
    if (Test-Path -LiteralPath $ipEx) {
        Copy-Item -LiteralPath $ipEx -Destination $ipFile -Force
    } else {
        [IO.File]::WriteAllText($ipFile, "127.0.0.1:27016`r`n")
    }
    Write-Host "  -> Created server_ip.txt (127.0.0.1:27016)." -ForegroundColor Green
} else {
    Write-Host "  -> server_ip.txt already exists."
}

# 6. Strip NTFS Zone.Identifier (MOTW) from binaries
Write-Host "[5/5] Unblocking downloaded binaries (Unblock-File)..."
Get-ChildItem -LiteralPath $hlDir -Filter "*.dll" -File -ErrorAction SilentlyContinue | Unblock-File -ErrorAction SilentlyContinue
if (Test-Path -LiteralPath (Join-Path $hlDir "metahook.exe")) {
    Unblock-File -LiteralPath (Join-Path $hlDir "metahook.exe") -ErrorAction SilentlyContinue
}
foreach ($sub in @("cstrike\cl_dlls", "cstrike\dlls", "cstrike\metahook", "cstrike\addons", "rehlds_server")) {
    $sp = Join-Path $hlDir $sub
    if (Test-Path -LiteralPath $sp) {
        Get-ChildItem -LiteralPath $sp -Recurse -File -ErrorAction SilentlyContinue |
            Where-Object { $_.Extension -in ".dll", ".exe" } |
            Unblock-File -ErrorAction SilentlyContinue
    }
}

# 7. Optional Desktop shortcut (interactive runs only)
if (-not $NoPause) {
    $vbsPath = Join-Path $hlDir "run_game.vbs"
    $icoPath = Join-Path $hlDir "metahook.exe"
    if (Test-Path -LiteralPath $vbsPath) {
        Write-Host ""
        $mkShortcut = Read-Host "Create a Desktop shortcut 'CS 1.6 MetaHook'? [Y = Yes (default), N = No]"
        if (-not ($mkShortcut -match '^[Nn]')) {
            try {
                $desktop = [Environment]::GetFolderPath("Desktop")
                $lnkPath = Join-Path $desktop "CS 1.6 MetaHook.lnk"
                $wsh = New-Object -ComObject WScript.Shell
                $sc = $wsh.CreateShortcut($lnkPath)
                $sc.TargetPath = "wscript.exe"
                $sc.Arguments = "`"$vbsPath`""
                $sc.WorkingDirectory = $hlDir
                if (Test-Path -LiteralPath $icoPath) {
                    $sc.IconLocation = "$icoPath,0"
                }
                $sc.Description = "Launch CS 1.6 MetaHook (Solo with bots)"
                $sc.Save()
                Write-Host "  -> Desktop shortcut created: $lnkPath" -ForegroundColor Green
            } catch {
                Write-Warning "  -> Could not create Desktop shortcut: $_"
            }
        }
    }
}

Write-Host ""
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host "  Done! Your game is ready to play." -ForegroundColor Green
Write-Host "  Solo with bots (recommended):  run_game.vbs (or Desktop shortcut)"
Write-Host "  Join a friend / mode picker:   start_game.bat"
Write-Host "  Open mod menu in-game:         L"
Write-Host "================================================================" -ForegroundColor Cyan

if (-not $NoPause) { Read-Host "Press Enter to exit" }
exit 0
