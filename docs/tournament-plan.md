# Tournament — plano para o HD Remix Enhanced

## Primeira versão

Torneio online por convite para 4 ou 8 jogadores, em eliminação simples. Cada confronto usa o primeiro a duas vitórias (FT2). O organizador fecha as inscrições, revisa a ordem dos participantes e inicia a chave. A lista de inscritos mostra os nomes Epic. Cada jogador vê o próximo adversário, confirma que está pronto e volta à chave ao terminar a série. O campeão e os resultados ficam visíveis até o encerramento da sala.

Esse recorte é uma proposta para o primeiro piloto. Chaves públicas, outros formatos, espectadores e classificação de Tournament ficam para outra fase.

## Integração

- Criar um lobby EOS dedicado ao torneio e um identificador de busca próprio por versão e ambiente. O lobby do torneio concentra convites, presença, inscritos e o estado da chave. Os confrontos continuam em lobbies privados de dois jogadores, sem associação à presença, pois a EOS associa só um lobby à presença de cada jogador. Validar primeiro que a ponte mantém os dois lobbies sem alterar o fluxo casual e Ranked. [Referência de criação de lobby EOS](https://dev.epicgames.com/docs/api-ref/structs/eos-lobby-create-lobby-options)
- Separar o estado do torneio do contexto de combate em `tools/eos-p2p-bridge.cpp`. Hoje esse código mantém um `lobby_id_` de partida e um adversário, e cria salas com dois membros. Reusar a negociação de personagens, perfis, EOS P2P e GGPO-Next do confronto casual. Restringir cada confronto aos dois inscritos previstos e vincular a partida ao ID do torneio, da série e da tentativa.
- Usar o dono do lobby EOS como coordenador da chave. Publicar versão, fase, vagas e resultados compactos por revisão, aguardando a confirmação do serviço. Guardar relatórios de cada jogador como atributos de membro. Usar os identificadores EOS na associação local dos inscritos. Evitar publicar dados de conta em atributos visíveis fora do lobby. A chave é temporária e segue o modelo de confiança entre os jogadores. O modo não grava no ledger, nas Stats ou nas Leaderboards do Ranked. [Referência de estados e atributos dos lobbies EOS](https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/lobby-interface/lobby-interface-reference)
- Negociar uma capacidade de Tournament no `hello` e expor operações e eventos próprios no protocolo em `src/online`. Reativar a linha do modo em `src/online_menu.cpp` somente quando a capacidade estiver disponível. Avaliar as telas TU023 existentes da chave e do lobby. Se dependerem de XSession legada, reaproveitar os textos e usar painel nativo no ponto de entrada do menu. Convites passam pelo F6 e pelo Overlay Windows quando suportados.

## Resultados e recuperação

O coordenador avança uma série somente após dois resultados concordantes. Relatórios repetidos devem ser idempotentes, e relatórios antigos, de outro confronto ou de quem não participa devem ser ignorados. Se houver divergência, desconexão ou ausência, a série fica pendente. O organizador pode ordenar nova tentativa ou registrar desistência com motivo visível. Partidas empatadas não somam vitória.

No piloto, a saída inesperada do organizador pausa o avanço. A retomada após promoção EOS só entra no modo quando for possível recuperar a última revisão confirmada e validar as séries pendentes com testes de eventos fora de ordem. Se o lobby encerrar, o torneio termina e cada cliente pode exibir o último estado que recebeu.

## Ordem de implementação e aceite

1. **Chave e protocolo.** Modelar e testar 4/8 jogadores, avanço, campeão, duplicatas, divergência, abandono, reconexão e revisões fora de ordem com testes locais. Sem build do jogo nesta fase.
2. **Spike EOS Dev.** Usar clientes de automação para validar convites, a convivência dos dois lobbies, a presença e a associação dos dois adversários ao combate. Confirmar requisitos da política Dev antes de propor mudanças no portal.
3. **Interface e piloto.** Rodar um torneio completo de quatro contas no Dev. Cobrir ao menos um confronto Windows/Linux, uma recusa de convite, uma desconexão com nova tentativa e o retorno à chave sem reiniciar o jogo. Conferir o F6 nos dois sistemas e o Overlay no Windows. Conferir que nenhuma atualização de Tournament chega ao Ranked. Agrupar em uma compilação por plataforma após validar as partes locais.
## Onde o piloto está integrado

A linha original **Multiplayer > Tournament Match** do TU023 abre a chave e mantém o menu de partidas casuais como ponto de entrada para cada confronto. Ao aceitar um convite de Tournament pelo F6 ou pelo Overlay, o jogador entra na sala coordenadora. Para começar um confronto, ambos sinalizam que estão prontos. O primeiro da chave usa **Jogar confronto**, que aciona a criação da partida casual pelo fluxo original. O segundo é encaminhado pelo convite EOS do confronto. A ponte verifica o lobby coordenador, a série, a tentativa e o PUID do outro participante. O retorno à chave passa pela saída normal da sala de combate.

O resultado de cada jogo usa a confirmação de fim de partida do GGPO, enviada à ponte pelo canal `tournament-fight`. Cada integrante publica sua versão no próprio atributo EOS. A chave avança quando os dois resultados concordam. O Ranked mantém seu próprio canal, política e ledger. O coordenador pode iniciar uma nova tentativa de uma série interrompida ou contestada. O jogador pode desistir, e o coordenador pode registrar a desistência de um jogador ausente. As vitórias já confirmadas permanecem ao repetir uma tentativa. Se um inscrito perder o lobby coordenador, o dono pode reconvidá-lo quando a série for interrompida. A validação do ingresso preserva a lista original de inscritos.

## Limites do piloto

- A Epic autentica e hospeda as salas. O jogo continua P2P entre os dois participantes. Os clientes e o coordenador operam por confiança. Resultados concordantes impedem que um único relatório avance a chave, mas o serviço não verifica a simulação e dois jogadores podem combinar um resultado. O dono pode fechar a sala.
- O piloto desabilita a migração do dono. Se o coordenador sair, a sala pode encerrar e o torneio deixa de avançar. O estado dura enquanto a sala existe. O retorno à competição depende do lobby coordenador; reiniciar o jogo pode exigir um novo convite.
- A primeira versão aceita 4 ou 8 inscritos e é somente por convite. Os identificadores EOS de produto da lista são compartilhados no lobby por convite. As séries privativas registram o vínculo ao torneio e à tentativa. Para 16 e 32 inscritos, o núcleo suporta chaves maiores, mas o contrato EOS deve dividir a lista em atributos menores antes de habilitar essas capacidades. Eliminação dupla, séries configuráveis e descoberta pública dependem de novas regras e uma versão de protocolo própria.
- Se a ponte não anunciar a capacidade, o cliente não oferece a criação de Tournament pelo painel. O jogo não exige um servidor adicional nem afeta o ELO.

## Validação automatizada no Windows

O alvo `ssf2t_tournament_tests` testa as chaves completas, confirmação bilateral, relatórios atrasados, empate, desistência e serialização de snapshots. O simulador `ssf2t_tournament_eos_sim` usa os cabeçalhos do SDK e substitui as operações de lobby por implementações em memória com callbacks enfileirados. Configure `SSF2T_TOURNAMENT_TEST_EOS_INCLUDE` no CMake apontando para `SDK/Include`. O simulador executa torneios de 4 e 8 jogadores sem login, aceita somente dois relatórios concordantes por jogo e cobre conflito, desconexão e retomada. A passagem da chave pelo menu foi verificada no TU023 Windows com uma ponte simulada. A seção seguinte registra o piloto com as duas contas disponíveis no EOS Dev.

## Piloto no EOS Dev em 07/12/2026

Windows e BC-250 Linux criaram lobbies coordenadores reais de quatro vagas com a configuração de produção. BTr RJ e BTr-Teste ocuparam duas vagas. O convite pelo Overlay oficial do Windows chegou ao Linux, e o convite pelo F6 do Linux foi aceito no Overlay do Windows. O convite de torneio recebeu identificação própria no aviso e permanece disponível na caixa do F6 se o jogador escolher abrir mais tarde.

O confronto FT2 foi disputado no EOS Dev com as mesmas duas contas e uma ponte diagnóstica que habilitou duas vagas. A produção continua exigindo quatro ou oito participantes. O placar avançou de 0–0 a 1–0 e 2–0 pelas confirmações dos dois clientes. Os dois voltaram à chave, que mostrou BTr RJ como campeão. O retorno usou a opção **Lobby** da tela de resultados. A sessão de dois jogadores não cobre a passagem a uma nova rodada com outros adversários.

| Jogo | Quadros do GGPO em cada cliente | Checksums trocados por cliente | Quadros comparados entre as duas capturas | Divergências |
| --- | ---: | ---: | ---: | ---: |
| 1 | 3.608 | 119 | 3.589 | 0 |
| 2 | 3.728 | 123 | 3.709 | 0 |

A rota automática selecionou P2P direto em ambos os PCs. O timeout EOS 27 não ocorreu nesta sessão. As consultas EOS antes e depois registraram os mesmos ELOs, vitórias e derrotas. BTr RJ permaneceu com 1054 e BTr-Teste com 946. O fechamento da chave no Linux apareceu sobre um aviso legado de rede do TU023, código 20. O mesmo código já constava nos logs de partidas casuais e Ranked anteriores. A chave e o resultado foram preservados.

Em uma tentativa inicial, o oponente recebeu o convite de confronto antes da publicação do atributo de QoS. O TU023 tentou abrir uma sessão com zero vagas e saiu depois de receber a lista de jogadores. A ponte passou a enviar o convite após publicar o QoS, e o reteste confirmou duas vagas no TU023 e concluiu o FT2. As capturas, consultas de ELO, snapshots de chave e logs estão em `out/tournament-live-20261207/`.

O aceite de um torneio completo no modo de quatro vagas segue pendente de quatro contas autorizadas. As chaves completas de quatro e oito continuam cobertas pelos testes simulados já aprovados.
