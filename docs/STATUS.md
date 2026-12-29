# Status

Updated at the end of every session. Only record what a build actually did.

## Current state (2026-10-21)

| Area | State |
|---|---|
| Repository | scaffolded from SSARecomp: build, app, portal (emulated, USB, hybrid), portal / player / settings menus, input scripts and test tools; none of its game hooks or file readers |
| Game data | disc extracted into `rom/` (988 files), `default.xex` hash pinned |
| SDK | our fork `tsapZ/rexglue-sdk`, branch `skylanders`, shared with SwapForceRecomp and SSARecomp |
| Codegen | works: 188 files; four jump tables needed their real size (config/default.toml) |
| Boot | to the title screen ("Press A to begin") in about 15 s, logo movies skipped |
| Menus | autosave notice, Choose Play (Story, Battle Mode, Settings), game slots, difficulty |
| In-game | new game: the in-engine intro with Eon's voice plays through, the portal prompt, Chapter 1 with the HUD |
| Portal | emulated portal: Scarlet Ninjini placed at the prompt, her portal sequence, then play |
| Portal menu | opens by itself at "Please put a Skylander", closes when a figure is on; the portal check opens on "too many Skylanders"; nothing in the pause menu. Every Skylander, sidekick and magic item shows the game's collection portrait, the element filters the game's symbols; magic items have the game's names; the details view shows each Skylander's upgrades as the game's upgrade screen does (names, descriptions, prices, pictures) |
| Languages | English, German, French, Spanish (Spain and Latin America), Italian: menus and subtitles checked; German, Italian and Spain's Spanish through a region hook |
| Frame rate | 30 FPS by default as on the console; `frame_rate_limit` (F4 > Bildrate) gives 60.0 and 143.9 FPS on the title screen, 96-97 FPS in the first level with 144 (scale 2); walking speed and the intro's pace unchanged |
| Audio | works; the game mixes real 5.1: voices on the center, bass effects on the LFE, the rear channels in use (measured 2026-10-20 with a temporary per-channel peak log of the guest's 6-channel render frames). With Windows' output device set to 5.1 the SDK passes the six channels through, otherwise it folds them to stereo |

## 2026-10-20: session log

- **Own repository** (the owner's call: every game done by us, each playable on its own and later
  through the hub). TheBiemGamer's GiantsRecomp (MIT) is read for reference and credited; nothing
  of it is copied without checking it against this executable.
- **Scaffold:** SSARecomp's tracked files, renamed; its Spyro's Adventure-specific parts left out.
- **Disc:** Alchemy engine like Swap Force, archives in an older IGA version:
  docs/game/giants.md. TheBiemGamer's GiantsRecomp pins the same `default.xex`, so his
  addresses apply; each is checked here before use.
- **Codegen and build:** worked at the first try (188 files). The first boot ended with
  0xC000001D right after the Activision logo: the generated switches of four jump tables in the
  Bink bit-stream decoder trapped (codegen saw 4, 8, 4 and 8 entries). Guest memory shows 11 code
  addresses in each (input script `dump`); with those in `config/default.toml` (also TheBiemGamer's
  finding) the game reaches its title screen.
- **Intro skip** (`skip_intro`, on; `skip_opening_movie`, off): his BinkOpen hook address
  (0x82153DB0) checked in the generated code (the "KB2e" compare after the header read into
  r1+96), the logos' header values checked against the disc; the opening movie is `FMV01.mov`.
- **Menus and the first level:** title, autosave notice, Choose Play, game slot, difficulty; with
  the opening movie skipped the in-engine intro plays through with Eon's narration (so the XMA
  fix carries over), then "Player 1: Please put a Skylander on the Portal of Power". Scarlet
  Ninjini placed on the emulated portal (`place`, a copy) came in with her portal sequence and
  Chapter 1 "Time of the Giants" started with her HUD. No further codegen fixes were needed so
  far.
- **Languages:** the disc is the North American one: English, French, Spanish (title screen
  under each setting); German and Italian came out English at first.
- **German and Italian after all.** The archives carry twelve language packs (GERMAN.pak,
  ITALIAN.pak, ... in global.bld and every character archive) and voice files in the same
  languages (`.../german/vo_*.wav`, Eon's narration and hints too). The game picks its language
  set by console region (`sub_8217F2D8`, the tfbXenonApplication setup): XGetGameRegion 0x201 or
  0x2FE-0x2FF gives the European set, anything else (the SDK returns 0xFFFF) the North American
  one, and a language outside the set becomes English. A midasm hook right after that call
  (`src/hooks/language_region_hook.cpp`, 0x8217F350) reports 0x2FE when German or Italian is
  chosen. Checked: title, autosave notice, Choose Play and the game slots in German, Choose Play
  in Italian, the first level's subtitles ("Eon: Doch die eiserne Herrschaft der Arkeyaner...")
  and the prompt ("Spieler 1: Bitte setze einen Skylander auf das Magische Portal.") in German;
  English and Spanish unchanged. Whether the voices are German is for a listen (the files are
  there). The language choice is back to five, "auto" included.
- **Spain's Spanish (#31).** Spanish came out Latin American: the archives have two Spanish sets,
  SPANISH.pak with `spanish/vo_*` (Spain, the European set's Spanish) and HISPANIC.pak with
  `hispanic/vo_*` (Latin America, the North American set's), and without the region hook the game
  takes the North American set. The hook now reports the European region for Spanish too;
  "Español (Latinoamérica)" (`language = spanish_latam`) keeps the Latin American set, and
  "auto" picks it on a Latin American Spanish Windows.
- **Frame rate.** The game measured 30.0 FPS on the title and in the first level. Its D3D swap
  queue (`sub_823D9758`, the same 107 instructions as Swap Force's `sub_82F5C258`) already gets
  presentation interval 1 (swap word 0x100, logged by a test hook), so unlike Swap Force no hook
  is needed: the 30 FPS are the SDK's emulated vblank, which runs at 30 Hz without
  `frame_rate_limit` and at the limit's rate with one. Measured: 60.0 FPS with 60, 143.9 with
  144 and 180 with 200 on the title screen; 60.0 and 96-97 in the first level (scale 2). Game
  speed: holding forward for 2 s in the first level ends at the same spot at 30 and 144 FPS, and
  the intro's subtitles keep their pace (screenshots every 4 s); only the loading screen before it
  finishes about 4 s sooner at 144 FPS. The setting is `frame_rate_limit` on F4 > Bildrate,
  0 (30 FPS) by default.
  Three minutes of scripted play in the first level at 144 (walking in every direction,
  attacks, jumps): a steady 103-108 FPS, coins and the tutorial prompts work, no errors.
- **Menus and saves, scripted:** the pause menu's Chapter Select ("1: Zeit der Riesen"),
  Objectives, Collections and Settings open and close; Continue on save slot 1 ("Skylander: 3")
  loads, back at Chapter 1's start at 0 %. Battle Mode asks for a controller per player; the
  input script is one controller, so it waits for a test with two pads.
- **The game's pictures in the portal menu** (`src/game/toy_portraits.cpp`). The archives are
  IGA version 8 (little-endian; `src/game/alchemy/iga8_archive.h`), the scenes in them IGZ
  version 6 (`src/game/alchemy/igz6_file.h`: numbered fixup records instead of fourccs, pointers
  with the pool in the top byte, igImage2 with its name at +0x08). Each Skylander's scene archive
  `character/NNN_<model>[_<deco>].bld` (NNN = its figure id) holds the collection screen's
  portraits, 256x256 DXT5: plain, `_series2`, `lightcore`, and the Legendary / alternate deco
  models in archives of their own. Indexed over every character archive with a Python prototype
  first; the menu picks by the catalog variant (Series 2, LightCore, alternate deco 3 =
  Legendary, other alternate decos = `_Alt` / `_Red`), and Spyro's Adventure's own variant ids
  (4xx Legendary, 28 Dark Spyro). 100 portraits from 69 archives load in 0.6 s on a background
  thread, decoding only the archive blocks the portraits and the scene's tables are in. Checked
  in the menu: Double Trouble, Royal Double Trouble, Scarlet Ninjini, Ninjini, Chop Chop, Spyro
  (Series 1 and 2), Voodood, Wrecking Ball (Series 1 and 2), Pop Fizz. The element symbols come
  from `CardGame_Streaming.bld`. Sidekicks and magic items have no portrait in their own scenes,
  but the collection screen's scene (`misc/UI_Collection_Champions.bld`) has all 24 by name:
  "<Skylander>_sidekick" (sidekick id = 500 + the Skylander's id, Giants' four from a table) and
  "magicitem_<name>" (a table by id; the golden Dragonfire Cannon has its own). Checked in the
  menu: Mini Jini and all twelve Spyro's Adventure items. The character scenes also name the
  upgrade pose pictures (`Cynder_Up1.png` ...), which sit as separate textures in the character's
  `.arc`: material for a details view later.
- **The game's names for magic items and adventure packs** (`src/game/game_text.cpp`), in the
  language the game runs in. A scene's StringInfo objects name its text keys; the archive's
  language pack (`GERMAN.pak`, ..., IGZ 6 with a LanguagePackInfo) holds the texts as UTF-16BE in
  the same order (checked on global.bld: 908 keys, 908 texts). Each item archive's first
  `..._String` text is its name; in the menu, German: "Ambossregen", "Düstergruft",
  "Drachenfeuer-Kanone", "Skorpion-Schläger" and the rest. The golden Dragonfire Cannon, the
  Platinum Treasure Chest and the sidekicks keep the catalog's names (the game calls Barkley
  "TreeRexling"). The character scenes have each Skylander's upgrades in the same way
  (`032_Name(00)` "Cynder-Flug" ... `(11)` the Wow Pow, `032_Upgrade_PathA` with descriptions).
- **Upgrades in the details view** (`src/game/toy_upgrades.cpp`), like Swap Force's. The texts
  come from each Skylander's scene, whose keys are spelled by hand in many ways (counted over all
  48: `UpgradePath1Name`, `Upgrade_PathA`, `UpgradeBranch_Left`, `Action1PowerName`,
  `PrimaryAttackName`, ...); the layout is always 00-03 basic, 04-06 first path, 07-09 second
  path, 10 Soul Gem, 11 Wow Pow (Spyro's Adventure's Skylanders only, shown for Series 2). The
  prices are the global scene's `UpgradeCost_(01)` ... `(09)`: 500, 700, 900, 1200; 1700, 2200,
  3000; 4000; 5000. The bits follow the game's `pp_Flags1_UpgradeBits` field list, the same as
  Swap Force's. The pictures are the 512x360 upgrade poses in the character's `.arc`, stored upside
  down, read when the view first shows them. The texts' button glyphs `[` `]` `{` become X, Y, B.
  The card game's element symbols are model textures too and were upside down in the menu
  (seen by the owner): both are turned now; the collection portraits are UI sprites and come
  the right way up.
- **Hats in the details view** (`src/game/toy_hats.cpp`): the hat number a figure stores is the
  game's kTfbSpyroTag_Hat_* (Swap Force's executable has the enum), and Giants' own data follows
  it with number - 1: the store archives `misc/StoreItem_Hat_NNN.bld` (icon, bonuses as text)
  and the global scene's `HatName(kk)` (all 37 names of Spyro's Adventure's hats checked against
  the enum, German and English). 96 names and 52 hats with picture and bonuses load in the
  background. Checked with a test copy of Chop Chop given hat 1: "Kampfhut", the army helmet,
  "+15 Elementarkraft".
  Checked in the menu: Double Trouble ("Kanalisierer" / "Beschwörer", "Erweiterter
  Geisterstrahl", 1700 Gold) and Scarlet Ninjini ("Schwerter der Macht" / "Alte Dschinn-Magie",
  "Wunschklingen-Kombos: Drücke X, X, HALTE Y für Klingenschwung"). Not yet seen with a figure
  that has upgrades bought (the test copies have none).
- **Portal menu by itself at the prompt** (`src/game/portal_prompt_watch.cpp`). Giants has no
  CMagicMoment (Swap Force) and no prompt object like Spyro's Adventure: its portal screens are a
  game script, the "Portal Control" state machine. The text "Please put a Skylander" is read
  once into a widget, so a read watch on it found only the text loader. Guest memory snapshots
  (new input script command `save`) at the prompt, in play, in the pause menu, in a cutscene and
  on the title, in two runs, showed that the script heap is laid out the same every time, and that
  two named script variables change exactly with the prompt: "portal error string" (0, or the
  text key on screen, `203_PortalError_TagTypeNotOnPortal`) and the state machine's "current
  state name" (`Portal Control - Portal - 0 - Idle P1 Only` at the prompt). The application's
  pause stack (tfbXenonApplication) changes for the pause menu too, so it can't tell them apart.
  The watch finds both variables by class and name, then polls them. Checked by script: the menu
  opens at the first prompt and again after the figure was taken off, closes when Ninjini is
  placed; a second Skylander gives `102_PortalError_TooManyMinions` and the portal check; the
  pause menu, the title and the autosave notice open nothing. Player 2 (input script `player 2`,
  Start, A) gets the prompt with the state `... Idle P2 Only`, and the menu opens for player 2;
  Stealth Elf placed comes in as player 2 next to Ninjini, and taking him off asks player 2
  again.
- **Input script:** `save` (guest memory to a file, for snapshot comparisons), `remove <slot>`,
  and addresses as `hit<n>` (a hit of the last scan) or `*<addr>` (through a pointer), for data
  whose heap address changes from run to run.
- **Repository brought to SwapForceRecomp's level:** GitHub milestones per phase and an issue
  for every step, done ones closed with their result, the open ones as the plan; a play test
  issue for the owner; docs/roadmap.md with issue numbers, docs/README.md, docs/portal.md and
  docs/menus.md; the README's status table.
- **Saves survive a crash in the middle of saving** (SDK fork `fix/save-commit-on-close`, found in
  SwapForceRecomp, where a crash while saving left an empty save): the game saves by recreating its
  package (`Save_Slot_1` and `Save_Header`: create, write, close within 0.1 s), and the old one now waits in
  `<user data>/save-backup/pending/` until the new one is closed, then stays in
  `save-backup/previous/`; a start after a crash in between puts it back. Checked on a test copy:
  both saves log "saving ... anew" and "saved".
- **No crash when B closes the portal menu's "real portal is active" message** (portal fork
  8f56b05, found in SwapForceRecomp with the USB portal).
- **Crash report in the log** (`src/dev/write_watch.cpp`, `InstallCrashReport`, from
  SwapForceRecomp): a real crash logs the guest call chain and registers ("Crash: ...").
- **No speed-up above 120 FPS** (#22). The Cemu packs for the Wii U version patch a clamp against
  a "speed-up above 120 FPS". The game clock here (`sub_822F18D8`, once per frame) has such a
  clamp, a minimum time step at +0x10 of the clock, but its minimum is 0 in this executable, so it
  never raises a step. Measured with a new midasm hook at its compare (`src/hooks/game_clock_hook.cpp`,
  developer setting `game_clock_log`: game time against real time every 5 s): speed 1.000 at
  230-240 FPS (resolution scale 1, title and level start) and at 125-130 FPS in play. The hook
  changes nothing and stays as the measuring tool.
- **SDK: vertex data the CPU rewrites in place is uploaded again** (fork `fix/vertex-buffer-cpu-writes`,
  found in SwapForceRecomp, where the second logo movie drew with the first one's texture
  coordinates), and **a rebuilt GPU plugin is copied next to the exe** without a relink (fork
  `fix/stage-gpu-plugin`). Checked: boot with the logo movies, no errors. New RenderDoc script
  `tools/renderdoc/vsout.py` (vertex shader outputs per vertex).

## 2026-10-21: session log (night)

- **Player menu with two players** (portal library, #56 in SwapForceRecomp): Player 1, Player 2
  and "Not playing" (guest users 2 and 3, e.g. a third controller) instead of four player columns;
  left / right moves a controller through the three. Checked by script.
- **Controls page for every device** (#55 / #29): the game's own Xbox 360 controller picture stays
  for Xbox pads; any other pad (PlayStation, Nintendo, a generic one like the Logitech Dual Action),
  and a game without a picture of its own, gets a drawn controller in its layout and with its
  button names. Used with the keyboard (F4, or a key pressed in the menu) the page shows a keyboard
  (QWERTZ in German): a button setting marks its key (F6, F5, F9, F4), the overview every menu key
  and the keys of the keyboard's controller emulation (`keybind_*`) with the button each one
  stands for ("Laufen" on WASD, "A" on Space). Checked by script on both views.
- **Achievements like on the Xbox 360** (#59): an unlocked one pops up in the bottom middle (the
  round icon opens into a dark bar, "Erfolg freigeschaltet", "25G - name", no sound), and the list
  opens with F7 or from F4 > Spiel > Erfolge with a controller (unlocked first with the date,
  totals; up / down, LB / RB, B). Both replace the SDK's own.
- **English checked** (title, portal menu, details, settings) with `--language=english`.
- **Portraits the right way up** (the owner saw them upside down): every collection
  portrait (Skylanders, sidekicks, magic items) is stored upside down like the element symbols;
  flipped when read. The hat icons, UI sprites, were right.
- **Hat bonuses with their symbol** (#58 in SwapForceRecomp): the stats screen's pictures
  (character/UI_StatsScreen_Extra.bld), matched to each bonus by the same text in ENGLISH.pak.
- **The game's gold symbol** (#57 there): the stats screen's coin with the Skylanders S
  (permanent/global.bld `.../ui_main/sprites/stats/coin.png`).
- **Ultrawide** (#19; src/hooks/ultrawide_hook.cpp, `ultrawide_fov`, on): a window wider than 16:9
  (`resolution`) shows more to the sides instead of black bars, as in SwapForceRecomp. The
  perspective builder (sub_822D0240) found by Swap Force's instructions in a dump of this game's
  code (42 of its first 48 the same); its four callers probed in the first level: 0x82198530 every
  frame with the camera's FOV, 0x82198580 every frame 40 degrees wider (presumably culling),
  0x82199988 / 0x821999B0 every third frame. All four get the wider aspect and FOV (the vertical
  FOV kept), so nothing the wider view shows is culled; the app turns the letterbox off. Checked
  by script in a 2560x1080 window: Chop Chop in his proportions, more of the level at both sides
  (the nest on the left, the cliff on the right), nothing missing at the edges; the HUD stretched.
- **The game's fonts in the portal menu** (src/game/game_fonts.cpp, #24): the titles in the UI's
  display font "contemp" (permanent/global.bld, size 85), the text in the plain "simple"
  (permanent/bootstrap.bld, size 45), both igBitmapFont in IGZ version 6 with the later games'
  layout; their pages are DXT5 with the coverage in the alpha. 177 glyphs each, German's umlauts
  and ß among them; Segoe UI fills in the rest. Read in 240 ms at start. Checked by script: the
  portal menu's title in the same letters as the game's "Spieler 1:" behind it, names, tabs,
  hints and the hat's "Generalsmütze" in the text font.
- **The HUD at the window's edges** (`ultrawide_hud`, on, with ultrawide): the owner found the
  stretched HUD squashed. The UI is laid out on a screen object of 1280 x 720 that the UI camera
  also takes its orthographic projection from; the hook gives it the window's width at the UI's
  height (1707 for 21:9), so the game lays its UI out to the window's edges and the projection
  keeps its proportions (approach from TheBiemGamer's GiantsRecomp, read, not copied). Checked by
  script in a 2560x1080 window: the portal prompt, the HUD (Ninjini's round portrait at the left
  edge) and the pause menu in their own proportions.
- **Movies on ultrawide** (2026-10-21): the logo movies and the opening movie are 16:9 Bink
  movies; while one plays the presenter shows it with black bars at the sides instead of
  stretched (present_use_actual_aspect off and present_letterbox on for that time, not saved).
  Start: BinkOpen's header hook; end: a hook at the start of BinkClose (sub_82155B08, called only
  from the game's movie close). Checked by script in a 2560x1080 window with skip_intro off: the
  logos 16:9 in the middle, the screen after them fills the window again.
- **A figure's arrival on ultrawide** (2026-11-29): when a figure comes onto the portal, Giants
  shows it on a stage built for 16:9; wider, its walls ended short of the window's sides with the
  sky behind them. The stage's camera (sub_8219F8A8) takes its aspect and distance from the UI
  screen object's width every frame, which the HUD hook had made 1707. While the portal script is
  in a figure sequence (portal_prompt_watch: "Portal Control - Portal ..." and "- Magic Moment
  ...", whose screens all show the stage), the camera, the UI and that width keep the console's
  16:9 and the presenter shows bars at the sides, as for the movies; from "World Entry" on the
  picture fills the window again. The width is set by the switch itself: the UI camera's set-up,
  where the HUD hook writes it, doesn't run while those screens show. Found with a run at
  `--ultrawide_hud=false` (the stage filled the 16:9) and pictures every 0.4 s against the
  states. The horned head at the top left during an arrival is the game's save icon (it saves the
  new figure), shown at 16:9 too.

## 2026-10-22: session log (night)

- **Portal library** (83cc22e, 141d32e): the later games' cards say "Fahrzeug", "Sensei", "Falle" and "Serie 2" in the German menu; a plain hat symbol where a game has no hat picture.
- **New issues** for options the other games have: #25 the native 3D scene (its size is neither data nor Spyro's Adventure's constants here; needs a RenderDoc capture), #26 the game's FXAA at the internal resolution, #27 bloom and motion blur strength, #28 the game's controller picture.
- **Giants decompiled** (new private repository tsapZ/GiantsDecomp): readable C++ for some of this
  game's functions, built in only when the CMake cache variable `GIANTS_DECOMP_DIR` points at a
  checkout of it (off by default); each replaces the recompiled function and is checked against it
  with `--decomp_verify=true`. First one: the figure data CRC (sub_82201FD8), "matches the original
  (16777216 inputs)"; a run with it in to the title, then the build set back to without.

## 2026-10-22: later the same night

- **The controls page shows the game's controller picture** (item/UI_Options_Item.arc's controls_360.png; the red callout lines filled in straight across, the red the DXT blocks mixed into the edges turned grey), #28 closed.
- **Both fonts' button symbols left out** ("<" A, ">" B, "]" X, "}" Y, the sticks, Back, Start, the d-pad): the menus drew them as dots where the text has "<" or ">".
- **Native 3D picture** (src/hooks/scene_size_hook.cpp, F4 > Grafik, experimental, off): the scene's target is made in code at the screen's size but at most 1000x600 (sub_821939E0, and the helpers sub_8218ED90 / sub_8218EDD8 for what follows the scene); found with a RenderDoc capture, checked with another: the scene drawn and resolved at 1264x704. #25 closed. #26 (FXAA): the captured scenes use 2x MSAA and no FXAA pass, see the issue.
- The settings example and the installer's template set skip_intro twice (an invalid file); fixed, and the example says 60 FPS.
- **Settings file read even with a repeated key** (SDK fork 8761248): a key set twice in a table makes the whole TOML file invalid, and the game then ignored every setting in it without a visible error (the error went to a log that didn't exist yet). The SDK now reads such a file with the repeats left out and logs which key was repeated.
- **`--settings_schema=<file>`** (skylanders-portal 4521ced): the game writes its F4 menu's pages with their values and quits before a window opens; the Core of Light launcher shows them as the game's settings and writes into this game's settings file.
- **Figure pictures for the launcher** (skylanders-portal e17786b): while the game runs, every figure picture it reads from the disc goes into `Documents\Skylanders\Pictures\<game>` once, for the launcher's figure library; later the same night (skylanders-portal 6c3c6a3) also the hats it knows (hats.txt, their pictures) and the upgrade trees of the figures in the figure folder; and
(skylanders-portal f571d26) the game's achievement list with the title's own pictures, for the
launcher's achievements screen.
- **Bloom strength (F4 > Grafik > Leuchten (Bloom)), as in the other games:** Giants has Toys for
  Bob's own bloom (`tfb_bloom_combine_PS`); `sub_8219C730` draws its combine pass with the effect
  object's `_bloomIntensity` (+52) as the colour of the pass's constants. A midasm hook at the
  first store (0x8219C9E8) scales it (`src/hooks/post_effects_hook.cpp`). Checked on the title
  screen: at 0 the haze over the sky and the logo is gone, at 3 it is much stronger (mean
  brightness 158 / 166 / 176). Giants has no motion blur pass.
- **Nothing skipped by default** (the owner's choice, 2026-10-22): `skip_intro` is off, the logo
  movies play as on the console (the option skips them); the settings templates say so too. The
  16x texture filter now comes from skylanders-portal (`ApplyGraphicsDefaults`), so the Core of
  Light launcher shows 16x as the game uses it.

## 2026-10-23: session log (night)

- **Title music from the disc** for the Core of Light launcher (skylanders-portal 6e5c284,
  rexglue-sdk 63e87be): `--export_title_music=<file.wav>` decodes the track the title screen
  streams (found with a run logging the game's file reads) from XMA2 with the SDK's FFmpeg and
  quits before a window opens, in under a second; each normal start leaves `title_music.wav` in
  the game's picture folder once. Checked: 0x6986a413.wav.hz of level/title.arc (54.9 s); the title also plays a quiet ambience (0x1385dec8, -15 dB in a recording), left out; identical to FFmpeg 8.1's own decode of the
  track (-63 dB).
- **Leaving the game with the pad:** F4 > Spiel ends with "Spiel beenden" and "Spiel neu
  starten" (both ask, "Nein" first; restart not offered when the launcher started the game; the
  new instance waits for the old one), the player menu is a row on the Portal page, the settings
  menu's buttons have no "Aus" any more (it locked a pad out), "Alle Einstellungen" says it is for
  keyboard and mouse (skylanders-portal 5fff7aa).
- **HD texture packs:** rexglue-sdk 37d3e77 dumps the game's BC1-BC3 textures
  (`texture_dump_dir`) and loads `<hash>.dds` replacements of any size (`texture_replace_dir`);
  a pack in `Documents\Skylanders\Textures\Giants` is used by itself (skylanders-portal 94175f0).
  Checked in Swap Force's hub (see SwapForceRecomp docs/texture-packs.md, #62).
- **F4 > Grafik:** "Schärfe-Stärke" (CAS's additional sharpness) and "Farbverläufe glätten
  (Dithering)", dithering on by default.
- **Installer:** its own AppId (all six shared one); `/NOROM=1` installs without the disc for the
  launcher (the settings file is still written); reasons a silent install stops go into its log.
  Silent install from the owner's ISO, start (German title screen), silent uninstall: checked.
- **#26 (FXAA) closed, not needed:** the loader keeps `tfb_FXAA_PS` in the global 0x826ED040; a
  read/write watch on it from start through the intro, the title, a figure's arrival and 25 s of
  play saw no access, while the same watch on the bloom combine shader's global saw 1478 reads in
  10 s. The game smooths edges with 2x MSAA there. No long-fall check like Swap Force's
  (`_stuckFallingDistanceThreshold`) in this game's executable (strings searched), so nothing to
  fix there.

## 2026-10-23: Weiterspielen into the save played last

- Core of Light's Weiterspielen tile (`--continue_game=true`) gets into the save played last: the
  "Speicherplatz wählen" list always starts on slot 1 (checked with a copy of the owner's save,
  slot 4, slots 1-3 empty). `src/game/continue_slot.cpp` takes the slot whose `Save_Slot_<n>.xsg`
  was written last and, before the continue's A, taps Down until the menu script's "selection
  cur" is that slot's entry. The slot page is the "current menu" whose member "items" lists four
  entries ("Spiel wählen" has three); the entries are in order, so the target is known exactly.
  Found by comparing the script heap's variables on "Spiel wählen", on the slot page and after
  one Down. Checked by script on the owner's save copy without input: the cursor went to slot 4,
  the save loaded, the game asked for a Skylander and player 1's figure from Recent went on.

- **Weiterspielen removed again** (the owner's decision the same evening): blind A presses through
  the menus are too unsafe, and a game is at its title in seconds, where the player picks the right
  save himself. `src/game/continue_slot.cpp` and the library's continue step are gone again.

## 2026-10-24: 0.1.0-beta.7 (a colleague's evening on SteamOS)

- **Ultrawide by itself in fullscreen** (skylanders-portal bd1b318): the ultrawide camera and the
  presenter take the aspect from `resolution`, so "Fenstergröße: Automatisch" stayed 16:9 on a
  21:9 screen. `ResolutionFromScreenIfAutomatic`, first thing in OnPreSetup, sets it for the start
  to the primary screen's mode (nothing written; not for the launcher's schema).
- **Window sizes** add 2560x1080 and 3440x1440 (21:9), 3840x1600 (24:10) and 5120x1440 (32:9).
- **"Tastatur spielt als"** is greyed and can't be changed while "Tastatur und Maus" is off
  (skylanders-portal 10a00cd, `enabled_by`, also in the schema for Core of Light).

## 2026-10-24: 0.1.0-beta.8

- **Later games' versions in the portal menu's version choice** (skylanders-portal 202b4df): Y on a
  Skylander lists its versions from the later games too (Spyro in Spyro's Adventure: Series 2 and
  3, LightCore, Eon's Elite; the game plays them by their id as its own; the owner's wish). The
  tabs stay this game's own; "Figuren späterer Spiele" now only adds the later games' tabs.
- Ultrawide checked in a 2560x1080 window from the title to the first menus in Spyro's Adventure,
  Giants, Swap Force, SuperChargers and Imaginators (menus centred, nothing stretched, movies with
  bars); Trap Team's window couldn't be captured here (black at 16:9 too), so not by picture.

## 2026-10-24: 0.1.0-beta.9

- **One data folder for every game** (the owner's call; skylanders-portal data_folder.h): the saves,
  achievements and shader cache are in `Documents\Skylanders\Giants` now, next to Figures and
  Pictures, or in the folder picked in Core of Light (`%APPDATA%\Skylanders\data-folder.txt`). The
  first start copies the old `Documents\giantsrecomp` there (complete or not at all) and leaves a
  note in it; Core of Light asks before the old folder goes. `--user_data_root` works as before.
- **Keyboard keys changeable in F4** (SwapForceRecomp #63): a "Tastatur" page after "Steuerung", a
  row per controller button; A and then the key. Y also saves with a German keyboard now (the
  menu reads keys by their US place, where that key is Z).
- The portal menu's Portal of Power: a band of light round its side, ridges on the rim, rings of
  light running out over the floor (SwapForceRecomp #57).
- Checked: every game boots to its first menus on fresh scratch data with the new data folder
  code (with --user_data_root, so the copy itself was checked in the launcher on a scratch
  Documents).

## 2026-10-25: 0.2.0-beta.1

- **Portal menu, companions by game** (skylanders-portal 2278b99): what goes on next to a player's
  Skylander now depends on the game (sidekicks up to Swap Force, traps in Trap Team, vehicles from
  SuperChargers on). Here the sidekicks behave as before.
- **Mouse wheel in the menus** (SwapForceRecomp #65; skylanders-portal ccc7009): F4's rows, the
  portal menu's cards and its variant list scroll a row per notch; the chosen row stays, and the view
  follows it again once the keys or the pad move it.
- **A chosen 4x texture filter stays 4x** (Core of Light #21, a colleague's report and fix;
  skylanders-portal 23be5f2): 4x is the SDK's own default, so it counted as unset and became 16x.

## 2026-10-25 (night): native 3D picture off for now (#30)

- At native size most outside scenes were black (the title, the Junkyard Isles; the ship's inside
  fine): the game still plans its EDRAM as the 360's 2048 tiles. Measured by scene size: 1000x600,
  1024x608, 1040x608 fine (colour + depth at 2x MSAA, 80x8-pixel tiles: 1976 tiles); 1120x640,
  1264x608, 1008x704 black (2240-2432). The hook keeps 1000x600 for a scene above 2048 tiles and
  logs it; the F4 row is gone until the planning is found and moved as in Swap Force
  (SwapForceRecomp src/hooks/scene_size_hook.cpp: planning heap, tiling decision, depth base).

## 2026-10-25: 0.2.0-beta.2

- The setup's version for what came since 0.2.0-beta.1: the native 3D picture is off for now (#30, above). Also in every game: the portal overview (Back + Y / F5: what is on the portal, taken off one by one without lifting the
  Skylander) and F4 > Controller (button jobs, vibration strength per player; not yet tried with a
  real controller), skylanders-portal f2c4940 / 6e96c16; an A press right after the menu opened by
  itself no longer picks a figure (SwapForceRecomp #72); one bad command-line option no longer drops
  the others (rexglue-sdk 605000d).

## 2026-10-25: afternoon (after 0.2.0-beta.2)

- **"Needs a break"** (`304_PortalError_NeedsRemoval_Minion`): opens that player's menu, to swap
  the Skylander in one go, instead of the check that says to take it off; the figure is marked
  tired.
- **The portal overview holds the game** while it is open (rexglue-sdk adf2a90, a frame gate in
  VdSwap: the guest waits before handing over its next frame while the menus keep drawing;
  skylanders-portal ab11cbc). It closes when the portal menu opens and after a vehicle is taken
  off there (the game's next request took the Skylander off with the same A, SuperChargersRecomp).
  Its cards stand just above the portal, and the portal's band of light goes all the way round.
- **Tired Skylanders** (skylanders-portal `PlayerSkylanderTired`): when the game says a player's
  Skylander is out of health, the menu opens and that figure gets a red cross until it has been on
  the portal a while again (a new level). It stays pickable, so a wrong guess can't lock a figure.
- **A hat shows only in a game that knows it** (Enigma's SuperChargers hat showed as "Hut Nr. 269").
- **F4 opens on "Spiel"**, which now has the game's **volume** (0-100 %, SwapForceRecomp #68) and
  the **frame rate display** (the SDK's F3 window, Core of Light #28). **F4 > Tastatur** names each
  key as this PC's keyboard prints it ("Ö / Leertaste", "Umschalt+Pfeil hoch") and has "Alle
  Tasten zurücksetzen" (SwapForceRecomp #66). skylanders-portal 218defd.
- The "who's talking" circle sits higher, above the game's health bar.
- **Settings descriptions broken into lines** (SwapForceRecomp #69): one line on what a setting does,
  the choices on lines of their own, notes ("Kostet ...", "Braucht D3D12") after a blank line;
  the same wording in every game where the setting is the same. The Back + Y row is called
  "Portal-Übersicht" now (it opens the portal overview since skylanders-portal f2c4940).
  skylanders-portal 2a97055.
- **Native 3D picture back** (#30): the game planned its EDRAM as the 360's 2048 tiles, so a
  scene above that (1264x704 needs 2816 tiles for colour and depth at 2x MSAA) was cut into
  predicated-tiling strips and its depth surface put over the colours: the title and the outside
  scenes drew black. Two mid-asm hooks as in Swap Force (its third, the frame planner heap, isn't
  in this game): 0x822F9C30 in sub_822F9B20 lets a pass up to 4096 tiles go untiled, 0x822FA8A8 in
  sub_822FA6E8 puts the depth at the top of the SDK's 4096-tile EDRAM. Checked: the title at
  1264x704 draws in full (logo, sky, rocks), the log shows the scene's 2816-tile pass untiled and
  its depth at tile 2688. F4 > Grafik offers "Natives 3D-Bild" again. Not yet seen in a level.
- **Hints in the pad's own buttons** (Core of Light #29, skylanders-portal 39ab210): after a press on a
  PlayStation pad the menus' hints show its symbols and L1 / R1 / Options, on a Nintendo pad its
  letters in their places and L / R / ZL / ZR / +; Xbox-like pads stay as they were.

## 2026-10-25: 0.2.0-beta.3

- The setup's version for what came since the last one: the native 3D picture back (#30) and "needs a break" opening the menu. Also in every game: the portal overview holds the game while open, a Skylander out of health gets the menu and a red cross, hats only where the game knows them, F4 opens on "Spiel" with volume and frame rate rows, key names as the keyboard prints them and a reset row, descriptions in short lines, hints in a PlayStation or Nintendo pad's own buttons, and figure changes with an HD pack without the stutter (skylanders-portal 39ab210, rexglue-sdk ce9dbb6).

## 2026-10-26

- **Nightmare from the start** (`nightmare_from_start`, F4 > Game, off; SwapForceRecomp #74, as in
  Swap Force and Imaginators): the new-game script in Title.bld reads system flag 3 and calls
  "Difficulty UI - Show Difficulty Menu" with "allow nightmare" = that value; the game's own other
  call (from the pause menu) passes 0, so the menu's check stays as it is. A mid-asm hook where a
  macro parameter is bound (0x821C8990 in sub_821C8930, src/hooks/nightmare_hook.cpp) gives that
  one call's parameter the call's literal 1 ("force default option" next to it). Checked on empty
  scratch data: on, the menu shows four and "Entfesselter Kaos (Albtraum)" can be chosen; off,
  three up to "Schwergewicht (Schwer)". The save isn't touched.
- rexglue-sdk 07f1106: no null read in the presenter's vblank thread when the window moves to
  another monitor at start.

## 2026-10-26: 0.2.0-beta.4

- The setup's version for what came since the last one: "Nightmare from the start" (F4 > Game, off by default, the save isn't changed). Also in every game: no crash at start when the window moves to another monitor (rexglue-sdk 07f1106), and the portal menu no longer lifts a Skylander the game is still loading from the portal (skylanders-portal d4ce7b6).

## 2026-10-26: night

- rexglue-sdk 90f3bad: an XMA input counts as used up only once its output is out (the cut-off ends of Trap Team's portal lines, TrapTeamRecomp #15).
- skylanders-portal 8cbf30d: the picture cache also leaves the game's element symbols for the launcher's figure library (SkylandersCoreOfLight #38). Checked: all eight.

## 2026-10-26: 0.2.0-beta.5

- The setup's version for what came since the last one: In every game: a sound the game stops right at its end keeps its last 1024 samples (rexglue-sdk 90f3bad), and the game leaves its element symbols for the launcher (skylanders-portal 8cbf30d).

## 2026-10-27: night

- rexglue-sdk 5201aa3: an option for the pixel position shaders read at resolution scale 2 and up (each host pixel's centre instead of its corner), off by default and here: this game's title screen lines up with scale 1 as it is (SSARecomp #40).

## 2026-10-27: shadows, start-up

- **Softer shadows and blur at resolution scale 2 and up** (ImaginatorsRecomp #12): skylanders-portal afba1dd sets draw_resolution_scaled_texture_offsets = false unless it was set. The SDK divided texture fetch offsets by the resolution scale, so the games' fixed blur kernels (the shadow mask's 9-tap blur, bloom) shrank with the scale. Compared here at scale 2, on and off: the menus' 3D background unchanged; no level compared yet (the script didn't reach the save's slot), but Spyro's Adventure, same engine, was. Scale 1 is the same either way.
- **A start-up crash less** (rexglue-sdk 807af87): SDL's audio subsystem starts on the UI thread before the game's audio driver asks for it. Started from the audio thread it could race SDL_UpdateAudio in the UI thread's event pump and end in exception C0000264 (once in Trap Team, 2026-10-27).

## 2026-10-27: 0.2.0-beta.6

- The setup's version for what came since the last one: softer shadows and blur at resolution scale 2 and up (texture fetch offsets in the console's texels, skylanders-portal afba1dd) and SDL's audio started on the UI thread against a rare start-up crash (rexglue-sdk 807af87).

## 2026-10-27: morning

- The texture offset change of 0.2.0-beta.6 compared in the first level since (scale 2, on and off, the same input both times): no artefacts, the bridge's and the cliff's shadows as before within the camera's small difference.

## 2026-10-27: shared libraries

- SDK 7be1eb2: two upstream fixes (kernel objects freed again, saved-game results checked properly) and resolved memory read back on request.

## 2026-10-27: shared libraries

- SDK 642311f: menus over a held game (the portal overview) present at the frame cap instead of every 100 ms: no more 10 FPS stutter in the overview.

## 2026-10-27: 0.3.0-beta.1

- The setup's version for what came since the last one: one version for all six games from now on; the portal overview (Back + Y, F5) runs smoothly while it holds the game (rexglue-sdk 642311f), and two upstream SDK fixes: kernel objects freed again, saved-game results checked properly (rexglue-sdk 4a34314, 3cb725a).

## 2026-10-28: shared libraries

- SDK cf59726: the XMA "no bits to copy" line is debug only now; library 433cb9f: the crash report also logs where the SDK's fatal errors happen (SSARecomp #42), and developer tools (pollwatch, the write watch works in Trap Team).

## 2026-10-28: shared libraries

- SDK 88d6730: cheaper register writes on the GPU thread (Spyro's Adventure Chapter 1: 51-55 -> 60 FPS at 1080p, frame cap off).

## 2026-10-28: 0.3.0-beta.2

- The setup's version for what came since the last one: the GPU thread writes registers more cheaply (rexglue-sdk 88d6730: Spyro's Adventure's Chapter 1 51-55 -> 60 FPS at 1080p), the crash report also says where the SDK's fatal errors happen (skylanders-portal 433cb9f, SSARecomp #42), and the XMA "no bits to copy" line is debug only (rexglue-sdk 7d147fe).

## 2026-10-28: 0.3.0-beta.3

- The setup's version for what came since the last one: setjmp/longjmp are wired up for codegen, so an error the game catches no longer runs into exit() and a crash (SSARecomp #42, Oilspill Island)

## 2026-10-28: 0.3.0-beta.4

- The setup's version for what came since the last one: an XMA sound stream stuck past the end of its buffer goes on (ImaginatorsRecomp #16), who a trap holds in the portal menu (TrapTeamRecomp #17), the log's Where lines (Spyro's Adventure)

## 2026-10-29: shared libraries

- SDK 86a0e8e: the audio queue follows the device's buffer, a warning when sound runs dry

## 2026-10-29: 0.3.0-beta.5

- The setup's version for what came since the last one: 0.3.0-beta.5: the audio queue follows the device's buffer

## 2026-10-29: shared libraries

- SDK 6430f40: the sound-ran-dry warning from 10 a minute on

## 2026-10-29: 0.3.0-beta.6

- The setup's version for what came since the last one: 0.3.0-beta.6: the log's "Where:" line (level and player 1's place) in Swap Force, SuperChargers and Imaginators; the SDK tells the game's code which files it opens

## 2026-10-30: shared libraries

- portable data next to Core of Light (#47); the portal menu says which Skylander the game wants back

## 2026-10-30: shared libraries

- The log keeps your user name, user folder and PC name out, and its first line names the game's version and build and the machine; less work per draw on the graphics thread.

## 2026-10-30: 0.3.0-beta.7

- The setup's version for what came since the last one: smoother where the graphics thread is the limit, no user name, user folder or PC name in the log, and its first line names the version, the build and the machine

## 2026-10-31: shared libraries

- Smooth shadow edges at resolution scale 2; the Discord status's text in the log

## 2026-10-31: 0.3.0-beta.8

- The setup's version for what came since the last one: a Discord status (off unless you switch it on, F4 > Game), smooth shadow edges at resolution scale 2 and above, a little less work per draw

## 2026-10-31: shared libraries

- Water ripples where a Skylander wades are smooth at resolution scale 2 and above (they were grainy)

## 2026-10-31: shared libraries

- Files the game overwrites are cut short in place instead of deleted and made anew: safer on exFAT/FAT drives such as USB sticks (portable data).

## 2026-10-31: shared libraries

- The FidelityFX library is built into each build folder (a test build's could end up in another one).

## 2026-10-31: 0.3.0-beta.9

- The setup's version for what came since the last one: files overwritten in place (safer on USB sticks), a profile-guided build (faster where the CPU is the limit)

## 2026-10-31: Other pressings

- The disc check also compares the code: another pressing with the same code (another language set) runs too, and a refused disc's message names its title, region and hash.

## 2026-10-31: 0.4.0-beta.1

- The setup's version for what came since the last one: Another pressing of the disc with the same code (another European language set) runs too, and the setup's message for a refused disc names its title, region and hash.

## 2026-11-01: 0.4.0-beta.2

- The setup's version for what came since the last one: 0.4.0-beta.2: level music layers switch again (SC/SF/IM), setups extract ISOs without the VC++ runtime, Extras page, menus smooth over loading, pipeline and AMD fixes

## 2026-11-01: shared libraries

- SDK: outdated texture bindings reload only when used, unchanged register writes skipped

## 2026-11-01: 0.4.0-beta.3

- The setup's version for what came since the last one: A bit faster renderer (unchanged shader constants skipped, only changed textures reloaded); Trap Team also gets the villain time cheat (#18)

## 2026-11-02: no health loss

- **No health loss** (`cheat_no_health_loss`, F4 > Extras, off; the same setting name as Spyro's
  Adventure's and Trap Team's, a cheat). Health is a script value, as in Trap Team: "Combat - Hurt
  Creature" does `creature info temp.hp = creature info temp.hp - damage` for every creature,
  enemies included (found by decoding a Level_214 heap snapshot; Trap Team's offsets, other
  vtables). The set-value op hands sub_821E42D8 the hurt creature's own hp variable (r4), one object
  per creature for all its hits. A player's creature is learned when it joins: the set-reference op
  `joined scratch.hp -> joined scratch.creature info.hp` (sub_821D8408, hook right before the
  setter, r3 = the reference, r28 = the hp variable) runs for players only; a hit counts as a
  player's while that reference (its +0x1C) still points at the hit's target, so a freed variable an
  enemy gets later doesn't count. Such a hit's subtraction (sub_821E4C18, three paths) subtracts 0.
- Two tries before that failed: the path walker's current-object word (a slot the next walk
  reuses, not the variable) and a first version of the join hook that read names on every
  set-reference op (those run all the time: 1 FPS).
- Tested (kit sweep Level_201, Level_203_The_Machine, Level_206, 300 s each of random play, cheat
  on): all 23 hits on the player's Skylander kept off, its hp stayed at 467, the first hit too;
  every enemy hit landed (one hit each, as without the cheat); about 60 FPS. Without the cheat the
  same run took the player from 467 to 139 in 16 hits (runs\health\giants_v5_long).

## 2026-11-03: shared libraries

- Xbox 360 portal over WinUSB: each read can hold two 32-byte frames (the portal sends full packets), each now goes to the game; the first 12 commands are logged (TrapTeamRecomp #19)

## 2026-11-03: 0.4.0-beta.6

- The setup's version for what came since the last one: Xbox 360 portal: every frame of a WinUSB read reaches the game (TrapTeamRecomp #19)

## 2026-11-03: shared libraries

- Quick swap: portal_quick_swap_buttons (Back+X) / bind_portal_quick_swap (F2) put the newest Recent entry not on the portal back on without the menu; Xbox 360 portal commands padded to 32 bytes, pipes reset on open (TrapTeamRecomp #19)

## 2026-11-03: 0.4.0-beta.7

- The setup's version for what came since the last one: Quick swap (Back+X / F2) and the Xbox 360 portal's third try (TrapTeamRecomp #19)

## 2026-11-03: shared libraries

- Xbox 360 portal: overlapped reads and writes, the first 12 commands' write results logged (TrapTeamRecomp #19)

## 2026-11-03: 0.4.0-beta.8

- The setup's version for what came since the last one: Xbox 360 portal fourth try (TrapTeamRecomp #19)

## 2026-11-03: shared libraries

- Xbox 360 portal: every endpoint logged at open, every non-status reply logged (TrapTeamRecomp #19)

## 2026-11-03: 0.4.1-beta.1

- The setup's version for what came since the last one: Xbox 360 portal diagnostics (TrapTeamRecomp #19); Trap Team's Traptanium boost cheat reaches the others' bundle

## 2026-11-03: shared libraries

- The Xbox 360 portal gets the game's frames as they are again, no longer padded to 32 bytes (TrapTeamRecomp #19); Extras > Full gold, shared (SkylandersCoreOfLight #48).

## 2026-11-03: 0.4.1-beta.2

- The setup's version for what came since the last one: the Xbox 360 portal gets the game's frames as they are (TrapTeamRecomp #19), Extras > Full gold (SkylandersCoreOfLight #48).

## 2026-11-03: shared libraries

- The command processor checks the shared memory's valid pages before taking a lock every draw asked for: Spyro's Adventure Level 6 52.8-56.8 -> 59.6-62.8 FPS uncapped, Level 36 +4 %.

## 2026-11-03: 0.4.1-beta.3

- The setup's version for what came since the last one: the graphics command thread no longer waits for a lock on almost every draw (up to 12 % more FPS where the CPU is the limit).

## 2026-11-03: shared libraries

- GPU commands are replayed and submitted on a thread of their own (SDK ec3bdbf): Spyro's Adventure Level 36 about +6 % FPS where the CPU is the limit

## 2026-11-03: shared libraries

- Direct resolve (SDK 45280bf): most copies from the emulated render memory skip the dump, +3-4 % FPS at scale 2; Extras > Show cheats (lib f4e72e1)

## 2026-11-03: shared libraries

- Render target updates of unchanged draws skip the lookups and EDRAM ownership walks (SDK ef9c6f9): Spyro's Adventure Level 36 about +4 % FPS where the CPU is the limit

## 2026-11-03: 0.4.1-beta.6

- The setup's version for what came since the last one: Less CPU work per draw: render target updates of unchanged draws are skipped (about +4 % FPS where the CPU is the limit)

## 2026-11-04: shared libraries

- Draws wait up to 4 ms per frame for a shader pipeline still being created instead of being skipped (SDK 9e359ad): far fewer objects missing for a frame the first time they show

## 2026-11-04: 0.4.1-beta.7

- The setup's version for what came since the last one: Fewer objects missing for a moment the first time they show (draws wait briefly for new shaders)

## 2026-11-04: shared libraries

- Full-screen passes that overwrite whole tile rows no longer get the old EDRAM contents transferred in first (SDK 36d9239): about 1 % more FPS at scale 2 in Trap Team

## 2026-11-04: 0.4.1-beta.8

- The setup's version for what came since the last one: Less copying before full-screen passes (about 1 % more FPS at 2x in Trap Team)

## 2026-11-04: shared libraries

- Overwritten-transfer skip also for full-screen triangles drawn with culling on (SDK 463a021): SuperChargers +1.5 %, Imaginators +0.7 % at scale 2; the portal menu says why the Imaginators tab is empty (lib 6424139, ImaginatorsRecomp #17)

## 2026-11-04: 0.4.1-beta.9

- The setup's version for what came since the last one: Less copying before full-screen passes in SuperChargers and Imaginators too; the portal menu explains the missing Imaginators toys

## 2026-11-04: shared libraries

- Overwritten-transfer skip also for full-screen rectangle lists (SDK c7d8aba): with the skip on vs off at scale 2, Swap Force +2.8 %, Trap Team +1.8 %

## 2026-11-04: 0.4.2-beta.1

- The setup's version for what came since the last one: Less copying before full-screen passes drawn as rectangles (Swap Force, Trap Team)

## 2026-11-04: shared libraries

- No wait at the swap for the submit thread (SDK 00bf733): Spyro's Adventure l036 61.6 -> 68.5 FPS where the CPU is the limit

## 2026-11-04: 0.4.2-beta.2

- The setup's version for what came since the last one: No more waiting at the end of each frame (Spyro's Adventure about 11 % faster where the CPU is the limit)

## 2026-11-04: shared libraries

- Less CPU work per frame (SDK 0ddcfc4: logger asked once per primary buffer, texture extents cached at a scale): Spyro's Adventure l036 68.2 -> 70.8 FPS

## 2026-11-04: 0.4.2-beta.3

- The setup's version for what came since the last one: A bit less CPU work per frame (Spyro's Adventure about 4 % faster where the CPU is the limit)

## 2026-11-05: shared libraries

- Far fewer copies to the graphics card (SDK fa164f6, clear_memory_page_state off as in Xenia): hubs at scale 2 +9 to +37 %, SuperChargers GPU-bound; Imaginators: every crystal and chest file in the portal menu (portal feee2f5, ImaginatorsRecomp #18)

## 2026-11-05: 0.4.2-beta.4

- The setup's version for what came since the last one: Far fewer copies to the graphics card (the hubs 9 to 37 % faster where the CPU is the limit); Imaginators: every crystal and chest file in the portal menu (#18)

## 2026-11-05: shared libraries

- Less CPU work per draw (SDK a0fa267: render state register blocks stored in one go, the scaled resolve answer kept per texture): Spyro's Adventure Level_036 80.8 -> 84.3, Level_006 91.1 -> 94.8 FPS at scale 2; the dev kit's shot <name> full (portal 0599229)

## 2026-11-05: 0.4.2-beta.5

- The setup's version for what came since the last one: Less CPU work per draw (Spyro's Adventure about 4 % faster where the CPU is the limit); the setup starts at 1x on weak graphics cards

## 2026-11-06: shared libraries

- Fewer copies into depth buffers at higher resolutions (SDK 20dd8d1, transfer_skip_overwritten_depth): hubs at scale 2 Trap Team 109.7 -> 112.1, Swap Force 115.8 -> 117.4, Imaginators 122.0 -> 123.3 FPS; the shared Extras rows can be cheats with options (gold and XP multipliers, portal 7be41de)

## 2026-11-06: 0.4.2-beta.6

- The setup's version for what came since the last one: Fewer copies into depth buffers at higher resolutions (Trap Team about 2 % faster at 2x); Swap Force, SuperChargers and Imaginators: always crit, elemental power everywhere, gold and XP multipliers as cheats

## 2026-11-06: shared libraries

- Fewer copies before narrow full-screen passes at higher resolutions (SDK b23e3f8, transfer_skip_overwritten_partial): hubs at scale 2 Swap Force 119.4 -> 120.4, Trap Team 112.1 -> 112.5, Imaginators 123.2 -> 123.9 FPS; the RenderDoc dumps tool prints dispatch sizes (portal ffe4030)

## 2026-11-06: 0.4.2-beta.7

- The setup's version for what came since the last one: Fewer copies before narrow full-screen passes at higher resolutions (Swap Force about 1 % faster at 2x); Trap Team: always crit and elemental power everywhere as cheats

## 2026-11-06: always crit and elemental power

- Extras: always crit and elemental power everywhere, behind Show cheats (CoL #48; the other games but Spyro's Adventure have them). Giants rolls both in the script macro "Combat - Hurt Creature" (heap snapshot of Level_214), built as Trap Team's: the parameter "critical hit" comes in as -1; only when a player's creature hurts (a reference check and the minions set before it), the macro checks `< 0` and sets it to the hurter's minion description.total crit, then `<= 0` means no crit, and after the roll (+20 / -100) `> 0` means damage x1.5; the element bonus needs Versus_Mode == 0 and the global ZoneElement_P1_Correct / P2_Correct `== 1`, whose only checks are these two. The check value op's execute is sub_821E2438 (vtable 820E1448 slot 27), its compare sub_821E4410 has Trap Team's operators (0 <=, 1 ==, 2 >=, 3 <, 4 >, 5 !=); src/hooks/attribute_cheats_hook.cpp hooks 0x821E2490 right after the compare, classifies each op once (cheap tests first, the names last; IGZ v6: literal +0x20, parameter type 820DFFB0, global 820DF500) and changes the result: the `< 0` check marks a player's hit, its `<= 0` comes out false and its first `> 0` true; the zone checks true. Developer kit run (TEMP DIAG, random play in Level_214 with both on): the enemy's hit only reached `<= 0` (1, untouched); each of the player's three hits went `< 0` true, `<= 0` false, the lost roll 0 -> 1, ZoneElement_P1_Correct 0 -> 1. Hub A/B at scale 2, developer kit, 3 pairs (Giants' hub varies a lot): on 128.3, off 129.1 FPS, the pairs split both ways, no frame over 50 ms.

## 2026-11-06: 0.4.2-beta.8

- The setup's version for what came since the last one: Giants: always crit and elemental power everywhere as cheats

## 2026-11-06: gold and XP multipliers

- Extras: gold and XP multipliers (x2 to x10, the rows from skylanders-portal, behind Show cheats; CoL #48). Giants pays out both in script macros (heap snapshot of Level_214): "Game - Award Money" reads the player's money into val, then `amount = val + amount` (capped at 65000 by the game) and saves it; "Game - Award Experience" takes `amount = exp value * amount`, `amount = Difficulty XP Multiplier * amount` and adds it. src/hooks/multiplier_cheats_hook.cpp tells the two expressions at the set-value op's entry (health_hook.cpp's ScriptAssignEntryHook, kept per expression: '+' sub_821E4908 or '*' sub_821E4F20, the right side the macro's own parameter "amount", its macro +0x38 named as above) and scales the right value on the '+'/'*' paths (three each, by the values' types, the expression in r30) when it is positive. Developer kit sweeps at x10: "gold ... (2 -> 20)", "(3 -> 30)", "XP ... (1 -> 10)", the HUD's gold 1727 -> 2097 and 1727 -> 1827. The first version kept each expression's answer in a thread_local hash map: hub A/B at scale 2 on 129.5, off 131.1, all three pairs off ahead; with a direct-mapped table (and the cheap test that the right side is a macro parameter before the names) on 131.7, off 131.6, the pairs split. attribute_cheats_hook.cpp got the same table for its check ops: on 131.2, off 132.4 with one off-pair at 134 (the others split), no frame over 50 ms; a sweep with all four cheats on logged each of them.

## 2026-11-06: 0.4.2-beta.9

- The setup's version for what came since the last one: Giants: gold and XP multipliers as cheats

## 2026-11-06: shared libraries

- Settings are read again when the Windows user name has an accent or umlaut (SDK 62929a0); a real portal's traffic goes into the log (lib d48858a).

## 2026-11-06: 0.5.0-beta.1

- The setup's version for what came since the last one: Settings are read again with an accent or umlaut in the Windows user name; portal traffic in the log.

## 2026-11-06: shared libraries

- Any movie can be skipped with a button (Start; F4 > Game), and the settings texts read better.

## 2026-11-07: 0.5.0-beta.2

- The setup's version for what came since the last one: Any movie can be skipped with a button (Start; F4 > Game); clearer settings texts.

## 2026-11-07: shared libraries

- Raising the frame rate in F4 takes effect at once (it needed a restart).

## 2026-11-07: shared libraries

- Portal menu, Recent tab: R3 pins a figure on top, L3 removes it (keyboard F and Delete).

## 2026-11-07: 0.5.0-beta.3

- The setup's version for what came since the last one: Raising the frame rate in F4 takes effect at once; Recent tab: pin and remove figures.

## 2026-11-07: shared libraries

- 2026-11-07: release bundle: frame rate in F4, Recent pins, Enter no longer opens the pause menu, DS4Windows twin left out, idle cursor, Discord on by default.

## 2026-11-08: shared libraries

- 2026-11-08: SDK 3395338: HD texture files load in the background, Intel Arc takes the faster render target path.

## 2026-11-08: shared libraries

- The portal fixes from Core of Light #58 and #60: a portal on the WinUSB driver (set up for Dolphin or Cemu) is found, the portal menu says when no real portal is found, F4 > Portal shows the mode when Core of Light started the game, and TheBiemGamer's six portal bugs (figure names outside the code page, dumps, replugging, one file in one slot, failed saves, swaps). skylanders-portal 6f272ee.

## 2026-11-08: shared libraries

- Hybrid mode (Automatic) with a real portal (Core of Light #62, TheBiemGamer): a portal that misses the activate right after it is plugged in is set up again, a stale status no longer starts a read too early, Trap Team's J and L lights reach the real portal, and a toy whose backup file is already on the portal through the menu is left out with a message. skylanders-portal 214aed4.

## 2026-11-09: graphics

- More FPS where the graphics card is the limit: the console's 4x clears run at the sample count of the picture they clear, and a resolve copies its result straight into the textures that view it (6 to 13 % at 3x resolution). gpu_msaa_fill_at_1x = false and gpu_native_resolves = false go back. SDK 4c8f3b3.

## 2026-11-09: 0.5.0-beta.5

- The setup's version for what came since the last one: a real portal used by itself (Automatic), the Xbox 360 portal and portals on the WinUSB driver found, TheBiemGamer's portal fixes (Core of Light #60, #62), and more FPS where the graphics card is the limit (4x clears at their picture's sample count, resolves straight into the textures).

## 2026-11-09: shared libraries

- Sound output setting: Stereo for headphones on a 5.1/7.1 output (movie voices on the center channel were lost, Core of Light #61)

## 2026-11-11: shared libraries

- SDK 9e32a59: the resolution scale threshold, direct resolves from depth, integer and full-format colour targets, lazy resolve copies on by default (also at 1x). skylanders-portal 5bbc6f3: missing language folder check (Core of Light #64), portal_audio = pc (#67), older portals light up in the newer games, quicker swaps and the menu lock with a real portal (TrapTeamRecomp #22), the Monitor row (#75).

## 2026-11-11: 0.5.0-beta.6

- The setup's version for what came since the last one: more FPS where the graphics card is the limit (small render targets at 1x, direct resolves, lazy copies, native surfaces), the native 3D picture and Automatic sharpening (FSR 1 when enlarging) by default, As on the console in the presets (Core of Light #72), the Monitor row (#75), older portals light up, quicker swaps and the menu lock with a real portal (TrapTeamRecomp #22), Portugues in the language row (#75).

## 2026-11-11: shorter Skylander intro

- **Skylander intro: Short** (F4 > Game, `figure_intro_seconds` 1.5, off by default; Core of Light #65, as in Swap Force, Trap Team, SuperChargers and Imaginators): the figure's show on the portal (its pose, name and battle cry) ends 1.5 s in and the jump into the level follows. Giants shows it in its portal UI script ("UI Update - 4. Loading Tag Complete Seq"): states that wait for `time >= ui data.ui mode timer`, for the figure's animation and for the battle cry; the scripts' check-value hook (0x821E2490, src/hooks/figure_intro_hook.cpp) makes those waits come out as over once the sequence ran that long. The animation check is one op shared with the portal's ambient mode, so it is ended only in a frame the sequence runs in. Measured on the ship with Stealth Elf put on in Chop Chop's place (dev kit, player 1's position every quarter second with the stick held): walking 7.25 s after the placement as in the game, 5.5 s with Short; the loading before the show and the jump keep their time, the HUD as usual.

## 2026-11-12: what's tested, for the README

The README's "What's tested" table (bundle/next4). Story sweep with the developer kit the night before: all 24 story
levels loaded, none failed, pictures alike to the night before. Smoke (the save route and the menus) on D3D12 and on
Vulkan with the SDK's native-surfaces fix (Core of Light #76): both ok. The other rows come from the entries
above and docs/roadmap.md.

## 2026-11-18: 0.6.0-beta.5

- The setup's version for what came since the last one: The game pauses behind the portal menu again (Start on open, B on close).

## 2026-11-19: shared libraries

- The menus' stone frame and nicer settings rows; controller in the background with real pads.

## 2026-11-19: shared libraries

- On Vulkan at a resolution scale above 1 the depth-of-field no longer reads a pixel off (a haze round the characters).
- On Vulkan, depth a shader writes itself into a float24 depth target is no longer twice too large (Imaginators' hub light cone was missing).

## 2026-11-20: shared libraries

- Laytonator2's PlayStation button prompts (Core of Light #112).

## 2026-11-21: shared libraries

- Spyro's Adventure's key gate prompt (Core of Light #112), Series 2 Double Trouble (#117).

## 2026-11-23: shared libraries

- Vehicles' elements (CoL #56), Linux arm64 recipe (lib PR #2), the XEX image check at start-up (CoL #118), discs with other code refused (CoL #135), real portals on Linux (CoL #128), Trap Team portal speaker in Automatic (CoL #137).

## 2026-11-23: shared libraries

- F10's Save to config writes only your own choices; the games' own defaults stay out of the settings file.

## 2026-11-23: shared libraries

- Figure files ending .dmp show up in the portal menu (Core of Light Discussions #79); F4 > Mods lists the mods when Core of Light started the game (Wheels56).

## 2026-11-24: shared libraries

- Automatic reads a newly placed real figure first (SF #42).

## 2026-11-25: shared libraries

- Stereo by default, Linux start crash (/dev/shm) fixed, Linux reports private, portal driver hint, HID speaker test switch, CAS/FSR 1 on Linux.

## 2026-11-26: shared libraries

- Real portal lights during reads, off on closing, light log lines; Linux waits on time; swapper half from the menu.

## 2026-11-27: shared libraries

- The fast graphics card on laptops with two; Traptanium speaker on Windows' HID driver splits its packets by itself.

## 2026-11-28: shared libraries

- The portal menu next to a real swapper half; the trap light's log; Vulkan's card pick by kind.

## 2026-11-29: shared libraries

- Giants: a figure's arrival in 16:9 with bars on ultrawide; Imaginators: the launcher's character pictures sharp too.

## 2026-11-29: shared libraries

- All six: SDK fixes from upstream (fewer hitches while shaders build on D3D12, a crash with protected memory pages, XMA music loops, textures the game changed before they were watched) and controllers: the game hears when one comes or goes, and 'press A to join' takes any controller's A.

## 2026-11-30: shared libraries

- Subspace mode (Core of Light #71): start with the game's starters, a Soul Gem frees its Skylander, the others come with first level finishes; one run across all six games.

## 2026-11-30: shared libraries

- Soul Gem run: earlier games' starters stay free; Cheats pause achievements (option, on by default); the FPS display shows only the frame rate; a plain dcbz clears the whole 128-byte cache line, as on the console; the co-op network pad (harmless without the co-op add-on).

## 2026-12-01: shared libraries

- Faster on the CPU: the recompiled code no longer takes a global lock for every atomic operation; the hybrid portal logs every light command (Core of Light #153).

## 2026-12-01: shared libraries

- Frame rate details (min/avg/max) under the FPS display; data folders with non-English letters work from settings; fresh PGO profiles.

## 2026-12-02: shared libraries

- Soul Gem run: the Minis and Imaginators' Kaos start locked, every Imaginators Soul Gem frees its own Sensei; the Kaos element in the portal menu; Spyro's Adventure: Russian text import.

## 2026-12-04: shared libraries

- All six: less CPU use (a waiting game thread naps instead of spinning; PR #4's GPU thread changes).

## 2026-12-05: shared libraries

- Full gold for never-played figures (all six). SSA: player 3 plays and saves his own figure, with a HUD panel. TT: the Wii U trap light goes out with the voice. IM: Golden Arcade's duck game at 30 FPS.

## 2026-12-05: shared libraries

- Unreleased figures in Create where the game has their data (Giants, Swap Force, Trap Team, SuperChargers; Imaginators from your own files). SSA: players 1 and 2 can't leave player 3 behind. SDK: upstream memory race fix.

## 2026-12-06: shared libraries

- Spyro's Adventure's chase figures in Create; the log says why a figure file wasn't placed; a Trap Team portal's speaker no longer drops to the PC; player 3's ring in the world and a gather button (Spyro's Adventure); automatic button prompts follow the controller used last; button combinations pressed at once no longer reach the game.

## 2026-12-07: shared libraries

- no game input while the name box is open; less CPU at a frame cap on Windows; the FPS and GPU wait lines for the whole run

## 2026-12-08: shared libraries

- player 3's own nickname; no portal check over the game's join screen

## 2026-12-09: shared libraries

- Menu tab rows fit inside the menu; clearer F4 labels

## 2026-12-10: shared libraries

- Trap Team minis as sidekicks; chase figures at level 5; real chase figures keep their name; the game's own icon; villain traps in the portal menu

## 2026-12-11: shared libraries

- Ended threads released (long sessions keep less), failed allocations logged

## 2026-12-11: frame rate stops at 144 (Core of Light #226)

- A player saw the game run faster at high frame rates. Measured with the dev kit (route `giants_fps_speed`: four 3 s walks from the same spot in the hub, `kit/gfs_walks.py`): the same distance at 60, 75, 90 and 144 FPS, 2-5 % further at 154, 4.6 % at about 200 and 7 % at 240-270 game frames a second. The game clock keeps real time at every rate (`game_clock_log`: speed 1.000), so it is the game's own per-frame logic, not the clock clamp of #22. The F4 frame rate list now ends at 144, and a higher value from an older settings file runs at 144 (`CapFrameRateLimit`, logged); a command-line value stays as given, for tests and benchmarks. A PC that falls well short of its limit walks a bit slow (about 10 % at 112-118 FPS with limit 144 at scale 3, 3 % at a held 110); the menu text says to pick a rate the PC holds.

## 2026-12-11: shared libraries

- Linux builds start again (an ended thread joined once)

## 2026-12-12: shared libraries

- Native Vulkan (experimental) under Graphics interface

## 2026-12-13: shared libraries

- Native Vulkan faster readbacks; setups take /LANGUAGE=auto

## 2026-12-13: shared libraries

- Automatic render path (older Intel graphics draw right)

## 2026-12-14: shared libraries

- One copy of a game at a time (no second copy on the same saves)

## 2026-12-14: physics keeps real time above 120 FPS (Core of Light #226)

- The physics (Havok) never stepped less than 1/120 s per frame, so above 120 FPS it ran ahead of real time: that was the speed-up of #226. Found in the dev kit by counting the calls of the Havok simulation's functions per second (one step per frame, from `sub_8223C6C0`, which keeps the step between half and three times 1/60 s). `PhysicsStepMinimumHook` (0x8223C70C) makes the minimum half of the shortest frame the frame rate limit allows (at least 1/600 s), so with a limit up to 120 nothing changes (a slowed or stopped step included, code reviews). The walk test (`giants_fps_speed`, four 3 s walks) now goes 16.0 at 144 and at about 160 FPS (twice), against 17.7 at 160 before; 60 FPS gives 16.4. A walk at 110 FPS and up was 2-4 % shorter than at 60 before too (not the physics; open). Five minutes of random play at up to 289 FPS: no crash.
- The F4 frame rate list goes to 165, the most this PC reaches in the hub (200 and 240 wait for a test on a faster PC); a value above 600 from the settings file runs at 600 (`CapFrameRateLimit`, the step's lower bound). The six other users of the step only add it up or multiply it.

## 2026-12-14: shared libraries

- Groundwork in the shared code for a later feature (nothing changes yet)

## 2026-12-16: shared libraries

- Portal menu: a trap's list shows the villains you have caught first; the card stands for the trap put on last

## 2026-12-17: shared libraries

- Much faster on Intel graphics before Arc (Direct3D 12); the Vulkan presenter keeps its pipeline between frames; the Native renderer uses its images again; hiding games in the portal menu with a trap or item on the portal no longer crashes

## 2026-12-17: shared libraries

- The portal menu shows this game's own figure pictures again when several games are installed; the log says when the graphics driver was lost with every renderer

## 2026-12-18: shared libraries

- Settings tidied up: the everyday rows first, a new run asks first; Trap Team shows a trap's villain bigger; Imaginators shows 18 more variants with their own picture

## 2026-12-21: shared libraries

- After a skipped movie the next one plays in full; the log says when a save is made or could not be made

## 2026-12-22: shared libraries

- Online co-op: a friend's own figures show their own level and gold, and up to 1024 of them are listed

## 2026-12-22: shared libraries

- New look for the portal menu and the F4 menus; a swap wheel; left and right click attack; a magic item can be chosen when the game asks for a Skylander

## 2026-12-23: shared libraries

- Faster on Intel graphics, and a faster preset for laptops; the normal version of a Skylander on its card; marks for special toys; player 2 can leave the game again; better problem reports

## 2026-12-23: shared libraries

- The Nuzlocke run; Dragon's Peak's third star; dots for a Skylander's versions

## 2026-12-24: shared libraries

- The game as a still picture behind the portal menu, a fixed order in it, the settings menu in rows

## 2026-12-25: shared libraries

- No old picture data after a level's memory is used again, Show cheats at once, Performance for new installs at 1x

## 2026-12-27: shared libraries

- Game mode switches with random Soul Gems and Adventure Packs, photo mode in all six games, safer figure saves

## 2026-12-28: the Chompy Mage fight above 60 FPS

- The bullets of the last fight in chapter 7 keep their own time above 60 FPS (`fix_frame_steps`): 20 volleys a second at 165 FPS, as at 60.
  The scripts counted every picture as a 60th of a second, so a fast PC had far more bullets in the air at once.
- Turning blades, barrels and debris turn by time as well, not by pictures.
- The moving platform inside Level_202 is no longer faster than at 60 FPS.
- The game's memory for its drawing passes is 8 MB instead of 1 MB, with a reserve of 4 MB behind it: with the memory cut down to 96 and to
  32 KB for a test, the reserve took over and the level went on.

## 2026-12-29: shared libraries

- Our menus in ten more languages, the rules of a run are chosen before it starts, Spyro shadows without blocks, the balls of Midnight Museum roll as on the console
