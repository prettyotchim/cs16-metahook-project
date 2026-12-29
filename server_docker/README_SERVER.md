# Counter-Strike 1.6 ReHLDS Docker Server (Linux x86_64)

**English** · [Русский](README_SERVER.ru.md)

Dedicated Linux server stack built on **ReHLDS**, **ReGameDLL**, **Metamod-R**, **AMX Mod X 1.10**, and **YaPB**. It syncs live from the parent `../cstrike/` directory with zero asset duplication and excludes Windows-only `.dll` files.

## Requirements
- Linux `x86_64` (ARM is not supported).
- Docker Engine + Docker Compose v2.
- The `cs16-assets-v1.zip` asset pack extracted into the **repository root** (so `../cstrike/` contains all 36 maps and assets).

## Quick Start
```bash
# 1. Clone repo, download and extract assets into the repo root:
curl -fLO https://github.com/prettyotchim/cs16-metahook-project/releases/download/v1.0.0/cs16-assets-v1.zip
unzip -o cs16-assets-v1.zip -d .

# 2. Configure CS_RCON_PASSWORD in server_docker/docker-compose.yml, then start:
cd server_docker
chmod +x *.sh
./start.sh --build
```

Players connect to **`YOUR_SERVER_IP:27015`** (mode `[2]` in `start_game.bat`, or `connect IP:27015` in the console).

## Management Commands
- `./start.sh` / `./start.sh --build` — sync `overlay/` and start container
- `./status.sh` — show container status
- `./console.sh` — attach to HLDS console (detach safely with `Ctrl+P`, then `Ctrl+Q`)
- `./stop.sh` — stop container

## Updating an Existing Server
1. Preserve your `CS_RCON_PASSWORD`, `CS_PORT`, `CS_MAP` in `docker-compose.yml`, and `data/vault/`.
2. Pull updates:
   ```bash
   git pull
   chmod +x server_docker/*.sh
   ```
   *(If updating across an asset pack update, also re-extract `cs16-assets-v1.zip` into the repo root.)*
3. Restart (`--build` is only needed if `Dockerfile` changed):
   ```bash
   cd server_docker
   ./stop.sh
   ./start.sh
   ```
4. Verify inside `./console.sh`:
   - `sv_lan` → `0` (set automatically by `sync_overlay.sh`)
   - `sv_enablebunnyhopping` → `1`, `mp_infinite_ammo` → `2`
   - `sv_unlagsamples` → `3`, `sv_minupdaterate` → `60`, `sv_rehlds_local_gametime` → `1`
   - `meta list`, `amxx modules` (`hamsandwich` running), `amxx list` (no failed plugins)
   - `stats` (~1000 FPS; if `CS_PINGBOOST=3` uses too much CPU on a shared host, lower it to `2`)

## Key Notes
- **`CS_INSECURE=1`** is required for MetaHook clients.
- **`caster_pvs_unblock`** defaults to `1` (honest mode: alive players only see Kill-Pulse / Bounty / Escalation Spawn Box; dead/spectators see all). Set `caster_pvs_unblock 2` only if you want full X-Ray for alive players.
- **Security:** Always change `CS_RCON_PASSWORD=change_me_rcon` in `docker-compose.yml`.

## What's Inside
- `Dockerfile` — 32-bit `debian:bookworm-slim` + SteamCMD (HLDS AppID 90).
- `docker-compose.yml` — `network_mode: host`, `sys_ticrate 1000`, persistent volumes `data/{logs,amxx-logs,vault}`.
- `sync_overlay.sh` — builds `overlay/` from `../cstrike/` (maps, WADs, assets, AMXX + `data/gamedata/`, YaPB graphs/configs, Linux `liblist.gam` & `metamod/plugins.ini`).
- `bin/` — 32-bit Linux `.so` binaries (`hlds_linux`, `engine_i486.so`, `cs.so`, `metamod_i386.so`, `amxmodx_mm_i386.so`, 13 modules, `yapb.so`).
