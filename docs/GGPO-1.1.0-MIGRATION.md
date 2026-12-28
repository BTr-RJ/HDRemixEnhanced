# Migração GGPO-Next 1.1.0 — candidata v0.70

Integração em desenvolvimento. A v0.65.0 pública permanece como base estável.
Não há homologação integral nem autorização de publicação da v0.70.

Base anterior: `f060cb0ce4421efbd518530f86d656ec2795d7db` (1.0.0), com três
patches locais. Nova base: `f298c2222323cf93d5850c4fca07016642cfecb4` (1.1.0).
O checkpoint anterior registra também Android, site, PR #67 e os pacotes assinados.

O inventário do delta contém 299 arquivos: 26 da biblioteca, 8 de compilação,
20 do demonstrativo, 115 de testes/CI, 112 de documentação e 18 de infraestrutura.
As mudanças de biblioteca, API, sincronização e compilação foram examinadas;
o servidor demonstrativo, sua infraestrutura e matchmaking não entram no Enhanced.
O inventário por arquivo e as referências integrais ficam em `desenvolvimento/out-v070`.

| Mudança upstream | Impacto e tratamento no Enhanced |
| --- | --- |
| Validação de jogadores e inputs | P2P aceita 1–4 jogadores e 1–18 bytes por jogador; SyncTest e espectador nativo limitam o conjunto a 18 bytes. Enhanced usa dois jogadores, 2 bytes por jogador. |
| Frame delay | Limite padrão 30, máximo 60; somente handles locais. Cada luta fixa o teto ao delay escolhido, de 0 a 3. Nenhum delay dinâmico. |
| Buffers | Fila de envio cresce de 64 para 128; filas cheias e pacotes inválidos são tratados sem sobrescrever buffers. O callback do PR #67 foi ampliado para até 72 bytes compostos. |
| Rollback | A adaptação local conserva padrão 8, máximo 12 e 14 snapshots. Teste independente cobre atraso integral dos inputs, barreira e restauração do snapshot mais antigo. |
| Encerramento | `ggpo_close_session` envia despedida pelo formato Input existente. Desconexão sem primeiro input restaura o quadro zero; correções anteriores à desconexão são respeitadas, com evento único. O aplicativo distingue desconexão de divergência. |
| Espectador nativo | Timeout 5 s, aviso 750 ms, validação de tamanho e índices. O aumento interno de capacidade não altera o lobby Enhanced de seis participantes. |
| Diagnósticos | Callback global encaminha falhas aos logs existentes Off/Essential/Detailed, sem diálogos bloqueantes. Asserts continuam fatais. |
| SyncTest | Resultado oficial é consultado antes do fechamento e qualquer mismatch reprova o teste. Limite upstream de profundidade 1–9 permanece. Logs por quadro não são habilitados. |
| Rede | Validação prévia dos bits, divisão de conjuntos grandes em pacotes, recuperação de erros UDP, relógio com wrap e identificação de sessão independente do RNG do jogo. |
| API de mensagens | Não habilitada. Chat, sessão, transporte, matchmaking e overlay continuam na integração EOS existente. |
| Compilação | Biblioteca estática PIC, runtime MSVC configurável, sem `/GL` obrigatório e sem DllMain estático. Artefatos Linux oficiais upstream exigem glibc 2.35; serão compilados no ambiente existente glibc 2.31. |

Os quatro commits originais do PR #67 continuam na ancestralidade. A integração
local para o PR é `v070/pr67-110`; os patches específicos do Enhanced estão em
`v070/enhanced-110`. Não houve push nem criação de outro PR. Os patches de
distribuição são aplicados na ordem retry, callback e janela; sua reprodução
foi comparada byte a byte aos oito arquivos de biblioteca modificados.

Evidências atuais: biblioteca e runtime do jogo compilados em Windows x64 e
Android ARM64; seis contratos direcionados passaram no Windows após as adaptações.
Antes dessas adaptações locais, 13 contratos nativos passaram no Moto, incluindo
3.000 quadros, 375 passos de rollback e igualdade dos estados no teste do PR #67.
Isso não substitui crossplay, benchmark do jogo ou homologação final. Três contratos
CMake upstream falharam no ambiente Windows Ninja/Clang GNU: configuração padrão
Debug e colisão de nomes na compilação simultânea shared/static. O build utilizado
pelo Enhanced é explicitamente Release e estático.

Pendentes: Linux glibc 2.31, nova execução física Android após as adaptações locais,
comparação com v0.65, pares de crossplay, Relay, perdas de rede, revanche, espectadores,
compatibilidade mista e atualização assinada. Não anunciar compatibilidade por inferência.
