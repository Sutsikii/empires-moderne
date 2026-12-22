# Fabrique le zip à envoyer à un pote. À lancer sur le PC de celui qui a le relais.
#   assembler.ps1 -Reglages SansBord.ini -Sortie Empires-entre-potes.zip
# Le module vient de module\build.sh ; -Module indique un d3d8.dll rangé ailleurs.
# Le SansBord.ini donné contient l'adresse publique et le mot de passe du relais : ne pas publier le zip.
param([Parameter(Mandatory)][string]$Reglages, [Parameter(Mandatory)][string]$Sortie,
      [string]$Module)
$ErrorActionPreference = 'Stop'
if (-not $Module) { $Module = Join-Path (Split-Path $PSScriptRoot) 'module\d3d8.dll' }
$ini = [IO.File]::ReadAllText((Resolve-Path -LiteralPath $Reglages).ProviderPath)
if ($ini -notmatch '(?m)^Relais=\S') { throw 'Relais est vide dans ce SansBord.ini.' }
if ($ini -match '(?m)^Relais=(192\.168\.|10\.|127\.)') { throw 'Relais est une adresse locale : un pote ne pourra pas la joindre.' }
$Sortie = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Sortie)

$temp = Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid())
$racine = Join-Path $temp 'Empires-entre-potes'
$fichiers = Join-Path $racine 'fichiers'
try {
    [void](New-Item -ItemType Directory -Path $fichiers)
    Copy-Item -LiteralPath $Module -Destination (Join-Path $fichiers 'd3d8.dll')
    Copy-Item -LiteralPath $Reglages -Destination (Join-Path $fichiers 'SansBord.ini')
    Copy-Item -LiteralPath (Join-Path (Split-Path $PSScriptRoot) 'module\Langues') -Destination $fichiers -Recurse
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'installer.ps1') -Destination $fichiers
    foreach ($f in 'Installer.bat', 'Desinstaller.bat', 'LISEZ-MOI.txt') { Copy-Item -LiteralPath (Join-Path $PSScriptRoot $f) -Destination $racine }
    $guide = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'POUR-CLAUDE.md'))
    $guide = $guide.Replace('{{SHA256}}', (Get-FileHash -LiteralPath $Module -Algorithm SHA256).Hash)
    [IO.File]::WriteAllText((Join-Path $racine 'POUR-CLAUDE.md'), $guide, (New-Object Text.UTF8Encoding $true))
    Compress-Archive -Path $racine -DestinationPath $Sortie -Force
    Write-Host "Prêt : $Sortie"
} finally {
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Recurse -Force }
}
