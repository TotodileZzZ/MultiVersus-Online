# MultiVersus Online

Servidor próprio do MultiVersus, desligado pela Warner, para jogar com amigos. Projeto gratuito e para aprendizado,
feito sobre o [OpenVersus](https://github.com/openversus) (licença MIT).

## O que tem aqui

| Pasta | O que é | Base |
| --- | --- | --- |
| `servidor/` | login, salas, filas, perfil e loja (C#/.NET 10, MongoDB e Redis, em Docker) | `openversus/ovs-http-server` |
| `partida/` | a luta em si: o nó P2P, o servidor reserva e o ponto de encontro | `openversus/ovs-rollback-server` |
| `mod/` | o mod do jogo no PC (arquivo `.asi`) | `openversus/ovs-client` |
| `ps5/` | plugin do jogo nativo de PS5 (v01.055), para console com nexHEN | nosso |
| `pacote/` | instalador para mandar a um amigo | nosso |
| `notebook/` | scripts para instalar e configurar no servidor | nosso |
| `catalogo/` | gera a lista de personagens e itens que o banco novo precisa | nosso |

O primeiro commit é o código original, com a versão exata de cada parte. Do segundo em diante estão as nossas mudanças.

## Baixar

Os arquivos prontos estão na [release](https://github.com/TotodileZzZ/MultiVersus-Online/releases), um zip para cada aparelho, com
as instruções dentro. Baixe só o do seu:

- **PC (Steam):** o instalador pergunta o IP do servidor.
- **PS5 (`PPSA03190` 01.055.000, com nexHEN):** o IP vai no `server.txt`.

É preciso ter um servidor ligado: veja "Colocar no ar". O zip do PC não traz o nó P2P, que só aceita o servidor para o qual
foi compilado; sem ele, as lutas passam pelo servidor. Para ter P2P, compile o nó com o seu endereço e a sua chave.

## Nossas mudanças

- Quem entra recebe o nome público da Steam em vez de `OpenVersus_123...`.
- Saíram o cartão, o link e o botão que levavam à página externa de trocar o nome.
- Catálogo com 1869 itens, sem o qual nenhum personagem aparece liberado.
- **Jogo como era no fim:** saíram as regras, os modos, o painel e os arquivos extras do OpenVersus; voltaram
  as maestrias da Warner.
- **Sem o que não serve mais**, já que tudo vem liberado: passe e loja desligados, conta e personagens no nível máximo
  com as recompensas resgatadas, gleamium em 0 e sem o cartão de progresso da tela inicial. Os ajustes são `Menus__*`
  em `notebook/gerar-config.sh`; o cartão sai pelo mod no PC e pelo plugin no PS5.
- **PS5:** o plugin leva o jogo ao nosso servidor, sem PSN, passa pela trava de data e evita a queda no fim da luta.
  A conta usa o nome do usuário do console.
- O nó P2P confia no nosso servidor e na nossa chave pública (`partida/pki/casa`).

## Situação em 01/01/2027

| | |
| --- | --- |
| Login, menus e personagens no PC | funcionando |
| Luta contra bot em sala personalizada | funcionando |
| Luta entre dois PCs | falta testar |
| Luta contra bot no PS5 | funcionando |
| PS5 contra PC, pela fila 1v1 | funcionando |
| Ranqueada, 2v2 e todos contra todos | falta testar |
| Salas personalizadas | funcionando |
| Passe e loja | desligados (comprar fechava o jogo) |

## Colocar no ar

No servidor (Debian), com `servidor/`, `partida/` e os scripts em `~/multiversus-local`:

1. `sudo bash scripts/instalar-docker.sh`
2. `bash scripts/gerar-config.sh <IP do servidor>` cria as senhas e chaves **na própria máquina**.
3. `bash scripts/construir.sh`
4. `servidor/deploy/ovs.sh check` e depois `servidor/deploy/ovs.sh up`
5. `bash scripts/carregar-catalogo.sh`

Os endereços `192.168.x.x` que aparecem nos arquivos são da nossa rede local: troque pelos seus.

Portas: 8000 e 3001 (TCP), 41234 e 41235 (UDP).

## Compilar no Windows

- **Mod:** `mod/build.ps1 publish` (.NET 10 e C++ do Visual Studio; o `vswhere.exe` precisa estar no PATH).
- **Nó:** em `partida/`,
  `dotnet publish OVSRollbackNode/OVSRollbackNode.csproj -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -p:PublishReadyToRun=true -p:IncludeNativeLibrariesForSelfExtract=true "-p:NodeTrust=<endereço> <chave pública>" -p:NodeVersion=<versão do mod> -o out/node-win-x64`.
  A versão tem de ser igual à do mod, senão ele troca o nó pelo oficial.
- **Plugin do PS5:** em `ps5/`, `bash tools/build.sh mvs` e depois `python tools/instala.py <IP do PS5> PPSA03190 mvs
  /data/GoldHEN/MVS <IP do servidor>`, com o jogo fechado. Precisa do LLVM e do OpenOrbis (pasta na variável `RB4`).
  Mexer no console é por sua conta e risco.
- **Pacote do amigo:** `pacote/montar.sh <pasta do mod oficial extraído>`, com o número da rede em `pacote/rede.txt`.
- **Zips da release:** `pacote/montar-release.sh <versão>`.

## O que não está aqui

Senhas, a chave privada, o número da rede ZeroTier e arquivos do jogo.

## Licenças

O código do OpenVersus é MIT (veja o `LICENSE` de cada pasta). MultiVersus e seus personagens são da Warner Bros.;
este projeto não tem ligação com ela.
