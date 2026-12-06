param([switch]$Test)

$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs=& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if(!$vs){throw 'Install Visual Studio C++ x64 build tools and a Windows SDK.'}
    $env:XYZ_VCVARS=Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    New-Item -ItemType Directory -Force out\build | Out-Null
    cmd /d /c 'call "%XYZ_VCVARS%" >nul && rc /nologo /fo out\build\version.res src\version.rc && cl /nologo /std:c++17 /utf-8 /EHsc /W4 /WX /O2 /MT /DUNICODE /D_UNICODE src\app.cpp src\position.cpp /Foout\build\ /Fe"out\Claude Theft Auto Coordinates.exe" /link out\build\version.res /SUBSYSTEM:WINDOWS /Brepro user32.lib gdi32.lib shell32.lib advapi32.lib'
    if($LASTEXITCODE){throw 'XYZ build failed.'}
    if($Test) {
        cmd /d /c 'call "%XYZ_VCVARS%" >nul && cl /nologo /std:c++17 /utf-8 /EHsc /W4 /WX /O2 /MT /DUNICODE /D_UNICODE tests\check.cpp src\position.cpp /Foout\build\ /Feout\build\check.exe advapi32.lib'
        if($LASTEXITCODE){throw 'Test build failed.'}
        & .\out\build\check.exe --hotkeys
        if($LASTEXITCODE){throw 'Hotkey test failed.'}
    }
    Copy-Item -LiteralPath XYZ.ini -Destination out\XYZ.ini -Force
    Compress-Archive -LiteralPath 'out\Claude Theft Auto Coordinates.exe',XYZ.ini,README.md -DestinationPath out\Claude-Theft-Auto-Coordinates.zip -Force
} finally {Pop-Location}
