"""realoca.py plugin.elf: preenche g_realoca (base.c) com os R_X86_64_RELATIVE do proprio plugin. So para jogo nativo de PS5."""
import sys,struct
p=sys.argv[1]; b=bytearray(open(p,'rb').read()); so=struct.unpack_from('<Q',b,0x28)[0]; n,sx=struct.unpack_from('<HH',b,0x3c)
S=[struct.unpack_from('<IIQQQQIIQQ',b,so+64*k) for k in range(n)]; nx=S[sx][4]; nome=lambda x: bytes(b[nx+x:b.index(0,nx+x)]).decode()
R=[]; outros=set()
for s in S:
    if s[1]!=4: continue
    for k in range(0,s[5],24):
        a,i,ad=struct.unpack_from('<QQq',b,s[4]+k); t=i&0xffffffff
        if t==8: R.append((a,ad))
        elif t!=7: outros.add(t)
if outros: sys.exit('ha ajustes de outro tipo, que o plugin nao sabe fazer: %s'%outros)
st=next(s for s in S if s[1]==2); no=S[st[6]][4]
v=next(x[4] for x in (struct.unpack_from('<IBBHQQ',b,st[4]+24*k) for k in range(st[5]//24)) if bytes(b[no+x[0]:no+x[0]+10])==b'g_realoca\0')
s=next(s for s in S if s[3]<=v<s[3]+s[5] and s[1]==1 and s[2]&2); o=s[4]+v-s[3]
if struct.unpack_from('<I',b,o)[0]!=0x4c414552 or len(R)>1200: sys.exit('lista nao cabe ou nao achei o lugar')
W=[(x[3],x[3]+x[5]) for x in S if x[2]&1 and nome(x[0]) in('.data','.bss')]
fora=[hex(a) for a,_ in R if not any(i<=a<f for i,f in W)]
if fora: sys.exit('ajuste fora da parte de gravar: '+' '.join(fora[:5]))
struct.pack_into('<I',b,o+4,len(R))
for k,(a,ad) in enumerate(R): struct.pack_into('<II',b,o+8+8*k,a,ad)
open(p,'wb').write(b); print('enderecos que o plugin acerta sozinho:',len(R))
