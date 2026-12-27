# Dead Man's Ante 3D

A poker roguelike for the Nintendo DS, inspired by Balatro and by the mood of Inscryption. You sit at a candle-lit table in a crypt, and
somebody sits across from you: 23 opponents, each a 3D figure that comes out of the dark, watches your cards, talks, slams the table,
flinches when a hand hurts and burns away when it loses.

**The candles on the table are the hands you have left.** Every hand you play blows one out.

![screenshots](screenshots/all.png)
![the opponents](screenshots/opponents.png)

This is the same game as [Dead Man's Ante](https://github.com/AzizSdiri1/dead-mans-ante), with the same rules and online matches, but its own save file.

157 trinkets, 21 bosses, 23 spells, 12 moons, 12 relics, 9 decks, 5 difficulty levels, 8 card enhancements, booster packs,
endless mode, a collection of everything you have found, and an automatic save between rounds (`/dead-mans-ante-3d.sav` on the SD card).

Every joker effect of Balatro has a trinket that does the same or something very close, with its own name and look:
[the full list](docs/TRINKETS.md). Five of them are legendary and only come out of a Nameless Soul.
Beating DEATH opens the next difficulty.

## Versus: two players online
![versus](screenshots/versus.png)

Both players get the same deck, the same shops and the same first bosses. The first ante you play alone. From ante 2 on you play the first
two blinds of every ante alone, and then **your rival is the boss**: both play their hands, and the lower score loses a life.
Failing a normal blind does not end your run. Whoever has no lives left has lost.
The host chooses lives, the first duel (ante 1-4), whether a failed blind costs a life, deck and difficulty.
How to set it up: [ONLINE.md](ONLINE.md).

## Controls
Everything works with the stylus: tap cards to select, drag to reorder.
Buttons: A select, X play, Y discard, L/R sort by rank/suit, B clear, Up spells, Select trinkets, Start pause.
Trinkets can be sold at any time, even while a hand is scoring or a pack is open.
The small orange button (also in the pause menu) sets the game speed: 1x, 2x, 4x or 8x. Holding A speeds up scoring too.

## Build
    python3 tools/assets.py   # needs python3, numpy, pillow, ffmpeg
    tools/build-nds.sh        # devkitPro install, unpacked copy, or Docker

The opponents and rooms are 3D scenes made of distance functions, painted by a small path tracer (`tools/scene.c`, the opponents in `tools/foes.c`).
`tools/foes.py` and `tools/scenes.py` run it; this takes about 10 minutes and is only needed after changing a scene, the pictures are in `assets/`.
Each opponent is painted in layers (body, 7 heads, 3 pairs of arms), and each layer once per group of lights: left candles, right candles, night, own glow.
The DS mixes those lights itself, so the candles flicker, go out, and an opponent can sit in the dark with only the eyes glowing.
`tools/sound.py` makes the music and the voices.

`host/build.sh && host/test.sh` builds the game for PC and runs a check of every trinket, screenshots, a bot that plays whole runs, and input fuzzing. `host/build/host foe DIR 7` films a fight against opponent 7, and `host/video.py OUT.mp4` makes a video with sound.
`host/build/host smart 100 1 0` plays 100 runs with a bot that picks its trinkets well (last number: difficulty 0-4), for balancing.

To add a trinket, put a line in `source/trinkets.def`, an icon in `assets/trinkets/`, its effect in `source/rules.c` and a check in
`host/trinkets.h` (the tests fail if one is missing).

`host/versus.py` plays whole online matches between two bots over a bad network.

`source/rules.c` holds the rules (no drawing), `versus.inc` the online matches, `net.c` wifi and rooms, `game.c` the screens, `stage.inc` the acting, movement and light, `talk.inc` what the opponents say, `looks.c` letters, buttons, pictures and putting the opponents together, `main.c` the DS layer.

## Credits
Opponents, rooms, cards, card backs, frames, effects, the logo, the music and the voices are made by the code in `tools/`. Everything else is CC0, except the font:
- Letters: [New Rocker](https://fonts.google.com/specimen/New+Rocker) by Pablo Impallari, Brenda Gallo and Rodrigo Fuenzalida, SIL Open Font License (`assets/fonts/`)
- Trinkets and items: [Dungeon Crawl Stone Soup tiles](https://opengameart.org/content/dungeon-crawl-32x32-tiles-supplemental)
- Sound effects: [Kenney, Casino Audio](https://kenney.nl/assets/casino-audio)
