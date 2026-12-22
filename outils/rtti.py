import os; E=os.environ.get('EMPIRES_WORK','travail')
import pefile,struct,re,json,sys,collections
# RTTI: type descriptors -> COL -> vtable -> functions ; hierarchy
def run(name):
    p=pefile.PE(E+'/bin/'+name); base=p.OPTIONAL_HEADER.ImageBase; img=p.get_memory_mapped_image()
    if len(img)<p.OPTIONAL_HEADER.SizeOfImage: img=img+b'\0'*(p.OPTIONAL_HEADER.SizeOfImage-len(img))
    u=lambda a: struct.unpack_from('<I',img,a-base)[0]
    tx=p.sections[0]; t0=base+tx.VirtualAddress; t1=t0+tx.Misc_VirtualSize
    td={}
    for m in re.finditer(rb'\.\?A[VU][^\0]+\0',img): td[base+m.start()-8]=m.group()[:-1].decode('latin1')
    n=len(img)//4; words=struct.unpack('<%dI'%n,img[:n*4])
    cols={}
    for i,w in enumerate(words):
        if w in td and i>=3 and words[i-3]==0 and words[i-2]<0x4000:
            cols[base+(i-3)*4]=(td[w],words[i-2],words[i+1])
    vt=collections.defaultdict(list)
    bases={}
    for i,w in enumerate(words):
        if w in cols:
            nm,off,chd=cols[w]; j=i+1; fs=[]
            while j<n and t0<=words[j]<t1: fs.append(words[j]); j+=1
            if fs: vt[nm].append((off,base+(i+1)*4,fs))
            try:
                nb=u(chd+8); arr=u(chd+12); bases[nm]=[td.get(u(u(arr+4*k)),'?') for k in range(1,min(nb,30))]
            except Exception: pass
    return dict(names=sorted(set(td.values())),vt=vt,bases=bases)
if __name__=='__main__':
    for f,o in (('Empires_DMW.exe','exe'),('Low-Level Engine.dll','engine'),('DX8HRTnLDisplay.dll','dx8tnl'),('Default.dll','default'),('TCP Protocol.dll','tcp'),('Miles Sound System Mixer.dll','miles')):
        r=run(f); json.dump(r,open(E+'/rtti_%s.json'%o,'w')); 
        simple=[x[4:-2] for x in r['names'] if re.fullmatch(r'\.\?A[VU]\w+@@',x)]
        print(o,'types',len(r['names']),'simple',len(simple),'with vt',len(r['vt']),'uniq vf',len({x for v in r['vt'].values() for _,_,f in v for x in f}))
        if o=='exe':
            pre=collections.Counter()
            for s in simple:
                m=re.match(r'(EEUIF[A-Z]{2}|EE[A-Z]{2,4}(?=[A-Z][a-z])|EE[A-Z][a-z]+|RTS[A-Z][a-z]+|[A-Z][a-z]+|[A-Z]+)',s); pre[m.group(1) if m else s[:5]]+=1
            print(pre.most_common(130)); print(simple[::12])
            print([x for x in r['names'] if not re.fullmatch(r'\.\?A[VU]\w+@@',x)][::25])
