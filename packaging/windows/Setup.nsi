Unicode true
Target amd64-unicode
Name "Gaze Engine 0.4 Preview"
OutFile "${OUTPUT}"
Icon "Gaze.ico"
InstallDir "$LOCALAPPDATA\Gaze Engine 0.4"
RequestExecutionLevel user
SetCompressor zlib
ShowInstDetails show
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Section
    SetOutPath "$INSTDIR"
    File /r "${STAGE}\*"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    CreateDirectory "$SMPROGRAMS\Gaze Engine 0.4"
    CreateShortcut "$SMPROGRAMS\Gaze Engine 0.4\Gaze Studio.lnk" "$INSTDIR\GazeStudio.exe"
    CreateShortcut "$SMPROGRAMS\Gaze Engine 0.4\Physics Lab.lnk" "$INSTDIR\PhysicsDemo.exe"
    CreateShortcut "$SMPROGRAMS\Gaze Engine 0.4\Salvage.lnk" "$INSTDIR\PhysicsDemo.exe" "--salvage"
    CreateShortcut "$SMPROGRAMS\Gaze Engine 0.4\Vesper.lnk" "$INSTDIR\Vesper.exe" "--traffic"
    CreateShortcut "$SMPROGRAMS\Gaze Engine 0.4\Solis.lnk" "$INSTDIR\Solis.exe"
    CreateShortcut "$SMPROGRAMS\Gaze Engine 0.4\Uninstall.lnk" "$INSTDIR\Uninstall.exe"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Gaze04" "DisplayName" "Gaze Engine 0.4 Preview"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Gaze04" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd

Section "Uninstall"
    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Gaze04"
    Delete "$SMPROGRAMS\Gaze Engine 0.4\Gaze Studio.lnk"
    Delete "$SMPROGRAMS\Gaze Engine 0.4\Physics Lab.lnk"
    Delete "$SMPROGRAMS\Gaze Engine 0.4\Salvage.lnk"
    Delete "$SMPROGRAMS\Gaze Engine 0.4\Vesper.lnk"
    Delete "$SMPROGRAMS\Gaze Engine 0.4\Solis.lnk"
    Delete "$SMPROGRAMS\Gaze Engine 0.4\Uninstall.lnk"
    RMDir "$SMPROGRAMS\Gaze Engine 0.4"
    !include "${MANIFEST}"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
SectionEnd
