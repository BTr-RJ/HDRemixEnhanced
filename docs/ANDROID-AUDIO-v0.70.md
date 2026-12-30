# Musica original no Android: fila de reproducao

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
