# Resolve one complete JDK, then let ProofRunKit run and report the commands.
[CmdletBinding()]
param(
    [string]$ProofRunKit = 'prk',
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '.prk-test')
)
$ErrorActionPreference = 'Stop'
$compiler = $null
$runtime = $null
if ($env:JAVA_HOME) {
    $jdkBin = Join-Path $env:JAVA_HOME 'bin'
    $candidate = Join-Path $jdkBin 'javac.exe'
    $candidateRuntime = Join-Path $jdkBin 'java.exe'
    if ((Test-Path -LiteralPath $candidate -PathType Leaf) -and
        (Test-Path -LiteralPath $candidateRuntime -PathType Leaf)) {
        $compiler = $candidate
        $runtime = $candidateRuntime
    }
}
if (-not $compiler) {
    foreach ($command in @(Get-Command javac.exe -All -CommandType Application -ErrorAction SilentlyContinue)) {
        $candidateRuntime = Join-Path (Split-Path -Parent $command.Source) 'java.exe'
        if (Test-Path -LiteralPath $candidateRuntime -PathType Leaf) {
            $compiler = $command.Source
            $runtime = $candidateRuntime
            break
        }
    }
}
if (-not $compiler) {
    [Console]::Error.WriteLine('No complete JDK found. Set JAVA_HOME or add a JDK bin directory with javac.exe and java.exe to PATH.')
    exit 2
}

$output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
$compiler = (Resolve-Path -LiteralPath $compiler).ProviderPath -replace '\\', '/'
$runtime = (Resolve-Path -LiteralPath $runtime).ProviderPath -replace '\\', '/'
Write-Host "JDK compiler: $compiler"
& $ProofRunKit test --config (Join-Path $PSScriptRoot 'prk.tests.json') `
    --var "javac=$compiler" --var "java=$runtime" --var "work_dir=$($output -replace '\\', '/')" `
    --json-file (Join-Path $output 'results.json') --junit-file (Join-Path $output 'results.xml')
exit $LASTEXITCODE
