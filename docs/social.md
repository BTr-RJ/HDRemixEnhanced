# Epic social layer

Status: implemented on Windows and Linux (one bridge file for both), validated on two PCs with two Epic accounts.

The social features use only the official Epic Online Services interfaces, from the same bridge that already does the
lobbies and the ranking ([online.md](online.md)): **Friends, Presence, UserInfo, Connect and Lobby**. No server of ours,
no other service.

## What the player gets

- **Real names.** The Epic display name is the player's gamertag in the game, the name on a room in the list, the opponent's
  name in the lobby and in the match (instead of `Opponent` or an `EOS-` account code), and the name in the Ranked
  leaderboard. The game's name buffer is 15 printable ASCII characters, so a longer or non-ASCII name is cut and its other
  characters shown as `?` (`GameName`, `online/social.h`).
- **Friends list** (F6 in the game): the Epic friends with their activity (`Online`, `In menus`, `In a lobby`,
  `In a match`, `In a Ranked lobby`, `In a Ranked match`), pending requests to accept or decline, and a field to add a friend
  by Epic display name.
- **Invitations.** In an Online Match room the game's own *Invite Player* opens the friends list and sends a lobby
  invitation to the chosen friend (or **Invite** in the F6 list). The friend gets a prompt in whatever screen they are on:
  **Accept** hands the room to the game as an accepted invitation (the game's own accepted-invite path joins it),
  **Decline** refuses it on Epic.
- **Join a friend.** A friend who is in an open Online Match room shows **Join** in the list.
- **Presence.** The bridge publishes the activity itself, from its own state (menu, lobby, match, Ranked or not). The game
  cannot make it say anything else.

## Privacy

- A closed list of texts is the only presence: `Online`, `In menus`, `In a lobby`, `In a match` and the Ranked variants. A
  friend's presence in another product, or any text outside this list, shows as plain `Online`; free text from another
  player is never shown.
- Only a friend's display name, activity and whether a room can be joined reach the game. No addresses, no account ids
  other than Epic's own opaque ids (used to address a friend), no email, no country.
- A lobby invitation from someone who is not an Epic friend is refused without a prompt.
- A Ranked room never publishes join information: a Ranked opponent comes only from the Ranked search.
- `SSF2T_SOCIAL_PRIVACY` (environment of the bridge): `full` (default), `limited` (presence is only `Online`, no join
  information) or `off` (no presence, no display name published on rooms; the account code is used instead).
- Sign-in requests Basic Profile, Friends, Online Presence and Country by default. The launcher drops `manage` from
  the sign-in configuration because the SDK reserves `friends_management` for Epic first-party products.
  The game displays Epic friends and sends match invitations with the standard permissions. Send or answer a
  **friend request** in the Epic Games launcher. In-game friend request buttons show where to manage friendships
  when that capability is unavailable.

## Architecture

```
game  ── src/social_ui.cpp (F6 list, invite picker, invite prompt)
          └─ src/online/social_client.h     polls <control>/social/event-N, writes request-N
bridge ── tools/eos_social.h                Epic: friends, presence, user info, invitations
          └─ tools/eos-p2p-bridge.cpp       the display name on rooms and in match.created/match.peer
shared ── src/online/social.h               the model and the JSON wire (no EOS, no game types)
```

- One mailbox, the same kind the menus use (`online/eos_menu_link.h`), in `<SSF2T_EOS_MENU_CONTROL>/social`: requests
  `refresh`, `friend.request`, `friend.accept`, `friend.decline`, `invite.send`, `invite.accept`, `invite.decline`,
  `join.friend`; events: a full snapshot (`{"ev":"social","friends":[...],"incoming":[...],"outgoing":[...],"invites":[...]}`)
  whenever something changed, and one answer per request (`{"re":N,"code":"ok"|"not_found"|"no_lobby"|"expired"|...}`, with
  `"ad"` when the answer is a room).
- The model and the wire have no dependency on the game or on EOS, so the standalone launcher and any other front end can
  use them as they are: a client needs only the control folder. `tools/ping-test/social-check.py` is such a client.
- A room reached through an invitation or a friend is described like a search result (`PlayerMatchAd`);
  `OnlineService::AddKnownRoom` makes it the only known room and `DeliverAcceptedInvite` hands it to the game, which joins
  it as it joins any accepted invitation. Nothing else changes in the join path.
- The display name travels as the `name` of the hello answer, as the `name` attribute of the lobby and of each member, and
  as `peer.name` in `match.created` and `match.peer`.
- Not touched: GGPO-Next, rollback, connection profiles, gameplay, Ranked rules and timing.

## Epic overlay

Evaluated and **not integrated**. The overlay needs the process that renders the game window to initialise EOS and call
`EOS_Platform_Tick`; here EOS lives in the separate bridge process, which has no window, so its overlay has nothing to draw
on, and on Linux there is no Epic overlay at all. The in-game friends list and the invitation prompt above cover the same
needs on both platforms. Revisit it only if EOS moves into the game process.

## Lobby chat

Press **F7** in an EOS lobby to open the chat before or after a fight. An unread message appears as a lobby notice while
the panel is closed. **Mute opponent** turns off incoming messages and their notice for the current lobby.

The bridge uses reliable ordered EOS P2P packets on its own channel. Messages go to the current lobby opponent and are
limited to one 240-byte line per second in each direction. The game keeps the latest 32 lines in memory until the lobby
changes. Fight input and the F6 friends panel use their existing paths.

## Testing

- `tests/social_tests.cpp` (`ssf2t_social_tests`): presence texts, name rules, friend rows and invite order, the wire
  both ways, what must not cross it, and the mailbox client. `tests/online_service_tests.cpp`: display name as gamertag, the
  opponent's name, and a room added by the social layer.
- `tools/ping-test/social-check.py --role host|guest --friend NAME` on two PCs with two Epic accounts that are friends.

## Componentes das telas online do TU023

A entrada **Multiplayer > Tournament Match**, os menus de criação, a sala de combate e as telas de resultados continuam no fluxo do TU023. O arquivo `flog_x360.fpg` contém a fonte rasterizada `fonts/Helvetica55RomanXbox38.rf`, as texturas da interface e o `tournament_match_fsm`. A chave original chama funções do modo antigo, como `UpdateTournamentLadderScreen`, `HasAcceptedTournamentInvitationToGame` e `EndTournament`. Conectar a chave original ao coordenador EOS exigiria substituir os dados e as transições desse fluxo. Os painéis atuais usam a identidade aprovada sobre o fluxo existente, com o atlas de fontes já carregado, os componentes de entrada do ImGui e uma chave ligada por rodada. As notificações usam o mesmo estilo. Durante a luta, apenas os indicadores de voz ficam visíveis, na faixa inferior central. As capturas da proposta e da implementação estão em `out/online-polish-20261207/`.

## Ciclo dos convites e aviso de rede 20

O cliente confere a validade do convite antes de abrir o aviso e enquanto o desenha. O aviso fecha ao iniciar a luta e convites válidos recebidos nesse intervalo podem aparecer depois. O F6 continua oferecendo convites válidos adiados. A ponte elimina duplicatas por ID e remove os convites da sala em que o jogador entrou. O EOS pode manter um convite no cache mesmo após a destruição da sala. O dono publica o token da sala encerrada nos dados de presença. O receptor só usa esse token para descartar os convites daquela sala enviados pelo próprio dono. O refresh do cache da Epic e a expiração local continuam cobrindo os demais casos.

O aviso 20 aparecia no fim de toda partida online normal, casual, Ranked ou Tournament, nos dois PCs. Na vitória, o TU023 grava o modo de jogo 14 quando o tipo online vale 3. Esse modo chama `821AD018`, cujo último passo, em `821AD114`, executa o fechamento da luta online `823EC0A0`. O fechamento desmonta a luta e volta à sala, mas trata `kStateFunction` ainda preenchido como conexão perdida e gera o código 20, nível 75. Sob rollback, o NetSync do jogo não roda, então o estado da luta continua preenchido até esse passo. O hook do fechamento, nas duas builds (`823EC0A0` no TU023 e `823EB9B0` na base), reconhece a chamada do fim de partida pelo retorno `821AD37C` (base `821AD524`). Quando a sessão de rollback terminou a luta normalmente, com o par conectado e os checksums concordantes, a mesma desmontagem roda como encerramento, sem o aviso de conexão perdida. Qualquer outro fechamento segue o original, assim como uma queda real. Em 07/12, com o jogo Linux encerrado no meio da luta, o Windows mostrou o aviso de jogador que saiu (código 2) e fez a limpeza por timeout. A validação direcionada Windows/Linux, com uma partida casual e uma Ranked, terminou sem o código 20, com 63 e 153 checksums concordantes e P2P direto.


A sessão no EOS Dev confirmou um novo convite depois do cancelamento e o aceite por teclado no BC-250. O convidado entrou no lobby de quatro vagas e o aviso foi removido. A chave de quatro e oito jogadores foi inspecionada no cliente com dados de teste em janelas 16:9 e 4:3. A rodada social automatizada passou 64 verificações. Em 07/12, o `social-check.py` passou a conferir o convite aceito, que sai da lista ao entrar na sala e não volta enquanto o jogador está nela. Nessa rodada, o Linux passou 18 verificações e o Windows 12. O aviso de convite não é desenhado durante a luta. A validação do Tournament com quatro contas reais segue como pendência da beta externa e não bloqueia as próximas etapas.
