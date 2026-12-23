# Trilha sonora personalizada · HD Remix Enhanced v0.63

[English](SOUNDTRACK.md) · **Português brasileiro** · [Os 73 IDs musicais](SOUNDTRACK-IDS.md) · [Pastas dos packs](#pastas-dos-packs)

**Já tem um pack em ZIP?** [Pule para a importação](#importar-e-jogar). Se quer trocar só a música da tela de título, siga o primeiro exemplo.

Um pack é uma pasta com suas músicas e um arquivo de texto chamado `soundtrack.toml`. Esse arquivo, também chamado de manifesto, diz ao jogo quando tocar cada música. Só um pack fica ativo por vez. Tudo o que você deixar de fora continua com a música original. Suas escolhas ficam no seu aparelho, inclusive nas partidas online.

## Trocar uma música sem editar o arquivo

1. Crie uma pasta chamada `my_title`. Coloque nela um MP3 seu com o nome `title.mp3`. Mantenha o formato verdadeiro do arquivo. Mudar a extensão de WAV para MP3 não converte a música.
2. Abra o [modelo de uma música](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/soundtrack-examples/one/soundtrack.toml). Na barra do arquivo no GitHub, clique em **Download raw file**. Salve-o na mesma pasta com o nome `soundtrack.toml`. Se preferir, copie o texto abaixo para o Bloco de Notas.
3. Abra `my_title`, selecione **os dois arquivos dentro dela** e compacte-os em `my_title.zip`. Ao abrir o ZIP, você deve ver de imediato `soundtrack.toml` e `title.mp3`. Uma pasta extra dentro do ZIP impede a importação.
4. [Importe o ZIP e inicie o jogo](#importar-e-jogar). Selecione **Title only** e ouça a tela de título. Esse ID também toca em alguns menus.

```toml
schema_version = 1
id = "example_one"
name = "Title only"

[tracks.bgm_72]
file = "title.mp3"
```

**Quer trocar o MP3 depois?** Na pasta em que preparou o pack, substitua `title.mp3` por outro MP3 com o mesmo nome. Faça o ZIP de novo, importe e confirme a substituição. O Marquee da v0.63 gerencia packs inteiros. Ele ainda não permite escolher ou ouvir uma faixa avulsa.

## Importar e jogar

1. No Marquee, abra **Áudio e voz → Trilha sonora personalizada**. O recurso vem desligado. As capturas mostram a interface em inglês.
2. Clique ou toque em **Importar pacote de músicas** e selecione o ZIP. No Android, use o seletor do sistema e autorize a leitura se o aparelho pedir. O jogo importa o conteúdo para a área privada do aplicativo. Editar o ZIP de origem depois não altera o pack instalado.
3. Em **Pacote de músicas**, escolha o nome do pack. Confira se **Música personalizada** está ligada e ajuste **Volume da música**. No computador, **Salvar** guarda a escolha para jogar depois.
4. Selecione **Jogar**. Se o jogo já estava aberto, feche-o por completo e inicie-o novamente. **Atualizar lista de pacotes** atualiza a lista do Marquee. A troca entra em vigor na próxima abertura do jogo. Não é preciso reiniciar o aparelho nem recompilar o jogo.

![Marquee v0.63 no Linux com os botões para importar, abrir a pasta e atualizar a lista](https://raw.githubusercontent.com/BTr-RJ/HDRemixEnhanced/main/docs/images/soundtrack-063/linux.png)

*Linux · O pack de teste Trial cobre os 73 IDs. O contador mostra quantos IDs foram preenchidos. Vários podem usar o mesmo arquivo.*

### Alternar packs ou voltar à trilha original

* **Trocar de pack.** Em **Pacote de músicas**, escolha outro nome e inicie o jogo. Você pode deixar vários packs instalados. O jogo guarda a seleção.
* **Restaurar tudo.** Escolha **Trilha sonora original** ou desligue **Música personalizada**. Os packs continuam instalados.
* **Restaurar só uma música.** Na sua cópia de trabalho, apague a seção inteira dessa faixa, incluindo a linha `[tracks.bgm_XX]`, o nome do arquivo e as opções de volume e repetição. Mantenha as demais seções. Retire o áudio do novo ZIP se nenhuma outra seção o usar. Importe o ZIP atualizado com o mesmo ID. Se essa era a única música, basta escolher **Trilha sonora original**.

![Marquee v0.63 no Windows com as opções Original Soundtrack, Tone 440 e Tone 880](https://raw.githubusercontent.com/BTr-RJ/HDRemixEnhanced/main/docs/images/soundtrack-063/windows.png)

*Windows · Tone 440 e Tone 880 são nomes dos packs usados no teste. Na sua tela aparecerão os que você instalar.*

![Marquee v0.63 no Moto com o seletor de packs aberto no Android](https://raw.githubusercontent.com/BTr-RJ/HDRemixEnhanced/main/docs/images/soundtrack-063/android.png)

*Android · Toque no nome do pack e escolha uma opção. Você pode montar o ZIP no computador e transferi-lo para o celular.*

## Trocar duas músicas, várias ou todas

Cada exemplo tem seu próprio `soundtrack.toml` pronto para usar com suas gravações. Guarde cada pack em uma pasta separada. Para fazer duas trocas ao mesmo tempo, coloque as duas no **mesmo** manifesto.

### Duas músicas

O [modelo de duas músicas](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/soundtrack-examples/two/soundtrack.toml) troca o tema do título e a música ouvida no treino no Japão. Coloque `title.mp3` e `training.ogg` ao lado do manifesto.

```toml
schema_version = 1
id = "example_two"
name = "Title and training"

[tracks.bgm_72]
file = "title.mp3"

[tracks.bgm_02]
file = "training.ogg"
```

### Várias músicas

O [modelo de seis músicas](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/soundtrack-examples/several/soundtrack.toml) cobre sete IDs. Os dois da seleção de personagens usam `select.ogg`. Inclua o arquivo só uma vez. Na luta na casa de banhos, o jogo tocou `bgm_03` e mudou para `bgm_19` quando a energia caiu. Outros cenários podem usar músicas diferentes.

```toml
schema_version = 1
id = "example_several"
name = "From title to results"

[tracks.bgm_72]
file = "title.mp3"

[tracks.bgm_52]
file = "select.ogg"

[tracks.bgm_67]
file = "select.ogg"

[tracks.bgm_53]
file = "versus.wav"

[tracks.bgm_03]
file = "fight.ogg"

[tracks.bgm_19]
file = "danger.ogg"

[tracks.bgm_54]
file = "results.mp3"
```

### Pack completo

1. Baixe o [manifesto completo com as 73 seções](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/soundtrack-examples/complete/soundtrack.toml). Os nomes vão de `track_00.ogg` até `track_72.ogg`.
2. Adicione os arquivos com esses nomes ou ajuste cada linha `file` para o nome do áudio que você tem. Para repetir uma música na seleção de personagens, por exemplo, use `file = "select.ogg"` nas duas seções correspondentes.
3. Consulte a [tabela completa dos IDs](SOUNDTRACK-IDS.md). Um pack completo cobre todos os IDs aceitos. Alguns podem não tocar ou aparecer em mais de uma situação.
4. Compacte o manifesto e apenas os arquivos que ele usa. Importe e confira se o Marquee mostra **73 faixas**. Para um pack menor, apague as seções que não quiser substituir.

## Criar e editar o soundtrack.toml

Use o Bloco de Notas ou outro editor de texto simples. Salve em **UTF-8**. No Windows, em **Salvar como**, escolha **Todos os arquivos** para evitar o nome `soundtrack.toml.txt`. No celular, use um editor de texto simples ou prepare a pasta no computador.

| Campo | Como preencher |
|---|---|
| `schema_version = 1` | Mantenha esta primeira linha. |
| `id = "meu_mix"` | Identifica o pack. Mantenha o ID para atualizar um pack importado. Para guardar duas versões, use outro ID e outro nome. |
| `name = "Meu Mix"` | Nome que aparece no Marquee. Antes da primeira faixa você pode incluir `author`, `version`, `description` e `license`. Use aspas também na versão, como em `version = "1.0"`. |
| `[tracks.bgm_02]` | Crie uma seção por ID. Use sempre **dois dígitos**. Mantenha pelo menos uma seção. |
| `file = "training.ogg"` | Copie o nome exato do arquivo com a extensão. Deixe o áudio junto ao manifesto. |
| `volume = 0.85` | Opcional. Ajusta apenas essa faixa. Use de `0.0` a `1.0`, com ponto decimal. |

Por padrão, a música inteira se repete. Para tocar uma introdução de 1,2 segundo uma vez e repetir o trecho até os 30 segundos, acrescente as duas linhas abaixo de `file` na seção dessa faixa. Use uma gravação de pelo menos 30 segundos.

```toml
loop_start_ms = 1200
loop_end_ms = 30000
```

Informe os dois valores em milissegundos inteiros. O início deve ser zero ou maior. O fim precisa vir depois do início e caber na gravação, até 3.600.000 ms. Se faltar uma faixa ou houver falha de reprodução, o jogo volta à música original. Um ZIP inválido pode ser recusado por inteiro.

## Pastas dos packs

No computador, clique em **Abrir pasta de pacotes**. Você pode copiar a pasta `my_title` diretamente para lá e clicar em **Atualizar lista de pacotes**. Para cada pack, escolha entre copiar a pasta e importar o ZIP. Dois packs com o mesmo ID podem sumir da lista.

| Instalação | Onde ficam os packs |
|---|---|
| Windows Portable | `Data\user\custom_music\packs` dentro da pasta de instalação |
| Windows Standard | `%LOCALAPPDATA%\BTr-RJ\HDRemixEnhanced\user\custom_music\packs` |
| Linux Portable | `HDRemixEnhanced.Data/user/custom_music/packs/` ao lado do AppImage ou do AppRun extraído |
| Linux Standard | `~/.local/share/btr-rj/hdremixenhanced/user/custom_music/packs/`. Se configurado, `$XDG_DATA_HOME` substitui `~/.local/share`. |
| RecompLauncher | `user/custom_music/packs/` dentro da pasta gerenciada do jogo, geralmente `recompdata`. Use o botão para abrir a pasta. |
| Android | `files/custom_music/packs/` na área privada do aplicativo. Um caminho típico é `/data/user/0/org.ssf2t.hdremix.dev/files/custom_music/packs/`. Use **Importar pacote de músicas**. Não é preciso root. |

Se você instalou uma pasta manualmente no computador, feche o jogo, edite os arquivos nessa pasta e atualize a lista. Ao importar um ZIP, confirmar **Substituir pacote de músicas?** troca o pack inteiro. Guarde seus arquivos de trabalho até conferir a atualização.

## Se o pack não aparecer ou for recusado

* Confirme que o ZIP abre direto no manifesto e nas músicas. Deixe de fora pastas, arquivos ocultos, imagens e músicas sem uso. Use ZIP comum sem senha.
* Use de 1 a 64 letras minúsculas de `a` a `z`, números, hífen ou sublinhado no ID e no nome do áudio antes da extensão. Evite o ID `-` e nomes reservados como `con`, `nul`, `aux`, `prn`, `com1` e `lpt1`. Cada campo de texto deve ocupar uma linha e ter até 256 bytes em UTF-8.
* Use OGG Vorbis, MP3 ou WAV, mono ou estéreo, de 8 a 96 kHz. O manifesto aceita até 64 KiB e cada áudio até 128 MiB. O ZIP e o conteúdo descompactado, incluindo o manifesto, devem respeitar o limite de 512 MiB cada. Arquivos com taxa de expansão acima de 200 para 1 são recusados.
* Se continuar ouvindo a original, confira o pack, a opção de música personalizada, o volume e o ID. Feche e abra o jogo novamente. O jogo não busca faixas ausentes em outro pack.

Compartilhe apenas gravações próprias ou autorizadas. Os exemplos não incluem músicas. Agradecemos a [flefevre59200-cloud pela sugestão na issue #27](https://github.com/saulob/ssf2t-hd-remix-recompiled/issues/27).
