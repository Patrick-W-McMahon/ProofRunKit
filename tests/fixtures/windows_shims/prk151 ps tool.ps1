$index = 0
foreach ($argument in $args) {
    $index++
    Write-Output ("arg" + $index + "=[" + $argument + "]")
}
Write-Output ("argc=" + $index)
exit 7
