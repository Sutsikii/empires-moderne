# autonome.py SORTIE.html : la carte en un seul fichier, qui s'ouvre d'un double-clic.
import os, sys
C = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'carte')
lire = lambda n: open(os.path.join(C, n), encoding='utf8').read()
js = lambda n: lire(n).replace('</', '<\\/')
t = lire('index.html')
for a, b in (("await(await fetch('fonctions.json')).json()", 'DATA_FN'),
             ("fetch('carte.json').then(r=>r.json())", 'Promise.resolve(DATA_CARTE)'),
             ('<script>', '<script>const DATA_CARTE=' + js('carte.json') + ',DATA_FN=' + js('fonctions.json') + ';')):
    assert t.count(a) == 1, a
    t = t.replace(a, b)
open(sys.argv[1], 'w', encoding='utf8').write(t)
