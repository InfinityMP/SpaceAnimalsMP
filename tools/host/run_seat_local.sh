#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 anarqz and contributors. Part of SpaceAnimalsMP: https://github.com/InfinityMP/SpaceAnimalsMP
# Free software under the GNU AGPL v3 or later (LICENSE) with NobodyPlaysLonelyNow's additional terms
# (npln/ADDITIONAL-TERMS.md). Built on NobodyPlaysLonelyNow by anarqz, https://github.com/InfinityMP/NobodyPlaysLonelyNow
# Run the seat server locally from a checkout (macOS/Linux):
#   tools/host/run_seat_local.sh [config/server.toml]
# On first run it creates the ticket signing key that config/server.toml
# names (scratch/keys/seat-ed25519.key, never committed).
set -eu
cd "$(dirname "$0")/../.."
cfg="${1:-config/server.toml}"
[ -f npln/rust/Cargo.toml ] || git submodule update --init
cargo build --release --manifest-path rust/Cargo.toml -p starfoxmp-server
bin=rust/target/release/server
key=scratch/keys/seat-ed25519.key
if [ ! -s "$key" ]; then
  mkdir -p scratch/keys
  "$bin" keygen dev1 > scratch/keys/keygen.txt
  sed -n 2p scratch/keys/keygen.txt > "$key"
  chmod 600 "$key" scratch/keys/keygen.txt
  echo "created $key; public key entry for lobbies:"
  sed -n 4p scratch/keys/keygen.txt
fi
exec "$bin" seat "$cfg"
