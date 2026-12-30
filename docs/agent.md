# Agent testing over local stdio

Use **Test lab** to run the fixed replays, the 4× GPU reference, the enhancement checks or a real MCP smoke test. The reports stay under `checks` in the work folder. No test opens an existing memory card.

![Test lab with both editions installed](screenshots/test-lab.png)

## Connect

**Save config** writes `openmkzero.mcp.json` to the work folder using absolute paths to this installation, its Python interpreter and this library. Import the server entry in a trusted MCP client. Regenerate it if you move the installation. This does not register a global server. A client can receive screenshots that contain the original artwork. Keep sessions private.

From a source tree, run the following commands to write the same configuration, verify the stdio handshake and start the server directly.

```powershell
python -B tools/openmkzero.py mcp --write-config
python -B tools/openmkzero.py mcp --smoke
python -B tools/openmkzero.py mcp
```

The [server](../tools/mkzero_mcp.py) speaks line-delimited JSON-RPC over [MCP stdio](https://modelcontextprotocol.io/specification/2025-06-18/basic/transports). It has no network listener, shell tool, arbitrary path parameter or guest memory editing tool. Each process holds at most one paused session, of the native port or of the PS1 recompile. Closing stdin, `port_stop` or `psx_stop` discards it. Local config files, screenshots and receipts are excluded from source control. An installed edition is needed to run its tests.

## Tools

| Name | Arguments | Result |
| --- | --- | --- |
| `status` | None | Installed builds, pack counts, cartridge sound count (`cart_sounds`), comparison availability and paused state |

### The native port

| Name | Arguments | Result |
| --- | --- | --- |
| `port_start` | `place` is `new` or a level and stage such as `3/2`. `safe` keeps Sub-Zero alive. | A new run that has gone through the menus, where everybody is, and a PNG |
| `port_step` | `frames` from 1 through 3600, optional `buttons` list and `picture` | Where everybody is after that. An empty list releases all buttons. |
| `port_look` | `around` | Where everybody is and a PNG, without stepping. `around` adds the floors, ropes, levers, deadly places and things to take near Sub-Zero. |
| `port_save` | `name` | Keeps the buttons pressed so far as a route in the work folder |
| `port_window` | `route`, `seconds` from 5 through 60, `driver`, `scale` from 1 through 9, `wide`, `pictures` | Plays a route in a real window at normal speed and with sound. A route that specifies `# card: new`, `blank` or `full` gets its own temporary memory card. Closing the replay discards it. Returns the renderer in use, how evenly the pictures came, how long they took to draw, how many were ready for the refresh of the screen they were made for and what held the others up (on Windows), how often the sound ran dry, how many of the triangles had their exact corners (all of them should), and the last picture. |
| `port_stop` | None | Closes the paused run |

Start the server with `OPENMKZERO_REFRESH=144` in its environment to see what the player does on a screen with 144 refreshes a second. Any other number works, too.

`hero` and `opponents` give the place (x grows to the right, y downwards), the health (166 is full) and what each is doing. The same steps always lead to the same place.

| Buttons | What they do in play |
| --- | --- |
| `left`, `right`, with `r2` | Walk, run |
| `up`, `down` | Jump, crouch |
| `l2` | Turn |
| `l1` | Use or take what is there |
| `square`, `cross`, `triangle`, `circle` | High punch, low punch, high kick, low kick |
| `r1` | Block |
| `down`, then the way he faces, then `cross`, a few frames each | Throw ice |
| `select`, `start` | What he carries, pause |

To report a mistake, `port_save` the run and play it beside the original. That needs the [recompile and the checker](handoff.md#how-to-go-on).

```powershell
python -B tools/port.py compare NAME
```

[portplay.py](../tools/portplay.py) does the same from Python, without the MCP.

### The recompiled players

| Name | Arguments | Result |
| --- | --- | --- |
| `psx_start` | `scene` can be `boot`, `title`, `mission`, `temple`, `encounter` or `damage`. `pad` is `reference` or `native`. | New session from boot, with input-only replay, a checked digest and a PNG for selected checkpoints |
| `psx_step` | `frames` from 1 through 3600, optional `buttons` list | New frame, virtual cycles and held buttons. An empty list releases all buttons. |
| `psx_state` | None | Current state without stepping |
| `psx_capture` | None | Current PNG and original framebuffer digest |
| `psx_stop` | None | Close the paused run |
| `psx_audio` | None | Fresh Temple stereo mixes with and without the installed sound pack. Returns frame counts, peak, digests and hits. Temporary recordings are discarded. |
| `psx_render` | `scene` is `temple`, `fight` or `cinema`. `scale` is 4, 6 or 9. `driver` is `direct3d12` or `vulkan`. `packs` and `edges` are booleans. | Independent wide GPU replay, PNG and receipt. All three local packs are required if `packs` is true. |
| `n64_replay` | `scene` is `boot`, `title`, `start`, `temple`, `still`, `move`, `combat` or `silent`. Optional `sdl` checks a hidden window and dummy audio output. | Verified cartridge replay, frame, timing, sound task counts and stereo mix metrics. Only `silent` skips sound tasks. |
| `n64_play` | `start` is `boot` or `temple`. `holds` is a list of up to 96 consecutive button combinations totaling at most 1,800 frames. | Fresh cartridge replay with the requested input, final PNG and mix metrics |

Compare `n64_replay` at `title` and `start` for a sound check at the same video frame. The `audio` object gives task, buffer and pending counts, rate in Hz, stereo frames, nonzero frames (`active`), first nonzero video field, absolute peak and a 64-bit FNV-1a checksum of the big-endian bytes. `audio_submitted` counts transfers accepted by SDL and is zero in headless mode. The tools return no audio data. See the [verification notes](verification.md#cartridge-sound).

### Examples

After [initialization](https://modelcontextprotocol.io/specification/2025-06-18/basic/lifecycle), use `tools/list` for the full argument schemas and button names. These `tools/call` parameters lead Sub-Zero to the right for a second in the second stage of Earth and show what is there.

```json
{"name":"port_start","arguments":{"place":"3/2","safe":true}}
{"name":"port_step","arguments":{"frames":60,"buttons":["right"]}}
{"name":"port_look","arguments":{"around":true}}
{"name":"port_stop","arguments":{}}
```

Send these in order to compare a frame of the PS1 recompile before and after a short chord.

```json
{"name":"psx_start","arguments":{"scene":"temple"}}
{"name":"psx_step","arguments":{"frames":8,"buttons":["right","triangle"]}}
{"name":"psx_capture","arguments":{}}
{"name":"psx_stop","arguments":{}}
```

The cartridge uses a new process for each run. This example follows the three Start presses into the Temple, waits ten frames and then holds Right for 200 frames.

```json
{"name":"n64_play","arguments":{"start":"temple","holds":[{"frames":10},{"frames":200,"buttons":["right"]}]}}
```

For a repeatable bug report, include the version, edition, controller mode, display settings, enabled packs, input sequence and first differing frame. Check the result against the [verification boundaries](verification.md). Never attach a game image, memory dump, save, generated C or local config.
