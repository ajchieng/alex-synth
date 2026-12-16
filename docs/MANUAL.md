# Soliton user manual

Soliton is a synthesizer with three oscillators that can each be a wavetable, a sample or a
granular source, two filters, a drag-and-drop modulation system and eleven effects. It runs as
an Audio Unit, VST3 and CLAP plug-in and as an application of its own.

- [Installing](#installing)
- [A first sound](#a-first-sound)
- [The window](#the-window)
- [Working the controls](#working-the-controls)
- [Oscillators](#oscillators)
- [Sub and noise](#sub-and-noise)
- [Filters](#filters)
- [Amp](#amp)
- [Envelopes](#envelopes)
- [LFOs](#lfos)
- [Modulation](#modulation)
- [Macros](#macros)
- [Arpeggiator](#arpeggiator)
- [Effects](#effects)
- [Voices and global settings](#voices-and-global-settings)
- [Presets](#presets)
- [Automation and MIDI](#automation-and-midi)
- [The standalone application](#the-standalone-application)
- [Keeping the processor load down](#keeping-the-processor-load-down)
- [If something goes wrong](#if-something-goes-wrong)
- [Files and folders](#files-and-folders)
- [Acknowledgements](#acknowledgements)

## Installing

Soliton needs macOS 10.15 or later, on Apple silicon or Intel.

Open `Soliton-<version>-macOS.pkg` and follow the installer. The Customize page lets you leave
out formats you do not use:

| Choice | Installed to | For |
| --- | --- | --- |
| Audio Unit | `/Library/Audio/Plug-Ins/Components/Soliton.component` | Logic Pro, GarageBand, MainStage |
| VST3 | `/Library/Audio/Plug-Ins/VST3/Soliton.vst3` | Ableton Live, Cubase, FL Studio, Studio One, Reaper, Bitwig Studio |
| CLAP | `/Library/Audio/Plug-Ins/CLAP/Soliton.clap` | Bitwig Studio, Reaper, Studio One, FL Studio |
| Standalone application | `/Applications/Soliton.app` | playing without a host |

Then start your host. Most hosts scan for new plug-ins when they start; Soliton appears among
the instruments under the maker name **Chieng**.

- **Logic Pro, GarageBand, MainStage**: create a software instrument track, click the
  instrument slot and choose AU Instruments > Chieng > Soliton > Stereo.
- **Ableton Live**: Plug-Ins > VST3 > Chieng in the browser. If it is missing, check that VST3
  is switched on under Settings > Plug-Ins and press Rescan.
- **Other hosts**: look under instruments, or run the host's plug-in scan.

To remove Soliton, delete the four items in the table. Your own presets, wavetables and
samples are kept in a different place ([Files and folders](#files-and-folders)) and stay.

## A first sound

1. Click the preset name at the top to open the browser, pick a category on the left and click
   through a few presets. Double-click one, or press Esc, to close the browser.
2. Play. The four **MACROS** at the bottom right are the controls each preset's author
   thought you would reach for first.
3. Turn **CUTOFF** in FILTER 1. Drag up and down on any knob; hold Shift for fine steps.
4. Make it move: drag the **LFO 1** chip from the MODULATORS bar and drop it on CUTOFF. A
   coloured arc appears around the knob, and a small dot below it. Drag that dot up or down to
   set how far the LFO moves the cutoff.
5. Click **SAVE** to keep it.

To start from nothing, choose **New sound** from the `•••` menu, or load one of the presets in
the Templates category.

## The window

**The bar along the top** holds, from left to right: the three page tabs (SYNTH, EFFECTS,
MATRIX), the preset arrows and name, SAVE, the `•••` menu, the undo and redo arrows, an
oscilloscope, the output meter, the number of voices sounding, the processor load, and the
MASTER volume.

The `•••` menu has: New sound, Save preset, Undo, Redo, Import preset, Export preset, Open
preset folder, Window size, MIDI controllers, Stop all notes, User manual (this text, opened
in your browser), Licences (of the third-party software Soliton is built with), and About.

**SYNTH** is where a sound is built. Top row: oscillators A, B and C. Middle row: sub
oscillator and noise, the two filters, the amp. Then the MODULATORS bar. Bottom row: envelopes,
LFOs, macros and the arpeggiator.

**EFFECTS** shows the eleven effects as a stack of strips, in the order the sound passes
through them.

**MATRIX** lists every modulation route in one table, and holds the settings that apply to the
whole sound: quality, limiter, tuning, MPE, and the author and notes of the preset.

**The strip along the bottom** has the voice settings and a keyboard you can click.

The window can be resized by dragging its bottom right corner, or to a fixed size with
`•••` > Window size (75 % to 200 %). A size picked from the menu is also the size new Soliton
windows open at from then on.

## Working the controls

| To | Do this |
| --- | --- |
| Change a value | Drag up or down, or use the scroll wheel |
| Change it in fine steps | Hold Shift while dragging or scrolling |
| Reset to the default | Double-click, or Cmd-click |
| Type a value | Alt-click (Option-click), or right-click > Enter value |
| See everything a control offers | Right-click |
| Modulate a knob | Drag a chip from the MODULATORS bar onto it |
| Set the modulation depth | Drag the small coloured dot under the knob |
| Remove a modulation | Double-click that dot |
| Take back a change | The undo arrow in the top bar: see [Undo and redo](#undo-and-redo) |
| Move it from a MIDI controller | Right-click > Learn MIDI controller, then move the knob or fader: see [MIDI learn](#midi-learn) |

Typed values understand units: `440`, `1.2k`, `250 ms`, `-6`, `C3`, `30 L`.

Number boxes (OCT, SEMI, VOICES and so on) work like knobs: drag, scroll, or double-click to
reset. Boxes with a small arrow open a list; the scroll wheel steps through it.

Where the host supports it, the right-click menu of a control has a **Host** entry with the
host's own commands for that parameter, such as automation or controller assignment.

While a knob is being modulated, a white dot on its ring shows where the value is right now.

### Undo and redo

The two curved arrows in the top bar take back the last change and bring it back again. Hold
the pointer over one to see what it would act on ("Undo: Filter 1 Cutoff"); a note at the
bottom of the window says what was undone, since the change may be on another page. The same
two commands are in the `•••` menu. Soliton remembers the last 100 steps.

A step is one action: one drag of a knob, one drag of a modulation depth or of a point in an
LFO shape, one choice from a list, one sample or wavetable loaded. Undo covers every part of a
sound: controls, modulation routes, LFO shapes, the order of the effects, macro names,
wavetables and samples. It also covers loading a preset. If you step to another preset by
accident, undo brings back the sound you were working on, unsaved changes included; and
because looking through several presets in a row counts as one step, a single undo takes you
back to where you started.

Not part of it: automation played by the host, and the things that do not belong to a sound,
such as the window size, MIDI controller assignments and the preset files on disk (undo does
not un-save or un-delete a preset). The history belongs to the plug-in while it is open in a
project; it starts empty when the project is loaded again.

In a host, the keyboard shortcuts for undo are the host's and act on the host's own history.
In the standalone application Cmd-Z and Shift-Cmd-Z are Soliton's undo and redo.

## Oscillators

There are three identical oscillators, A, B and C. Each has a power button in its title, and
the tabs next to it choose what kind of sound source it is:

- **WAVE**: a wavetable, a set of single-cycle waveforms you can move through.
- **SAMPLE**: a recording, played back at the pitch of the key.
- **GRAIN**: the same recording broken into small overlapping grains, which lets you stretch,
  freeze and smear it.

The box to the right of the tabs shows the wavetable or sample in use. Click it for the full
list, or step through with the arrows. The picture below shows the current waveform (and, for
samples, the play position and loop). Drag across the picture to move through the wavetable or
sample. For a wavetable, EDIT in the corner of the picture opens
[the wavetable editor](#the-wavetable-editor).

### Controls every oscillator has

| Control | What it does |
| --- | --- |
| OCT, SEMI | Pitch in octaves and semitones |
| FINE | Fine tuning, ±100 cents |
| PITCH | A continuous pitch offset of ±48 semitones. This is the one to modulate for pitch sweeps and vibrato |
| LEVEL, PAN | Volume and stereo position |
| F1 / F2 | Which filter the oscillator feeds: fully left is filter 1, fully right is filter 2, between is both |
| KEY | Key tracking. Switch it off and the oscillator plays the same pitch (C3) on every key, for drums, drones and effects |
| UNISON | Number of stacked copies, 1 to 16 |
| DETUNE | How far the unison copies are spread in pitch |
| X-MOD, MODE, FROM | Modulation by another source: see below |

### Wavetable

| Control | What it does |
| --- | --- |
| POSITION | Where in the wavetable you are. Modulating this is the classic wavetable sound |
| WARP MODE, WARP | Reshapes the waveform: see the list below |
| PHASE | Where in its cycle the wave starts on each note |
| RANDOM | How much that start point varies from note to note. 0 % gives every note the same attack; 100 % gives a free-running feel |
| BLEND | Level of the detuned unison copies against the centre one |
| WIDTH | Stereo spread of the unison copies |

Warp modes:

- **Sync, Sync Smooth**: the wave restarts inside each cycle, like oscillator hard sync; Smooth
  softens the edge where it restarts.
- **Bend +, Bend -, Bend +/-**: pushes the wave towards the start or the end of the cycle.
- **PWM**: squeezes the wave into part of the cycle, like pulse width modulation.
- **Asym**: stretches one half of the cycle and shrinks the other.
- **Mirror**: plays the wave forwards, then backwards.
- **Flip**: turns part of the cycle upside down.
- **Quantize**: reduces the wave to steps, for a digital edge.

There are 63 wavetables built in. To use your own, choose **Import wavetable** from the list,
or drop a file onto the oscillator's picture. Soliton reads:

- files made for Serum and other synthesizers that mark their frame length in the file,
- audio files made of 2048-sample cycles one after another (up to 256 of them),
- any short audio file, which is taken as one single cycle.

An imported wavetable is stored inside the preset, so a preset that uses it works on any
computer. When you import through the list, a copy of the file is also kept in your Wavetables
folder, so it is in the list next time.

### The wavetable editor

To draw a wavetable of your own, or to reshape one that is there, click **EDIT** in the corner
of the oscillator's picture (double-clicking the picture, or **Edit this wavetable** in the
list, does the same). **Draw a new wavetable** in the list starts from a single sine wave
instead of the oscillator's table.

The editor opens over the window and leaves the keyboard at the bottom free, so you can play
while you work. Nothing in your sound changes until you press APPLY.

| Part | What it is for |
| --- | --- |
| The large picture | The frame you are editing. Draw in it with the mouse; hold Shift to draw in steps |
| SHAPE | Replaces the frame with a sine, triangle, saw, square or pulse wave. CLEAR empties it |
| FRAME | NORMALIZE brings the frame to full level and centres it. SMOOTH takes some of the edge off. INVERT turns it upside down. REVERSE plays it backwards |
| HARMONICS | The first 64 harmonics of the frame as bars; the first is the fundamental. Drag a bar to set how much of that harmonic there is (the bottom is none at all), or sweep across several |
| FRAMES | The whole table. Click a frame to edit it; the left and right arrow keys step through them. DUPLICATE adds a copy after the selected frame, DELETE takes it out, and the two arrows move it earlier or later. A table has up to 256 frames |
| MORPH | Spreads the frames there are over 8 to 256 frames and fills in the ones between. *Crossfade* fades each frame into the next. *Blend the harmonics* moves the level and phase of every harmonic separately, which keeps the level up where two frames are very different |
| HEAR | What the oscillator plays while the editor is open. THIS FRAME is the frame you are editing on its own. WHOLE TABLE is the table as the sound will use it, POSITION and its modulation included |
| The arrows at the top right | Undo and redo for what you do in the editor. Cmd-Z and Shift-Cmd-Z do the same, except while you are typing in the NAME box, where they work on the name |

A quick way to a moving wavetable: draw or pick two or three frames that differ, then MORPH to
64 frames and modulate POSITION.

When you are done:

- **APPLY** gives the wavetable to the oscillator, under the name in the NAME box, and closes
  the editor. The table is kept inside the preset like an imported one. It is brought to full
  level as a whole, so how tall you drew does not matter, only the shapes and the level of one
  frame next to another. If another oscillator of the sound plays a table of the same name, it
  gets the new one too. One undo in the top bar takes the whole edit back.
- **SAVE AS FILE** writes the table as a WAV file into your Wavetables folder, where it appears
  in every oscillator's list under User, ready for other sounds. The file has 2048 samples per
  frame, a form other wavetable synthesizers read as well. Saving does not close the editor.
- **CANCEL**, the cross or Esc closes the editor and leaves the sound as it was. If you have
  changed something it asks once more (DISCARD?).

If the sound is replaced while the editor is open (the host loads another state, for example),
the editor closes.

### Sample

| Control | What it does |
| --- | --- |
| START | Where playback begins |
| Loop mode | One Shot plays once; Loop repeats the loop; Ping Pong plays the loop forwards and backwards |
| L START, L END | The loop's start and end |
| X-FADE | Cross-fade at the loop point, to hide the seam |
| REVERSE | Plays backwards |
| ROOT | The key at which the sample plays at its original pitch |
| BLEND, WIDTH | As for wavetables, when UNISON is above 1 |

There are 24 samples built in. To use your own, choose **Load sample** from the list or drop
an audio file onto the oscillator's picture. WAV, AIFF, FLAC and Ogg Vorbis files are accepted,
and on a Mac also CAF, AAC (`.m4a`) and MP3. Only the first 90 seconds of a longer file are
used. ROOT is set from the file's own root-note information if it has any, or from a note name
in the file name (`Pad C3.wav`, `bass_F#1.aif`), where C3 is middle C.

A sample is not copied into the preset: the preset remembers where the file is. If you move or
delete the file, the oscillator is silent and its name turns red. Keeping samples in your
Samples folder ([Files and folders](#files-and-folders)) makes them appear in the list and
keeps them in one place.

### Granular

| Control | What it does |
| --- | --- |
| POSITION | Where in the sample the grains are taken from |
| SIZE | Length of each grain, 5 ms to 1 s |
| DENSITY | Grains per second |
| SPRAY | Random scatter of the position, for a wider, blurrier sound |
| PITCH RND | Random detuning of each grain |
| SCAN | Speed at which the position moves by itself. 0 freezes the sound; 1x is original speed; negative runs backwards |
| SHAPE | Where each grain is loudest. Low values start sharply and fade out, for a plucked, percussive grain; the middle is even; high values swell and stop, like a reversed sound |
| WIDTH | Random stereo position of each grain |
| REVERSE | Share of the grains that play backwards |
| ROOT | The key at which the grains play at original pitch |

Short grains at high density sound smooth and pitched; long grains at low density let you
hear the pieces.

### Cross modulation

**X-MOD** lets another source shape this oscillator. **FROM** chooses the source (another
oscillator, the sub or the noise) and **MODE** how:

- **FM**: the source bends this oscillator's phase. Bell, metal and growl sounds. Needs this
  oscillator to be a wavetable.
- **AM**: the source changes this oscillator's volume at audio rate; adds sidebands.
- **RM**: ring modulation; like AM, but the original pitch disappears.

The source has to be switched on, but it does not need to be audible: set its LEVEL to 0 and
it still modulates. Choosing the oscillator itself as the source of FM gives feedback, which
runs from a mild sharpening to noise.

## Sub and noise

**SUB** is a simple oscillator from four octaves below the key to two above it: sine,
triangle, saw, square or pulse. **NOISE** has six kinds (white, pink, brown, blue, crackle, digital), a COLOR
control that tilts it darker or brighter, and a stereo WIDTH.

Both have F1 / F2 like the oscillators, and **DIRECT**, which sends them past both filters
straight to the amp. A sub bass that stays solid while the filter sweeps the rest is the usual
reason.

## Filters

Two filters, each with a power button. The picture shows the response; drag in it to change
cutoff (left and right) and resonance (up and down).

| Control | What it does |
| --- | --- |
| Type | See the table below |
| CUTOFF | The frequency the filter works at |
| RES | Resonance: emphasis at the cutoff |
| DRIVE | Overdrives the signal going into the filter |
| MORPH | An extra control for the Peak, Morph, Comb, Formant and Phaser types: see the table. It is dimmed when the type does not use it |
| KEY TRK | How much the cutoff follows the keyboard. +100 % keeps the tone the same across the keys |
| MIX | Blend of filtered and unfiltered sound |
| LEVEL | Output level, to make up for what filtering or driving changed |
| PAN | Stereo position of this filter's output |

| Type | What it is |
| --- | --- |
| LP 12, LP 24 | Low-pass: removes what is above the cutoff, gently or steeply |
| HP 12, HP 24 | High-pass: removes what is below |
| BP 12, BP 24 | Band-pass: keeps a band around the cutoff |
| Notch | Removes a band around the cutoff |
| Peak | Boosts or cuts a band around the cutoff. MORPH sets how much: a boost of up to 18 dB at the left, nothing in the middle, a cut at the right |
| Morph 12, Morph 24 | MORPH moves smoothly from low-pass through band-pass to high-pass |
| Ladder LP12, LP24, BP12, HP24 | A ladder design that saturates and thins out as resonance rises, for a classic analogue character |
| Comb +, Comb - | A very short tuned delay. CUTOFF sets its pitch, RES how long it rings, MORPH how quickly the ring loses its brightness. With KEY TRK at +100 % it becomes a plucked string |
| Formant | Vowel sounds. MORPH moves through the vowels |
| Phaser | A set of moving notches. MORPH sets their spread |

**Routing.** Each source chooses its filter with F1 / F2. The **PAR / SER** knob in the AMP
panel decides what happens after filter 1: at 100 % (series) filter 1's output goes into
filter 2; at 0 % (parallel) it goes straight to the amp and the two filters work side by side.
A filter that is switched off passes sound through unchanged.

## Amp

| Control | What it does |
| --- | --- |
| LEVEL | Volume of each voice. Envelope 1 always controls it |
| PAN | Stereo position of each voice. Modulate it with KEY or RANDOM to spread notes across the stereo field |
| VELOCITY | How much playing harder makes a note louder. 0 % plays every note at full level |
| PAR / SER | Filter routing, described above |

## Envelopes

Four envelopes. Click a tab to edit one; **ENV 1 is the amp envelope** and always shapes the
volume of a note. The others do nothing until you connect them to a knob.

| Stage | What it does |
| --- | --- |
| DELAY | Wait before the envelope starts |
| ATTACK | Time to rise to full |
| HOLD | Time to stay at full |
| DECAY | Time to fall to the sustain level |
| SUSTAIN | Level held while the key is down |
| RELEASE | Time to fall to nothing after the key is let go |

In the picture, drag the points to set attack, decay and sustain, and release. Drag the small
handles in the middle of the attack, decay and release segments to bend them: one way gives a
fast start and slow finish, the other the opposite. Double-click a handle for a straight line.

## LFOs

Four LFOs. Click a tab to edit one.

| Control | What it does |
| --- | --- |
| TYPE | **Shape** plays the shape drawn in the editor. **Sample & Hold** jumps to a new random value each cycle. **Smooth Random** drifts between random values |
| SYNC | On: the rate is a note length that follows the host's tempo. Off: the rate is in Hz, up to 100 Hz |
| RATE | 8 bars down to 1/64, with dotted (D) and triplet (T) lengths, or 0.01 to 100 Hz |
| MODE | **Trigger** restarts on every note, separately for each voice. **Free** runs on regardless of the notes, the same for all voices. **One Shot** plays the shape once per note and stops, like an extra envelope |
| PHASE | Where in the shape the LFO starts |
| DELAY | Wait before it starts |
| FADE IN | Time over which it grows to full depth. Use this for vibrato that arrives late |
| SMOOTH | Rounds off the corners and steps |

**Drawing a shape.** Drag the points. Drag the line between two points to bend it.
Double-click empty space to add a point, double-click a point to remove it. Hold Shift to snap
to the grid. **SHAPES** replaces the drawing with a ready-made one: sine, triangle, ramps,
square, decay, swell, pump, stairs, random steps and gates.

A shape that goes from top to bottom in One Shot mode is a second envelope with any curve you
like. The "Pump" shape synced to 1/4 on LEVEL gives a sidechain-style duck.

## Modulation

Modulation means something other than your hand turns a knob. Every knob with a ring can be
modulated, by any number of sources.

### Sources

| Chip | What it is |
| --- | --- |
| ENV 1 to 4 | The envelopes |
| LFO 1 to 4 | The LFOs |
| MACRO 1 to 4 | The macro knobs |
| VELOCITY | How hard the key was hit |
| KEY | Which key: low keys pull one way, high keys the other, around C3 |
| WHEEL | The modulation wheel |
| AFTERTOUCH | Pressure on the key, channel or polyphonic |
| BEND | The pitch bend wheel, as a modulation source (it still bends the pitch as well) |
| RANDOM | A new random value for each note |
| SLIDE | MPE slide (the Y axis of an MPE controller; MIDI controller 74) |

### Making and changing a route

- **Connect**: drag a chip onto a knob. Or right-click the knob > Add modulation. A new route
  starts at a moderate depth, so you hear it at once.
- **Depth**: drag the coloured dot under the knob, up for positive, down for negative. The arc
  around the knob shows the range the modulation covers.
- **Remove**: double-click the dot, or right-click the knob, pick the route, Remove.
- **Bipolar**: right-click the knob, pick the route, Bipolar. A bipolar route swings both ways
  around where the knob is set; otherwise it moves one way from there. LFOs, KEY and BEND start
  out bipolar.
- **Scaled by**: right-click the knob, pick the route, Scaled by. A second source controls the
  depth of the first. "LFO 1 scaled by WHEEL" is vibrato you bring in with the modulation
  wheel; "ENV 2 scaled by VELOCITY" is a filter sweep that opens further the harder you play.

Clicking an ENV or LFO chip also brings that envelope or LFO to the front for editing.

### The MATRIX page

Every route in the sound is listed here with its source, scaling source, destination and
amount, and can be changed in place. **ADD ROUTE** makes a new one from menus instead of by
dragging, which is the quickest way to reach a control on another page. A sound can have up to
64 routes.

## Macros

The four macro knobs do nothing by themselves. Drag a macro's chip onto any number of knobs and
it controls all of them, each by its own amount, so one gesture changes the whole character of
a sound. Double-click a macro's name to rename it.

Macros are the best thing to automate in a host or to assign to a hardware controller, because
they are the same four parameters in every preset.

## Arpeggiator

Switch it on with the power button in the ARP panel, hold a chord, and it plays the notes one
at a time in step with the host's tempo.

| Control | What it does |
| --- | --- |
| MODE | Up, Down, Up / Down, Down / Up, Random, As Played (the order you pressed the keys), Chord (all notes together, repeated) |
| RATE | Step length, 8 bars to 1/64, with dotted and triplet lengths |
| OCTAVES | Repeats the pattern over 1 to 4 octaves |
| GATE | Length of each note as a share of the step. Short is plucky, 100 % is legato |
| SWING | Delays every second step |
| HOLD | Keeps playing after you let go, until you play a new chord. The sustain pedal does the same |

While the host is playing, the steps lock to its beat grid, so the pattern stays in time
wherever you come in. While it is stopped, the pattern starts the moment you play, at the
host's tempo.

## Effects

The EFFECTS page shows eleven effects. Sound runs through them from top to bottom. Each strip
has a power button; **drag a strip by its left edge to change the order.** Effect knobs can be
modulated like any other, using the MODULATORS bar at the top of the page. The effects are
shared by all notes, so sources that belong to a single note (envelopes, velocity) are taken
from the most recent note.

| Effect | What it does and its controls |
| --- | --- |
| **Distortion** | Nine kinds: Soft Clip, Hard Clip, Tube, Tape, Wavefold, Sine Fold, Rectify, Bitcrush, Downsample. DRIVE sets the amount, TONE darkens the result, MIX blends, LEVEL makes up the volume |
| **Filter** | A third filter, after the voices have been mixed, with the same eighteen types. Sweeping this one moves the whole chord at once |
| **Hyper** | A unison-style thickener: VOICES copies, spread by DETUNE and moving at RATE. DIMENSION adds a wide stereo doubling |
| **Chorus** | RATE, DEPTH, DELAY, FEEDBACK, MIX |
| **Flanger** | RATE, DEPTH, FEEDBACK (negative values give a hollower tone), STEREO, MIX |
| **Phaser** | RATE, DEPTH, FREQ (centre of the sweep), FEEDBACK, STEREO, MIX |
| **Delay** | SYNC switches TIME between note lengths and milliseconds. FEEDBACK sets the number of repeats. MODE: Stereo, Ping Pong, Wide. LOW CUT and HIGH CUT thin and darken the repeats |
| **Reverb** | SIZE, DECAY (up to 30 s), PRE-DELAY, DAMPING (how quickly the highs die), LOW CUT, HIGH CUT, MOD (slow movement inside the tail), MIX |
| **EQ** | Low shelf, a mid band with Q, and high shelf, each ±18 dB |
| **Compressor** | THRESHOLD, RATIO, ATTACK, RELEASE, MAKEUP, MIX |
| **Multiband** | A three-band compressor that both lifts quiet detail (UPWARD) and holds down peaks (DOWNWARD). DEPTH is the overall amount, TIME the speed, LOW / MID / HIGH set the level of each band, OUTPUT the level after it. This is the dense, bright, "everything forward" sound; start with DEPTH around 30 % |

After the effects comes the **MASTER** volume and then a **limiter** that stops the output
from clipping. A thin red line under the meter grows from the right while the limiter is
holding the level down. The limiter can be switched off on the MATRIX page.

## Voices and global settings

In the strip at the bottom left:

| Control | What it does |
| --- | --- |
| MODE | **Poly** plays chords. **Mono** plays one note at a time and restarts the envelopes on every note. **Legato** plays one note at a time and, when notes overlap, slides to the new one without restarting the envelopes |
| VOICES | The most notes that can sound at once in Poly mode, 1 to 32. When more are played, a note that is already dying away makes room, or else the oldest one |
| GLIDE | Time to slide from one note's pitch to the next |
| LEGATO | Glide only between overlapping notes |
| BEND -, BEND + | Pitch bend range down and up, in semitones |

In the GLOBAL panel on the MATRIX page:

| Control | What it does |
| --- | --- |
| QUALITY | Oversampling of the voices: 1x, 2x or 4x. Higher is cleaner in the top octaves, especially with FM, sync and filter drive, and costs proportionally more processing |
| LIMITER | The output limiter |
| TUNE | Master tuning, ±100 cents |
| TRANSPOSE | ±24 semitones |
| MPE | Switch on for MPE controllers: every note then has its own pitch bend, pressure (the AFTERTOUCH source) and slide (the SLIDE source) |
| MPE BEND | Per-note bend range. 48 is what most MPE controllers send by default |

These are saved with each preset, except the two MPE settings: they describe the controller
you are playing, so they stay as you set them while you change presets, and are saved with
your project. **PATCH** on the same page holds the preset's author and notes; the notes are
shown in the browser.

## Presets

Click the preset name to open the browser. Categories are on the left, presets in the middle,
and details of the selected one on the right: what it is made of, which effects are on, and
its notes. Type in the search box to filter by name, category or author. Clicking a preset
loads it at once so you can play it; double-click or Esc closes the browser. The arrows on
either side of the name step through all presets without opening the browser.

An asterisk after the name in the top bar means the sound has been changed since it was
loaded or saved.

**Saving.** Click SAVE, give the sound a name and a category (pick one from the list or type a
new one), and press Return. Your presets are marked USER in the browser. Saving a changed
factory preset under its own name does not replace the original: both are listed.

**Deleting.** Select one of your own presets in the browser and click DELETE, then confirm. It
goes to the Trash. Factory presets cannot be deleted.

**Sharing.** A preset is one small file ending in `.solpreset`. `•••` > Export preset writes
one anywhere you like; `•••` > Import preset or dropping the file onto the window loads one.
SHOW FILE in the browser reveals a preset of yours in the Finder. A preset contains every
setting, its modulation routes and LFO shapes, and any wavetables you imported for it. It does
not contain samples of your own: send those along with it.

**In a host.** The host saves the complete state of every Soliton in the project, including
sounds you never saved as presets. Nothing is lost if a preset is later renamed or deleted.

## Automation and MIDI

Almost every control can be automated by the host; the parameters carry the names you see in
the window ("Filter 1 Cutoff", "Osc A Position"). A few settings that cannot change smoothly
while a note sounds are left out: oscillator kind, polyphony, bend range, quality and MPE.

Soliton responds to:

| MIDI | Effect |
| --- | --- |
| Notes and velocity | Play; velocity is also a modulation source |
| Pitch bend | Bends by the BEND range; also the BEND source |
| Modulation wheel (CC 1) | The WHEEL source |
| Channel and polyphonic aftertouch | The AFTERTOUCH source |
| Sustain pedal (CC 64) | Holds notes; holds the arpeggio |
| CC 74 | The SLIDE source |
| All notes off, all sound off (CC 123, CC 120) | Stop |

The wheel, aftertouch and slide do nothing until a preset uses them as a modulation source.

### MIDI learn

Any control can follow a knob, fader or button on a MIDI controller:

1. Right-click the control and choose **Learn MIDI controller**. A yellow frame appears around
   it.
2. Move the knob or fader on your controller. The frame goes, and a note at the bottom of the
   window says which controller number now moves the control.

Knobs and faders sweep the whole range of the control. A switch goes on in the upper half of
the controller's travel, and a list is spread evenly across it.

- Right-click > **Learn a different MIDI controller** replaces the assignment, and
  **Forget MIDI controller** removes it. The control's tooltip shows the controller it follows.
- `•••` > **MIDI controllers** lists every assignment, and can forget one or all of them.
- Learning gives up by itself after 30 seconds if nothing moves. Right-click > Stop learning
  ends it sooner (as does Esc in the standalone application).

Good to know:

- Assignments describe your controller, not a sound. They stay when you change presets, they
  apply to every Soliton in every project, and they are kept in the settings file
  ([Files and folders](#files-and-folders)), not in presets or projects.
- One controller moves one control, and one control follows one controller. Teaching a
  controller something new takes it away from the control it moved before.
- A controller that has been learned does only that: teach the modulation wheel (CC 1) to a
  knob and it is no longer the WHEEL source until you forget it.
- The sustain pedal (CC 64), bank select, data entry and the channel mode messages cannot be
  learned. While MPE is on, CC 74 stays the SLIDE source.
- The host is told about every move, so a host that is recording automation records it, and
  one move of the controller is one step for [undo](#undo-and-redo).
- The plug-in has to receive the controller. In most hosts that means the track is selected or
  armed for recording.

Your host's own controller assignment does the same job per project instead; where the host
offers it, it is under **Host** in a control's right-click menu.

`•••` > Stop all notes silences everything, should a note ever hang.

## The standalone application

Soliton.app plays without a host. Click **Options** in its title bar and choose Audio/MIDI
Settings to pick the audio output, the sample rate and buffer size, and to switch on your MIDI
keyboard. The same menu can save and reload the complete state of the application.

The standalone application has no transport, so tempo-synced LFOs, delays and the arpeggiator
run at 120 beats per minute.

Cmd-Z and Shift-Cmd-Z undo and redo, as the arrows in the top bar do.

## Keeping the processor load down

The top bar shows the load. What costs most, in order:

1. **Unison times polyphony.** A chord of 6 notes with 16 unison voices on two oscillators is
   192 oscillators. Unison of 5 to 7 is usually as wide as 16.
2. **QUALITY.** 4x costs twice as much as 2x. Use 4x where you can hear the difference.
3. **Long releases and long reverbs** keep voices and tails alive. Lower VOICES to cap it.
4. **Granular** with very high DENSITY and long SIZE.

Effects cost little and only once per instance, however many notes are played.

## If something goes wrong

**Logic, GarageBand or MainStage does not list Soliton.** Quit and reopen the host; Audio
Units are scanned at start. If it is still missing, open Logic's Settings > Plug-in Manager,
find Soliton under Chieng and press Reset & Rescan Selection. Restarting the Mac clears the
system's Audio Unit cache, which fixes most remaining cases.

**The installer or the application will not open ("unidentified developer").** That copy was
not signed and notarized with an Apple Developer ID. Right-click it and choose Open, or allow
it under System Settings > Privacy & Security.

**A host other than Logic does not find it.** Check the host scans the standard folders in the
table under [Installing](#installing), and run its plug-in rescan.

**An oscillator is silent and its name is red.** The sample it uses is no longer where it
was. Click the name and load it again from its new place.

**No sound in the standalone application.** Options > Audio/MIDI Settings: check the output
device, and that your keyboard is ticked under MIDI inputs.

**Clicks at the start of notes.** ATTACK at zero starts a wave at full level. Raise it to a
millisecond or two, or set the oscillator's RANDOM phase to 0 % and PHASE to 0° so every note
starts at a zero crossing.

**It distorts.** Lower MASTER, or the LEVEL of the oscillators. The red line under the meter
shows the limiter working. Limiting a little is harmless; limiting a lot sounds squashed.

**A knob moves by itself, or a MIDI controller moves the wrong control.** The controller has
been taught to it. `•••` > MIDI controllers shows what is assigned; choose Forget there, or
right-click the control.

**A preset sounds different on another computer.** It uses a sample of yours that is missing
there. Presets that use only built-in sounds and imported wavetables are self-contained.

**My presets saved in GarageBand do not show up elsewhere.** GarageBand runs plug-ins in a
restricted environment and may keep their files in its own container instead of your Music
folder. Export the preset from the `•••` menu and import it in the other host.

## Files and folders

| What | Where |
| --- | --- |
| Your presets | `~/Music/Soliton/Presets`, one folder per category |
| Your wavetables | `~/Music/Soliton/Wavetables` |
| Your samples | `~/Music/Soliton/Samples` |
| Window size, author name and MIDI controller assignments | `~/Library/Application Support/Soliton/Settings.json` |

The folders are made the first time they are needed. Anything you put into them by hand shows
up in the lists: preset files in the browser (a file placed directly in `Presets` appears under
User), audio files in the oscillators' User menus (wavetables saved from the wavetable editor
are put in `Wavetables` for you). `•••` > Open preset folder, and Open
wavetable folder / Open sample folder in an oscillator's list, take you there.

Back these folders up with the rest of your music. Removing or reinstalling Soliton does not
touch them.

## Acknowledgements

Soliton is built with JUCE and uses the Inter typeface and the VST 3, Audio Unit and CLAP
plug-in SDKs. `•••` > Licences shows the licences of these and of the other third-party
software inside Soliton.

VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units, Logic Pro,
GarageBand and MainStage are trademarks of Apple Inc. All other product names belong to their
owners and are mentioned only to say what Soliton works with.
