Unicode true
; Some NSIS distributions ship only the Unicode x86 bootstrapper.
; The engine, plugin and applications in the payload are always x64.
!if /FileExists "${NSISDIR}\Stubs\zlib-amd64-unicode"
  Target amd64-unicode
!else
  !define GAZE_X86_STUB
!endif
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

!ifdef GAZE_X86_STUB
  !include "x64.nsh"
  Function .onInit
    ${IfNot} ${RunningX64}
      MessageBox MB_OK|MB_ICONSTOP "Gaze Engine requires 64-bit Windows."
      Abort
    ${EndIf}
    SetRegView 64
  FunctionEnd
  Function un.onInit
    SetRegView 64
  FunctionEnd
!endif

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
