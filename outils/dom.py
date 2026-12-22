import re
# domaine d'après le préfixe des noms de classes des développeurs. Ordre = priorité.
R=[
('ui',r'EEUIEGSE(?!A|xx)|EEUIECHKE|EEUIESPE|EEUIEPG'),
('net',r'EEUIEGS|EEUIELEGameSpy|EEUIEMS(Install)?GameSpy|EEGameSpy|EEMGameSpy|EEMBadGameSpy|EEPGS|GP|SB|GT2|EEUICPing|EEVoting|EEAFindGames|EEAJoinOrHost|EEABootClient|EEAServerMigration|EEUIEL[EA]?C?[A-Z]*|EEUIEHJ|EEPMultiplayer|EEMMigration|EEMPlayerSlot|EEMLagStatus|EEClient|EEServer|EEMessage$|NE[A-Z]|NEM|EEMCommGame|TCP|EEMEdict|EEBinaryChecksum|ESChecksum'),
('edit',r'EESE|EEUISE|EEUIFSE|EEUIFScenarioEditor|EEUISIE|EEUIEMSE|EEUIESE|EEUICEM|EEUIECE|EECampaignEditor|EEUIERM|EERMEditor|EEUILBCondition|EEUILBEffect|EEUIEEEES|EEUISCI|EEUIESIE|EEDSUI|EEAChangeEnvironment|EEALasso|EEAUndo|EEARedo'),
('camp',r'EESM|EESG|EEScenarioManager|EECampaign|EEUIEC(CC|SS|HK|PC)|EEUIESP|EEUIEPCEC|EEUITLObjectives|EEA(Add|Change|Remove|Increase|Decrease|HelpText|Save)\w*Objective|EEMEndCinematic|EEMFireScenario|EEUIBCamera|EEUnitTrigger|EEUnitSingleTrigger|EEUIESSE|EEVC|EEVictory|EEMedia'),
('ia',r'EEAI[A-Z]|EECP|EEArtificial|EEComputerPlayer|EEPath|EEAutoPath|EEGroupPath|AStar|EEInfluence|EEAG|EEPRRoad|EEUIEAI|EEIntelligence|EEWUnits'),
('cala',r'EECC|EECM[A-Z]|EECalamity|EEGlobalCalamity|EELocationCalamity|EEUnitCalamity|EEContagion|EELeprosy|EEPlague|EEFireFunctor|EEEcology|EEPlayerEffect|EEAreaEffect|EECUFO|EECivPowers|EEACH|EEAutoCast|EEMCastCal|EEACal|EEPCalamity|EEUPCPS|EEUPSelect'),
('son',r'SE[A-Z]|EESoundObject|EEMusic|EEAmbientSound|RTSSound|SampleData|MSS|Miles|EEUIEGSEMusic'),
('sauv',r'EESaveLoad|EEPSave|EEPChecksum|EEP(Player|World)|EEPUnit|EEASave|EEAQuickSave|EEMLoadOrSave|EEUIESLE|FSPersist|FSRestor|EEPSuggest|EEMLoadUnitData'),
('carte',r'EEMap|EETile|EETerrain|EECliff|EERandom|EERM|EEZone|EEZ|EETown|EEMiniMap|EEAMiniMap|RTSMap|RTSTile|RTSMiniMap|MMMap|EE\w*Clumps|HMUFractal|U2D|EETree|EEInGameTree|EEUUZone'),
('gfx',r'RTS\w*(Technique|States|Textures)|RTS(Effect|EIM|Env|Graph|Orbital|Render|Wind|Animation|UnitDepth|UnitTech|Tread|Wheel|Turret)|GE[A-Z]|DX8|EERO|EEROU|EERender|EEGraphics|EEGraphicO|EEGraphicE|EEFX|EEE[A-Z]|EEEffect|EEEnvir|EEDNew|EEAnimation|EEUnitPicker|EEColor|EECamera|EEBrightness|CBase|CUnknown|I[A-Z][a-z]|EETerrainEffect|Rasterizer|DX|EEAE|EEUIB3D|EEClumps'),
('ui',r'EEUI|UI[A-Z]|EEUserInterface|EEButton|EEDMouse|IS[A-Z]|EEAScroll|EEAMouse|EEACenter|EEHotKey'),
('unit',r'EEUC|EEUG|EEUU|EEUnit|EEPM|EEPF|EEPhysics|EEFO|EEFlee|EEF[A-Z][a-z]|EEFormation|EEGroup|EESelected|EESaved|EEActive|EEAnimal|EEHerd|EEGhost|EEDoppel|EEComplex|EEAir|EEGoal|EEHit|EETo|EEGraphicalGoal|RTSUnit|RTSPhysics|RTSDummy|RTSTUnit|EETUnit|EECU|EEDb|EEUPC|EEMelee'),
('mond',r'EEPlayer|EEHumanPlayer|EETeam|EECiv|EETech|RTSTech|RTSPlayer|EEWorld|RTSWorld|EEStarting|EEDatabase|EEPhoenix|EEPCiv|EEGameState|EEGameVariant|EEDataPre|EEEvent|EECheat|EEProtect'),
('cmd',r'EEM[A-Z]|EEA[A-Z]|EEAction|EEUnitAction'),
('sys',r'.*'),
]
NAMES=dict(gfx='Affichage et 3D',ui='Interface et menus',net='Multijoueur et réseau',ia='IA et recherche de chemin',unit='Unités et combat',cala='Pouvoirs et calamités',carte='Cartes et terrain',mond='Joueurs et civilisations',cmd='Ordres de jeu',edit='Éditeur de scénarios',camp='Campagnes',son='Son et musique',sauv='Sauvegardes',sys='Système et démarrage')
C=[(k,re.compile(r)) for k,r in R]
def dom(n):
    for k,r in C:
        if r.match(n): return k
