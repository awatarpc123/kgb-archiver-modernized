<#
.SYNOPSIS
  Removes the sparse package of the KGB Archiver 2 context menu for the current user.
  -RemoveCertificate (elevated) also removes the development certificate from LocalMachine\TrustedPeople.
  Do this BEFORE uninstalling KGB Archiver 2 with Windows Installer.
#>
param([switch]$RemoveCertificate)
$ErrorActionPreference = 'Stop'
Get-AppxPackage -Name 'KGBArchiver2.ModernMenu' | Remove-AppxPackage
if ($RemoveCertificate) {
    Get-ChildItem Cert:\LocalMachine\TrustedPeople | Where-Object { $_.Subject -eq 'CN=KGB Archiver 2 Dev' } | Remove-Item
}
Write-Host 'Done.'
