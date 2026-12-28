# Paletas v0.70 — correção em desenvolvimento da issue #4

A issue permanece aberta. Esta etapa corrige a aplicação das cores offline
nos retratos nativos; ainda falta homologar toda a matriz, incluindo os espelhos
de Evil Ryu e Violent Ken.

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
  A entrada HD 10 é diferente e atende o espelho, ainda pendente de validação.

Logs, leituras e capturas ficam em `desenvolvimento/out-v070/palette-visual`
e nos arquivos `palette-*-tests.log` e `core/arm-*-build.log` dessa rodada.
O alvo `ssf2t_offline_palette_tests` força asserts mesmo em Release.

## Pendências

Concluir a matriz de personagens/cores/modos e verificar os espelhos dos
personagens adicionais. As paletas
dos retratos próprios não coincidem com as dos corpos; não reutilizá-las por
índice sem uma correspondência comprovada. Esta evidência não encerra a issue
nem substitui crossplay, atualização assinada ou homologação final da v0.70.
