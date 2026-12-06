<#
  Read-only dump of selected tables of an MSI (WindowsInstaller COM, OpenDatabase mode 0 = read only). Does not install anything.
  Usage: Dump-Msi.ps1 <msi> [-Table Component,File,...]
#>
param(
    [Parameter(Mandatory)] [string]$Msi,
    [string[]]$Table = @('Property', 'LaunchCondition', 'CustomAction', 'Component', 'Shortcut', 'Registry', 'ProgId', 'Extension', 'Verb'),
    [switch]$Count
)
$ErrorActionPreference = 'Stop'
$installer = New-Object -ComObject WindowsInstaller.Installer
$db = $installer.GetType().InvokeMember('OpenDatabase', 'InvokeMethod', $null, $installer, @((Resolve-Path $Msi).Path, [int]0))

function Invoke-Query($db, [string]$sql) {
    $view = $db.GetType().InvokeMember('OpenView', 'InvokeMethod', $null, $db, @($sql))
    $view.GetType().InvokeMember('Execute', 'InvokeMethod', $null, $view, $null) | Out-Null
    $cols = $view.GetType().InvokeMember('ColumnInfo', 'GetProperty', $null, $view, @([int]0))
    $n = $cols.GetType().InvokeMember('FieldCount', 'GetProperty', $null, $cols, $null)
    $names = 1..$n | ForEach-Object { $cols.GetType().InvokeMember('StringData', 'GetProperty', $null, $cols, @([int]$_)) }
    $rows = @()
    while ($true) {
        $rec = $view.GetType().InvokeMember('Fetch', 'InvokeMethod', $null, $view, $null)
        if ($null -eq $rec) { break }
        $o = [ordered]@{}
        for ($i = 1; $i -le $n; $i++) { $o[$names[$i - 1]] = $rec.GetType().InvokeMember('StringData', 'GetProperty', $null, $rec, @([int]$i)) }
        $rows += [pscustomobject]$o
    }
    $view.GetType().InvokeMember('Close', 'InvokeMethod', $null, $view, $null) | Out-Null
    return , $rows
}

foreach ($t in $Table) {
    try { $rows = Invoke-Query $db "SELECT * FROM ``$t``" } catch { "--- $t : table does not exist in this MSI (no rows)"; continue }
    "--- $t ($($rows.Count) rows)"
    if (-not $Count -and $rows.Count) { $rows | Format-Table -AutoSize -Wrap | Out-String -Width 250 }
}
