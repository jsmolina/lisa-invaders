# Space Invaders for Lisa Office System 3.1

Author: JORDI
forked from: phaserjs/examples — Space Invaders

Native C adaptation of the official Phaser Space Invaders example. Reference source and artwork are retained under reference/phaser-space-invaders/. The Phaser runtime is not used by the Lisa version. The original total-function checkout is retained as history.

## Run

Boot Lisa Office System, insert `build/space-invaders-los31.dc42` (`.dc4` on MiSTer), duplicate the `Space Inv.` tool onto writable hard-disk storage, and open it. This is an application disk, not a boot disk. It is installed as tool 207, independent of the earlier ports.

Space, Return or a click starts. The ship fires only on input in the selected mode. Choose Mouse or Keyboard before play. P pauses. File/Print > Save & Put Away closes the window.

## Gameplay and controls

This revision follows the official Phaser Space Invaders example at https://phaser.io/oss/examples/v4.3.0/games/space%20invaders/view/space-invaders and its phaserjs/examples source (reference/phaser-space-invaders/). The earlier total-function adaptation is superseded; its original files remain for history.

Author: JORDI
forked from: phaserjs/examples — Space Invaders

Choose Mouse or Keyboard on the title screen, using the buttons, M/K, or the Game menu. Mouse mode: move horizontally and click to fire. Keyboard mode: hold J/L to move, release to stop, and press/hold Space to fire. Firing requires input, has the source game's 260 ms cooldown and three-bolt limit, and never starts automatically. Space starts; P pauses.

Five rows of eleven invaders use the exact Phaser squid, crab and saucer pixel masks, retained at native pixel resolution without sprite resampling. Four destructible bunkers, accelerating lockstep marching, bottom-of-column enemy fire, a mystery mothership, three lives, tiered scoring and successive waves follow the selected example. Gameplay positions now use the Lisa's native 640×320 pixel space directly; the previous per-coordinate scaling tables and runtime transforms have been removed, with gameplay geometry refit to the display. The monochrome background is solid black. Brief OS game-over cues keep audio costs low. High score lasts for the running session.

The native OS wrapper polls GetKeys for held J/L/Space states; game controls do not depend on key-repeat timing. QuickDraw copies changed row bands. Timing uses the Lisa OS clock, so accelerated CPU modes may accelerate play. Physical Lisa/MiSTer performance remains unverified.

## Build and checks

`python3 tools/build.py` converts PNG assets without third-party Python packages and cross-compiles the native engine. Set CROSS to a GNU m68k-elf toolchain prefix if the default local path differs.

Import workshop/NP-*.TEXT into Lisa Workshop as NP/*.TEXT, plus build/NP-ENGINE.BIN as NP/ENGINE.BIN. Run <NP/MAKE. Extract NP/NP.OBJ and {T207}PHRASE as build/NP.OBJ and build/NP.PHRASE. Use fresh Workshop object files when rebuilding. tools/prepare_dev.py automates import using the adjacent lisa-os-work environment.

`tools/package_disk.py --filesystem-tools PATH --template PATH` creates the application disks using TorZidan/LisaFileSystemTool and a copy of alexthecat123/los_minesweeper's disk template.

The host game tests cover the 55-alien fleet, mode selection, absence of autofire, manual firing, key release, pause, destructible shields, tiered scores, lives, replay and wave progression under address/undefined-behaviour sanitizers. The Musashi test executes the actual 68000 engine and verifies native startup, gameplay, pause and dirty rectangles against the complete framebuffer.


The delivered classic/manual-fire image was saved before native UI checks and was not mounted for those checks. A separate copy passed LisaEm mode selection, held J movement, release-to-stop, Space firing and mouse-click firing. The paused native window matches the full 640×320 engine bitmap with zero differing bytes.

## Renderer optimization and browser keyboard compatibility

The original renderer rebuilt every pixel each frame. The current renderer retains objects and marks old/new bounds in an 8×8 dirty-tile grid. It clears affected tiles to black, redraws active objects that overlap them, then copies only coalesced dirty rectangles to the window. The development build removes the decorative stars, skips inactive objects in the draw pass, and walks bitmap rows with pointer increments. In a matched headless 68000 profile, steady engine frames dropped from a 182,726-cycle median to 169,500 cycles (7.2%); Lisa OS screen-copying is excluded.

The front end at experiments.frontierslab.ai/lisa-emulator immediately releases ordinary letter keys and discards host repeat events. Therefore J/L cannot be held normally there. Its arrow-key path preserves key-down/key-up, so the browser-compatible build adds Left/Right arrows alongside J/L. The Alt+J/L workaround did not work in the user's test. This is separate from CPU rendering cost.

## Earlier download: arrows-v4

Use build/space-invaders-arrows-v4.dc4 (or .dc42). It supersedes fast-v2/v3 and adds held Left/Right arrow polling alongside J/L. The arrow codes match the browser front end. In LisaEm, a single Left down moved x400 to x232; release held x232; a single Right down moved x232 to x394. Pause and a zero-difference full native framebuffer check passed. The downloadable image was saved before these checks; a separate disk copy was mounted.

## Superseded dirty-tile and timer revision (v5)

Do not use build/space-invaders-dirty-timer-v5.dc4 or .dc42: its renderer accidentally omitted the ship, shots, explosions, UFO and transient messages. Use v6 below. This replaces the whole-scene cache with retained draw objects and 8×8 dirty tiles. Static stars, HUD and shields are recomposed only where damage intersects them. Projectile appearance does not invalidate the entire background. Fleet artwork is updated in a small round-robin sweep (five aliens per render) to bound blocking time; visual fleet positions can trail logical positions during that sweep.

The 50 Hz simulation accumulates elapsed Lisa OS clock ticks and consumes at most two updates per render call. If rendering falls more than four clock ticks behind, excess elapsed time is dropped instead of replayed in a large movement burst; under sustained overload, the simulation may therefore run slower than wall time. A zero-tick input event queues the action and does not advance physics. This uses the OS clock, not a private hardware interrupt handler; it cannot correct an emulator clock that itself runs too fast or slowly, and it cannot guarantee 50 rendered frames per second on overloaded hardware.

Native 68000 engine profiling: v4 quiet median ~90,848 cycles, fleet-march peak 2,737,194; v5 median ~164,494, peak 360,990 across the measured gameplay sequence. These figures exclude Lisa OS CopyBits and event processing. Those v5 measurements excluded the missing dynamic artwork and must not be used as evidence of complete-game performance.

Tests include a full per-pixel reference compositor independent of dirty updates, plus native queued-input, eight-step timer batching and existing gameplay tests. These checks compared dirty updates with the submitted scene, but did not check that every required game object was submitted; they therefore missed the missing-ship regression.


## Current download: ship-fix-v6

Use `build/space-invaders-ship-fix-v6.dc4` (MiSTer) or `.dc42`. The immutable versioned images were saved and shared before native UI testing; tests mounted separate disk copies. V6 restores the ship/death image, player and enemy shots, explosions, UFO and pause/end/wave messages to stable retained-object slots. Unused dynamic slots are cleared each render so disappeared objects are erased correctly.

New native 68000 checks require the actual ship artwork at its expected start and moved positions and the player-shot artwork after manual firing. They independently check lit pixels, in addition to the complete compositor and dirty-copy comparisons. Host tests verify movement distance over 50 simulation ticks and the first two full-fleet march intervals.

The v6 image moves the cannon 300 original game pixels/s. The current native-coordinate build uses a fractional movement accumulator for 248 screen pixels/s (the displayed rate of 310 original game pixels/s), while preserving a one-pixel nudge for a very brief key tap. This is simulation-rate matching, not proof of wall-clock synchronization: the OS Time clock and emulator pacing still affect elapsed real time. Fleet timing remains unchanged: the first march occurs after 560 ms (Phaser: 550) and subsequent full wave-one marches take 720 ms (Phaser: 710).

An earlier complete-game v6 profile measured a median 205,033 cycles and peak 512,522 cycles. A later matched headless run of the development renderer measured 182,726 cycles before and 169,500 after the star removal and renderer changes, a 7.2% steady-frame reduction. These engine-only numbers exclude Lisa OS CopyBits and event processing and are not measurements of rendered FPS. The LisaEm paused viewport with a visible cannon matched the engine bitmap with zero byte differences; physical hardware speed is not yet verified.
