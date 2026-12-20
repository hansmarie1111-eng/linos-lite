# LinOS-Lite portable test runner for Windows without admin rights.
#
# Detects a usable toolchain (MSYS2 UCRT64 GCC, NASM, GNU make, Python with
# the unicorn package), then runs: make clean && make && make test
#
# Usage (PowerShell):
#   .\run-tests.ps1
#
# If the MSYS2 default location (C:\msys64) is not present, set:
#   $env:MSYS_ROOT = "C:\Users\you\msys64"   # install MSYS2 anywhere you can write

$ErrorActionPreference = "Stop"

$Msys = if ($env:MSYS_ROOT) { $env:MSYS_ROOT } else { "C:\msys64" }
$Make  = "C:\msys64\usr\bin\make.exe"
$Cc    = "$Msys\ucrt64\bin\gcc.exe"
$Ld    = "$Msys\ucrt64\bin\ld.exe"
$Nasm  = "$Msys\clang64\bin\nasm.exe"

function Fail($msg) {
    Write-Host "[ERROR] $msg"
    Write-Host "No-admin install path: download MSYS2 (https://www.msys2.org), run the"
    Write-Host "installer and choose a folder you can write to (e.g. C:\Users\<you>\msys64)."
    Write-Host "Then inside MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-nasm make"
    Write-Host "and Python 3 + unicorn: pip install --user unicorn"
    exit 1
}

if (-not (Test-Path $Make)) { $cmd = Get-Command make -ErrorAction SilentlyContinue; if ($cmd) { $Make = $cmd.Source } else { Fail "make.exe not found ($Make)" } }
if (-not (Test-Path $Cc))  { Fail "gcc not found at $Cc - set \$env:MSYS_ROOT to your MSYS2 directory" }
if (-not (Test-Path $Ld))  { Fail "ld not found at $Ld" }
if (-not (Test-Path $Nasm)) { $cmd = Get-Command nasm -ErrorAction SilentlyContinue; if ($cmd) { $Nasm = $cmd.Source } else { Fail "nasm not found ($Nasm)" } }

$Py = $null
foreach ($candidate in @("py", "python", "python3")) {
    $cmd = Get-Command $candidate -ErrorAction SilentlyContinue
    if ($cmd) { $Py = $candidate; break }
}
if (-not $Py) { Fail "Python 3 not found" }

$unicornOk = & $Py -c "import unicorn" 2>$null
if ($LASTEXITCODE -ne 0) {
    Write-Host "Installing unicorn ..."
    & $Py -m pip install --user -q unicorn
    if ($LASTEXITCODE -ne 0) { Fail "pip install unicorn failed" }
}

# The Makefile derives CC/LD from TOOLBIN (?= so the environment wins),
# and respects NASM/PYTHON from the environment. TOOLBIN is the one knob
# that works for MSYS2 installations in non-default folders. Forward
# slashes: GNU make mangles backslashes in recipe expansions.
$env:TOOLBIN = ($Msys + '\ucrt64\bin') -replace '\\', '/'
$env:NASM    = $Nasm -replace '\\', '/'
$env:PYTHON  = $Py

Write-Host "make    = $Make"
Write-Host "gcc     = $Cc"
Write-Host "nasm    = $Nasm"
Write-Host "python  = $Py"

Set-Location $PSScriptRoot

Write-Host "`n=== make clean ==="
& $Make clean
Write-Host "`n=== make ==="
& $Make
Write-Host "`n=== make test ==="
& $Make test

Write-Host "`nPortable test gate complete: ALL TESTS PASS."
