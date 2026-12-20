#ifndef StageDir
 #error StageDir must be supplied
#endif
#ifndef ReleaseVersion
 #define ReleaseVersion "development"
#endif
#ifndef OutputDir
 #define OutputDir "."
#endif
[Setup]
AppId={{6BCF5745-BCCF-4EE4-BEC8-6A74B32EE640}
AppName=Librealsense Community L515
AppVersion={#ReleaseVersion}
VersionInfoVersion=2.59.2.0
AppPublisher=Librealsense Community contributors
AppPublisherURL=https://github.com/GregO1778/librealsense-community-L515
DefaultDirName={autopf}\Librealsense Community L515
DefaultGroupName=Librealsense Community L515
OutputDir={#OutputDir}
OutputBaseFilename=librealsense-community-L515-{#ReleaseVersion}-Windows-x64-setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2
SolidCompression=yes
LicenseFile={#StageDir}\LICENSE
PrivilegesRequired=admin
UninstallDisplayIcon={app}\bin\RealSense.Viewer.exe
[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Icons]
Name: "{group}\RealSense Viewer"; Filename: "{app}\bin\RealSense.Viewer.exe"
Name: "{group}\Depth Quality Tool"; Filename: "{app}\bin\Depth.Quality.Tool.exe"
Name: "{group}\Firmware Update"; Filename: "{app}\bin\RealSense.FW.Update.exe"
[Run]
Filename: "{app}\redist\VC_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing Microsoft Visual C++ runtime..."; Flags: waituntilterminated
