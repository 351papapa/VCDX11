# Build VCDX11 (Pure Direct3D 8 to Direct3D 11 SM 5.0 FFP wrapper -> bin\d3d8.dll)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

function Write-EmbeddedHeader([string]$srcFile, [string]$outHeader, [string]$varName) {
    $bytes = [System.IO.File]::ReadAllBytes($srcFile)
    $sb = New-Object System.Text.StringBuilder
    [void]$sb.AppendLine('#pragma once')
    [void]$sb.AppendLine("// Auto-generated from $srcFile by build.ps1")
    [void]$sb.AppendLine('namespace vcdx11 {')
    [void]$sb.AppendLine("static const char ${varName}[$($bytes.Length + 1)] = {")
    for ($i = 0; $i -lt $bytes.Length; $i += 20) {
        $end = [Math]::Min($i + 20, $bytes.Length)
        $chunk = for ($j = $i; $j -lt $end; $j++) { $bytes[$j].ToString() }
        [void]$sb.AppendLine("    $($chunk -join ','),")
    }
    [void]$sb.AppendLine('    0')
    [void]$sb.AppendLine('};')
    [void]$sb.AppendLine('} // namespace vcdx11')
    [System.IO.File]::WriteAllText($outHeader, $sb.ToString(), (New-Object System.Text.UTF8Encoding($false)))
    Write-Host "Generated $(Split-Path -Leaf $outHeader) ($($bytes.Length) bytes)"
}

# 1. Embed FFP SM 5.0 HLSL source
Write-EmbeddedHeader (Join-Path $root 'src\shaders\ffp_sm5.hlsl') (Join-Path $root 'src\shaders\FfpShaderSource.h') 'kFfpSm5HlslSource'

# 2. Build Release|Win32 d3d8.dll
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = & $vswhere -latest -prerelease -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild.exe not found via vswhere.exe' }

& $msbuild (Join-Path $root 'VCDX11.vcxproj') /p:Configuration=Release /p:Platform=Win32 /m /v:minimal
if ($LASTEXITCODE -ne 0) { throw "MSBuild failed with exit code $LASTEXITCODE" }

$dllPath = Join-Path $root 'bin\d3d8.dll'
if (-not (Test-Path $dllPath)) { throw "Expected output missing: $dllPath" }
$fi = Get-Item $dllPath
Write-Host "Build OK: $dllPath ($($fi.Length) bytes)"
