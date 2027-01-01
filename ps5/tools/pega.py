"""
Copia os programas do jogo do console (so leitura), com o jogo ABERTO: assim vem decifrados.
  python -X utf8 tools/pega.py <ip do console> <TITLEID> <pasta no PC> [final de outro arquivo ...]
Ex.: python -X utf8 tools/pega.py 192.168.3.22 CUSA15284 build/meujogo_arquivos global-metadata.dat
"""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from console import Console
if len(sys.argv) < 4: sys.exit(__doc__)
ip, tit, dest, extra = sys.argv[1], sys.argv[2], sys.argv[3], tuple(sys.argv[4:])
c = Console(ip); os.makedirs(dest, exist_ok=True)
for _ in range(900):
    s = c.aberto(tit)
    if s and c.lista(f'/mnt/sandbox/{s[0]}/app0'): break
    print('abra o jogo no console...', end='\r', flush=True); time.sleep(4)
else: sys.exit('o jogo nao abriu em 1 hora')
raiz = f'/mnt/sandbox/{s[0]}/app0'; pilha = [raiz]; arqs = []
while pilha:
    p = pilha.pop()
    for n, d, t in c.lista(p):
        if d:
            if p.count('/') < 10: pilha.append(p + '/' + n)
        else: arqs.append((p + '/' + n, t))
open(os.path.join(dest, 'lista.txt'), 'w', encoding='utf8').write('\n'.join(f'{t} {a}' for a, t in sorted(arqs)))
for a, t in sorted(arqs, key=lambda x: x[1]):
    n = a.rsplit('/', 1)[1]
    if n == 'eboot.bin' or n.endswith(('.prx', '.sprx')) or (extra and n.endswith(extra)):
        b = c.ler(a)
        if b is None: print('FALHOU', a); continue
        open(os.path.join(dest, n), 'wb').write(b); print(len(b), a, b[:4].hex())
