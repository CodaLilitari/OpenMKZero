# Working on OpenMKZero

Keep owner-supplied game media, derivatives, test captures, executables, dependencies, generated game code and build trees in a dedicated external work folder with no Git ancestor. Never stage them or link them into the checkout. Keep user saves separate from tests. Only the reviewed documentation PNGs named individually in .gitignore and tools/package.py are approved screenshots. Capture just the application output. Never include a desktop, file picker, local path or personal overlay.

The two toolkit directories are independent Git submodules. Follow their own instructions inside each. Keep game addresses, mapping data and input scripts in this repository. Retain both toolkits' credits. Serialize Git commands per repository and bound external tools with real timeouts.

The native port in port/ is the product. Read [docs/port.md](docs/port.md) before changing it: write routines by what they do, keep listings from decompilers and recompilers out of the repository, and put every change of behavior behind an option that `--classic` turns off. After a change run `tools/port.py try` for the file, `tools/port.py compare` for a route that reaches it, and `tools/openmkzero.py check-native`.

Treat the PlayStation recompile as the comparison baseline. Keep it buildable and playable as an option. In the recompile, keep native replacements selectable until they have a focused test and an input-only route with the corresponding device off. Record timing divergence. For a new scene, preserve the first failing input or task, then test one small change against that evidence.

Use the SDL3 player and its headless companion. Rebuild when code, the compiler or maps change. See docs/verification.md for receipts, failure criteria and the next unverified boundary. Static translation counts do not show playthrough progress. A candidate asset needs decoded evidence before selection.

For a short input-only experiment, use the local [test MCP](docs/agent.md). Start with status. For the native port go on with port_start, port_step, port_look and port_stop, and keep a run that shows a mistake with port_save. For the recompile use psx_start at temple, a small psx_step, psx_capture and psx_stop. Use n64_replay for cartridge checkpoints. Use psx_render to compare the same GPU scene with different settings. Never send private inputs or captures to a public issue automatically.

Release only from a reviewed commit with tools/package.py and the pinned toolkit commits. The two public archives contain no original game files or generated players. Keep generated packs, test reports and host-specific client configurations local. A new release or external upload needs authorization.
