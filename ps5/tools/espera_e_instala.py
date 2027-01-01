"""espera_e_instala.py <ip> <TITLEID> <jogo> <pasta> <servidor> [--ps4-autorizado]: espera o jogo FECHAR (ate 3 h, ou HORAS=n; console desligado tambem espera), instala e compara com o arquivo daqui."""
import sys,time,subprocess,struct,os
A=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[A]; from console import Console
ip,tit,jogo=sys.argv[1:4]; H=float(os.environ.get('HORAS','3')); fim=time.time()+H*3600; n=0
while time.time()<fim:
    try: ab=Console(ip).aberto(tit)
    except Exception as e: ab=True
    n=0 if ab else n+1
    if n>=2: break
    time.sleep(5)
else: sys.exit(f'o jogo nao fechou (ou o console nao ligou) em {H:g} horas: nada gravado')
r=subprocess.run([sys.executable,'-X','utf8',A+'/instala.py']+sys.argv[1:],capture_output=True,text=True,encoding='utf8'); print(time.strftime('%H:%M:%S'),r.stdout,r.stderr)
if r.returncode: sys.exit(r.returncode)
v=Console(ip).ler(f'/data/GoldHEN/plugins/{jogo}.prx'); p=open(f'{A}/../out/{jogo}.prx','rb').read(); ok=0; ruim=0
if v[:4]==b'\x7fELF':                                      # o PS5 devolve o ELF ja aberto: comparar parte por parte
    o=struct.unpack_from('<Q',v,0x20)[0]; T=[struct.unpack_from('<IIQQQQQQ',v,o+56*k) for k in range(struct.unpack_from('<H',v,0x38)[0])]
    for i in range(struct.unpack_from('<H',p,0x18)[0]):
        f,of,sz,_=struct.unpack_from('<4Q',p,0x20+32*i); k=(f>>20)&0xfff
        if f&0x800 and k<len(T): c=p[of:of+sz]==v[T[k][2]:T[k][2]+T[k][5]]; ok+=c; ruim+=not c
else: ok=v==p; ruim=not ok
print('conteudo: %d parte(s) iguais, %d diferentes'%(ok,ruim)); sys.exit(1 if ruim or not ok else 0)
