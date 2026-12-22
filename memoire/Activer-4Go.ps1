# Crée Empires_DMW_4Go.exe, une copie du jeu qui peut utiliser 4 Go de mémoire au lieu de 2.
# Le programme d'origine n'est pas modifié. Pour revenir en arrière, supprimer la copie.
param([string]$Dossier = '.')
$ErrorActionPreference = 'Stop'

$source = Join-Path (Resolve-Path -LiteralPath $Dossier).ProviderPath 'Empires_DMW.exe'
$copie = Join-Path (Split-Path $source) 'Empires_DMW_4Go.exe'
if (-not (Test-Path -LiteralPath $source)) { throw "Empires_DMW.exe est introuvable dans $Dossier" }

$octets = [IO.File]::ReadAllBytes($source)
$pe = [BitConverter]::ToInt32($octets, 0x3C)
if ($octets[0] -ne 0x4D -or $octets[1] -ne 0x5A -or [BitConverter]::ToUInt32($octets, $pe) -ne 0x4550) {
    throw "Ce fichier n'est pas un programme Windows."
}
# Seule la version étudiée est acceptée : programme 32 bits de cette taille et de cette date.
$machine = [BitConverter]::ToUInt16($octets, $pe + 4)
$date = [BitConverter]::ToUInt32($octets, $pe + 8)
if ($machine -ne 0x14C -or $octets.Length -ne 4689920 -or $date -ne 1096291969) {
    throw "Version du jeu différente de GOG 1.3 : rien n'a été fait."
}
# 0x20 : le programme accepte les adresses au-dessus de 2 Go.
$octets[$pe + 22] = $octets[$pe + 22] -bor 0x20
[IO.File]::WriteAllBytes($copie, $octets)
Write-Host "Prêt : $copie"
