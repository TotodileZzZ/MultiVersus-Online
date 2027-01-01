"""FTP do console (porta 2121), usado por pega.py, instala.py e log.py."""
import ftplib, io, time
class Console:
    def __init__(s, ip): s.ip = ip; s.f = ftplib.FTP(); s.f.connect(ip, 2121, 15); s.f.login()
    def lista(s, p):                       # [(nome, e_pasta, tamanho)]; pasta que nao existe = vazia
        r = []
        try: s.f.retrlines('LIST ' + p, r.append)
        except ftplib.error_perm: return []
        return [(x.split(None, 8)[-1], x[0] == 'd', int(x.split()[4])) for x in r if len(x.split()) > 8 and x.split()[-1] not in ('.', '..')]
    def ler(s, p):
        b = io.BytesIO()
        try: s.f.retrbinary('RETR ' + p, b.write, 1 << 18)
        except ftplib.error_perm: return None
        return b.getvalue()
    def gravar(s, p, dados): s.f.storbinary('STOR ' + p, io.BytesIO(dados))
    def pasta(s, p):
        for _ in range(3):                 # o PS4 as vezes recusa na primeira vez
            try: s.f.mkd(p)
            except ftplib.error_perm: pass
            try: s.f.cwd(p); s.f.cwd('/'); return
            except ftplib.error_perm: time.sleep(1)
        raise SystemExit('o console nao criou a pasta ' + p)
    def aberto(s, titulo): return [n for n, _, _ in s.lista('/mnt/sandbox') if n.startswith(titulo)]
