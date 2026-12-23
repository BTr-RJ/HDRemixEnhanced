# Custom Soundtrack v0.63 · 73 IDs

[English tutorial](SOUNDTRACK.md) · [Tutorial em português brasileiro](SOUNDTRACK.pt-BR.md) · [soundtrack.toml × 73](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/soundtrack-examples/complete/soundtrack.toml)

Use the ID exactly as written, including the zero in `[tracks.bgm_03]`. Each row is a music slot the game accepts. A dash means the use is unconfirmed. Matchups are examples from TU023 sessions. A slot can play in several places, and some slots may go unused. For the bathhouse fight, try changing both `bgm_03` and `bgm_19` to cover the change at low health.

Use o ID como aparece na tabela, inclusive o zero em `[tracks.bgm_03]`. Cada linha é uma posição musical aceita pelo jogo. O traço indica uso ainda não confirmado. As lutas são exemplos observados em sessões com TU023. Um ID pode tocar em várias situações e alguns podem ficar sem uso. Para mudar também a música quando a energia cai na casa de banhos, troque `bgm_03` e `bgm_19`.

| ID | Observed use | Uso observado |
|---|---|---|
| `bgm_00` | — | — |
| `bgm_01` | Fight in Casual, stage unverified | Luta casual, cenário não identificado |
| `bgm_02` | Training in Japan, Ryu vs. Ken | Treino no Japão, Ryu contra Ken |
| `bgm_03` | E. Honda vs. Ken, bathhouse | E. Honda contra Ken, casa de banhos |
| `bgm_04` | — | — |
| `bgm_05` | Chun-Li vs. Ken, street market | Chun-Li contra Ken, feira de rua |
| `bgm_06` | — | — |
| `bgm_07` | Zangief vs. Chun-Li, airfield | Zangief contra Chun-Li, pista de pouso |
| `bgm_08` | — | — |
| `bgm_09` | — | — |
| `bgm_10` | — | — |
| `bgm_11` | — | — |
| `bgm_12` | — | — |
| `bgm_13` | Ryu vs. Fei Long in Arcade | Ryu contra Fei Long no Arcade |
| `bgm_14` | — | — |
| `bgm_15` | — | — |
| `bgm_16` | — | — |
| `bgm_17` | — | — |
| `bgm_18` | — | — |
| `bgm_19` | Low health in the fight with bgm_03 | Pouca energia na luta com bgm_03 |
| `bgm_20` | — | — |
| `bgm_21` | Low health in the fight with bgm_05 | Pouca energia na luta com bgm_05 |
| `bgm_22` | — | — |
| `bgm_23` | Low health in the fight with bgm_07 | Pouca energia na luta com bgm_07 |
| `bgm_24` | — | — |
| `bgm_25` | — | — |
| `bgm_26` | — | — |
| `bgm_27` | — | — |
| `bgm_28` | — | — |
| `bgm_29` | Low health in the fight with bgm_13 | Pouca energia na luta com bgm_13 |
| `bgm_30` | — | — |
| `bgm_31` | — | — |
| `bgm_32` | — | — |
| `bgm_33` | Ken ending, also used by Violent Ken¹ | Final de Ken, também usado por Violent Ken¹ |
| `bgm_34` | — | — |
| `bgm_35` | Ryu ending, also used by Evil Ryu¹ | Final de Ryu, também usado por Evil Ryu¹ |
| `bgm_36` | — | — |
| `bgm_37` | — | — |
| `bgm_38` | — | — |
| `bgm_39` | — | — |
| `bgm_40` | — | — |
| `bgm_41` | — | — |
| `bgm_42` | — | — |
| `bgm_43` | — | — |
| `bgm_44` | — | — |
| `bgm_45` | — | — |
| `bgm_46` | — | — |
| `bgm_47` | — | — |
| `bgm_48` | — | — |
| `bgm_49` | — | — |
| `bgm_50` | — | — |
| `bgm_51` | — | — |
| `bgm_52` | Character selection, also heard before bgm_67 | Seleção de personagens, também ouvida antes de bgm_67 |
| `bgm_53` | Transition into a fight or training | Transição para a luta ou o treino |
| `bgm_54` | Post-fight sequence, on the way to Results | Fim da luta, na passagem para os resultados |
| `bgm_55` | After bgm_54 in Arcade, exact screen unverified | Após bgm_54 no Arcade, tela exata não confirmada |
| `bgm_56` | — | — |
| `bgm_57` | After bgm_55 in Arcade, before returning to the menu | Após bgm_55 no Arcade, antes de voltar ao menu |
| `bgm_58` | — | — |
| `bgm_59` | — | — |
| `bgm_60` | — | — |
| `bgm_61` | — | — |
| `bgm_62` | — | — |
| `bgm_63` | — | — |
| `bgm_64` | — | — |
| `bgm_65` | — | — |
| `bgm_66` | — | — |
| `bgm_67` | Character selection in Arcade and Casual | Seleção de personagens no Arcade e no Casual |
| `bgm_68` | — | — |
| `bgm_69` | — | — |
| `bgm_70` | — | — |
| `bgm_71` | — | — |
| `bgm_72` | Title, menus and return to the lobby | Título, menus e volta à sala |

¹ The [ending definitions](../src/character/ultra_ending.h) identify these two entries. The other descriptions come from gameplay logs and screens.

¹ As [definições dos finais](../src/character/ultra_ending.h) identificam essas duas entradas. As demais descrições vêm dos registros e das telas das partidas.

**Tip** · The game log may print `bgm_3`. In the file, always use two digits, as in `bgm_03`.

**Dica** · O registro do jogo pode mostrar `bgm_3`. No arquivo, sempre use dois dígitos, como em `bgm_03`.
