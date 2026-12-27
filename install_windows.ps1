param(
    [switch]$NoPause
)

$ErrorActionPreference = "Stop"
$hlDir = (Get-Location).Path

Write-Host "================================================================" -ForegroundColor Cyan
Write-Host "   Counter-Strike 1.6 MetaHook HD - Safe Installer (Windows)" -ForegroundColor Cyan
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host ""

# 1. Verify Steam HL25 base folder
if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hl.exe"))) {
    Write-Host "[ERROR] Run install_windows.bat from the Half-Life root directory (next to hl.exe)!" -ForegroundColor Red
    if (-not $NoPause) { Read-Host "Press Enter to exit" }
    exit 1
}
if (-not (Test-Path -LiteralPath (Join-Path $hlDir "hw.dll"))) {
    Write-Host "[ERROR] hw.dll not found! Make sure Steam CS 1.6 (HL25, NOT steam_legacy) is installed." -ForegroundColor Red
    if (-not $NoPause) { Read-Host "Press Enter to exit" }
    exit 1
}
if (-not (Test-Path -LiteralPath (Join-Path $hlDir "cstrike"))) {
    Write-Host "[ERROR] cstrike directory not found!" -ForegroundColor Red
    if (-not $NoPause) { Read-Host "Press Enter to exit" }
    exit 1
}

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

# 3. Check / download / extract heavy asset pack (maps + custom_skins + dependencies)
Write-Host "[2/5] Checking heavy asset pack (29 maps + 3 Escalation arenas + 4 Scoutsman maps + custom skins)..."
$skinsDir = Join-Path $hlDir "cstrike\models\custom_skins"
$zipPath = Join-Path $hlDir "cs16-assets-v1.zip"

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
        Write-Warning "  -> Asset pack download failed. Download cs16-assets-v1.zip manually from:"
        Write-Warning "     https://github.com/prettyotchim/cs16-metahook-project/releases/tag/v1.0.0"
    }
} else {
    Write-Host "  -> Assets already installed." -ForegroundColor Green
}

# 4. Create NTFS junctions for local dual-process ReHLDS
Write-Host "[3/5] Configuring rehlds_server junctions..."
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

Write-Host ""
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host "  Installation complete!" -ForegroundColor Green
Write-Host "  Quick launch (Windows, Smart App Control safe): run_game.vbs"
Write-Host "  Interactive 3-mode menu:                        start_game.bat"
Write-Host "  Master Menu key in-game:                        L"
Write-Host "================================================================" -ForegroundColor Cyan

if (-not $NoPause) { Read-Host "Press Enter to exit" }
exit 0
