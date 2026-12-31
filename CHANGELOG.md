# Changelog

## 0.1.1 (2026-12-30)

**Windows**
- Fixed: 0.1.0 crashed on Windows when a disc folder was added, when a game was started and when a window closed. The program and its Qt libraries used two different C runtimes; they now share one, and the release build checks it.
- **0.1.0 cannot update itself on Windows** (its updater crashes too): download the 0.1.1 zip by hand.
- Fixed: disc images in folders with accented or non-Latin names could not be opened.
- Fixed: a `.cue` sheet that is not UTF-8 crashed iONemu.
- Fixed: `--help` and `--version` printed nothing in a Windows console.

**Linux**
- Fixed: iONemu could crash when it started or closed on systems with PipeWire. The cause was a bug in Qt 6.10; the AppImage now comes with Qt 6.12.

**Starting games from another program**
- New `--batch` option: iONemu closes when the game stops, as game launchers expect, and does not check for updates. For example `ionemu --batch --fullscreen "disc.cue"`.
- The welcome window no longer opens over a game started from the command line.
- Enter works on every button of the Esc menu, so *Stop* can be reached with the arrow keys alone.

**Damaged discs**
- The dumps of Blue's Room, Dora the Explorer, Batman and Best of Nickelodeon with one to three damaged sectors are recognised by name.
- *Play anyway* is remembered for each disc. Right-click a disc to repair it later.
- A repair that cannot replace anything no longer writes a full copy of the disc.

## 0.1.0 (2026-10-28)

The first release, on the console's 20th anniversary.

**Emulation**
- The SPG220 system-on-chip at register level: the u'nSP CPU, the SPG2xx video unit with the iON's 480i output mode, the 24-channel sound unit, the camera motion block, the save chip. The firmware is reimplemented from the behaviour of the discs; no firmware dump is needed or used.
- All six dumped discs boot and play to completion: Blue's Room, Dora the Explorer, Batman, SpongeBob SquarePants, Danny Phantom and the Best of Nickelodeon sampler.
- Sound is complete, including the ADPCM voice codec of the Nick Jr. titles, matched against real-console recordings.
- Disc images are read directly: `.cue` with `.bin` tracks, `.mdx`, or a loose data track. Discs are identified by SHA-1; unknown dumps still play.
- A damaged dump (read errors in the data sectors) is detected exactly and can be repaired from its own duplicate blocks and from the other discs in the library.

**Launcher (iONemu)**
- A cover grid or list of the library, with a title card rendered from each disc's own intro; your own cover files and downloaded covers replace the cards.
- Webcam input through Qt Multimedia: the games see you and react to movement, as on the console. A camera setup page shows what the console would see, with the detector's own squares and a stand-in outline.
- Without a camera the mouse is the hand, and a customisable stand-in character (Simple or Detailed style, colours, hair) is what the games see; its preview is live, with the console's own motion squares, so the mouse control can be tried before a game.
- Help > iONemu Wiki and Where to Find the Games; an empty library links to the wiki page on where the disc images are preserved.
- Save states (five slots), in-game saves, screenshots, fast-forward, fullscreen, a composite video filter, rebindable keys, a motion overlay.
- An update check against the GitHub releases (daily at start, off in General; Help > Check for Updates), with a PCSX2-style dialog: versions and dates, download size, the notes, and one-click Download and Install on all three platforms (progress bar, then a restart), Skip This Version, Remind Me Later.
- Windows (zip), macOS (universal dmg, macOS 13+) and Linux (AppImage, glibc 2.35+); builds from source anywhere Qt 6.5 runs.
