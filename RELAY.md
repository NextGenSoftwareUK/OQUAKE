# The Last Conduit

This solo chapter follows the confirmed gold door. It runs on a trusted dedicated server. Use an OASIS development instance with the ranked worker enabled. Keep the spool private to the server and WEB4.

## Build

Use Python 3 and the bin directory of ericw-tools (tested with v0.18.1 win64). Replace next_map with the basename of a real installed destination. Choose a fresh output directory.

    python -B build_relay.py path/to/bin output next_map

This generates original indexed textures, a WAD2, brush geometry and a lit BSP29. Install output/ow_relay.bsp under maps on both server and client. No third-party WAD is needed. The compatible game module must implement trigger_multiple, trap_spikeshooter and trigger_changelevel. The compiler warns about the missing deathmatch spawn and three unreferenced names. The room is solo and the native server intercepts those three names.

## Run

Set OASIS_RIFT_MAP=ow_relay and OASIS_RANKED_ROUNDS to the absolute shared worker directory. Disable OASIS_RANKED_OQUAKE for this campaign instance. Launch with -dedicated 1 +deathmatch 0 +map ow_relay. Connect on a trusted private network. Type cmd owlink in the client console and enter the code under The Story → Next Steps → Link Game on the phone. After linking, repeat cmd owlink to recall your current objective. During defence or saving, the command reports your current activity without restarting it. After the escape is confirmed (5/8), continue at the blue door in ODOOM Delta Labs.

Stay on the platform for two minutes, using the walls for cover. Walk to the socket on the right as you face the arch from spawn. After confirmation walk through the arch. Reconnect and link again to recover a saved stage.

## Regression test

Build test_relay.c with SDL2 and bcrypt on Windows. Use a RoundInterop assembly built with the matching Core version. Run the following command with a test executable, never the live server.

    python -B test_relay_room.py path/to/bin path/to/test_relay.exe path/to/RoundInterop.dll

The test compiles a disposable room, checks its textures, visibility, lighting, trigger bounds and exit, then feeds the compiled cell bounds to the native test. The importer uses in-memory history. Entity movement, time and trigger touches are simulated. Live collision, damage, module behaviour, persistence and arrival on the next map require a separate playthrough.
