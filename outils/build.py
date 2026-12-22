import os; E=os.environ.get('EMPIRES_WORK','travail');SITE=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','carte')
import json,re,collections,bisect,sys,os
from dom import dom,NAMES
from desc import desc,NOTE,CH,READ,TEST,CMD,REG
OUT=E+'/out/'
def load(o):
    r={}
    for f in json.load(open(f'{OUT}{o}/decompile-index.json'))['functions']:
        if f['address'][:2]!='0x': continue
        b=f.get('body') or {}
        r[int(f['address'],16)]=dict(n=f['name'],st=f['status'],p=f.get('relative_path'),sz=sum(int(x['end'],16)-int(x['start'],16)+1 for x in b.get('ranges') or []))
    return r
def text(o,v):
    if v['st']!='written': return ''
    t=open(f'{OUT}{o}/'+v['p'],encoding='utf8',errors='replace').read(); return t[t.find('// pseudocode: '):]
def short(n):
    m=re.fullmatch(r'\.\?A[VU](\w+)@@',n) or re.fullmatch(r'\.\?A[VU]\w+@(\w+)@@',n)
    return m.group(1) if m else None
cells={}   # nom -> dict
def cell(n,mod,**k): return cells.setdefault(n,dict(n=n,mod=mod,fn=[],src='',**k))
MOD=['Empires_DMW.exe','Low-Level Engine.dll','DX8HRDisplay.dll et DX8HRTnLDisplay.dll','Default.dll','TCP Protocol.dll','Miles Sound System Mixer.dll','EDMW_ResSet.exe','fixreg.exe','Mss32.dll','sxlrt233.dll','Language.dll','Language2.dll']
tot=collections.Counter(); sure=0
# ---- exe
F=load('exe'); R=json.load(open(E+'/rtti_exe.json')); depth=lambda n:len(R['bases'].get(n,[]))
OK=re.compile(r'(EE|RTS|MMMap|AStar)\w+$'); SDK0=0x7a70d0
vf=collections.defaultdict(set); vta={}
for n,l in R['vt'].items():
    for off,a,fs in l:
        vta[a]=n
        for x in fs: vf[x].add(n)
own={};how={}
for a,ns in vf.items():
    if a in F and a<SDK0 and not(len(ns)>40 and F[a]['sz']<12):
        s=short(min(ns,key=lambda n:(depth(n),n)))
        if s and OK.match(s): own[a]=s;how[a]='v'
S=sorted(F); fat=lambda x:S[bisect.bisect(S,x)-1]
SRC={}
for k,refs in json.load(open(E+'/strrefs.json')).items():
    m=re.match(r'C:\\EMPIRES PATCH1\\(.*)\\([^\\]+)\.cpp$',k)
    if m:
        nm=m.group(2).replace(' ',''); SRC[nm]=m.group(1)+'\\'+m.group(2)+'.cpp'
        for x in refs:
            a=fat(x)
            if a not in own: own[a]=nm;how[a]='s'
for a,v in F.items():
    if a in own or a>=SDK0: continue
    L=[short(vta[int(x,16)]) for x in re.findall(r'\*\s*(?:\(undefined\d? ?\**\))?\(?(?:in_ECX|param_1|this)\)?\s*=\s*&?\w*?_([0-9a-f]{8})\b',text('exe',v)) if int(x,16) in vta]
    L=[x for x in L if x and OK.match(x)]
    if L: own[a]=L[-1];how[a]='c'
def zone(a,b,n):
    for x in S:
        if a<=x<b and how.get(x)!='s': own[x]=n;how[x]='z'
zone(0x5820e8,0x58290f,CMD); zone(0x589d70,0x58f000,REG)
K=[a for a in S if a in own and not(re.match(r'EEM[A-Z][a-z]',own[a]) and not own[a].startswith(('EEMusic','EEMedia','EEMap','EEMini','EEMessage')) and not 0x4f7000<=a<0x511000)]
fin={}
for a in S:
    if a>=SDK0: fin[a]='SDK GameSpy et code du compilateur';continue
    if a in own: fin[a]=own[a];continue
    j=bisect.bisect(K,a); l=own[K[j-1]] if j else None; h=own[K[j]] if j<len(K) else None
    fin[a]=l if l else h
if __name__=='__main__' and len(sys.argv)>1:
    for x in sys.argv[1:]: a=fat(int(x,16)); print(x,hex(a),fin[a],how.get(a,'position'))
    sys.exit()
for n in R['names']:
    s=short(n)
    if s and OK.match(s): cell(s,0)
for a in S:
    cell(fin[a],0)['fn'].append((a,'',how.get(a,'p').replace('z','p'),F[a]['sz']))
for n,s in SRC.items():
    if n in cells: cells[n]['src']=s
tot['exe']=len(S); sure+=sum(x!='z' for x in how.values())+sum(1 for a in S if a not in own and a<SDK0 and (lambda j:0<j<len(K) and own[K[j-1]]==own[K[j]])(bisect.bisect(K,a)))
# ---- modules avec noms exportés
def named(o,mod,pre,rx):
    global sure
    G=load(o); SS=sorted(G); last=None; tot[o]=len(SS); ks=[]
    for a in SS:
        n=G[a]['n']; m=re.match(r'([A-Za-z_]\w+)::',n)
        c=m.group(1) if m and re.match(rx,m.group(1)) else None
        if not c and re.match(r'(TM|TS|ES|FS|GE|IS|NE|SE|UI|U|PIM)[A-Z][a-z]\w+$',n) and o=='engine': c=re.match(r'(TM|TS|ES|FS|GE|IS|NE|SE|UI|U|PIM)',n).group(1)+' (fonctions communes)'
        if c: sure+=1; last=c
        ks.append((a,c or last or pre,n,G[a]['sz'],bool(c)))
    for a,c,n,z,k in ks:
        if c in cells and cells[c]['mod']==0 and mod==1: cells[c]['mod']=1
        cell(c,mod)['fn'].append((a,'' if n.startswith('FUN_') else n,'n' if k else 'p',z,o))
named('engine',1,'U (fonctions communes)',r'(TM|TS|ES|FS|GE|IS|NE|SE|UI|U|PIM)\w+$|Rasterizer')
for o in ('dx8tnl','dx8'): named(o,2,'DX8Movie',r'(DX8|CBase|CUnk)\w+$')
named('default',3,'EEClumps',r'(EE|HMU|U2D)\w+$'); named('tcp',4,'TCPProtocol',r'TCP\w+$'); named('miles',5,'Miles Sound System Mixer',r'Mi?SS?\w+$')
named('resset',6,'EDMW_ResSet',r'^$'); named('fixreg',7,'fixreg',r'^$')
for n,m in (('Mss32',8),('sxlrt233 (STLport)',9),('Textes : Language.dll',10),('Textes : Language2.dll',11)): cell(n,m)
EXT={'SDK GameSpy et code du compilateur':'net','Mss32':'son','sxlrt233 (STLport)':'sys'}
FIX={CMD:'sys',REG:'sys','EDMW_ResSet':'sys','fixreg':'sys','EpicEngine':'sys','EEGameOptions':'sys','Miles Sound System Mixer':'son','TCPProtocol':'net','Textes : Language.dll':'mond','Textes : Language2.dll':'mond',**EXT}
def D(n):
    if n in FIX: return FIX[n]
    if cells[n]['mod'] in (1,2,3) :
        for p,k in (('U2D','carte'),('HMU','carte'),('EE','carte'),('GE','gfx'),('DX8','gfx'),('CB','gfx'),('CU','gfx'),('Raster','gfx'),('UI','ui'),('IS','ui'),('NE','net'),('SE','son'),('FSP','sauv'),('FSR','sauv')):
            if n.startswith(p): return k
        return 'sys'
    return dom(n)
chof=collections.defaultdict(list)
for w in CH:
    for n in w['c']:
        hit=[x for x in cells if x==n or (n.endswith('*') and x.startswith(n[:-1]))]
        if not hit: print('CASE ABSENTE',w['k'],n)
        for x in hit: chof[x].append(w['k'])
G=collections.defaultdict(list)
for n,c in cells.items(): G[D(n)].append(c)
FN=[];doms=[];cnt=collections.Counter();stw={w['k']:w['s'] for w in CH}
for k in NAMES:
    L=sorted(G[k],key=lambda c:(c['mod'],c['fn'][0][0] if c['fn'] else 1<<40,c['n'])); cs=[]
    for c in L:
        n=c['n']; h=chof.get(n,[]); e={stw[x] for x in h}-{'stop'}; s='ext' if n in EXT else 'todo' if 'todo' in e and n not in TEST else 'test' if 'test' in e else 'done' if e&{'done'} else 'read' if n in READ else 'map'
        cnt[s]+=1
        FN.append([f"0x{x[0]:x}"+(' '+x[1] if x[1] else '')+('  ('+dict(dx8='version sans TnL',dx8tnl='version TnL').get(x[4],'')+')' if len(x)>4 and x[4][:3]=='dx8' else '')+('  ~' if x[2]=='p' else '') for x in c['fn']])
        cs.append([n,s,len(c['fn']),sum(x[3] for x in c['fn']),c['mod'],desc(n,c['mod']),h,c['src'],NOTE.get(n,''),' '.join(x[1] for x in c['fn'] if x[1])[:600]])
    doms.append(dict(k=k,n=NAMES[k],c=cs)); print(k,len(cs),sum(x[2] for x in cs))
T=sum(tot.values()); N=len(cells); print(T,sure,N,cnt,tot, [c['n'] for c in cells.values() if not c['fn']][:50])
fr=lambda n:f'{n:,}'.replace(',','\u202f')
S1=f"{fr(T)} fonctions retrouvées avec REA, rangées dans {fr(N)} cases. {cnt['done']} cases modernisées, {cnt['test']} modifiées et à valider, {cnt['todo']} à moderniser."
FT=f"Une case est une classe du programme, avec son nom d'origine donné par les développeurs. Un point blanc signale un chantier. {round(100*sure/T)} % des fonctions sont rattachées à leur classe par une preuve, comme un nom ou une table de la classe. Les autres, marquées ~, le sont par leur position dans le fichier. « Repéré » veut dire identifié automatiquement, pas encore relu. Relevé du 22 décembre 2026."
json.dump(dict(sum=S1,foot=FT,mod=MOD,dom=doms,ch=[{a:b for a,b in w.items() if a!='c'} for w in CH]),open(SITE+'/carte.json','w'),ensure_ascii=False,separators=(',',':'))
json.dump(FN,open(SITE+'/fonctions.json','w'),ensure_ascii=False,separators=(',',':'))
