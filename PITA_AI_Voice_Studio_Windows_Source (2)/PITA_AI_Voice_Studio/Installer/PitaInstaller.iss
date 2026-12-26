# PITA AI VOICE STUDIO - Bộ cài đặt tự động 1-Click (Silent Auto-Install & Launch)
# Giải nén ra -> Nhấp đúp -> Tự cài vào máy tính -> Tự mở phần mềm -> Tự kết nối Sound Card để hát ngay!

#define MyAppName "PITA AI VOICE STUDIO"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "PITA Audio"
#define MyAppExeName "PITA AI VOICE STUDIO.exe"

[Setup]
AppId={{8D4F2E1A-9C3B-4A7E-B1D2-5E9F01234567}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={localappdata}\PITA AI Voice Studio
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
DisableWelcomePage=yes
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
DisableFinishedPage=yes
OutputDir=Output
OutputBaseFilename=PITA_AI_Voice_Studio_Setup_v1.0.0
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
PrivilegesRequired=lowest

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Tạo biểu tượng trên màn hình chính (Desktop)"; GroupDescription: "Tùy chọn:"

[Files]
Source: "..\build\PitaAiVoiceStudio_artefacts\Release\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\Presets\*.pitapreset"; DestDir: "{app}\Presets"; Flags: ignoreversion
Source: "..\Docs\HUONG_DAN_SU_DUNG.md"; DestDir: "{app}\Docs"; Flags: ignoreversion
Source: "..\Docs\HUONG_DAN_MICRO_SOUNDCARD.md"; DestDir: "{app}\Docs"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Hướng dẫn sử dụng (Tiếng Việt)"; Filename: "{app}\Docs\HUONG_DAN_SU_DUNG.md"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Khởi chạy {#MyAppName} và tự kết nối Sound Card"; Flags: nowait postinstall
