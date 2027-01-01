; The Windows installer of Spark Assembler. scripts\make_installer.ps1 passes the definitions and runs NSIS.
;
; It installs for the person who starts it, so it needs no administrator rights. Microsoft's Visual C++ runtime lies
; beside the programs, so nothing is downloaded.
;
; Without windows, for example for tests: setup.exe /S /D=C:\some\folder

Unicode true
ManifestDPIAware true
RequestExecutionLevel user
!ifdef TEST
    SetCompress off ; The test is about installing. Compressing takes many minutes.
!else
    SetCompressor /SOLID lzma
    SetCompressorDictSize 32
!endif

!include "MUI2.nsh"
!include "WinVer.nsh"
!include "x64.nsh"

; Until Trial 11 the programs were called Instructor. Some of those names stay here, where no user reads them, so that an
; update replaces an installed Instructor and does not stand beside it. docs/names.md lists all of them.
;
; The test installs a copy under other names, so that it cannot touch a Spark Assembler that someone uses on this computer.
!ifdef TEST
    !define APP "Spark Assembler Test"
    !define UNINSTALL_NAME "${APP}"
    !define CLASSES "Software\${APP}\Classes"
!else
    !define APP "Spark Assembler"
    !define UNINSTALL_NAME "Instructor"
    !define CLASSES "Software\Classes"
!endif
!define SYSTEMS "Windows 10 (version 1809 or later) and Windows 11, 64-bit"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_NAME}"
!define FILE_CLASS "Instructor.Instruction"

Name "${APP}"
OutFile "${OUTPUT}"
InstallDir "$LOCALAPPDATA\Programs\${APP}"
InstallDirRegKey HKCU "${UNINSTALL_KEY}" "InstallLocation"
BrandingText "${APP} ${VERSION}"
ShowInstDetails nevershow
ShowUninstDetails nevershow

VIProductVersion "${FILE_VERSION}"
VIAddVersionKey "ProductName" "${APP}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "${APP} Setup for Windows 10 and 11, 64-bit"
VIAddVersionKey "LegalCopyright" ""

!define MUI_ICON "${ICONS}\instructor.ico"
!define MUI_UNICON "${ICONS}\instructor.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "${ICONS}\setup-side.bmp"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "Install ${APP} ${VERSION} for Windows"
!define MUI_WELCOMEPAGE_TEXT "Spark Assembler Author writes assembly work instructions. Spark Assembler Operator shows them where the work is done.$\r$\n$\r$\nFor ${SYSTEMS}, with an Intel or AMD processor.$\r$\n$\r$\nThis is an early test version. An earlier version that was installed with a setup is replaced, also one that is called Instructor. Your own files and settings stay.$\r$\n$\r$\nClose both programs before you go on."
!define MUI_COMPONENTSPAGE_NODESC
!define MUI_FINISHPAGE_NOAUTOCLOSE
!define MUI_FINISHPAGE_TEXT "Spark Assembler Author, Spark Assembler Operator and a sample are in the Start menu.$\r$\n$\r$\nTo remove them, open Installed apps in the Windows settings."
!define MUI_FINISHPAGE_RUN "$INSTDIR\SparkAssemblerAuthor.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Start Spark Assembler Author"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE CheckFolder
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; Goes on only when this program is closed: Windows does not let anyone write to a running program.
!macro WaitForProgram FOLDER PROGRAM NAME
    ${Do}
        ${IfNot} ${FileExists} "${FOLDER}\${PROGRAM}"
            ${ExitDo}
        ${EndIf}
        ClearErrors
        FileOpen $0 "${FOLDER}\${PROGRAM}" a
        ${IfNot} ${Errors}
            FileClose $0
            ${ExitDo}
        ${EndIf}
        MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "${NAME} is open. Save your work, close it, and choose Retry." /SD IDCANCEL IDRETRY +3
        SetErrorLevel 2
        Quit
    ${Loop}
!macroend
!macro WaitUntilClosed FOLDER
    !insertmacro WaitForProgram "${FOLDER}" "InstructorAuthor.exe" "Instructor Author" ; Up to Trial 11
    !insertmacro WaitForProgram "${FOLDER}" "InstructorOperator.exe" "Instructor Operator"
    !insertmacro WaitForProgram "${FOLDER}" "SparkAssemblerAuthor.exe" "Spark Assembler Author"
    !insertmacro WaitForProgram "${FOLDER}" "SparkAssemblerOperator.exe" "Spark Assembler Operator"
    !insertmacro WaitForProgram "${FOLDER}" "instructor-connect.exe" "The connection for AI programs, such as Claude Code,"
!macroend

!macro TellWindows ; Shows new and removed file types at once.
    System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
!macroend

Function .onInit
    ${IfNot} ${RunningX64}
    ${OrIfNot} ${AtLeastBuild} 17763 ; Version 1809, the oldest one that Qt 6.12 supports
        MessageBox MB_OK|MB_ICONSTOP "${APP} is for ${SYSTEMS}." /SD IDOK
        SetErrorLevel 3
        Quit
    ${EndIf}
FunctionEnd

Function CheckFolder
    ClearErrors
    CreateDirectory "$INSTDIR"
    GetTempFileName $0 "$INSTDIR"
    ${If} ${Errors}
        MessageBox MB_OK|MB_ICONEXCLAMATION "You are not allowed to write to this folder. Choose another one, for example in your own user folder."
        Abort
    ${EndIf}
    Delete $0
    RMDir "$INSTDIR" ; Only when it is empty.
FunctionEnd

Section "Spark Assembler" SectionPrograms
    SectionIn RO
    SetShellVarContext current

    ReadRegStr $1 HKCU "${UNINSTALL_KEY}" "InstallLocation"
    ${If} $1 != ""
    ${AndIf} ${FileExists} "$1\Uninstall.exe"
        !insertmacro WaitUntilClosed "$1"
        DetailPrint "Removing the earlier version"
        ExecWait '"$1\Uninstall.exe" /S _?=$1' $2
        ${If} $2 != 0
            MessageBox MB_OK|MB_ICONSTOP "The earlier version in $1 could not be removed. Uninstall it in the Windows settings, then start this setup again." /SD IDOK
            SetErrorLevel 2
            Quit
        ${EndIf}
        Delete "$1\Uninstall.exe" ; It cannot delete itself when it runs in its own folder.
        RMDir "$1"
    ${EndIf}
    !insertmacro WaitUntilClosed "$INSTDIR"

    SetOutPath "$INSTDIR"
    File /r "${SOURCE}\*"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    ; An update replaces the samples, so changes to them have to be saved in another place.
    SetFileAttributes "$INSTDIR\samples\shaft_support.winst" READONLY

    CreateShortCut "$SMPROGRAMS\${APP} Author.lnk" "$INSTDIR\SparkAssemblerAuthor.exe"
    CreateShortCut "$SMPROGRAMS\${APP} Operator.lnk" "$INSTDIR\SparkAssemblerOperator.exe"
    CreateShortCut "$SMPROGRAMS\${APP} sample.lnk" "$INSTDIR\SparkAssemblerAuthor.exe" '"$INSTDIR\samples\shaft_support.winst"' "$INSTDIR\SparkAssemblerAuthor.exe" 1

    ; Icon 0 of both programs is their own, icon 1 is the one of Spark Assembler as a whole.
    ; A double-click on an instruction opens it in Author. A right-click offers Operator.
    WriteRegStr HKCU "${CLASSES}\${FILE_CLASS}" "" "Spark Assembler work instruction"
    WriteRegStr HKCU "${CLASSES}\${FILE_CLASS}\DefaultIcon" "" "$INSTDIR\SparkAssemblerAuthor.exe,1"
    WriteRegStr HKCU "${CLASSES}\${FILE_CLASS}\shell\open\command" "" '"$INSTDIR\SparkAssemblerAuthor.exe" "%1"'
    WriteRegStr HKCU "${CLASSES}\${FILE_CLASS}\shell\operator" "" "Open in Spark Assembler Operator"
    WriteRegStr HKCU "${CLASSES}\${FILE_CLASS}\shell\operator\command" "" '"$INSTDIR\SparkAssemblerOperator.exe" "%1"'
    WriteRegStr HKCU "${CLASSES}\.winst" "" "${FILE_CLASS}"
    WriteRegStr HKCU "${CLASSES}\.winst\OpenWithProgids" "${FILE_CLASS}" ""

    ; Spark Vault and "Open with" find the programs here.
    !macro AddProgram PROGRAM NAME
        WriteRegStr HKCU "${CLASSES}\Applications\${PROGRAM}" "FriendlyAppName" "${NAME}"
        WriteRegStr HKCU "${CLASSES}\Applications\${PROGRAM}\shell\open\command" "" '"$INSTDIR\${PROGRAM}" "%1"'
        WriteRegStr HKCU "${CLASSES}\Applications\${PROGRAM}\SupportedTypes" ".winst" ""
    !macroend
    ; A Spark Vault from before the new name, and a user who chose the old program for .winst files for good, get the new
    ; one. Windows does not offer it a second time.
    !macro AddOldName OLD PROGRAM NAME
        WriteRegStr HKCU "${CLASSES}\Applications\${OLD}" "FriendlyAppName" "${NAME}"
        WriteRegStr HKCU "${CLASSES}\Applications\${OLD}" "NoOpenWith" ""
        WriteRegStr HKCU "${CLASSES}\Applications\${OLD}\shell\open\command" "" '"$INSTDIR\${PROGRAM}" "%1"'
    !macroend
    !insertmacro AddProgram "SparkAssemblerAuthor.exe" "Spark Assembler Author"
    !insertmacro AddProgram "SparkAssemblerOperator.exe" "Spark Assembler Operator"
    !insertmacro AddOldName "InstructorAuthor.exe" "SparkAssemblerAuthor.exe" "Spark Assembler Author"
    !insertmacro AddOldName "InstructorOperator.exe" "SparkAssemblerOperator.exe" "Spark Assembler Operator"

    ; "Installed apps" in the Windows settings
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "${APP}"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\SparkAssemblerAuthor.exe,1"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "Publisher" "Spark Assembler"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${UNINSTALL_KEY}" "EstimatedSize" ${SIZE_KB}
    WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoRepair" 1
    !insertmacro TellWindows
SectionEnd

Section /o "Shortcuts on the desktop" SectionDesktop
    SetShellVarContext current
    SetOutPath "$INSTDIR"
    CreateShortCut "$DESKTOP\${APP} Author.lnk" "$INSTDIR\SparkAssemblerAuthor.exe"
    CreateShortCut "$DESKTOP\${APP} Operator.lnk" "$INSTDIR\SparkAssemblerOperator.exe"
SectionEnd

Section "Uninstall"
    SetShellVarContext current
    !insertmacro WaitUntilClosed "$INSTDIR"

    ; Only the files that came with this version, so nothing of the user is lost.
    SetFileAttributes "$INSTDIR\samples\shaft_support.winst" NORMAL
    !include "${UNINSTALL_LIST}"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"

    Delete "$SMPROGRAMS\${APP} Author.lnk"
    Delete "$SMPROGRAMS\${APP} Operator.lnk"
    Delete "$SMPROGRAMS\${APP} sample.lnk"
    Delete "$DESKTOP\${APP} Author.lnk"
    Delete "$DESKTOP\${APP} Operator.lnk"

    DeleteRegKey HKCU "${CLASSES}\Applications\SparkAssemblerAuthor.exe"
    DeleteRegKey HKCU "${CLASSES}\Applications\SparkAssemblerOperator.exe"
    DeleteRegKey HKCU "${CLASSES}\Applications\InstructorAuthor.exe"
    DeleteRegKey HKCU "${CLASSES}\Applications\InstructorOperator.exe"
    DeleteRegKey HKCU "${CLASSES}\${FILE_CLASS}"
    DeleteRegValue HKCU "${CLASSES}\.winst\OpenWithProgids" "${FILE_CLASS}"
    ReadRegStr $0 HKCU "${CLASSES}\.winst" ""
    ${If} $0 == "${FILE_CLASS}"
        DeleteRegValue HKCU "${CLASSES}\.winst" ""
    ${EndIf}
    DeleteRegKey /ifempty HKCU "${CLASSES}\.winst\OpenWithProgids"
    DeleteRegKey /ifempty HKCU "${CLASSES}\.winst"
    DeleteRegKey HKCU "${UNINSTALL_KEY}"
    !insertmacro TellWindows
SectionEnd
