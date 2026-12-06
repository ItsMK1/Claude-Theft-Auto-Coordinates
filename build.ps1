param([switch]$Test)

$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs=& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if(!$vs){throw 'Install Visual Studio C++ x64 build tools and a Windows SDK.'}
    $env:XYZ_VCVARS=Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    New-Item -ItemType Directory -Force out\build | Out-Null
    cmd /d /c 'call "%XYZ_VCVARS%" >nul && cl /nologo /std:c++17 /utf-8 /EHsc /W4 /WX /O2 /MT /DUNICODE /D_UNICODE src\app.cpp src\position.cpp /Foout\build\ /Feout\TKFR-XYZ.exe /link /SUBSYSTEM:WINDOWS /Brepro user32.lib gdi32.lib'
    if($LASTEXITCODE){throw 'XYZ build failed.'}
    if($Test) {
        cmd /d /c 'call "%XYZ_VCVARS%" >nul && cl /nologo /std:c++17 /utf-8 /EHsc /W4 /WX /O2 /MT /DUNICODE /D_UNICODE tests\check.cpp src\position.cpp /Foout\build\ /Feout\build\check.exe'
        if($LASTEXITCODE){throw 'Test build failed.'}
        & .\out\build\check.exe --hotkeys
        if($LASTEXITCODE){throw 'Hotkey test failed.'}
    }
    Copy-Item -LiteralPath XYZ.ini -Destination out\XYZ.ini -Force
    Compress-Archive -LiteralPath out\TKFR-XYZ.exe,XYZ.ini,README.md -DestinationPath out\TKFR-XYZ.zip -Force
} finally {Pop-Location}
