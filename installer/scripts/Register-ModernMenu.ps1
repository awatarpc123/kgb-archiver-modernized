<#
.SYNOPSIS
  Enables the KGB Archiver 2 entry in the TOP LEVEL context menu of Windows 11 (registers the sparse package).
  Run it from the install folder:  <install dir>\modern-menu\Register-ModernMenu.ps1

  Step 1 (once per computer, needs an elevated PowerShell): -TrustCertificate
          imports the development certificate into LocalMachine\TrustedPeople. This is needed because the package is
          signed with a self-signed certificate. With a package signed by a trusted certificate this step is not needed.
  Step 2 (per user, normal PowerShell): without switches - registers the package for the current user.
#>
param([switch]$TrustCertificate)
$ErrorActionPreference = 'Stop'
$installDir = Split-Path $PSScriptRoot -Parent
$msix = Join-Path $PSScriptRoot 'KGBArchiver2-modernmenu.msix'
$cer  = Join-Path $PSScriptRoot 'KGBArchiver2-dev.cer'

if ($TrustCertificate) {
    $isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    if (-not $isAdmin) { throw 'Run this PowerShell as Administrator for -TrustCertificate.' }
    Import-Certificate -FilePath $cer -CertStoreLocation Cert:\LocalMachine\TrustedPeople | Format-List Subject, Thumbprint
}

Add-AppxPackage -Path $msix -ExternalLocation $installDir
Write-Host 'Done. Restart Explorer (or sign out/in) to see "KGB Archiver 2" in the context menu: Stop-Process -Name explorer'
