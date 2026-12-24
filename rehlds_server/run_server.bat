@echo off
setlocal
cd /d "%~dp0"

if not exist "cstrike" if exist "..\cstrike" mklink /J "cstrike" "..\cstrike" >nul 2>&1
if not exist "valve" if exist "..\valve" mklink /J "valve" "..\valve" >nul 2>&1
if not exist "steam_appid.txt" echo 10> "steam_appid.txt"

hlds.exe -game cstrike -console -noipx -insecure +ip 0.0.0.0 +port 27016 +maxplayers 20 +map de_dust2 +sys_ticrate 1000 +sv_rehlds_stringcmdrate_max_burst 5000 +sv_rehlds_stringcmdrate_max_avg 2000 +sv_rehlds_stringcmdrate_burst_punish -1 +sv_rehlds_stringcmdrate_avg_punish -1 +sv_rehlds_movecmdrate_max_burst 5000 +sv_rehlds_movecmdrate_max_avg 2000 +sv_rehlds_movecmdrate_burst_punish -1 +sv_rehlds_movecmdrate_avg_punish -1
