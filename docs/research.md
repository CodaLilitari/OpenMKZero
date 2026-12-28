# Absolute Zero and early builds

Last checked 28 December 2026. These are research notes. OpenMKZero uses the two owner-supplied US retail images and independent toolchains. No source from another Sub-Zero project was used.

## Did a native port exist?

The indexed README of [smeagol44/MKMSZ-Decomp](https://github.com/smeagol44/MKMSZ-Decomp) identifies **Absolute Zero** as a native PC version built from an N64 decompilation with Byward Engine. It describes Windows, Linux and Steam Deck support, with resources taken from a user-supplied US revision 0 cartridge. That is the author's description. A source review, matching rebuild and full playthrough have not been independently verified here.

The [PS1 tracker](https://recomp.fyi/game/mortal-kombat-mythologies-sub-zero-ps1) also lists two independent projects. [PAumedes/MythologyKombat](https://github.com/PAumedes/MythologyKombat) describes static recompilation with PSXRecomp. [psxports/MortalKombatMythologies-xport](https://github.com/psxports/MortalKombatMythologies-xport/tree/cf31288d73259f94df7b955ff884d1907b684a59) describes a PlayStation decompilation. Its [release list](https://github.com/psxports/MortalKombatMythologies-xport/releases) was empty when checked. These are separate from the N64 project.

## What happened to Absolute Zero?

| Evidence | What it establishes |
| --- | --- |
| [Decomp Buddy discovery queue](https://tanookistudios.com/decomp-buddy/waiting.json) | An entry was added on 14 December for `smeagol44/MKMSZ-Decomp`. The queue is an index. |
| [Public activity archive for 27 December, 05 UTC](https://data.gharchive.org/2026-12-27-5.json.gz) | The public activity index contained event `25023471719` for PR 227. A public activity record contains metadata, with no recoverable source tree here. |
| [Former v0.9.1 release address](https://github.com/smeagol44/MKMSZ-Decomp/releases/tag/v0.9.1) | The last release reference located during research. The live endpoint is unavailable. |
| [27 December tracker snapshot](https://github.com/gui-s-antunes/recomp-games/blob/4cfaeccfc9953a8786294d74fe2681b010cd3e4f/data/projects.json) and [raw JSON](https://raw.githubusercontent.com/gui-s-antunes/recomp-games/4cfaeccfc9953a8786294d74fe2681b010cd3e4f/data/projects.json) | The 09:18:19 UTC snapshot lists an active N64 decompilation under `smeagol44__mkmsz__decomp` at `90ec91d6125e3b924d924e9015e35462b504dc40`. |
| [Original repository](https://github.com/smeagol44/MKMSZ-Decomp), [numeric ID 1495980300](https://api.github.com/repositories/1495980300) and [commit reference](https://github.com/smeagol44/MKMSZ-Decomp/commit/90ec91d6125e3b924d924e9015e35462b504dc40) | On 28 December the repository, its numeric endpoint, the release, raw README and archive by exact revision returned 404. A cached page still described the project. |

**Cause unknown.** The observations fit a change of visibility or removal. They do not establish a takedown, an author decision or permanent loss.

I did not verify a downloadable source mirror. The [Decomp Buddy mirror index](https://tanookistudios.com/decomp-buddy/mirror.json) did not contain this project when checked. Searches of publicly visible repositories and commits, including forks and the exact revision, did not recover a matching tree. Archive checks included [Software Heritage](https://archive.softwareheritage.org/browse/origin/?origin_url=https://github.com/smeagol44/MKMSZ-Decomp), [the Wayback Machine](https://web.archive.org/web/*/https://github.com/smeagol44/MKMSZ-Decomp) and jsDelivr. Some later archive requests timed out or reported temporary unavailability. This is a bounded negative result.

If a copy appears, compare its Git object identity and tree with the recorded revision. For a ZIP without Git history, record the origin, date, hash, scope and any license text before drawing conclusions. Neither PS1 project establishes the availability of the N64 source.

## Prototype leads

- **19 June 1997** — [Midway's E3 announcement](https://www.trmk.org/games/mortal_kombat_mythologies_sub_zero/mkmpress.html) uses the longer title *Mortal Kombat Mythologies: The Adventures of Sub-Zero*. Look under that name and booth 4145 in contemporary coverage.
- **20–21 June** — [TRMK's first impressions](https://www.trmk.org/news/89/first_impressions_of_mythologies_.html) discuss both editions, and [a second report](https://www.trmk.org/news/95/mythologies_from_a_gamers_perspective_.html) specifically discusses the PlayStation controls.
- **23–24 July** — [The archived Game Informer preview](https://web.archive.org/web/19971021132653/http://www.gameinformer.com:80/news/jul97/072397a.html) describes hands-on play, Scorpion and the item and experience menu. [TRMK's contemporary account](https://www.trmk.org/news/130/game_informer_reviews_mk_mythologies_.html) confirms the magazine had a playable copy. This is the strongest lead for identifying early builds by content.

No independently documented, obtainable prototype image with a verifiable build identity turned up in the searches. The supplied images are the retail editions. The two small `DEMO.BIN`-named files are present in both retail images and are insufficient evidence for a separate prerelease executable. The [comparison](assets.md) records their matching slots. No prototype was used in a build.
