# Attribue chaque fonction de l'exe à une classe d'origine.
import os; E=os.environ.get('EMPIRES_WORK','travail')
import json,re,collections,bisect,os,sys,glob
from dom import dom
O=E+'/out/exe/'
def load(o):
    ix=json.load(open(f'{E}/out/{o}/decompile-index.json'))['functions']; r={}
    for f in ix:
        b=f.get('body') or {}; sz=sum(int(x['end'],16)-int(x['start'],16)+1 for x in (b.get('ranges') or []))
        if f['address'][:2]!='0x': continue
        r[int(f['address'],16)] =dict(n=f['name'],st=f['status'],sz=sz,p=f.get('relative_path'))
    return r
F=load('exe'); print(len(F),collections.Counter(v['st'] for v in F.values()))
r=json.load(open(E+'/rtti_exe.json'))
def short(n):
    m=re.fullmatch(r'\.\?A[VU](\w+)@@',n)
    if m: return m.group(1)
    m=re.fullmatch(r'\.\?A[VU](\w+)@(\w+)@@',n)
    if m: return m.group(2)
    m=re.match(r'\.\?A[VU]\?\$(\w+)@[VU]?([A-Z]\w+)',n)   # gabarit
    if m: return 'T:'+m.group(1)
cls={}
depth=lambda n:len(r['bases'].get(n,[]))
vf=collections.defaultdict(list)
vtaddr={}
for n,l in r['vt'].items():
    for off,a,fs in l:
        vtaddr[a]=n
        for x in fs: vf[x].append(n)
own={};how={}
for a,ns in vf.items():
    if a not in F: continue
    ns=set(ns)
    b=min(ns,key=lambda n:(depth(n),n))
    if len(ns)>40 and F[a]['sz']<12: continue       # bouchons partagés
    s=short(b)
    if s and not s.startswith('T:'): own[a]=s;how[a]='v'
src=collections.defaultdict(set); refs={}; callers=collections.defaultdict(set); body={}
srcre=re.compile(r's_C__EMPIRES_PATCH1_(\w+?)_([A-Za-z]+)_cpp|s_C__EMPIRES_PATCH1_\w+')
for a,v in F.items():
    if v['st']!='written': continue
    t=open(O+v['p'],encoding='utf8',errors='replace').read(); t=t[t.find('// pseudocode: '):]; t=t[t.find('\n'):]
    body[a]=t
    for m in re.findall(r'FUN_([0-9a-f]{8})',t):
        m=int(m,16)
        if m!=a: callers[m].add(a)
    if a not in own:
        L=[vtaddr[int(x,16)] for x in re.findall(r'=\s*&?\w*?_([0-9a-f]{8})\b',t) if int(x,16) in vtaddr]
        L=[short(x) for x in L]; L=[x for x in L if x and not x.startswith('T:')]
        if not L: L=re.findall(r'=\s*&(\w+)::_?vftable_?',t)
        if L: own[a]=L[-1];how[a]='c'
st=collections.Counter(how.values());print(st,sum(len(x) for x in body.values()))
json.dump(dict(own={hex(k):v for k,v in own.items()},how={hex(k):v for k,v in how.items()}),open(E+'/own0.json','w'))
S=sorted(F); known=[a for a in S if a in own]
# écart entre ancres
g=[0,0,0]
for i,a in enumerate(S):
    if a in own: continue
    j=bisect.bisect(known,a); l=own[known[j-1]] if j else None; h=own[known[j]] if j<len(known) else None
    g[0 if l==h else 1 if l and h and dom(l)==dom(h) else 2]+=1
print('meme classe, meme domaine, different',g)
import random
#print([own[a] for a in known[:3000:25]])
# analyse des trous
seq=[(a,own[a],how[a]) for a in known]
# étendue de chaque classe (fonctions 'v' et 'c')
print('zone sdk',sum(a>=0x7a7000 for a in S),'zone debut',sum(a<0x433000 for a in S), 'ancres <433000',sum(a<0x433000 for a in known))
gap=[]
for x,y in zip(known,known[1:]):
    n=bisect.bisect(S,y)-bisect.bisect(S,x)-1
    if n>60: gap.append((n,hex(x),own[x],hex(y),own[y]))
print(sorted(gap,reverse=True)[:40])
print([ (hex(a),own[a]) for a in known if a>0x7a0000][:40])
i=bisect.bisect(S,0x6b0000)
print([(hex(a),own.get(a),how.get(a),F[a]['sz']) for a in S[i:i+60]])
print('taille totale',sum(v['sz'] for v in F.values()), 'thunk', sum(1 for v in F.values() if v['sz']<=6))
