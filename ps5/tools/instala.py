"""
Instala out/<jogo>.prx no console, so com o jogo FECHADO, e confere lendo de volta.
  python -X utf8 tools/instala.py <ip> <TITLEID> <jogo> <pasta no console> <servidor> [--ps4-autorizado]
Ex.: python -X utf8 tools/instala.py 192.168.3.22 CUSA15284 meujogo /data/GoldHEN/MEUJOGO 192.168.3.19
No PS4 so grava com --ps4-autorizado (pedir o OK do dono do console antes de usar).
"""
import os, sys, time
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, AQUI); from console import Console
a = [x for x in sys.argv[1:] if not x.startswith('--')]
if len(a) != 5: sys.exit(__doc__)
ip, tit, jogo, pasta, serv = a
if not pasta.startswith('/data/'): sys.exit('pasta do console errada: ' + pasta + ' (no Git Bash use MSYS_NO_PATHCONV=1)')
R = os.path.join(AQUI, '..')
c = Console(ip)
ps5 = c.ler('/data/nexHEN/plugins.ini') is not None
ini = '/data/nexHEN/plugins.ini' if ps5 else '/data/GoldHEN/plugins.ini'; velho = c.ler(ini)
if velho is None: sys.exit('nao achei a lista de plugins (nexHEN ou GoldHEN)')
if not ps5 and '--ps4-autorizado' not in sys.argv: sys.exit('e um PS4: nada gravado (falta --ps4-autorizado)')
if c.aberto(tit): sys.exit('o jogo esta aberto: nada gravado')
prx = open(os.path.join(R, 'out', jogo + '.prx'), 'rb').read(); alvo = f'/data/GoldHEN/plugins/{jogo}.prx'
bk = os.path.join(R, 'build', f'antes_{ip}_{time.strftime("%Y%m%d_%H%M%S")}'); os.makedirs(bk)
open(os.path.join(bk, 'plugins.ini'), 'wb').write(velho); ant = c.ler(alvo)
if ant: open(os.path.join(bk, jogo + '.prx'), 'wb').write(ant)
c.pasta(pasta); c.gravar(alvo, prx)
if c.ler(pasta + '/server.txt') != (serv + '\n').encode(): c.gravar(pasta + '/server.txt', (serv + '\n').encode())
linha = alvo + ('?autoload' if ps5 else ''); L = velho.decode('utf8', 'replace').splitlines()
if not any(x.split('?')[0].strip() == alvo for x in L):
    sec = f'[{tit}]'; i = next((k for k, x in enumerate(L) if x.strip() == sec), None)
    if i is None: L += ['', sec, linha]
    else: L.insert(i + 1, linha)
    novo = ('\n'.join(L) + '\n').encode(); c.gravar(ini, novo); print('lista de plugins:', 'ok' if c.ler(ini) == novo else 'NAO CONFERE')
v = c.ler(alvo) or b''
print('PS5' if ps5 else 'PS4', '| plugin', 'igual' if v == prx else f'{len(v)} de {len(prx)} bytes (o console pode regravar o cabecalho; ver GUIA)', '| server.txt', c.ler(pasta + '/server.txt'), '| copia de antes em', os.path.normpath(bk))
