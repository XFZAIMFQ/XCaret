$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
& .\scripts\build.ps1 -Config release
$version = (Get-Content build/msvc/release/version.txt -Raw).Trim()
if ($env:GITHUB_REF_TYPE -eq 'tag' -and $env:GITHUB_REF_NAME -ne "v$version") {
    throw "Expected tag v$version"
}

$archive = 'build/inno.zip'
$hash = '9D67A2B1155CA5BC825475CEB907AA357C5FEB42E474CFD5347EDDEEF5AD92A5'
if (!(Test-Path $archive)) {
    Invoke-WebRequest 'https://api.nuget.org/v3-flatcontainer/tools.innosetup/6.4.3/tools.innosetup.6.4.3.nupkg' -OutFile $archive -UseBasicParsing
}
if ((Get-FileHash $archive).Hash -ne $hash) { throw 'Inno Setup checksum mismatch' }
Expand-Archive $archive build/inno -Force
& .\build\inno\tools\ISCC.exe /Qp "/DAppVer=$version" packaging/XCaret.iss
if ($LASTEXITCODE) { throw 'Installer compilation failed' }
$base = "dist/XCaret-$version-windows-x64"
Compress-Archive -Path dist/XCaret.exe,dist/LICENSE,dist/WebView2-LICENSE.txt -DestinationPath "$base-portable.zip" -Force
Get-FileHash "$base-setup.exe","$base-portable.zip" | ForEach-Object {
    "$($_.Hash.ToLowerInvariant())  $(Split-Path $_.Path -Leaf)"
} | Set-Content dist/SHA256SUMS.txt -Encoding ascii
