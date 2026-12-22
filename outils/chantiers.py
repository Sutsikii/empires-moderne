# Écrit docs/chantiers.md à partir de desc.py. À lancer depuis la racine du dépôt.
from desc import CH
ETAT = dict(test='Écrit, à valider', todo='À faire', done='Validé', stop='Mis de côté')
o = ['# Les chantiers', '', 'Constats tirés de la lecture du code, sauf mention contraire. Ce fichier est produit par `outils/chantiers.py`.', '']
for i, w in enumerate(CH, 1):
    o += [f"## {i}. {w['n']}", '', f"**État :** {ETAT[w['s']]}", '', f"**Le problème.** {w['pb']}", '', f"**Dans le code.** {w['ev']}", '',
          f"**La suite.** {w['fx']}", '', '**Cases concernées :** ' + ', '.join(f'`{c}`' for c in w['c']), '']
    if w['u']: o += [f"[{w['un']}]({w['u']})", '']
open('docs/chantiers.md', 'w', encoding='utf8').write('\n'.join(o))
