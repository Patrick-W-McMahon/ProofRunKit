# Opt-in example launcher; uses already-installed toolchains only.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [ValidateSet('rust', 'go')]
    [string]$Language,
    [string]$ProofRunKit = 'prk',
    [string]$Compiler,
    [string]$OutputDirectory,
    [ValidateSet('x86_64-pc-windows-msvc', 'i686-pc-windows-msvc')]
    [string]$RustTarget = 'x86_64-pc-windows-msvc',
    [string]$RustToolchain = 'stable-x86_64-pc-windows-msvc'
)
$ErrorActionPreference = 'Stop'
if (-not $OutputDirectory) {
    $OutputDirectory = "build/prk-$Language-example"
}
$output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
$config = Join-Path (Join-Path $PSScriptRoot $Language) 'prk.tests.json'
$oldGoRoot = $env:GOROOT
$oldAutoInstall = $env:RUSTUP_AUTO_INSTALL
try {
    $env:RUSTUP_AUTO_INSTALL = '0'
    if ($Compiler) {
        if (-not (Test-Path -LiteralPath $Compiler -PathType Leaf)) {
            throw "Compiler file not found: $Compiler"
        }
    } elseif ($Language -eq 'rust') {
        $rustup = Get-Command rustup.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($rustup) {
            $candidate = & $rustup.Source which --toolchain $RustToolchain rustc 2>$null
            if ($LASTEXITCODE -eq 0 -and $candidate -and (Test-Path -LiteralPath $candidate -PathType Leaf)) {
                $Compiler = $candidate
            } else {
                throw "Installed Rust toolchain '$RustToolchain' was not found by rustup. Select an installed toolchain or pass -Compiler to a standalone rustc.exe."
            }
        } else {
            $rust = Get-Command rustc.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($rust) { $Compiler = $rust.Source }
        }
    } else {
        if ($env:GOROOT) {
            $candidate = Join-Path $env:GOROOT 'bin/go.exe'
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { $Compiler = $candidate }
        }
        if (-not $Compiler) {
            $go = Get-Command go.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($go) { $Compiler = $go.Source }
        }
    }
    if (-not $Compiler) {
        throw "No $Language compiler found. Use an already-installed compiler or pass -Compiler with its full path."
    }
    # The selected Go executable locates its own distribution; avoid a stale GOROOT.
    if ($Language -eq 'go') { $env:GOROOT = $null }
    $compilerPath = (Resolve-Path -LiteralPath $Compiler).ProviderPath -replace '\\', '/'
    $prkArgs = @('test', '--config', $config,
        '--var', "compiler=$compilerPath", '--var', "work_dir=$($output -replace '\\', '/')",
        '--json-file', (Join-Path $output 'results.json'),
        '--junit-file', (Join-Path $output 'results.xml'))
    if ($Language -eq 'rust') { $prkArgs += @('--var', "target=$RustTarget") }
    & $ProofRunKit @prkArgs
    $result = $LASTEXITCODE
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    $result = 2
} finally {
    $env:GOROOT = $oldGoRoot
    $env:RUSTUP_AUTO_INSTALL = $oldAutoInstall
}
exit $result
