; Installer for AisleRiot Solitaire for Windows (NSIS 3).
; Installs the 64-bit or 32-bit build to match Windows, adds a shortcut to
; Start > All Programs > Games, registers with the Windows 7 Games Explorer
; and adds an entry to Programs and Features.

Unicode true
SetCompressor /SOLID lzma
RequestExecutionLevel admin
ManifestSupportedOS all

!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"
!include "WinVer.nsh"

!define APPNAME "AisleRiot Solitaire"
!define VERSION "1.0.2.0"
!define EXE "AisleRiot.exe"
!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\AisleRiot Solitaire"
!define SETTINGSKEY "Software\AisleRiot for Windows"

Name "${APPNAME}"
OutFile "..\build\AisleRiot-Setup-1.0.2.exe"
InstallDir "$PROGRAMFILES\${APPNAME}"
InstallDirRegKey HKLM "${UNINSTKEY}" "InstallLocation"
BrandingText "${APPNAME} 1.0.2"

VIProductVersion "${VERSION}"
VIAddVersionKey "ProductName" "${APPNAME}"
VIAddVersionKey "FileDescription" "${APPNAME} Setup"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" ""

!define MUI_ICON "..\res\app.ico"
!define MUI_UNICON "..\res\app.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "This will install ${APPNAME}, a collection of 93 solitaire card games with 29 card styles, on your computer.$\r$\n$\r$\nIt will be added to the Games folder alongside the games that come with Windows.$\r$\n$\r$\nClick Next to continue."
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Play ${APPNAME} now"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ${IfNot} ${AtLeastWin7}
    MessageBox MB_ICONSTOP|MB_OK "${APPNAME} requires Windows 7 or later."
    Abort
  ${EndIf}
  ${If} ${RunningX64}
    SetRegView 64
    ; Use the 64-bit Program Files unless a previous install says otherwise.
    ReadRegStr $0 HKLM "${UNINSTKEY}" "InstallLocation"
    ${If} $0 == ""
      StrCpy $INSTDIR "$PROGRAMFILES64\${APPNAME}"
    ${EndIf}
  ${EndIf}
FunctionEnd

Section "Install"
  SetShellVarContext all
  SetOutPath "$INSTDIR"

  ; Close a running copy so the exe can be replaced.
  nsExec::Exec 'taskkill /IM "${EXE}" /F'

  ${If} ${RunningX64}
    File /oname=${EXE} "..\build\x64\${EXE}"
  ${Else}
    File /oname=${EXE} "..\build\x86\${EXE}"
  ${EndIf}
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  ; GNOME AisleRiot's card themes, as picture styles in View > Card Style.
  ; Replaced as a whole, so themes dropped in a later version go away.
  RMDir /r "$INSTDIR\Card Styles"
  SetOutPath "$INSTDIR\Card Styles"
  File /r "..\build\Card Styles\*"
  SetOutPath "$INSTDIR"

  ; The icon themes built into the exe: where they come from and their licences.
  RMDir /r "$INSTDIR\Icon Licences"
  SetOutPath "$INSTDIR\Icon Licences"
  File /oname=README.txt "..\res\icons\README.md"
  File "..\res\icons\licenses\*.txt"
  File /oname=GPL-3.txt "..\LICENSE"
  SetOutPath "$INSTDIR"

  ; Start > All Programs > Games, where the Windows 7 games live.
  CreateDirectory "$SMPROGRAMS\Games"
  CreateShortCut "$SMPROGRAMS\Games\${APPNAME}.lnk" "$INSTDIR\${EXE}" "" "$INSTDIR\${EXE}" 0 \
    SW_SHOWNORMAL "" "Play 93 solitaire card games"

  ; Games Explorer (Windows 7 and 8). Not present on Windows 10 and later,
  ; where this does nothing.
  nsExec::Exec '"$INSTDIR\${EXE}" --register-gameux'

  ; Saved game files (*.aisleriot) open in the game.
  WriteRegStr HKLM "Software\Classes\.aisleriot" "" "AisleRiot.SavedGame"
  WriteRegStr HKLM "Software\Classes\AisleRiot.SavedGame" "" "AisleRiot Saved Game"
  WriteRegStr HKLM "Software\Classes\AisleRiot.SavedGame\DefaultIcon" "" "$INSTDIR\${EXE},0"
  WriteRegStr HKLM "Software\Classes\AisleRiot.SavedGame\shell\open\command" "" '"$INSTDIR\${EXE}" "%1"'
  ${RefreshShellIcons}

  ; Programs and Features.
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayName" "${APPNAME}"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayVersion" "1.0.2"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayIcon" "$INSTDIR\${EXE},0"
  WriteRegStr HKLM "${UNINSTKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINSTKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${UNINSTKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKLM "${UNINSTKEY}" "EstimatedSize" "$0"
SectionEnd

Function un.onInit
  ${If} ${RunningX64}
    SetRegView 64
  ${EndIf}
FunctionEnd

Section "Uninstall"
  SetShellVarContext all
  nsExec::Exec 'taskkill /IM "${EXE}" /F'
  nsExec::Exec '"$INSTDIR\${EXE}" --unregister-gameux'

  Delete "$SMPROGRAMS\Games\${APPNAME}.lnk"
  RMDir "$SMPROGRAMS\Games"  ; only if empty
  Delete "$INSTDIR\${EXE}"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir /r "$INSTDIR\Card Styles"  ; the player's own styles are in %APPDATA%
  RMDir /r "$INSTDIR\Icon Licences"
  RMDir "$INSTDIR"

  DeleteRegKey HKLM "${UNINSTKEY}"
  DeleteRegKey HKLM "Software\Classes\AisleRiot.SavedGame"
  ReadRegStr $0 HKLM "Software\Classes\.aisleriot" ""
  ${If} $0 == "AisleRiot.SavedGame"
    DeleteRegKey HKLM "Software\Classes\.aisleriot"
  ${EndIf}
  ${un.RefreshShellIcons}
  ; Saved games in Saved Games\AisleRiot are the player's and are kept.
  ; Statistics and settings are per user (HKCU\${SETTINGSKEY}) and are kept,
  ; like the Windows games keep theirs.
SectionEnd
