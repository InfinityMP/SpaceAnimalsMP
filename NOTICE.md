# NOTICE

SpaceAnimalsMP is free software under the **GNU Affero General Public License, version 3 or later** (`LICENSE`), with
NobodyPlaysLonelyNow's additional terms (`npln/ADDITIONAL-TERMS.md`). Copyright (C) 2026 anarqz and contributors.

> Built on NobodyPlaysLonelyNow by anarqz, https://github.com/InfinityMP/NobodyPlaysLonelyNow

The mod shows that line, with this license and the source link https://github.com/InfinityMP/SpaceAnimalsMP, on its
Account page (ONLINE > Account, About); the server prints it at start and with `--version`. Keep them there.

Releases up to 0.3.4 were offered under the GNU General Public License, version 3 or later, and keep that license.

## NobodyPlaysLonelyNow and MKWMP

The server's engine and the mod's game-independent modules are NobodyPlaysLonelyNow's
(github.com/InfinityMP/NobodyPlaysLonelyNow, the git submodule `npln/`), Copyright (C) 2026 anarqz and contributors,
GNU AGPL, version 3 or later, with its additional terms (`npln/ADDITIONAL-TERMS.md`). That code is adapted from MKWMP
(github.com/InfinityMP/mkwmp) at its commit 7d3682a (release 1.9.1); `npln/NOTICE.md` says how.

The mod links NobodyPlaysLonelyNow's mod core under the additional permission of `npln/ADDITIONAL-TERMS.md` section 3:
SpaceAnimalsRecomp, the program it runs inside, keeps its own license, while the mod core and the mod's code based on
it stay under the GNU AGPL, with their source here.

What is in this repository:

- **The server** (`rust/`): SpaceAnimalsMP's identity and the game's rules (`rust/rules`) and the server program
  (`rust/server`), on `npln/rust`. `config/`, `deploy/docker/`, `compose.yaml`, `.env.example` and `tools/host/` are
  adapted from MKWMP.
- **The mod** (`native/src/`): SpaceAnimalsMP's own code, on `npln/mod-core`; it follows the design adapted from MKWMP
  where its comments say so.

## Third-party components

| Component | Where | License |
| --- | --- | --- |
| Rust crates (tokio, axum, reqwest, rustls, ed25519-dalek, serde and others) | the server | MIT and/or Apache-2.0 (each crate's own license; `rust/Cargo.lock` lists them) |
| stb_image 2.34 by Sean Barrett | the mod (`native/src/stb_image.h`) | public domain or MIT, at your choice (the license at the end of the file) |

## SpaceAnimalsRecomp

The mod is a plugin that SpaceAnimalsRecomp by SerenityG4K (github.com/SerenityG4K/SpaceAnimalsRecomp, GPL-3.0)
loads from its `mods` folder; SpaceAnimalsMP does not ship it.

The game belongs to its owner. SpaceAnimalsMP ships none of the game's code or assets, and it is not affiliated with or
endorsed by SpaceAnimalsRecomp's author or by the game's publisher.
