param(
    [ValidateSet('debug','release')][string]$Config = 'release',
    [string]$CLionHome,
    [switch]$SkipCopy
)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
if (-not $CLionHome) {
    $clion = Get-Command clion64.exe -ErrorAction SilentlyContinue
    if ($clion) { $CLionHome = Split-Path (Split-Path $clion.Source) }
}
if ($CLionHome) {
    $env:PATH = "$CLionHome\bin\cmake\win\x64\bin;$CLionHome\bin\ninja\win\x64;$env:PATH"
}
if (-not $env:VCToolsInstallDir) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw 'MSVC x64 Build Tools not found' }
    $vars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    cmd.exe /d /c "call ""$vars"" >nul && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1],$Matches[2],'Process') }
    }
    if ($LASTEXITCODE) { throw 'vcvars64 failed' }
}
$build = "build/msvc/$Config"
cmake --preset $Config -B $build '-DCMAKE_CXX_COMPILER=cl'
if ($LASTEXITCODE) { throw 'configure failed' }
# Recompile every translation unit for packaged builds. Localized MSVC
# /showIncludes output can leave Ninja with an empty header dependency list.
cmake --build $build --clean-first
if ($LASTEXITCODE) { throw 'build failed' }
ctest --test-dir $build --output-on-failure
if ($LASTEXITCODE) { throw 'tests failed' }
if ($SkipCopy) {return}
New-Item -ItemType Directory -Force dist | Out-Null
Copy-Item "$build\XCaret.exe" 'dist\XCaret.exe'
Copy-Item "$build\WebView2-LICENSE.txt" 'dist\WebView2-LICENSE.txt'
Copy-Item 'LICENSE' 'dist/LICENSE'
