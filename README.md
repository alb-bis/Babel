# BABEL

<p align="center"><img src="docs/img/home.png" width="320" alt="BABEL, HOME"></p>

Firmware for the M-VAVE FM-1: an ambient instrument in which four voices, one for each of the four humours, teach each
other their words and drift like languages do.

**Version 0.2.2.** It runs in the fm1-base host simulator; it has **not** been tried on a real FM-1 yet, and its CPU
load there is unknown.

## The idea

| Voice | Element | Humour | Quality |
| --- | --- | --- | --- |
| PIANO | Air | Sanguine | hot and wet |
| DRONE | Fire | Choleric | hot and dry |
| SUB | Earth | Melancholic | cold and dry |
| PAD | Water | Phlegmatic | cold and wet |

Each voice is a speaker with a **word** of three syllables. A consonant shapes the attack of the note, a vowel its
colour, and the syllable carries a degree of a shared mode (D). Each voice is born with a dialect of its own, and a
**different set of words at every start** (the seed comes from chip counters, the pot and a count of starts).

A step lasts about 8 s (4 to 16 s with SELECT); every one or two steps one voice is the teacher and another listens. The listener may **learn** a syllable, **keep** its own,
or **mishear** it; now and then a voice **coins** a new one. All of it passes through a consonance filter: voices never
sit on a minor second or a tritone with each other, so the result stays harmonious while it changes.

One voice at a time holds the **prestige** (it follows the seasons: spring PIANO, summer DRONE, autumn SUB, winter PAD).
The longer it holds it, the more its humour takes over the sound: sanguine brighter and busier, choleric scratchy,
melancholic darker and sparser with a long reverb, phlegmatic slow and relaxed. The mode may only move by one note at a
time, so the harmony is always close to what came before.

## Controls

| Control | Function |
| --- | --- |
| K1 SOLVE | How much words melt: mishearing, coinage and longer glides |
| K2 COAGULA | How often the voices influence each other |
| K3 ASCENDIT | The sound closes or opens (global filter cutoff) |
| K4 RENOVAT | Who holds the prestige: AUTO (the seasons), or PIANO, DRONE, SUB, PAD |
| SELECT | Speed (length of a step, 4 to 16 s) |
| SEL | The instruments page (below) |
| ALGORITHM | Home mode (Lydian to Phrygian) |
| FX | The FX page (below) |
| EDIT | The room (below) |
| HOME | Back to the wheel |
| White keys 1-4 | That voice speaks now |
| Black keys 1-4 | Mute |
| PLAY | Start and stop |
| REC | Freeze the language, or let it live again |
| ARP | A new world with new words |
| SAVE | Keep the language and settings over power-off (the saved world returns as it was) |

## FX and EDIT

The **FX** page is Sunnn's (after Submerged's and MemCard's), without what only a drum machine needs. Twenty effects on the keys:
a tap latches one, a hold is momentary, the last key clears. **SELECT** picks the voice they act on (PIANO, DRONE, SUB, PAD or ALL);
K1-K4 set RUNAWAY, RISE, ORBIT and SWELL for that voice. The page also shows the CPU load.

The **EDIT** page is the room, a plate reverb: for each voice SEND, TONE, PRE (pre-delay) and PAN, and for the room itself SIZE, DAMP,
WIDTH and RETURN (SELECT chooses the voice or ROOM). The melancholic and phlegmatic moods lengthen the room.

The **SEL** page shows one instrument at a time (SELECT picks it): LEVEL, TONE (a low-pass for that voice), TALK (how readily it speaks up)
and EAR (how readily it listens and learns).

The prestige changes in AUTO about every two and a half minutes, and a humour takes one to two minutes to take over.

## The drone

It changes slowly: a note is held for three steps (about 25 s), and the next one enters beside it while the old one fades out. There is no glide, so it
never slides through pitches that would clash with the other voices.

## Build

```
git clone --recurse-submodules https://github.com/alb-bis/Babel
cd Babel
python3 base/tools/build.py app --host          # the host simulator
(cd app && ./build/host/babel_host tests/listen.txt out)   # about three minutes of audio: out/babel.wav
```

`app/tests/render.c` renders the engine offline to a WAV file. GitHub Actions tests the language model and builds the
`.fwsc` package on every push (artifact `firmware`).

## Credits and licence

GPL-3.0-only (see `LICENSE`). Built on [fm1-base](https://github.com/charlesvestal/fm1-base).

- Piano: a note of the Kawai grand from the Versilian Community Sample Library (CC0), cleaned of noise.
- FX page and the echo and room: from [Sunnn](https://github.com/alb-bis/Sunnn) (`app/fx.h`, `app/echo.h`, MPL-2.0), which took them from Submerged and MemCard.
- Drone: new code, inspired by the CHOIR, PARTIALS and BREATH voices of
  [frasil](https://github.com/styvesgoupil/frasil) by styvesgoupil (MPL-2.0). No code is copied from it.
- The language model follows the idea of the Language Evolution Simulation by
  [fatiherikli](https://github.com/fatiherikli/language-evolution-simulation), forked by
  [benjl](https://github.com/benjl/language-evolution-simulation). No code is copied from it.
- Type: Jost, by indestructible type*, SIL OFL 1.1 (`app/jost-OFL.txt`).
