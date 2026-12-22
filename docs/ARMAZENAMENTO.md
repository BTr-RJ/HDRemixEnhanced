## Armazenamento obrigat?rio a partir da v0.63

Antes de excluir, inventariar aloca??o f?sica NTFS por volume e ID, sem seguir jun??es. Registrar os caminhos, hashes, estimativa e resultado. Simular antes de aplicar. N?o alterar outros projetos. Reservar 20 GB livres al?m da previs?o do trabalho. Verificar antes e durante cada build e suspender novas etapas abaixo da reserva.

* Manter um ambiente incremental principal por plataforma. Compartilhar SDKs, toolchains, depend?ncias, gerados e caches compat?veis. Documentar exce??es. Usar commits, invent?rios e bundles incrementais no lugar de backups integrais.
* Um acervo can?nico de pacotes oficiais assinados por vers?o para a matriz do atualizador. Extrair sob demanda. Depois de validar hashes, assinatura e conte?do, retirar automaticamente o est?gio da execu??o e as extra??es descart?veis. N?o acumular ZIP, pasta, download, instala??o e c?pias de teste equivalentes.
* Limites por rodada para material reproduz?vel. Logs at? 100 MB ou 30 dias, tempor?rios e downloads incompletos at? 2 GB ou 48 h, relat?rios repetidos at? 50 MB ou dois ?ltimos exemplares. Ao atingir o limite, encerrar a grava??o e revisar antes de prosseguir. Excluir apenas itens confirmados descart?veis, nunca evid?ncia ?nica. Compactar hist?ricos frios em fluxo com ?ndice e hash, sem duplicar arquivos compactados no SSD.
* Proteger fontes e WIP, Git e checkpoints, GGPO-Next e PR 67, EOS, chaves, certificados, acervo, matriz, PS4/PS5, receitas, registros ?nicos, XBLA, TU023, saves, prefer?ncias, controles, recursos, Vulkan e personaliza??es. Nunca limpar genericamente out, Temp ou AppData.
* Ler packs diretamente, com buffers limitados. Sem WAV intermedi?rio, ZIP retido pelo jogo, c?pias redundantes ou cache persistente de ?udio.
