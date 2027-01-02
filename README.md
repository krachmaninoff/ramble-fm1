# RAMBLE

**krachmaninoff · M-VAVE FM-1 · 1.3.0**

Type a sentence. Let a second voice answer it over a beat. Record one word, freeze the vowel and play it from the keys. RAMBLE is a five-track groovebox with offline speech, drums and three independent synth or sample tracks.

![RAMBLE on the M-VAVE FM-1, with a line playing on the VOICE screen](docs/ramble.png)

[**Play RAMBLE**](https://krachmaninoff.github.io/ramble-fm1/) · [The Firmware Hub](https://thefirmwarehub.com/firmware/ramble/) · [Firmware and checksums](https://github.com/krachmaninoff/ramble-fm1/releases) · [Controls PDF](docs/RAMBLE-Cheat-Sheet.pdf) · [Illustrated guide](docs/RAMBLE.pdf) · [Installation and return](#installation-and-return) · [Offline player](#local-player-and-reference) · [Build](#build-locally)

## New in 1.3 · From a sentence to a beat

**Improved workflow:** Start on a blank line. Press **EDIT**, type a few words and press **PLAY** to hear them. All eleven voices respond to punctuation. **REC** captures the whole line from the beginning. On the new clip, press **SEQ** for a beat or tap **OCT+** for a drone.

[**Watch RAMBLE 1.3.0 · Dead Air**](docs/RAMBLE-1.3.0.mp4) · Type four radio messages, turn two of them into a house groove, and record a bar of the mix. Follow the lit controls and the instruction beneath the FM-1. The screen and stereo mix come from RAMBLE. [First session · manual page 4](docs/RAMBLE.pdf#page=4) has the settings and step numbers. Keep the [FM-1 panel and knob chart](docs/RAMBLE-Cheat-Sheet.pdf) beside the instrument.

| Time | What to watch for |
|:---|:---|
| 0:00 | Start with a blank line. Type **HELLO** on the two rows of keys and press PLAY. |
| 0:05 | Compare **HELLO.** **HELLO,** **HELLO!** and **HELLO?** on Deadpan. Only the punctuation changes. |
| 0:13 | Switch to Mara. Preview the question as you change Rate, Pitch, Formant and Air. |
| 0:20 | Print to A, try SEQ Chop, then undo the pattern. Pitch the last syllable down 19 semitones for offbeat bass. |
| 0:34 | Press SEL on the empty drum grid for the first kick. Select the Jack kit and House pattern. |
| 0:38 | Type **CAN YOU HEAR ME** using suggestions. |
| 0:52 | Print Rowan’s voice to B and tap SEQ. Put **HEAR** on the downbeat, repeat it higher and answer with **ME**. |
| 1:06 | GLO opens Mix. Add delay and plate to B. Select empty C, press REC on the downbeat and capture one bar at 120 BPM. |
| 1:17 | Stop the originals and audition C. Restart the beat with HOME then OCT−. |
| 1:25 | Lower A and tap OCT+ to hold the bass vowel over the groove. Tap again at 1:30 to release it. |
| 1:34 | Mute B and play slices of the recorded mix from C. |
| 1:43 | Type **NO SIGNAL FROM EARTH** and **WE ARE NOT ALONE** while the beat runs. Use the last key for spaces. |
| 2:06 | Solo the bass for a whispered reply. Add a higher **ME** on step 15 before the beat returns. |
| 2:18 | Clear solos. Play **ME**, **YOU** and **HEAR** against the new pattern, then answer with Rhodes chords. |
| 2:40 | Stop the beat and play **WE ARE NOT ALONE** on its own. |

### Make your own beat

With no saved project, RAMBLE opens on an empty line with blank drums. **EDIT · Write** starts typing. **SEL · Example** loads the two-line example instead. To start over, return to stopped VOICE, press **HOME · New Song**, then **SEL** to review. Turn SELECT to Apply and press SEL. This replaces unsaved work. SAVE writes the project separately.

1. Type a short line such as **IN THE DARK**. The first 26 keys are A–Z, the last is space. **PLAY** speaks it. To hear it over drums, press **SEQ · Beat**. This adds a pulse if the drum grid is empty. Press SEQ again to stop that loop.
2. Press **REC · Print** while editing. RAMBLE speaks the whole line from the start, marking words and syllables. **HOME** cancels. Once CLIP appears, press **SEQ · Chop**. Six hits are ready to edit. This shortcut only writes into an empty pattern.
3. Turn **ALGO** to choose a cut, **K2** for pitch. Tap a white key to place it. Tap a matching hit again to clear it, or hold **OCT−** and tap a white key to erase any hit. **OCT− + ENV** undoes a change. **K3 Warp** turns the cuts into grains or stretched sounds; **K4 Space** sends them to the shared plate. **SEQ** returns to the sound controls.
4. From the clip steps, press **EDIT · New line**. Write a reply and repeat **REC → SEQ**. The next free track plays between the first line’s hits. **PLAY** stops and restarts the beat from sample steps. **SAVE** keeps the project. From VOICE after recall, tap **OCT− · Beat** to play the chopped patterns or **PLAY · Song** for the arrangement including its spoken lines.

For whole phrases, press **ARP · Add bar** in the text editor to append the current line to the song. **EDIT · Done** keeps your words without adding a bar. Hold **OCT+** and turn **SELECT** to browse the on-device controls map. Release to return. On the web panel tap **OCT+** on VOICE to open or close it.

### Make a drone from speech

From CLIP, tap **OCT+ · Drone**. RAMBLE finds a strong region of the selected sound and holds overlapping fragments at slightly different pitches. Turn **SELECT** between **Aura** (open and bright), **Hollow** (low and slow) and **Static** (short, scattered grains). **ALGO** moves to a word or syllable. K1–K4 adjust position, pitch, width and reverb send. **SEL** stops or starts the layer. Tap **OCT+** again to return to the original sound. **OCT+ + REC** bakes a playing part to another take. Use MIX to include shared effects.

**Save compatibility:** Long prints and drone layers use project format **V15**, which requires RAMBLE 1.3.0 or later. Back up before switching builds. On recall, a drone reopens silently; Dry Clip returns to a neutral clip of the same take. The previous live knob settings are only held until reload.

### Voices and text

**SEL speaks one line. PLAY starts the song.** While typing, PLAY previews your draft without starting the drums. Tap again to stop the preview. If a beat is already running, it keeps going.

**Rowan, Mara and Ellis.** From Deadpan, turn **ALGORITHM** left one click for Ellis, two for Mara or three for Rowan. This works while typing too. Rowan has a lower register, Mara a higher one and Ellis sits between them. Try **CAN YOU HEAR ME?** and **WHERE ARE YOU GOING?** The first lifts gently; the second settles. Start with RATE 64, PITCH 48, FORM 64 and AIR 15. Use SEL to hear an entire sentence before fitting it into a bar.

All three run offline. Each has its own acoustic and intonation models. Emphasis follows the phrase automatically. Pronunciation is still rule-based and unfamiliar words can sound synthetic. The [local build](#build-locally) includes dry listening examples in `build/Rowan.wav`, `build/Mara.wav` and `build/Ellis.wav`.

**Punctuation shapes all eleven voices.** Type `WE ARE READY, WE CAN GO.` and press PLAY in the editor. A comma lifts the vowel before a short pause. A period brings the pitch down. An exclamation adds a strong accent, then falls. A yes/no question rises. On Rowan, Mara and Ellis, questions beginning with *where*, *what* or *how* usually settle. Deadpan stays flat until the last vowel before a mark. To compare endings, tap OCT− to erase the mark, use LFO to open the grid, insert another with SEL and press PLAY again.

**Writing a line:** Type beside **TYPE A LINE**. The key diagram and suggested words stay below the text during preview. Outlined labels such as SELECT are encoders. Filled labels such as SEL are buttons. K1–K4 stay in the same positions as on VOICE.

Turn **ALGORITHM** to change the voice. Alongside Deadpan, Warm, Clear and Hush, **Gravel** alternates strong and weak pulses for a low rasp, **Glass** brightens short vowels, **Pulse** gives each sound a percussive attack, and **Choir** adds a second tone a fifth above the voice.

Rowan, Mara or Ellis in a phrase or a recording’s origin requires **V14**, readable from RAMBLE 1.2.0. Gravel, Glass, Pulse and Choir require V13, readable from 1.1.0. Earlier voices keep the previous save format appropriate to the other settings. Keep a backup before switching versions.

![RAMBLE: suggestions, character grid, whole-line print, pitched cuts and a sustained drone](docs/speech.png)

| Finish a word | Pick a character | Print a line | Chop a beat | Make a drone |
|:---:|:---:|:---:|:---:|:---:|
| SELECT → SEL | LFO → K1/K2 → SEL | TEXT → REC | CLIP → SEQ | CLIP → tap OCT+ |

1. **Write a reply.** Turn SELECT to line 02. Press EDIT, type a few letters and accept a suggestion with SEL. Turn ALGORITHM to try another voice. Press PLAY to hear it, then EDIT to finish.
2. **Catch a word.** On VOICE, press SEL and tap OCT+ with REC while the line speaks. REC finishes early. HOME cancels. The original text stays editable.
3. **Play the recording.** On the new clip, turn ALGORITHM to choose a word or syllable. Play it on the keys. Turn SELECT to GRAIN, start it with SEL, then tap SEL again to freeze the scan.

**Panic:** press both octave buttons together to cut playback and discard an unfinished recording. In the browser, use **Panic**.

## Installation and return

RAMBLE targets the M-VAVE FM-1 (`FM-1_62873104`). Back up your work using your current firmware's backup method before changing firmware. RAMBLE cannot import other firmwares' projects or samples. Browser exports only back up the browser project.

Check the version shown on [The Firmware Hub](https://thefirmwarehub.com/firmware/ramble/) before installing. For a manual update, download the firmware and `SHA256SUMS` from the same [GitHub release](https://github.com/krachmaninoff/ramble-fm1/releases). For 1.3.0 on Windows, compare `Get-FileHash .\RAMBLE-1.3.0.fwsc -Algorithm SHA256` with the matching entry in `SHA256SUMS`. With an existing M-Bootloader, choose the normal firmware update in [M-Flasher](https://github.com/jvitkauskas/m-flasher), never **Flash Bootloader**. Keep power connected until the update finishes. Stop on any model or verification error. To leave RAMBLE, use the included update loader with another compatible package. Switching back does not restore lost data.

The maker confirmed RAMBLE 1.2.0 working on an FM-1. The original [1.0.0 package](firmware/RAMBLE-1.0.0.fwsc) was installed from stock V15 and custom firmware, reported USB identity `FM-1_62873104` and successfully installed another firmware afterward. The two flash-chip profiles were tested separately in emulation.

After fetching the pinned dependencies with `python tools/deps.py`, check a downloaded package offline from the repository root **at its matching tag**. For example, on `v1.3.0`, replace `SHA256_FROM_RELEASE` with the 64-character digest from `SHA256SUMS`:

```text
node tests/mflasher.mjs RAMBLE-1.3.0.fwsc --expected-sha256 SHA256_FROM_RELEASE
```

## Local player and reference

[Open the web player](https://krachmaninoff.github.io/ramble-fm1/) or, after the [linked build](#build-locally), open `build/player/index.html` in Edge or Chrome. Both run the FM-1’s C sound engine and 240×240 display. Choose **Enable sound**. On the blank start screen, press **EDIT** to write or **SEL** to load the example. Once a line is on VOICE, **SEL** speaks it and **PLAY** starts the song. Drag or scroll a knob. Tap the LCD to enlarge it.

The **live key map** follows your current page. On VOICE, type directly with your computer keyboard, paste text or tap the 27 keys. Press **Enter** to preview your draft. **Esc** returns home. On DRUMS the white keys become steps. On A, B and C they play the selected instrument. The FM-1 panel opens by default, with the legend on the right or below on narrow screens. **Studio** opens the expanded editing controls without interrupting playback. Save slots belong to each browser and site; export a `.rmb` backup to move projects between the online and offline players.

<details>
<summary>Offline files, print references and movies</summary>

| File in `build/` | Use it for |
|---|---|
| `RAMBLE-Cheat-Sheet.pdf` | Two A4 pages: labelled FM-1 panel, button legends, K1–K4 by mode and shortcuts |
| `RAMBLE.pdf` | 16 searchable pages. [Start here](docs/RAMBLE.pdf#page=1) · [Voice](docs/RAMBLE.pdf#page=5) · [Mix and recording](docs/RAMBLE.pdf#page=8) · [Save, MIDI and USB](docs/RAMBLE.pdf#page=13) · [Shortcuts](docs/RAMBLE.pdf#page=14) · [Recovery](docs/RAMBLE.pdf#page=16) |
| `RAMBLE-1.3.0.mp4` | Dead Air: follow the FM-1 controls from a blank line to a resampled groove |
| `screens/index.html` | 42 captioned screen captures, each linked to its native PNG |
| `Screens.png` | A single overview of the complete screen gallery |
| `session/index.html` | Local rehearsal with independent instruments and simulated packets |
| `RAMBLE-Trailer.mp4` | 60-second performance montage with an original RAMBLE score |
| `RAMBLE-Demo.mp4` | 1080p feature tour with 16 chapters: direct preview at 0:16, solo and mute at 0:28 |
| `Afterimage.rmb`, `Afterimage.wav`, `Afterimage-60s.wav` | Editable 16-bar score, its stereo render and the trailer arrangement |
| `RAMBLE-Demo.png`, `.srt`, `.txt` | Thumbnail, timed instruction captions and chapter list for the tour |

</details>

**How to read the display.** A solid selection is the item you can edit. A moving marker follows playback; an outline marks a queued destination. The thin cyan strands follow the selected channel’s audio. At a crossover the brighter strand passes in front; the faint trails follow the preceding samples. In CLIP, GRAIN and STRETCH the outer contour stays attached to the recorded take. Freezing GRAIN holds the source position while individual grains keep sounding. The master scope contracts to a dim ring between hits. Guide → Reduce motion in the player simplifies the traces.

## First loop

**Hear one line.** On VOICE press **SEL**. While typing or in the character grid press **PLAY** (browser: **Speak** or **Enter**). The selected line plays once, dry, without starting the drums. Press again to cut it short. A running beat continues; the preview takes the voice part until the line ends and the next scheduled phrase comes in. Exit editing to control the song with PLAY.

**Hear the whole arrangement without the band.** In MIX select VOICE and press OCT+ with SEL to solo. OCT− with SEL clears solos. To silence only the drums select DRUMS and tap SEL.

For a complete example in the browser open **Projects**, choose a starter song, confirm the replacement and press **Play**. Export unsaved work first. Each of the 16 examples opens an eight-bar arrangement with editable speech, a drum kit and three synth parts. These examples use the same project format as the panel. Nothing is saved automatically.

1. Hear two lines trade bars. On VOICE, SELECT chooses the line to edit; the number beside PLAY identifies a different sounding line. ALGORITHM changes the voice for its next entry. K1–K4 adjust speed, pitch, tone and air.
2. EDIT opens the text. Use A–Z and space, move with PRESETS, delete with OCT−, browse completions with SELECT and accept with SEL. LFO opens a 12-column picker. Turn K1 for a character, K2 for a row, press SEL to insert and LFO to return. SPACE spans the end of row four. EDIT exits. On the web, use the computer keyboard, arrows and Tab or the on-screen keys. Enter previews the text while editing.
3. Use PRESETS for DRUMS. SELECT chooses kick, snare or hat. The 16 white keys toggle steps. K1 sets tempo. K2–K4 choose style, part and kit. HOME returns to VOICE.
4. On VOICE, REC prints the selected line from its beginning. OCT+ with REC catches live speech instead. Press REC again to finish early, or HOME to discard the recording. On an occupied sampler, a second REC confirms replacement. The editable line and captured audio are separate.
5. SEL hears a clip. EDIT browses CLIP, GRAIN and STRETCH on the same take, followed by the synth bank (initially SUB) and CHIME. SEL engages the displayed engine. In a running grain cloud SEL freezes or releases its reading position. The keys retrigger at different pitches. On the web use BAKE, or on the panel OCT+ with REC, to print a playing instrument into a free track. Finish with REC. This records that engine alone.
   On A, B or C, press SEQ (STEPS on the web), turn K2 to choose a pitch and tap the white keys to add notes. Tap a matching note again to remove it. Return HOME for the song.
6. On VOICE press ARP for PHRASES or SEQ for SONG. SELECT moves, K1 chooses a line or rest, K2 sets row count, K3 changes tempo and K4 sets repeats. ALGO names the section. Repeated numbers share a line. Each bar starts a fresh utterance; long lines fade out at the bar line. From SONG, PLAY starts at the selected row; from HOME it starts at the beginning. Tap OCT+ to queue a row. ENV creates a variation. Hold OCT− and press ENV to undo. LFO toggles loop in SONG.
7. GLO (MIX) shows five independent signal traces. PRESETS selects the channel and SEL toggles mute. OCT+ with SEL solos; OCT− with SEL clears solos. REC prints a mono fold of the stereo mix including effect returns. The dry voice is excluded unless you toggle OCT+ with REC (Dry voice on the web). Watch the source label before recording.
8. FX cycles through filter, delay and plate. Hold OCT− (MORE on the web) for the second row on delay or plate. On the plate, SEL freezes or releases the tank. Filter and delay SEL toggle the focused channel's bypass.

## Browse local sources

Press **OCT+ + ARP** (or **Sounds** on Voice in the player). SELECT browses the phrase bank, existing takes, 32 synth voices and populated drum patterns. SEL auditions the selection alongside the song. The highlighted item and the sound you hear can differ. EDIT stars an item; LFO picks a random item within the filter. HOME stops the preview and returns to the previous page.

K1 sets a maximum preview time (0.5–4 seconds), K2 filters including favorites, K3 selects Stop, Loop or Next, and K4 sets the edge fade (35/70/140 ms). Hold OCT− for level, pan, plate send and monitor. REC restarts the selection into a separate take, dry even with monitor off. HOME cancels. SAVE remembers source settings and stars by slot. Projects using these settings require a V12 reader; export backups before changing firmware.

## Build a rhythm section

**DRUMS** has 16 styles: breaks, rock, house, dub, trip hop, ambient, deep house, electronica, jazz, alternative rock, shoegaze, garage, jungle, techno, funk and halftime. Turn K2 for a style and K3 for MAIN, LIFT, BREAK, FILL, INTRO or OUTRO. Either writes all three lanes of the current pattern. K4 changes the kit without changing the steps. Use OCT− + ENV or Ctrl+Z to undo. Euclidean lanes take priority over written steps.

During playback tap **SEQ** on DRUMS (Fill in the player) to play a one-shot turnaround on the last eight steps. A late cue waits until the next bar. Tap again to cancel. A written FILL part repeats wherever its pattern is assigned. REC on DRUMS captures the dry drums; use MIX for effects.

**Synth bank**: On A, B or C, select the engine immediately after STRETCH. ALGO chooses a voice. Hold OCT− (More in the browser) for K1 voice, K2 articulation, K3 voicing and K4 cycle. HIT decays, PAD sustains and LOOP adds a repeating swell. Choose one note or a minor, major or suspended triad. Outside More, K2 sets decay for HIT and rise for PAD or LOOP. Play a new note to hear changed patch settings. SEL starts or stops a manual voice.

While playing, **OCT− + SEL** freezes a short crossfaded window of the synth output. Repeat to thaw. Freeze is a performance state: bake it into a free take before saving if you need that exact sound. A rest or transport stop can end a frozen part. Each of A, B and C plays one pitched voice or fixed chord at a time.

In **STEPS** with the synth bank selected, K3 writes a bass, keys or pad part for each style. K4 changes its voice. Edit the resulting notes with K2 and the white keys. The clock stays at your tempo. Parts, voicings and kit choices follow the four editable pattern slots on each lane. The engine choice and four main knobs belong to the track. Use a variation to keep an existing pattern before loading another.

## Arrange five parts

![Drum fill, four-row arrangement, Voice solo in Mix and live pan modulation](docs/performance.png)

| Call a fill | Queue a row | Solo the voice | Move the pan |
|:---:|:---:|:---:|:---:|
| DRUMS → SEQ during play | SONG → OCT+ | MIX → VOICE → OCT+ + SEL | LFO → SELECT → PAN |

In SONG turn PRESETS to move between VOICE, DRUMS, A, B and C without leaving the arrangement. SELECT moves vertically. K1 assigns a phrase on VOICE or one of four patterns on each of the other lanes. SEL opens that part's editor. EDIT returns to the same cell. ENV makes a variation before editing a shared pattern. Changes latch on a musical boundary.

| In SONG | Result |
|---|---|
| FX | Pause or resume this part on this row |
| OCT− + FX | Pause or resume the whole row, keeping the underlying part choices |
| OCT− + SEQ | Insert a silent bar before the selected row |
| OCT− + K1 | Delay just this entrance by 0–15 sixteenths |
| OCT− + ENV | Undo a change |

Pauses silence dry parts; existing effects can ring out. In the browser these are direct SONG controls. The normal instrument editor edits the original pattern. In the SONG editor, check the selected pattern number first. Active generative runners can take precedence over manual steps.

| View | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| Clip | In | Out | Once / loop / reverse / bounce | Gain |
| Grain | Position | Size in ms | Starts/s | Spread |
| Stretch | 8× / 16× / 32× | Auto / Eco / High | Semitones | Cents |
| Synth or Chime | Tone | Decay / rise | Glide | Gain |
| Synth, more | Voice | Hit / Pad / Loop | Chord | Cycle |
| Synth steps | Tempo | Pitch | Part | Voice |
| Drums | Tempo | Style | Part | Kit |
| Mix | Level | Pan (100 center) | Delay | Plate |
| Delay | Send | Time | Feedback | Tone |
| Delay, more | Stereo / ping | Free / clock / comb | Width | Return |
| Plate | Send | Decay | Damping | Predelay |
| Plate, more | Return | Brightness | Modulation | Delay feed |
| Clip, more | Fine start | Fine end | Fade | Autoplay |
| Grain, more | Scan | Wet mix | Extra gap | Shared rate |
| Morph | A | B | Round trip | Curve |

### Second bank

Turn ALGO backward from SUB for ONDES, or select a sound directly from the browser's synth voice list. These are original oscillator models. `build/Ensemble.mp4` and `build/ensemble.wav` audition one voice every four seconds, without a backing track.

| Reel | Sounds | Playing notes |
|---|---|---|
| 0:00 | DEEP, REESE, FOLD, SLAB | Sub octave, beating saws, phase modulation and saturated bass. Try long slides with K3. |
| 0:16 | HALO, TIDAL, DRONE, DARK | Sustaining pads and moving fifths. K2 controls rise. Try minor or suspended chords. |
| 0:32 | ARP UP, ARP DN | The chord setting chooses the intervals; the cycle changes the pulse rate. The separate ARP sequencer accepts played chords. |
| 0:40 | BOWED, RHODES | Detuned string ensemble and tine-piano model with a decaying hammer transient and tremolo. |
| 0:48 | TAPE STR, TAPE AH, TAPE FL | Mellotron-style string, choir and flute models. K2 adds wear. HIT slows and fades at the end of an eight-second strip. PAD and LOOP circulate continuously. |
| 1:00 | ONDES | Ondes Martenot-inspired lead. K1 changes timbre, K2 vibrato, K3 glide and K4 expression. Try sliding between notes while changing expression. |

### Rebake several tracks

Open **MIX → EDIT** (Sources in the player). The focused strip starts included. Turn SELECT to focus another strip, then press SEL to add or remove it. **IN** marks the sources. K1 chooses an A/B/C destination outside that group; K2 adjusts the focused strip's level. If all three are sources, remove one before recording. REC starts the take, REC again finishes and HOME cancels. An occupied destination requires a second REC to replace it.

The recorded signal combines the selected channels after level, mute/solo, pan and filter, before the shared effects. Normal MIX → REC captures the full mix with returns. The large recording envelope shows the take so far; the narrow ribbon underneath shows the current recording input. The time at right is the remaining capacity.

The device header shows the FM-1 battery in three bars or **USB** on host power. It stays blank until a reading is available. The browser has no FM-1 battery reading.

**SAVE** stores one project locally. In the browser use Projects to export and restore `.rmb` files. Moving the page or clearing site data can make browser saves unavailable. Library settings use V10, second-bank sounds use V11 and source preferences use V12. The newer voices require V13 or V14. Long prints and drones require V15 (RAMBLE 1.3.0 or later). Back up before switching versions.

**OCT+ + SAVE** opens the working project when stopped and unlinked. In the browser choose **Projects → Edit working project**. Focus the target first. SELECT chooses an operation; SEL opens a review with CANCEL selected. Turn right to APPLY and press SEL. HOME cancels. Clear Take keeps settings and notes but removes obsolete slice references. Clear Steps affects the chosen pattern (one drum row or the voice gate on those tracks). Clear Orbit affects all three readers. Reset Track clears one A/B/C instrument including its four patterns. New Song and Load Example replace all unsaved work. Reload Save on the panel restores the journal; use Reload save under Projects on the web. None of these commands overwrites the saved copy.

On the FM-1, wait for **PROJECT SAVED** before powering off. **SAVE WAITING FOR QUIET** means the write is pending; stop playback and let the tails fade. **SAVE INTERRUPTED** means a previous write did not finish. Check the reopened project before saving again. RAMBLE can reuse a partially written bank only if it can verify its contents. **READ ONLY / SAVE BLOCKED** means edits are temporary. Startup never erases a bank. Device backup and recovery still require physical qualification.

## Playing deeper

- **VOICE:** In the editor, ALGORITHM selects the voice, PRESETS moves the cursor and SELECT browses up to nine local suggestions, three at a time. In the browser tap a word or use Alt+1–9. The VOICE trace follows speech alone. OCT+ with EDIT opens the master signal scope. HOME returns.
- **Slices:** turn ALGO on a recorded take. Speech capture marks words and estimated syllables. Choose a cut before entering a step to store that cut with the note. On CLIP hold OCT− for fine boundaries; EDIT while held toggles automatic gain.
- **Sequencing:** OCT− + SEQ cycles EUCLID, ORBIT and GATE. OCT+ + SEL enables the focused mode. ORBIT uses one note phrase with three independently moving readers. Enter notes with the keys, move with SELECT and clear with SEL. On A/B/C, ENV sets the envelope and ARP opens the arpeggiator. SEL clears the chord. Use SEQ in the browser to access these pages.
- **MORPH:** from performance, press LFO. PRESETS selects the channel and SELECT chooses the destination. EDIT captures A; OCT− + EDIT captures B. SEL enables the route. OCT− + SEL holds or releases the position.
- **MIDI:** local clock and USB device mode are the defaults. OCT+ + FX cycles local, USB and TRS clocks. OCT+ + HOME requests a USB role change; read the display before confirming with SEL. A hosted controller requires its own power and takes the connector away from computer audio. Channels 1, 2–4 and 10 address speech, A/B/C and drums respectively. Press both octave buttons for panic. OCT− + REC is the incoming USB audio shortcut in device mode. The device test harness uses simulated inputs.

## Session rehearsal

**Try a handoff.** Open `build/session/index.html`, confirm both players, share the host’s line, make the client Ready and press Play together. When it starts, choose **Answer** on the client. Choose a voice and Plain, Rise, Dive or Pulse. The next eligible vocal turn plays the selected words once with that delivery. The host can answer back. Cancel clears a queued reply. The creator and performer both get credit for an audible answer. The reply never needs a free phrase slot and does not change the local song.

**Band fill** lets any playing client or the host call a turnaround. The host announces a future bar; each instrument plays the last eight steps with its own local kit and style. A second request shares the pending cue. Paused drum lanes stay silent. A vocal break defers the answer. New listeners clear pending replies. Earlier 0.5.x builds use a different session protocol; use matching builds for all seats.

On the panel during linked play, use SELECT for a shared entry, **LFO** to answer or cancel, **K2** for the voice, **K3** for the contour and **ENV** for a band fill. SEL still copies words into a private slot. `build/Handoff.mp4` shows a simulated two-player performance with host audio on the left and guest audio on the right.

`build/session/index.html` runs a host and up to three clients locally with simulated packets. Each keeps its sounds and project. Confirm pairing, then have each client press PLAY to signal readiness. Host PLAY schedules the downbeat. Late clients can request entry on a future bar. The host speaks first and clients alternate replies. All arrangements advance through every bar.

In the experimental board profile, OCT− + GLO opens SESSION. Choose HOST with SELECT and press SEL. Hold OCT+ to reveal the private key to the intended player. On the other unit choose JOIN, select the matching RAMBLE name and press SEL. PLAY rescans the list. K1–K4 set the four characters in the highlighted group. SEL advances, SELECT revisits groups, and SEL on the third group connects. Letter keys also work. Compare the four digits on both panels before both pressing SEL. Client PLAY signals readiness; host PLAY schedules the start. EDIT resets a failed connection; SEL retries.

Host K1 schedules tempo; SEQ requests a vocal break; FX cues the first section named DROP in each local arrangement. Host ARP opens the roster. SELECT chooses a seat, ENV requests removal and SEL confirms. Removal revokes participation at the application level. HOME closes the view; EDIT leaves, with confirmation to end a hosted group. Physical pairing, timing and peer limits are unverified.

During a linked performance **PLAY** stops your transport and finishes a valid take. You stay paired. A stopped guest leaves the vocal rotation. When the host stops, the others can continue locally. Signal readiness again before the next start. Use both octave buttons together for emergency panic, which discards unfinished recording.

Sharing a phrase allows that version and its plays to appear in the session log. A receiving musician can copy it into a free private slot, assign the copy in SONG and share it to credit both the creator and performer. Editing the text or adding another participant requires fresh permission. Unsharing stops future logging; it cannot retract previous entries or another musician's copy. No audio or saved project is sent. See the illustrated guide for the experimental panel workflow.

## Build locally

On Windows, install Python 3.12+, `uv`, Node.js and Git. Run these commands in order from the repository root:

```text
python tools/deps.py
uv run tools/check.py --browser --linked --board
uv run --no-project --with pillow==13.0.0 python -B tools/device.py --session
```

For the browser player, stop after the second command and open `build/player/index.html`. The last command builds the FM-1 package in `build/candidates/`.

<details>
<summary>Optional video exports and emulator checks</summary>

With FFmpeg and FFprobe installed, run `uv run tools/film.py` for the feature tour or add `--trailer` for the one-minute cut. To play the score, import `build/Afterimage.rmb` under **Projects**.

For the follow-along performance, run `uv run tools/screengrab.py`. It combines the native LCD, stereo output and control events with the illustrated FM-1 panel and writes a versioned MP4 in `build/`.

The acoustic tables in `src/tract.h` are built in. To verify their derivation separately, `uv run tools/tract.py` checks the pinned model inputs and regenerates the values in memory. See [model attribution](NOTICES.md) and [license](LICENSES/Flite.txt). Add `--voices` to the emulator’s `--load` command to exercise the three conversational voices over synth chords and a separate three-drone performance.

For virtual boot, audio load and interrupted-save checks, replace `<package>` with the generated `.fwsc` path:

```text
uv run tests/boot.py <package>
uv run tests/boot.py <package> --load
uv run tests/trial_recovery.py --candidate <package>
```

</details>

**Limits:** Eight 64-character phrases, 16 song rows, three mono takes. Live recordings use two seconds of 16-bit audio at 11,025 Hz. Voice prints longer than two seconds switch to companded 8-bit audio. Beyond four seconds the stored sample rate decreases to fit the line, so very long prints lose treble. Up to 36 cuts are marked. Speech reads numbers digit by digit. Stretch is experimental on short clips.

## License

RAMBLE source is available under the [Mozilla Public License 2.0](LICENSE). See [NOTICES.md](NOTICES.md) and [LICENSES](LICENSES/) for third-party credits, license texts and pinned source locations.
