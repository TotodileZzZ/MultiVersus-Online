"""confere_ps5.py plugin.elf plugin.oelf: reprova plugin de jogo nativo de PS5 que LE a propria area de codigo (la ela so executa; o console derruba o jogo)."""
import sys,re,subprocess,struct
L='C:/Program Files/LLVM/bin/llvm-objdump.exe'; a=sys.argv[1]; b=open(sys.argv[2],'rb').read()   # as faixas valem as do .oelf: ele junta as constantes ao codigo se o ligador deixar
o,n=struct.unpack_from('<Q',b,0x20)[0],struct.unpack_from('<H',b,0x38)[0]; P=[struct.unpack_from('<IIQQQQQQ',b,o+56*k) for k in range(n)]
X=[(p[3],p[3]+p[6]) for p in P if p[0]==1 and p[1]&1]; dentro=lambda v:any(i<=v<f for i,f in X); ruim=[]; nf=0
S={}                                                        # inicio de cada funcao: pegar o endereco dela (lea) e normal
for x in subprocess.run([L,'-t',a],capture_output=True,text=True).stdout.splitlines():
    m=re.match(r'([0-9a-f]{16}) .{7} (\S+)\s+[0-9a-f]+ (.*)',x)
    if m and m[2]=='.text': S[int(m[1],16)]=m[3]
for x in subprocess.run([L,'-d','--no-show-raw-insn',a],capture_output=True,text=True).stdout.splitlines():
    m=re.match(r'\s*([0-9a-f]+):\s+(\S+)\s+(.*?)# 0x([0-9a-f]+)',x)
    if not m or '(%rip)' not in m[3]: continue
    v=int(m[4],16); nf+=1
    if dentro(v) and not (m[2].startswith('lea') and v in S): ruim.append(x.strip())
    elif not dentro(v) and not any(p[0] in(1,0x61000010) and p[3]<=v<p[3]+p[6] for p in P): ruim.append('dado fora do arquivo: '+x.strip())
# ponteiros guardados (relocacoes) para dentro do codigo tem de ser inicio de funcao
R='C:/Program Files/LLVM/bin/llvm-readobj.exe'
for x in subprocess.run([R,'-r',a],capture_output=True,text=True).stdout.splitlines():
    m=re.search(r'R_X86_64_RELATIVE - 0x([0-9A-F]+)',x)
    if m and dentro(int(m[1],16)) and int(m[1],16) not in S: ruim.append('ponteiro '+x.strip())
# o arquivo final: tudo que o console le ou acerta ao carregar tem de estar dentro de uma parte carregada, sem sobreposicao
C=sorted((p[3],p[3]+p[6],p[1]) for p in P if p[0] in(1,0x61000010)); em=lambda v,n=8:any(i<=v and v+n<=f for i,f,_ in C)
if not any(p[0]==0x61000010 for p in P): ruim.append('falta a parte das ligacoes com o sistema (0x61000010)')
for (i,f,_),(k,_f,_g) in zip(C,C[1:]):
    if f>k: ruim.append('partes sobrepostas %x %x'%(f,k))
dy=next(p for p in P if p[0]==2); dl=next(p for p in P if p[0]==0x61000000); D={}
for k in range(0,dy[5],16):
    t,v=struct.unpack_from('<QQ',b,dy[2]+k); D.setdefault(t&0xffffffff,v)
    if not t: break
nr=0
if not em(D[0x61000027],32): ruim.append('ligacoes com o sistema fora do arquivo: %x'%D[0x61000027])
for ra,rz in((0x6100002f,0x61000031),(0x61000029,0x6100002d)):
    for k in range(0,D.get(rz,0),24):
        v=struct.unpack_from('<Q',b,dl[2]+D[ra]+k)[0]; nr+=1
        if not em(v): ruim.append('ajuste fora do arquivo: %x'%v)
print('partes:',[(hex(i),hex(f),{1:'X',4:'R',5:'RX',6:'RW'}.get(z,z)) for i,f,z in C],'| ajustes conferidas:',nr)
print('codigo:',[(hex(i),hex(f)) for i,f in X],'| referencias a dados conferidas:',nf,'| leituras do codigo:',len(ruim)); print('\n'.join(ruim[:15]))
sys.exit(1 if ruim or not nf else 0)
