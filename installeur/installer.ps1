# Installe, vérifie ou retire le module « entre potes » d'Empires: Dawn of the Modern World.
#   installer.ps1                    installe, puis propose de lancer le jeu
#   installer.ps1 -Verifier          regarde tout, ne change rien
#   installer.ps1 -Desinstaller      retire le module et remet ce qu'il y avait avant
#   -Jeu "C:\...\Empires"            dossier du jeu, si la recherche ne le trouve pas
#   -SansQuestion                    ne pose aucune question et ne lance pas le jeu
# Seuls d3d8.dll, SansBord.ini et le dossier Langues sont ajoutés à côté du jeu, et Windows note de ne pas agrandir son image.
# Aucun fichier du jeu n'est modifié.
param([string]$Jeu, [switch]$Verifier, [switch]$Desinstaller, [switch]$SansQuestion, [switch]$Appliquer)
$ErrorActionPreference = 'Stop'

$Exe = 'Empires_DMW.exe'
$Module = 'd3d8.dll'
$Reglages = 'SansBord.ini'
$Langues = 'Langues'
$Sauvegarde = 'd3d8.dll.avant-potes'
$TailleExe = 4689920          # version 1.3, celle de GOG
$DateExe = 1096291969
# Le jeu compare ces fichiers entre les joueurs : ils doivent être les mêmes chez tout le monde.
$Communs = @{
    'Low-Level Engine.dll' = '87B5383729BB3820AD90AFD68CC37E5736314BCC884D2D23AF5286E0EC1A7545'
    'sxlrt233.dll'         = '9978BB72DCCFB5454E4FFD8E28122516B1C7725E0DA6AAAAACBA112E0EC3155A'
    'TCP Protocol.dll'     = 'DC8CBD06A650C88EC64AEA476228C569BB1DDEBBF600026EE6DBDFB4AADDC215'
}

function Bien($t) { Write-Host "  [OK] $t" -ForegroundColor Green }
function Attention($t) { Write-Host "  [!]  $t" -ForegroundColor Yellow }
function Empreinte($f) { (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash }

function Est-LeModule($f) {
    if (-not (Test-Path -LiteralPath $f)) { return $false }
    [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($f)).Contains('SansBord.ini')
}

function Bonne-Version($dossier) {
    $o = [IO.File]::ReadAllBytes((Join-Path $dossier $Exe))
    if ($o.Length -ne $TailleExe) { return $false }
    [BitConverter]::ToUInt32($o, [BitConverter]::ToInt32($o, 0x3C) + 8) -eq $DateExe
}

# ---- Trouver le jeu ----
function Chercher-Jeu {
    $pistes = New-Object Collections.Generic.List[string]
    # Le zip a peut-être été extrait dans le dossier du jeu.
    $d = $PSScriptRoot
    for ($i = 0; $i -lt 3 -and $d; $i++) { $d = Split-Path $d; if ($d) { $pistes.Add($d) } }
    foreach ($cle in 'HKLM:\SOFTWARE\WOW6432Node\GOG.com\Games\*', 'HKLM:\SOFTWARE\GOG.com\Games\*') {
        Get-ItemProperty $cle -ErrorAction SilentlyContinue | ForEach-Object { if ($_.path) { $pistes.Add($_.path) } }
    }
    foreach ($r in 'HKLM:\SOFTWARE\WOW6432Node', 'HKLM:\SOFTWARE', 'HKCU:\SOFTWARE') {
        Get-ItemProperty "$r\Microsoft\Windows\CurrentVersion\Uninstall\*" -ErrorAction SilentlyContinue |
            Where-Object { $_.DisplayName -like '*Empires*' -and $_.InstallLocation } |
            ForEach-Object { $pistes.Add($_.InstallLocation) }
    }
    $racines = @()
    foreach ($disque in [IO.DriveInfo]::GetDrives()) {
        if ($disque.DriveType -ne 'Fixed' -or -not $disque.IsReady) { continue }
        foreach ($s in '', 'Games', 'Jeux', 'GOG Games', 'Program Files', 'Program Files (x86)', 'Program Files\GOG Galaxy\Games',
                       'Program Files (x86)\GOG Galaxy\Games', 'Program Files (x86)\Activision', 'Program Files\Activision') {
            $racines += Join-Path $disque.Name $s
        }
    }
    foreach ($s in 'Desktop', 'MyDocuments', 'UserProfile') { $racines += [Environment]::GetFolderPath($s) }
    $racines += Join-Path ([Environment]::GetFolderPath('UserProfile')) 'Downloads'
    foreach ($r in $racines) {
        if (-not $r) { continue }
        Get-ChildItem -LiteralPath $r -Directory -Filter '*Empires*' -ErrorAction SilentlyContinue | ForEach-Object {
            $pistes.Add($_.FullName)
            Get-ChildItem -LiteralPath $_.FullName -Directory -ErrorAction SilentlyContinue | ForEach-Object { $pistes.Add($_.FullName) }
        }
    }
    $pistes | ForEach-Object { $_.Trim('"').TrimEnd('\') } |
        Where-Object { $_ -and (Test-Path -LiteralPath (Join-Path $_ $Exe)) } | Sort-Object -Unique
}

function Choisir-Jeu {
    if ($Jeu) {
        $d = $Jeu.Trim('"').TrimEnd('\')
        if (Test-Path -LiteralPath $d -PathType Leaf) { $d = Split-Path $d }
        if (-not (Test-Path -LiteralPath (Join-Path $d $Exe))) { throw "$Exe est introuvable dans $d" }
        return $d
    }
    $trouves = @(Chercher-Jeu)
    if ($trouves.Count -eq 1) { return $trouves[0] }
    if ($trouves.Count -gt 1) {
        Write-Host "`nLe jeu est installé à plusieurs endroits :"
        for ($i = 0; $i -lt $trouves.Count; $i++) { Write-Host "  $($i + 1). $($trouves[$i])" }
        if ($SansQuestion) { throw 'Relance avec -Jeu "dossier" pour dire lequel utiliser.' }
        do { $n = (Read-Host 'Tape le numéro de celui que tu utilises') -as [int] } until ($n -ge 1 -and $n -le $trouves.Count)
        return $trouves[$n - 1]
    }
    if ($SansQuestion) { throw 'Jeu introuvable. Relance avec -Jeu "dossier du jeu".' }
    Write-Host "`nJe n'ai pas trouvé le jeu tout seul. Montre-moi le fichier $Exe dans la fenêtre qui s'ouvre."
    Add-Type -AssemblyName System.Windows.Forms
    $f = New-Object Windows.Forms.OpenFileDialog
    $f.Title = "Où est $Exe ?"
    $f.Filter = "Empires|$Exe"
    if ($f.ShowDialog() -ne 'OK') { throw 'Aucun jeu choisi, rien n''a été changé.' }
    Split-Path $f.FileName
}

# ---- Vérifications ----
function Verifier-Jeu($dossier) {
    if (-not (Bonne-Version $dossier)) {
        throw "Ce n'est pas la version 1.3 du jeu (celle de GOG). Le module ne marche qu'avec elle, rien n'a été changé."
    }
    Bien 'Version 1.3 du jeu'
    foreach ($f in $Communs.Keys) {
        $p = Join-Path $dossier $f
        if (-not (Test-Path -LiteralPath $p) -or (Empreinte $p) -ne $Communs[$f]) {
            Attention "$f n'est pas le même que chez ton pote : le jeu risque de refuser la partie."
        }
    }
    $sac = Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\CI\Policy' -ErrorAction SilentlyContinue
    if ($sac -and $sac.VerifiedAndReputablePolicyState -eq 1) {
        Attention 'Le « Contrôle intelligent des applications » de Windows est activé : il peut bloquer le module, qui n''est pas signé.'
    }
}

function Lire-Reglage($nom) {
    foreach ($l in [IO.File]::ReadAllLines((Join-Path $PSScriptRoot $Reglages))) {
        if ($l -match "^\s*$nom\s*=\s*(.*?)\s*$") { return $Matches[1] }
    }
    ''
}

# Se présente au relais comme le fait le jeu (voir relais/relais.py).
function Verifier-Relais {
    $adresse = Lire-Reglage 'Relais'
    if (-not $adresse) { Attention 'Aucun relais dans SansBord.ini : le jeu entre potes est désactivé.'; return }
    $nom, $port = $adresse -split ':'
    if (-not $port) { $port = 33330 }
    $udp = New-Object Net.Sockets.UdpClient
    $tcp = New-Object Net.Sockets.TcpClient([Net.Sockets.AddressFamily]::InterNetwork)
    try {
        $ip = [Net.Dns]::GetHostAddresses($nom) | Where-Object { $_.AddressFamily -eq 'InterNetwork' } | Select-Object -First 1
        if (-not $ip) { throw 'nom introuvable' }
        $p = New-Object byte[] 40
        $hasard = [Guid]::NewGuid().ToByteArray()
        $secret = [Text.Encoding]::ASCII.GetBytes((Lire-Reglage 'MotDePasse'))
        0x45, 0x50, 1, 1 | ForEach-Object { $i = 0 } { $p[$i++] = $_ }
        [Array]::Copy($hasard, 0, $p, 4, 16)
        [Array]::Copy($secret, 0, $p, 20, [Math]::Min(16, $secret.Length))
        $udp.Connect($ip, [int]$port)
        $udp.Client.ReceiveTimeout = 1000
        $etat = -1
        for ($i = 0; $i -lt 5 -and $etat -lt 0; $i++) {
            try {
                [void]$udp.Send($p, $p.Length)
                $de = New-Object Net.IPEndPoint([Net.IPAddress]::Any, 0)
                $r = $udp.Receive([ref]$de)
                if ($r.Length -ge 5 -and $r[3] -eq 2) { $etat = $r[4] }
            } catch { Start-Sleep -Milliseconds 200 }
        }
        switch ($etat) {
            0 { Bien 'Le relais répond (UDP)' }
            2 { Attention 'Le relais refuse le mot de passe : demande un zip à jour à ton pote.' }
            -1 { Attention "Le relais ne répond pas en UDP : il est arrêté, ou une box ou un pare-feu bloque le port $port." }
            default { Attention "Le relais refuse la connexion (code $etat)." }
        }
        if ($tcp.ConnectAsync($ip, [int]$port).Wait(4000)) { Bien 'Le relais répond (TCP)' } else { throw 'délai dépassé' }
    } catch {
        Attention "Relais injoignable ($adresse) : $($_.Exception.GetBaseException().Message)"
    } finally { $udp.Close(); $tcp.Close() }
}

function Est-Installe($dossier) {
    foreach ($f in $Module, $Reglages) {
        $a = Join-Path $dossier $f
        if (-not (Test-Path -LiteralPath $a) -or (Empreinte $a) -ne (Empreinte (Join-Path $PSScriptRoot $f))) { return $false }
    }
    $true
}

# ---- Changements dans le dossier du jeu ----
function Mettre($dossier) {
    $dll = Join-Path $dossier $Module
    # Une autre d3d8.dll était là (dgVoodoo par exemple) : on la garde de côté.
    if ((Test-Path -LiteralPath $dll) -and -not (Est-LeModule $dll)) {
        Move-Item -LiteralPath $dll -Destination (Join-Path $dossier $Sauvegarde) -Force
    }
    foreach ($f in $Module, $Reglages) {
        $a = Join-Path $dossier $f
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot $f) -Destination $a -Force
        Unblock-File -LiteralPath $a
    }
    $textes = Join-Path $PSScriptRoot $Langues
    if (Test-Path -LiteralPath $textes) { Copy-Item -LiteralPath $textes -Destination $dossier -Recurse -Force }
}

function Retirer($dossier) {
    $dll = Join-Path $dossier $Module
    if (Est-LeModule $dll) { Remove-Item -LiteralPath $dll -Force }
    $ini = Join-Path $dossier $Reglages
    if (Test-Path -LiteralPath $ini) { Remove-Item -LiteralPath $ini -Force }
    $textes = Join-Path $dossier $Langues
    if (Test-Path -LiteralPath $textes) { Remove-Item -LiteralPath $textes -Recurse -Force }
    $avant = Join-Path $dossier $Sauvegarde
    if ((Test-Path -LiteralPath $avant) -and -not (Test-Path -LiteralPath $dll)) { Move-Item -LiteralPath $avant -Destination $dll }
}

function Peut-Ecrire($dossier) {
    $essai = Join-Path $dossier ([Guid]::NewGuid().ToString() + '.tmp')
    try { [IO.File]::WriteAllText($essai, ''); Remove-Item -LiteralPath $essai; $true } catch { $false }
}

function Changer($dossier) {
    if (Peut-Ecrire $dossier) {
        if ($Desinstaller) { Retirer $dossier } else { Mettre $dossier }
    } else {
        Write-Host '  Windows va demander ton autorisation, car le jeu est dans un dossier protégé.'
        $a = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Appliquer -Jeu "{1}"' -f $PSCommandPath, $dossier
        if ($Desinstaller) { $a += ' -Desinstaller' }
        try { $p = Start-Process powershell.exe -ArgumentList $a -Verb RunAs -WindowStyle Hidden -Wait -PassThru }
        catch { throw 'Autorisation refusée, rien n''a été changé.' }
        if ($p.ExitCode) { throw "La copie dans $dossier a échoué." }
    }
    # Windows garde parfois une copie personnelle des réglages, qui passerait avant la nouvelle.
    if ($env:LOCALAPPDATA) {
        $ombre = Join-Path $env:LOCALAPPDATA ('VirtualStore' + ($dossier -replace '^[A-Za-z]:', '') + "\$Reglages")
        if (Test-Path -LiteralPath $ombre) { Remove-Item -LiteralPath $ombre -Force }
    }
}

# Sans cela, si Windows agrandit l'affichage (125 %, 150 %), le jeu ne voit pas la vraie taille de l'écran.
# C'est la case « Remplacer le comportement PPP élevé » des propriétés du programme, pour cet utilisateur seulement.
function Regler-Affichage($dossier) {
    $cle = 'HKCU:\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers'
    $nom = Join-Path $dossier $Exe
    $avant = ''
    $k = Get-Item -LiteralPath $cle -ErrorAction SilentlyContinue
    if ($k) { $avant = [string]$k.GetValue($nom, '') }
    $mots = @($avant -split '\s+' | Where-Object { $_ -and $_ -ne '~' })
    if ($Desinstaller) {
        if ($mots -notcontains 'HIGHDPIAWARE') { return }
        $mots = @($mots | Where-Object { $_ -ne 'HIGHDPIAWARE' })
    } else {
        if ($mots -match 'DPI') { return }          # déjà réglé par le joueur
        $mots += 'HIGHDPIAWARE'
        if (-not $k) { [void](New-Item -Path $cle -Force) }
    }
    if ($mots) { [void](New-ItemProperty -LiteralPath $cle -Name $nom -Value ('~ ' + ($mots -join ' ')) -Force) }
    else { [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($cle.Substring(6), $true).DeleteValue($nom, $false) }
}

# Seule la copie du jeu à changer compte. Un programme dont Windows cache le chemin est pris au sérieux.
function Jeux-Ouverts($dossier) {
    Get-Process -Name 'Empires_DMW' -ErrorAction SilentlyContinue |
        Where-Object { -not $_.Path -or (Split-Path $_.Path) -eq $dossier }
}

function Fermer-Jeu($dossier) {
    while ($p = @(Jeux-Ouverts $dossier)) {
        if ($SansQuestion) { throw 'Le jeu est ouvert (parfois sans fenêtre). Ferme-le, puis relance.' }
        Attention 'Le jeu est ouvert, peut-être sans fenêtre visible.'
        if ((Read-Host 'Je le ferme ? Une partie en cours serait perdue (o/n)') -notmatch '^\s*[oOyY]') { throw 'Ferme le jeu, puis relance l''installation.' }
        $p | Stop-Process -Force
        Start-Sleep -Seconds 1
    }
}

try {
    if ($Appliquer) {                 # deuxième passage, avec les droits administrateur
        if ($Desinstaller) { Retirer $Jeu } else { Mettre $Jeu }
        exit 0
    }
    Write-Host "`n=== Empires entre potes ===`n"
    foreach ($f in $Module, $Reglages) {
        if (-not (Test-Path -LiteralPath (Join-Path $PSScriptRoot $f))) { throw "$f manque à côté de l'installateur. Extrais tout le zip, et regarde si ton antivirus l'a retiré." }
    }
    $dossier = Choisir-Jeu
    Write-Host "Jeu : $dossier"

    if ($Desinstaller) {
        Fermer-Jeu $dossier
        Changer $dossier
        Regler-Affichage $dossier
        if (Est-LeModule (Join-Path $dossier $Module)) { throw 'Le module est toujours là.' }
        Bien 'Module retiré, le jeu est comme avant'
        exit 0
    }
    Verifier-Jeu $dossier
    if ($Verifier) {
        if (Est-Installe $dossier) { Bien 'Module installé' }
        elseif (Est-LeModule (Join-Path $dossier $Module)) { Attention 'Module installé, mais les fichiers ou les réglages diffèrent de ce zip' }
        else { Attention 'Module pas installé' }
        Verifier-Relais
        exit 0
    }
    Fermer-Jeu $dossier
    Changer $dossier
    if (-not (Est-Installe $dossier)) { throw 'Les fichiers ne sont pas arrivés dans le jeu. Ton antivirus les a peut-être retirés.' }
    Regler-Affichage $dossier
    Bien 'Module installé'
    Verifier-Relais
    Write-Host @"

C'est prêt.
  Rejoindre : Multiplayer, puis « Join By IP Address », et tape le code à six chiffres de ton pote.
  Inviter   : crée la partie, puis « Show my IP address » affiche ton code à toi.

"@
    if (-not $SansQuestion -and (Read-Host 'Lancer le jeu maintenant ? (o/n)') -match '^\s*[oOyY]') {
        Start-Process -FilePath (Join-Path $dossier $Exe) -WorkingDirectory $dossier
    }
    exit 0
} catch {
    Write-Host "`n  [ERREUR] $($_.Exception.Message)`n" -ForegroundColor Red
    exit 1
}
