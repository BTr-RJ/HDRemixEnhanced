# Compilar a versão online (jogo e ponte EOS)

Compila, a partir de uma cópia limpa do repositório, o jogo com o netplay GGPO (TU023, janela de rollback de 8
quadros) e a ponte EOS, para Linux e para Windows x64. O Windows é compilado **a partir do Linux** (compilação
cruzada). Os scripts estão em `tools/online-build/`. Nada é escrito dentro do repositório.

O atraso de entrada (1 quadro) não é opção de compilação: os lançadores definem `SSF2T_INPUT_DELAY`.

Perfis de conexão, escolhidos por quem cria a sala com `SSF2T_NET_PROFILE`: `competitive` (padrão: atraso 1, janela
8), `balanced` (2, 8) e `high-latency` (3, 12); os dois últimos são experimentais e ignoram `SSF2T_INPUT_DELAY`.
A janela de 12 vem de `patches/ggpo/0002-runtime-rollback-window.patch`.

## Build incremental nativo no Windows

`tools/online-build/game-windows.py` usa a árvore já configurada em `~/ssf2t-build/work-windows`, o LLVM local e
o `VsDevCmd.bat` do Visual Studio Build Tools. Requer Python 3.11 ou mais recente como ferramenta de desenvolvimento.
O script sincroniza os arquivos que mudaram antes de cada build, preserva os timestamps dos demais e registra o
commit e os hashes em `out/build/win-amd64-release/build-source.json`.

```powershell
python tools/online-build/game-windows.py --git $gitExe --git-dir $gitDir --vs-dev-cmd $vsDevCmd ssf2t_hd_remix ssf2t_game_files_tests
```

`--git-dir` atende ao worktree movido cujo ponteiro ainda referencia o volume anterior. Para usar o runtime
pré-compilado da árvore com outro compilador instalado na máquina, configure uma vez
`--cmake-option=-DSSF2T_USE_RECORDED_RUNTIME_COMPILER=ON`. A verificação usa o compilador registrado e confere
o commit do SDK, os patches, os parâmetros do build e os hashes do runtime. Outras mudanças de configuração
podem ser passadas com `--cmake-option`. Para alterações nas fontes basta rodar o mesmo comando de build.

Para reutilizar a compilação nativa do GGPO em um pacote, passe
`-DCMAKE_CXX_FLAGS=-fmacro-prefix-map=<diretório-absoluto-do-GGPO>=ggpo` ao configurar o GGPO. Isso evita
caminhos locais nas mensagens compiladas da biblioteca estática. O script `ggpo.sh` já aplica essa opção.

## O que o Git não contém

Estas entradas são obrigatórias e **nunca devem ser commitadas**:

| Entrada | Para quê | Como obter |
| --- | --- | --- |
| Código gerado (`generated/base`, `generated/tu`) | jogo | `tools/codegen.ps1` **no Windows**, com o seu `default.xex` 0.0.1.3 e `default.xexp` (TU 0.0.2.3) |
| SDK ReXGlue do Windows já corrigido (`tools/rexglue/win-amd64`) | jogo Windows | no Windows: `tools/codegen.ps1` e `tools/build-patched-rexruntime.ps1` |
| EOS C SDK 1.20.0.3 (`.zip`) | ponte | portal de desenvolvedor da Epic (conta necessária) |
| MSVC 14.51.36231 e Windows SDK 10.0.26100.0 | Windows | Visual Studio Build Tools instalado em um Windows |

As versões e os hashes estão em `tools/online-build/versions.env` e `patches/rexglue-sdk/baseline.env`.

## Baixadas pelos scripts (precisam de rede na primeira vez)

| Dependência | Fixada em |
| --- | --- |
| CMake 3.31.6 e Ninja 1.13.2 (PyPI, em um venv próprio) | `tools/online-build/requirements.txt` |
| GGPO-Next v1.0.0 (GitHub) mais `patches/ggpo` | commit em `versions.env` |
| SDK ReXGlue 0.10.0 Linux (release do GitHub) | SHA-256 em `baseline.env` |
| Código-fonte do ReXGlue v0.10.0 e submódulos, mais `patches/rexglue-sdk` | commit em `baseline.env` |

## Pacotes do sistema (Linux)

- clang, lld e llvm **20** (`/usr/lib/llvm20/bin` ou `/usr/lib/llvm-20/bin`; outro local: `LLVM_BIN`).
- `git`, `rsync`, `unzip`, `curl`, `python3` com `venv`, `binutils` (`readelf`, `nm`), um GCC 13 ou mais novo
  (biblioteca padrão C++).
- Cabeçalhos para o runtime e o SDL: X11, Wayland, `wayland-protocols`, xkbcommon, libdecor, PipeWire, PulseAudio,
  ALSA, Vulkan, GTK 3. No Ubuntu 20.04, `tools/setup-linux-build-env.sh` instala todos.

Validado em CachyOS (Arch) e em uma árvore Ubuntu 20.04 isolada (abaixo).

## Ubuntu 20.04 isolado (glibc 2.31)

Binários para distribuir são compilados com glibc 2.31. `tools/online-build/container-focal.sh` cria árvores Ubuntu
20.04 sem root e sem Docker (namespaces de usuário do kernel); nada é instalado no sistema. Precisa de `unshare`,
`newuidmap`/`newgidmap` e de uma faixa em `/etc/subuid` e `/etc/subgid`. As árvores ficam em `SSF2T_FOCAL`
(padrão `~/ssf2t-focal`). `/dev/shm` e `/tmp` são privados; as outras pastas só são visíveis se você as montar.

```sh
bash tools/online-build/container-focal.sh create build
bash tools/online-build/container-focal.sh run build --ro tools /project-tools -- bash -c \
  'bash /project-tools/setup-linux-build-env.sh && apt-get install -y --no-install-recommends python3-venv python3-pip'
```

Depois, com uma cópia limpa do repositório em `~/ssf2t-dist/src`, abra um shell com as entradas montadas somente para
leitura e rode os comandos das seções seguintes dentro dele, **sem** `SSF2T_ALLOW_NEWER_GLIBC`:

```sh
bash tools/online-build/container-focal.sh run build \
  --bind ~/ssf2t-dist/src /src --bind ~/ssf2t-dist/build /build \
  --ro /caminho/generated /inputs/generated --ro /caminho/EOS-SDK-....zip /inputs/eos-sdk.zip \
  --ro /caminho/tools/rexglue/win-amd64 /inputs/win-sdk \
  --ro "/win/.../BuildTools/VC" /inputs/msvc --ro "/win/.../Windows Kits/10" "/inputs/kits/10" \
  -- bash
# dentro:
export SSF2T_BUILD=/build SSF2T_GENERATED=/inputs/generated SSF2T_EOS_SDK_ZIP=/inputs/eos-sdk.zip \
  SSF2T_WIN_SDK=/inputs/win-sdk
cd /src
```

A compilação Windows também pode ser feita ali dentro; assim os executáveis não levam caminhos da sua pasta pessoal.

## Comandos

```sh
export SSF2T_BUILD=~/ssf2t-build              # pasta de trabalho, fora do repositório e sem espaços
export SSF2T_GENERATED=/caminho/generated     # dispensável se estiver em <repositório>/generated
export SSF2T_EOS_SDK_ZIP=/caminho/EOS-SDK-60063259-Release-v1.20.0.3.zip
bash tools/online-build/setup.sh
```

### glibc

O projeto exige que o runtime Linux rode com glibc 2.31 (Ubuntu 20.04). Em um sistema mais novo, `game.sh linux`
para, a menos que você peça explicitamente uma compilação só para uso local:

```sh
export SSF2T_ALLOW_NEWER_GLIBC=1
```

Binários feitos assim **não devem ser distribuídos**: só rodam em sistemas com glibc igual ou mais nova.

A verificação original (`tools/build-patched-rexruntime.sh`) passa em silêncio quando o sistema está em outro idioma,
porque o `readelf` traduz a saída. Os scripts daqui usam `LC_ALL=C.UTF-8`; o script original não foi alterado.

### Linux

```sh
bash tools/online-build/ggpo.sh linux
bash tools/online-build/game.sh linux         # a primeira vez também compila o runtime ReXGlue
bash tools/online-build/bridge.sh linux       # termina com o --self-test da ponte
bash tools/online-build/test.sh               # suítes C++ listadas em tools/test.sh
```

Saídas: `$SSF2T_BUILD/out/game-linux` e `$SSF2T_BUILD/out/bridge-linux`. `test.sh` apaga os programas de teste antes
de recompilá-los.

### Windows x64 (a partir do Linux)

```sh
export SSF2T_WIN_SDK=/caminho/tools/rexglue/win-amd64
python3 -I tools/online-build/windows-sdk.py "/win/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC" \
  "/win/Program Files (x86)/Windows Kits/10"
bash tools/online-build/ggpo.sh windows
bash tools/online-build/game.sh windows
bash tools/online-build/bridge.sh windows
```

Saídas: `$SSF2T_BUILD/out/game-windows` e `$SSF2T_BUILD/out/bridge-windows`.

`game.sh windows` aceita um SDK do Windows somente se os arquivos conferem com o registro dele
(`rexruntime-patch.txt`), se vieram do commit fixado do ReXGlue e se foram feitos com os mesmos patches deste
repositório. Depois de compilar, `fix-manifest.py` recoloca o manifesto original: sem isso o Windows recusa o
programa ("configuração lado a lado incorreta").

Compilar **no** Windows com GGPO não está coberto por este roteiro.

## Compatibilidade entre dois PCs

Os dois PCs só se encontram online se o código do jogo for o mesmo. O registro (`build-facts.json`) é gerado assim:

```sh
W=$SSF2T_BUILD/work-linux
python3 -I tools/eos-casual-direct.py facts --exe $W/out/build/linux-amd64-release/ssf2t_hd_remix \
  --build-dir $W/out/build/linux-amd64-release \
  --bridge $SSF2T_BUILD/out/bridge-linux/ssf2t_eos_bridge --eos-library libEOSSDK-Linux-Shipping.so \
  --ggpo-source $SSF2T_BUILD/deps/ggpo-next --root $W --out build-facts.json
```

O campo `game_revision` precisa ser igual nos dois lados.

Para um jogo Windows compilado aqui, rode o mesmo comando com `--exe` em `out/game-windows`, `--build-dir` em
`work-windows/out/build/win-amd64-release`, a ponte de `out/bridge-windows`, `--eos-library
EOSSDK-Win64-Shipping.dll` e `--root` em `work-windows`.

## Pacotes de teste portáteis

Depois de `game.sh` e `bridge.sh`:

```sh
bash tools/online-build/package.sh linux      # dentro da árvore 20.04: leva a biblioteca C++ dela
bash tools/online-build/package.sh windows
```

Saídas em `$SSF2T_BUILD/packages`: a pasta, o `.tar.gz` (Linux) ou `.zip` (Windows) e o `.sha256`. Os símbolos de
depuração do Linux ficam em `...-symbols/`, fora do pacote. O `build-facts.json` é gerado sobre os arquivos já
empacotados.

O script recusa o pacote se: algum binário Linux pedir mais que GLIBC 2.31 ou GLIBCXX 3.4.32; faltar uma DLL no
Windows; houver arquivo do jogo, `assets/characters`, log ou JSON do EOS. Para conferir também credenciais e dados
pessoais, passe `SSF2T_EOS_CONFIG=/caminho/eos-online.json` (os valores só são comparados, nunca copiados nem
impressos) e `SSF2T_FORBIDDEN="usuario:/home/usuario"`.

Os pacotes não levam arquivos do jogo nem credenciais. Sem `assets/characters`, Evil Ryu e Violent Ken ficam
indisponíveis. Arquivos dos lançadores: `tools/portable-linux/` e `tools/portable-win/`
(`3-partida-anfitriao.cmd`, do teste antigo com Dev Auth Tool, não entra no pacote).

## Limites

- Os scripts não instalam arquivos do jogo e não configuram o EOS (as credenciais ficam fora do repositório).
- Os binários do jogo não são idênticos byte a byte entre pastas ou máquinas diferentes; compare `game_revision`.
- As suítes que precisam das imagens originais do jogo aparecem como `SKIP`. Não há suítes no Windows neste roteiro,
  e os programas Windows compilados aqui só podem ser executados e testados em um Windows.
