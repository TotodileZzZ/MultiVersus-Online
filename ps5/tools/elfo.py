import struct,hashlib,re,os,bisect,zlib
D=os.path.dirname(os.path.abspath(__file__))+'/'
AL="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-"
def nid(n):
    v=int.from_bytes(hashlib.sha1(n.encode()+bytes.fromhex("518D64A635DED8C1E6B039B1C3E55230")).digest()[:8],'little')<<2
    return ''.join(AL[(v>>(60-6*i))&63] for i in range(11))
def nomes():
    c=D+'nomes.txt'
    if not os.path.exists(c):
        import glob; S=set(); b='D:/Cs/Desktop/RB4DX-PS5/deps/oo/OpenOrbis/PS4Toolchain/lib/'
        for p in glob.glob(b+'libSce*.so')+glob.glob(b+'libkernel*.so')+glob.glob(b+'libc*.so'):
            for m in re.finditer(rb'[A-Za-z_][A-Za-z0-9_]{3,}',open(p,'rb').read()): S.add(m.group().decode())
        open(c,'w').write('\n'.join(sorted(S)))
    return {nid(x):x for x in open(c).read().split()}
class E:
    def __init__(s,arq):
        b=open(arq if '/' in arq else D+arq,'rb').read(); s.arq=arq
        if b[:4]==b'\x7fELF': eo=0; segs=None
        else:
            n=struct.unpack_from('<H',b,0x18)[0]; segs=[struct.unpack_from('<QQQQ',b,0x20+32*i) for i in range(n)]; eo=0x20+32*n
            assert b[eo:eo+4]==b'\x7fELF',b[eo:eo+4]
        po=struct.unpack_from('<Q',b,eo+0x20)[0]; pn=struct.unpack_from('<H',b,eo+0x38)[0]
        s.ph=[struct.unpack_from('<IIQQQQQQ',b,eo+po+56*i) for i in range(pn)]; s.seg={}
        for i,(t,fl,o,va,pa,fs,ms,al) in enumerate(s.ph):
            if segs is None: s.seg[i]=b[o:o+fs]; continue
            for f,so,cs,us in segs:
                if f&0x800 and (f>>20)&0xfff==i:
                    x=b[so:so+cs]
                    if f&2: s.cif=True
                    if f&8: x=zlib.decompress(x)
                    s.seg[i]=x[:fs]
        for i,p in enumerate(s.ph):   # DYNAMIC etc. dentro de outro segmento
            if i not in s.seg:
                for j,q in enumerate(s.ph):
                    if j in s.seg and q[2]<=p[2] and p[2]+p[5]<=q[2]+q[5]: s.seg[i]=s.seg[j][p[2]-q[2]:p[2]-q[2]+p[5]]; break
        s.load=[(p[3],s.seg[i],p[6],p[1]) for i,p in enumerate(s.ph) if p[0] in(1,0x61000010) and i in s.seg]
        dy=next(s.seg[i] for i,p in enumerate(s.ph) if p[0]==2); s.dl=next((s.seg[i] for i,p in enumerate(s.ph) if p[0]==0x61000000),b'')
        s.dyn=[struct.unpack_from('<QQ',dy,16*i) for i in range(len(dy)//16)]; t=dict(s.dyn); s.t=t
        s.ps5=0x61000035 not in t                    # jogo nativo de PS5: tabelas comuns, por endereco (DT_STRTAB...)
        if s.ps5:
            tb,tp,tt=[(p[3],s.seg[i]) for i,p in enumerate(s.ph) if p[0]==1 and i in s.seg and p[3]<=t[5]<p[3]+p[5]][0],{5:0x61000035,6:0x61000039,0x17:0x61000029,7:0x6100002f},{2:0x6100002d,8:0x61000031}
            s.dl=tb[1]; t.update({n:t[v]-tb[0] for v,n in tp.items() if v in t}); t.update({n:t[v] for v,n in tt.items() if v in t})
        st,sy=t[0x61000035],t[0x61000039]; s.nm=lambda o:s.dl[st+o:s.dl.index(b'\0',st+o)].decode('latin1')
        s.libs={(b>>48)&0xffff:s.nm(b&0xffffffff) for a,b in s.dyn if a in(0x61000049,0x61000013,0x61000015)}
        s.mods={(b>>48)&0xffff:s.nm(b&0xffffffff) for a,b in s.dyn if a in(0x6100000f,0x6100000d)}
        s.imp={}; s.exp={}; s.rel={}
        ns=(t.get(0x6100003f,0))//24
        for i in range(ns):
            n,inf,oth,sh,v,z=struct.unpack_from('<IBBHQQ',s.dl,sy+24*i)
            if v: s.exp[s.nm(n).split('#')[0]]=v
        for ini,tam in((t.get(0x61000029),t.get(0x6100002d)),(t.get(0x6100002f),t.get(0x61000031))):
            for i in range((tam or 0)//24):
                a,inf,ad=struct.unpack_from('<QQq',s.dl,ini+24*i); k=inf>>32
                if inf&0xffffffff==8: s.rel[a]=ad
                elif k:
                    n,_,_,_,v,_=struct.unpack_from('<IBBHQQ',s.dl,sy+24*k)
                    if v: s.rel[a]=v+ad
                    else: s.imp[a]=s.nm(n)
        s.N=nomes()
    def lib(s,n):
        p=n.split('#')
        if len(p)<2 or not p[1]: return '?'      # simbolo sem biblioteca
        c=p[1]; k=AL.index(c) if len(c)==1 else AL.index(c[0])*64+AL.index(c[1]); return s.libs.get(k,'?')
    def nome(s,n): return s.N.get(n.split('#')[0],n.split('#')[0])
    def rd(s,v,n):
        for a,b,m,f in s.load:
            if a<=v<a+len(b): return b[v-a:v-a+n]
        return b''
    def cs(s,v):
        x=s.rd(v,300); e=x.find(b'\0'); x=x[:e]
        return x.decode('latin1') if x and e>0 and all(32<=c<127 or c in(9,10,13) for c in x) else None
