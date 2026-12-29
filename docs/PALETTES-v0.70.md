# Paletas v0.70 — correção em desenvolvimento da issue #4

A issue permanece aberta. Esta etapa corrige a aplicação das cores offline
nos retratos nativos; a homologação integrada permanece pendente. Os espelhos receberam
uma correção de apresentação validada nos casos descritos abaixo.

## Causa e implementação

A seleção e o VS consultam a cor em `lutador + 0x3B1`; pós-luta e Continue
consultam os bytes globais. A rotina anterior aplicava a política somente
durante a luta e o VS. Além disso, o TU023 zera os dois indicadores de jogador
humano antes do pós-luta: uma extensão que consultasse esses indicadores na
tela de resultado continuava deixando de aplicar a cor.

O desenho agora distingue seleção, VS, luta e resultado. A seleção respeita
a opção de cor clássica do Arcade sem consumir o sorteio da CPU. A luta guarda
as duas cores efetivamente desenhadas, na ordem P1/P2, para os retratos de
resultado e Continue. O próximo início de luta limpa esse registro; o sorteio
já feito no VS continua válido. Os bytes do jogo são restaurados após cada
desenho, e os contextos online continuam excluídos da política offline.

## Evidências de 28/12/2026

- Teste de estado executado em Windows x64, Linux glibc 2.31 e no Moto ARM64,
  com asserts ativos: dez cores, seleção, VS, três rounds, resultados,
  espelhos, restauração e revanche.
- Núcleo do jogo recompilado nas três plataformas, reutilizando os objetos
  não afetados. Nenhum pacote público foi substituído.
- Validação visual Windows em Classic Arcade: Ken vermelho na seleção,
  luta, pós-luta e Continue; Cammy com a mesma combinação de cores na luta
  e no retrato pós-luta. Perfil de teste separado dos dados do jogador.
- A leitura pontual de diagnóstico confirmou os indicadores humanos `[1,0]`
  durante a luta e `[0,0]` no pós-luta. A rodada anterior ainda exibia o
  retrato de Ken em branco; a repetição após preservar as cores exibiu vermelho.
- Casos adicionais capturados no Windows: Ryu com cor alternativa em HD Remix,
  Akuma e Evil Ryu em HD Remix, e Violent Ken em Classic Arcade. Seleção, VS,
  rounds e resultado dos três personagens adicionais têm capturas próprias.
- O inventário dos recursos existentes mostrou que as entradas HD 0–9 de cada
  personagem adicional são idênticas entre si. As dez paletas Classic desses
  personagens também são idênticas. Portanto, a mesma cor do retrato nesses
  índices corresponde ao recurso distribuído; não faltam dez variantes de arte.
  A entrada HD 10 é diferente e atende o espelho.

Logs, leituras e capturas ficam em `desenvolvimento/out-v070/palette-visual`
e nos arquivos `palette-*-tests.log` e `core/arm-*-build.log` dessa rodada.
O alvo `ssf2t_offline_palette_tests` força asserts mesmo em Release.

## Espelhos e retratos independentes por lado

Os retratos usam índices diferentes dos sprites. A variante de P2 agora
transfere a mudança dos materiais pelas âncoras das paletas existentes,
preservando sombras, transparência e cabelo. As texturas normais e de espelho
são armazenadas separadamente. Os empréstimos temporários das tabelas de
retratos usam identificadores distintos por lado e restauram todos os bytes,
inclusive quando o desenho termina por exceção. Nenhum BIN é alterado.

Evil Ryu e Violent Ken foram verificados em espelhos HD Remix e Classic no
Windows: seleção, VS, luta/HUD e pós-luta. Evil Ryu também passou no Linux
glibc 2.31. A repetição de Violent Ken no Linux confirmou também os retratos
finais. A captura anterior atrasada continua excluída do aceite. Referência:
`validation/v070-linux-violent-mirror.json`.
As marcas alaranjadas do retrato derrotado de Violent Ken existem no recurso
original; não foram introduzidas pela conversão de cores.

Contratos de empréstimos, limites das tabelas, canais ABGR/ARGB, transparência,
pele e cabelo passaram em Windows e Linux. Os três núcleos foram recompilados.
O índice de evidências e hashes está em `validation/v070-palette-mirrors.json`.
Os dez índices normais e sorteios entre rounds reutilizam os testes anteriores
aprovados nas três plataformas, pois a política determinística não mudou.

## Pendências

A validação de 29/12 encontrou uma passagem adicional: o TU023 zera os dois
indicadores humanos cerca de 600 ms antes de abandonar a apresentação da luta.
Nesse intervalo após o KO, os sprites voltavam às cores nativas. O desenho
agora reutiliza as cores já exibidas, somente nesse intervalo, e restaura os
bytes originais ao terminar. A simulação e o sorteio não foram alterados.
O teste do adaptador real falhou antes e passou em 22 casos no Windows, Linux
Focal e Moto ARM64, incluindo restauração após exceção e exclusão online.
Uma luta Windows Ryu/Dee Jay confirmou a cor da CPU nos rounds, no final do KO
e no retrato pós-luta. O Moto confirmou seis sequências de Akuma, Evil Ryu
e Violent Ken em HD Remix e Classic Arcade, com cores da CPU retidas entre
rounds, KO e retratos. O índice registra os limites e corrige nomes antigos
de capturas: `validation/v070-moto-palette-sequences.json`.
Evidências: `validation/v070-palette-ko-tail.json`.

Os quatro espelhos físicos Android de Evil Ryu e Violent Ken em HD Remix e
Classic passaram pelas capturas revisadas de seleção, VS, luta e HUD.
A entrada VS de Evil Ryu HD exigiu uma captura curta complementar; foi
conferida antes de aceitá-la. Os cursores extras permanecem nas casas corretas.
Versus local usa a tela nativa de estatísticas, sem retratos Arcade pós-luta;
não contar essa tela como prova desses retratos. Duas saídas nativas encerraram
a função principal e a thread SDL. Consulte `validation/v070-moto-mirrors.json`.

Permanecem a cobertura visual restante da matriz e a homologação integrada.
Esta evidência não encerra a issue nem substitui
crossplay, atualização assinada ou homologação final da v0.70.
