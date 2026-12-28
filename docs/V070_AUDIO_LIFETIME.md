# v0.70 — ciclo de vida dos callbacks de áudio

Status: candidata em homologação. Não é declaração de resolução da issue #6.

A saída de um diagnóstico Windows falhou em `AudioSystem::SubmitFrame`.
O worker copiava o callback e seu argumento sob a região crítica global,
soltava a trava e executava o guest. Nesse intervalo, `UnregisterClient`
podia destruir o driver e liberar o argumento. O callback ainda pendente
tentava então enviar o último quadro para um driver inexistente.

O patch `0062-audio-client-callback-lifetime.patch` reserva o cliente antes
de liberar a trava. A remoção impede novos callbacks e aguarda o callback
em andamento, liberando a região crítica durante a espera. Uma remoção
solicitada pelo próprio callback é concluída após seu retorno. Remoções
duplicadas aguardam o primeiro responsável, e o slot não é reutilizado
enquanto o backend e seu semáforo estão sendo desmontados. O encerramento
do backend ocorre fora da região crítica global. A finalização do callback
também acontece se o dispatcher propagar uma exceção.

Não há alteração do passo da simulação, das verificações de determinismo,
do GGPO, das filas de entrada ou das configurações de áudio. O objeto de
saída estéreo do Android publicado na v0.65 foi preservado na religação.
O patch não usa encerramento forçado como solução da corrida.

## Evidências e limites

- O teste controlado compila literalmente os métodos do SDK com substitutos
  de memória, driver e dispatcher. Uma barreira reproduziu a liberação
  prematura em 100/100 tentativas no Windows e no Linux Focal.
- Os métodos candidatos passaram em 406 verificações em cada um desses
  ambientes: remoção concorrente/duplicada, remoção pelo próprio callback,
  exceção do guest e backend que precisa de outra thread durante a saída.
- As bibliotecas Windows x64, Linux x64 e Android ARM64 foram religadas
  incrementalmente. Cinco consumidores do header foram recompilados.
- A religação Linux sem alterações reproduziu byte a byte o runtime da
  v0.65 antes da integração. A candidata exige no máximo GLIBC_2.30.
- O jogo iniciou e encerrou pelo menu nativo no Windows e no BC-250, com
  código de saída zero. Isso é uma verificação inicial; não cobre todas
  as modalidades, condições de rede nem reinicializações Android.

Os scripts e registros desta rodada estão em `desenvolvimento/out-v070/`
na raiz de desenvolvimento, sob `audio-lifetime/`. O APK candidato mantém
o certificado existente; sua execução no Moto ainda está pendente. O
travamento específico do POCO F6 não foi reproduzido. Vulkan, cache de
pipelines, EOS, GGPO, JNI, Custom Soundtrack, callbacks e demais threads
continuam sujeitos à homologação de encerramento. Os caminhos anteriores
de saída forçada não constituem evidência de desmontagem correta.
