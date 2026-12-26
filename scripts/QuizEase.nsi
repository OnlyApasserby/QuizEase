Unicode true

!ifndef VERSION
  !define VERSION "1.0.0"
!endif
!ifndef SOURCE_DIR
  !define SOURCE_DIR "..\dist\QuizEase-${VERSION}-win64-portable"
!endif
!ifndef OUTFILE
  !define OUTFILE "..\dist\QuizEase-${VERSION}-win64-setup.exe"
!endif

Name "QuizEase ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\QuizEase"
RequestExecutionLevel user
ShowInstDetails show
ShowUninstDetails show

Page directory
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Section "QuizEase"
  SetOutPath "$INSTDIR"
  File /r "${SOURCE_DIR}\*.*"
  CreateDirectory "$SMPROGRAMS\QuizEase"
  CreateShortcut "$SMPROGRAMS\QuizEase\QuizEase.lnk" "$INSTDIR\QuizEase.exe"
  CreateShortcut "$DESKTOP\QuizEase.lnk" "$INSTDIR\QuizEase.exe"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\QuizEase" "DisplayName" "QuizEase ${VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\QuizEase" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\QuizEase" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\QuizEase" "UninstallString" "$INSTDIR\Uninstall.exe"
SectionEnd

Section "Uninstall"
  Delete "$DESKTOP\QuizEase.lnk"
  Delete "$SMPROGRAMS\QuizEase\QuizEase.lnk"
  RMDir "$SMPROGRAMS\QuizEase"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\QuizEase"
SectionEnd
