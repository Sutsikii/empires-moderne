# fn.sh dir 'name regex' [maxlines]
cd "${EMPIRES_WORK:-travail}"/out/$1/functions; grep -lE "^// name: .*($2)" * | head -${4:-6} | while read f; do echo "=== $f $(grep '^// name' $f)"; sed '1,/^\/\/ pseudocode: /d' $f | head -${3:-60}; done
