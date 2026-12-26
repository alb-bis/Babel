# BABEL

<p align="center"><img src="docs/img/home.png" width="320" alt="BABEL, HOME"></p>

Firmware for the M-VAVE FM-1: an ambient instrument in which four voices, one for each of the four humours, teach each
other their words and drift like languages do.

**Version 1.0.1.** It runs on the M-VAVE FM-1, in the fm1-base host simulator and [in your browser](https://alb-bis.github.io/Babel/play/).

## The screens

<table align="center">
<tr>
<td align="center"><img src="docs/img/intro.png" width="240" alt="Intro"><br>Intro</td>
<td align="center"><img src="docs/img/home.png" width="240" alt="HOME"><br>HOME</td>
<td align="center"><img src="docs/img/sel.png" width="240" alt="SEL"><br>SEL, the instruments</td>
</tr>
<tr>
<td align="center"><img src="docs/img/fx.png" width="240" alt="FX"><br>FX, four gestures</td>
<td align="center"><img src="docs/img/edit.png" width="240" alt="EDIT"><br>EDIT, the temperament</td>
<td align="center"><img src="docs/img/env.png" width="240" alt="ENV"><br>ENV, pronunciation</td>
</tr>
<tr>
<td align="center"><img src="docs/img/lfo.png" width="240" alt="LFO"><br>LFO, intonation</td>
<td align="center"><img src="docs/img/sing.png" width="240" alt="ARP"><br>ARP, singing</td>
<td align="center"><img src="docs/img/tower.png" width="240" alt="SEQ"><br>SEQ, the tower</td>
</tr>
</table>

## The idea

| Voice | Element | Humour | Quality |
| --- | --- | --- | --- |
| PIANO | Air | Sanguine | hot and wet |
| DRONE | Fire | Choleric | hot and dry |
| SUB | Earth | Melancholic | cold and dry |
| PAD | Water | Phlegmatic | cold and wet |

Each voice is a speaker with a **word** of three syllables. A consonant shapes the attack of the note, a vowel its
colour, and the syllable carries a degree of a shared mode (D). Fourteen consonants (m n l r v z f s b d g p t k, from the softest attack to the hardest: nasals and liquids, fricatives, voiced and voiceless stops) and five vowels (u o a e i, dark to bright) make the sounds. Each voice is born with a dialect of its own (the piano's liquids and soft taps, the drone's hard and hissing consonants, the sub's nasals and round stops, the pad's flowing ones; three vowels each), and a
**different set of words at every start** (the seed comes from chip counters, the pot and a count of starts).

A step lasts about 8 s (4 to 16 s with SELECT); every one or two steps one voice is the teacher and another listens. The listener may **learn** a syllable, **keep** its own,
or **mishear** it; now and then a voice **coins** a new one. All of it passes through a consonance filter: voices never
sit on a minor second or a tritone with each other, so the result stays harmonious while it changes.

One voice at a time holds the **prestige** (it follows the seasons: spring PIANO, summer DRONE, autumn SUB, winter PAD).
The longer it holds it, the more its humour takes over the sound: sanguine brighter and busier, choleric scratchy,
melancholic darker and sparser with a long reverb, phlegmatic slow and relaxed. Each humour has a mode of its own (sanguine Lydian, choleric Mixolydian, phlegmatic Dorian, melancholic Phrygian; ALGORITHM turns all four together), and the mode follows the humour that rules. It may only move by one note at a
time, so the harmony is always close to what came before.

## Controls

| Control | Function |
| --- | --- |
| K1 DRONE | The share of the choleric humour (fire). The four shares always add up to 100: raising one lowers the others |
| K2 PIANO | The share of the sanguine humour (air) |
| K3 PAD | The share of the phlegmatic humour (water) |
| K4 SUB | The share of the melancholic humour (earth) |
| PRESET | On HOME: the sound family of the drone, the pad and the sub (the piano stays): SAW, ORGAN, GLASS (with the Rhodes), BREATH, WOOD, CHOIR, TIDE, BRASS, PULSE, STRING. Each family also sets the default amounts of the four FX gestures; they can be changed afterwards on the FX page. The choice is saved |
| SELECT | Speed (length of a step, 4 to 16 s) |
| SEL | The instruments page (below) |
| ENV | The pronunciation page (below) |
| LFO | The intonation page (below): the speech's own melody, swaying pitch, tone or pan |
| ARP | The singing page (below); SELECT goes round off, BABBLE, CHANT |
| GLO | A short guide, four pages (press GLO for the next one: the basics, the sound and the keys, the pages, the humours), and last the diagnostics, then out. The diagnostics page: CPU load with a history, peak, xruns, draw time, switches to turn each block off, including the drone's doubler (SELECT picks it, K1 toggles), the number of drone notes sounding, step length, mode, how different the words are, the four humours |
| ALGORITHM | Colour of the modes: turns the four humours' modes together (Lydian to Phrygian) |
| FX | The FX page (below) |
| EDIT | The temperament of the whole piece (below) |
| HOME | Back to the wheel |
| SEQ | The tower of Babel, swaying in the wind, with a line of old verse ("There was once a tower, and then there was none. Press SEQ to scatter its tongues."); pressed again, the tower and its words fade out and the home slowly fades in with a new world and new words |
| Keys | They play the piano, F3 up to G5, in the key of the piece: OCT-/OCT+ move them too (on the FX page the first keys are the gestures). The lights of the keys follow the notes the piano plays, by itself or under your hands |
| PLAY | Start and stop |
| REC | Freeze the language, or let it live again |
| OCT- / OCT+ | A fifth down / a fifth up round the circle of fifths: the whole piece moves to the new key (the key name is shown); twelve steps come back home. The key is saved |
| SAVE | Keep the language and settings over power-off (the saved world returns as it was) |

## FX and EDIT

The **FX** page has four gestures, from Sunnn's FX page (after Submerged's and MemCard's); the sixteen other effects and the four dub macros were tried on the device and left out. On the first four keys: TREMOLO (the voice shakes), REVERB (the word fills the hall), DELAY (the word comes back) and LOWPASS (the word heard through a wall). A tap latches one, a hold is momentary, the fifth key clears. **SELECT** picks the voice they act on (PIANO, DRONE, SUB, PAD or ALL); K1-K4 say how much of each there is, for that voice. The page also shows the CPU load.

The **EDIT** page is the temperament of the whole piece, after the four qualities of the humours: COLD, MOIST, HOT and DRY, which share 100 points between them (raise one and the others give way, in proportion to what they had). K1-K4 set them. A plant in the wind (the same wind as the tower) shows it: its roots reach toward the quality that weighs most, and the further a quality has grown, the more its root branches. HOT quickens the speech and opens the timbre, with sharper attacks; COLD slows it, darkens it and sends the piano's word far away in a repeating echo; MOIST lengthens the codas and the room, and softens the attacks; DRY cuts the codas short, takes the room away and makes the attacks crisp. The room's own settings, and each voice's send to it, are fixed now.

The **SEL** page shows one instrument at a time (SELECT picks it): LEVEL, TONE (a low-pass for that voice), TALK (the voice's timbre)
and EAR (how readily it listens and learns). TALK is the voice's timbre: PIANO switches from the grand (spoken) to the Rhodes (sung); DRONE goes from one voice to two and then three (a doubler, then a tripler), SUB from round to gritty, PAD from soft to glassy.

The prestige changes in AUTO about every two and a half minutes, and a humour takes one to two minutes to take over. The bar answers
as soon as K4 is turned; the sound follows slowly.

Each humour has an element (sanguine air, choleric fire, melancholic earth, phlegmatic water). The voice with the prestige is imitated by the
others, and it never stops changing its own word (it coins a syllable every couple of minutes), so the piece keeps moving even when
the prestige is fixed. The humour across the wheel (PIANO and SUB, DRONE and PAD) never gives way to the other, so at least two words always stay apart.

The piano's figure takes the character of the humour that leads: sanguine bounces bright and quick, choleric hammers its root an octave down, melancholic is low and slow, phlegmatic is a soft arpeggio. Each humour has five related figures, and every time it takes the lead again it plays a different one.

The **ENV** page is how each voice pronounces its syllables (SELECT picks the voice, K1-K4 the card): **ONSET** (how slowly a syllable opens), **CODA** (how long it trails off), **STRESS** (the first syllable of a word stands out, the others give way) and **ECHO** (a stereo delay for the piano, the only voice it acts on). Turn a knob and its card explains itself. At the starting values (ONSET 50, CODA 50, STRESS 0, ECHO 0) nothing changes.

## Complexity

The language starts simple and grows more complex as it coins syllables: a new coinage adds 20%, each syllable learned takes 2% away, and 2% a minute fade by themselves, so languages simplify as well as complicate (PRESET takes 40% off at once). The **COMPLEXITY** bar at the top right of HOME shows it. It shapes the piano: at first it plays arpeggio figures (root, fifth and octave; then an open add9), later rolled jazz chords (rootless 3-5-7, then 3-5-7-9). A newly coined syllable borrows its chord from the parallel mode, darker or brighter (modal interchange), and carries it from voice to voice.

When a voice speaks, the syllable travels across the wheel and the listener may accept it (it crosses and stays), refuse it (it reaches the listener's syllable, a cross strikes it out and it fades) or already have it (the same syllable shines in both words at once). The piano opens each of its words by teaching a neighbour one of its syllables, and K2 raises how often the voices talk; about three syllables change every minute at the default settings.

**The intro.** At power-on the diamond of the home stands alone, with BABEL and "from language to music" inside it, and the lines that show a humour has ruled for long are lit round it, passing from the colour of one instrument to the next. After a few seconds the lines draw in to the diamond's frame, the home comes up, and a syllable moves at once. The music is the home's and never waits for it; touching any key or knob skips the intro.

**Visits to the neighbouring mode.** Four in ten coinages send the whole ensemble to the neighbouring mode (darker or brighter, by the humour that coined) for 45 seconds, then back; the mode's name at the top of the home follows. The humour opposite the dominant coins twice as often as it would otherwise. As the language grows more complex, the piano's chords are rolled less and less, and at the top they sound together.

**Singing.** ARP opens the SINGING page, where the piano stops playing its word as a figure or a chord and sings it, syllable after syllable, over the whole slot. BABBLE sings the syllables out of order, like a child trying out sounds; CHANT sings them in order, like a litany. The screen draws the chord's notes as rows and the steps of the slot as columns, scrolling past the step just sung. PACE is how fast the syllables tumble, RANGE how far the voice reaches (one to three octaves), GROWTH how much a growing language quickens the flow. SELECT turns between OFF, BABBLE and CHANT. Black key on the piano mutes it as ever.

**Intonation.** LFO opens INTONATION, the melody that speech carries above its words. One very slow wave leans all four voices, each a little behind the one before: SELECT chooses what it leans, PITCH (the tune of a question, up to 35 cents either way), TONE (the voice opens and closes) or PAN (the speakers walk the room). RATE is how slowly it rises and falls, DEPTH how strongly the voices lean (0 is off), SPREAD how far out of step the voices are.

**Who rules in AUTO.** The wheel of humours turns every 19 steps (about two and a half minutes at the default speed) and now starts at a humour of each world's own, not always the piano; when another humour rules it opens most of the words, so the teaching follows the prestige. The intro keeps its own clock (it counts only the time of the frames it was drawn in, so a stall or a jump of the platform clock at start cannot eat it), ignores keys for its first second and a half and knobs altogether, so that a key held or an unsteady pot at power-on cannot cut it short; any key afterwards skips it.

**Paper.** The screens are no longer black: a warm paper ground with dark ink, and the four humours' colours deepened to read on it (pink, ochre, teal and violet). The intro's lines and the halo of a long-ruling humour are lit stronger so that they show on the light ground.

**A simpler drone.** The drone is now six saws, three a side: the root, a slightly detuned copy, and the fifth, through two slow low-passes whose cutoff opens and closes. The saws and filters are dark and slow, so they run at half the sample rate and are interpolated up. It costs a fraction of the old one (partials, breath of noise, four layers), and TALK now doubles and then triples it. A note change is a glide, not a crossfade.

**The harmony travels.** Besides the words, the harmony has a root of its own that every voice follows. At the start of each word it may move to another degree of the mode (fourths and fifths are favoured, and it likes to come home to the tonic), but only to one where nobody clashes. So the chords keep going somewhere even while the words stand still; if a coinage cannot be mended over the current root, the harmony returns to the tonic.

## The drone

It changes slowly: a note is held for three steps (about 25 s) and glides to the next, along with its fifth (or its octave when the harmony allows no fifth). TALK turns one voice into two, then into three.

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

- Piano: a note of the Kawai grand from the Versilian Community Sample Library (CC0), cleaned of noise; and a Rhodes note (`app/pn_rhodes.h`): the first note of ["Spooky - Rhodes Piano"](https://freesound.org/people/mrzombieuk/sounds/717601/) by mrzombieuk (Freesound, CC0), cut, resampled and cleaned of its built-in tremolo.
- FX page and the echo and room: from [Sunnn](https://github.com/alb-bis/Sunnn) (`app/fx.h`, `app/echo.h`, MPL-2.0), which took them from Submerged and MemCard.
- Drone: the six detuned saws and the slow filter come from the DRONE effect of [Submerged](https://github.com/alb-bis/Submerged); the doubler / tripler from [Sunnn](https://github.com/alb-bis/Sunnn) (`wide`, MPL-2.0). An earlier drone was inspired by the CHOIR, PARTIALS and BREATH voices of [frasil](https://github.com/styvesgoupil/frasil) by styvesgoupil (MPL-2.0); no code was copied from it.
- The language model follows the idea of the Language Evolution Simulation by
  [fatiherikli](https://github.com/fatiherikli/language-evolution-simulation), forked by
  [benjl](https://github.com/benjl/language-evolution-simulation). No code is copied from it.
- Type: Jost, by indestructible type*, SIL OFL 1.1 (`app/jost-OFL.txt`).

### The ruler (HOME)

The bottom right of HOME is a fact, not a control. The four shares ease slowly (about five seconds) and the humour clearly ahead rules the language; its temperament (SANGUINE, CHOLERIC, MELANCHOLIC, PHLEGMATIC) is written there in its colour, with four columns as tall as the shares above it. When the shares are nearly equal the old AUTO wheel of the seasons turns instead. LABITUR, LOQUERE and APERI stay at their defaults and have no control.

### Bloom

When the language grows complex (from about half way, and fully open by 0.8), the pad and the drone open out of a single note: their voices leave the unison one after the other and glide to the notes of their chord. When the complexity falls they close again. The pad's four voices and the drone's three notes go to the notes the language chose, so the chord always belongs to the current mode, and on the way they pass through chromatic notes.
