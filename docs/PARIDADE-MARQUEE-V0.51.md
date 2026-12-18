# Paridade Marquee — v0.51 em desenvolvimento

O levantamento cruza a interface, a persistência e o consumidor de cada opção. “Ligado” indica que o código encaminha a opção a um consumidor identificado. Os testes de comportamento são indicados separadamente.

| Opção | Windows e Linux | Android | Evidência e limite |
| --- | --- | --- | --- |
| Proporção, Letterbox e Stretch | Opções no Marquee, TOML `ssf2t_aspect_ratio` e `present_letterbox`. | Letterbox e Stretch ligados à Surface e ao cvar. O padrão continua 16:9. | Letterbox foi observado no jogo em 1280×720 com barras laterais no Moto. Stretch e as proporções adicionais seguem pendentes. |
| Área de luta Original e Fill 16:9 | Marquee persiste `ssf2t_fight_area`, aplicado antes do jogo. | Seletor no Marquee ligado ao mesmo cvar na v0.51. | `SSF2T_ANDROID_FIGHT_AREA` → `ApplyFightArea` → `fight_area_hook.cpp`. Falta validar o enquadramento em jogo. |
| Resolução interna | Seleção no desktop com resolução efetiva calculada do perfil. | Perfis e Custom passam `--ssf2t_internal_render_scale`. Balanced preserva o TOML. | `AndroidGameOptions.appendGraphicsArguments` e `internal_render_scale.h`. |
| Resolução de saída | `resolution_scale` independente do tamanho da janela. | Surface inicial fixa em 1280×720 no Java. | `MainActivity.createSDLSurface`. Seleção Android e custo de memória pendentes. |
| VSync e modos de apresentação | Marquee controla tearing no D3D12 e o modo imediato no Vulkan. | Os presets Android usam FIFO. Custom oferece Automatic e FIFO. | No Moto, MAILBOX apresentou quadros repetidos durante a navegação. FIFO acompanhou as mudanças de seleção no menu. A disponibilidade dos modos depende do driver. |
| AA, FXAA e FXAA Extreme | `swap_post_effect` no Marquee. | Custom escreve `swap_post_effect`. | O renderizador consome o ajuste. Compatibilidade de aparelhos de entrada pendente. |
| Multisampling | Opção de compatibilidade 2×/4×, aplicada por `ApplyMultisampling`. | Runtime preserva o padrão aprovado. | A escolha Android depende de sondagem de formatos e amostragem Vulkan. |
| Filtragem | `anisotropic_override`. | Custom envia o mesmo cvar. | As opções de maior custo ainda variam entre plataformas. |
| FPS e desempenho | Contador sobre o jogo, FPS e resolução no título da janela. | Contador sobre o jogo ligado ao runtime na v0.51. | `SSF2T_ANDROID_FRAME_COUNTER` → cvar → `frame_counter.cpp`. FPS no título de janela é específico do desktop. |
| Low, Performance, Balanced, Quality, Custom | Opções individuais de renderização. | Cinco perfis em `AndroidGameOptions`, Balanced padrão. | Equivalência de presets entre plataformas pendente. |
| Skip Intro | Marquee e TOML. | Opção Enhanced ligada na v0.51. | `SSF2T_ANDROID_SKIP_INTRO` → cvar → `skip_intro_hook.cpp`. |
| Akuma e correções | Dois ajustes independentes. | Dois ajustes na v0.51. | Cvars existentes. A correção não é aplicada em partidas online. A presença na UI foi verificada parcialmente na tela física, e o efeito em luta segue pendente. |
| Evil Ryu, Violent Ken e Ultra Fighters | Seletor Ultra e verificação de disponibilidade. | Seletor Ultra existente e consumido. | Permanece o agrupamento atual. Controles individuais de disponibilidade requerem validar pacotes e negociação. |
| Tempo infinito | Ativo apenas offline. | Preferência existente e consumida no runtime. | `ApplyInfiniteTime` preserva a regra online. |
| CPU Controlled | Comportamento no jogo. | Comportamento no jogo. | Não foi identificado seletor correspondente no Marquee. Revisão de acesso ao controle existente pendente. |
| Cores da CPU | HD Remix Default, Classic SFII Colors e Random Colors. | Mesmas três opções, ligadas na v0.51. | `SSF2T_ANDROID_CPU_PALETTE` → `ssf2t_cpu_palette`. Seletor visível no Moto. Comportamento em luta pendente. |
| Arcade virtual, tamanho, posição, opacidade e canhotos | Não aplicável ao launcher desktop. | `AndroidGameOptions.applyTouch` configura `TouchPad`. | Controles virtuais, fila de toque e ocultação por gamepad preservados. |
| Controles físicos e navegação | Navegação do Marquee, teclado configurável e controle. | Navegação por controle, SDL e detecção do dispositivo físico. | Remapeamento e teclado configurável no Marquee Android pendentes. |
| Conquistas | Marquee usa `LauncherAchievements` e o gerenciador do runtime. | Sistema no runtime, sem página equivalente no Marquee. | A paridade do launcher depende de consultar o mesmo save e metadados em modo somente leitura. |
| Idiomas | Seletor do launcher e seletor do jogo independentes. | Preferências separadas. | Inglês padrão. Os seis idiomas continuam disponíveis para o launcher. |
| EOS, GGPO, Ranked e Tournament | Funcionalidades da v0.50 preservadas no jogo. | Funcionalidades da v0.50 preservadas no jogo. | Protocolo 1 e perfis preservados. O smoke atual não inclui partida nem certificação do Overlay na nova entrada. |
| RecompLauncher | Manifesto do pacote, instalação guiada e atualização gerenciada. | APK usa o Marquee próprio. | Validação da instalação e atualização pelo catálogo e Big Picture pendentes. |

No Moto Edge 50 Pro, as três aberturas frias da candidata FIFO de teste levaram 244 ms, 356 ms e 354 ms até a atividade Marquee. A candidata assinada 51003 levou 324 ms e passou pela mesma verificação de navegação. Esses tempos medem a atividade Android e excluem o carregamento até o menu do jogo. A comparação equivalente com a v0.50 segue pendente.
