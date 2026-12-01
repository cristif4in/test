# AGENTS.md

Guidance for anyone (human or AI) working in this repository.

## What this is

A reverse-engineered SA-MP 0.2.5 client. The project builds `samp.dll`, which is
injected into `gta_sa.exe` and hooks the game's rendering and game loop to add
multiplayer. It is a 32-bit Windows DLL built with MSVC only.

## Layout

| Path | Contents |
| --- | --- |
| `client/` | The DLL. Entry point is `main.cpp` (`DllMain`), UI in `chatwindow.cpp`, `cmdwindow.cpp`, etc. |
| `client/net/` | Networking: `netgame.cpp` (packet dispatch), `netrpc.cpp` (RPC handlers), pools for players/vehicles/objects. |
| `client/game/` | Hooks and wrappers around GTA: SA internals (fixed addresses in `address.h`). |
| `client/d3dhook/` | `IDirect3DDevice9` proxy; `Present()` draws the HUD and takes screenshots. |
| `raknet/` | Bundled RakNet, with SA-MP specific code in `raknet/SAMP/`. Compiled into the DLL. |
| `server/` | Server-side code and SQLite/AMX sources. Not built by the client workflow. |

## Building

The supported build is GitHub Actions (`.github/workflows/build.yml`), which
produces `bin/samp.dll` and publishes it as the `latest` release asset.

Local builds need Visual Studio with the C++ workload, the DirectX SDK
(`DXSDK_DIR`), and MSBuild:

```
msbuild client/client.vcxproj /p:Configuration=Release /p:Platform=Win32
```

Notes:

- `samp.dll` MUST NOT be larger than **1,204,224 bytes**. This is a hard
  limit; not a single byte over is acceptable. Current builds are below 1 MB,
  but check the artifact size whenever you add code or data.
- Win32/Release only. The client uses 32-bit inline assembly and fixed GTA: SA
  addresses, so x64 and non-MSVC toolchains cannot build it.
- The project's `PostBuildEvent` copies the DLL into a hardcoded GTA folder.
  Pass `/p:PostBuildEventUseInBuild=false` when building elsewhere.
- `client/gui/font.cpp` has its own `ObjectFileName` because it would otherwise
  clobber `client/game/font.obj`.

## Code conventions

- Match the surrounding code: tabs, K&R braces, `PCHAR`/`BOOL`/`DWORD` Win32
  types, and the existing `//----` section separators.
- The codebase is effectively C++98. Avoid C++11 features (`auto`, `nullptr`,
  range-for, `<cstdint>`); they are not used anywhere else.
- Prefer editing existing files over adding new ones, and keep new files listed
  in both `client.vcxproj` and `client.vcxproj.filters`.
- Never break the packet layout or RPC ordering: the client must stay compatible
  with 0.2.5 servers.

## Logging

Use the logger in `client/logger.h` instead of `OutputDebugString` for anything
worth keeping:

```cpp
LOG_INFO("Connected to \"%s\"", hostname);
LOG_WARN("Server did not respond, retrying");
LOG_ERROR("Wrong server password");
LOG_DEBUG("D3D9 device lost");
```

`client.log` is created next to `samp.dll` and truncated on every load, so it
always describes a single session. Do not log passwords or other secrets.
Reserve `debug` for noisy, high-frequency events; use `info` for lifecycle
events, `warn` for recoverable problems and `error` for failures.

## Commits

- Write an imperative subject line, then a short body explaining *why*.
- Do not add AI attribution, `Co-Authored-By` trailers or "Generated with"
  footers to commit messages.
