# Licenciamento: GPL-2.0-only × EOS SDK (auditoria, 07/12/2026)

Auditoria técnica, não parecer jurídico. Objetivo: distribuir o HD Remix Enhanced com EOS completo e o Overlay oficial
da Epic (ponte EOS como DLL no processo do jogo, arquitetura mantida).

## Componentes e licenças

| Componente | Onde roda | Licença | Titular |
| --- | --- | --- | --- |
| Código base do port (hooks, patches do guest, launcher do port, plataforma) | no processo do jogo | GPL-2.0-only | Saulob (único contribuidor do repositório original: 86 commits, nenhum outro) |
| Código próprio do Enhanced (online, ponte EOS, ranked, torneio, updater novo, ssf2t-setup) | no processo do jogo / ponte | GPL-2.0-only hoje (herdado do repositório) | BTr-RJ |
| Código recompilado do jogo (gerado pelo ReXGlue a partir do `default.xex`) | compilado no `ssf2t_hd_remix.exe` | proprietário | Capcom |
| ReXGlue SDK / runtime (`rexruntime.dll`) | no processo | BSD-3-Clause (com partes do Xenia, BSD) | autores do ReXGlue/Xenia |
| FFmpeg, libmspack (estáticos dentro do `rexruntime.dll`) | no processo | LGPL-2.1 | respectivos autores |
| TRG Launcher (fork), GGPO-Next/GGPO, miniz, nanosvg, SDL3, ImGui etc. | no processo | MIT / zlib / BSD | respectivos autores |
| EOS SDK (`EOSSDK-Win64-Shipping.dll`), Overlay, Bootstrapper | no processo (DLL) | Contrato de Desenvolvedor EOS (proprietário) | Epic Games |

Medida do código base: `src` tinha 54.084 linhas C/C++ na v0.4.0 importada (commit b6f5bf6); de lá até o HEAD foram
8.635 inserções e 9.052 remoções em `src`. Cerca de 80% das linhas atuais de `src` ainda são do código base GPL.

## Impedimentos concretos

1. **EOS no processo de um programa GPL.** A GPL-2.0 exige que a obra combinada distribuída esteja inteira sob a GPL. O
   EOS SDK não pode estar, e o contrato EOS proíbe combinar ou distribuir o SDK com código cuja licença o sujeite a
   outros termos. A ponte EOS é DLL carregada no processo do jogo, e o Overlay exige isso. Renomear, separar em DLL,
   baixar à parte ou compilar localmente não muda a natureza da combinação (como você mesmo indicou).
2. **Código recompilado do jogo no mesmo executável.** O `ssf2t_hd_remix.exe` liga o código GPL do port ao código
   gerado a partir do executável da Capcom. Os titulares do código GPL podem conceder a exceção para suas próprias
   contribuições. Os direitos sobre o jogo e seu executável recompilado dependem dos titulares desses materiais.
3. Não há impedimento nos demais componentes: BSD/MIT/zlib são compatíveis; o LGPL do FFmpeg/libmspack fica em DLL
   substituível com os avisos; o EOS não é afetado por eles.

## RedBaron_Recomp

Inspecionado no código-fonte (`launcher/`, `port/`, `port/eos/`, `CREDITS.md`): todo o código próprio é de BTr-RJ,
sem arquivo de licença (todos os direitos reservados); componentes de terceiros são ReXGlue/ReXAuto (BSD),
SDL_GameControllerDB (zlib), FidelityFX, DLSS e EOS. **Não há código GPL, então o RedBaron não tem este conflito.**
O EOS entra lá como bibliotecas próprias pré-compiladas (`port/eos/bundled.cmake`) ligadas ao EOSSDK, e o jogo é
compilado na máquina do jogador, o que também evita distribuir código recompilado da Capcom. Sugestão para o RedBaron:
adicionar um `LICENSE` explícito (hoje a ausência deixa os direitos de contribuidores indefinidos).

O launcher e o atualizador do RedBaron são C#/WPF e confiam no SHA-256 que o GitHub publica para cada asset. O
Enhanced mantém o atualizador próprio, multiplataforma e com manifesto assinado (Ed25519), que é mais forte. Aproveitar
o RedBaron não resolve o item 1, porque o conflito vem do código base do Saulob, não da arquitetura EOS.

## Solução de menor impacto

Uma exceção por escrito precisa cobrir as contribuições de cada titular do código GPL envolvido. O histórico aponta
Saulob para a base importada e BTr-RJ para suas contribuições ao Enhanced. A lista de titulares deve ser confirmada
pelo conteúdo e pelos avisos da revisão indicada na autorização. A exceção proposta trata da obrigação GPL que
alcançaria os componentes combinados. Os direitos sobre o jogo continuam sujeitos aos respectivos titulares. A
combinação EOS precisa atender ao contrato da Epic, especialmente às seções 3 e 4.1(c), e aos adendos aplicáveis.
[Modelo de exceção GPLv2 da GNU](https://www.gnu.org/licenses/gpl-faq.html#GPLIncompatibleLibs).
[Contrato de desenvolvedor EOS](https://onlineservices.epicgames.com/services/terms/agreements).

### Minuta para avaliação

Preencher com nome do titular, repositório, commit ou tag exatos e os arquivos ou contribuições cobertos. Guardar a
autorização assinada com os avisos e o código-fonte distribuído. Cada titular pode usar a mesma minuta para seu código.

**Português**

> Eu, [titular], concedo a todos os destinatários destes arquivos de [repositório, commit/tag e escopo], na medida
> dos direitos que detenho sobre eles, a seguinte permissão adicional à GNU GPL versão 2. É permitido usar,
> reproduzir, modificar, compilar e combinar este código e obras nele baseadas, inclusive por vinculação estática,
> dinâmica, carregamento em processo ou comunicação com uma ponte externa, com (a) o SDK do Epic Online Services,
> suas bibliotecas de execução, Overlay oficial e Bootstrapper e (b) o código gerado pelo ReXGlue a partir dos
> executáveis originais de Super Street Fighter II Turbo HD Remix para Xbox 360, inclusive a imagem obtida com o
> Title Update #1 (0.0.2.3). É permitido distribuir o executável ou pacote resultante sem licenciar esses componentes
> sob a GPL nem entregar o código-fonte deles, desde que o distribuidor tenha os direitos necessários de seus
> titulares e cumpra os termos aplicáveis a esses componentes. Para o restante da obra combinada, permanecem as
> obrigações da GPLv2, inclusive disponibilizar o código-fonte correspondente completo com os scripts de compilação
> e instalação e preservar os avisos exigidos. Quem modificar o código coberto pode estender esta permissão às suas
> próprias contribuições. Esta autorização abrange exclusivamente os direitos do signatário sobre o código indicado.

**English**

> I, [copyright holder], grant all recipients of the files identified by [repository, commit/tag and scope], to the
> extent of my rights in those files, the following additional permission under the GNU GPL version 2. You may use,
> copy, modify, build and combine this code and works based on it, including by static or dynamic linking, in-process
> loading or communication through an external bridge, with (a) the Epic Online Services SDK, its runtime libraries,
> official Overlay and Bootstrapper and (b) the code generated by ReXGlue from the original Xbox 360 executables of
> Super Street Fighter II Turbo HD Remix, including the image produced with Title Update #1 (0.0.2.3). You may
> distribute the resulting executable or package without licensing those components under the GPL or providing their
> source code, provided you have the necessary rights from their respective owners and comply with their applicable
> terms. The GPLv2 applies to the rest of the combined work, including its obligation to provide complete
> corresponding source with the build and installation scripts and to retain required notices. Modifiers may extend
> this permission to their own contributions. This grant covers only the signer's rights in the identified code.

### Title Update #1 (TU023)

O Xbox identifica o jogo como conteúdo XBLA, e as regras de bens digitais da Microsoft limitam o uso pela licença
aplicável, inclusive para itens gratuitos. A documentação pública consultada não autoriza o Enhanced a redistribuir
o pacote STFS do TU023, o `default.xexp` extraído ou a imagem recompilada. Obter por uma URL oficial, embutir no
instalador, espelhar no GitHub e distribuir por atualização ou reparo requerem direitos e termos adequados para
cada uso. A exceção GPL acima trata exclusivamente do código GPL.
[Publicação do jogo no Xbox Wire](https://news.xbox.com/en-us/2008/11/26/arcade-super-street-fighter-ii-turbo-hd-remix/).
[Regras da Microsoft para bens digitais](https://support.microsoft.com/en-us/windows/apps/usage-rules-for-digital-goods-rules).

O fluxo disponível recebe o jogo e o TU da própria cópia do jogador, obtidos pelo Xbox pelos canais autorizados
para sua conta, observados os termos aplicáveis. A Microsoft informa que conteúdos já adquiridos continuam
disponíveis, sem confirmar a disponibilidade específica do TU023 nesta revisão. Se o jogador já possui o TU023
instalado, a validação reaproveita o arquivo. O instalador aceita uma fonte automatizada verificada quando ela for
autorizada e configurada em uma versão futura.
[Comunicado sobre a loja Xbox 360](https://news.xbox.com/en-us/2023/08/17/xbox-360-store-will-close-july-2024/amp/).

Alternativas, se a permissão não vier:

- Substituir o código base GPL por implementação própria (cerca de 80% de `src`, hooks e patches do guest). Funciona
  juridicamente, mas é a reescrita ampla que só se justifica sem a exceção.
- Distribuir o Enhanced sem EOS (online indisponível). Não atende ao requisito do Overlay obrigatório.

A distribuição pública fica bloqueada até que os direitos sobre a combinação GPL/EOS e os materiais do jogo sejam
esclarecidos. O fluxo local de desenvolvimento mantém a ponte, o SDK e o Overlay nas plataformas aprovadas.
