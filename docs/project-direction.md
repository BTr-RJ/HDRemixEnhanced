# HD Remix Enhanced: project direction

**Decision (2026-12-06).** HD Remix Enhanced is a standalone, independent version of the recompilation it started from.
It will not send pull requests upstream and will not keep compatibility with the original project's online
infrastructure. It will have its own repository, visual identity, roadmap, versioning, releases and, later, its own
launcher.

What this means for the code:

- Architecture decisions consider only what HD Remix Enhanced needs. A legacy dependency is not kept just because the
  original project had it.
- There is one official online stack: **GGPO-Next for the fight and Epic Online Services (EOS) for identity, lobbies,
  matchmaking, ping and, later, Ranked**. No second online system and no silent fallback to the old one.
- Ranked is stored in Epic's services, with no server of our own. Its limits are written down in [ranked.md](ranked.md).
- The original online system is removed in small steps, each in its own commit, after checking what still depends on it
  ([legacy-online-removal.md](legacy-online-removal.md)).

Always kept: the history of the repository, the licences, and the credit to the original authors and to the libraries
used (see `LICENSE` and the notices shipped with each release).

Not started on purpose: the launcher rewrite and the move to a new repository.

## TU023 roadmap

- [Issue #23](https://github.com/saulob/ssf2t-hd-remix-recompiled/issues/23) brings Akuma, Evil Ryu and Violent Ken into the
  main character grid. Keep the world map and the Player 2 portrait visible. Use the existing art and character permissions,
  including the roster negotiated by EOS. Validate controller and keyboard movement, disabled cells and both player cursors.
- [Issue #20](https://github.com/saulob/ssf2t-hd-remix-recompiled/issues/20) adds CPU opponent palette settings for Arcade,
  Training and local play. Offer HD Remix Default, Classic SFII Colors and Random Colors. Keep HD Remix Default as the
  default. A future online visual preference must leave the simulation state alone and keep mirror matches readable.

Reuse the existing TU023 hooks and assets. Validate layout and palette changes through focused captures and preserve gameplay,
GGPO-Next, rollback and Ranked.
