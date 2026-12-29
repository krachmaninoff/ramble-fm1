# RAMBLE

**krachmaninoff · M-VAVE FM-1 · 1.0.0**

Type a sentence. Let a second voice answer it over a beat. Record one word, freeze the vowel and play it from the keys. RAMBLE is a five-track groovebox with offline speech, drums and three independent synth or sample tracks.

![RAMBLE on the M-VAVE FM-1, with a line playing on the VOICE screen](docs/ramble.png)

[**Firmware 1.0.0**](firmware/RAMBLE-1.0.0.fwsc) · [Checksum](firmware/SHA256SUMS) · [Controls PDF](docs/RAMBLE-Cheat-Sheet.pdf) · [Illustrated guide](docs/RAMBLE.pdf) · [Installation and return](#installation-and-return) · [Browser player](#local-player-and-reference) · [Build](#build-locally)

## First sound

**SEL speaks one line. PLAY starts the song.** While typing, PLAY previews your draft without starting the drums. Tap again to stop the preview. If a beat is already running, it keeps going.

![RAMBLE: a one-press voice preview, word suggestions, frozen grain and a 32× stretch](docs/speech.png)

| Hear a line | Finish a word | Freeze a vowel | Stretch a take |
|:---:|:---:|:---:|:---:|
| VOICE → SEL | EDIT → SELECT → SEL | GRAIN → SEL while playing | STRETCH → K1 |

1. **Write a reply.** Turn SELECT to line 02. Press EDIT, type a few letters and accept a suggestion with SEL. Turn PRESETS to try another voice. Press PLAY to hear it, then EDIT to finish.
2. **Catch a word.** On VOICE, press SEL and tap REC while the line speaks. REC finishes early. HOME cancels. The original text stays editable.
3. **Play the recording.** On the new clip, turn ALGORITHM to choose a word or syllable. Play it on the keys. Turn SELECT to GRAIN, start it with SEL, then tap SEL again to freeze the scan.

**Panic:** press both octave buttons together to cut playback and discard an unfinished recording. In the browser, use **Panic**.

## Installation and return

RAMBLE 1.0.0 targets the M-VAVE FM-1 (`FM-1_62873104`). Back up your work using your current firmware's backup method before changing firmware. RAMBLE cannot import other firmwares' projects or samples. Browser exports only back up the browser project.

Download [RAMBLE-1.0.0.fwsc](firmware/RAMBLE-1.0.0.fwsc) and compare its SHA-256 with [SHA256SUMS](firmware/SHA256SUMS). On Windows, use `Get-FileHash .\RAMBLE-1.0.0.fwsc -Algorithm SHA256`. With an existing M-Bootloader, choose the normal firmware update in [M-Flasher](https://github.com/jvitkauskas/m-flasher), never **Flash Bootloader**. Keep power connected until the update finishes. Stop on any model or verification error. To leave RAMBLE, use the included update loader with another compatible package. Switching back does not restore lost data.

The maker confirmed physical installation from stock V15 and custom firmware, operation on an FM-1, USB identity `FM-1_62873104` and successful installation of another firmware afterward. The tested package has SHA-256 `af14ac2a03e4e2e5cba5165f64989b0b5bb6e0f927a3dcae3f33fdfcb19c6ba6`. The two flash-chip profiles were tested separately in emulation.

After fetching the pinned dependencies with `python tools/deps.py`, check a downloaded package offline from the repository root:

```text
node tests/mflasher.mjs firmware/RAMBLE-1.0.0.fwsc --expected-sha256 af14ac2a03e4e2e5cba5165f64989b0b5bb6e0f927a3dcae3f33fdfcb19c6ba6
```

## Local player and reference

After the [linked build](#build-locally), open `build/player/index.html` in Edge or Chrome. The player runs the same C sound engine and 240×240 renderer as the FM-1. Choose **Speak** for a single line or **Play** for the band.

<details>
<summary>Offline files, print references and movies</summary>

| File in `build/` | Use it for |
|---|---|
| `RAMBLE-Cheat-Sheet.pdf` | Three A4 pages: panel controls by mode, quick keys and a 16-screen map |
| `RAMBLE.pdf` | Six illustrated pages: first song, sampling, Session, band, motion and sources |
| `screens/index.html` | 38 captioned screen captures, each linked to its native PNG |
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
2. EDIT opens the text. Use A–Z and space, move with ALGORITHM, delete with OCT−, browse completions with SELECT and accept with SEL. LFO opens a 12-column picker. Turn K1 for a character, K2 for a row, press SEL to insert and LFO to return. SPACE spans the end of row four. EDIT exits. On the web, use the computer keyboard, arrows and Tab or the on-screen keys. Enter previews the text while editing.
3. Use PRESETS for DRUMS. SELECT chooses kick, snare or hat. The 16 white keys toggle steps. K1 sets tempo. K2–K4 choose style, part and kit. HOME returns to VOICE.
4. Press REC while a line is speaking. Press REC again to finish early, or HOME to discard the new recording. On an occupied sampler, a second REC confirms replacement. The editable line and captured audio are separate.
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

**SAVE** stores one project locally. In the browser use Projects to export and restore `.rmb` files. Moving the page or clearing site data can make browser saves unavailable. Library settings use V10, second-bank sounds use V11 and source preferences use V12. Older firmware cannot read these newer formats.

**OCT+ + SAVE** opens the working project when stopped and unlinked. In the browser choose **Projects → Edit working project**. Focus the target first. SELECT chooses an operation; SEL opens a review with CANCEL selected. Turn right to APPLY and press SEL. HOME cancels. Clear Take keeps settings and notes but removes obsolete slice references. Clear Steps affects the chosen pattern (one drum row or the voice gate on those tracks). Clear Orbit affects all three readers. Reset Track clears one A/B/C instrument including its four patterns. New Song and Load Example replace all unsaved work. Reload Save on the panel restores the journal; use Reload save under Projects on the web. None of these commands overwrites the saved copy.

On the FM-1, wait for **PROJECT SAVED** before powering off. **SAVE WAITING FOR QUIET** means the write is pending; stop playback and let the tails fade. **SAVE INTERRUPTED** means a previous write did not finish. Check the reopened project before saving again. RAMBLE can reuse a partially written bank only if it can verify its contents. **READ ONLY / SAVE BLOCKED** means edits are temporary. Startup never erases a bank. Device backup and recovery still require physical qualification.

## Playing deeper

- **VOICE:** In the editor, PRESETS selects the voice, ALGORITHM moves the cursor and SELECT browses up to nine local suggestions, three at a time. In the browser tap a word or use Alt+1–9. The VOICE trace follows speech alone. OCT+ with EDIT opens the master signal scope. HOME returns.
- **Slices:** turn ALGO on a recorded take. Speech capture marks words and estimated syllables. Choose a cut before entering a step to store that cut with the note. On CLIP hold OCT− for fine boundaries; EDIT while held toggles automatic gain.
- **Sequencing:** OCT− + SEQ cycles EUCLID, ORBIT and GATE. OCT+ + SEL enables the focused mode. ORBIT uses one note phrase with three independently moving readers. Enter notes with the keys, move with SELECT and clear with SEL. On A/B/C, ENV sets the envelope and ARP opens the arpeggiator. SEL clears the chord. Use SEQ in the browser to access these pages.
- **MORPH:** from performance, press LFO. PRESETS selects the channel and SELECT chooses the destination. EDIT captures A; OCT− + EDIT captures B. SEL enables the route. OCT− + SEL holds or releases the position.
- **MIDI:** local clock and USB device mode are the defaults. OCT+ + FX cycles local, USB and TRS clocks. OCT+ + HOME requests a USB role change; read the display before confirming with SEL. A hosted controller requires its own power and takes the connector away from computer audio. Channels 1, 2–4 and 10 address speech, A/B/C and drums respectively. Press both octave buttons for panic. OCT− + REC is the incoming USB audio shortcut in device mode. The device test harness uses simulated inputs.

## Session rehearsal

**Try a handoff.** Open `build/session/index.html`, confirm both players, share the host’s line, make the client Ready and press Play together. When it starts, choose **Answer** on the client. Choose a voice and Plain, Rise, Dive or Pulse. The next eligible vocal turn plays the selected words once with that delivery. The host can answer back. Cancel clears a queued reply. The creator and performer both get credit for an audible answer. The reply never needs a free phrase slot and does not change the local song.

**Band fill** lets any playing client or the host call a turnaround. The host announces a future bar; each instrument plays the last eight steps with its own local kit and style. A second request shares the pending cue. Paused drum lanes stay silent. A vocal break defers the answer. New listeners clear pending replies. Earlier 0.5.x builds use a different session protocol; use matching 1.0.0 builds for all seats.

On the panel during linked play, use SELECT for a shared entry, **LFO** to answer or cancel, **K2** for the voice, **K3** for the contour and **ENV** for a band fill. SEL still copies words into a private slot. `build/Handoff.mp4` shows a simulated two-player performance with host audio on the left and guest audio on the right.

`build/session/index.html` runs a host and up to three clients locally with simulated packets. Each keeps its sounds and project. Confirm pairing, then have each client press PLAY to signal readiness. Host PLAY schedules the downbeat. Late clients can request entry on a future bar. The host speaks first and clients alternate replies. All arrangements advance through every bar.

In the experimental board profile, OCT− + GLO opens SESSION. Choose HOST with SELECT and press SEL. Hold OCT+ to reveal the private key to the intended player. On the other unit choose JOIN, select the matching RAMBLE name and press SEL. PLAY rescans the list. K1–K4 set the four characters in the highlighted group. SEL advances, SELECT revisits groups, and SEL on the third group connects. Letter keys also work. Compare the four digits on both panels before both pressing SEL. Client PLAY signals readiness; host PLAY schedules the start. EDIT resets a failed connection; SEL retries.

Host K1 schedules tempo; SEQ requests a vocal break; FX cues the first section named DROP in each local arrangement. Host ARP opens the roster. SELECT chooses a seat, ENV requests removal and SEL confirms. Removal revokes participation at the application level. HOME closes the view; EDIT leaves, with confirmation to end a hosted group. Physical pairing, timing and peer limits are unverified.

During a linked performance **PLAY** stops your transport and finishes a valid take. You stay paired. A stopped guest leaves the vocal rotation. When the host stops, the others can continue locally. Signal readiness again before the next start. Use both octave buttons together for emergency panic, which discards unfinished recording.

Sharing a phrase allows that version and its plays to appear in the session log. A receiving musician can copy it into a free private slot, assign the copy in SONG and share it to credit both the creator and performer. Editing the text or adding another participant requires fresh permission. Unsharing stops future logging; it cannot retract previous entries or another musician's copy. No audio or saved project is sent. See the illustrated guide for the experimental panel workflow.

## Build locally

Use Python 3.12+, `uv`, Node and Git. Run these serially from the root:

```text
python tools/deps.py
uv run tools/check.py --browser --linked --board
python tools/video.py --linked
uv run tools/film.py
uv run tools/film.py --trailer
uv run --no-project --with pillow==13.0.0 python -B tools/device.py --session
uv run tests/boot.py build/candidates/RAMBLE-development-<digest-prefix>.fwsc
uv run tests/boot.py build/candidates/RAMBLE-development-<digest-prefix>.fwsc --load
uv run tests/trial_recovery.py --candidate build/candidates/RAMBLE-development-<digest-prefix>.fwsc
```

`tools/check.py` builds C tests, audio renders, native screenshots and the standalone player. Use `--linked` for both PDFs, screen gallery and Session rehearsal. Run `uv run --no-project --with pillow==13.0.0 python -B tools/guide.py` after the linked build to regenerate print previews. Browser tests use Edge on Windows, Playwright Chromium elsewhere. Omit `--browser` to skip browser automation. Video export requires FFmpeg. `tools/deps.py` downloads pinned board sources. The development builder validates the Windows pi32v2 compiler archive, SDK inputs, loader, flash image and local M-Flasher parser. The emulator test targets Windows. Linux toolchain parity remains open.

### Feature tour

The cheat sheet includes a visual guide to the controls. For local artwork, `uv run --no-project --with pillow==13.0.0 python -B tools/stills.py` uses the generated gallery. Use `--readme` only when intentionally refreshing the two repository illustrations. The Session panels show simulated players.

`uv run tools/film.py --proof` builds a storyboard, thumbnail and captions from the linked captures. Omit `--proof` to encode with FFmpeg and verify duration and chapters with FFprobe. Add `--trailer` for the one-minute cut. Keep the `.rgb`, `.pcm` and `.wav` intermediates until both exports finish. If they have been cleaned up, rerun the linked check first.

**Play the score.** In the offline player, export unsaved work first. Open **Projects → Import file**, select `build/Afterimage.rmb`, confirm and press Play. The 120 BPM song opens with a spoken hook, brings in the bass and keys, then splits the title between two voices. The trailer continues with an instrumental variation across the screen edits.

The longer film opens and closes with the song. Between those passages, hear speech by itself, compare four drum styles, turn a word into a pad and audition synths. The second half covers the three Orbit heads, gating, effects, Morph and a group rebake. MIDI and USB are a control reference over internal playback. Session uses simulated instruments; the full tour places the host on the left and the client on the right. The reload uses a temporary host file. Music over the closing logo is part of the film; the device boots silently.

## Test boundaries

For a local 1.0 trial, run the linked board and browser suite, build with `--session`, then run both emulator modes and `tests/trial_recovery.py --candidate <package>`. Use the printed report in `python -B tools/qualify.py <package> --number 1 --recovery <results.json>` with Pillow installed. This rebuilds from isolated source and records the two-chip interruption tests, native and browser outputs, both PDFs and firmware identity. Verify with `python -B tools/verify_trial.py build/candidates/1.0.0-rc.1 --source <revision> --artifacts <clean-build-output>`.

### Device trial record

Record the exact firmware SHA-256, starting firmware, panel type and flash chip for each unit. Before testing, confirm that the previous installer, a verified backup and a working recovery path are available. Browser exports cover browser projects only. Use disposable projects for physical trials.

1. Check both stock V15 and custom entry paths, USB identity, silent boot, skipped first input and the on-panel pass key. Run a complete first song. Check speech in the full mix, click-free transitions and display response while editing another phrase.
2. Record three takes. Cancel a replacement. Star a source, save, wait for PROJECT SAVED and power-cycle. Check silent recall, the exact recordings, stars and arrangement. Confirm that a working-copy reset followed by Reload Save restores the last save. Record the time taken and any storage warning.
3. Use two units without a router. Confirm the selected host, wrong-key recovery, matching digits and ready/start. Record both outputs separately. Compare the first downbeat, then each minute for 30 minutes at 60, 120 and 180 BPM under five-part load. Log timing offset, drift, clicks, missed or doubled cues, roster RTT and reconnection time. Test alternating speech, consent after edits, answers, fill, break, drop, capture, peer removal, loss, rejoin and solo continuation.
4. Exercise USB device audio in and out, negotiated rates, MIDI transport, TRS input, powered USB host, sustain and disconnects. Check level, monitoring, note releases, role warnings and coexistence with a busy session. Verify exit to the prior installer and restore the backup. Keep failed or unavailable checks open.

`build/Relay.mp4` shows the full opening, typing, speech, capture, granular freeze and stretch. `build/Band.mp4` performs the deep house starter, cues a fill, freezes a chord and rebakes DRUMS + B into A. The recovery test uses disposable virtual flash images. To check a frozen trial against its original source and outputs after a newer build, use `python tools/verify_trial.py <trial-folder> --source <commit> --artifacts <clean-build-output>`.

Eight lines of up to 64 characters, sixteen rows with repeats, four pattern slots per non-voice part, three independent mono takes (two seconds each at 11,025 Hz). The four voice models synthesize English by rules; unfamiliar spellings can sound wrong. Numbers are spoken digit by digit. Grain uses up to eight overlapping windows per track. Stretch is experimental, especially on short trims. Effect returns run at 22,050 Hz. The linked recording is a packet simulation, with one instrument on each side of the stereo file.

Physical installation and exit results are described above. Complete panel and flash variant coverage, preservation of other firmwares' data, USB interoperability, and multi-device radio timing have not been established.

## License

RAMBLE source is available under the [Mozilla Public License 2.0](LICENSE). See [NOTICES.md](NOTICES.md) and [LICENSES](LICENSES/) for third-party credits, license texts and pinned source locations.
