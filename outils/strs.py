import os; E=os.environ.get('EMPIRES_WORK','travail')
import pefile,re,struct,json
# références de chaînes -> fonctions, directement dans le binaire (indépendant du décompilateur)
p=pefile.PE(E+'/bin/Empires_DMW.exe'); base=0x400000; img=p.get_memory_mapped_image()
S={}
for s in p.sections[1:3]:
    a=s.VirtualAddress; d=img[a:a+s.SizeOfRawData]
    for m in re.finditer(rb'[\x20-\x7e\n]{3,}\0',d): S[base+a+m.start()]=m.group()[:-1].decode('latin1')
t=p.sections[0]; T=img[t.VirtualAddress:t.VirtualAddress+t.Misc_VirtualSize]
R={}
for i in range(len(T)-4):
    w=struct.unpack_from('<I',T,i)[0]
    if w in S: R.setdefault(S[w],[]).append(base+t.VirtualAddress+i)
json.dump(R,open(E+'/strrefs.json','w'))
print(len(S),len(R))
cp={k:v for k,v in R.items() if k.endswith(('.cpp','.h'))}
for k,v in sorted(cp.items(),key=lambda x:min(x[1])): print(hex(min(v)),hex(max(v)),len(v),k[22:])
for k in R:
    if re.search(r'Wait for VSync|Zoom Lock|ZoomStyle|Direct Input|Unit Limit|Movie Mode|^joinbyip|Refresh Rate|System RAM|gamespy\.com',k): print(k,[hex(x) for x in R[k]])
