# SPDX-License-Identifier: Apache-2.0
param(
    [string]$Archive
)

$ErrorActionPreference = 'Stop'
$root = Join-Path (Split-Path -Parent $PSScriptRoot) '.toolchain'
$filename = 'g++-mipsel-none-elf-15.2.0.zip'
$expected = '8BA866E25C9826EE04AB4310365D264E3E73769E3738BB58AE38FD6740B7EE8D'
$marker = Join-Path $root 'archive.sha256'
$bin = Join-Path $root 'bin'
$required = @('bin/mipsel-none-elf-gcc.exe', 'bin/mipsel-none-elf-objcopy.exe',
              'libexec/gcc/mipsel-none-elf/15.2.0/cc1.exe')

if (!$Archive -and (Test-Path -LiteralPath $marker -PathType Leaf) -and
    (Get-Content -LiteralPath $marker -Raw).Trim() -eq $expected -and
    !($required | Where-Object { !(Test-Path -LiteralPath (Join-Path $root $_) -PathType Leaf) })) {
    Write-Output $bin
    return
}

New-Item -ItemType Directory -Path $root -Force | Out-Null
if (!$Archive) {
    $Archive = Join-Path $root $filename
    if (!(Test-Path -LiteralPath $Archive -PathType Leaf)) {
        $download = Join-Path $root ($filename + '.download')
        Invoke-WebRequest -UseBasicParsing -Uri ('https://static.grumpycoder.net/pixel/mips/' + $filename) -OutFile $download
        if ((Get-FileHash -LiteralPath $download -Algorithm SHA256).Hash -ne $expected) {
            throw 'Downloaded GCC archive has the wrong SHA-256.'
        }
        Move-Item -LiteralPath $download -Destination $Archive
    }
}

if ((Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash -ne $expected) {
    throw 'GCC archive has the wrong SHA-256.'
}
Expand-Archive -LiteralPath $Archive -DestinationPath $root -Force
if ($required | Where-Object { !(Test-Path -LiteralPath (Join-Path $root $_) -PathType Leaf) }) {
    throw 'GCC, objcopy or cc1 missing after toolchain extraction.'
}
Set-Content -LiteralPath $marker -Value $expected -Encoding ascii
Write-Output $bin
