#requires -Version 5.1
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = [Security.Principal.WindowsPrincipal]::new($identity)
if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    $arguments = '-NoLogo -NoProfile -ExecutionPolicy Bypass -File "' + $PSCommandPath + '"'
    $child = Start-Process powershell.exe -ArgumentList $arguments -Verb RunAs -Wait -PassThru
    exit $child.ExitCode
}
if ([Environment]::OSVersion.Version.Build -lt 22000) { throw '此安装包需要 Windows 11 x64。' }
$package = Join-Path $PSScriptRoot 'ReticleGameBar-x64.msix'
Add-AppxPackage -Path $package -AllowUnsigned -ForceTargetApplicationShutdown -ErrorAction Stop
Write-Host '安装完成。按 Win + G，在小组件菜单中选择「准心工具」。'
