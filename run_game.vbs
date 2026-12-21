Option Explicit

Dim WshShell, fso, hlDir, serverDir, serverCmd, clientCmd, objWMIService, colProcesses, i, bClientStarted
Dim p, latestPid, latestTime

Set WshShell = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
Set objWMIService = GetObject("winmgmts:\\.\root\cimv2")

hlDir = "C:\Program Files (x86)\Steam\steamapps\common\Half-Life"
serverDir = hlDir & "\rehlds_server"

' 1. Terminate any previous stuck instances of run_game.vbs
latestPid = 0
latestTime = ""
On Error Resume Next
Set colProcesses = objWMIService.ExecQuery("Select * from Win32_Process Where Name = 'wscript.exe'")
For Each p In colProcesses
    If InStr(1, p.CommandLine, "run_game.vbs", 1) > 0 Then
        If p.CreationDate > latestTime Then
            latestTime = p.CreationDate
            latestPid = p.ProcessId
        End If
    End If
Next

For Each p In colProcesses
    If InStr(1, p.CommandLine, "run_game.vbs", 1) > 0 And p.ProcessId <> latestPid Then
        p.Terminate()
    End If
Next

' 2. Clean up any lingering game or server processes before launching
WshShell.Run "taskkill /F /IM hlds.exe /IM metahook.exe /IM hl.exe", 0, True
WScript.Sleep 500
On Error GoTo 0

' 3. Launch ReHLDS dedicated server in its own console window on P-cores 2,3,4,5 (Affinity 0x3C = 60 dec) with AboveNormal priority
serverCmd = "cmd.exe /c start ""ReHLDS Dedicated Server"" /D """ & serverDir & """ /AFFINITY 3C /ABOVENORMAL """ & serverDir & "\hlds.exe"" -game cstrike -console -noipx -insecure +ip 0.0.0.0 +port 27016 +maxplayers 20 +map de_dust2 +sys_ticrate 1000 +sv_rehlds_stringcmdrate_max_burst 5000 +sv_rehlds_stringcmdrate_max_avg 2000 +sv_rehlds_stringcmdrate_burst_punish -1 +sv_rehlds_stringcmdrate_avg_punish -1 +sv_rehlds_movecmdrate_max_burst 5000 +sv_rehlds_movecmdrate_max_avg 2000 +sv_rehlds_movecmdrate_burst_punish -1 +sv_rehlds_movecmdrate_avg_punish -1"

WshShell.Run serverCmd, 1, False

' 4. Wait 3.5 seconds for server to initialize and bind port 27016
WScript.Sleep 3500

' 5. Launch MetaHook CS 1.6 client on P-cores 0,1 (Affinity 0x03 = 3 dec) with High priority
clientCmd = "cmd.exe /c start ""MetaHook CS 1.6"" /D """ & hlDir & """ /AFFINITY 3 /HIGH metahook.exe -insecure -game cstrike +connect 127.0.0.1:27016"

WshShell.Run clientCmd, 1, False

' 6. Wait for client to start (up to 30 seconds)
WScript.Sleep 4000

bClientStarted = False
For i = 1 To 26
    Set colProcesses = objWMIService.ExecQuery("Select * from Win32_Process Where Name = 'hl.exe' or Name = 'metahook.exe'")
    If colProcesses.Count > 0 Then
        bClientStarted = True
        Exit For
    End If
    WScript.Sleep 1000
Next

' 7. If client is active, monitor until user exits the game
If bClientStarted Then
    Do
        Set colProcesses = objWMIService.ExecQuery("Select * from Win32_Process Where Name = 'hl.exe' or Name = 'metahook.exe'")
        If colProcesses.Count = 0 Then
            ' Double check after 2.5 seconds to prevent killing server during map load transitions
            WScript.Sleep 2500
            Set colProcesses = objWMIService.ExecQuery("Select * from Win32_Process Where Name = 'hl.exe' or Name = 'metahook.exe'")
            If colProcesses.Count = 0 Then Exit Do
        End If
        WScript.Sleep 2000
    Loop
End If

' 8. When player exits game (or if client failed to start), cleanly shutdown background dedicated server and clean up
On Error Resume Next
WshShell.Run "taskkill /F /IM hlds.exe /IM metahook.exe /IM hl.exe", 0, True
On Error GoTo 0
