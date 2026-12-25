$files = Get-ChildItem "D:\desarrollos\ABDSynths\ABDJUNiO601\Source\UI\WebUI\css" -File | Sort-Object Name
foreach ($f in $files) {
    $lines = (Get-Content $f.FullName | Measure-Object -Line).Lines
    Write-Output ("{0}: {1} lines" -f $f.Name, $lines)
}
