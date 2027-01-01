"""
trocas.py - gera jogos/<jogo>/trocas.h a partir dos arquivos do jogo

  python -X utf8 tools/trocas.py <jogo> eboot.bin=<arquivo> [Outro.prx=<arquivo> ...] [opcoes]
     --com-arquivos   desvia open/sceKernelOpen (endereco dentro de arquivo do jogo)
     --com-resolver   desvia sceNetResolverStartNtoa (NAO TESTADO; nao usar em jogo da EA)
     --com-http       desvia sceHttp (base/http.c): o jogo fala com a empresa pela biblioteca web do sistema
     --religa=Mod.prx=<arquivo>[,...]   copia adaptada (backport) com funcoes desligadas: religa os saltos para esses
                      modulos. O que ja for trocado pelas nossas e religado sozinho; o resto fica desligado
     --com-endereco   desvia connect/sendto/recvfrom: troca JOGO.ip_fora pelo servidor (base/rede.c)
     --mais=funcao:nossa:desvio   desvia mais uma funcao so neste jogo (declarada no jogo.c antes do trocas.h)
     --com-rudp       a partida vai de console a console por sceRudp e UDP: passa tudo pelo nosso servidor (base/rudp.c)
     --com-memoria    modulos alem do eboot: se o console negar memoria, o plugin arranja (base/memoria.c)
     --listar         so mostra o que o jogo usa da PSN e da rede, sem gravar

O nome antes do "=" e o do modulo no console (o eboot sempre primeiro). Os arquivos precisam estar
decifrados (tools/pega.py copia do console com o jogo ABERTO).
"""
import os, re, struct, sys
sys.stdout.reconfigure(encoding='utf8', errors='replace')
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, AQUI)
import elfo

P = {  # funcao do sistema -> (nossa, desvio guardado)
 'sceNpGetState': ('psn_get_state', 0), 'sceNpGetAccountIdA': ('psn_account_a', 0), 'sceNpGetAccountId': ('psn_account', 0),
 'sceNpGetOnlineId': ('psn_online_id', 0), 'sceNpGetNpId': ('psn_np_id', 0), 'sceNpGetUserIdByAccountId': ('psn_user_by_account', 0),
 'sceNpCreateRequest': ('psn_criar', 0), 'sceNpCreateAsyncRequest': ('psn_criar', 0), 'sceNpDeleteRequest': ('psn_ok', 0),
 'sceNpAbortRequest': ('psn_ok', 0), 'sceNpWaitAsync': ('psn_pronto', 0), 'sceNpPollAsync': ('psn_poll', 'r_poll'),
 'sceNpCheckNpAvailability': ('psn_ok', 0), 'sceNpCheckNpAvailabilityA': ('psn_ok', 0), 'sceNpCheckPlus': ('psn_plus', 'r_plus'),
 'sceNpGetAccountCountryA': ('psn_pais', 0),
 'sceNpGetParentalControlInfo': ('psn_parental', 0), 'sceNpGetParentalControlInfoA': ('psn_parental', 0),
 'sceNpSetContentRestriction': ('psn_ok', 0), 'sceNpNotifyPlusFeature': ('psn_ok', 0),
 'sceNpRegisterStateCallback': ('psn_reg_cb', 0), 'sceNpRegisterStateCallbackA': ('psn_reg_cb_a', 0),
 'sceNpRegisterStateCallbackForToolkit': ('psn_reg_cb', 0), 'sceNpUnregisterStateCallbackForToolkit': ('psn_ok', 0),
 'sceNpUnregisterStateCallback': ('psn_ok', 0), 'sceNpUnregisterStateCallbackA': ('psn_ok', 0), 'sceNpCheckCallback': ('psn_check_cb', 'r_check_cb'),
 'sceNpAuthCreateRequest': ('psn_criar', 0), 'sceNpAuthCreateAsyncRequest': ('psn_criar', 0), 'sceNpAuthDeleteRequest': ('psn_ok', 0),
 'sceNpAuthAbortRequest': ('psn_ok', 0), 'sceNpAuthPollAsync': ('psn_pronto', 0), 'sceNpAuthWaitAsync': ('psn_pronto', 0),
 'sceNpAuthGetAuthorizationCode': ('psn_auth_code', 0), 'sceNpAuthGetAuthorizationCodeA': ('psn_auth_code', 0), 'sceNpAuthGetIdTokenA': ('psn_id_token', 0),
 'sceNetCtlGetState': ('rede_estado', 0), 'sceNetCtlGetResult': ('rede_resultado', 0),
 'sceNpAuthGetAuthorizationCodeV3': ('psn_auth_code', 0), 'sceNpAuthGetIdTokenV3': ('psn_id_token', 0),
 'sceNpGetNpReachabilityState': ('psn_alcance', 0), 'sceNpRegisterNpReachabilityStateCallback': ('psn_ok', 0), 'sceNpUnregisterNpReachabilityStateCallback': ('psn_ok', 0),
 'sceNpGetGamePresenceStatusA': ('psn_presenca', 0), 'sceNpRegisterGamePresenceCallbackA': ('psn_ok', 0), 'sceNpUnregisterGamePresenceCallbackA': ('psn_ok', 0),
 'sceUserServiceGetInitialUser': (0, 'r_usuario_inicial'), 'sceUserServiceGetUserName': (0, 'r_usuario_nome'),
}
W, S = 'sceNpWebApi2', 'sceNpSessionSignaling'                # PSN nova (base/np2.c)
P.update({W + k: (f, 0) for k, f in dict(Initialize='n2_iniciar', Terminate='n2_ok', CreateUserContext='n2_usuario', DeleteUserContext='n2_ok', CreateRequest='n2_criar', AddHttpRequestHeader='n2_cabecalho', SendRequest='n2_enviar', ReadData='n2_ler',
 DeleteRequest='n2_apagar', AbortRequest='n2_abortar', GetHttpResponseHeaderValue='n2_resp_cab', GetHttpResponseHeaderValueLength='n2_resp_cab_tam', PushEventCreateHandle='n2_ev_id', PushEventDeleteHandle='n2_ok', PushEventCreateFilter='n2_ev_filtro',
 PushEventDeleteFilter='n2_ok', PushEventRegisterCallback='n2_ev_cb', PushEventRegisterPushContextCallback='n2_ev_cb_ctx', PushEventUnregisterCallback='n2_ev_tira', PushEventUnregisterPushContextCallback='n2_ev_tira',
 PushEventCreatePushContext='n2_ctx_criar', PushEventStartPushContextCallback='n2_ctx_comecar', PushEventDeletePushContext='n2_ctx_apagar').items()})
P.update({S + k: (f, 0) for k, f in dict(Initialize='n2_ok', Terminate='n2_ok', CreateContext2='ns_criar2', ActivateSession='ns_ativar', Deactivate='ns_desativar', GetConnectionStatus='ns_estado', GetConnectionInfo='ns_info').items()})
P.update({'sceNpCheckPremium': ('psn_premium', 0), 'sceNpNotifyPremiumFeature': ('psn_ok', 0), 'sceNpCheckNpReachability': ('psn_ok', 0), 'sceNpHasSignedUp': ('psn_tem_conta', 0), 'sceNpGetAccountAge': ('psn_idade', 0)})   # so nativo de PS5
RUDP = {'sceRudp' + k: (f, 0) for k, f in dict(Init='ru_ok', End='ru_ok', EnableInternalIOThread='ru_ok', SetEventHandler='ru_ok', SetMaxSegmentSize='ru_ok', CreateContext='ru_criar', Terminate='ru_fim', Bind='ru_porta',
 Initiate='ru_ligar', Activate='ru_ok', SetOption='ru_ok', GetOption='ru_opcao', GetContextStatus='ru_estado', PollCreate='ru_vigia', PollDestroy='ru_ok', PollControl='ru_ok', PollWait='ru_espera',
 GetNumberOfPacketsToRead='ru_quantas', GetSizeReadable='ru_tam', GetSizeWritable='ru_cabe', Read='ru_le', Write='ru_manda').items()}
RUDP.update({'sceNetSendto': ('ru_sendto', 'r_sendto'), 'sceNetRecvfrom': ('ru_recvfrom', 'r_recvfrom'), 'sceNetEpollWait': ('ru_epoll', 'r_epoll'), 'sceNetSocket': ('ru_porta_nova', 'r_socket'), 'sceNetSocketClose': ('ru_porta_fecha', 'r_sfecha')})   # canal rapido (UDP entre consoles)
P['Z9Q9LzQDXf0'] = ('n2_ok', 0)                                # apaga o contexto de conexao (nome desconhecido)
MOD = {'sceKernelLoadStartModule': ('mod_carregar', 0)}      # so quando ha modulos alem do eboot
ARQ = {'open': ('arq_open', 0), 'sceKernelOpen': ('arq_kopen', 0)}
SIS = {'sceSysmoduleLoadModule': ('mod_sistema', 'r_mod_sistema')}   # com --religa: o jogo inicia a biblioteca logo depois de carregar
MEM = {'sceKernelMapNamedFlexibleMemory': ('mem_flexivel', 'r_mem_flexivel'), 'sceKernelMunmap': ('mem_solta', 'r_mem_solta')}
RES = {'sceNetResolverStartNtoa': ('rede_resolver', 'r_resolver')}
HTTP = {'sceHttpCreateRequestWithURL': ('http_pedido_num', 'r_http_pedido_num'), 'sceHttpCreateConnectionWithURL': ('http_conexao', 'r_http_conexao'), 'sceHttpCreateRequestWithURL2': ('http_pedido', 'r_http_pedido'), 'sceHttpAddRequestHeader': ('http_cabecalho', 'r_http_cabecalho')}
END = {'connect': ('rede_connect', 'r_connect'), 'sendto': ('rede_sendto', 'r_psendto'), 'recvfrom': ('rede_recvfrom', 'r_precvfrom'), 'sceNetSendto': ('rede_nsendto', 'r_nsendto'), 'sceNetRecvfrom': ('rede_nrecvfrom', 'r_nrecvfrom')}
# DirtySDK: SocketInTextGetAddr = f(texto) que chama g(sockaddr[], texto) e devolve o IP
DIRTY = re.compile(rb'\x55\x48\x89\xe5\x53\x48\x83\xec\x18\x48\x89\xf8.{17,24}?\xe8(....)\x89\xc1\x31\xc0\x85\xc9\x75.\x0f\xb6\x4d.\xc1\xe1\x08\x0f\xb6\x45', re.S)

def saltos(e):
    """slot -> [enderecos dos saltos], nos trechos de codigo"""
    r = {}
    for va, b, _m, fl in e.load:
        if not fl & 1: continue
        for m in re.finditer(rb'\xff\x25(....)(?:\xcc{10}|\x68....\xe9....)', b, re.S):
            d = struct.unpack('<i', m.group(1))[0]; s = va + m.start()
            if s % 16 == 8 or s % 16 == 0: r.setdefault(s + 6 + d, []).append((s, d))
    return r

def desligados(e):
    """Copias adaptadas: 'ff 25 d0 d1 d2 d3' virou '31 c0 c3 d1 d2 d3'. Saltos (16 em 16) e slots (8 em 8) seguem a mesma ordem: slot -> [(salto, distancia)]"""
    r = {}
    for va, b, _m, fl in e.load:
        if not fl & 1: continue
        ant = None
        for m in re.finditer(rb'(?:\xff\x25(....)|\x31\xc0\xc3(...))\xcc{10}', b, re.S):
            s = va + m.start()
            if m.group(1): ant = (s, s + 6 + struct.unpack('<i', m.group(1))[0]); continue
            if not ant or (s - ant[0]) % 16: continue
            g = ant[1] + (s - ant[0]) // 2; d = g - s - 6
            if struct.pack('<i', d)[1:] == m.group(2) and g in e.imp: r.setdefault(g, []).append((s, d))
    return r

def dirty(e):
    r = []
    for va, b, _m, fl in e.load:
        if not fl & 1: continue
        for m in DIRTY.finditer(b): r.append((va + m.start(), va + m.end(1) + struct.unpack('<i', m.group(1))[0]))
    return r

def main():
    a = [x for x in sys.argv[1:] if not x.startswith('--')]; op = {x for x in sys.argv[1:] if x.startswith('--')}
    if len(a) < 2 or not a[1].startswith('eboot.bin='): sys.exit(__doc__)
    mapa = dict(P)
    if len(a) > 2: mapa.update(MOD)
    if any(x.startswith('--religa=') for x in op): mapa.update(SIS)
    if '--com-arquivos' in op: mapa.update(ARQ)
    if '--com-resolver' in op: mapa.update(RES)
    if '--com-http' in op: mapa.update(HTTP)
    if '--com-endereco' in op: mapa.update(END)
    for o in op:                                              # funcao que so este jogo precisa
        if o.startswith('--mais='): n, f, d = o[7:].split(':'); mapa[n] = (f, d)
    if '--com-rudp' in op: mapa.update(RUDP)
    out, alvos, avisos = [], [], []; relig = {}
    for x in op:
        if x.startswith('--religa='):
            for y in x[9:].split(','):
                m, q = y.split('=', 1); ex = elfo.E(q.replace('\\', '/')); relig.update({n: (m, v - ex.load[0][0]) for n, v in ex.exp.items()})
    for k, par in enumerate(a[1:]):
        mod, arq = par.split('=', 1); e = elfo.E(arq.replace('\\', '/')); base = e.load[0][0]; sl = saltos(e); L = []; fora = []; ds = desligados(e); R = []; mortas = []
        mapa_k = {**mapa, **MEM} if k and '--com-memoria' in op else mapa
        if e.ps5: mapa_k = {**mapa_k, **SIS}
        for slot, bruto in e.imp.items():
            n = e.nome(bruto); lib = e.lib(bruto)
            if n in mapa_k and e.ps5: L.append((slot - base, 0, *mapa_k[n], n))
            elif n in mapa_k:
                for s, d in sl.get(slot, []) + ds.get(slot, []): L.append((s - base, d, *mapa_k[n], n))
                if slot not in sl and slot not in ds: avisos.append(f'{mod}: {n} importada mas sem salto (usada por ponteiro?)')
            elif slot in ds:
                q = relig.get(bruto.split('#')[0])
                if q: R += [(s - base, d, *q, n) for s, d in ds[slot]]
                else: mortas.append(n)
            elif re.match(r'libSceNp|libSceNet|libSceInvitation|libSceHttp|libSceSsl', lib) : fora.append(f'{lib}: {n}')
        L.sort(key=lambda x: x[4])
        print(f'== {mod}: base 0x{base:x}, {len(L)} trocas'); [print(f'   0x{s:<8x} {n:36} -> {f or "(so guarda)"}') for s, d, f, g, n in L]
        print(f'   -- {len(fora)} funcoes de rede/PSN que ficam verdadeiras:'); [print('      ' + x) for x in sorted(set(fora))]
        t = f'T{k}'
        if e.ps5:
            pv = next(((va + m.start(1), m.group(1).decode()) for va, b, _m, fl in e.load if fl == 4 for m in re.finditer(rb'\0([A-Za-z][A-Za-z0-9 _.:/-]{14,40})\0', b) if len(set(m.group(1))) > 9), (0, ''))
            out.append(f'static const Tabela {t}[] = {{   /* {mod}: PS5 nativo, troca na tabela */\n' + ''.join(f'    {{ 0x{s:x}, {f"(void *){f}" if f else "0"}, {"&" + g if g else "0"}, "{n}", 0x{cru(e, base + s):x} }},\n' for s, d, f, g, n in L) + '};\n')
            if L: alvos.append(f'    {{ "{mod}", 0, 0, 0, 0, 0, {t}, (int)(sizeof({t}) / sizeof({t}[0])), 0x{pv[0] - base:x}, "{pv[1]}", 0, 0 }},\n')
            else: out.pop(); avisos.append(f'{mod}: nada a trocar, ficou de fora')
            continue
        out.append(f'static const Troca {t}[] = {{   /* {mod} */\n' + ''.join(f'    {{ 0x{s:x}, {d:#x}, {f"(void *){f}" if f else "0"}, {"&" + g if g else "0"} }},   /* {n} */\n' for s, d, f, g, n in L) + '};\n')
        if R:
            print(f'   -- {len(R)} saltos desligados que serao religados')
            out.append(f'static const Religa R{k}[] = {{   /* {mod}: funcoes que a copia adaptada desligou */\n' + ''.join(f'    {{ 0x{s:x}, {d:#x}, "{m}", 0x{v:x}, {chr(34) + n + chr(34) if n.startswith("_Z") else "0"} }},\n' for s, d, m, v, n in sorted(R)) + '};\n')
        if mortas: print('   -- continuam desligadas:', ', '.join(mortas))
        if L: alvos.append(f'    {{ "{mod}", {t}, (int)(sizeof({t}) / sizeof({t}[0])), 0' + (f', R{k}, (int)(sizeof(R{k}) / sizeof(R{k}[0]))' if R else ', 0, 0') + ', 0, 0, 0, 0, 0, 0 },\n')
        elif k == 0: sys.exit('nenhuma troca no eboot: arquivo cifrado ou errado?')
        else: out.pop(); avisos.append(f'{mod}: nada a trocar, ficou de fora')
        if k == 0:
            c = dirty(e); print('   DirtySDK (jogo da EA):', [f'0x{x:x} -> 0x{y:x}' for x, y in c] or 'nao')
            if len(c) == 1: out.insert(0, f'#define T_DIRTYSDK_TEXTO_IP   0x{c[0][0] - base:x}\n#define T_DIRTYSDK_TEXTO_SOCK 0x{c[0][1] - base:x}\n')
            elif c: avisos.append('DirtySDK: mais de um candidato, conferir no codigo')
    if len(alvos) > 1 and not any('mod_carregar' in x for x in out): avisos.append('ha modulos alem do eboot, mas ninguem chama sceKernelLoadStartModule: os que entrarem tarde nao serao trocados')
    for x in avisos: print('AVISO', x)
    if '--listar' in op: return
    p = os.path.join(AQUI, '..', 'jogos', a[0]); os.makedirs(p, exist_ok=True)
    with open(os.path.join(p, 'trocas.h'), 'w', encoding='utf8', newline='\n') as f:
        f.write('/* GERADO por tools/trocas.py - nao editar. Enderecos a partir do comeco de cada modulo. */\n#include "../../base/base.h"\n' + ('#include "../../base/np2.h"\n' if any('n2_' in x for x in out) else '') + ('#include "../../base/rudp.h"\n' if any('ru_' in x for x in out) else '') + '\n')
        f.write('\n'.join(out) + '\nAlvo ALVOS[] = {\n' + ''.join(alvos) + '};\nconst int N_ALVOS = (int)(sizeof(ALVOS) / sizeof(ALVOS[0]));\n')
    print('gravado', os.path.normpath(os.path.join(p, 'trocas.h')))
def cru(e, v):
    return next((struct.unpack_from('<Q', b, v - a)[0] for a, b, _m, f in e.load if a <= v < a + len(b)), 0) & 0xffffffff
if __name__ == '__main__': main()
