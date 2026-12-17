param([switch]$Native)

# Native Windows installer for this Bend 2 fork.
# Requires Bun on PATH (https://bun.sh). Writes bend.cmd next to bun.exe,
# or with -Native builds bend.exe: one executable with base.bend, the
# effect sources, bendtt.lean and the guide embedded.

$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$main = Join-Path $here "bend2\main.ts"
if (-not (Test-Path $main)) {
  throw "bend2\main.ts not found next to install.ps1"
}

$bun = Get-Command bun -ErrorAction SilentlyContinue
if (-not $bun) {
  $fallback = Join-Path $env:USERPROFILE ".bun\bin\bun.exe"
  if (Test-Path $fallback) {
    $env:PATH = "$(Split-Path $fallback);$env:PATH"
    $bun = Get-Command bun
  }
}
if (-not $bun) {
  throw "Bun is not on PATH. Install it from https://bun.sh then re-run install.ps1"
}

$binDir = Split-Path $bun.Source
if ($Native) {
  $exe = Join-Path $binDir "bend.exe"
  Push-Location $here
  try {
    & bun build --compile bend2/main.ts --outfile $exe `
      --asset bend2/base.bend --asset bend2/effs `
      --asset bend2/bendtt.lean --asset guide
    if ($LASTEXITCODE -ne 0) {
      throw "bun build --compile failed ($LASTEXITCODE)"
    }
  } finally {
    Pop-Location
  }
  Write-Host "Installed $exe"
} else {
  $cmd = Join-Path $binDir "bend.cmd"
  $mainEsc = $main.Replace("%", "%%")
  @(
    "@echo off"
    "setlocal"
    "bun `"$mainEsc`" %*"
  ) | Set-Content -Path $cmd -Encoding ASCII
  Write-Host "Installed $cmd"
}

Write-Host "Make sure $binDir is on PATH, then run: bend version"
if ($env:CUDA_PATH) {
  $cudaBin = Join-Path $env:CUDA_PATH "bin\x64"
  Write-Host "CUDA 13.x: put $cudaBin on PATH so nvrtc64_130_0.dll loads."
  Write-Host "A GPU build delay-loads that DLL from CUDA_PATH when the directory exists at link time."
}
try {
  & bun $main version
} catch {
  Write-Host "bend version failed: $_"
}
