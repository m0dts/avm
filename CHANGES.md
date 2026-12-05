# AVM changes

Newest first. Each release adds a section; AVM's Update button shows the
ones newer than the version you have.

## 1.1.9
- PlutoSDR by IP address: "+ Add Pluto IP..." at the bottom of the RX and TX radio lists; added Plutos stay in both lists, with a delete button on their row
- Windows camera: AVM asks the camera for its mode closest to the picture it sends (less CPU than its default, often 1080p); if the camera refuses, its default is used instead, with a warning
- Windows camera: a warning if the camera only offers pictures far bigger than needed (it works, but uses more CPU)
- Camera won't open: the warning now says why (FFmpeg's own reason), lists the cameras Windows has, and suggests the usual fixes (another program using it, Windows' camera privacy setting, a renamed camera)

## 1.1.8
- Windows: SDRplay RSPs now work as RX radios: install SDRplay's API version 3.15 from sdrplay.com (update it if yours is older), then restart AVM. No need to copy sdrplay_api.dll into AVM's folder any more
- KiwiSDR: disconnects by itself after 5 minutes, to save the Kiwi owner's (and its proxy's) bandwidth; start RX again to reconnect
- KiwiSDR: your callsign is shown in the Kiwi's user list (instead of "AVM"), and the channel is freed as soon as RX stops

## 1.1.7
- Raspberry Pi camera (CSI ribbon, e.g. the HQ camera or Camera Module 3) now works as a TX camera: pick "Pi camera 0" in Config, TX media; Pi cam flip there turns the picture over or mirrors it
- TX peak reduce is now on by default (Config, Modes) and uses almost no CPU: the OFDM modes' peaks come down about 2-3 dB, and any AVM receiver decodes it just the same
- A reminder now and then at TX start: the OFDM modes' peaks are far above what a power meter shows, so take care not to overdrive amplifiers
- SH: no more tone at the start of each burst or spike in the middle of the spectrum; the signal is level across its width (works with older versions at either end)
- PTT (Raspberry Pi pin 40, Pluto GPO0) now comes on 1.5 s after the radio starts, so start-up spikes (LimeSDR) never reach an amplifier
- Waterfall ID: fills the signal's width (callsigns up to 8 characters), with smaller gaps before the data
- Config, About: Check for update button
- Audio: no more occasional breaks when the chosen output isn't plugged in (Linux: played through PipeWire properly)
- Windows: Airspy HF+ no longer crashes when the frequency is changed; a crash now leaves a report in the logs folder

## 1.1.6
- Waterfall: tap the RX spectrum to switch to a waterfall (and back); AVM remembers which
- Waterfall ID (Config, Station): "AVM" and your callsign over the mode, painted on anyone's waterfall at TX start (and every 10 minutes if chosen)
- Spectrum: "None" in Spectrum avg now really means no averaging (the receiver averaged over 2 s as well)
- LimeSDR USB below 21 MHz: now works down to 160 m (it used to stop at about 21.5 MHz)
- HPSDR (Hermes-Lite 2, Radioberry): the transmitted spectrum was mirrored -- receivers set to Inverted for it go back to Normal
- TX message now gets through at low rates (SH 10 kHz): room is kept for it in every fragment while it's on
- Callsign: held through signal drops and built up over repeats, until RX restarts or another is received
- KiwiSDR: no peak on the spectrum at start; its info line no longer shifts the RX page's buttons
- Builds on older Linux (FFmpeg 4: Ubuntu 20.04, DragonOS FocalX); the installer says so clearly if FFmpeg is too old

## 1.1.5
- Config pages: the notes are now behind a ? help button (bottom right), on a page that scrolls; the "which mode when" guide moved from About to Modes help
- Frequency keypad: the last 5 frequencies used, one tap to set (TX and RX each their own)
- Band Switch (Config): Portsdown 4's band GPIO lines set from the frequency
- Radio picker on its own row above the frequency, on TX and RX
- Lower video delay: smoother RX catch-up, and an Experimental Low latency switch (VU 250 kHz in 1024-byte fragments)
- Constellation now works on Windows
- Touchscreen: the constellation, the picture chooser and the out-of-range message take taps where they're shown
- Windows: Airspy no longer crashes when stopped
- Buttons: slightly larger text

## 1.1.4
- RX modulation Auto: the receiver finds the far end's modulation by itself (modes A-D, SH and VU); the Mod buttons follow it
- RX spectrum Auto (Config, Receiver): flips between normal and inverted when no header decodes for 8 s
- LimeRFE on its own USB port, so it works with any radio (Pluto, HackRF and others), not only a LimeSDR. Choose TX and RX ports, including J5 for HF and 50-70 MHz; a help button explains the settings
- Codec2 again whenever Opus would get under 6 kbps (audio only or alongside video): it sounds better at those rates
- RX audio: a steady tone no longer wanders in pitch, especially with video on
- Linux: fixes 'sound disconnected' on PulseAudio systems, and on systems where PipeWire runs but doesn't handle sound

## 1.1.3
- Audio only: Opus whenever the link can carry it (SH 10 kHz QPSK now gets Opus at about 4.4 kbps, not Codec2)
- Opus tuned for voice at full encoder quality: clearer speech on the slow links
- Stream TX source: the picture no longer falls behind the sound at low frame rates
- Radioberry / Hermes-Lite 2: TX power control works over the whole TX gain range and changes live while transmitting; the RX gain range is -12 to +48 dB
- Modulation choices limited to those each mode supports
- The window title shows AVM's version

## 1.1.2
- Linux / Raspberry Pi: updates without your password. When sudo needs one, the installer asks once whether AVM may update without it, and adds an admin rule (/etc/sudoers.d/avm) so later updates need no password. Remove it with: sudo rm /etc/sudoers.d/avm
- PTT outputs: Raspberry Pi pin 40 (BCM 21, as Portsdown 4) and, with a Pluto, its GPO0 (as F5OEO's firmware; a G0MJW PTT board). PTT goes high only once RF is out -- after a LimeSDR's calibration tones and start-up spike -- and drops only after RF has stopped
- LimeRFE support: Config, Lime RFE tab. Its band follows the frequency, its mode follows TX and RX; TX port, FM notch and RX attenuation settings
- Stream TX source: send pictures and sound from OBS (or anything else) over SRT or UDP. A break holds the picture and sends silence; TX stops if the stream stays away (Config, TX media)
- TX page: changing modes while transmitting updates the link details at once, shown in orange until applied
- Audio-only links no longer stop and start: the sound rate now fits the fragment
- RX audio: fewer breaks (a deeper hold buffer)
- One entry per Pluto in the radio lists (pluto.local and 192.168.2.1 are the same radio); stopping RX no longer crashes TX on the same Pluto
- Test pattern video works again
- The warning flag turns from red to grey once you've looked at the list, without having to clear it

## 1.1.1
- Mode VU: much cleaner reception -- the outer carriers were losing about 15 dB of MER (now about 28 dB, level across the band). Works with 1.1.0 at the other end, but both ends on 1.1.1 is best
- TX spectrum: no 'shelf' at the edges; the signal rolls off cleanly
- RX spectrum: VU's view no longer shows the DC spike or empty edges; the green tuning band is accurate for SH and VU, and hidden when it would fill the whole view
- Unplugging the radio no longer freezes AVM: TX/RX stop with a message within a few seconds
- Unplugging the microphone stops TX, and unplugging the audio output stops RX, each with a message
- Restarting RX no longer makes a Pluto's transmission stutter
- Raspberry Pi: rebuilding after an update is quicker

## 1.1.0 (C++ test build)
- AVM is now a C++ program: no Python needed. Faster decoding (about twice as fast), quicker start, smaller install
- Updating from 1.0.x: the Update button installs it and carries your settings over (callsign, frequencies, radios, modes, gains); choose the microphone again in Config
- Raspberry Pi / Linux: the installer builds AVM on the machine (about 10 minutes the first time on a Pi 4)
- Windows: one ready-built download, no Python or conda (RTL-SDR not included)
- Web page, recordings, messages, duplex, KiwiSDR and the virtual radio as before
- Config: Motion (Sharp / Smooth: higher frame rate, smaller picture on slow links); RX spectrum and audio output under Receiver; About page
- RX spectrum: green band where a signal is found; span top right; Ref level is Auto only
- Audio: no clicks when the buffer trims or runs out; test tone now 400 Hz; fixed dropouts on SH links (the transmitter's fragment timing)
- Touchscreen: the first tap in a picker, keyboard or message box lands where you touch
- Licence: GPL-3.0

## 1.0.21 (2026-10-21)
- Compatible over the air with 1.0.20: older versions simply don't show the new text messages
- Text messages: the envelope button beside TX sends a short message (up to 80 characters), repeated until you clear or change it, in the space left over in each fragment. Beside RX, the envelope button lights up with a count when messages arrive
- tap it for the list. On a link full with video they can be slow to get through
- The callsign confirms much sooner (often within a couple of fragments), and stays on screen until RX restarts or another station is received
- Mode SH adds 16PSK (about 12 kbit/s in 10 kHz, needs about 8.5 dB MER)
- Changing mode, width or modulation now sets the picture size, frame rate and audio codec to suit the link: Codec2 on links under 16 kbit/s, Opus above, and 10 fps on links wider than 20 kHz
- Mode S: the MER shown now compares directly with SH's (it read about 2 dB high), and an occasional lost frame on a good signal is fixed
- Virtual radio: pick it as the TX and RX radio to test AVM on one machine with no radio hardware
- RX tuning offset steps of 100 Hz on HF, 500 Hz on VHF/UHF and 1 kHz on SAT
- START and STOP buttons respond at once
- Only one copy of AVM can run at a time
- Windows: CPU display works, and microphones with symbols in their names (e.g. Intel(R)) now open
- The error list shows one plain line per problem
- Installer: shows what it will install, where and roughly how big before asking, shows progress, and saves a log (~/avm_install.log)

## 1.0.20 (2026-10-20)
- Compatible over the air with 1.0.19 in modes A-D and VU
- the new modes S and SH need 1.0.20 at both ends
- Mode type in Config: HF (modes A-D and SH), VHF/UHF (VU) or SAT (S) -- the TX and RX pages offer only that type's modes, widths and modulations
- New mode SH for HF: a single-carrier signal, 10/20/40 kHz, QPSK or 8PSK. About 8 kbit/s in 10 kHz with 8PSK, and decodes at lower signal levels than mode A 16QAM
- New mode S for satellite and other steady paths: single carrier, 10/20/40 kHz, QPSK or 8PSK
- Experimental settings in Config, off by default: TX peak reduce, duplex, and new TX predistortion (DPD) to reduce an amplifier's splatter, adjusted in its own popup
- Received audio plays at full volume on the output device (use your own volume control)
- audio devices plugged in later (e.g. a BH001A) now show up
- KiwiSDR: recently used servers remembered, the server's name shown, and the spectrum no longer garbled in narrow modes
- Image file as a TX source
- Fixes: a gap between transmitted fragments, PlutoSDR TX phase jumps between buffers, PlutoSDR not always released on TX stop

## 1.0.19 (2026-10-17)
- Compatible over the air with 1.0.18 except video: the video format is new, so both ends need 1.0.19 for pictures (audio and data still work with 1.0.18)
- Better video at low bitrates (about 2-3.5 dB at 5 kbps on camera video), with motion compensation, and a B/W option in Config
- Much faster start: TX and RX are loaded in advance and a PlutoSDR is opened ready -- RX now starts in under a second (was 5-6 s). Coloured blocks in the video area show start-up progress
- Lower CPU on the Raspberry Pi: the transmitter is about 3x faster, and video encoding and decoding are lighter
- Cleaner transmitted spectrum: the shelf or 'tone' either side of the signal is gone (about 40 dB lower)
- RX automatic frequency control: a signal several kHz off tune now pulls in and decodes normally (most useful in VU). The CFO shown is the full offset
- RX status shows measured/required MER -- required is the plain-noise threshold for your mode, width and modulation
- Tap the RX status line for a live constellation display
- Spectrum: smoother (no spikes from preambles), auto scale in 1/2/4/5 dB per division with the noise near the bottom, and no accidental scrolling on the touchscreen
- ANAN-10/100 (openHPSDR) as a receive radio -- experimental
- Fixes: log noise on every TX restart, band-edge guides now the same colour, a spur on the VU 80 kHz spectrum

## 1.0.18 (2026-10-13)
- Compatible over the air with 1.0.17, except the new 32QAM (both ends need 1.0.18 to use it)
- New 32QAM modulation: about 20% more throughput than 16QAM for about 2 dB more signal. Tested on air at 10 kHz -- higher bandwidths untested at 32QAM
- New 10 kHz width, with 1 and 2 fps video and a 128x80 resolution: video works even in QPSK at 10 kHz
- KiwiSDR as a receive radio: set its address under Config, KiwiSDR, then pick KiwiSDR as the RX radio (10 kHz, modes A-D)
- Better HF reception in modes A, B and C: a new channel estimate copes far better with multipath and frequency-selective fading (receiver only, works with any transmitter)
- TX peak reduction (Config, TX peak reduce): 2-4 dB more effective power from the same amplifier peak, decodable by any AVM receiver
- RX spectrum Normal/Inverted option (Config) for receive paths that mirror the spectrum
- At low frame rates the first picture now appears within a few seconds (was up to 25 s at 1 fps)
- Radio problems now go to the errors list, whose button turns red when it has something
- TX/RX refuse to start on a frequency outside the radio's range
- Spectrum: auto level follows the true peak, wider level range, averaging None option, and the averaging choice now sticks
- Lock lamps react faster
- Fixes: Opus warning shown while using Codec2, false video warning at 1 fps, error pop-up when stopping TX, LimeSDR calibration pop-ups at HF
- Config page: newer settings moved to the right-hand column

## 1.0.17 (2026-10-11)
- NOT compatible with earlier versions over the air: update both ends
- All modes: fragment header scrambled -- fixes spectral leakage either side of mode A (worst at 160/250 kHz) and its header decode failures
- VU: the centre carrier is now used too (slightly higher bitrate)
- Decoder no longer holds up other work on the Pi (smoother TX/RX, fewer gaps)
- Smaller gaps between transmitted fragments
- Header lamp now only judges headers (no longer turns orange when fragments are lost as the signal improves)
- USB audio devices that don't support 48 kHz now play at their own rate
- GUI no longer freezes after a very large fragment loss
- Quicker first start (codec and modem warm-up)

## 1.0.16 (2026-10-10)
- 16QAM and VU 80/160 kHz: receiver found each frame's start on the first try again (since 1.0.1 most fragments were decoded twice) -- about half the RX CPU, no more breaks at 16QAM 160
- TX timing now matches each fragment's real air time (the framer ran 1.6% fast and the transmitter dropped the excess)
- groundwork for same-channel duplex (TDD), off by default

## 1.0.15 (2026-10-10)
- 16QAM video fixed: video frames bigger than a fragment are now spread over the following fragments instead of sent all at once, which made the transmitter drop most of the stream

## 1.0.14 (2026-10-10)
- SDRplay: fixed RX not starting (RSPduo 'no match')
- README: supported hardware tables and SDRplay install steps

## 1.0.13 (2026-10-10)
- SDRplay RSPduo listed once (it showed once per mode) and used in single-tuner mode
- CPU figure turns orange-red above 90%
- narrower warning button

## 1.0.12 (2026-10-10)
- Radio list opens at once and searches in the background
- SDRplay RSPs supported as RX radios (installer offers SDRplay's API from a USB drive or Downloads)
- update notes in a scrolling full-width window
- on a Pi the update's installer runs inside AVM (full screen, no terminal or on-screen keyboard) and AVM restarts by itself
- installer says when it's checking for updates

## 1.0.11 (2026-10-10)
- Radio list: a Pluto found at a numeric address (e.g. 192.168.2.1) is listed once, without its duplicate USB and pluto.local entries

## 1.0.10 (2026-10-10)
- Radio list: Refresh button to search again
- pop-up lists and keypad sit below the tabs instead of over them
- option buttons wide enough for their labels (Auto was cut off)

## 1.0.9 (2026-10-10)
- Screen rotation removed from AVM and the installer: set the display up in the system instead

## 1.0.8 (2026-10-10)
- Installer: a package source's signing-key warning (e.g. Raspberry Pi's new key) shown as a plain note, not apt's error text

## 1.0.7 (2026-10-10)
- Airspy R2/Mini and Airspy HF+ supported as RX radios

## 1.0.6 (2026-10-10)
- LibreSDR support: Pluto-firmware radios found at 192.168.2.1 or 192.168.1.10 (Ethernet), whichever answers
- AVM logo colours (A red, V green, M blue)

## 1.0.5 (2026-10-08)
- Audio only: Opus up to 48 kbps (was 16)
- TX says AUDIO ONLY instead of NO VIDEO when that's the Content setting
- TX warns when audio only leaves most of the link unused (a narrower kHz reaches further)

## 1.0.4 (2026-10-08)
- New Config tab: radios, camera, mic, audio out, content (auto/audio only/video only), callsign, spectrum averaging
- RX Header and Frame lock lamps (green/orange/red over 2 s) replace % ok
- spectrum averaging applies live
- settings saved to disk as you go

## 1.0.3 (2026-10-07)
- RX tuning indicator also follows automatic width changes (e.g. switching to VU)
- README: experimental release, designed for HF and unstable paths, screenshots fixed

## 1.0.2 (2026-10-07)
- Update check compares version numbers (no GitHub API, never offers an older version) and shows what's new
- CHANGES.md lists each release

## 1.0.1 (2026-10-07)
- Version numbering: 1.0.x, shown in the title bar; Update shows the new version and what changed
- RX spectrum tuning indicator: signal width and frequency pull-in zones
- RX frequency offset (+-100 kHz, 1 kHz steps, live), applied from start-up
- Mode VU: longer preamble, weak signals found ~1 dB better at 80 kHz (both ends need this version for VU)
- Radio list shows a Pluto as USB or IP; radio checked before TX/RX start
- Windows: no console windows; installer uses an ffmpeg with Codec2 and installs to your user folder
