#requires -Version 5.1
[CmdletBinding()]
param(
    [string]$BuildRoot = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build')
)
$ErrorActionPreference = 'Stop'
$build = (New-Item -ItemType Directory -Force $BuildRoot).FullName
$stage = Join-Path $build 'package'

function Invoke-Checked($File, [string[]]$Arguments) {
    & $File @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$File exited with $LASTEXITCODE" }
}

$programs = ${env:ProgramFiles(x86)}
$vswhere = Join-Path $programs 'Microsoft Visual Studio\Installer\vswhere.exe'
$visualStudio = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$visualStudio) { throw 'Install Visual Studio C++ x64 build tools.' }
$vcVersion = (Get-Content "$visualStudio\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt" -Raw).Trim()
$vc = "$visualStudio\VC\Tools\MSVC\$vcVersion"
$kit = (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots').KitsRoot10
$windowsSdk = (Get-ChildItem "$kit\bin" -Directory | Where-Object { Test-Path "$($_.FullName)\x64\cppwinrt.exe" } |
    Where-Object { $_.Name -match '^\d+\.\d+\.\d+\.\d+$' } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1).Name
if (!$windowsSdk) { throw 'Install Windows 10/11 SDK with C++/WinRT, MakeAppx, and MakePri.' }
$bin = "$kit\bin\$windowsSdk\x64"
$sdkInclude = "$kit\Include\$windowsSdk"

$nugetVersion = '7.3.2607010'
$package = "$build\sdk.nupkg"
if (!(Test-Path -LiteralPath $package)) {
    Invoke-WebRequest -UseBasicParsing -Uri "https://api.nuget.org/v3-flatcontainer/microsoft.gaming.xboxgamebar/$nugetVersion/microsoft.gaming.xboxgamebar.$nugetVersion.nupkg" -OutFile $package
}
if ((Get-FileHash $package -Algorithm SHA256).Hash -ne '20230E0A1544EBB391764E13CDBAA1EDA86239968444B599FCC9FA1E3D748FF1') {
    throw 'Microsoft Game Bar SDK archive checksum mismatch. Remove the cached sdk.nupkg and retry.'
}
$sdk = "$build\sdk"
$metadata = "$sdk\lib\uap10.0\Microsoft.Gaming.XboxGameBar.winmd"
if (!(Test-Path -LiteralPath $metadata)) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::ExtractToDirectory($package, $sdk)
}
$projection = "$build\generated"
Invoke-Checked "$bin\cppwinrt.exe" @('-input', $metadata, '-reference', $windowsSdk, '-output', $projection)

if (Test-Path -LiteralPath $stage) {
    $existing = Get-Item -Force -LiteralPath $stage
    if ($existing.Parent.FullName -ne $build -or $existing.Name -ne 'package' -or ($existing.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Unsafe staging directory $stage"
    }
    Remove-Item -LiteralPath $existing.FullName -Recurse -Force
}
New-Item -ItemType Directory -Path $stage | Out-Null
Copy-Item -Path "$PSScriptRoot\Assets","$PSScriptRoot\GameBar" -Destination $stage -Recurse
Copy-Item -Path "$PSScriptRoot\AppxManifest.xml",$metadata,"$sdk\private\Microsoft.Gaming.XboxGameBar.Private.winmd","$sdk\runtimes\win10-x64\native\*" -Destination $stage
Copy-Item -LiteralPath "$sdk\license.txt" -Destination "$stage\GameBar-SDK-License.txt"

$cl = "$vc\bin\Hostx64\x64\cl.exe"
$inc = @($projection, "$vc\include", "$sdkInclude\ucrt", "$sdkInclude\shared", "$sdkInclude\um", "$sdkInclude\winrt", "$sdkInclude\cppwinrt")
$lib = @("$vc\lib\x64\store", "$vc\lib\x64", "$kit\Lib\$windowsSdk\ucrt\x64", "$kit\Lib\$windowsSdk\um\x64")
$compile = @('/nologo', '/std:c++20', '/EHsc', '/permissive-', '/bigobj', '/O2', '/MD', '/utf-8', '/DUNICODE', '/D_UNICODE', '/DWINAPI_FAMILY=WINAPI_FAMILY_APP', '/DNOMINMAX')
$compile += $inc | ForEach-Object { "/I$_" }
$compile += @("/Fo$build\Reticle.obj", "/Fe$stage\Reticle.exe", "$PSScriptRoot\main.cpp", '/link', '/SUBSYSTEM:WINDOWS,10.00', '/APPCONTAINER', '/MANIFEST:NO', '/DYNAMICBASE', '/NXCOMPAT', 'WindowsApp.lib')
$compile += $lib | ForEach-Object { "/LIBPATH:$_" }
Invoke-Checked $cl $compile

function Pack-Widget($Path) {
    Invoke-Checked "$bin\makepri.exe" @('createconfig', '/cf', "$build\pri-config.xml", '/dq', 'zh-CN', '/o') | Out-Null
    # Keep all icon resources in the local package.
    $config = [xml](Get-Content -Raw -Encoding UTF8 "$build\pri-config.xml")
    $null = $config.resources.RemoveChild($config.resources.packaging)
    $config.Save("$build\pri-config.xml")
    Invoke-Checked "$bin\makepri.exe" @('new', '/pr', $stage, '/cf', "$build\pri-config.xml", '/of', "$build\resources.pri", '/o') | Out-Null
    Copy-Item "$build\resources.pri" "$stage\resources.pri" -Force
    Invoke-Checked "$bin\makeappx.exe" @('pack', '/d', $stage, '/p', $Path, '/o')
}

$msix = "$build\ReticleGameBar-x64.msix"
Pack-Widget $msix
