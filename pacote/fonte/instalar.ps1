param([string]$Jogo = "", [switch]$Remover, [string]$Paks = "$env:LOCALAPPDATA\MultiVersus\Saved\Paks", [switch]$SemRede, [string]$Servidor = "")
$ErrorActionPreference = "Stop"
$porta = 8000
$aqui = Split-Path -Parent $MyInvocation.MyCommand.Path

function Parar([string]$texto) { Write-Host ""; Write-Host $texto -ForegroundColor Yellow; exit 1 }

function Achar-Jogo {
    $steam = (Get-ItemProperty "HKCU:\Software\Valve\Steam" -ErrorAction SilentlyContinue).SteamPath
    if (-not $steam) { return $null }
    $pastas = @($steam)
    $lista = Join-Path $steam "steamapps\libraryfolders.vdf"
    if (Test-Path -LiteralPath $lista) {
        $texto = [IO.File]::ReadAllText($lista)
        $pastas += [regex]::Matches($texto, '"path"\s+"([^"]+)"') | ForEach-Object { $_.Groups[1].Value -replace '\\\\', '\' }
    }
    foreach ($p in $pastas) {
        $w = Join-Path $p "steamapps\common\MultiVersus\MultiVersus\Binaries\Win64"
        if (Test-Path -LiteralPath (Join-Path $w "MultiVersus-Win64-Shipping.exe")) { return $w }
    }
    return $null
}

# O pacote do amigo já vem com o endereço; o público vem com IP_DO_SERVIDOR e pergunta.
$ajustes = [IO.File]::ReadAllText((Join-Path $aqui "plugins\OpenVersus\OpenVersus.toml"))
$perguntar = $ajustes.Contains("IP_DO_SERVIDOR")
if (-not $perguntar) { $Servidor = [regex]::Match($ajustes, 'ServerUrl = "http://([^:/"]+)').Groups[1].Value }
elseif (-not $Remover) {
    if (-not $Servidor) { $Servidor = Read-Host "Digite o IP do servidor (peça para quem hospeda)" }
    $Servidor = $Servidor.Trim(); $ip = $null
    if ($Servidor -notmatch '^\d{1,3}(\.\d{1,3}){3}$' -or -not [Net.IPAddress]::TryParse($Servidor, [ref]$ip)) { Parar "Isso não é um IP (exemplo: 192.168.0.10). Nada foi mudado." }
}

if (-not $Jogo) { $Jogo = Achar-Jogo }
if (-not $Jogo -or -not (Test-Path -LiteralPath (Join-Path $Jogo "MultiVersus-Win64-Shipping.exe"))) {
    Parar "Não achei o MultiVersus. Instale o jogo pela Steam (ele precisa estar na sua biblioteca) e rode de novo."
}
if (Get-Process -Name "MultiVersus-Win64-Shipping", "MultiVersus" -ErrorAction SilentlyContinue) { Parar "O MultiVersus está aberto. Feche o jogo e rode de novo." }

Write-Host "Jogo: $Jogo"
$mod = Join-Path $Jogo "plugins\OpenVersus"
$dll = Join-Path $Jogo "xinput1_3.dll"
$copia = Join-Path $Jogo "copia-antes-do-servidor"
$copiaMod = Join-Path $copia "OpenVersus"
$copiaDll = Join-Path $copia "xinput1_3.dll"
$marca = Join-Path $mod "servidor-do-amigo.txt"

if ($Remover) {
    if (-not (Test-Path -LiteralPath $marca)) { Parar "O nosso mod não está instalado. Nada foi mudado." }
    Remove-Item -LiteralPath $mod -Recurse -Force
    Remove-Item -LiteralPath $dll -Force -ErrorAction SilentlyContinue
    if (Test-Path -LiteralPath $copiaMod) { Move-Item -LiteralPath $copiaMod -Destination $mod }
    elseif (Test-Path -LiteralPath $Paks) { Get-ChildItem -LiteralPath $Paks -File | Where-Object { $_.Name -match '^OVS_.*P\.(pak|ucas|utoc)$' } | Remove-Item -Force }
    if (Test-Path -LiteralPath $copiaDll) { Move-Item -LiteralPath $copiaDll -Destination $dll }
    if (Test-Path -LiteralPath $copia) { Remove-Item -LiteralPath $copia -Recurse -Force }
    Write-Host "Pronto: o mod foi removido e o que havia antes voltou." -ForegroundColor Green
    exit 0
}

# O que já existia (outro mod, por exemplo) é guardado uma vez só, para o REMOVER devolver.
if (-not (Test-Path -LiteralPath $marca)) {
    if ((Test-Path -LiteralPath $mod) -or (Test-Path -LiteralPath $dll)) { New-Item -ItemType Directory -Force -Path $copia | Out-Null }
    if (Test-Path -LiteralPath $mod) { Move-Item -LiteralPath $mod -Destination $copiaMod }
    if (Test-Path -LiteralPath $dll) { Move-Item -LiteralPath $dll -Destination $copiaDll }
}
New-Item -ItemType Directory -Force -Path $mod | Out-Null
Set-Content -LiteralPath $marca -Value "Instalado pelo pacote do MultiVersus Online." -Encoding UTF8
Copy-Item -Path (Join-Path $aqui "plugins\OpenVersus\*") -Destination $mod -Recurse -Force
Copy-Item -LiteralPath (Join-Path $aqui "xinput1_3.dll") -Destination $dll -Force

foreach ($f in Get-ChildItem -LiteralPath (Join-Path $aqui "plugins\OpenVersus") -Recurse -File) {
    $destino = Join-Path $mod $f.FullName.Substring((Join-Path $aqui "plugins\OpenVersus").Length + 1)
    if (-not (Test-Path -LiteralPath $destino) -or (Get-Item -LiteralPath $destino).Length -ne $f.Length) { Parar "O arquivo $($f.Name) não ficou no lugar. O antivírus pode ter barrado. Não desligue o antivírus: mande um print para quem te passou o pacote." }
}
if ($perguntar) { [IO.File]::WriteAllText((Join-Path $mod "OpenVersus.toml"), $ajustes.Replace("IP_DO_SERVIDOR", $Servidor), (New-Object Text.UTF8Encoding($false))) }
Write-Host "Mod instalado." -ForegroundColor Green

if (-not $SemRede) {
    Write-Host "Procurando o servidor..."
    $c = New-Object Net.Sockets.TcpClient
    try { $ok = $c.ConnectAsync($servidor, $porta).Wait(6000) -and $c.Connected } catch { $ok = $false } finally { $c.Close() }
    if ($ok) { Write-Host "Servidor encontrado. Pode abrir o jogo pela Steam." -ForegroundColor Green }
    else { Write-Host "O mod está instalado, mas o servidor não respondeu. Confira o LEIA-ME e se o servidor ($Servidor) está ligado, e rode este instalador de novo." -ForegroundColor Yellow }
}
