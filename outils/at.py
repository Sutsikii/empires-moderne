import json,sys,os
# at.py addr... : fonction contenant l'adresse, lue dans les fichiers déjà écrits
L=[]
for l in open(os.environ.get('EMPIRES_WORK','travail')+'/out/exe/decompile-journal.jsonl'):
    try: j=json.loads(l)
    except Exception: continue
    for r in (j.get('body') or {}).get('ranges') or []: L.append((int(r['start'],16),int(r['end'],16),j['address']))
for a in sys.argv[1:]:
    x=int(a,16); print(a,[f for s,e,f in L if s<=x<=e])
