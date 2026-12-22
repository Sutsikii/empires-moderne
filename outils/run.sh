#!/bin/sh
# run.sh "Empires_DMW.exe" exe : décompile un programme du jeu avec REA et Ghidra.
# Variables : GHIDRA_INSTALL_DIR, JAVA_HOME (JDK 25), REA (commande rea), EMPIRES_WORK.
set -e
E="${EMPIRES_WORK:-travail}"
export REA_GHIDRA_STARTUP_TIMEOUT_MS=3600000
mkdir -p "$E/out"
"${REA:-rea}" decompile-all "$E/bin/$1" --output "$E/out/$2" --provider ghidra --json > "$E/$2.json"
