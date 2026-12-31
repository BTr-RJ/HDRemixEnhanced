# Áudio original no Android — revisão de 31/12

A barreira dos workers XACT TU023 (`839CBC70`) continha uma espera ativa cuja
instrução `db16cyc` foi traduzida como uma operação vazia. As pilhas preservadas
mostram os dois renderers nessa barreira; a captura do escalonador registra
alternância de cerca de 16 ms na mesma CPU durante um corte.

O hook Android conserva os acessos voláteis, sinais, condições de liberação e
efeitos nos registros da tradução. Apenas a cada 64 consultas sem progresso
cede a CPU por uma espera de 1 µs. Não altera relógio guest, simulação, inputs
ou GGPO. O contrato com PPCContext e hook reais passou 1.026 verificações,
incluindo as 63 máscaras válidas e 64 encontros atrasados.

O primeiro ensaio físico manteve fila28/SDL256 do controle: cinco minutos sem
silêncio; execução completa de452s também sem silêncio e saída pelo menu sem
threads guest/SDL/GPU. Fila8/SDL960 ainda teve um bloco silencioso em cinco
minutos e intervalo máximo de50,8ms. A configuração atual usa fila12 (64ms)
e pedidoSDL256, preservando overrides. O Moto aceitou buffer512 e reportou29ms;
isso não é medição de latência acústica total.

A janela de303,402s incluiu menu, luta com comandos e transições:56886blocos,
zero silêncio e intervalo máximo de36,1ms. O CSV completo foi recuperado após
desconexãoADB:301amostras, mesmoPID, nenhuma janela sem progresso. Não foi
necessário repetir essa medição. O agregado prolongado inclui longa suspensão
em segundo plano e135blocos silenciosos fora da janela; não é aceito como
desempenho em primeiro plano. O seguimento direcionado passou: 91,022 s,
13.986 blocos e zero silêncio, incluindo Home e retorno pelo launcher no mesmo
PID 28758. Os contadores continuaram crescentes, sem reiniciar a luta. O intervalo
máximo de 16,38 s inclui a pausa intencional, não é latência em primeiro plano.

Esse teste revelou um caminho separado: Play criava outra Activity SDL quando
o jogo permanecia aberto atrás do Marquee. A proteção preexistente do SDL então
encerrava o processo. Play agora traz a instância existente à frente. Após a
retomada corrigida, a saída pelo menu finalizou normalmente no mesmo PID, sem
threads guest/SDL/GPU/áudio remanescentes; 38.358 blocos, zero silêncio no total.
O usuário também confirmou música original sem cortes e efeitos sincronizados
nos menus e em uma luta com o APK limpo anterior à alteração do launcher.

O APK limpo não contém API/contadores privados de áudio. Sua instalação
preservou os57arquivos de perfil porSHA256 e o certificado original. Os patches
0030/0031 foram aplicados a fontes canônicos; somente AudioSystem eSDL foram
religados sobre os demais objetos preservados. Não há captura de música.

Evidência: [validação atual](validation/v070-android-audio-barrier.json).
Não é homologação doPOCOF6 nem aprovação geral de publicação da v0.70.

## Histórico supersedido — fila20, 30/12

A seção abaixo registra a mitigação anterior. A fila20 isolada não eliminou
os cortes relatados pelo usuário e foi substituída pela revisão acima.

Candidata privada em validacao. Nao e homologacao geral da v0.70.

O Moto Edge 50 Pro apresentou cortes mesmo no menu, sem carregar Save State.
O runtime inseria blocos de silencio ao esvaziar a fila. O AudioFlinger recebia
esses blocos normalmente e, portanto, seus zero underruns nao demonstravam
reproducao integra. Nenhum conteudo musical foi gravado ou incorporado.

A fila anterior tinha oito blocos de 256 amostras por canal a 48 kHz: 42,7 ms.
Foram observados intervalos de cerca de 95 a 109 ms entre entregas do produtor.
Reduzir o bloco de saida SDL de 960 para 256 amostras nao resolveu. Aumentar
apenas a prioridade do worker tambem nao resolveu; ambas as experiencias foram
descartadas. A fila de 16 blocos ainda inseriu nove blocos de silencio numa
medicao estavel de 30 segundos.

O patch Android 0030 altera somente o padrao de audio_maxqframes para 20,
com reserva de 106,7 ms. O override explicito e os limites existentes de 4 a 64
permanecem. O objeto SDL estereo original e os demais objetos atuais do runtime
sao preservados. Nao ha mudanca de amostras, pitch, frequencia, relogio guest,
timings TU023, entrada dos controles ou GGPO. Windows e Linux mantem seu padrao.

Essa reserva aumenta o orcamento maximo da fila de audio em 64 ms. Nao significa
uma medicao da latencia acustica total. O sincronismo percebido entre golpes e
efeitos ainda deve ser avaliado; nao anunciar equivalencia de latencia sonora.

Uma medicao estavel de 30 segundos no menu com fila 20 entregou 5.675 blocos sem
inserir silencio. Training Ryu x Chun-Li, com movimentos e ataques de toque,
entregou mais 5.680 blocos em 30 segundos sem silencio. A execucao completa de
374 segundos registrou dois blocos fora dessas janelas; sua localizacao exata
na inicializacao, nas transicoes ou no encerramento nao foi determinada.
O processo saiu pelo menu sem threads guest, SDL ou GPU remanescentes.

O APK sem contadores foi instalado com o certificado original e iniciou no
Moto. Seus 57 arquivos de perfil permaneceram identicos por SHA-256 no update.
Somente a unidade AudioSystem foi religada; o objeto SDL estereo foi mantido
exatamente. O recibo esta em validation/v070-android-audio-buffer.json.
O aceite perceptivo e a latencia acustica continuam pendentes.
Nao extrapolar esse ensaio curto para todas as cenas, rotas de som ou aparelhos.

Receitas e dados: desenvolvimento/out-v070/moto-audio-*, na raiz do projeto.
O helper AudioEvidenceInstrumentation so consulta atomicos de um runtime
diagnostico explicitamente identificado por SHA-256, PID e RVA exportado.
Ele nao captura audio nem altera a simulacao. Sua funcao exportada e seus
contadores nao fazem parte do runtime candidato para distribuicao.
