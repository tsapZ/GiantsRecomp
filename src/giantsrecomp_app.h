// giantsrecomp - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once

#ifdef _WIN32
#include <windows.h>
#endif

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

#include <rex/system/gpu_plugin.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/ui/overlay/achievement_notification.h>
#include <rex/ui/keybinds.h>
#include <rex/ui/ui_event.h>

#include "dev/input_script.h"
#include "dev/write_watch.h"
#include "hooks/photo_mode_hook.h"
#include "hooks/ultrawide_hook.h"
#include "hooks/gem_mark_hook.h"
#include "hooks/level_finish_hook.h"
#include "hooks/where_hook.h"
#include "dev/gpu_diagnostics.h"
#include "game/controller_picture.h"
#include "game/game_fonts.h"
#include "game/game_text.h"
#include "game/portal_prompt_watch.h"
#include "game/toy_hats.h"
#include "game/toy_portraits.h"
#include "game/toy_upgrades.h"
#include "localization.h"
#include "portal_rex/free_camera.h"
#include "portal_rex/achievements_ui.h"
#include "portal_rex/closing.h"
#include "portal_rex/discord_presence.h"
#include "portal_rex/photo_mode.h"
#include "portal_rex/player_places.h"
#include "portal_rex/portal_menu.h"
#include "portal_rex/portal_menu_input.h"
#include "portal_rex/player_menu.h"
#include "portal_rex/settings_menu.h"
#include "portal_rex/settings_schema.h"
#include "portal_rex/mods.h"
#include "portal_rex/menu_draw.h"
#include "portal_rex/title_music.h"
#include "settings_pages.h"
#include "portal_rex/portal_rex.h"
#include "xex/xex_verify.h"

// Manual override for the ImGui overlay's size, since there's no reliable way to auto-detect "the
// default looks too small/big" across platforms: the SDK's own physical-to-logical DPI conversion
// (ImGuiDrawer::Draw/UpdateMousePosition) already compensates for actual OS display scaling, so
// this is on top of that -- for e.g. a large 4K monitor running at 100% OS scaling, which the SDK
// can't distinguish from a small one (both report the same "DPI").
REXCVAR_DEFINE_STRING(gpu_backend, "any", "GPU",
                      "Graphics backend: any (D3D12 where available), d3d12, vulkan (only in "
                      "builds with Vulkan compiled in) or native (the native Vulkan renderer, experimental)")
    .allowed({"any", "d3d12", "vulkan", "native"})
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_STRING(config_file, "", "Paths",
                      "Developer option: read and write this settings file instead of "
                      "giantsrecomp.toml next to the executable, so test runs leave the real "
                      "one alone")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_DOUBLE(ui_scale, 1.0, "UI",
                     "Scales the ImGui overlay's font size and widget sizing. Increase for large "
                     "screens where the default looks small.")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DECLARE(std::string, scene_size);  // hooks/scene_size_hook.cpp
REXCVAR_DECLARE(bool, extra_players);       // hooks/extra_players_hook.cpp
REXCVAR_DECLARE(bool, extra_players_four);

class GiantsrecompApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<GiantsrecompApp>(new GiantsrecompApp(ctx, "giantsrecomp",
        PPCImageConfig));
  }

  // Override virtual hooks for customization:
  // void OnLoadXexImage(std::string& xex_image) override {}
  // void OnPostLoadXexImage() override {}

  // F7: the menus' own achievements list instead of the SDK's overlay; it opens and closes by
  // itself (and from F4 > Spiel > Erfolge with a controller), so nothing is kept here.
  std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override {
    skylanders::ToggleAchievementsMenu();
    return nullptr;
  }
  // An unlocked achievement pops up like on the Xbox 360: bottom middle, no sound.
  std::unique_ptr<rex::ui::AchievementNotificationDialog> CreateAchievementNotificationDialog()
      override {
    return skylanders::CreateAchievementToast(imgui_drawer(), immediate_drawer(), runtime());
  }

  // The window's X, Alt+F4 and every other close of it: the SDK ends the program right after this, without OnShutdown.
  bool OnWindowCloseRequested() override {
    skylanders::FinishBeforeClosing("the window was closed");
    return true;
  }

  // Only when the game ends by itself.
  void OnShutdown() override {
    giantsrecomp::StopPortalPromptWatch();
    // The menu's textures belong to the immediate drawer, which goes away right after this.
    skylanders::ShutdownAchievementsMenu();
    skylanders::ShutdownPhotoMode();
    skylanders::ShutdownPortalMenu();
    skylanders::ShutdownPlayerMenu();
    skylanders::ShutdownSettingsMenu();
  }

  // The title screen's music: of the two tracks the game streams from the title level's archive
  // there (found with a run logging its file reads, 2026-10-22), the music; the other is a quiet
  // ambience under it (-15 dB in a recording of the title, which the music alone matches to 0.98)
  // with a loop of its own, so it is left out.
  static skylanders::TitleMusicSource TitleMusic() { return {{"level/title.arc", "0x6986a413.wav.hz"}}; }

  void OnPreSetup(rex::RuntimeConfig& config) override {
    // "Fenstergröße: Automatisch" in fullscreen: the screen's size for this start, so an ultrawide
    // screen gets the wider picture by itself (UltrawideActive below reads `resolution`).
    skylanders::ResolutionFromScreenIfAutomatic();
    // Mods (F4 > Mods): their files folders laid over the disc, before the runtime mounts it
    // (portal_rex/mods.h).
    skylanders::ApplyMods("giants");
    // Before the GPU plugin creates its device (testing only, gpu_crash_diagnostics).
    skylanders::dev::EnableGpuCrashDiagnostics();
    // A wider window with ultrawide_fov: the picture fills it (the camera sees more to the sides)
    // instead of the presenter's black bars, unless present_letterbox was set by hand.
    if (giantsrecomp::UltrawideActive() && !rex::cvar::HasNonDefaultValue("present_letterbox")) {
      rex::cvar::SetFlagAsProgramDefault("present_letterbox", "false");
    }
    // A 3D scene larger than the 360's needs more EDRAM than it has (scene_size_hook.cpp), unless
    // edram_tile_count was set by hand.
    if (!REXCVAR_GET(scene_size).empty() && !rex::cvar::HasNonDefaultValue("edram_tile_count")) {
      rex::cvar::SetFlagAsProgramDefault("edram_tile_count", "4096");
    }
    // The Xenos GPU plugin renders the Xbox 360 command stream; without it nothing is drawn. With
    // gpu_backend = "native" the SDK's native Vulkan renderer instead (skylanders-portal
    // settings_schema.h: LoadChosenGpuPlugin).
    // Loaded here with the backend gpu_backend names ("any": D3D12 when the plugin has it; Vulkan
    // only exists in builds configured with REXGLUE_USE_VULKAN=ON), not by the SDK right after this
    // function: the plugin's own settings (draw_resolution_scale_threshold, gpu_native_surfaces,
    // gpu_native_resolves_unscaled) only exist once it is loaded, and the defaults below set them.
    // Before that SetFlagByName fails ("Could not set ..." in the log, 2026-11-11); the settings file
    // and the command line are applied when a setting registers, defaults set in code are not.
    skylanders::LoadChosenGpuPlugin(config);
    // Settings files from older setups said render path Fast, which draws wrong textures on Intel graphics older
    // than Arc: once "auto" instead (settings_schema.h, Core of Light #240). After the plugin: its setting.
    skylanders::UpdateOldSettings(settings_path_);
    // Some of the game's text (e.g. the autosave warning dialog) is already resolved by the time
    // OnPostSetup runs -- apply this as early as possible, before the XEX even loads.
    giantsrecomp::ApplyLanguageSetting();
    // The portal menu wraps every input driver: it notices its open button on any controller,
    // knows which player that controller is, and hides input from the game while it is open.
    config.input_factory = skylanders::CreatePortalMenuInputSystem;
    // The Guide button opens the portal menu (the menu hides it from the game). SDL drops Guide
    // presses unless this is on.
    SetDefault("guide_button", "true");
    // Texture and vertex fetch constants the GPU emulation calls "invalid" are used anyway (the SDK's
    // default is off: such a texture is left out, such a draw dropped). The installer's settings file
    // has had it on from the start, so every Windows install and every test run (D3D12 and Vulkan)
    // already draws this way. A settings file without the line (the Linux download, one the game
    // wrote itself) ran with it off and logged tens of thousands of warnings in play (Giants' hub:
    // 43000 in 2.5 min, 2026-12-11). A value in the settings file still wins.
    SetDefault("gpu_allow_invalid_fetch_constants", "true");
    // 60 FPS unless the settings file says otherwise (the owner's wish, 2026-10-21): the game's rate
    // follows frame_rate_limit, and it keeps its speed at more frames (measured, docs/STATUS.md).
    // "30 as on the console" in the menu is the limit 30, so it stays when chosen.
    SetDefault("frame_rate_limit", "60");
    // The final picture sharpened (the menu's "Quality" preset) unless the settings file
    // or the command line sets present_effect (the owner asked for the best picture by default,
    // 2026-10-21). resolution_scale, the preset's other half, belongs to the GPU plugin, which
    // isn't loaded yet here; the installer's settings file sets it for the screen.
    // "fsr" is CAS whenever the picture fits the window and FSR 1's upscaler only when the window is
    // bigger (a 4K screen at 2x; presenter.cpp), so it is the same picture as "cas" everywhere else.
    SetDefaultIfUnset("present_effect", "fsr");
    // Dithering the 10-bit picture to the window's 8 bits, against bands in skies and fog (F4 >
    // Grafik, the dithering row): noise too fine to see, nothing to lose.
    SetDefaultIfUnset("present_dither", "true");
    // Render targets up to 640 pixels wide (the console's half and quarter size bloom, blur and
    // depth of field passes) stay at the console's size while the rest is scaled up: they are
    // blurred by design, so the picture looks the same, and they cost a quarter at 2x. In the hub
    // at 2x, uncapped: unchanged at 2x (the processor is the limit there), at 3x 92.8 -> 122.1 FPS (+32 %); story sweeps of every level with and without gave alike
    // pictures (2026-11-09). The SDK's switch (Xenia Canary's draw_resolution_scale_threshold,
    // D3D12 only); only when nothing set it.
    SetDefaultIfUnset("draw_resolution_scale_threshold", "640");
    // Native surfaces: the SDK leaves a render target's pixels where the game drew them instead of
    // copying them through its EDRAM model each time another target takes the same EDRAM, except
    // the copies this game needs (gpu_native_surfaces_keep, in gpu_transfer_report's names).
    // Giants keeps its depth -> colour copies as Swap Force and Trap Team need theirs (same engine;
    // drawn with 2x MSAA, so the kind is D0x2); its colour -> colour and colour -> depth ones go. In
    // the hub at 3x, uncapped: 122.6 -> 133.5 FPS (+8.9 %; at 2x the processor is the limit); a story
    // sweep of every level and pictures at a fixed spot looked the same as without (2026-11-10). Both
    // only when nothing set them.
    // The native Vulkan renderer has neither setting ("Could not set ..." in its log).
    if (!skylanders::NativeRenderer()) {
      SetDefaultIfUnset("gpu_native_surfaces", "true");
      SetDefaultIfUnset("gpu_native_surfaces_keep", "D0x2->C0x2");
    }
    // Giants reads its own figures and Spyro's Adventure's; later games' figures (of the same
    // characters too) it doesn't know.
    SetDefault("portal_menu_games", "Spyro's Adventure;Giants");
    // For the launcher (Core of Light): the settings menu's pages with their values as a file,
    // then quit, before a window opens (--settings_schema, settings_schema.h).
    skylanders::WriteSettingsSchemaIfRequested(
        config, [] { return giantsrecomp::BuildSettingsPages([] {}); }, settings_path_);
    // For the launcher: the title music from the disc as a file, then quit (--export_title_music).
    skylanders::ExportTitleMusicIfRequested(game_data_root(), TitleMusic());
  }

  // Giants' physics never stepped less than 1/120 s, so above 120 game frames a second it ran faster
  // than real time (Core of Light #226). PhysicsStepMinimumHook (hooks/game_clock_hook.cpp,
  // 2026-12-14) lowers that minimum with the frame rate limit, down to 1/600 s. A player's
  // game at 300 to 400 FPS (999 in the settings file) still ran too fast, at 240 it didn't (Giants #41, 2026-12-26; what
  // speeds up there is not found yet), so a value above 240 from the settings file runs at 240, the end of the list. A value
  // from the command line stays as given and is never saved: tests and benchmarks run uncapped on
  // purpose (the perf gate at 500), and SetFlagByName would mark it a runtime choice that outranks
  // the command line and goes into the settings file. 0 (no limit) stays: the SDK runs the game at 30
  // then.
  static void CapFrameRateLimit() {
    constexpr int kMaxFrameRate = 240;
    if (rex::cvar::GetFlagSource("frame_rate_limit") != rex::cvar::Source::kConfig) return;
    const int limit = std::atoi(rex::cvar::GetFlagByName("frame_rate_limit").c_str());
    if (limit <= kMaxFrameRate) return;
    if (rex::cvar::SetFlagByName("frame_rate_limit", std::to_string(kMaxFrameRate))) {
      REXLOG_INFO("Frame rate: {} asked, {} used (the game runs too fast above that)", limit,
                  kMaxFrameRate);
    }
  }

  void OnPostSetup() override {
    // One figure folder for every game (Documents\Skylanders\Figures), like the real figures next
    // to the portal; the first start copies this game's old per-game folder into it.
    skylanders::InstallPortal(skylanders::SharedFiguresDir(user_data_root()));
    // The figure pictures this game reads from the disc, also as files for the Core of Light
    // launcher's figure library (Documents\Skylanders\Pictures\Giants).
    skylanders::StartFigurePictureCache(skylanders::SharedPicturesDir(user_data_root(), "Giants"));
    // And the title music, once (title_music.h).
    skylanders::StartTitleMusicExport(game_data_root(), TitleMusic(),
                                      skylanders::SharedPicturesDir(user_data_root(), "Giants"));
    // The Discord status, when the player switched it on (F4 > Spiel).
    skylanders::StartDiscordPresence("Giants");
    // A real crash logs where in the game it happened (guest call chain and registers).
    skylanders::dev::InstallCrashReport(runtime()->memory());
    // And where the player was (the level and position), in the log and with a problem note.
    giantsrecomp::InstallWhere(game_data_root_, user_data_root());
    // The question mark for the Soul Gems while they bring random Skylanders, read when that is switched on.
    giantsrecomp::InstallGemMark(game_data_root_);
    // The Soul Gem run's story levels (level_finish_hook.cpp tells it when one is finished).
    giantsrecomp::InstallLevelFinish();
    // The achievements list (F7, F4 > Spiel > Erfolge); the kernel's list exists from launch on.
    skylanders::RegisterAchievementsMenu(
        imgui_drawer(), immediate_drawer(), &app_context(), runtime(),
        [this]() -> rex::system::AchievementManager* {
          return runtime() && runtime()->kernel_state() ? &achievements() : nullptr;
        });
    skylanders::free_camera::Install(runtime()->input_system());
    skylanders::dev::InstallInputScript(
        runtime()->input_system(), runtime()->memory(),
        [this]() -> uint64_t {
          auto* graphics_system = runtime() ? runtime()->graphics_system() : nullptr;
          return graphics_system ? graphics_system->guest_frame_count() : 0;
        },
        [this](std::function<void()> f) { app_context().CallInUIThread(std::move(f)); });
    // The F3 debug overlay's FPS line only shows once something calls this; nothing did, so it
    // silently stayed blank. Sampled from the SDK's dedicated guest-swap counter (which only
    // advances on an actual presented guest frame -- see CommandProcessor::guest_frame_count())
    // rather than counting how often the overlay itself gets redrawn: the overlay is repainted at
    // the host's presentation rate, which is a different clock than the guest's and would have
    // reported host FPS mislabeled as "Guest".
    SetGuestFrameStats([this] { return ComputeFrameStats(); });
    // Opens the portal menu by itself when the game shows its "put a Skylander" prompt, and the
    // portal check on its "too many on the portal" screens.
    giantsrecomp::StartPortalPromptWatch(runtime()->memory());
    // Items go on and off the portal only once the player's Skylander is back in the game.
    skylanders::SetGameBusyProvider([] { return giantsrecomp::PortalPromptActive(); });
    // Pictures for the portal menu from the game's own files: the collection portraits of every
    // Skylander, sidekick and magic item, and the element symbols.
    giantsrecomp::InstallToyPortraits(game_data_root_);
    // Names of magic items and adventure packs from the game's text, in its language.
    giantsrecomp::InstallGameText(game_data_root_);
    // The details view's upgrades: names, descriptions, prices and pictures from the game.
    giantsrecomp::InstallToyUpgrades(game_data_root_);
    // The details view's hat: the game's name, picture and bonuses.
    giantsrecomp::InstallToyHats(game_data_root_);
    // The controls page's picture: the game's own, from its options screen.
    giantsrecomp::InstallControllerPicture(game_data_root_);
    // 16x texture filtering unless the owner set his own (skylanders-portal settings_schema.h).
    skylanders::ApplyGraphicsDefaults();
    // The frame rate stops at 240 (CapFrameRateLimit above).
    CapFrameRateLimit();
    // An HD texture pack in Documents\Skylanders\Textures\Giants, if there is one.
    skylanders::UseTexturePack(user_data_root(), "Giants");
    // Estimate the EDRAM extent of draws without clipping by running their vertex shader on the
    // CPU (Xenia's default; the SDK defaults to off). In Swap Force, without it, the faster RTV
    // render target path let a full-screen float pass wrap around the EDRAM onto the lit scene and
    // every character composited from it turned black (SwapForceRecomp docs/STATUS.md,
    // 2026-10-17). Kept here as the safe default until this game is checked.
    if (!rex::cvar::HasNonDefaultValue("execute_unclipped_draw_vs_on_cpu") &&
        !rex::cvar::SetFlagAsProgramDefault("execute_unclipped_draw_vs_on_cpu", "true")) {
      REXLOG_WARN("Could not enable execute_unclipped_draw_vs_on_cpu");
    }
  }

  void OnConfigureFonts(ImFontAtlas* atlas) override {
    // The SDK's built-in font (ProggyTiny, forced OversampleH/V=1 + PixelSnapH) is a tiny debug
    // font with no antialiasing. Add a real, readable, antialiased font (ImFontConfig's default
    // oversampling applies since we don't override it) and make it the default everywhere,
    // including the SDK's own F3/console/F4/F7 overlays.
    const float font_size = 18.0f * float(REXCVAR_GET(ui_scale));
    ImFont* font = nullptr;
#ifdef _WIN32
    font = atlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", font_size);
#else
    ImFontConfig retry;
    retry.Flags |= ImFontFlags_NoLoadError;
    for (const std::string& path : skylanders::menu_draw::FindDefaultUiFontPaths()) {
      font = atlas->AddFontFromFileTTF(path.c_str(), font_size, &retry);
      if (font) break;
    }
#endif
    if (font) ImGui::GetIO().FontDefault = font;
    // The menus' titles and text in the game's own fonts (its bitmap fonts contemp and simple).
    skylanders::SetGameFonts(giantsrecomp::LoadGameFonts(game_data_root_));
    skylanders::AddPortalMenuFonts(atlas);
  }

  void OnConfigureStyle(ImGuiStyle& imgui_style, rex::ui::Style& ui_style) override {
    (void)ui_style;
    // Replace the SDK's green terminal-console theme with ImGui's normal dark theme, plus a
    // light blue accent so it still has some identity.
    ImGui::StyleColorsDark(&imgui_style);
    imgui_style.WindowRounding = 4.0f;
    imgui_style.FrameRounding = 3.0f;
    imgui_style.Colors[ImGuiCol_Button] = ImVec4(0.20f, 0.45f, 0.80f, 0.75f);
    imgui_style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.26f, 0.55f, 0.90f, 0.90f);
    imgui_style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.16f, 0.38f, 0.70f, 1.00f);
    imgui_style.Colors[ImGuiCol_Header] = ImVec4(0.20f, 0.45f, 0.80f, 0.55f);
    imgui_style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.26f, 0.55f, 0.90f, 0.70f);
    imgui_style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.16f, 0.38f, 0.70f, 0.85f);
    imgui_style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.16f, 0.38f, 0.70f, 1.00f);
    imgui_style.ScaleAllSizes(float(REXCVAR_GET(ui_scale)));
  }

  void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {
    // The game's name in the title bar, the taskbar and Alt+Tab, not the program's and the SDK's version.
    if (window()) window()->SetTitle(SKYLANDERS_GAME_TITLE);
    skylanders::RegisterPortalMenu(drawer, &app_context(), immediate_drawer());
    // The swap wheel over the Skylander: src/hooks/player_place_hook.cpp tells where it is (Core of Light #280).
    skylanders::UsePlayerPlaces();
    // Giants writes the gold to the toy up to 30 seconds later: lifting the Skylander when the portal menu
    // opens and putting it back with B lost the gold collected since (Core of Light #99).
    skylanders::KeepSkylanderOnWhileMenuOpen(true);
    // With the Skylander kept on, the game no longer paused by itself: its own pause menu behind the menu.
    skylanders::PauseGameWhileMenuOpen(true);
    // The portal menu's options (shown games, only my figures) go into the settings file.
    skylanders::SetPortalMenuConfigPath(settings_path_);
    // L3 + R3 or F9: which controller plays as which player.
    skylanders::RegisterPlayerMenu(drawer, &app_context());
    // Players 3 and 4 play with guest users 3 and 2, as in Spyro's Adventure: without this their controllers stand under "Not
    // playing", and a guest of a co-op game on one of these places stays mute.
    skylanders::SetPlayerMenuExtraPlayers(!REXCVAR_GET(extra_players) ? 0 : REXCVAR_GET(extra_players_four) ? 2 : 1);
    // F1 or F4 > Game: the game stands still and the camera flies (hooks/photo_mode_hook.cpp).
    skylanders::RegisterPhotoMode(drawer, &app_context(), window(),
                                  {"Giants", &giantsrecomp::PhotoModeCanOpen});
    // The settings menu takes F4 (and Back + RB); the SDK's full list of every setting moves to
    // F11 and stays reachable from the menu's last page (F10 until 2026-12-21, but that is Play
    // together's lobby key while a co-op game is hosted).
    SetDefault("bind_settings", "F11");
    skylanders::RegisterSettingsMenu(
        drawer, &app_context(), giantsrecomp::BuildSettingsPages([] {
          // Through the SDK overlay's own key bind.
          const auto key = rex::ui::ParseVirtualKey(rex::cvar::GetFlagByName("bind_settings"));
          rex::ui::KeyEvent event(nullptr, key, 1, false, false, false, false, false);
          rex::ui::ProcessKeyEvent(event);
        }),
        settings_path_);
    // The controls page shows the menu buttons on the game's own controller picture.
    skylanders::SetControllerPicture(giantsrecomp::ControllerPictureLayout());
    skylanders::RegisterPortalOverlay(drawer);
  }

  void OnConfigurePaths(rex::PathConfig& paths) override {
    // One data folder for every game (the owner's call, 2026-10-24): "Giants" in
    // Documents\Skylanders or in the folder picked in Core of Light. The game's old folder
    // (Documents\giantsrecomp) is copied there once.
    skylanders::UseSharedDataFolder(paths.user_data_root, paths.cache_root, "Giants");
    // game_data_root is read from the cvar registry before the config file loads (see
    // ReXApp::SetupEnvironment), so --game_data_root can't be set via giantsrecomp.toml the way
    // portal_mode etc. can. Defaulting to "rom" (relative to the working directory, matching every
    // documented way of running this game) means most users need neither the flag nor a config
    // entry for it.
    if (paths.game_data_root.empty()) paths.game_data_root = "rom";
    game_data_root_ = paths.game_data_root;
    if (!REXCVAR_GET(config_file).empty()) {
      paths.config_path = std::filesystem::u8path(REXCVAR_GET(config_file));
    }
    settings_path_ = paths.config_path;
  }

  void OnPostInitLogging() override {
    // The launcher only wants the settings pages (settings_schema.h), which need no disc.
    if (skylanders::SettingsSchemaRequested()) return;
    // ReXApp reports a missing --game_data_root itself when it builds the runtime.
    if (game_data_root_.empty()) return;
    const auto xex = game_data_root_ / "default.xex";
    // Utf8() and wide messages, not path::string(): that throws for characters outside the ANSI
    // code page, and this runs on every startup.
    // The build and the machine first: which version a report comes from (no names, no paths).
    REXLOG_INFO("{}", skylanders::xex::BuildAndSystemLine(SKYLANDERS_GAME_TITLE));
    REXLOG_INFO("{}", skylanders::xex::OriginLine());
    REXLOG_INFO("Checking {} against the pinned SHA-256", skylanders::xex::Utf8(xex));
    const auto result = skylanders::xex::VerifyXex(xex, SKYLANDERS_XEX_SHA256);
    const auto problem = skylanders::xex::DescribeXexProblem(
        xex, result, SKYLANDERS_XEX_SHA256, SKYLANDERS_GAME_TITLE, skylanders::menu_draw::GermanText());
    if (problem.empty()) {
      REXLOG_INFO("default.xex verified");
      return;
    }
    Fatal(problem);
  }

 private:
  // Sets a setting's default without overriding what the user put in the settings file.
  static void SetDefault(std::string_view name, std::string_view value) {
    // A skip because the settings file or the command line set it (a higher source) is no failure.
    if (!rex::cvar::HasNonDefaultValue(name) && !rex::cvar::SetFlagAsProgramDefault(name, value) &&
        rex::cvar::GetFlagSource(name) <= rex::cvar::Source::kProgram) {
      REXLOG_WARN("Could not set {} to {}", name, value);
    }
  }

  // The same, but only when nothing set the setting at all, so a choice of the compiled-in value
  // (e.g. no sharpening, "bilinear") stays chosen.
  static void SetDefaultIfUnset(std::string_view name, std::string_view value) {
    if (rex::cvar::GetFlagSource(name) == rex::cvar::Source::kDefault &&
        !rex::cvar::SetFlagAsProgramDefault(name, value)) {
      REXLOG_WARN("Could not set {} to {}", name, value);
    }
  }

  [[noreturn]] static void Fatal(const std::string& message) {
    REXLOG_ERROR("{}", message);
#ifdef _WIN32
    // message is UTF-8; std::filesystem::path(std::string) assumes the ANSI code page on Windows
    // and mangles anything outside it, so go through the char8_t overload instead (see Utf8()'s
    // own comment for why path::string() has the same trap in the other direction).
    const std::u8string u8(reinterpret_cast<const char8_t*>(message.data()), message.size());
    const auto wide = std::filesystem::path(u8).wstring();
    MessageBoxW(nullptr, wide.c_str(), L"GiantsRecomp", MB_OK | MB_ICONERROR);
#endif
    std::exit(2);
  }

  // Averaged over kFpsRefreshInterval rather than a raw frame-to-frame delta: at 60-240Hz a raw
  // instantaneous value changes every single call and is unreadable.
  static constexpr double kFpsRefreshIntervalSeconds = 0.5;

  // Called once per host-rendered overlay frame (see OnPostSetup's comment above), which is a
  // different, faster-or-slower clock than the guest's. So rather than counting these calls, each
  // one just samples the SDK's presented-guest-frame counter and computes guest FPS from how much
  // *that* advanced over the window -- the call frequency of this function doesn't matter.
  rex::ui::FrameStats ComputeFrameStats() {
    const auto now = std::chrono::steady_clock::now();
    uint64_t guest_frame_count = 0;
    if (auto* graphics_system = runtime() ? runtime()->graphics_system() : nullptr) {
      guest_frame_count = graphics_system->guest_frame_count();
    }

    if (last_frame_stats_time_) {
      double elapsed_seconds = std::chrono::duration<double>(now - *last_frame_stats_time_).count();
      if (elapsed_seconds >= kFpsRefreshIntervalSeconds) {
        uint64_t delta_frames = guest_frame_count - last_guest_frame_count_;
        // Guard against a zero (or negative/wrapped) delta: with the overlay open but the guest
        // stalled/paused/loading, no new frames were presented in this window, so leave the
        // cached values as-is rather than dividing by a frame count of zero.
        if (delta_frames > 0 && guest_frame_count > last_guest_frame_count_) {
          cached_fps_ = double(delta_frames) / elapsed_seconds;
          cached_frame_time_ms_ = (elapsed_seconds / double(delta_frames)) * 1000.0;
        }
        last_guest_frame_count_ = guest_frame_count;
        last_frame_stats_time_ = now;
      }
    } else {
      last_guest_frame_count_ = guest_frame_count;
      last_frame_stats_time_ = now;
    }

    rex::ui::FrameStats stats;
    stats.fps = cached_fps_;
    stats.frame_time_ms = cached_frame_time_ms_;
    stats.frame_count = guest_frame_count;
    return stats;
  }

  std::filesystem::path game_data_root_;
  std::filesystem::path settings_path_;  // giantsrecomp.toml
  std::optional<std::chrono::steady_clock::time_point> last_frame_stats_time_;
  uint64_t last_guest_frame_count_ = 0;
  double cached_fps_ = 0.0;
  double cached_frame_time_ms_ = 0.0;
};
