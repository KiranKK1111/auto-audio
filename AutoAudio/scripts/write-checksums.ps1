# Writes ..\SHA256SUMS.txt: the SHA-256 of every file of the release as it stands (sources, the two
# built pages, documents, the installer), without build folders, caches and node_modules.
# Run it after the last change of a release:  .\scripts\write-checksums.ps1
$ErrorActionPreference = 'Stop'
$top = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$skipFolders = 'build', 'build-deps', 'node_modules', 'obj', '.impeccable', '.git', '.claude'
$lines = Get-ChildItem $top -Recurse -File -Force |
    Where-Object {
        $relative = $_.FullName.Substring($top.Length + 1)
        $parts = $relative.Split('\')
        $_.Name -ne 'SHA256SUMS.txt' -and -not ($parts | Where-Object { $skipFolders -contains $_ })
    } |
    ForEach-Object { '{0} {1}' -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.FullName.Substring($top.Length + 1).Replace('\', '/') } |
    Sort-Object { $_.Substring(65) }
[IO.File]::WriteAllLines((Join-Path $top 'SHA256SUMS.txt'), [string[]]$lines)
"SHA256SUMS.txt: $(@($lines).Count) files"
