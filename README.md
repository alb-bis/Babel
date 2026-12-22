# BABEL

<p align="center"><img src="docs/img/home.png" width="320" alt="BABEL, HOME"></p>

Firmware for the M-VAVE FM-1: six instruments that teach each other their words, and drift like languages do.

**Version 0.1.0.** A first version to listen to. It runs in the fm1-base host simulator; it has **not** been tried
on a real FM-1 yet, and its CPU load there is unknown.

## The idea

Each instrument is a speaker: KICK, SNARE, HATS, BASS, PAD, LEAD. Its **word** is one bar of **syllables**.

| In a language | In BABEL |
| --- | --- |
| Consonant (m n l t k s) | The attack and length of a hit, from soft to noisy |
| Vowel (u o a e i) | Its colour, from dark to bright |
| Syllable | A hit or note on a sixteenth, with a degree of D minor for bass, pad and lead |
| Word | The instrument's phrase for one bar |

After four bars in their native dialects, the speakers start talking. A listener takes a neighbour's word and may:

- **mishear** it: a vowel or consonant slides to the next one, a syllable moves, changes pitch, drops or doubles;
- **compound** it with its own (half a bar each);
- say it with its **accent**, and fit it to its role (the kick keeps the one, the snare never takes it);
- set itself **apart** when it gets too close to the speaker.

Now and then a **sound shift** changes one vowel in a whole dialect.

## Controls

| Control | Function |
| --- | --- |
| K1 MUTATE | How often words are misheard and sounds shift |
| K2 CONTACT | How often they talk, and how far: low only to neighbours, high to anyone |
| K3 MEMORY | How many old words each keeps (2 to 8), and how often one comes back |
| K4 PRESTIGE | How readily a new word is taken up |
| SELECT | Tempo (70 to 140, 100 at first) |
| White keys 1-6 | That instrument says its word to someone now |
| White keys 9-14 | That instrument becomes an island (no talking), or rejoins |
| Black keys 1-6 | Mute |
| PLAY | Start and stop |
| REC | Freeze the language, or let it live again |
| ARP | A new world: back to the six native dialects, with a new chance |
| SAVE | Keep the language, knobs and tempo over power-off |

## Build

```
git clone --recurse-submodules https://github.com/alb-bis/Babel
cd Babel
python3 base/tools/build.py app --host          # the host simulator
(cd app && ./build/host/babel_host tests/listen.txt out)   # about three minutes of audio: out/babel.wav
```

GitHub Actions builds the `.fwsc` package on every push (artifact `firmware`).

## Credits and licence

GPL-3.0-only (see `LICENSE`). Built on [fm1-base](https://github.com/charlesvestal/fm1-base).

- Kick, bass and hats: from [Submerged](https://github.com/alb-bis/Submerged) 1.0.6 (voicing after
  [DUB-1](https://github.com/sbegueria/fm1-dub) by sbegueria). Hat sample: freesound 509972 by blakengouda (CC0).
- Snare and pad: from Sunnn 0.5. Snare sample: "Snare drum 2" by KEVOY, freesound 82247 (CC0).
- Lead: the Odyssey voice of Wirfahrn (Nachtfahrt, a fork of DUB-1 and of AMB-1 by Charles Vestal), reduced.
- The language model follows the idea of the Language Evolution Simulation by
  [fatiherikli](https://github.com/fatiherikli/language-evolution-simulation), forked by
  [benjl](https://github.com/benjl/language-evolution-simulation). No code is copied from it.
- Type: Jost, by indestructible type*, SIL OFL 1.1 (`app/jost-OFL.txt`).
